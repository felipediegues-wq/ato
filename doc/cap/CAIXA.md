# A caixa do painel

A caixa abriga a interface: o OLED, os três LEDs, a chave AUTO/MANUAL, os
três botões e a sirene. Os relés, a fonte e o ESP32 ficam fora dela, numa
caixa de instalação separada — o painel é só o que a mão e o olho
alcançam.

![O painel montado](/home/claude/doc/img/montagem.png)

## As peças

| Arquivo | O que é | Medidas | Volume |
|---|---|---|---|
| `ATO_painel_base.stl` | corpo da caixa | 118 × 88 × 32 mm | 56,9 cm³ |
| `ATO_painel_tampa.stl` | tampa com os recortes e o texto gravado | 118 × 88 × 8,45 mm | 26,8 cm³ |
| `ATO_painel_letras.stl` | só as letras, para a segunda cor | 93,4 × 64,3 × 0,6 mm | 0,28 cm³ |
| `ATO_painel_trava.stl` | barra que prende o display | 33 × 6 × 2 mm | 0,25 cm³ |

As quatro são sólidos fechados e verificados: `watertight = True`, sem
aresta solta e sem face invertida. Qualquer fatiador aceita sem reparo.

![Vistas da tampa e da base](/home/claude/doc/img/vistas3d.png)

## Para editar no SolidWorks

Os STL são malhas de triângulos: o SolidWorks abre, mas não dá para
arredondar um canto nem mudar uma cota. Para isso existem os STEP, que são
geometria de verdade (B-rep), com faces, arestas e dimensões editáveis.

| Arquivo | Faces | Para quê |
|---|---|---|
| `ATO_painel_tampa.step` | 1731 | a tampa completa, com o texto como geometria |
| `ATO_painel_tampa_sem_texto.step` | 157 | a mesma tampa, sem letras — **use esta para editar** |
| `ATO_painel_base.step` | 45 | a base |
| `ATO_painel_trava.step` | 12 | a trava |

A versão com texto tem 1731 faces porque cada curva de cada letra é uma
face. Ela serve para conferir o resultado; para mexer em cota, a versão sem
texto abre instantaneamente e não atrapalha.

> **STL e STEP saem dos mesmos parâmetros** e são conferidos um contra o
> outro por volume: a tampa fecha com 0,006 % de diferença e a trava com
> 0,000 %. Se um dia os dois divergirem, é sinal de erro de exportação, não
> de projeto.

## Os recortes da tampa

![A tampa, vista de frente](/home/claude/doc/img/caixa_painel.png)

| Recorte | Medida | Quantidade |
|---|---|---|
| Janela do display | 25 × 15 mm | 1 |
| Assento do display (rebaixo interno) | 29 × 29 × 1,2 mm | 1 |
| LEDs | ⌀ 5,2 mm, com flange de ⌀ 7,2 × 1,6 mm | 3 |
| Chave AUTO/MANUAL | 13 × 8 mm, rebaixo 17 × 12 mm | 1 |
| Botões | ⌀ 3,5 mm, com colar interno | 3 |
| Sirene | ⌀ 11,75 mm, anel de 4 mm | 1 |

### A janela do display não é centralizada — de propósito

Esta é a cota que mais custou a acertar, e vale explicar.

A tela do SSD1306 **não** fica no centro da placa. Medindo o módulo: a
placa tem 27,8 mm de altura, o vidro começa a 4,2 mm da borda de cima, tem
22,2 mm de altura, e sobra 1,4 mm embaixo. Ou seja, a tela é deslocada para
baixo em relação ao centro da plaquinha.

Se a janela fosse centralizada no assento, ela cortaria a tela embaixo e
mostraria borda de placa em cima. Então a janela está deslocada **2,0 mm
para cima** dentro do assento de 29 × 29 mm, o que deixa 5 mm de material
entre o topo do assento e o topo da janela — exatamente o que a sua medida
pedia.

### A trava

O display encaixa no assento rebaixado e a barra de 33 × 6 × 2 mm passa por
cima dele, presa por duas farpas nas laterais do canal. Não precisa de
parafuso, não precisa de cola, e sai quando você quiser — basta empurrar a
barra pela abertura de alívio.

Ela foi dimensionada para a soma real: 2,0 mm de vidro mais 1,6 mm de placa,
descontado o rebaixo de 1,2 mm, dá 2,4 mm de altura livre no canal. Com o
chanfro nas faces longas, onde as farpas pressionam.

## Imprimir

### A tampa em duas cores

O `ATO_painel_letras.stl` existe para isso: as letras são 0,6 mm de altura,
gravadas na tampa, e saem como peça separada para você imprimir numa cor
diferente.

**Se a sua impressora tem uma cabeça só**, o jeito é a troca manual de
filamento:

1. Carregue a tampa (`ATO_painel_tampa.stl`) e as letras
   (`ATO_painel_letras.stl`) no fatiador, **sem mover nenhuma das duas** —
   elas já vêm posicionadas uma em relação à outra.
2. Marque os dois objetos e use "mesclar" ou "combinar como peça única"
   (o nome varia: *Merge*, no Cura; *Assemble*, no PrusaSlicer e no
   Orca).
3. Insira uma pausa para troca de cor na altura em que as letras começam.
   Com camada de 0,2 mm, as letras ocupam as três últimas camadas.
4. Imprima, troque o filamento na pausa, continue.

**Se a sua impressora tem múltiplos materiais**, atribua um material a cada
objeto e pronto.

**Se você não quer duas cores**, imprima só a tampa: o texto fica gravado
em relevo de 0,6 mm e se lê bem, principalmente com luz de lado. As letras
mais estreitas têm 2,8 mm de altura, o que é legível em relevo.

### Parâmetros sugeridos

| Parâmetro | Valor | Por quê |
|---|---|---|
| Material | PETG ou ABS | fica perto de água salgada; PLA empena com umidade e calor |
| Camada | 0,2 mm | 0,16 mm se quiser as letras mais nítidas |
| Paredes | 3 | os encaixes precisam de rigidez |
| Preenchimento | 20 % | não é peça estrutural |
| Suporte | **nenhum** | as peças foram desenhadas sem vão para baixo |
| Orientação | como vem no arquivo | a tampa com a face externa para baixo |

A tampa imprime com a face de fora na mesa. Isso deixa o acabamento bom
justamente onde se vê, e os colares dos botões crescem para cima, sem
precisar de suporte.

### A trava e as letras

Peças minúsculas. Imprima as duas junto com a tampa, no mesmo trabalho, ou
guarde-as para uma impressão só delas — mas aí use *brim*, senão soltam da
mesa.

## Montar

Ordem que funciona:

1. **Display primeiro.** Encaixe no assento pelo lado de dentro, confira
   que o vidro aparece inteiro pela janela, e empurre a trava no canal.
2. **LEDs.** Entram pelo lado de dentro; a flange de 7,2 mm encosta no
   fundo do rebaixo e a cabeça de 5 mm atravessa. Se estiver apertado,
   passe uma broca de 5,2 mm sem furadeira, girando na mão.
3. **Chave.** O recorte de 13 × 8 mm é justo de propósito: a chave prende
   por pressão. Entra pelo lado de fora.
4. **Botões.** A haste de 3 mm passa pelo furo de 3,5 mm e o corpo de
   6 × 6 mm fica retido pelo colar interno.
5. **Sirene.** Pelo lado de dentro, no anel de 11,75 mm.
6. **Fiação.** Deixe folga: você vai querer abrir a caixa depois.
7. **Tampa na base.** Encaixe por lip de 4 mm, com 0,3 mm de folga. Se
   estiver duro, lixe o lip levemente — não force, porque o canto tem raio
   de 4 mm e trinca.

Os furos de passagem dos cabos estão na parede de baixo da base, longe dos
recortes do painel.

## Se alguma medida não servir

Todas as cotas vêm de um arquivo de parâmetros. Mudar a janela do display,
o diâmetro dos botões ou a posição dos LEDs é mudar um número e gerar os
STL de novo — e existe um verificador que recusa combinações impossíveis,
como um pilar de encaixe invadindo a janela do display, que foi exatamente
o erro que ele pegou na revisão 2.

Peça a alteração com a medida nova. Os quatro STL e os quatro STEP saem
juntos, conferidos.
