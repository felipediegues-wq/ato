"""Monta o caderno de ligações: uma folha por figura, em HTML, e o PDF
   sai do Chromium para manter o controle das quebras de página."""
import os
RAIZ = os.environ.get('ATO_DOC',
    os.path.join(os.path.dirname(os.path.abspath(__file__)),
                 '..')) + '/'
import base64, os

IMG = RAIZ + 'img/'

def b64(f):
    with open(IMG + f, 'rb') as h:
        return 'data:image/png;base64,' + base64.b64encode(h.read()).decode()

# (arquivo, titulo, subtitulo, nota de rodape, situacao)
#   situacao: 'ok' = confere com o firmware rev. 8
#             'novo' = desenhada agora
#             'opcional' = alternativa, nao e o caminho do projeto
SENSORES = [
 ('ultrassonico.png', 'Sensor de nível AJ-SR04M',
  'TRIG direto, ECHO pelo divisor de tensão',
  'A plaquinha NÃO é à prova d\'água — ela fica dentro da caixa. '
  'Só o transdutor desce até o sump.', 'ok'),
 ('ajsr04m_pad_r19.png', 'AJ-SR04M — o pad R19',
  'Define se o sensor responde a TRIG ou fala sozinho pela serial',
  'Se o ECHO nunca responder, olhe este pad antes de suspeitar do divisor. '
  'Para este projeto ele tem que estar VAZIO.', 'ok'),
 ('divisor.png', 'O divisor de tensão, isolado',
  'O mesmo arranjo serve para o ECHO, o fluxímetro e o pH',
  '5 V × 2 kΩ ÷ (1 kΩ + 2 kΩ) = 3,33 V. Serve qualquer par na mesma '
  'proporção, desde que a soma fique entre 3 kΩ e 30 kΩ.', 'ok'),
 ('ATO_Ligacao_DS18B20.png', 'Sensor de temperatura DS18B20',
  'Três fios, todos em 3,3 V — sem divisor',
  'O resistor de 4,7 kΩ entre dados e 3,3 V é obrigatório: é ele que '
  'mantém o barramento 1-Wire em repouso. Sem ele o sensor nunca responde.', 'ok'),
 ('ATO_Ligacao_Fluximetro.png', 'Medidor de vazão YF-S201C',
  'Instalado na saída da bomba de retorno',
  'Monte com o corpo deitado, eixo do rotor na horizontal — em pé, bolhas '
  'travam o rotor. 450 pulsos por litro.', 'ok'),
 ('ph.png', 'Módulo de pH 0–14',
  'Saída analógica pelo divisor, eletrodo pelo BNC',
  'O pH fica no GPIO 36 porque é ADC1. O ADC2 não funciona com o WiFi '
  'ligado — é uma limitação do próprio ESP32, não do código.', 'novo'),
 ('boias.png', 'Boias de segurança',
  'HH no sump e LOW no reservatório',
  'Sem resistor externo: o firmware liga o pull-up interno. A boia não tem '
  'polaridade, tanto faz qual fio vai onde.', 'ok'),
]

COMANDO = [
 ('rele_boot.png', 'Módulo de relé',
  'Com o resistor de boot, que é o que impede o relé de ligar no arranque',
  'Durante os ~200 ms de boot os GPIO ficam flutuando. O 10 kΩ para 3V3 '
  'segura o comando desligado — e também se um fio do cabo manga romper.', 'ok'),
 ('leds.png', 'LEDs de sinalização e sirene',
  'Cada LED com 220 Ω em série',
  'No firmware rev. 8 o LED do meio (GPIO 27) é o de modo manual. '
  'A figura o chama de azul; use a cor que preferir — o pino é o mesmo.', 'ok'),
 ('chave.png', 'Chave seletora de 2 posições',
  'Dois terminais e o comum',
  'A posição central não liga nenhum dos dois: o firmware entende isso como '
  '"chave sem contato" e desliga a bomba. É a posição segura.', 'ok'),
 ('ATO_Ligacao_Botoes.png', 'Botões de pulso do display',
  'Um fio no GPIO, o outro no GND',
  'O GPIO 39 não tem pull-up interno — o resistor de 10 kΩ para 3V3 não é '
  'opcional nesse. O GPIO 14 dispensa, usa o pull-up interno.', 'ok'),
 ('oled.png', 'Display OLED SSD1306',
  'Quatro fios, ligação direta, sem conversor de nível',
  'O módulo é nativamente 3,3 V. Endereço I²C 0x3C de fábrica.', 'ok'),
 ('alimentacao.png', 'Alimentação do sistema',
  'Fonte única de 5 V / 2 A no VIN',
  'Todos os GND ligados entre si, inclusive o do módulo de relé. '
  'Com a caixa fechada, alimente pelo VIN — o USB serve só para gravar.', 'ok'),
]

OPCIONAL = [
 ('ds18b20_modelo.png', 'Relé de estado sólido para o aquecedor',
  'Alternativa ao relé mecânico — hoje desnecessária',
  'Esta figura é de quando o controle de temperatura seria PID, com '
  'chaveamento constante. Com a histerese que ficou no firmware são 6 a 8 '
  'ciclos por dia, e um relé mecânico dura décadas nesse ritmo. '
  'Guardada só como referência.', 'opcional'),
]

SELO = {
 'ok':       ('confere com o firmware rev. 8', '#1C7A4F', '#E8F3ED'),
 'novo':     ('desenhada agora, não estava no manual', '#1D6F99', '#E6F1F7'),
 'opcional': ('alternativa — não é o caminho do projeto', '#A85D28', '#FBF0E7'),
}

def folha(arq, titulo, sub, nota, situacao, n):
    rot, cor, fundo = SELO[situacao]
    return f'''
<section class="folha">
  <header>
    <div class="num">{n}</div>
    <div>
      <h2>{titulo}</h2>
      <p class="sub">{sub}</p>
    </div>
    <div class="selo" style="color:{cor};background:{fundo}">{rot}</div>
  </header>
  <div class="fig"><img src="{b64(arq)}" alt="{titulo}"></div>
  <p class="nota">{nota}</p>
</section>'''

CSS = """
@page { size: A4 landscape; margin: 12mm 14mm; }
@page :first { margin: 0; }
:root{ --tinta:#16211C; --tinta2:#43544C; --fraco:#7B8D84;
       --fibra:#1C5E46; --cobre:#A85D28; --linha:#D7DFDA;
       --sans:"IBM Plex Sans",system-ui,sans-serif;
       --mono:"IBM Plex Mono",ui-monospace,monospace; }
*{box-sizing:border-box}
body{margin:0;font:400 10pt/1.55 var(--sans);color:var(--tinta);background:#fff;
  -webkit-print-color-adjust:exact;print-color-adjust:exact}

.capa{height:210mm;display:flex;flex-direction:column;justify-content:space-between;
  padding:30mm 26mm 20mm;background:var(--fibra);color:#EAF3EE;page-break-after:always}
.capa .selo{font:600 9.5pt var(--mono);letter-spacing:.22em;opacity:.72}
.capa h1{font-size:30pt;line-height:1.06;margin:10mm 0 0;font-weight:700;
  letter-spacing:-.025em;max-width:18ch}
.capa .sub{font-size:12.5pt;line-height:1.45;margin-top:5mm;opacity:.86;max-width:60ch}
.capa .rodape{font:400 9pt var(--mono);opacity:.68;
  border-top:1px solid rgba(255,255,255,.22);padding-top:4mm;
  display:flex;justify-content:space-between}

.aviso-pag{page-break-after:always;padding-top:3mm}
.aviso-pag h2{font-size:16pt;margin:0 0 4mm;font-weight:700}
.aviso-pag p{max-width:95ch;margin:0 0 3mm;color:var(--tinta2)}
table{border-collapse:collapse;width:100%;font-size:9.5pt;margin:4mm 0}
th{text-align:left;font:600 8.2pt var(--mono);letter-spacing:.04em;color:var(--fraco);
  padding:2mm 2.5mm;border-bottom:1.2px solid var(--fibra);text-transform:uppercase}
td{padding:1.8mm 2.5mm;border-bottom:1px solid var(--linha)}
td:first-child{font:600 9pt var(--mono)}
td.ruim{color:var(--cobre);font-weight:600}

.divisor{page-break-before:always;padding-top:2mm}
.divisor h2{font-size:15pt;margin:0 0 1mm;font-weight:700;color:var(--fibra)}
.divisor p{margin:0;color:var(--tinta2);font-size:10pt}

.folha{page-break-before:always;height:182mm;display:flex;flex-direction:column}
.folha header{display:flex;align-items:flex-start;gap:5mm;
  border-bottom:1.5px solid var(--fibra);padding-bottom:2.5mm;margin-bottom:3mm}
.folha .num{font:700 13pt var(--mono);color:var(--cobre);
  min-width:9mm;padding-top:.5mm}
.folha h2{font-size:14pt;margin:0;font-weight:700;letter-spacing:-.01em}
.folha .sub{margin:.6mm 0 0;font-size:10pt;color:var(--tinta2)}
.folha .selo{margin-left:auto;font:600 7.8pt var(--mono);letter-spacing:.03em;
  padding:1.4mm 3mm;border-radius:2mm;white-space:nowrap}
.folha .fig{flex:1;display:flex;align-items:center;justify-content:center;min-height:0}
.folha .fig img{max-width:100%;max-height:100%;object-fit:contain}
.folha .nota{margin:3mm 0 0;font-size:9.6pt;color:var(--tinta2);
  border-left:2.5px solid var(--cobre);padding-left:3.5mm;max-width:120ch}
"""

AVISO = """
<section class="aviso-pag">
<h2>Antes de usar estas folhas</h2>
<p>As figuras vêm do manual de setembro. Conferi uma a uma contra os
<code>#define</code> do firmware <strong>rev. 8</strong>, que é o que está
gravado hoje. Todas as ligações de sensor continuam valendo — nenhum pino de
sensor mudou desde então.</p>

<p>O que <strong>não</strong> vale mais é a folha de pinagem do manual: ela
marca como “livre” seis pinos que hoje estão em uso. Por isso a primeira
folha deste caderno é uma pinagem nova, gerada a partir do próprio código.</p>

<table>
<thead><tr><th>Pino</th><th>A folha antiga diz</th><th>O firmware rev. 8 usa</th></tr></thead>
<tbody>
<tr><td>VP · GPIO 36</td><td>livre</td><td class="ruim">pH — pelo divisor</td></tr>
<tr><td>VN · GPIO 39</td><td>livre</td><td class="ruim">botão “tela anterior”</td></tr>
<tr><td>D35 · GPIO 35</td><td>livre</td><td class="ruim">fluxímetro — pelo divisor</td></tr>
<tr><td>D14 · GPIO 14</td><td>livre</td><td class="ruim">botão “próxima tela”</td></tr>
<tr><td>TX2 · GPIO 17</td><td>livre</td><td class="ruim">DS18B20</td></tr>
<tr><td>RX2 · GPIO 16</td><td>livre</td><td class="ruim">relé do aquecedor</td></tr>
<tr><td>D5 · GPIO 5</td><td>livre</td><td>livre — continua certo</td></tr>
</tbody>
</table>

<p>O GPIO 5 era o relé da bomba de retorno. Ele saiu do projeto: o ATO não
comanda mais essa bomba, só mede a vazão dela. A bomba vai direto na tomada.</p>

<p>Cada folha traz um selo no canto dizendo em que situação ela está.</p>
</section>"""

def secao(titulo, sub):
    return f'<section class="divisor"><h2>{titulo}</h2><p>{sub}</p></section>'

n = 0
corpo = []

# a pinagem nova vem primeiro, antes de tudo
n += 1
corpo.append(folha('00_pinagem_rev8.png', 'Pinagem completa',
  'Gerada a partir dos #define do firmware rev. 8',
  'Em cinza, os pinos que o projeto não usa. Os pinos de strapping '
  '(GPIO 0, 2, 12 e 15) ficam livres de propósito: eles definem o modo de '
  'boot e, com algo ligado, a placa pode não arrancar.', 'novo', n))

corpo.append(secao('Sensores', 'As sete ligações de medição'))
for arq, t, s_, nota, sit in SENSORES:
    n += 1
    corpo.append(folha(arq, t, s_, nota, sit, n))

corpo.append(secao('Comandos, painel e alimentação',
                   'O que o controlador aciona e o que a pessoa opera'))
for arq, t, s_, nota, sit in COMANDO:
    n += 1
    corpo.append(folha(arq, t, s_, nota, sit, n))

corpo.append(secao('Anexo', 'Guardado como referência, fora do caminho principal'))
for arq, t, s_, nota, sit in OPCIONAL:
    n += 1
    corpo.append(folha(arq, t, s_, nota, sit, n))

HTML = f"""<!doctype html><html lang="pt-BR"><head><meta charset="utf-8">
<title>ATO - caderno de ligacoes</title>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans:wght@400;500;600;700&family=IBM+Plex+Mono:wght@400;500;600;700&display=swap">
<style>{CSS}</style></head><body>
<section class="capa">
  <div class="selo">CONTROLADOR ATO &nbsp;·&nbsp; AQUARIO MARINHO 72 L</div>
  <div>
    <h1>Caderno de ligações</h1>
    <p class="sub">Uma folha por ligação, para levar à bancada. Todas conferidas
    contra os <code>#define</code> do firmware rev. 8.</p>
  </div>
  <div class="rodape">
    <span>ESP32-WROOM-32 &nbsp;·&nbsp; {n} ligações</span>
    <span>outubro de 2026</span>
  </div>
</section>
{AVISO}
{''.join(corpo)}
</body></html>"""

open('caderno.html', 'w', encoding='utf-8').write(HTML)
print(f'caderno.html: {len(HTML)//1024} kB, {n} folhas de ligacao')
