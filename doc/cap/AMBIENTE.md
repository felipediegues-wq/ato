# Montar o ambiente de programação do zero

Este capítulo leva um computador novo, sem nada instalado, até o ponto de
compilar o firmware e gravar no ESP32. Serve para Windows, macOS e Linux;
onde houver diferença, ela está marcada.

A ordem importa. O passo zero acontece **no notebook antigo**, enquanto ele
ainda funciona, e é o que garante que a máquina nova vai gerar exatamente o
mesmo binário.

## Passo zero: anotar as versões no notebook antigo

O `platformio.ini` que você usou até hoje pede as bibliotecas por faixa
(`^3.7.0` significa "3.7.0 ou qualquer 3.x mais nova"). Numa instalação
nova, essas faixas resolvem para as versões de **hoje**, que não são as
mesmas de quando o firmware foi escrito e testado. É assim que um projeto
que compilava para de compilar sem ninguém ter mexido numa linha de código.

Então, antes de migrar: abra o projeto no notebook antigo e rode
`pio pkg list`.

> **O `pio` não roda no terminal comum.** No PowerShell normal, ou no
> terminal que o VS Code abre com `Terminal → New Terminal`, o comando
> falha com *"The term 'pio' is not recognized"*. Ele não está no PATH do
> Windows: existe só dentro do ambiente Python que a extensão criou.

Três maneiras de chegar lá, da melhor para a que sempre funciona:

**1. O terminal do PlatformIO.** Ícone da formiga (🐜) na barra lateral →
**Quick Access** → **Miscellaneous** → **PlatformIO Core CLI**. Abre um
terminal igual aos outros, mas com o `pio` disponível.

**2. O caminho completo**, no PowerShell que você já tem aberto:

```
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" pkg list
```

**3. Sem CLI nenhuma.** Clique em **Build** (✓) e leia o fim da saída. O
PlatformIO imprime as linhas `PLATFORM:` e `PACKAGES:` — plataforma,
núcleo Arduino e toolchain — e abaixo um bloco `Dependency Graph` com cada
biblioteca e sua versão. É a mesma informação, e não depende de terminal
configurado.

Guarde a saída — foto da tela, arquivo de texto, mensagem para você mesma.
Vale mais do que o resto deste capítulo.

Se o `pio` estiver funcionando, aproveite e rode também

```
pio system info
```

que mostra a versão do próprio PlatformIO e onde ele guarda os pacotes.

Se o notebook antigo já não liga, não é o fim: mais abaixo há um
`platformio.ini` com um conjunto de versões coerente para usar como ponto
de partida.

> **Leve também a pasta de pacotes, se puder.** Em
> `C:\Users\SEUUSUARIO\.platformio` (Windows) ou `~/.platformio` (macOS e
> Linux) está tudo o que o PlatformIO baixou: toolchain, framework,
> bibliotecas. Copiar essa pasta inteira para um pendrive e colocá-la no
> mesmo lugar na máquina nova reproduz o ambiente byte a byte, sem depender
> de nada da internet. São alguns gigabytes.

## O que você precisa ter em mãos

| Item | Observação |
|---|---|
| ESP32-WROOM-32 DevKit V1, 30 pinos | a placa do projeto |
| Cabo USB | tem de ser cabo de **dados**; cabo só de carga não funciona |
| Internet | uns 2 GB de download na primeira compilação |
| Senha de administrador do computador | para instalar o driver |

## 1. Driver USB-serial

O ESP32 não aparece como porta serial sozinho. Entre o chip USB da plaquinha
e o computador existe um conversor, e ele precisa de driver. Há dois
modelos em circulação, e o seu depende de qual placa você comprou.

**Descubra qual é o seu:** olhe o chip quadradinho perto do conector USB,
do lado oposto ao ESP32. Vai estar escrito `CP2102` (Silicon Labs) ou
`CH340` / `CH9102` (WCH). Letra pequena — use a lanterna do celular.

| Chip | Driver | Onde baixar |
|---|---|---|
| CP2102 / CP2102N | CP210x VCP Drivers | site da Silicon Labs, seção "CP210x USB to UART Bridge VCP Drivers" |
| CH340 / CH341 / CH9102 | CH341SER | site da WCH (wch-ic.com), seção de downloads |

No **Windows**, baixe, descompacte e rode o instalador. Reinicie se ele
pedir.

No **macOS**, o driver do CP210x é um pacote `.dmg` normal; o do CH340 pode
exigir autorização em **Ajustes do Sistema → Privacidade e Segurança**,
onde aparece um aviso de "extensão de sistema bloqueada" com um botão
**Permitir**. Depois disso, reinicie.

No **Linux**, os dois drivers já vêm no kernel — não instale nada. Mas o
seu usuário precisa de permissão para usar a porta:

```
sudo usermod -a -G dialout $USER
```

e depois **saia da sessão e entre de novo** (não basta fechar o terminal).
Em distribuições derivadas do Arch, o grupo se chama `uucp`.

**Conferir se funcionou:** ligue o ESP32 no USB e veja se aparece uma porta
nova.

- Windows: Gerenciador de Dispositivos → Portas (COM e LPT) → algo como
  `Silicon Labs CP210x (COM5)`
- macOS: no terminal, `ls /dev/cu.*` → `/dev/cu.usbserial-0001`
- Linux: `ls /dev/ttyUSB*` → `/dev/ttyUSB0`

Se nada aparece, troque o cabo antes de desconfiar do driver. Cabo de carga
é a causa mais comum, de longe.

## 2. Visual Studio Code

Baixe em **code.visualstudio.com** e instale com as opções padrão. No
Windows, deixe marcada a opção de adicionar ao PATH.

Não precisa instalar Python, nem compilador, nem SDK do ESP32 — a extensão
do passo seguinte baixa tudo por conta própria, numa pasta só dela.

## 3. Extensão PlatformIO IDE

No VS Code, ícone de extensões na barra lateral (ou `Ctrl+Shift+X`),
busque **PlatformIO IDE** e instale.

A primeira instalação demora: ela baixa um Python próprio e o núcleo do
PlatformIO. Deixe terminar sem fechar o VS Code — a barra de status mostra
o progresso. No fim ele pede para recarregar a janela.

Quando terminar, aparece um ícone de formiga (🐜) na barra lateral. É o
painel do PlatformIO.

> Se a instalação travar atrás de um firewall corporativo, o PlatformIO
> precisa alcançar `pypi.org` e `dl.registry.platformio.org`. Numa rede
> doméstica isso não é problema.

## 4. Montar a pasta do projeto

A estrutura mínima é esta:

```
ATO/
├── platformio.ini
└── src/
    └── main.cpp
```

Só isso. As senhas e chaves ficam dentro do próprio `main.cpp`, num bloco
de configuração no alto do arquivo — é o passo 6.

Crie a pasta `ATO` onde você preferir — mas **sem acento e sem espaço no
caminho**. `C:\Users\Rejane\Documents\ATO` serve;
`C:\Users\Rejane\Meus Documentos\Projetos de Aquário\ATO` dá erro estranho
de compilação, porque algumas ferramentas do toolchain ainda engasgam com
isso.

Copie o `main.cpp` do projeto para dentro de `src/`. Depois, no VS Code,
**File → Open Folder** e aponte para a pasta `ATO` (a pasta de cima, não a
`src`).

## 5. O `platformio.ini`

Este é o arquivo que amarra tudo. Crie-o com o conteúdo abaixo.

```ini
[env:esp32dev]
platform      = espressif32 @ 7.0.1
board         = esp32dev
framework     = arduino

monitor_speed = 115200
upload_speed  = 921600

; Para gravar pela rede (OTA), comente as duas linhas de cima
; e descomente estas tres:
; upload_protocol = espota
; upload_port     = ato-aquario.local
; upload_flags    = --auth=ato12345

lib_deps =
    esp32async/ESPAsyncWebServer @ 3.12.0
    esp32async/AsyncTCP @ 3.5.0
    adafruit/Adafruit SSD1306 @ 2.5.17
    adafruit/Adafruit GFX Library @ 1.12.6
    adafruit/Adafruit BusIO @ 1.17.4
    paulstoffregen/OneWire @ 2.3.8
    milesburton/DallasTemperature @ 3.11.0

build_flags =
    -DCORE_DEBUG_LEVEL=1
```

**O que mudou em relação ao arquivo antigo, e por quê.** Onde antes havia
`^` (circunflexo), agora há `@` com a versão cravada. O circunflexo é um
convite: "pegue a mais nova do mesmo ramo". Numa máquina nova, isso é
exatamente o que você não quer. E a linha `platform = espressif32`, sem
versão, era a mais arriscada de todas — ela definia qual núcleo
Arduino-ESP32 seria usado, e um salto de núcleo quebra código que compilava
sem problema.

**Estas não são versões escolhidas no catálogo: são as que o `pio pkg list`
do passo zero encontrou instaladas na máquina que funciona.** É por isso
que o passo zero vem antes de tudo.

| Pacote | Fixado | Era pedido como | O que é |
|---|---|---|---|
| espressif32 | **7.0.1** | `espressif32` (sem versão!) | traz o núcleo Arduino-ESP32 **2.0.17** |
| ESPAsyncWebServer | **3.12.0** | `^3.7.0` | servidor da página web |
| AsyncTCP | **3.5.0** | `^3.3.2` | o par do servidor acima |
| Adafruit SSD1306 | **2.5.17** | `^2.5.13` | driver do OLED I²C |
| Adafruit GFX | **1.12.6** | `^1.11.11` | base de desenho do SSD1306 |
| Adafruit BusIO | **1.17.4** | `^1.16.2` | camada I²C/SPI que o GFX usa |
| OneWire | 2.3.8 | `^2.3.5` | barramento do DS18B20 |
| DallasTemperature | 3.11.0 | `^3.11.0` | leitura do DS18B20 |

Olhe a coluna do meio. Em seis dos oito pacotes a versão instalada **não é**
a que o arquivo parecia pedir: o `^3.7.0` do ESPAsyncWebServer já tinha
virado 3.12.0, o `^1.16.2` do BusIO já tinha virado 1.17.4. O projeto foi
andando de versão sozinho, a cada instalação, sem ninguém decidir nada — e
numa máquina nova continuaria andando. É exatamente isso que o `@` impede.

Junto com a plataforma 7.0.1 vêm, amarrados por ela, o
`framework-arduinoespressif32 3.20017` (o núcleo 2.0.17), o
`toolchain-xtensa-esp32 8.4.0+2021r2-patch5` e o `tool-esptoolpy 2.41100.0`.
Não precisam ser fixados à mão: a versão da plataforma já determina os três.

> **Sobre atualizar depois.** Há versões mais novas de algumas coisas — o
> ESPAsyncWebServer saiu em 3.12.1, a plataforma em 7.1.0 (mesmo núcleo
> 2.0.17), e o DallasTemperature deu um salto de ramo para 4.0.6. Nenhuma
> é necessária aqui. Se um dia quiser subir, suba **uma por vez**, compile,
> grave, e deixe o aquário rodando alguns dias antes de mexer na seguinte.
> Subir oito de uma vez e descobrir que não compila mais é uma tarde
> perdida; subir uma e descobrir é um minuto.

## 6. Preencher as credenciais no `main.cpp`

Todas as senhas e chaves estão nas primeiras cem linhas do `main.cpp`, em
blocos comentados. Abra o arquivo e preencha o que for seu. O que vem no
projeto são valores de exemplo: o firmware **compila do mesmo jeito** com
eles, só não conecta em nada.

**Rede local** (seção 1 do arquivo, perto da linha 42):

```cpp
#define WIFI_SSID     "SUA_REDE_WIFI"      // <- troque
#define WIFI_SENHA    "SUA_SENHA_WIFI"     // <- troque
#define HOSTNAME      "ato-aquario"        // http://ato-aquario.local
#define OTA_SENHA     "ato12345"           // <- troque
```

Logo abaixo está a rede de emergência. Se o Wi-Fi da casa não conectar em
20 segundos, o ESP32 cria uma rede própria e você acessa a página pelo
celular em `http://192.168.4.1`:

```cpp
#define AP_SSID       "ATO-Aquario"
#define AP_SENHA      "aquario123"         // <- troque
```

**Telegram** (seção 1b). Deixe `TG_ATIVO` em `0` até ter o token em mãos —
com os valores de exemplo e `TG_ATIVO` em `1` o firmware fica tentando
conectar sem conseguir:

```cpp
#define TG_ATIVO      0                    // 1 depois de preencher
#define TG_TOKEN      "COLE_AQUI_O_TOKEN_DO_BOTFATHER"
#define TG_CHAT_ID    "COLE_AQUI_O_SEU_CHAT_ID"
#define TG_VERIFICAR_CERT 1                // NÃO mexa
```

`TG_VERIFICAR_CERT` fica em `1`. Em `0`, qualquer um no meio do caminho
consegue se passar pelo Telegram e mandar comando para o seu aquário.

**Histórico** (seção 1c). Uma chave só escolhe o destino:

```cpp
#define LOG_DESTINO   0     // 0 = desligado
                            // 1 = planilha do Google
                            // 2 = Supabase  <- o que o Grafana lê
```

Para o Supabase, com `LOG_DESTINO` em `2`:

```cpp
#define SB_URL        "https://SEUPROJETO.supabase.co"
#define SB_TABELA     "aquario"
#define SB_ANON       "COLE_AQUI_A_CHAVE_ANON"
```

A chave é a **`anon` public**, que aparece em Project Settings → API.
Nunca a `service_role`: a `anon` só consegue inserir na tabela do aquário,
porque a política de segurança no banco só permite isso; a `service_role`
ignora todas as políticas e daria acesso total ao banco a quem a tivesse —
e esse aparelho fica numa tomada atrás do aquário.

> **Se você versionar o projeto no Git algum dia**, lembre que os segredos
> estão dentro do `main.cpp`, que é justamente o arquivo que você vai
> querer versionar. Antes do primeiro commit, troque os valores de volta
> pelos de exemplo, ou torne o repositório privado. Não existe
> `.gitignore` que resolva isso.

## 7. Primeira compilação

Na barra de status azul, embaixo, há um ✓ (Build). Clique, ou use
`Ctrl+Alt+B`.

A primeira vez demora **de cinco a vinte minutos** e baixa perto de 2 GB:
toolchain xtensa, framework Arduino, as sete bibliotecas. Parece travado em
vários momentos; não está. Compilações seguintes levam poucos segundos.

No fim tem de aparecer, em verde:

```
================= [SUCCESS] Took 123.45 seconds =================
```

e, acima, as duas linhas que interessam de verdade:

```
RAM:   [==        ]  XX.X% (used ..... bytes from 327680 bytes)
Flash: [=======   ]  XX.X% (used ...... bytes from 1310720 bytes)
```

Anote esses dois números. Eles são a sua linha de base: se um dia uma
alteração fizer a Flash saltar de 70% para 95%, você vai querer saber que
foi aquela alteração.

## 8. Gravar pelo USB

Ligue a placa, confirme que a porta apareceu (passo 1) e clique na seta →
(Upload), ou `Ctrl+Alt+U`.

O PlatformIO acha a porta sozinho na maioria dos casos. Quando não acha, ou
quando há mais de um aparelho USB-serial ligado, acrescente ao
`platformio.ini`:

```ini
upload_port  = COM5          ; Windows
; upload_port = /dev/ttyUSB0           ; Linux
; upload_port = /dev/cu.usbserial-0001 ; macOS
monitor_port = ${env:esp32dev.upload_port}
```

Durante a gravação aparece:

```
Connecting........_____
```

Se os pontinhos não param e termina em
`Failed to connect to ESP32: Timed out waiting for packet header`, a placa
não entrou em modo de gravação. Segure o botão **BOOT** da plaquinha,
clique em Upload, e só solte o BOOT quando a barra de porcentagem começar a
andar. Muitas placas fazem isso sozinhas; algumas, não.

No fim:

```
Writing at 0x000XXXXX... (100 %)
Wrote ...... bytes
Hash of data verified.
Leaving...
Hard resetting via RTS pin...
```

## 9. Monitor serial

Ícone de tomada na barra de status, ou `Ctrl+Alt+S`. Abre em 115200, que é
o que está no `monitor_speed`.

Se aparecer lixo (`ÿÿÿ` ou caracteres aleatórios), a velocidade está
errada. Se aparecerem algumas linhas ilegíveis **só no começo** e depois
tudo normal, está certo: o ESP32 imprime o cabeçalho do boot a 74880 baud,
numa velocidade diferente, e não há como ler as duas ao mesmo tempo.

Para sair do monitor: `Ctrl+C`.

O monitor usa a mesma porta da gravação, então **feche o monitor antes de
gravar** — senão dá "porta ocupada". O PlatformIO normalmente cuida disso,
mas não sempre.

## 10. Gravar pela rede (OTA)

Depois da primeira gravação por USB, o ESP32 passa a aceitar firmware pela
rede local. É o que você vai usar no dia a dia: não precisa tirar a caixa
de trás do aquário.

No `platformio.ini`, comente o bloco de USB e descomente o de OTA:

```ini
; monitor_speed = 115200
; upload_speed  = 921600
upload_protocol = espota
upload_port     = ato-aquario.local
upload_flags    = --auth=ato12345
```

A senha em `--auth` tem de ser a mesma do `OTA_SENHA` no
`credenciais.h`.

Se `ato-aquario.local` não resolver (acontece em algumas redes com Windows,
que depende do serviço Bonjour), use o IP no lugar do nome. O IP aparece no
monitor serial no boot e também na página web do ATO.

Duas regras do OTA:

1. O computador tem de estar na **mesma rede Wi-Fi** do ESP32. Pela
   internet não funciona, e é bom que não funcione.
2. Se o firmware novo tiver um defeito que impeça o Wi-Fi de subir, você
   perde o OTA e precisa do cabo. Por isso: compile, confira o SUCCESS,
   e só então grave.

## 11. Quando não funciona

| Mensagem ou sintoma | Causa | O que fazer |
|---|---|---|
| `Error: Please specify 'upload_port'` | porta não detectada | confira o driver; acrescente `upload_port` à mão |
| `Failed to connect to ESP32: Timed out waiting for packet header` | não entrou em modo de gravação | segure BOOT durante o Upload |
| `A fatal error occurred: Could not open COM5, the port doesn't exist` | monitor serial aberto, ou cabo solto | feche o monitor (`Ctrl+C`) |
| `Permission denied: '/dev/ttyUSB0'` | Linux, sem grupo | `sudo usermod -a -G dialout $USER` e relogar |
| `The term 'pio' is not recognized` | terminal comum, sem o ambiente do PlatformIO | use o **PlatformIO Core CLI** (passo zero) |
| `fatal error: ESPAsyncWebServer.h: No such file or directory` | bibliotecas não baixaram | confira a internet e rode `pio pkg install` |
| Texto ilegível no monitor | velocidade errada | 115200 |
| Compila, grava, e o ESP32 fica reiniciando | quase sempre ligação, não código | veja o capítulo de ligações; confira GPIO 12, que tem de ficar livre |
| `Brownout detector was triggered` no boot | alimentação insuficiente | fonte de 5 V com 2 A; não alimente os relés pelo USB |
| A página web não abre | Wi-Fi não subiu | monitor serial mostra o motivo; confira SSID e senha no alto do `main.cpp` |
| Conectou na rede `ATO-Aquario` em vez da sua | o Wi-Fi da casa não respondeu em 20 s | é o modo de emergência; confira SSID e senha |
| Tudo funcionava e parou depois de atualizar bibliotecas | versões mudaram | volte ao `platformio.ini` fixado deste capítulo |

## 12. Antes de desmontar o notebook antigo

Lista curta, para não perder nada:

- [ ] saída do `pio pkg list` salva
- [ ] saída do `pio system info` salva
- [ ] `main.cpp` copiado — é ele que carrega as senhas já preenchidas
- [ ] `platformio.ini` antigo copiado (para comparar)
- [ ] pasta `.platformio` copiada, se houver pendrive sobrando
- [ ] `dashboard-ato.json` do Grafana copiado
- [ ] os `.sql` do Supabase copiados
- [ ] os STL e o STEP da caixa copiados
- [ ] token e chat ID do Telegram anotados
- [ ] URL e chave `anon` do Supabase anotados

A calibração do pH **não** está no computador: ela mora na NVS do ESP32, e
sobrevive a regravação porque o `CFG_VERSAO` no firmware continua em 4.
Trocar de notebook não mexe nisso. Só mexeria se alguém alterasse esse
número no código — e aí a calibração se perde e precisa ser refeita com as
soluções padrão.
