# Operação no dia a dia

## O painel

![O painel](/home/claude/doc/img/caixa_painel.png)

### A chave AUTO/MANUAL

| Posição | Modo | LED aceso | O que o sistema faz |
|---|---|---|---|
| 1 | AUTOMÁTICO | verde | repõe água sozinho, pelos setpoints |
| 0 | MANUAL | amarelo | **não repõe nada sozinho** |

Em MANUAL o firmware não toma iniciativa nenhuma quanto à água: não liga a
bomba, não alarma por nível. Ele continua lendo e mostrando tudo, e
continua controlando a temperatura — porque a resistência não obedece a
esta chave, de propósito.

Quem liga a bomba em MANUAL é o botão LIGA.

### Os três botões

| Botão | O que faz |
|---|---|
| ANTERIOR | tela anterior do display |
| PROXIMO | próxima tela |
| LIGA | liga a bomba de reposição **enquanto estiver pressionado**, e só em MANUAL |

O botão LIGA é de ação momentânea: solta, para. Não existe travamento, não
existe "ligado até alguém desligar". É o modo de operar quando você está
ali, de olho no sump.

Em AUTOMÁTICO ele não faz nada.

> **A trava de boot.** Se o botão LIGA estiver preso, com defeito ou com o
> fio em curto no momento em que o ESP32 energiza, a bomba **não** parte: é
> preciso soltar o botão uma vez para que ele passe a valer. Se um dia o
> botão não responder depois de uma queda de energia, aperte e solte uma
> vez — ele volta.

### Os três LEDs

| LED | Aceso significa |
|---|---|
| verde | chave em AUTOMÁTICO |
| amarelo | chave em MANUAL |
| vermelho | **algum alarme ativo** |

O vermelho é o que você quer olhar de longe. Verde e amarelo só dizem onde
está a chave, o que você já vê pela chave.

### A sirene

Soa junto com o LED vermelho, nos alarmes que exigem atenção. O relé dela é
separado dos outros três, então mesmo um alarme que não para nada ainda
consegue fazer barulho.

## As cinco telas do display

Por padrão o display gira as telas a cada 6 segundos. Um toque em qualquer
botão de navegação tira o rodízio e fixa a tela — os botões sempre têm a
palavra final. Um alarme puxa a tela do problema, se `disp_alarme` estiver
em 1.

### Tela 1 — Sump e reposição

```
 52 %
 40-60%  345mm
 bomba OFF
 AUTOMATICO
```

Nível em porcentagem, a faixa de liga/desliga configurada, a leitura crua
em milímetros, o estado da bomba (com os segundos do ciclo atual, se
estiver repondo) e o modo da chave.

Se aparecer `--` no lugar da porcentagem, a leitura do ultrassônico não é
válida.

### Tela 2 — Temperatura

```
 25.4 C
 alvo 25.5
 25.0-26.0
 [=====|===]
 resistencia em repouso
```

Temperatura atual, setpoint perseguido, os dois limiares da histerese, uma
régua gráfica mostrando onde a água está dentro da banda, e se a
resistência está ligada.

### Tela 3 — Aquário (pH e vazão)

```
 pH 8.21
 retorno  880 L/h
 [========= ]
 97% da referencia
```

pH calibrado, vazão instantânea do retorno e a barra da vazão em relação à
referência de rotor limpo. A palavra `FORA` aparece ao lado do pH quando
está fora dos limites de alarme.

### Tela 4 — Boias e entradas

Estado bruto das entradas: boia HH, boia LOW, e o que a chave está lendo.
É a tela de diagnóstico — quando algo não faz sentido, é aqui que você vê
o que o firmware está recebendo de verdade, antes de qualquer
interpretação.

Em MANUAL, ela mostra se o botão da bomba está sendo reconhecido.

### Tela 5 — Rede e saídas

```
 192.168.0.42
 ato-aquario.local
 reposicao off
 aquecedor ON
 telegram  ok
 38 h
```

Endereço IP, nome na rede, estado das duas saídas principais, situação do
Telegram e há quantas horas o ESP32 está de pé.

Se o Wi-Fi da casa não conectou, aparece `ATO-Aquario` e `192.168.4.1`:
é a rede de emergência que o próprio ESP32 criou. Conecte o celular nela
e abra esse endereço.

O campo do Telegram diz `ok` se o último contato foi há menos de 2
minutos, ou os minutos desde o último contato. `off` significa que
`TG_ATIVO` está em 0.

## A página web

Na mesma rede, abra `http://ato-aquario.local` — ou o IP, se o nome não
resolver no seu computador.

![A página no computador](/home/claude/doc/img/painel.png)

![A página no celular](/home/claude/doc/img/mobile.png)

Quatro abas:

| Aba | O que tem |
|---|---|
| Nível | nível, setpoints de liga/desliga, escala do sensor, timeout |
| Água | pH e vazão, com os botões de calibração |
| Temperatura | setpoint, histerese, limites, corte de segurança |
| Sistema | estado geral, display, histórico, comandos |

![Aba Nível](/home/claude/doc/img/aba_nivel.png)

![Aba Água](/home/claude/doc/img/aba_agua.png)

![Aba Temperatura](/home/claude/doc/img/aba_temp.png)

### Os comandos da aba Sistema

| Comando | O que faz |
|---|---|
| **Rearmar** | limpa os alarmes e libera a parada de emergência |
| **Parar** | corta reposição e resistência, e **trava** |
| **Restaurar padrões** | apaga a NVS e volta a tudo de fábrica |
| **Gravar referência de vazão** | grava a vazão atual como rotor limpo |
| **Calibrar pH (ponto baixo / alto)** | grava a leitura crua na solução tampão |

Dois comandos têm recusa inteligente, e vale saber por quê:

**Rearmar** recusa se a boia HH ainda estiver acionada — responde *"Boia HH
ainda acionada. Baixe o nível do sump antes de rearmar."* Rearmar com o
sump cheio seria liberar a bomba para piorar o problema.

**Gravar referência de vazão** recusa se a vazão estiver abaixo de 50 L/h —
*"Vazão muito baixa para servir de referência. A bomba está rodando?"*
Gravar a vazão de uma bomba parada como referência faria o sistema nunca
mais alarmar.

## Os alarmes

São três listas independentes. Uma falha de temperatura não para a água, e
uma falha de água não desliga a resistência.

### Alarmes do ATO

Os dois primeiros vêm da **mesma** boia, a do aquário. O que os separa é o
nível do sump no instante em que ela fecha, e a distinção é o que torna a
boia útil além de "desliga tudo":

- **Sump alto junto com aquário alto** significa água demais no conjunto:
  alguém encheu demais, ou a reposição não parou. É o `NIVEL ALTO`.
- **Sump baixo com aquário alto** não é água sobrando — é água **presa**.
  O dreno está restrito e o aquário não consegue escoar para o sump:
  perlon saturado, mídias entupidas. É o `FILTRO SUJO`, e o que resolve é
  trocar o perlon, não mexer no reservatório.

Os dois param a reposição do mesmo jeito. Repor água com o aquário já alto
transbordaria pela borda em qualquer um dos casos.


| Alarme | Causa | Efeito |
|---|---|---|
| `HH` | boia do aquário fechada **e sump alto** | para a bomba, sirene, **trava** |
| `FILTRO` | boia do aquário fechada **e sump baixo** | para a bomba, sirene, **trava** |
| `RESERVATORIO` | boia LOW: reservatório vazio | bloqueia a reposição |
| `SENSOR` | ultrassônico sem leitura válida | para a bomba |
| `TIMEOUT` | bomba 180 s ligada sem o nível subir | para a bomba, sirene |
| `PARADA` | parada de emergência pedida de fora | corta tudo, **trava** |

### Alarmes de temperatura

| Alarme | Causa | Efeito |
|---|---|---|
| `SENSOR` | DS18B20 sem resposta | desliga a resistência |
| `CORTE` | água acima de 29 °C | desliga e **trava** |
| `NIVEL` | nível baixo demais | bloqueia a resistência |
| `SEM_AQUEC` | 30 min ligada e a água não subiu | avisa; resistência provavelmente queimada |
| `SEM_RESFRIA` | 60 min de ventilador e a água segue 1 °C acima | avisa; ventilador parado ou insuficiente |

### Alarmes de vazão

| Alarme | Causa | Efeito |
|---|---|---|
| `LIMPAR` | vazão abaixo de 80 % da referência | só avisa |
| `CRITICO` | abaixo de 60 % | avisa com mais ênfase |
| `PARADA` | sem pulso nenhum | a bomba de retorno parou |

Nenhum alarme de vazão para a reposição de água. Eles são informação de
manutenção, não intervenção.

### O que "trava" significa

Alarme travado não sai sozinho, nem quando a causa desaparece. Exige
rearme explícito — pela web ou pelo Telegram.

São quatro: `HH`, `FILTRO`, `PARADA` e o corte de temperatura. Todos
significam "algo aconteceu que precisa de um par de olhos humanos antes de
voltar a ligar". A parada remota inclusive sobrevive a reinício: se faltar
luz com o sistema parado, ele volta parado.

## Pelo celular, de fora de casa

Com o Telegram ligado (`TG_ATIVO = 1`), quatro comandos:

| Comando | O que faz |
|---|---|
| `/status` | como está o aquário agora |
| `/parar` | **emergência**: corta reposição e resistência, e trava |
| `/voltar` | libera a parada e rearma os alarmes |
| `/ajuda` | a lista |

Os alarmes chegam sozinhos, no momento em que sobem, sem você pedir.

O capítulo do Telegram tem o passo a passo para ligar isso.

## A rotina que vale ter

**Toda semana**, 30 segundos: olhe se o LED vermelho está apagado e se o
reservatório tem água.

**Todo mês**, dois minutos: abra o Grafana e olhe a curva de vazão. Se
estiver caindo devagar há semanas, agende a limpeza do rotor antes de ela
virar alarme. Olhe também os ciclos de reposição por dia — se o número
subiu muito, está evaporando mais (tempo seco, tampa aberta) ou há
vazamento.

**A cada três meses**: calibre o pH. O eletrodo deriva, e isso é normal.

**Quando limpar o rotor**: grave a referência de vazão nova, pela web, com
a bomba já estabilizada.
