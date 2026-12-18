# Por dentro do firmware

Este capítulo é para quem vai mexer no código — ou para você daqui a dois
anos, tentando lembrar por que uma coisa foi feita daquele jeito.

O firmware é **um arquivo só**, `main.cpp`, com cerca de 3.150 linhas. Isso
foi escolha, não preguiça: num projeto deste tamanho, espalhar em dez
arquivos obriga a caçar definição e inventar cabeçalho, e o ganho só
apareceria se houvesse mais de uma pessoa editando ao mesmo tempo.

## Como o arquivo está organizado

Ele é dividido por faixas marcadas com tarja de `====`. Na ordem:

| Linha | Seção | O que tem |
|---|---|---|
| 42 | 1. Rede | SSID, senha, hostname, OTA, rede de emergência |
| 54 | 1b. Telegram | token, chat ID, verificação de certificado |
| 70 | 1c. Registro histórico | destino do log, Google, Supabase |
| 115 | 2. Pinos | os `#define` de GPIO, um por função |
| 189 | 3. Polaridades | relé e boias ativos em nível baixo |
| 196 | 4. Parâmetros padrão | a `struct Config` e o `CFG_VERSAO` |
| 283 | 5. Estado | os enums e as variáveis globais |
| 413 | 6. Objetos | OLED, servidor, DS18B20 |
| 453 | Leitura do nível | mediana de 5 amostras do ultrassônico |
| 490 | Vazão | contagem de pulsos por interrupção |
| 527 | pH | média de 16 leituras, calibração de dois pontos |
| 567 | Temperatura | leitura em duas etapas, sem travar o laço |
| 599 | Controle da resistência | histerese, corte de segurança e as travas |
| 689 | **Controle do ventilador** | histerese invertida; tem prioridade sobre a resistência |
| 775 | Botões do display | filtro de repique |
| 808 | Botão da bomba | filtro + trava de boot |
| 835 | Acionamento da bomba | o único lugar que mexe no relé da reposição |
| 872 | **Máquina de estados** | o coração do sistema; o diagnóstico de filtro sujo está aqui |
| 1002 | Sinalização | LEDs e sirene |
| 1369 | Página web | o HTML inteiro, em `PROGMEM` |
| 2075 | API | as rotas HTTP |
| 2471 | Rede | Wi-Fi, mDNS, OTA |
| 2546 | Telegram | envio e *long polling* |
| 2889 | Registro histórico | montagem da amostra |
| 3232 | **Tarefa de nuvem** | o que roda no núcleo 0 |
| 3294 | setup / loop | a partida e o laço principal |

As faixas de 1 a 6 são configuração e declaração. Da leitura do nível em
diante é código que faz coisa.

> Os números desta tabela são gerados a partir do próprio `main.cpp` — não
> foram digitados à mão e não envelhecem junto com o firmware.

## Os dois núcleos

O ESP32 tem dois núcleos, e o firmware usa os dois com uma divisão rígida:

```
  NUCLEO 1  (o loop() do Arduino)        NUCLEO 0  (tarefa "nuvem")
  ---------------------------------      --------------------------------
  le sensores                            fala com o Telegram
  le botoes e a chave                    grava amostra no Supabase
  decide                                 ...e so isso
  aciona reles        <-- SO AQUI
  desenha o display
  responde a pagina web
```

A tarefa de nuvem é criada no fim do `setup()`:

```cpp
xTaskCreatePinnedToCore(nuvemTarefa, "nuvem", 10240, NULL, 1, NULL, 0);
```

10 KB de pilha, prioridade 1, fixada no núcleo 0.

**A regra que não se quebra: a tarefa de nuvem nunca chama `digitalWrite`
num relé.** Quando chega um `/parar` pelo Telegram, ela não desliga nada —
ela escreve numa variável, `tgPedido`, e o `loop()` do núcleo 1 lê essa
variável na função `tgAplicarPedido()` e aí sim age.

Parece burocracia e não é. Uma conexão TLS que trava, um certificado que
demora, uma resposta que não chega: nada disso pode acontecer no meio de
uma decisão sobre a bomba. Separando, o pior que a nuvem consegue fazer é
ficar muda.

Pelo mesmo motivo, as variáveis que atravessam a fronteira (`tgOnline`,
`tgUltimoOk`, `logEnviadas`) são `volatile` e escalares de 32 bits. O Xtensa
lê e escreve esses tipos numa instrução só — não há como ler "meio valor" —
então não precisam de mutex.

## O laço principal

O `loop()` não tem `delay()`. Cada tarefa tem a sua cadência, medida por
`millis()`:

| A cada | O quê |
|---|---|
| toda volta | watchdog, OTA, entradas digitais, botões |
| toda volta | **máquina de estados** e sinalização |
| 1 s | sensor de nível, vazão, temperatura |
| 2 s | pH |
| 250 ms | display |

Repare que a máquina de estados roda **toda volta**, não a cada segundo.
Ela é barata — comparações e atribuições — e rodar sempre significa que o
botão da bomba responde no mesmo instante em que você aperta.

```cpp
void loop() {
  esp_task_wdt_reset();
  ArduinoOTA.handle();

  lerEntradasDigitais();
  lerBotoes();
  lerBotaoBomba();

  if (millis() - tSensor >= 1000) { tSensor = millis(); lerSensor(); }
  /* ... fluxo, pH, temperatura ... */

  tgAplicarPedido();
  controlar();
  sinalizar();

  if (millis() - tOled >= 250) { tOled = millis(); atualizarOled(); }
}
```

### O watchdog

```cpp
esp_task_wdt_config_t wdt = { .timeout_ms = 15000, ... .trigger_panic = true };
esp_task_wdt_init(&wdt);
esp_task_wdt_add(NULL);
```

Quinze segundos. Se o `loop()` travar — um `pulseIn` que não retorna, uma
biblioteca que entra em laço — o ESP32 reinicia sozinho. Como os relés são
ativos em nível baixo e têm pull-up de boot, reiniciar significa **tudo
desligado**, que é o estado seguro.

O `esp_task_wdt_reset()` é a primeira linha do `loop()`. Se você acrescentar
alguma coisa demorada ali dentro, é disso que tem de lembrar.

## A máquina de estados

A função `controlar()` é o lugar onde se decide se a bomba liga. Ela está
escrita como uma **cascata de prioridades**, com `return` em cada nível. A
ordem é a parte que importa:

```
  1. boia HH acionada            -> alarme, trava, sai
  2. parada remota               -> desliga, sai
  3. alarme travado (HH/timeout) -> desliga, sai
  4. boia do reservatorio        -> desliga, sai (auto-recupera)
  5. timeout da bomba            -> alarme, trava, sai
  6. chave em FALHA              -> desliga, sai
  7. chave em MANUAL             -> botao decide, sai
  8. leitura invalida            -> desliga, sai
  9. nivel >= hh_pct             -> alarme (redundancia da boia), sai
 10. automatico: histerese liga/desliga
```

Ler de cima para baixo é ler a política de segurança do aquário. Tudo o que
protege vem **antes** de tudo o que aciona, e cada proteção sai da função —
nenhuma pode ser contornada pelas de baixo.

Dois detalhes que valem atenção:

**O modo MANUAL não fura as proteções.** A prioridade 7 vem depois de todas
as de cima, incluindo o timeout. Segurar o botão com o reservatório vazio
não liga a bomba; segurar o botão por mais de 180 s cai no timeout. É
justamente o que salva o aquário se o botão emperrar pressionado.

**O nível alto tem dois juízes.** A boia HH (prioridade 1) e o próprio
ultrassônico passando de `hh_pct` (prioridade 9). São princípios físicos
diferentes medindo a mesma coisa, e por isso é improvável que errem juntos.

### Recuperação de alarme

Os alarmes se dividem em dois tipos, e a diferença está no código:

- **Auto-recuperáveis**: a linha `if (alarme == ALM_RESERVATORIO) alarme =
  ALM_NENHUM;` roda logo depois da verificação da boia. Encheu o
  reservatório, o alarme some sozinho.
- **Travados**: `ALM_HH` e `ALM_TIMEOUT` caem num `return` que não limpa
  nada. Só a rota `/api/comando?acao=reset` os apaga — e ela recusa se a
  boia HH ainda estiver acionada.

O alarme de sensor tem um meio-termo: ele só volta ao normal depois de
`acertosSensor >= 5`, ou seja, cinco leituras boas seguidas. Sem isso, um
sensor intermitente ficaria ligando e desligando a bomba.

## Como os sensores são lidos

Nenhuma leitura vai direto para a decisão. Cada sensor tem o seu filtro,
escolhido conforme o tipo de ruído que ele produz.

**Nível — mediana de 5.** O ultrassônico erra de forma grosseira: ou acerta,
ou devolve um valor completamente fora. Média estragaria com um único
outlier; mediana o ignora.

```cpp
uint16_t a[5];
for (uint8_t i = 0; i < 5; i++) { a[i] = umPulso(); delay(60); }
/* ordenacao por insercao, 5 elementos */
uint16_t mediana = a[2];
```

Os 60 ms entre disparos são exigência do AJ-SR04M: sem intervalo, o eco de
um pulso contamina o seguinte.

A validação é por faixa (`dist_min_mm` a `dist_max_mm`) e por contagem:
**cinco falhas seguidas** derrubam `leituraValida`. Uma falha isolada não
para nada.

**pH — média de 16.** O ruído aqui é elétrico, de pequena amplitude e
simétrico. Média é o filtro certo, e 16 amostras é potência de 2, que o
compilador resolve com deslocamento.

**Temperatura — leitura em duas etapas.** O DS18B20 leva 750 ms para
converter. Em vez de travar o loop esperando, o código pede a conversão num
ciclo e busca o resultado no seguinte:

```cpp
if (!conversaoPedida) { ds18b20.requestTemperatures(); conversaoPedida = true; return; }
conversaoPedida = false;
float t = ds18b20.getTempCByIndex(0);
```

**Vazão — interrupção.** Os pulsos são contados por uma rotina em IRAM, e o
`loop()` só lê e zera o contador uma vez por segundo:

```cpp
void IRAM_ATTR contarPulso() { pulsosFluxo++; }
```

`IRAM_ATTR` põe a função na RAM interna, para que ela funcione mesmo
enquanto a flash está ocupada. Sem isso, o ESP32 reinicia por exceção.

## A página web

O HTML, o CSS e o JavaScript inteiros estão dentro do `main.cpp`, numa
*raw string literal* marcada como `PROGMEM`:

```cpp
static const char PAGINA[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="pt-BR">
...
)rawliteral";
```

`PROGMEM` mantém isso na flash, não na RAM. São cerca de 30 KB — carregá-los
na memória seria desperdiçar um décimo da RAM disponível por uma página que
quase nunca é aberta.

A consequência prática: **não existe sistema de arquivos**. Nada de SPIFFS,
nada de LittleFS, nada para subir separado. O firmware é o site. Gravou,
atualizou a página junto.

### As quatro rotas

| Rota | Método | O que faz |
|---|---|---|
| `/` | GET | devolve a página |
| `/api/status` | GET | o estado inteiro, em JSON |
| `/api/config` | POST | grava parâmetros na NVS |
| `/api/comando` | POST | rearmar, parar, padrões, calibrar |

O JSON do `/api/status` tem uns 50 campos e é montado com um `snprintf` num
buffer fixo:

```cpp
char j[1800];
/* 1800 e folga medida, nao chute: o pior caso real - todos os alarmes
   ativos com os textos mais longos e todos os numeros no extremo - da
   986 bytes, medidos. O resto e margem para campos futuros. */
```

Buffer fixo em vez de `String` porque `String` fragmenta a heap, e um
aparelho que fica meses ligado não sobrevive a fragmentação.

A página busca esse JSON a cada poucos segundos e redesenha. Não há
WebSocket: *polling* é mais simples, e o dado muda devagar.

## A configuração na NVS

A `struct Config` inteira é gravada de uma vez na NVS, a memória não-volátil
do ESP32. No boot, o firmware compara o `CFG_VERSAO` gravado com o do
código: se bater, carrega; se não, descarta e usa os padrões.

Isso é o que faz a calibração do pH sobreviver a regravação — e o capítulo
de configuração explica quando esse número precisa mudar.

## A tarefa de nuvem

Um laço infinito no núcleo 0, com uma ordem pensada:

```cpp
static void nuvemTarefa(void*) {
  vTaskDelay(pdMS_TO_TICKS(8000));      // deixa a rede e os sensores assentarem
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) { tgOnline = false;
                                         vTaskDelay(pdMS_TO_TICKS(5000)); continue; }
    /* 1) registro historico, que tem hora marcada */
    if (millis() - tLog >= intervalo) { tLog = millis(); logEnviarAmostra(); }
    /* 2) alarmes: avisa primeiro, pergunta depois */
    tgVigiarAlarmes();
    /* 3) long polling, bloqueia ate 20 s aqui */
    tgLerComandos();
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}
```

Os 8 segundos iniciais existem porque mandar um "sistema no ar" antes de os
sensores terem lido alguma coisa produz uma mensagem com todos os campos
zerados.

O registro vem antes do Telegram porque ele tem hora marcada e é rápido. O
`tgLerComandos()` bloqueia até 20 segundos no *long polling*; se ele viesse
primeiro, a amostra sairia atrasada.

**Uma conexão TLS por vez, sempre.** Telegram e Supabase nunca falam juntos
— é por isso que os dois cabem no mesmo ESP32. Cada conexão TLS custa uns
40 KB de heap no handshake; duas simultâneas não cabem, e a falha seria um
reinício por falta de memória, no meio da noite, sem ninguém vendo.

### Por que *long polling* e não webhook

Webhook exigiria que o Telegram alcançasse o ESP32 de fora, o que significa
abrir porta no roteador e ter IP fixo ou DDNS. *Long polling* é o ESP32 que
pergunta, de dentro para fora, pela conexão que o roteador já permite.
Nenhuma porta aberta, nada exposto.

## O banco de testes

Não dá para rodar um teste unitário no ESP32 a cada alteração. Então existe
um conjunto de cabeçalhos falsos em `stub/inc/` que fingem ser as
bibliotecas do Arduino, o bastante para o `g++` do PC compilar o
`main.cpp`.

**Conferência de sintaxe nas 12 combinações:**

```
cd stub && bash combos.sh
```

Isso compila o firmware com `TG_ATIVO` em 0 e 1 vezes `LOG_DESTINO` em 0, 1
e 2, com `-Wall -Wformat=2`. Pega erro de `printf` com argumento trocado,
variável usada e não declarada dentro de um `#if`, e todo o tipo de coisa
que só apareceria depois de dez minutos de compilação de verdade.

**Teste da trava do botão:**

```
g++ -std=gnu++17 -Iinc -I. t_botao.cpp -o t_botao && ./t_botao
```

Nove casos, incluindo o que mais importa: botão preso desde o boot, botão
solto depois, repique mecânico de 5 ms. Esse teste existe porque a primeira
versão da trava tinha um furo — durante os 40 ms do filtro, o sinal
já filtrado ainda lia "solto" e liberava a bomba com o botão segurado no
boot. A correção foi exigir que **os dois** sinais, o cru e o filtrado,
estejam soltos:

```cpp
if (!bruto && !estavel) botaoLiberado = true;
```

Rode os dois antes de gravar qualquer alteração. Custa cinco segundos.

## Regras para mexer no código

**Relé só pelo `acionarBomba()`.** É a única função que escreve no GPIO da
bomba, e ela contabiliza ciclos, marca o tempo de início e respeita a
polaridade. `digitalWrite` direto em qualquer outro lugar fura a
contabilidade e o timeout.

**Proteção nova entra em cima.** Se você acrescentar uma condição de
segurança em `controlar()`, ela vai antes das que acionam, não depois.

**Nada demorado dentro do `loop()`.** O watchdog tem 15 segundos. Qualquer
coisa que possa bloquear — rede, TLS, espera longa — vai para a tarefa de
nuvem.

**Nada de `String` em caminho que roda sempre.** Buffer fixo com `snprintf`.
A heap deste aparelho precisa durar meses.

**Mexeu no significado de um parâmetro gravado, suba o `CFG_VERSAO`.** Ler
valor antigo com significado novo dá um sistema que parece funcionar e está
errado — pior do que não funcionar.

**Compile as 12 combinações antes de gravar.** O `combos.sh` existe para
isso.
