# O sistema

O ATO (*automatic top-off*) repõe a água que evapora do sump. Num aquário
marinho isso não é conforto, é química: a evaporação tira água e deixa o
sal, então o nível caindo significa salinidade subindo. Repor à mão uma vez
por dia funciona até a primeira viagem.

Este controlador faz isso sozinho, e aproveita que já está lá para vigiar
mais três coisas: temperatura, pH e a vazão da bomba de retorno.

## A regra que manda em tudo

> **Em qualquer dúvida, a bomba fica desligada.**

Sensor sem resposta, leitura fora de faixa, reservatório vazio, boia de
segurança acionada, fio da chave rompido, tempo de bomba excedido: em todos
esses casos o firmware desliga a bomba e alarma. Nunca o contrário.

A razão é assimétrica. Uma bomba que deixa de repor causa, no pior caso,
salinidade subindo devagar ao longo de dias — você tem tempo de perceber.
Uma bomba que não para esvazia o reservatório dentro do sump, derrama no
chão e dilui o aquário de uma vez. Os dois erros não são do mesmo tamanho,
então o sistema erra sempre para o lado barato.

## O que compõe o sistema

| Função | Peça | Observação |
|---|---|---|
| Cérebro | ESP32-WROOM-32 DevKit V1, 30 pinos | Wi-Fi e dois núcleos |
| Nível do sump | AJ-SR04M ultrassônico à prova d'água | pad R19 **vazio** — modo trigger/echo |
| Segurança de nível alto | boia MD-5210P vertical, no **aquário** | corta e alarma; com o sump baixo, acusa filtro sujo |
| Reservatório vazio | boia MD-5210P vertical, no reservatório | bloqueia a reposição |
| Vazão | YF-S201C G1/2 | na **saída da bomba de retorno** |
| pH | módulo 0–14 com eletrodo de vidro | calibração de dois pontos |
| Temperatura | DS18B20 à prova d'água | resistência e ventilador, cada um num relé |
| Saídas | 4 relés optoacoplados | reposição, resistência, sirene, ventilador |
| Mostrador | OLED SSD1306 0,96" 128×64, I²C | cinco telas |
| Painel | chave 0/1, 3 botões de pulso, 3 LEDs | caixa impressa em 3D |

A bomba de reposição é submersa, 127 V AC, e fica no reservatório de água
doce.

## O que o sistema NÃO comanda

A **bomba de retorno** do sump não passa por relé nenhum. Ela vai direto na
tomada e roda o tempo todo. O fluxímetro só **mede** a vazão dela.

Isso é de propósito. O sump é interno ao aquário: parar o retorno não
causa transbordo, mas também não resolve nada, e um relé a mais seria um
ponto de falha a mais no caminho da circulação — o que de fato mantém o
bicho vivo. O que o fluxímetro faz é outra coisa: ele vê a vazão cair
devagar ao longo de semanas e avisa que o rotor está sujando, antes que a
circulação fique ruim.

## Arquitetura: quem decide o quê

```
    ESP32  (decide tudo, sozinho, offline)
      |
      +-- sensores  -> leitura, mediana, validacao
      +-- reles     -> reposicao, resistencia, sirene
      +-- painel    -> chave, 3 botoes, 3 LEDs, OLED
      |
      +-- rede local  -> pagina web (ajustes e comandos)
      |
      +-- nuvem  (uma tarefa separada, no nucleo 0)
            +-- Telegram  -> avisa e aceita /parar       (dois sentidos)
            +-- Supabase  -> grava uma amostra por vez   (so escreve)
                               |
                               +-- Grafana -> so le e desenha
```

Três coisas que valem gravar:

**O controle é local.** Nada do que o aquário precisa depende de internet.
Cai o Wi-Fi, cai a operadora, cai o Supabase: o ATO continua repondo água e
controlando temperatura exatamente como antes. A nuvem é uma janela, não
um comando.

**A tarefa da nuvem nunca aciona relé.** Ela roda no núcleo 0, separada do
controle, e só sabe ler estado e escrever mensagem. A única exceção é a
parada de emergência, que é um pedido explícito seu, fica travada até
alguém rearmar, e sobrevive a reinício — porque se você parou o sistema de
longe foi porque viu algo errado, e nada deve voltar a ligar sozinho antes
de alguém olhar o aquário.

**Os subsistemas alarmam separados.** Problema de temperatura não para a
reposição de água, e problema de nível não desliga a resistência. São três
listas de alarme independentes (ATO, temperatura, vazão) justamente para
que uma falha não contamine as outras.

A chave AUTO/MANUAL do painel, inclusive, **não** manda na resistência.
Deixar o aquário sem aquecimento porque alguém virou a chave do ATO para
manual seria pior do que o problema que a chave resolve. Quem corta tudo
junto é a parada de emergência remota, que é uma decisão consciente de
quem está olhando.

## Como ler este manual

| Se você quer... | Vá para o capítulo |
|---|---|
| montar o hardware | Montagem e ligações |
| imprimir a caixa do painel | A caixa do painel |
| instalar o ambiente num computador novo | Ambiente de programação |
| entender ou mudar os parâmetros | Configuração do firmware |
| mexer no código | Por dentro do firmware |
| usar o sistema no dia a dia | Operação |
| ver o aquário pelo celular | Acesso remoto pelo Telegram |
| guardar histórico | Histórico no Supabase |
| desenhar gráficos | Gráficos no Grafana |
| calibrar pH, nível e vazão | Manutenção e calibração |
