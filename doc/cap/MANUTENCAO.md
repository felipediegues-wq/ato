# Manutenção e calibração

Três calibrações, e uma delas é obrigatória antes do primeiro uso.

## 1. Escala do nível — obrigatória na instalação

Sem isso, a porcentagem que o sistema mostra não corresponde ao seu sump, e
nada mais funciona direito.

O sensor mede distância até a água. Duas medidas definem a regra de três.

**Com o sump no nível cheio** (o nível em que você quer que ele opere
quando acabou de repor):

1. Abra a aba **Nível** da página web.
2. Leia o valor em milímetros que aparece ao lado da porcentagem.
3. Anote esse número em `dist_100pc`.

**Com o sump no nível vazio** (o nível mais baixo que você aceita antes da
reposição — não o fundo seco):

4. Tire água até chegar lá, ou espere evaporar.
5. Leia o milímetro de novo.
6. Anote em `dist_0pc`.

Grave. A porcentagem passa a fazer sentido: 100 % é o seu cheio, 0 % é o
seu vazio.

> **Dois cuidados.** `dist_100pc` tem de ser **menor** que `dist_0pc` — a
> distância diminui quando a água sobe. E `dist_100pc` não pode ser menor
> que 200 mm, que é a zona morta do AJ-SR04M: se o sensor estiver a menos
> de 20 cm da água no nível cheio, suba o sensor.

Depois da escala, ajuste os setpoints: `liga_pct` em 40 % e `desliga_pct`
em 60 % são um bom começo. Afaste os dois se a bomba estiver ligando com
muita frequência.

## 2. Calibração do pH — a cada três meses

O eletrodo de vidro deriva com o tempo. Isso não é defeito, é a física da
membrana: ela hidrata, envelhece, e a relação entre pH e tensão muda. Três
meses é um intervalo razoável; se você vir o pH medido afastar-se do que um
teste de gotas diz, calibre antes.

### O que você precisa

- solução tampão de **pH 4,00**
- solução tampão de **pH 6,86**
- água destilada ou deionizada, para enxaguar
- papel-toalha

As soluções vêm em sachê ou frasco e custam pouco. Guarde fechadas e não
devolva ao frasco o que já usou.

### O procedimento

1. Tire o eletrodo do aquário. Enxágue bem com água destilada e seque de
   leve com papel-toalha, **sem esfregar** a membrana.
2. Mergulhe na solução de **pH 4,00**. Agite suavemente uma vez e
   **espere estabilizar** — de 30 segundos a 2 minutos. A leitura crua do
   ADC aparece na aba Água; espere ela parar de andar.
3. Clique em **Calibrar ponto baixo**, com `4.00` no campo de pH.
4. Enxágue com água destilada outra vez. Seque de leve.
5. Mergulhe na solução de **pH 6,86**. Espere estabilizar.
6. Clique em **Calibrar ponto alto**, com `6.86` no campo.
7. Enxágue e devolva ao aquário.

O sistema recusa a calibração se a leitura crua estiver fora de faixa
(abaixo de 60 ou acima de 4030) — *"Leitura fora de faixa. Confira o
eletrodo antes de calibrar."* Isso quase sempre significa eletrodo
desconectado, cabo rompido ou módulo sem alimentação.

### Por que 4,00 e 6,86 se o aquário fica em 8,2

Porque são as soluções que se acham. A resposta do eletrodo é linear, e a
reta que passa por dois pontos conhecidos se estende para fora deles. A
precisão na faixa do marinho é um pouco menor do que se você calibrasse em
6,86 e 9,18, mas é suficiente para perceber tendência — que é o que
importa aqui. Se você achar tampão de 9,18, use-o no ponto alto, com
`9.18` no campo.

### Cuidar do eletrodo

| Faça | Não faça |
|---|---|
| guarde sempre molhado, com a capinha e solução KCl 3 M | deixar secar |
| enxágue com água destilada | guardar em água destilada (lava a membrana) |
| mergulhe só o bulbo e os primeiros centímetros | submergir o conector |
| troque a cada 1 a 2 anos | esfregar a membrana |

Eletrodo que secou por alguns dias perde a resposta e não volta. É a causa
mais comum de troca.

## 3. Referência de vazão — quando limpar o rotor

A referência é a vazão com a bomba de retorno **limpa**. Todo o aviso de
"rotor sujando" é relativo a ela.

Depois de limpar o rotor:

1. Monte a bomba e deixe rodar **uns 10 minutos**, até a vazão estabilizar.
2. Abra a aba **Água**.
3. Clique em **Gravar referência de vazão**.

O sistema recusa se a vazão estiver abaixo de 50 L/h — *"Vazão muito baixa
para servir de referência. A bomba está rodando?"*

Grave só depois de limpar, nunca antes. Gravar a referência com o rotor
sujo ensina ao sistema que sujo é o normal, e ele nunca mais vai avisar.

## Limpeza do rotor

A bomba de retorno acumula sedimento e algas no rotor. Em água marinha,
também carbonato.

**Com que frequência:** o sistema diz. Quando a vazão cai abaixo de 80 % da
referência por dois minutos, aparece o aviso. Na prática costuma dar algo
entre dois e quatro meses, dependendo da carga do aquário.

**Como:**

1. Desligue a bomba da tomada.
2. Desmonte o rotor. A maioria das bombas abre com um giro da tampa
   frontal.
3. Deixe de molho em vinagre branco por 30 minutos, ou solução de ácido
   cítrico. Isso dissolve o carbonato.
4. Escove com escova de dente velha, inclusive o eixo e o alojamento.
5. Enxágue bem, monte, ligue.
6. Espere 10 minutos e **grave a referência nova**.

Não use detergente nem produto com amônia. O resíduo vai para o aquário.

## Limpeza do fluxímetro

O YF-S201C também entope, e o sintoma é igual ao de rotor sujo: vazão
caindo. Se você limpou o rotor e a vazão não voltou, o problema é no
fluxímetro.

Desmonte-o da linha, enxágue em sentido contrário ao fluxo, e confirme que
o rotorzinho interno gira livre quando você sopra. Vinagre resolve o
carbonato aqui também.

## Verificação do ultrassônico

Duas vezes por ano, ou quando a leitura ficar estranha:

- **A face do transdutor está limpa e seca?** Gota d'água condensada na
  face atrapalha o eco.
- **Há algo novo no caminho?** Mangueira que você passou, cabo que ficou
  pendurado, equipamento que mudou de lugar. O eco volta do obstáculo e a
  leitura fica travada num valor — que é pior do que não ler, porque não
  parece erro.
- **O sensor está firme?** Se afrouxou e mudou de altura, a escala está
  errada. Recalibre `dist_100pc` e `dist_0pc`.

Teste rápido: ponha a mão a uns 30 cm abaixo do sensor e veja se a leitura
em milímetros muda na tela. Se mudar, o sensor está vivo.

## Teste das boias

A cada seis meses, e é um teste de 30 segundos cada.

**Boia HH (aquário):** com a chave em MANUAL, levante a boia com a mão. O
LED vermelho tem de acender e a sirene soar. Solte, e rearme pela web.

Repare em **qual** alarme apareceu. Com o sump no nível normal o texto é
`NIVEL ALTO`. Se der `FILTRO SUJO` nesse teste, o sump está mais baixo do
que deveria — o que já é o aviso que você queria: cheque o perlon antes de
seguir.

**Boia LOW (reservatório):** deixe o reservatório esvaziar, ou levante a
boia. O sistema tem de bloquear a reposição e avisar.

Boia que não responde ao teste é boia para trocar. Elas são a rede de
segurança do ultrassônico, e rede de segurança que não se testa não é rede
de segurança.

## Teste da resistência e do ventilador

Uma vez por ano: baixe o setpoint abaixo da temperatura atual e confirme
que a resistência desliga; suba acima e confirme que liga. Observe o relé
clicar e o LED do módulo acender.

Para o ventilador é ao contrário, porque a histerese dele é invertida:
baixe o `sp_vent` abaixo da temperatura atual e ele tem de **ligar**; suba
bem acima e ele tem de desligar. Confirme também que, com o ventilador
ligado, a resistência fica desligada — essa prioridade é do firmware, não
da fiação.

Lembre do tempo mínimo de 60 s em cada estado: ele não troca na hora, e
isso não é defeito.

Depois devolva os dois setpoints aos valores normais. Não esqueça.

## Problemas e o que olhar

| Sintoma | Olhe primeiro |
|---|---|
| Nível mostra `--` | face do transdutor; obstáculo no caminho; divisor do GPIO 34 |
| Nível travado num valor | obstáculo fixo no caminho do eco |
| Nível oscilando muito | superfície agitada sob o sensor; ponha um tubo de calma |
| pH marcando absurdo | eletrodo seco ou cabo rompido; recalibre |
| pH derivando devagar | normal; recalibre |
| Temperatura `--.-` | pull-up de 4,7 kΩ; cores do DS18B20 |
| Vazão em zero com a bomba rodando | rotor travado; **o 15 kΩ do GPIO 35** (se alguém pôs o divisor 1 k/2,2 k ali, o pino fica em 0,83 V e não conta pulso) |
| Bomba liga e desliga sem parar | faixa liga/desliga estreita; afaste os dois |
| Bomba dá TIMEOUT sempre | mangueira solta; reservatório vazio; escala errada |
| Display troca de tela sozinho | pull-up de 10 kΩ no GPIO 39 |
| Display apagado, resto funcionando | endereço I²C (0x3C ou 0x3D); fios SDA/SCL |
| Sistema reinicia sozinho | alimentação: fonte de 5 V 2 A, GND comum |
| Relé clica ao energizar | pull-up de 10 kΩ de boot naquele relé |
| Ventilador e resistência ligados juntos | não deveria acontecer: o firmware desliga a resistência. Confira se os dois relés não estão trocados |
| Alarme `FILTRO SUJO` | perlon e mídias saturados: o aquário não escoa para o sump. Troque o perlon e rearme |
| Página web não abre | Wi-Fi; veja a tela 5 do display |
| Telegram calado | `TG_ATIVO`; token e chat ID; tela 5 do display |
| Grafana vazio | `LOG_DESTINO = 2`; veja o capítulo do Grafana |

## Peças de reposição que vale ter em casa

| Peça | Por quê |
|---|---|
| eletrodo de pH | é o que mais morre, e morre sem avisar |
| boia MD-5210P | barata, e é segurança |
| módulo de relé | o contato mecânico desgasta |
| resistores 1 k, 2,2 k, 4,7 k, 10 k, 220 Ω | para refazer um divisor sem esperar entrega |

O ESP32 e os sensores de nível e temperatura duram anos. O eletrodo de pH,
não.
