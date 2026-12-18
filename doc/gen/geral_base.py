"""Diagrama geral de ligações do ATO — tudo numa figura só.

Os números de GPIO são LIDOS dos #define do main.cpp, nunca digitados aqui.
Se o firmware mudar um pino, o desenho muda junto; não há como divergirem.

É um esquema FUNCIONAL: os pinos aparecem agrupados por função, não na ordem
física da placa. A ordem física já está em 00_pinagem_rev9.png, e as duas
figuras se complementam — uma diz o que liga onde, a outra diz onde fica o
pino na régua.
"""
import os
RAIZ = os.environ.get('ATO_DOC',
    os.path.join(os.path.dirname(os.path.abspath(__file__)),
                 '..')) + '/'
import re
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.patches import FancyBboxPatch, Rectangle, Circle, Polygon

FW = RAIZ + '../firmware/src/main.cpp'


def opcao(nome, padrao=1):
    s = open(FW, encoding='utf-8').read()
    m = re.search(r'#define\s+%s\s+(\d+)' % nome, s)
    return int(m.group(1)) if m else padrao

# ---------------------------------------------------------------- paleta ---
TINTA   = '#16222B'
PAPEL   = '#FFFFFF'
BLOCO   = '#F4F7F8'
BORDA   = '#9FB0B8'
V5      = '#C62828'      # 5 V
V33     = '#E08A1E'      # 3,3 V
GND     = '#263238'      # terra
SINAL   = '#1D6F99'      # digital
SENSOR  = '#1C7A4F'      # sensor
I2C     = '#7B3FA0'      # barramento do display
AC      = '#8D3B1F'      # 127 V
CINZA   = '#6E7F88'
PAD     = '#D9A441'


def pinos_do_firmware():
    s = open(FW, encoding='utf-8').read()
    d = {m.group(1): int(m.group(2))
         for m in re.finditer(r'#define\s+(PIN_\w+)\s+(\d+)', s)}
    op = re.search(r'#define\s+CHAVE_DOIS_CONTATOS\s+(\d+)', s)
    if op and op.group(1) == '0':
        d.pop('PIN_CH_MANUAL', None)
    return d


P = pinos_do_firmware()
G = lambda nome: P[nome]


# ------------------------------------------------------------- desenho -----
class Folha:
    def __init__(self, w, h, dpi=150):
        self.fig, self.ax = plt.subplots(figsize=(w/10, h/10), dpi=dpi)
        self.ax.set_xlim(0, w); self.ax.set_ylim(0, h)
        self.ax.set_aspect('equal'); self.ax.axis('off')
        self.fig.patch.set_facecolor(PAPEL)

    # --- caixas ---
    def bloco(self, x, y, w, h, titulo, linhas=(), cor=BLOCO, ec=BORDA,
              tcor=TINTA, fs=10.5):
        self.ax.add_patch(FancyBboxPatch(
            (x, y), w, h, boxstyle='round,pad=0,rounding_size=1.6',
            fc=cor, ec=ec, lw=1.3, zorder=2))
        self.ax.text(x + w/2, y + h - 4.2, titulo, ha='center', va='center',
                     fontsize=fs, weight='bold', color=tcor, zorder=3)
        for i, ln in enumerate(linhas):
            self.ax.text(x + w/2, y + h - 9.4 - i*4.0, ln, ha='center',
                         va='center', fontsize=8.2, color=CINZA, zorder=3)

    def pad(self, x, y, rot, cor=PAD):
        w, h = (2.6, 1.4) if rot == 'h' else (1.4, 2.6)
        self.ax.add_patch(Rectangle((x-w/2, y-h/2), w, h, fc=cor, ec='none',
                                    zorder=4))

    # --- fios ---
    def fio(self, pts, cor=SINAL, lw=1.9, tracejado=False, z=1):
        p = np.asarray(pts, float)
        self.ax.plot(p[:, 0], p[:, 1], color=cor, lw=lw, zorder=z,
                     solid_capstyle='round', solid_joinstyle='round',
                     ls=(0, (5, 3)) if tracejado else '-')

    def no(self, x, y, cor=SINAL, r=1.0):
        self.ax.add_patch(Circle((x, y), r, fc=cor, ec='none', zorder=5))

    def rotulo(self, x, y, txt, cor=TINTA, fs=8.0, ha='center', va='center',
               fundo=True, peso='normal', rot=0):
        self.ax.text(x, y, txt, ha=ha, va=va, fontsize=fs, color=cor,
                     zorder=6, weight=peso, rotation=rot,
                     bbox=dict(fc=PAPEL, ec='none', pad=1.0) if fundo else None)

    # --- componentes ---
    def resistor(self, x1, y1, x2, y2, valor, cor=TINTA, lado='cima',
                 fs=8.2, corpo=None):
        """Resistor em ziguezague no meio do trecho, com o valor ao lado.

        corpo: comprimento do ziguezague. Em trecho curto ele precisa
        encolher, senao vaza para fora das pontas e vira rabisco.
        """
        p1, p2 = np.array([x1, y1], float), np.array([x2, y2], float)
        d = p2 - p1
        L = np.hypot(*d)
        u = d / L
        n = np.array([-u[1], u[0]])
        corpo = min(9.0, L*0.62) if corpo is None else min(corpo, L*0.9)
        a = p1 + u*(L - corpo)/2
        b = p2 - u*(L - corpo)/2
        self.ax.plot(*zip(p1, a), color=cor, lw=1.9, zorder=3)
        self.ax.plot(*zip(b, p2), color=cor, lw=1.9, zorder=3)
        zz = [a]
        for i in range(6):
            t = a + u*corpo*(i + 0.5)/6
            zz.append(t + n*(1.9 if i % 2 == 0 else -1.9))
        zz.append(b)
        zz = np.array(zz)
        self.ax.plot(zz[:, 0], zz[:, 1], color=cor, lw=1.9, zorder=3)
        m = (a + b)/2 + n*(4.6 if lado == 'cima' else -4.6)
        self.ax.text(m[0], m[1], valor, ha='center', va='center',
                     fontsize=fs, color=cor, zorder=6, weight='bold',
                     bbox=dict(fc=PAPEL, ec='none', pad=0.8))

    def terra(self, x, y, cor=GND, esc=1.0):
        self.ax.plot([x, x], [y, y-2.4*esc], color=cor, lw=1.9, zorder=3)
        for i, l in enumerate((4.6, 3.0, 1.5)):
            yy = y - 2.4*esc - i*1.3*esc
            self.ax.plot([x-l*esc/2, x+l*esc/2], [yy, yy], color=cor,
                         lw=1.9, zorder=3)

    def seta_texto(self, x, y, txt, dx, dy, cor=CINZA, fs=8.0):
        self.ax.annotate(txt, (x, y), (x+dx, y+dy), fontsize=fs, color=cor,
                         ha='center', va='center', zorder=6,
                         arrowprops=dict(arrowstyle='-', lw=0.8, color=cor),
                         bbox=dict(fc=PAPEL, ec='none', pad=1.0))


