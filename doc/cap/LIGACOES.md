# Montagem e ligações

Este capítulo é para ter ao lado da bancada. Comece pelo diagrama geral,
que mostra tudo de uma vez, e use as figuras seguintes para conferir cada
componente de perto.

## Diagrama geral

![Diagrama geral das ligações, com todos os resistores](/home/claude/doc/img/geral.png)

Uma folha, vinte pinos, todos os resistores. Os trilhos de alimentação
estão nas bordas: 5 V, 3V3 e GND. Os blocos de divisor ficam entre o sensor
e o ESP32, porque é exatamente ali que eles têm de estar — no caminho, não
na placa do sensor.

## Mapa de pinos

![Pinagem do ESP32-WROOM-32 usada no projeto](/home/claude/doc/img/00_pinagem.png)

| GPIO | Função | Direção | Componente externo |
|---|---|---|---|
| 21 | SDA | I²C | OLED |
| 22 | SCL | I²C | OLED |
| 13 | TRIG | saída | AJ-SR04M |
| 34 | ECHO | entrada | divisor 1 k / 2,2 kΩ |
| 32 | boia HH (**aquário**) | entrada | pull-up interno |
| 33 | boia LOW (reservatório) | entrada | pull-up interno |
| 35 | fluxo | entrada | **15 kΩ para o GND** (o módulo já tem pull-up) |
| 36 | pH (VP, ADC1) | entrada | divisor 1 k / 2,2 kΩ |
| 17 | DS18B20 (1-Wire) | bidirecional | pull-up 4,7 kΩ para 3V3 |
| 19 | chave AUTO/MANUAL | entrada | pull-up interno |
| 14 | botão PROXIMO | entrada | pull-up interno |
| 39 | botão ANTERIOR (VN) | entrada | **pull-up externo 10 kΩ** |
| 5 | botão LIGA (bomba) | entrada | pull-up interno |
| 25 | relé reposição | saída | pull-up 10 kΩ de boot |
| 16 | relé resistência | saída | pull-up 10 kΩ de boot |
| 18 | relé sirene | saída | pull-up 10 kΩ de boot |
| 23 | relé ventilador | saída | pull-up 10 kΩ de boot |
| 26 | LED verde (automático) | saída | 220 Ω em série |
| 27 | LED amarelo (manual) | saída | 220 Ω em série |
| 4 | LED vermelho (alarme) | saída | 220 Ω em série |

Não sobra nenhum pino de uso geral. O GPIO 23, que era o último livre,
passou a ser o relé do ventilador. O GPIO 15 também está sem função, mas é
pino de *strapping* e não conta como livre — veja a tabela seguinte.

> O GPIO 23 é disputado: ele serve ao ventilador **ou** ao segundo contato
> da chave AUTO/MANUAL, nunca aos dois. Se você ligar
> `CHAVE_DOIS_CONTATOS 1` com `VENTILADOR 1`, o firmware se recusa a
> compilar e diz exatamente isso. É de propósito: melhor parar na
> compilação do que descobrir na bancada.

### Os pinos que você não deve usar

| GPIO | Por quê |
|---|---|
| 12 | pino de *strapping*: se estiver em nível alto no boot, o ESP32 tenta subir em 1,8 V e não liga. **Deixe desconectado.** |
| 2 | só saída, e já tem o LED da placa |
| 15 | *strapping*: tem de estar alto no boot |
| 6 a 11 | ligados à memória flash interna |
| 0 | *strapping*: é o botão BOOT |

E a regra que mais custa tempo a quem não sabe: **os GPIO 0, 2, 4, 12, 13,
14, 15, 25, 26 e 27 são do ADC2, e o ADC2 não funciona com o Wi-Fi
ligado.** Por isso o pH está no GPIO 36, que é ADC1. Se um dia você mudar o
pH de pino, tem de ser para 32, 33, 34, 35, 36 ou 39 — e nenhum outro.

## Os resistores, um por um

São apenas seis tipos, e cada um resolve um problema específico.

### Divisor 1 kΩ / 2,2 kΩ — duas vezes

![Como montar o divisor](/home/claude/doc/img/divisor.png)

O AJ-SR04M e o módulo de pH funcionam em 5 V e entregam sinal de até
5 V. O ESP32 trabalha em 3,3 V e não tolera 5 V na entrada: aplicar
5 V direto num GPIO queima o pino, e às vezes o chip.

O divisor resolve com dois resistores:

```
sinal do sensor (5 V) ---[ 1 kΩ ]---+--- GPIO do ESP32
                                    |
                                [ 2,2 kΩ ]
                                    |
                                   GND
```

A tensão que chega ao pino é 5 × 2,2 / 3,2 = **3,44 V**, dentro do que o
pino aguenta.

Monte os dois: **ECHO (GPIO 34)** e **pH (GPIO 36)**.

> **O fluxímetro é a exceção e não leva este divisor.** A saída dele é a
> coletor aberto, com pull-up interno de 10 kΩ, e o divisor em série
> derrubaria o sinal para 0,83 V — sem pulso nenhum. Ele leva um único
> resistor de 15 kΩ para o GND; veja a seção do YF-S201C.

> **Não pule nenhum dos dois, mesmo que "funcione sem".** Funciona por um tempo. O
> pino degrada e um dia a leitura começa a vagar sem motivo aparente —
> sintoma que leva horas para diagnosticar, porque parece defeito de
> sensor.

### Pull-up 4,7 kΩ — o barramento 1-Wire

![DS18B20 e o pull-up](/home/claude/doc/img/ATO_Ligacao_DS18B20.png)

O DS18B20 conversa por um fio só, e esse fio precisa ser mantido em nível
alto por um resistor. Sem ele o sensor simplesmente não responde — o
firmware acusa `ALT_SENSOR` e não há o que depurar no código.

```
DS18B20 dados (GPIO 17) ---[ 4,7 kΩ ]--- 3V3
```

Use **4,7 kΩ**, não 10 kΩ. Com cabo longo — e o do DS18B20 à prova d'água
costuma ter um metro — 10 kΩ deixa a borda do sinal lenta demais e a
leitura falha de forma intermitente, que é o pior tipo de falha.

### Pull-up 10 kΩ nos relés — quatro vezes

![O problema do boot nos relés](/home/claude/doc/img/rele_boot.png)

Durante os primeiros milissegundos depois de energizar, antes de o firmware
rodar, os GPIO do ESP32 ficam flutuando. Um módulo de relé ativo em nível
baixo interpreta isso como "ligue" e dá um clique.

Para a sirene, é um susto. Para a bomba de reposição, é água no chão a cada
queda de energia.

```
GPIO do rele ---[ 10 kΩ ]--- 3V3
```

Como os módulos usados são **ativos em nível baixo**, o pull-up para 3V3
mantém a entrada em nível alto — ou seja, relé desligado — até o firmware
assumir o controle. Monte nos quatro: **25, 16, 18 e 23**.

### Pull-up 10 kΩ no GPIO 39

![Ligação dos botões](/home/claude/doc/img/ATO_Ligacao_Botoes.png)

Os botões fecham contra o GND, então cada um precisa de pull-up. Dois deles
(GPIO 14 e 5) usam o pull-up interno do ESP32, ligado por software.

O **GPIO 39 não tem pull-up interno** — nem ele, nem o 34, 35 ou 36. São
pinos de entrada pura. Então o botão ANTERIOR precisa do resistor
externo:

```
GPIO 39 ---[ 10 kΩ ]--- 3V3
    |
 botao ---- GND
```

Sem esse resistor o pino fica flutuando e o display troca de tela sozinho,
aleatoriamente. É um sintoma que parece defeito de firmware e não é.

### 220 Ω nos LEDs — três vezes


![Os três LEDs do painel](/home/claude/doc/img/leds.png)

LED sem resistor em série queima — ou o LED, ou o pino, ou os dois.

```
GPIO ---[ 220 Ω ]--- anodo (+) LED --- catodo (-) --- GND
```

Com 3,3 V e um LED de queda típica 2 V, 220 Ω dão cerca de 6 mA: brilho de
sobra para um painel e bem abaixo do limite de 40 mA do pino. A perna mais
longa do LED é o ânodo, o lado do resistor.

| GPIO | Cor | Significa |
|---|---|---|
| 26 | verde | sistema em AUTOMÁTICO |
| 27 | amarelo | sistema em MANUAL |
| 4 | vermelho | algum alarme |

## Alimentação

![Alimentação do conjunto](/home/claude/doc/img/alimentacao.png)

Fonte de **5 V, 2 A** no mínimo. O ESP32 sozinho consome pouco, mas os
quatro canais do módulo de relé puxam uns 80 mA cada um quando acionados, e
o pico do Wi-Fi transmitindo soma mais.

Três regras:

1. **Não alimente os relés pelo USB do computador.** A porta USB não dá
   conta, e o sintoma é `Brownout detector was triggered` no monitor serial
   — reinício em loop que parece defeito de firmware.
2. **O GND é comum a tudo.** Um único ponto de terra, para onde vão todos
   os negativos: fonte, sensores, relés, LEDs. Terra dividido em dois
   pontos gera leituras erráticas no ADC.
3. **O lado AC dos relés fica isolado.** Os módulos optoacoplados já
   separam eletricamente o 127 V do circuito de controle. Não aproxime a
   fiação AC dos cabos de sinal, e nunca passe os dois pelo mesmo furo da
   caixa.

## Os quatro relés

O módulo é de **quatro canais, optoacoplado, ativo em nível baixo**. Cada
entrada leva o pull-up de 10 kΩ de boot descrito acima.

| Canal | GPIO | Carga | Liga quando |
|---|---|---|---|
| IN1 | 25 | bomba de reposição | falta água e nenhuma trava ativa |
| IN2 | 16 | resistência do aquecedor | temperatura abaixo do setpoint |
| IN3 | 18 | sirene do painel | qualquer alarme, até ser silenciado |
| IN4 | 23 | **ventilador de resfriamento** | temperatura acima do setpoint |

O ventilador e o aquecedor nunca ficam ligados juntos: se o ventilador
liga, o firmware desliga o aquecedor na mesma passagem. Quem tem prioridade
é o ventilador — água quente demais mata mais rápido que água fria demais.

A **bomba de retorno não passa por relé nenhum**. Ela fica direto na
tomada e roda sempre; o ATO só mede a vazão dela, pelo fluxímetro. Não há
nenhum comando sobre ela em todo o firmware, e isso é deliberado: um bug no
ATO não pode parar a circulação do aquário.

## Os sensores, um por um

### AJ-SR04M — nível do sump

![O pad R19](/home/claude/doc/img/ajsr04m_pad_r19.png)

Esta placa tem vários modos de operação, escolhidos por um resistor no pad
**R19**. O projeto usa o modo trigger/echo clássico, que é o pad **vazio**,
como vem de fábrica. Se alguém soldou algo ali, remova.

![Montagem do ultrassônico](/home/claude/doc/img/ultrassonico.png)

O transdutor fica apontado para baixo, acima do sump, fixo. Ele mede a
distância até a água: quanto **menor** a distância, **mais** água tem no
sump. O firmware inverte esse sentido e trabalha em porcentagem.

Duas condições de montagem que determinam se vai funcionar:

- **Mínimo 20 cm de água até o transdutor.** Abaixo disso está na zona
  morta do sensor e a leitura não existe. É o `dist_min_mm` do firmware.
- **Nada no caminho.** Mangueira, borda do sump, cabo pendurado: o eco
  volta do obstáculo e a leitura fica constante, o que é pior do que
  nenhuma leitura, porque não parece erro.

### Boias MD-5210P

![As duas boias](/home/claude/doc/img/boias.png)

Duas boias verticais, de dois fios, que fecham contato contra o GND. Usam
pull-up interno.

| Boia | GPIO | Onde | Quando fecha |
|---|---|---|---|
| HH | 32 | no **aquário**, **acima** da lâmina normal | nível alto: corta e alarma |
| LOW | 33 | no reservatório, no fundo | reservatório vazio: bloqueia a reposição |

A boia HH é a rede de segurança: ela existe para o caso de o ultrassônico
mentir. São dois sensores de princípios físicos diferentes medindo a mesma
coisa — e por isso é improvável que falhem juntos.

**Ela fica no aquário, não no sump.** O sump é interno: aquário e sump são
vasos comunicantes, e o volume total não muda sozinho. Então a única saída
de água, se o nível subir demais, é a borda do aquário — e é lá que a boia
tem de estar. Monte-a 15 a 20 mm acima da lâmina normal da seção de
exibição. Se encostar cedo demais, vai alarmar em toda reposição normal.

### A boia alta diz *duas* coisas

Como as duas medidas são do mesmo volume, o par boia + ultrassônico
distingue dois problemas diferentes:

| Boia do aquário | Nível do sump | O que é | Alarme |
|---|---|---|---|
| fechada | **alto** | entrou água demais no sistema | `NÍVEL ALTO` |
| fechada | **baixo** | o dreno está restrito: perlon e mídias sujos | `FILTRO SUJO` |

No segundo caso a água não está sobrando — ela está **presa no aquário**
porque não consegue descer para o sump. Repor mais água nessa hora
transbordaria o aquário, então o firmware trava a reposição do mesmo
jeito, mas o texto do alarme manda você olhar o filtro, não o
reservatório. Os dois travam até reset manual.

### YF-S201C — vazão do retorno

![O fluxímetro](/home/claude/doc/img/ATO_Ligacao_Fluximetro.png)

Instale na **saída da bomba de retorno**, com a seta do corpo no sentido do
fluxo. Rosca G1/2.

Sinal de 5 V, mas **não leva o divisor 1 k / 2,2 kΩ dos outros sinais**.
A saída dele é a coletor aberto, com um pull-up interno de 10 kΩ para os
5 V, e esse pull-up já faz parte do circuito: pôr o divisor em série daria
5 × 2,2 / (10 + 1 + 2,2) = **0,83 V** no pino — abaixo do limiar, sem
nenhum pulso e sem nenhum defeito visível.

O certo é **um resistor de 15 kΩ do sinal para o GND**, que forma o divisor
com o pull-up que já existe: 5 × 15 / (10 + 15) = 3,0 V. Medido na bancada
com o pull-up real de 9,8 kΩ: **3,02 V**.

O sensor dá **450 pulsos por litro**, valor que está fixo no firmware.

Não instale na linha da bomba de reposição: a reposição liga por poucos
segundos, muitas vezes ao dia, e a vazão instantânea dela não diz nada
útil. A informação de valor está na bomba que roda sempre.

### Módulo de pH

![O eletrodo e o módulo](/home/claude/doc/img/ph.png)

![Capacitor de filtro na alimentação do módulo](/home/claude/doc/img/fluxo_ph_cap.png)

O módulo alimenta em 5 V e entrega tensão analógica. Vai pelo divisor até
o GPIO 36 (VP), que é ADC1.

O eletrodo de vidro é a peça mais delicada do conjunto:

- **Nunca deixe secar.** Fora da água, guarde com a capinha e solução de
  armazenamento (KCl 3 M). Eletrodo seco por alguns dias perde a resposta e
  não volta.
- **Não use água destilada para guardar.** Ela lava os íons da membrana.
- Mergulhe só o bulbo e os primeiros centímetros. O conector não é
  submersível.

A calibração é de dois pontos e está no capítulo de manutenção.

### DS18B20 — temperatura

![O sensor e o modelo à prova d'água](/home/claude/doc/img/ds18b20_modelo.png)

Três fios: vermelho em 3V3, preto em GND, amarelo (ou branco) no GPIO 17,
com o pull-up de 4,7 kΩ.

Alguns módulos à prova d'água chineses trocam as cores. Se o sensor não
responde, meça com o multímetro antes de trocar o sensor: vermelho e preto
invertidos geralmente não queimam nada, mas também não leem.

## OLED SSD1306

![Ligação do display](/home/claude/doc/img/oled.png)

Quatro fios: VCC em 3V3, GND, SDA no 21, SCL no 22. O endereço I²C é
**0x3C** no jumper de fábrica. Se o display não aparecer, há uma chance de
o seu módulo vir em 0x3D — é um jumper soldado na traseira.

O firmware não trava se o display faltar: ele marca `oledOk = false` e
segue controlando o aquário normalmente. Mostrador é conveniência, não
requisito.

## Chave AUTO/MANUAL

![A chave seletora](/home/claude/doc/img/chave.png)

Chave simples, dois terminais, duas posições. Um terminal no GPIO 19, o
outro no GND.

| Posição | Contato | Modo | LED |
|---|---|---|---|
| 1 | fechado (pino em GND) | AUTOMÁTICO | verde |
| 0 | aberto | MANUAL | amarelo |

Note qual lado é a falha segura: **fio rompido lê "aberto", que cai em
MANUAL**, e MANUAL não aciona nada sozinho. A falha vai para o lado barato
por conta própria, sem precisar de código.

> **Se você preferir detectar fio rompido**, existe a montagem alternativa
> com dois contatos: `CHAVE_DOIS_CONTATOS = 1` no firmware, segundo contato
> no GPIO 23, e uma chave de três terminais. Aí nenhum contato fechado
> significa fio partido (`MODO_FALHA`), distinguível de "alguém deixou em
> manual". **Custa o GPIO 23 — o mesmo do ventilador**, então os dois não
> convivem: com `VENTILADOR 1` o firmware se recusa a compilar. A montagem
> padrão é a de um contato.

## Botões

Três botões de pulso, 6 × 6 mm, haste de 3 mm. Cada um fecha contra o GND.

| Botão | GPIO | Função |
|---|---|---|
| ANTERIOR | 39 | tela anterior do display (**pull-up externo 10 kΩ**) |
| PROXIMO | 14 | próxima tela |
| LIGA | 5 | liga a bomba, **só em MANUAL**, enquanto pressionado |

O botão LIGA tem uma trava de segurança no firmware: se ele estiver preso,
com defeito ou com o fio em curto no momento em que o ESP32 liga, a bomba
**não** parte. É preciso soltar o botão uma vez para que ele passe a valer.
Sem isso, um botão travado viraria uma bomba ligada para sempre a cada
queda de energia.

## Conferência antes de energizar

Com a fonte **desligada**, multímetro em continuidade:

- [ ] GND de todos os módulos em continuidade com o GND da fonte
- [ ] nenhuma continuidade entre 5 V e GND (curto)
- [ ] nenhuma continuidade entre 3V3 e GND
- [ ] GPIO 12 sem nada ligado
- [ ] os dois divisores montados: 34 e 36
- [ ] 15 kΩ entre o GPIO 35 e o GND (e **nenhum** divisor nele)
- [ ] 4,7 kΩ entre GPIO 17 e 3V3
- [ ] 10 kΩ entre 3V3 e cada entrada de relé: 25, 16, 18, 23
- [ ] 10 kΩ entre GPIO 39 e 3V3
- [ ] 220 Ω em série com cada LED
- [ ] fiação de 127 V longe dos cabos de sinal, e em furo separado

Com a fonte ligada, multímetro em tensão:

- [ ] 5 V nos trilhos de 5 V
- [ ] 3,3 V no pino 3V3 do ESP32
- [ ] cerca de 3,4 V na saída de cada divisor, com o sensor em repouso
- [ ] cerca de 3,0 V no GPIO 35 com a bomba de retorno parada

Só então ligue o relé da bomba na tomada. O primeiro teste de bomba é com
a chave em MANUAL e o botão LIGA na mão: você controla o tempo, e solta se
algo estranho acontecer.
