"""Figura do fluxímetro YF-S201C, no estilo do caderno de ligações.

Substitui a versão antiga, que mostrava o divisor de 1 k / 2,2 kΩ. Aquele
divisor não serve para este sensor: a saída é de coletor aberto e o módulo
já traz um pull-up de 10 kΩ para 5 V. O divisor entrava DEPOIS dele e
derrubava o nível alto para 0,83 V — abaixo do limiar do pino, que nunca
via borda de subida.

Medições de bancada, 08/11/2026: pull-up 9,8 kΩ, 68 Hz com a bomba rodando.

O número do GPIO é LIDO do main.cpp, nunca digitado aqui.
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

FW = RAIZ + '../firmware/src/main.cpp'

TINTA = '#1B2B33'
AZUL  = '#1D6F99'
VERDE = '#1C7A4F'
VERM  = '#C2410C'
CINZA = '#9AA7AE'
PAD   = '#D9A441'
ESCURO = '#1F2A33'
CLARO  = '#CFE0E8'


def pino(nome, padrao):
    s = open(FW, encoding='utf-8').read()
    m = re.search(r'#define\s+%s\s+(\d+)' % nome, s)
    return int(m.group(1)) if m else padrao


GPIO_FLUXO = pino('PIN_FLUXO', 35)

fig, ax = plt.subplots(figsize=(11.2, 5.4), dpi=170)
ax.set_xlim(0, 11.2)
ax.set_ylim(0, 5.4)
ax.axis('off')

# ------------------------------------------------------------------ aviso
ax.text(5.6, 5.08,
        'Este sensor já traz o pull-up: o divisor de 1 k / 2,2 kΩ tem de sair.',
        ha='center', fontsize=11.5, weight='bold', color=VERM,
        bbox=dict(boxstyle='round,pad=0.4', fc='#FDF0E8', ec='none'))

# ------------------------------------------------------------------ ESP32
ax.add_patch(FancyBboxPatch((0.5, 0.75), 2.5, 3.3,
             boxstyle='round,pad=0.05', fc='#F2F6F8', ec=TINTA, lw=1.3))
ax.text(1.75, 4.25, 'ESP32', ha='center', fontsize=12, weight='bold',
        color=TINTA)
for y, nome in ((3.5, 'VIN'), (2.4, f'D{GPIO_FLUXO}'), (1.2, 'GND')):
    ax.add_patch(Rectangle((3.0, y - 0.09), 0.3, 0.18, fc=PAD, ec='none'))
    ax.text(2.88, y, nome, ha='right', va='center', fontsize=10.5,
            weight='bold', color=TINTA)
ax.text(1.75, 0.5,
        f'D{GPIO_FLUXO} = GPIO {GPIO_FLUXO} · entrada-apenas, '
        'sem pull-up interno',
        ha='center', fontsize=8.8, color='#6B7B84')

# ------------------------------------------------------------- o módulo
ax.add_patch(FancyBboxPatch((7.6, 0.95), 3.0, 2.9,
             boxstyle='round,pad=0.05', fc=ESCURO, ec='#0E1820', lw=1.2))
ax.text(9.1, 4.05, 'Módulo YF-S201C', ha='center', fontsize=11.5,
        weight='bold', color=TINTA)
for y, nome in ((3.5, 'V+'), (2.4, 'S'), (1.4, 'G')):
    ax.add_patch(Rectangle((7.3, y - 0.09), 0.3, 0.18, fc=PAD, ec='none'))
    ax.text(7.75, y, nome, ha='left', va='center', fontsize=10,
            weight='bold', color=CLARO)

# ---- o que existe DENTRO do módulo: pull-up de 10 k e o Hall de coletor
#      aberto. É este pull-up que o divisor antigo afogava.
ax.plot([8.25, 8.25], [3.5, 2.95], color='#6E8793', lw=1.6)
ax.plot([7.9, 8.25], [3.5, 3.5], color='#6E8793', lw=1.6)
ax.add_patch(Rectangle((8.11, 2.53), 0.28, 0.42, fc='white', ec=TINTA, lw=1.2))
ax.text(8.52, 2.74, '10 k', ha='left', va='center', fontsize=9.5,
        weight='bold', color=CLARO)
ax.text(8.52, 2.47, 'já vem no módulo', ha='left', va='center', fontsize=8,
        color='#8FA6B2')
ax.plot([8.25, 8.25], [2.53, 2.4], color='#6E8793', lw=1.6)
ax.plot([7.9, 8.25], [2.4, 2.4], color='#C9A227', lw=1.8)
ax.plot([8.25], [2.4], marker='o', ms=5, color='#C9A227')

# Hall: fecha o sinal contra o GND a cada passagem do ímã
ax.plot([8.25, 8.25], [2.4, 2.05], color='#6E8793', lw=1.6)
ax.plot([8.08, 8.42], [1.78, 1.78], color='#8FA6B2', lw=1.6)
ax.plot([8.12, 8.40], [1.78, 2.02], color='#8FA6B2', lw=1.6)
ax.plot([8.25, 8.25], [1.78, 1.4], color='#6E8793', lw=1.6)
ax.plot([7.9, 8.25], [1.4, 1.4], color='#6E8793', lw=1.6)
ax.text(8.55, 1.80, 'Hall — fecha a cada', ha='left', va='center',
        fontsize=8, color='#8FA6B2')
ax.text(8.55, 1.60, 'volta do rotor', ha='left', va='center',
        fontsize=8, color='#8FA6B2')

# ------------------------------------------------------------------ fios
ax.plot([3.3, 7.3], [3.5, 3.5], color=VERM, lw=2)
ax.text(5.3, 3.65, 'vermelho · 5 V', ha='center', fontsize=9.5, color=VERM)

ax.plot([3.3, 7.3], [1.2, 1.2], color='#2B3942', lw=2)
ax.plot([7.3, 7.3], [1.2, 1.4], color='#2B3942', lw=2)
ax.text(4.05, 1.02, 'preto · GND', ha='center', fontsize=9.5, color='#2B3942')

ax.plot([3.3, 7.3], [2.4, 2.4], color='#C9A227', lw=2)
ax.text(6.35, 2.56, 'amarelo · sinal', ha='center', fontsize=9.5,
        color='#8A6F1B')

# --------------------------------------------- o resistor a acrescentar
ax.plot([5.2, 5.2], [2.4, 1.75], color=TINTA, lw=1.6)
ax.add_patch(Rectangle((5.06, 1.33), 0.28, 0.42, fc='white', ec=VERDE, lw=1.6))
ax.text(5.48, 1.64, '15 k', ha='left', va='center', fontsize=9.5,
        weight='bold', color=VERDE)
ax.plot([5.2, 5.2], [1.33, 1.2], color=TINTA, lw=1.6)
ax.plot([5.2], [2.4], marker='o', ms=5, color=TINTA)
ax.text(5.48, 1.44, 'acrescentar', ha='left', va='center', fontsize=8,
        color=VERDE)

ax.text(4.25, 2.56, '3,02 V em repouso', ha='center', fontsize=9.5,
        color=VERDE)

# ------------------------------------------------------------- rodapé
ax.text(9.1, 0.6, '450 pulsos por litro · L/h = Hz × 8',
        ha='center', fontsize=8.8, color='#6B7B84')
ax.text(0.5, 0.18,
        'O 1 k / 2,2 kΩ antigo entrava depois do pull-up de 10 kΩ e deixava '
        '0,83 V no pino — abaixo dos ~2,5 V que ele precisa para contar.',
        ha='left', fontsize=8.8, color=VERM)

fig.savefig(RAIZ + 'img/ATO_Ligacao_Fluximetro.png',
            bbox_inches='tight', facecolor='white')
plt.close(fig)
print(f'ATO_Ligacao_Fluximetro.png gerado — GPIO {GPIO_FLUXO}, '
      'lido do main.cpp')
