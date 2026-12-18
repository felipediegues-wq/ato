"""Figura das boias de segurança, no estilo do caderno de ligações.

Substitui a versão antiga, que punha a boia alta no sump. Ela foi para o
AQUÁRIO, e o motivo precisa aparecer no desenho: num sump interno o volume
total não muda sozinho, então exibição e sump são vasos comunicantes. É esse
par que deixa o firmware distinguir "entrou água demais" de "o dreno está
restrito".

Os fios saem todos pela parte de cima, em três faixas separadas, para que
nenhum atravesse água ou rótulo.

Os números de GPIO são lidos do main.cpp, nunca digitados aqui.
"""
import os
RAIZ = os.environ.get('ATO_DOC',
    os.path.join(os.path.dirname(os.path.abspath(__file__)),
                 '..')) + '/'
import re
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Rectangle

FW    = RAIZ + '../firmware/src/main.cpp'
SAIDA = RAIZ + 'img/boias.png'

TINTA = '#1B2B33'
VERDE = '#1C7A4F'
VERM  = '#C2410C'
PRETO = '#2B3942'
PAD   = '#D9A441'
AGUA  = '#7FC4DD'
AGUA2 = '#2E8BB0'
VIDRO = '#E8F2F6'
CINZA = '#9AA7AE'


def pino(nome, padrao):
    s = open(FW, encoding='utf-8').read()
    m = re.search(r'#define\s+%s\s+(\d+)' % nome, s)
    return int(m.group(1)) if m else padrao


G_HH, G_LOW = pino('PIN_BOIA_HH', 32), pino('PIN_BOIA_LOW', 33)

fig, ax = plt.subplots(figsize=(11.2, 7.1), dpi=118)
ax.set_xlim(0, 11.2); ax.set_ylim(0, 7.1); ax.axis('off')

# Faixas horizontais dos fios, bem acima dos vasos: nenhum fio cruza agua
# nem rotulo. A folga ate os titulos e de proposito.
F_GND, F_HH, F_LOW = 5.42, 5.86, 6.30


def boia(x, y_base, altura_haste):
    """Boia vertical: cabeça fixa em cima, flutuador na haste."""
    ax.add_patch(Rectangle((x - 0.25, y_base + altura_haste), 0.5, 0.24,
                           fc='#8795A0', ec=TINTA, lw=1.1))
    ax.plot([x, x], [y_base, y_base + altura_haste], color='#8795A0', lw=1.8)
    ax.add_patch(Rectangle((x - 0.2, y_base), 0.4, 0.21,
                           fc='#2B5C86', ec=TINTA, lw=1.1))
    return y_base + altura_haste + 0.24          # topo, de onde saem os fios


# ------------------------------------------------------------------ ESP32
ax.add_patch(FancyBboxPatch((0.4, 1.35), 1.9, 2.8, boxstyle='round,pad=0.05',
             fc='#F2F6F8', ec=TINTA, lw=1.3))
ax.text(1.35, 4.33, 'ESP32', ha='center', fontsize=12, weight='bold',
        color=TINTA)
PADS = ((3.55, f'D{G_HH}', VERDE, 2.74, F_HH),
        (2.75, f'D{G_LOW}', VERDE, 2.95, F_LOW),
        (1.85, 'GND',       PRETO, 3.16, F_GND))
for y, nome, cor, xv, faixa in PADS:
    ax.add_patch(Rectangle((2.3, y - 0.09), 0.3, 0.18, fc=PAD, ec='none'))
    ax.text(2.18, y, nome, ha='right', va='center', fontsize=10.5,
            weight='bold', color=TINTA)
    ax.plot([2.6, xv], [y, y], color=cor, lw=2)
    ax.plot([xv, xv], [y, faixa], color=cor, lw=2)

# ============================================================ o aquário
AX0, AX1, AY0, AY1 = 3.45, 7.35, 1.05, 4.45
DIV = 6.05
ax.add_patch(Rectangle((AX0, AY0), AX1 - AX0, AY1 - AY0, fc=VIDRO,
                       ec=TINTA, lw=1.6))
ax.text(AX0, AY1 + 0.22, 'AQUÁRIO', fontsize=11.5, weight='bold',
        color=TINTA)

NIVEL, SUMP = 3.62, 2.80
ax.add_patch(Rectangle((AX0 + 0.06, AY0 + 0.06), DIV - AX0 - 0.06,
                       NIVEL - AY0 - 0.06, fc=AGUA, ec='none'))
ax.plot([AX0 + 0.06, DIV], [NIVEL, NIVEL], color=AGUA2, lw=2.2)
ax.add_patch(Rectangle((DIV, AY0 + 0.06), 0.11, NIVEL - AY0 - 0.1,
                       fc='#C3D2D9', ec=TINTA, lw=1.1))
ax.add_patch(Rectangle((DIV + 0.11, AY0 + 0.06), AX1 - DIV - 0.17,
                       SUMP - AY0 - 0.06, fc=AGUA, ec='none'))
ax.plot([DIV + 0.11, AX1 - 0.06], [SUMP, SUMP], color=AGUA2, lw=2.2)

ax.text((AX0 + DIV) / 2 - 0.5, AY0 + 0.26, 'exibição', ha='center',
        fontsize=9.5, weight='bold', color=TINTA)
ax.text((DIV + AX1) / 2 + 0.04, AY0 + 0.26, 'sump', ha='center',
        fontsize=9.5, weight='bold', color=TINTA)
ax.annotate('vertedouro', xy=(DIV + 0.14, 3.30), xytext=(DIV + 0.42, 3.22),
            fontsize=8.5, color=CINZA, ha='left', va='center',
            arrowprops=dict(arrowstyle='->', color=CINZA, lw=1))

# ---- boia alta, na seção de exibição, acima da lâmina normal
BX = 4.95
topo = boia(BX, NIVEL + 0.14, 0.30)
ax.plot([BX - 0.08, BX - 0.08], [topo, F_HH], color=VERDE, lw=2)
ax.plot([BX + 0.08, BX + 0.08], [topo, F_GND], color=PRETO, lw=2)

ax.plot([BX - 0.45, BX + 0.45], [NIVEL + 0.14, NIVEL + 0.14],
        color=VERM, lw=1.2, ls=(0, (3, 2)))

# ---- ultrassônico, sobre o sump
UX = (DIV + AX1) / 2 + 0.04
ax.add_patch(Rectangle((UX - 0.28, AY1 - 0.34), 0.56, 0.22, fc='#44535C',
                       ec=TINTA, lw=1.1))
for dy in (0.14, 0.26, 0.38):
    ax.plot([UX - 0.13, UX + 0.13], [AY1 - 0.34 - dy, AY1 - 0.34 - dy],
            color=CINZA, lw=0.9, ls=':')
ax.text(UX + 0.38, AY1 - 0.27, 'ultrassônico', fontsize=8.5, color=TINTA)

# ============================================================ reservatório
RX0, RX1, RY1 = 8.45, 10.75, 3.55
ax.add_patch(Rectangle((RX0, AY0), RX1 - RX0, RY1 - AY0, fc=VIDRO,
                       ec=TINTA, lw=1.6))
ax.text(RX0, RY1 + 0.22, 'RESERVATÓRIO', fontsize=11.5, weight='bold',
        color=TINTA)
ax.add_patch(Rectangle((RX0 + 0.06, AY0 + 0.06), RX1 - RX0 - 0.12, 1.5,
                       fc=AGUA, ec='none'))
ax.plot([RX0 + 0.06, RX1 - 0.06], [AY0 + 1.56, AY0 + 1.56], color=AGUA2,
        lw=2.2)

LX = (RX0 + RX1) / 2
topo_l = boia(LX, AY0 + 0.42, 1.55)
ax.plot([LX - 0.08, LX - 0.08], [topo_l, F_LOW], color=VERDE, lw=2)
ax.plot([LX + 0.08, LX + 0.08], [topo_l, F_GND], color=PRETO, lw=2)
ax.plot([LX - 0.45, LX + 0.45], [AY0 + 0.52, AY0 + 0.52],
        color=VERM, lw=1.2, ls=(0, (3, 2)))

# -------------------------------------------------- as faixas horizontais
ax.plot([3.16, LX + 0.08], [F_GND, F_GND], color=PRETO, lw=2)
ax.plot([2.74, BX - 0.08], [F_HH,  F_HH],  color=VERDE, lw=2)
ax.plot([2.95, LX - 0.08], [F_LOW, F_LOW], color=VERDE, lw=2)
ax.text(3.35, F_HH + 0.11,  f'D{G_HH} — boia alta do aquário', fontsize=9.5,
        weight='bold', color=VERDE)
ax.text(3.35, F_LOW + 0.11, f'D{G_LOW} — boia do reservatório', fontsize=9.5,
        weight='bold', color=VERDE)
ax.text(3.35, F_GND + 0.11, 'GND comum', fontsize=9.5, weight='bold',
        color=PRETO)

# ------------------------------------------------------------------ notas
L1 = AX0
ax.plot([L1, L1 + 0.3], [AY0 - 0.30, AY0 - 0.30], color=VERM, lw=1.2,
        ls=(0, (3, 2)))
ax.text(L1 + 0.42, AY0 - 0.34,
        'as linhas tracejadas marcam onde cada boia deve fechar:  '
        f'D{G_HH}, 15 a 20 mm acima da lâmina normal da exibição;  '
        f'D{G_LOW}, ainda com água cobrindo a sucção da bomba.',
        fontsize=8.8, color=TINTA)
ax.text(L1, AY0 - 0.60,
        'Vasos comunicantes: o que sai da exibição entra no sump. Por isso o '
        'nível do sump diz se a boia fechou por água demais (sump alto) ou '
        'por dreno restrito (sump baixo).', fontsize=8.8, color=TINTA)
ax.text(L1, AY0 - 0.86,
        'Sem resistor externo: o firmware liga o pull-up interno '
        '(INPUT_PULLUP). A boia não tem polaridade — tanto faz qual fio '
        'vai onde.', fontsize=8.8, color='#6B7B84')

fig.savefig(SAIDA, bbox_inches='tight', facecolor='white')
plt.close(fig)
print(f'boias.png gerado — D{G_HH} no aquário, D{G_LOW} no reservatório')
