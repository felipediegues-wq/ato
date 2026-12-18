"""Desenha as duas figuras que faltavam, no mesmo estilo das do manual.

A pinagem e gerada LENDO os #define do main.cpp, nao digitada a mao: assim
ela nao pode divergir do firmware que a Rejane vai gravar.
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
REV = 11          # revisao do firmware, so para o subtitulo

TINTA  = '#1B2B33'
AZUL   = '#1D6F99'
VERDE  = '#1C7A4F'
VERM   = '#C2410C'
CINZA  = '#9AA7AE'
PLACA  = '#16202B'
PAD    = '#D9A441'

def pinos_do_firmware():
    """Le os #define do main.cpp e respeita as opcoes de montagem.

    O regex pega todo #define PIN_*, inclusive os que estao dentro de um
    bloco #if desligado. Por isso as opcoes sao lidas tambem e os pinos que
    nao existem naquela montagem sao retirados - senao a figura mostraria um
    pino ocupado que o firmware nem compila.
    """
    s = open(FW, encoding='utf-8').read()
    d = {}
    for m in re.finditer(r'#define\s+(PIN_\w+)\s+(\d+)', s):
        d[m.group(1)] = int(m.group(2))

    def opcao(nome, padrao=0):
        m = re.search(r'#define\s+%s\s+(\d+)' % nome, s)
        return int(m.group(1)) if m else padrao

    if not opcao('CHAVE_DOIS_CONTATOS'):
        d.pop('PIN_CH_MANUAL', None)
    if not opcao('VENTILADOR', 1):
        d.pop('PIN_RELE_VENTILADOR', None)
    return d, opcao

P, OPCAO = pinos_do_firmware()
DOIS_CONTATOS = OPCAO('CHAVE_DOIS_CONTATOS')
# GPIO -> (rotulo, cor). Tudo que nao estiver aqui e mostrado como livre.
def uso():
    u = {}
    def por(nome, rot, cor):
        if nome in P: u[P[nome]] = (rot, cor)
    por('PIN_ECHO',        'ECHO — divisor 1k/2k2', VERM)
    por('PIN_TRIG',        'TRIG do ultrassônico',  AZUL)
    por('PIN_BOIA_HH',     'Boia alta — aquário',   VERDE)
    por('PIN_BOIA_LOW',    'Boia LOW — reservatório', VERDE)
    por('PIN_FLUXO',       'Fluxímetro — 15k p/ GND', VERM)
    por('PIN_PH',          'pH — divisor',          VERM)
    por('PIN_DS18B20',     'DS18B20 — pull-up 4k7', VERDE)
    por('PIN_CH_AUTO', 'Chave AUTO' if DOIS_CONTATOS
                       else 'Chave — fechada = AUTO', AZUL)
    por('PIN_CH_MANUAL',   'Chave MANUAL',          AZUL)
    por('PIN_BT_PROX',     'Botão próxima tela',    AZUL)
    por('PIN_BT_ANT',      'Botão tela anterior',   AZUL)
    por('PIN_BT_BOMBA',    'Botão bomba — manual',  AZUL)
    por('PIN_RELE_REPOSICAO','Relé da reposição',   VERM)
    por('PIN_RELE_AQUECEDOR','Relé do aquecedor',   VERM)
    por('PIN_RELE_VENTILADOR','Relé do ventilador',  VERM)
    por('PIN_RELE_SIRENE', 'Relé da sirene',        VERM)
    por('PIN_LED_AUTO',    'LED verde — automático', AZUL)
    por('PIN_LED_MANUAL',  'LED amarelo — manual',  AZUL)
    por('PIN_LED_ALARME',  'LED vermelho — alarme', AZUL)
    por('PIN_SDA',         'OLED — SDA',            AZUL)
    por('PIN_SCL',         'OLED — SCL',            AZUL)
    return u

U = uso()

# ordem fisica da DevKit V1 de 30 pinos
ESQ = [('EN','reset — não usar',None),('VP',None,36),('VN',None,39),
       ('D34',None,34),('D35',None,35),('D32',None,32),('D33',None,33),
       ('D25',None,25),('D26',None,26),('D27',None,27),('D14',None,14),
       ('D12','strapping — evitar',None),('D13',None,13),
       ('GND','terra comum',None),('VIN','entrada 5 V',None)]
DIR = [('D23',None,23),('D22',None,22),('TX0','serial do USB — não usar',None),
       ('RX0','serial do USB — não usar',None),('D21',None,21),('D19',None,19),
       ('D18',None,18),('D5',None,5),('TX2',None,17),('RX2',None,16),
       ('D4',None,4),('D2','strapping — evitar',None),
       ('D15','strapping — evitar',None),('GND','terra comum',None),
       ('3V3','saída 3,3 V',None)]

def desenhar_pinagem(saida):
    fig, ax = plt.subplots(figsize=(11.2, 9.4), dpi=170)
    ax.set_xlim(0, 11.2); ax.set_ylim(0, 9.4); ax.axis('off')
    cx, cw = 5.6, 2.25
    topo, passo = 8.45, 0.49
    alt = passo*len(ESQ) + 0.55
    ax.add_patch(FancyBboxPatch((cx-cw/2, topo-alt+0.3), cw, alt,
        boxstyle='round,pad=0.06', fc=PLACA, ec='#0A1319', lw=1.2))
    ax.add_patch(Rectangle((cx-0.78, topo-0.55), 1.56, 0.92, fc='#C8CED2', ec='none'))
    ax.text(cx, topo-0.02, 'ESP32', ha='center', va='center', fontsize=13,
            weight='bold', color='#1B2B33')
    ax.text(cx, topo-0.32, 'WROOM-32', ha='center', va='center', fontsize=9,
            color='#41525C')
    ax.add_patch(Rectangle((cx-0.46, topo-alt+0.36), 0.92, 0.5,
                           fc='#C8CED2', ec='none'))
    ax.text(cx, topo-alt+0.02, 'micro-USB', ha='center', fontsize=8, color='#6B7B84')

    def lado(lista, direita):
        for i, (nome, fixo, gpio) in enumerate(lista):
            y = topo - 0.95 - i*passo
            px = cx + cw/2 if direita else cx - cw/2 - 0.3
            ax.add_patch(Rectangle((px, y-0.09), 0.3, 0.18, fc=PAD, ec='none'))
            if gpio is not None and gpio in U:
                rot, cor, peso = U[gpio][0], U[gpio][1], 'bold'
            elif fixo:
                rot, cor, peso = fixo, CINZA, 'normal'
            else:
                rot, cor, peso = f'GPIO {gpio} — livre', CINZA, 'normal'
            nx = px + 0.42 if direita else px - 0.12
            ax.text(nx, y, nome, ha='left' if direita else 'right',
                    va='center', fontsize=10.5, weight='bold',
                    color=TINTA if (gpio in U) else CINZA)
            tx = nx + 0.62 if direita else nx - 0.62
            ax.text(tx, y, rot, ha='left' if direita else 'right', va='center',
                    fontsize=9.6, color=cor, weight=peso)
    lado(ESQ, False); lado(DIR, True)

    ax.text(cx, 9.15, 'Pinagem do projeto ATO', ha='center', fontsize=15,
            weight='bold', color=TINTA)
    ax.text(cx, 8.86, f'gerada a partir dos #define do firmware rev. {REV} — '
            'em cinza, os pinos que o projeto não usa',
            ha='center', fontsize=9.5, color='#5A6B74')
    fig.savefig(saida, bbox_inches='tight', facecolor='white')
    plt.close(fig)
    return len([g for g in U])

def desenhar_ph(saida):
    fig, ax = plt.subplots(figsize=(11.2, 5.0), dpi=170)
    ax.set_xlim(0, 11.2); ax.set_ylim(0, 5.0); ax.axis('off')
    ax.text(5.6, 4.72, 'A saída Po é de 0 a 5 V — o divisor não é opcional.',
            ha='center', fontsize=11.5, weight='bold', color=VERM,
            bbox=dict(boxstyle='round,pad=0.4', fc='#FDF0E8', ec='none'))

    ax.add_patch(FancyBboxPatch((0.5, 0.75), 2.5, 3.3,
        boxstyle='round,pad=0.05', fc='#F2F6F8', ec=TINTA, lw=1.3))
    ax.text(1.75, 4.25, 'ESP32', ha='center', fontsize=12, weight='bold', color=TINTA)
    for y, nome in ((3.5,'VIN'), (2.4,'VP'), (1.2,'GND')):
        ax.add_patch(Rectangle((3.0, y-0.09), 0.3, 0.18, fc=PAD, ec='none'))
        ax.text(2.88, y, nome, ha='right', va='center', fontsize=10.5,
                weight='bold', color=TINTA)
    ax.text(1.75, 0.5, f'VP = GPIO {P.get("PIN_PH", 36)} · entrada-apenas, ADC1',
            ha='center', fontsize=8.8, color='#6B7B84')

    ax.add_patch(FancyBboxPatch((7.6, 0.95), 3.0, 2.9,
        boxstyle='round,pad=0.05', fc='#1F2A33', ec='#0E1820', lw=1.2))
    ax.text(9.1, 4.05, 'Módulo pH 0–14', ha='center', fontsize=11.5,
            weight='bold', color=TINTA)
    ax.add_patch(Rectangle((8.9, 2.0), 1.4, 0.9, fc='#2E3C47', ec='none'))
    ax.text(9.6, 2.45, 'BNC', ha='center', va='center', fontsize=8.5, color='#9FB3BE')
    for y, nome in ((3.5,'V+'), (2.4,'Po'), (1.4,'G')):
        ax.add_patch(Rectangle((7.3, y-0.09), 0.3, 0.18, fc=PAD, ec='none'))
        ax.text(7.75, y, nome, ha='left', va='center', fontsize=10,
                weight='bold', color='#CFE0E8')

    ax.plot([3.3, 7.3], [3.5, 3.5], color=VERM, lw=2)
    ax.text(5.3, 3.65, 'vermelho · 5 V', ha='center', fontsize=9.5, color=VERM)
    ax.plot([3.3, 7.3], [1.2, 1.2], color='#2B3942', lw=2)
    ax.plot([7.3, 7.3], [1.2, 1.4], color='#2B3942', lw=2)
    ax.text(5.3, 1.02, 'preto · GND', ha='center', fontsize=9.5, color='#2B3942')

    # divisor 1k / 2k2 no meio
    ax.plot([5.9, 7.3], [2.4, 2.4], color='#C9A227', lw=2)
    ax.add_patch(Rectangle((5.0, 2.26), 0.9, 0.28, fc='white', ec=TINTA, lw=1.2))
    ax.text(5.45, 2.4, '1 k', ha='center', va='center', fontsize=9.5, weight='bold')
    ax.plot([3.3, 5.0], [2.4, 2.4], color=AZUL, lw=2)
    ax.text(4.0, 2.56, '3,3 V', ha='center', fontsize=9.5, color=AZUL)
    ax.plot([4.6, 4.6], [2.4, 1.75], color=TINTA, lw=1.6)
    ax.add_patch(Rectangle((4.46, 1.33), 0.28, 0.42, fc='white', ec=TINTA, lw=1.2))
    ax.text(4.9, 1.54, '2k2', ha='left', va='center', fontsize=9.5, weight='bold')
    ax.plot([4.6, 4.6], [1.33, 1.2], color=TINTA, lw=1.6)
    ax.plot([4.6], [2.4], marker='o', ms=5, color=TINTA)
    ax.text(6.6, 2.56, 'amarelo · Po', ha='center',
            fontsize=9.5, color='#8A6F1B')
    ax.text(9.1, 0.6, 'o eletrodo de vidro entra pelo BNC',
            ha='center', fontsize=8.8, color='#6B7B84')
    ax.text(1.75, 0.18, 'ADC2 não funciona com WiFi ligado — por isso o pH '
            'fica no ADC1', ha='left', fontsize=8.8, color=VERM)
    fig.savefig(saida, bbox_inches='tight', facecolor='white')
    plt.close(fig)

if __name__ == '__main__':
    n = desenhar_pinagem(RAIZ + 'img/00_pinagem.png')
    desenhar_ph(RAIZ + 'img/ph.png')
    print(f'pinagem gerada com {n} pinos em uso, lidos do firmware')
    print('ph.png gerado')
