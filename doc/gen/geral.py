"""ATO — diagrama geral de ligações, tudo numa figura só.

Reescrito para a rev. 11: boia alta no AQUÁRIO, 4º relé do ventilador no
GPIO 23 e fluxímetro com UM resistor de 15k para o GND no lugar do divisor
(o módulo já traz um pull-up de 10k para 5 V — o divisor em série derrubava
o sinal para 0,83 V e o ESP32 não via pulso nenhum).

Os números de GPIO são LIDOS dos #define do main.cpp, nunca digitados aqui.
Se o firmware mudar um pino, o desenho muda junto.
"""
import os
RAIZ = os.environ.get('ATO_DOC',
    os.path.join(os.path.dirname(os.path.abspath(__file__)),
                 '..')) + '/'
import sys
sys.path.insert(0, RAIZ + 'gen')
from matplotlib.patches import FancyBboxPatch, Polygon, Circle
from geral_base import (Folha, G, opcao, TINTA, V5, V33, GND, SINAL, SENSOR,
                        I2C, AC, CINZA, PAPEL)

SAIDA = RAIZ + 'img/geral.png'
REV   = 11
VENT  = opcao('VENTILADOR', 1)

W, H = 270.0, 242.0
f = Folha(W, H, dpi=140)
ax = f.ax
CAIXA, BORDA_C, OCRE = '#FDF4E6', '#E0B071', '#9A5B10'

# ============================================================ cabeçalho ====
ax.text(7, 235, 'ATO · diagrama geral de ligações', fontsize=15,
        weight='bold', color=TINTA)
ax.text(7, 228.5, 'Aquário marinho 72 L — reposição automática de água · '
        f'firmware rev. {REV}', fontsize=9, color=CINZA)
ax.text(7, 224, 'os números de GPIO são lidos dos #define do main.cpp: '
        'o desenho não tem como divergir do firmware', fontsize=8, color=CINZA)
for i, (cor, txt) in enumerate(((V5, '5 V'), (V33, '3,3 V'), (GND, 'GND'),
                                (SINAL, 'digital'), (SENSOR, 'sensor'),
                                (I2C, 'I²C'), (AC, '127 V~'))):
    x = 7 + i*15
    f.fio([(x, 218), (x + 5, 218)], cor, lw=2.2)
    ax.text(x + 6.2, 218, txt, fontsize=8, color=cor, va='center')

# ========================================================= alimentação =====
f.bloco(112, 206, 74, 15, 'ALIMENTAÇÃO',
        ('fonte chaveada 5 V / 2 A  ·  o 3,3 V sai do',
         'regulador da própria DevKit'))
Y33, YGND, Y5 = 194.0, 197.5, 201.0
for x, cor in ((127, V5), (149, GND), (171, V33)):
    f.pad(x, 206, 'h', cor)
RAIL = {V5: Y5, GND: YGND, V33: Y33}
for cor, ytopo, xe, xd, ybase, xfonte in ((V5, Y5, 6.0, 264.0, 4.5, 127),
                                          (GND, YGND, 9.5, 260.5, 7.5, 149),
                                          (V33, Y33, 13.0, 257.0, 10.5, 171)):
    f.fio([(xfonte, 206), (xfonte, ytopo)], cor, lw=2.2)
    for tr in ((xe, ytopo, xd, ytopo), (xe, ytopo, xe, ybase),
               (xd, ytopo, xd, ybase), (xe, ybase, xd, ybase)):
        f.fio([tr[:2], tr[2:]], cor, lw=2.2)
    f.no(xfonte, ytopo, cor, r=1.1)
for x, cor, txt in ((6, V5, '5 V'), (9.5, GND, 'GND'), (13, V33, '3,3 V'),
                    (264, V5, '5 V'), (260.5, GND, 'GND'),
                    (257, V33, '3,3 V')):
    ax.text(x, 1.4, txt, fontsize=7.5, color=cor, ha='center', weight='bold')


def alimenta(xb, y, cor, rotulo):
    xr = {V5: 6.0, GND: 9.5, V33: 13.0}[cor]
    f.fio([(xr, y), (xb, y)], cor, lw=1.9)
    f.no(xr, y, cor, r=1.1)
    ax.text(xb + 1.6, y, rotulo, fontsize=7.2, color=cor, va='center',
            zorder=5)


# ============================================================== ESP32 ======
EX, EY, EW, EH = 122.0, 72.0, 55.0, 80.0
ax.add_patch(FancyBboxPatch((EX, EY), EW, EH,
                            boxstyle='round,pad=0,rounding_size=2.0',
                            fc='#1E2A33', ec='#1E2A33', lw=1.3, zorder=2))
ax.text(EX + EW/2, EY + 48, 'ESP32', ha='center', fontsize=13,
        weight='bold', color='white', zorder=3)
ax.text(EX + EW/2, EY + 42, 'WROOM-32 · DevKit V1', ha='center', fontsize=8,
        color='#9FB0B8', zorder=3)

YP = (144, 134, 124, 114, 104, 94, 84)
for y, txt in zip(YP, (f'TRIG · {G("PIN_TRIG")}', f'ECHO · {G("PIN_ECHO")}',
                       f'BOIA HH · {G("PIN_BOIA_HH")}',
                       f'BOIA LOW · {G("PIN_BOIA_LOW")}',
                       f'FLUXO · {G("PIN_FLUXO")}', f'pH · {G("PIN_PH")}',
                       f'1-Wire · {G("PIN_DS18B20")}')):
    f.pad(EX, y, 'v')
    ax.text(EX + 3.4, y, txt, fontsize=8, color='white', va='center', zorder=3)

DIR = [f'{G("PIN_RELE_REPOSICAO")} · RELÉ 1',
       f'{G("PIN_RELE_AQUECEDOR")} · RELÉ 2',
       f'{G("PIN_RELE_SIRENE")} · RELÉ 3']
if VENT:
    DIR.append(f'{G("PIN_RELE_VENTILADOR")} · RELÉ 4')
DIR += [f'{G("PIN_LED_AUTO")} · LED VD', f'{G("PIN_LED_MANUAL")} · LED AM',
        f'{G("PIN_LED_ALARME")} · LED VM']
for y, txt in zip(YP, DIR):
    f.pad(EX + EW, y, 'v')
    ax.text(EX + EW - 3.4, y, txt, fontsize=8, color='white', va='center',
            ha='right', zorder=3)

for x, cor, txt in ((133, V5, 'VIN'), (149.5, GND, 'GND'), (166, V33, '3V3')):
    f.pad(x, EY + EH, 'h', cor)
    ax.text(x, EY + EH - 5, txt, fontsize=8, color='white', ha='center',
            zorder=3)
    f.fio([(x, EY + EH), (x, RAIL[cor])], cor, lw=1.9)
    f.no(x, RAIL[cor], cor, r=1.1)

for x, txt in ((129, f'SDA\n{G("PIN_SDA")}'), (137.6, f'SCL\n{G("PIN_SCL")}'),
               (146.2, f'CHAVE\n{G("PIN_CH_AUTO")}'),
               (154.8, f'ANT\n{G("PIN_BT_ANT")}'),
               (163.4, f'PRÓX\n{G("PIN_BT_PROX")}'),
               (172, f'LIGA\n{G("PIN_BT_BOMBA")}')):
    f.pad(x, EY, 'h')
    ax.text(x, EY + 5.2, txt, fontsize=7.2, color='white', ha='center',
            va='center', zorder=3, linespacing=1.4)

# ================================================== coluna dos sensores ====
CX, CW = 18.0, 50.0
f.bloco(CX, 161, CW, 24, 'AJ-SR04M',
        ("ultrassônico à prova d'água", 'pad R19 VAZIO — modo gatilho',
         'mede o nível do SUMP'))
alimenta(CX, 178, V5, 'VCC 5 V'); alimenta(CX, 173, GND, 'GND')

f.bloco(CX, 135, CW, 24, 'BOIAS MD-5210P',
        ('HH no AQUÁRIO · LOW no reservatório',
         'sem resistor: pull-up interno do ESP32', 'comum → GND'))
alimenta(CX, 139, GND, 'GND')

f.bloco(CX, 109, CW, 20, 'YF-S201C',
        ('vazão da bomba de retorno', 'saída a COLETOR ABERTO',
         'só MEDE — não comanda nada'))
alimenta(CX, 120, V5, 'VCC 5 V'); alimenta(CX, 115, GND, 'GND')

f.bloco(CX, 83, CW, 20, 'MÓDULO pH 0–14',
        ('eletrodo de vidro pelo BNC · saída Po de 0 a 5 V',
         'ADC2 não funciona com WiFi: por isso ADC1'))
alimenta(CX, 94, V5, 'V+ 5 V'); alimenta(CX, 89, GND, 'G')

f.bloco(CX, 57, CW, 20, 'DS18B20',
        ("temperatura, à prova d'água", '3 fios: VDD, DADOS, GND'))
alimenta(CX, 68, V33, 'VDD 3,3 V'); alimenta(CX, 61, GND, 'GND')

# =========================================== coluna de condicionamento =====
DX, DW = 76.0, 26.0


def caixa(y, h, titulo):
    ax.add_patch(FancyBboxPatch((DX, y), DW, h,
                                boxstyle='round,pad=0,rounding_size=1.6',
                                fc=CAIXA, ec=BORDA_C, lw=1.3, zorder=2))
    ax.text(DX + DW/2, y + h - 3.4, titulo, ha='center', fontsize=7.6,
            weight='bold', color=OCRE, zorder=3)


def divisor(y, h, ynode, yfim):
    """1k em série; 2,2k do nó para o GND. A saída sai do nó, à direita."""
    caixa(y, h, 'divisor  5 V → 3,3 V')
    xn = DX + 17
    f.resistor(DX, ynode, xn, ynode, '1 kΩ', fs=7.6, lado='baixo')
    f.no(xn, ynode, SENSOR, r=1.1)
    f.resistor(xn, ynode, xn, yfim, '2,2 kΩ', fs=7.6)
    f.terra(xn, yfim, esc=0.8)
    return xn


# ---- ECHO do ultrassônico -------------------------------------------------
xn = divisor(159, 28, 179, 167)
f.fio([(CX + CW, 179), (DX, 179)], SENSOR, lw=1.9)
f.rotulo(DX - 3, 181, 'ECHO 5 V', SENSOR, fs=7.2, ha='right')
f.fio([(xn, 179), (108, 179), (108, 134), (EX, 134)], SENSOR, lw=1.9)

# ---- TRIG, direto: 3,3 V já dispara --------------------------------------
f.fio([(CX + CW, 183), (72, 183), (72, 190), (112, 190), (112, 144),
       (EX, 144)], SINAL, lw=1.9)
f.rotulo(92, 191.6, 'TRIG — o ESP32 dispara com 3,3 V', SINAL, fs=7.2)

# ---- boias: direto no pull-up interno ------------------------------------
f.fio([(CX + CW, 151), (106, 151), (106, 124), (EX, 124)], SENSOR, lw=1.9)
f.rotulo(72, 152.6, 'HH', SENSOR, fs=7.2)
f.fio([(CX + CW, 145), (104, 145), (104, 114), (EX, 114)], SENSOR, lw=1.9)
f.rotulo(72, 146.6, 'LOW', SENSOR, fs=7.2)

# ---- fluxímetro: UM resistor de 15k, nada de divisor ---------------------
caixa(107, 26, 'só 15 kΩ — sem divisor')
xf = DX + 13
f.fio([(CX + CW, 125), (DX, 125)], SENSOR, lw=1.9)
f.rotulo(DX - 3, 127, 'pulsos 5 V', SENSOR, fs=7.2, ha='right')
f.fio([(DX, 125), (xf, 125)], SENSOR, lw=1.9)
f.no(xf, 125, SENSOR, r=1.1)
f.resistor(xf, 125, xf, 115, '15 kΩ', lado='baixo', fs=7.6)
f.terra(xf, 115, esc=0.8)
f.fio([(xf, 125), (110, 125), (110, 104), (EX, 104)], SENSOR, lw=1.9)
f.seta_texto(xf, 129, 'o módulo já tem pull-up de 10 kΩ para 5 V:\n'
             'o divisor em série daria 0,83 V — sem pulso', 2, 8.5,
             cor=OCRE, fs=7.0)

# ---- pH -------------------------------------------------------------------
xn = divisor(81, 24, 97, 89)
f.fio([(CX + CW, 97), (DX, 97)], SENSOR, lw=1.9)
f.rotulo(DX - 3, 99, 'Po', SENSOR, fs=7.2, ha='right')
f.fio([(xn, 97), (116, 97), (116, 94), (EX, 94)], SENSOR, lw=1.9)

# ---- DS18B20 --------------------------------------------------------------
caixa(55, 22, 'pull-up obrigatório')
xd = DX + 13
f.fio([(CX + CW, 63), (DX, 63)], SENSOR, lw=1.9)
f.rotulo(DX - 3, 65, 'DADOS', SENSOR, fs=7.2, ha='right')
f.fio([(DX, 63), (xd, 63)], SENSOR, lw=1.9)
f.no(xd, 63, SENSOR, r=1.1)
f.resistor(xd, 63, xd, 73, '4,7 kΩ', fs=7.6)
f.fio([(xd, 73), (xd, 79), (13, 79)], V33, lw=1.9)
f.no(13, 79, V33, r=1.1)
f.fio([(xd, 63), (114, 63), (114, 84), (EX, 84)], SENSOR, lw=1.9)

# ============================================= coluna dos acionamentos =====
RX, RW = 198.0, 52.0
NREL = 4 if VENT else 3

f.bloco(RX, 154, RW, 38, 'MÓDULO RELÉ 4 CANAIS',
        ('optoacoplado · entradas ATIVAS EM NÍVEL BAIXO',))
ax.add_patch(FancyBboxPatch((RX + 3, 157), RW - 6, 24,
                            boxstyle='round,pad=0,rounding_size=1.2',
                            fc=CAIXA, ec=BORDA_C, lw=1.1, zorder=3))
ax.text(RX + RW/2, 178.4, 'resistores de boot — 10 kΩ para o 3,3 V',
        ha='center', fontsize=7.2, weight='bold', color=OCRE, zorder=4)
LINHAS = [(173, 144, 183, 'IN1  reposição'), (168, 134, 186, 'IN2  aquecedor'),
          (163, 124, 189, 'IN3  sirene')]
if VENT:
    LINHAS.append((158, 114, 192, 'IN4  ventilador'))
for yr, ypino, xdes, nome in LINHAS:
    f.fio([(EX + EW, ypino), (xdes, ypino), (xdes, yr), (RX + 7, yr)],
          SINAL, lw=1.9)
    f.no(RX + 7, yr, SINAL, r=1.0)
    f.resistor(RX + 7, yr, RX + 27, yr, '', cor=TINTA, corpo=8)
    ax.text(RX + 29, yr, nome, fontsize=7.4, color=SINAL, va='center',
            zorder=5)
for y, cor, txt in ((188, V5, 'VCC 5 V'), (184, GND, 'GND')):
    xr = 264 if cor is V5 else 260.5
    f.fio([(RX + RW, y), (xr, y)], cor, lw=1.9)
    f.no(xr, y, cor, r=1.1)
    ax.text(RX + RW - 1.6, y, txt, fontsize=7.2, color=cor, va='center',
            ha='right', zorder=5)
f.seta_texto(RX + RW/2, 157, 'seguram as entradas em ALTO durante os ~200 ms '
             'de boot,\nquando os GPIO ainda flutuam — sem eles os relés '
             'pulam', 0, -5.0, cor=OCRE, fs=7.0)

cargas = ['• bomba de reposição → contato do relé 1',
          '• resistência do aquecedor → relé 2', '• sirene → relé 3']
if VENT:
    cargas.append('• ventilador de resfriamento → relé 4')
f.bloco(RX, 120, RW, 30, 'CARGAS 127 V~')
for i, t in enumerate(cargas):
    ax.text(RX + 4, 141 - i*4.4, t, fontsize=7.4, color=AC, va='center',
            zorder=3)
ax.text(RX + RW/2, 123.5, 'a bomba de RETORNO não passa por aqui: '
        'vai direto na tomada', ha='center', fontsize=7.0, color=CINZA,
        zorder=3)

f.bloco(RX, 84, RW, 32, 'LEDs DO PAINEL',
        ('cátodo comum no GND · 220 Ω em série com cada um',))
for yr, ypino, xdes, cor, nome in ((101, 104, 183, '#1C7A4F',
                                    'verde · automático'),
                                   (94, 94, 186, '#D9A441',
                                    'amarelo · manual'),
                                   (87, 84, 189, '#C2410C',
                                    'vermelho · alarme')):
    f.fio([(EX + EW, ypino), (xdes, ypino), (xdes, yr), (RX + 3, yr)],
          SINAL, lw=1.9)
    f.resistor(RX + 3, yr, RX + 21, yr, '', cor=TINTA, corpo=8)
    ax.add_patch(Polygon([[RX + 21, yr + 2.2], [RX + 21, yr - 2.2],
                          [RX + 26, yr]], fc=cor, ec=TINTA, lw=0.9, zorder=4))
    f.fio([(RX + 26, yr + 2.6), (RX + 26, yr - 2.6)], TINTA, lw=1.9, z=4)
    ax.text(RX + 29, yr, nome, fontsize=7.2, color=CINZA, va='center',
            zorder=5)

f.bloco(RX, 54, RW, 26, 'SIRENE DO PAINEL',
        ('buzina ativa de 12 mm, ~30 mA',
         'vai no CONTATO do relé 3 — não direto no GPIO,',
         'que não entrega essa corrente'))
ax.add_patch(Circle((RX + RW/2, 59), 3.6, fc='#1E2A33', ec=TINTA, lw=1.0,
                    zorder=4))
ax.add_patch(Circle((RX + RW/2, 59), 1.1, fc='white', ec='none', zorder=5))

# ================================================= fileira de baixo ========
BY, BH = 14.0, 30.0
f.bloco(18, BY, 58, BH, 'DISPLAY OLED',
        ('SSD1306 0,96" · I²C no endereço 0x3C', 'VCC pode ser 3,3 V'))
alimenta(18, 40, V33, 'VCC 3,3 V'); alimenta(18, 35, GND, 'GND')

f.bloco(82, BY, 34, BH, 'CHAVE 0/1',
        ('YCD1-11, 2 terminais', 'fechada = AUTO', 'aberta = MANUAL',
         'pull-up interno do ESP32'))

f.bloco(122, BY, 56, BH, 'BOTÕES DO PAINEL',
        ('micro-switch 6×6 de haste longa',
         'ANT e PRÓX usam o pull-up interno;',
         f'o GPIO {G("PIN_BT_ANT")} do ANT não tem, e leva 10 kΩ'))
for x, nome in ((136, 'ANT'), (150, 'PRÓX'), (164, 'LIGA')):
    ax.text(x, BY + 4, nome, fontsize=7.6, weight='bold', color=TINTA,
            ha='center', zorder=3)

livres = 'GPIO 15 livre' if VENT else 'GPIO 23 e 15 livres'
f.bloco(186, BY, 64, BH, 'O QUE NÃO ESTÁ AQUI')
for i, t in enumerate(('• bomba de RETORNO: tomada direta.',
                       '  O ATO só mede a vazão dela.',
                       f'• {livres} · GPIO 12 não usar',
                       '• todos os GND num ponto só')):
    ax.text(190, 36 - i*4.4, t, fontsize=7.4, color=CINZA, va='center',
            zorder=3)

# -------------------------------- fios da régua de baixo, em faixas --------
f.fio([(137.6, EY), (137.6, 52), (60, 52), (60, BY + BH)], I2C, lw=1.9)
f.rotulo(100, 53.6, 'SCL', I2C, fs=7.2)
f.fio([(129, EY), (129, 49.5), (70, 49.5), (70, BY + BH)], I2C, lw=1.9)
f.rotulo(92, 47.9, 'SDA', I2C, fs=7.2)
f.fio([(146.2, EY), (146.2, 47), (99, 47), (99, BY + BH)], SINAL, lw=1.9)
for x in (154.8, 163.4, 172):
    f.fio([(x, EY), (x, BY + BH)], SINAL, lw=1.9)

# pull-up de 10k do ANT: GPIO entrada-only, sem pull-up interno
f.no(154.8, 66, SINAL, r=1.0)
f.resistor(154.8, 66, 176, 66, '10 kΩ', cor=TINTA, fs=7.6)
f.fio([(176, 66), (183, 66), (183, 10.5)], V33, lw=1.9)
f.no(183, 10.5, V33, r=1.1)
f.seta_texto(154.8, 66, f'GPIO {G("PIN_BT_ANT")}:\neste 10 kΩ é obrigatório',
             24, -14, cor=AC, fs=7.2)

f.fig.savefig(SAIDA, bbox_inches='tight', facecolor=PAPEL)
print(f'geral.png gerado — rev. {REV}, {NREL} relés, VENTILADOR={VENT}')
