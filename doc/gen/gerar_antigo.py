"""Monta o manual em HTML a partir dos dois guias em markdown.

O PDF sai do Chromium, nao do reportlab: assim as tabelas, os blocos de
codigo e as quebras de pagina ficam sob controle do CSS, e o resultado
combina com o manual que ja existe.
"""
import re, markdown

FONTE = '/home/claude/rev5/'

def ler(nome):
    return open(FONTE + nome, encoding='utf-8').read()

def corpo(md, nivel=2):
    """Converte markdown em HTML e rebaixa os titulos para caber no capitulo."""
    # tira o titulo h1 do arquivo, que vira o titulo do capitulo
    md = re.sub(r'\A#\s+.*\n', '', md)
    # tira a primeira linha de resumo, que entra na abertura do capitulo
    html = markdown.markdown(md, extensions=['tables', 'fenced_code', 'sane_lists'])
    for n in range(4, 0, -1):
        html = html.replace(f'<h{n}>', f'<h{min(n+nivel-1,6)}>')
        html = html.replace(f'</h{n}>', f'</h{min(n+nivel-1,6)}>')
    # as regras horizontais viram separadores discretos
    html = html.replace('<hr />', '<hr>')
    # blockquote vira caixa de aviso
    html = html.replace('<blockquote>', '<div class="aviso">')
    html = html.replace('</blockquote>', '</div>')
    return html

tg = corpo(ler('TELEGRAM.md'))
sb = corpo(ler('SUPABASE.md'))

# numeracao automatica dos h2 dentro de cada capitulo, para o sumario
def numerar(html, cap):
    itens = []
    def sub(m):
        itens.append(m.group(1))
        n = len(itens)
        return (f'<h2 id="c{cap}s{n}"><span class="num">{cap}.{n}</span>'
                f'{m.group(1)}</h2>')
    html = re.sub(r'<h2>(.*?)</h2>', sub, html, flags=re.S)
    return html, itens

tg, itens_tg = numerar(tg, 1)
sb, itens_sb = numerar(sb, 2)

def sumario(cap, titulo, itens):
    li = ''.join(f'<li><span class="n">{cap}.{i+1}</span>{t}</li>'
                 for i, t in enumerate(itens))
    return (f'<div class="cap-sum"><h3><span class="n">{cap}</span>{titulo}</h3>'
            f'<ol>{li}</ol></div>')

SUM = sumario(1, 'Acesso remoto pelo Telegram', itens_tg) + \
      sumario(2, 'Histórico no Supabase', itens_sb)

CSS = """
@page { size: A4; margin: 20mm 18mm 18mm 18mm; }
@page :first { margin: 0; }
:root{
  --tinta:#16211C; --tinta2:#43544C; --fraco:#7B8D84;
  --fibra:#1C5E46; --cobre:#A85D28; --linha:#D7DFDA; --papel:#FFFFFF;
  --caixa:#F2F6F3;
  --sans:"IBM Plex Sans",system-ui,sans-serif;
  --mono:"IBM Plex Mono",ui-monospace,monospace;
}
*{box-sizing:border-box}
body{margin:0;font:400 10.2pt/1.58 var(--sans);color:var(--tinta);
  background:var(--papel);-webkit-print-color-adjust:exact;print-color-adjust:exact}

/* ---------- capa ---------- */
.capa{height:297mm;display:flex;flex-direction:column;justify-content:space-between;
  padding:38mm 24mm 22mm;background:var(--fibra);color:#EAF3EE;
  page-break-after:always}
.capa .selo{font:600 9.5pt var(--mono);letter-spacing:.22em;opacity:.72}
.capa h1{font-size:34pt;line-height:1.06;margin:14mm 0 0;font-weight:700;
  letter-spacing:-.025em;max-width:15ch}
.capa .sub{font-size:13pt;line-height:1.45;margin-top:6mm;opacity:.86;max-width:46ch}
.capa .rodape{font:400 9pt var(--mono);opacity:.68;border-top:1px solid rgba(255,255,255,.22);
  padding-top:5mm;display:flex;justify-content:space-between}

/* ---------- sumário ---------- */
.sumario{page-break-after:always;padding-top:4mm}
.sumario > h2{font-size:17pt;margin:0 0 8mm;font-weight:700;letter-spacing:-.01em}
.cap-sum{margin-bottom:9mm}
.cap-sum h3{font-size:12.5pt;margin:0 0 3mm;font-weight:600;color:var(--fibra)}
.cap-sum h3 .n{font:700 10pt var(--mono);color:var(--cobre);margin-right:4mm}
.cap-sum ol{list-style:none;margin:0;padding:0}
.cap-sum li{padding:1.6mm 0;border-bottom:1px dotted var(--linha);
  font-size:10pt;color:var(--tinta2)}
.cap-sum li .n{font:600 9pt var(--mono);color:var(--fraco);
  display:inline-block;width:11mm}

/* ---------- capítulos ---------- */
.cap{page-break-before:always}
.cap-abre{border-bottom:2px solid var(--fibra);padding-bottom:5mm;margin-bottom:7mm}
.cap-abre .et{font:600 9pt var(--mono);letter-spacing:.18em;color:var(--cobre)}
.cap-abre h1{font-size:23pt;line-height:1.14;margin:2mm 0 0;font-weight:700;
  letter-spacing:-.02em}
.cap-abre p{margin:3mm 0 0;color:var(--tinta2);font-size:10.5pt;max-width:62ch}

h2{font-size:13.5pt;font-weight:700;margin:9mm 0 2.5mm;letter-spacing:-.01em;
  page-break-after:avoid;page-break-inside:avoid}
h2 .num{font:700 10pt var(--mono);color:var(--cobre);margin-right:4mm}
h3{font-size:11pt;font-weight:600;margin:6mm 0 2mm;color:var(--fibra);
  page-break-after:avoid}
p{margin:0 0 2.6mm;max-width:66ch}
ul,ol{margin:0 0 3mm;padding-left:6mm;max-width:64ch}
li{margin-bottom:1.4mm}
strong{font-weight:600}
hr{border:none;border-top:1px solid var(--linha);margin:7mm 0}
a{color:var(--fibra);text-decoration:none;border-bottom:1px solid var(--linha);
  word-break:break-all}

code{font:500 9pt var(--mono);background:var(--caixa);padding:.4mm 1.2mm;
  border-radius:1mm;color:var(--tinta)}
pre{background:var(--caixa);border-left:2.5px solid var(--fibra);
  padding:3mm 4mm;border-radius:0 1.5mm 1.5mm 0;overflow:visible;
  page-break-inside:avoid;margin:0 0 3.5mm}
pre code{background:none;padding:0;font-size:8.6pt;line-height:1.5;
  white-space:pre-wrap;word-break:break-word}

table{border-collapse:collapse;width:100%;font-size:9.2pt;margin:0 0 4mm;
  page-break-inside:avoid}
th{text-align:left;font:600 8.4pt var(--mono);letter-spacing:.04em;
  color:var(--fraco);padding:2mm 2.5mm;border-bottom:1.2px solid var(--fibra);
  text-transform:uppercase}
td{padding:1.8mm 2.5mm;border-bottom:1px solid var(--linha);vertical-align:top}
td:first-child{font:500 8.8pt var(--mono)}
tr:last-child td{border-bottom:none}

.aviso{border-left:3px solid var(--cobre);background:var(--caixa);
  padding:3mm 4mm;margin:0 0 4mm;border-radius:0 1.5mm 1.5mm 0;
  page-break-inside:avoid}
.aviso p{margin:0;font-size:9.6pt}
.aviso p + p{margin-top:2mm}
.aviso strong{color:var(--cobre)}
"""

HTML = f"""<!doctype html><html lang="pt-BR"><head><meta charset="utf-8">
<title>ATO - acesso remoto e historico</title>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans:wght@400;500;600;700&family=IBM+Plex+Mono:wght@400;500;600;700&display=swap">
<style>{CSS}</style></head><body>

<section class="capa">
  <div class="selo">CONTROLADOR ATO &nbsp;·&nbsp; AQUARIO MARINHO 72 L</div>
  <div>
    <h1>Acesso remoto e histórico</h1>
    <p class="sub">Como ligar o controle pelo celular e o registro de
    tendência na nuvem. Dois procedimentos independentes: cada um funciona
    sozinho, e o aquário continua seguro sem nenhum dos dois.</p>
  </div>
  <div class="rodape">
    <span>ESP32-WROOM-32 &nbsp;·&nbsp; firmware rev. 8</span>
    <span>outubro de 2026</span>
  </div>
</section>

<section class="sumario">
  <h2>Sumário</h2>
  {SUM}
</section>

<section class="cap">
  <div class="cap-abre">
    <div class="et">CAPÍTULO 1</div>
    <h1>Acesso remoto pelo Telegram</h1>
    <p>Ver o aquário, receber alarme no celular e parar o sistema de qualquer
    lugar — sem abrir porta no roteador e sem depender de IP fixo. Leva uns
    10 minutos, feito uma vez só.</p>
  </div>
  {tg}
</section>

<section class="cap">
  <div class="cap-abre">
    <div class="et">CAPÍTULO 2</div>
    <h1>Histórico no Supabase</h1>
    <p>Gravar uma amostra por intervalo numa tabela Postgres na nuvem, para
    consultar com SQL e desenhar no Grafana. Uns 30 minutos, plano gratuito,
    sem cartão.</p>
  </div>
  {sb}
</section>

</body></html>"""

open('manual.html', 'w', encoding='utf-8').write(HTML)
print(f'manual.html: {len(HTML)} bytes')
print(f'  capitulo 1: {len(itens_tg)} secoes')
print(f'  capitulo 2: {len(itens_sb)} secoes')
