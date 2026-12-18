"""Monta o MANUAL GERAL do ATO em HTML, a partir dos capitulos em markdown.

O PDF sai do Chromium (ver pdf.js), nao de uma biblioteca de PDF: assim as
tabelas, os blocos de codigo, as figuras e as quebras de pagina ficam sob
controle do CSS.

Cada capitulo e um arquivo .md em /home/claude/rev5/. A ordem e a lista
CAPITULOS, abaixo - e o unico lugar a mexer para acrescentar ou tirar
capitulo.
"""
import os
RAIZ = os.environ.get('ATO_DOC',
    os.path.join(os.path.dirname(os.path.abspath(__file__)),
                 '..')) + '/'
import re, os, markdown

FONTE = RAIZ + 'cap/'

#  arquivo,         titulo do capitulo,                 abertura
CAPITULOS = [
    ('VISAO.md',      'O sistema',
     'O que o ATO faz, o que ele deliberadamente nao faz, e por que a bomba '
     'fica desligada em qualquer duvida.'),
    ('LIGACOES.md',   'Montagem e ligações',
     'O diagrama geral, o mapa dos vinte pinos e cada resistor explicado. '
     'Este é o capítulo para ter aberto na bancada.'),
    ('CAIXA.md',      'A caixa do painel',
     'As quatro peças impressas em 3D, os arquivos para o SolidWorks, como '
     'imprimir o texto em duas cores e a ordem de montagem.'),
    ('AMBIENTE.md',   'Ambiente de programação',
     'De um computador sem nada instalado até gravar o firmware. Com as '
     'versões de tudo fixadas, para que a próxima máquina gere o mesmo '
     'binário.'),
    ('FIRMWARE.md',   'Configuração do firmware',
     'As seis chaves de compilação e os parâmetros de operação — '
     'o que cada um faz e onde ele mora.'),
    ('SOFTWARE.md',   'Por dentro do firmware',
     'Como o main.cpp está organizado, a divisão entre os dois núcleos, a '
     'cascata de prioridades que decide se a bomba liga, e as regras para '
     'mexer no código sem quebrar nada.'),
    ('OPERACAO.md',   'Operação',
     'O painel, as cinco telas do display, a página web, as três listas de '
     'alarme e a rotina que vale ter.'),
    ('TELEGRAM.md',   'Acesso remoto pelo Telegram',
     'Ver o aquário, receber alarme no celular e parar o sistema de qualquer '
     'lugar — sem abrir porta no roteador e sem IP fixo.'),
    ('SUPABASE.md',   'Histórico no Supabase',
     'Gravar uma amostra por intervalo numa tabela Postgres na nuvem, para '
     'consultar com SQL e desenhar no Grafana.'),
    ('GRAFANA.md',    'Gráficos no Grafana',
     'A fonte de dados, o painel pronto com onze quadros, e por que os '
     'alertas continuam no Telegram.'),
    ('MANUTENCAO.md', 'Manutenção e calibração',
     'As três calibrações, a limpeza do rotor, os testes semestrais e a '
     'tabela de sintomas.'),
    ('GOOGLE.md',     'Apêndice: Histórico na planilha do Google',
     'A alternativa ao Supabase, para quem prefere planilha a banco de '
     'dados. Um destino ou o outro, nunca os dois.'),
]


def ler(nome):
    return open(FONTE + nome, encoding='utf-8').read()


def escapar(t):
    return t.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


def corpo(md, nivel=1):
    """Converte markdown em HTML e rebaixa os titulos para caber no capitulo.

    Os blocos de codigo saem antes da conversao e voltam depois. Sem isso,
    uma cerca ``` indentada dentro de um item de lista nao e reconhecida e
    o conteudo vaza como paragrafo.
    """
    md = re.sub(r'\A#\s+.*\n', '', md)      # o h1 vira o titulo do capitulo

    blocos = []

    def guardar(indent, corpo_):
        linhas = corpo_.split('\n')
        corte = min((len(l) - len(l.lstrip()) for l in linhas if l.strip()),
                    default=0)
        texto = '\n'.join(l[corte:] if l.strip() else '' for l in linhas)
        blocos.append(texto.rstrip())
        return f'{indent}@@BLOCO{len(blocos)-1}@@'

    md = re.sub(r'^([ \t]*)```[^\n]*\n((?:.*\n)*?)[ \t]*```[ \t]*$',
                lambda m: guardar(m.group(1), m.group(2)),
                md, flags=re.M)

    html = markdown.markdown(
        md, extensions=['tables', 'fenced_code', 'sane_lists'])

    for n in range(4, 0, -1):
        html = html.replace(f'<h{n}>', f'<h{min(n+nivel-1,6)}>')
        html = html.replace(f'</h{n}>', f'</h{min(n+nivel-1,6)}>')

    for i, b in enumerate(blocos):
        alvo = f'@@BLOCO{i}@@'
        pronto = f'<pre><code>{escapar(b)}</code></pre>'
        # lambda, nao string: uma contrabarra no codigo (C:\...\pio.exe) seria
        # lida como escape de substituicao e quebraria o re.sub.
        html = re.sub(r'<p>\s*' + alvo + r'\s*</p>', lambda _m: pronto, html)
        html = html.replace(alvo, pronto)

    # figuras: <p><img alt="x" src="y"></p>  ->  <figure> com legenda
    def figura(m):
        attrs = m.group(1)
        alt = re.search(r'alt="([^"]*)"', attrs)
        src = re.search(r'src="([^"]*)"', attrs)
        if not src:
            return m.group(0)
        cap = (f'<figcaption>{alt.group(1)}</figcaption>'
               if alt and alt.group(1) else '')
        return f'<figure><img src="{src.group(1)}">{cap}</figure>'
    html = re.sub(r'<p>\s*<img([^>]*)>\s*</p>', figura, html)

    # caixas de selecao das listas de conferencia
    html = html.replace('<li>[ ] ', '<li class="box">')
    html = html.replace('<li>[x] ', '<li class="box feito">')

    html = html.replace('<hr />', '<hr>')
    html = html.replace('<blockquote>', '<div class="aviso">')
    html = html.replace('</blockquote>', '</div>')
    return html


def numerar(html, cap):
    """Numera os h2 do capitulo e devolve a lista de secoes, para o sumario."""
    itens = []

    def sub(m):
        itens.append(m.group(1))
        n = len(itens)
        return (f'<h2 id="c{cap}s{n}"><span class="num">{cap}.{n}</span>'
                f'{m.group(1)}</h2>')
    return re.sub(r'<h2>(.*?)</h2>', sub, html, flags=re.S), itens


# ---------------------------------------------------------------- montagem
capitulos, sumario_itens = [], []
for i, (arq, titulo, abertura) in enumerate(CAPITULOS, start=1):
    html, itens = numerar(corpo(ler(arq)), i)
    et = 'APÊNDICE' if titulo.startswith('Apêndice') else f'CAPÍTULO {i}'
    rotulo = titulo.replace('Apêndice: ', '')
    capitulos.append(f"""
<section class="cap">
  <div class="cap-abre">
    <div class="et">{et}</div>
    <h1>{rotulo}</h1>
    <p>{abertura}</p>
  </div>
  {html}
</section>""")
    sumario_itens.append((i, rotulo, itens))

# conferencia: nenhuma figura apontando para arquivo que nao existe
faltando = []
for cap in capitulos:
    for src in re.findall(r'<img src="([^"]+)"', cap):
        if not os.path.exists(src):
            faltando.append(src)
if faltando:
    raise SystemExit('figuras inexistentes:\n  ' + '\n  '.join(faltando))


def bloco_sumario(cap, titulo, itens):
    li = ''.join(f'<li><span class="n">{cap}.{i+1}</span>{t}</li>'
                 for i, t in enumerate(itens))
    return (f'<div class="cap-sum"><h3><span class="n">{cap}</span>{titulo}'
            f'</h3><ol>{li}</ol></div>')


SUM = ''.join(bloco_sumario(c, t, i) for c, t, i in sumario_itens)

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
.capa h1{font-size:40pt;line-height:1.04;margin:14mm 0 0;font-weight:700;
  letter-spacing:-.03em;max-width:14ch}
.capa .sub{font-size:13pt;line-height:1.45;margin-top:6mm;opacity:.86;max-width:46ch}
.capa .rodape{font:400 9pt var(--mono);opacity:.68;border-top:1px solid rgba(255,255,255,.22);
  padding-top:5mm;display:flex;justify-content:space-between}

/* ---------- sumário ---------- */
.sumario{page-break-after:always;padding-top:4mm}
.sumario > h2{font-size:17pt;margin:0 0 8mm;font-weight:700;letter-spacing:-.01em}
.sum-cols{column-count:2;column-gap:10mm}
.cap-sum{margin-bottom:7mm;break-inside:avoid}
.cap-sum h3{font-size:11.5pt;margin:0 0 2mm;font-weight:600;color:var(--fibra)}
.cap-sum h3 .n{font:700 9.5pt var(--mono);color:var(--cobre);margin-right:3.5mm}
.cap-sum ol{list-style:none;margin:0;padding:0}
.cap-sum li{padding:1.1mm 0 1.1mm 10mm;text-indent:-10mm;
  border-bottom:1px dotted var(--linha);
  font-size:9pt;color:var(--tinta2);line-height:1.3}
.cap-sum li .n{font:600 8pt var(--mono);color:var(--fraco);
  display:inline-block;width:10mm;text-indent:0}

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
h4{font-size:10pt;font-weight:600;margin:5mm 0 1.5mm;color:var(--tinta2);
  page-break-after:avoid}
p{margin:0 0 2.6mm;max-width:66ch}
ul,ol{margin:0 0 3mm;padding-left:6mm;max-width:64ch}
li{margin-bottom:1.4mm}
strong{font-weight:600}
hr{border:none;border-top:1px solid var(--linha);margin:7mm 0}
a{color:var(--fibra);text-decoration:none;border-bottom:1px solid var(--linha);
  word-break:break-all}

li.box{list-style:none;position:relative;padding-left:6mm}
li.box::before{content:"";position:absolute;left:0;top:.9mm;width:3.4mm;
  height:3.4mm;border:1px solid var(--fraco);border-radius:.6mm}

code{font:500 9pt var(--mono);background:var(--caixa);padding:.4mm 1.2mm;
  border-radius:1mm;color:var(--tinta)}
pre{background:var(--caixa);border-left:2.5px solid var(--fibra);
  padding:3mm 4mm;border-radius:0 1.5mm 1.5mm 0;overflow:visible;
  page-break-inside:avoid;margin:0 0 3.5mm}
pre code{background:none;padding:0;font-size:8.6pt;line-height:1.5;
  white-space:pre-wrap;word-break:break-word}

/* A tabela longa pode quebrar entre paginas - o que nao pode e uma LINHA
   partir ao meio, nem o cabecalho ficar sozinho no pe da pagina. */
table{border-collapse:collapse;width:100%;font-size:9.2pt;margin:0 0 4mm}
thead{display:table-header-group}
tr{page-break-inside:avoid}
th{text-align:left;font:600 8.4pt var(--mono);letter-spacing:.04em;
  color:var(--fraco);padding:2mm 2.5mm;border-bottom:1.2px solid var(--fibra);
  text-transform:uppercase}
td{padding:1.8mm 2.5mm;border-bottom:1px solid var(--linha);vertical-align:top}
td:first-child{font:500 8.8pt var(--mono)}
tr:last-child td{border-bottom:none}

figure{margin:0 0 5mm;page-break-inside:avoid;text-align:center}
figure img{max-width:100%;max-height:150mm;border:1px solid var(--linha);
  border-radius:1mm}
figcaption{font:400 8.4pt var(--sans);color:var(--fraco);margin-top:1.8mm;
  text-align:left;max-width:66ch}

.aviso{border-left:3px solid var(--cobre);background:var(--caixa);
  padding:3mm 4mm;margin:0 0 4mm;border-radius:0 1.5mm 1.5mm 0;
  page-break-inside:avoid}
.aviso p{margin:0;font-size:9.6pt}
.aviso p + p{margin-top:2mm}
.aviso strong{color:var(--cobre)}
"""

HTML = f"""<!doctype html><html lang="pt-BR"><head><meta charset="utf-8">
<title>ATO - manual geral</title>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans:wght@400;500;600;700&family=IBM+Plex+Mono:wght@400;500;600;700&display=swap">
<style>{CSS}</style></head><body>

<section class="capa">
  <div class="selo">CONTROLADOR ATO &nbsp;·&nbsp; AQUÁRIO MARINHO 72 L</div>
  <div>
    <h1>Manual geral</h1>
    <p class="sub">Reposição automática de água, aquecimento e resfriamento,
    e vigilância de pH e vazão. Do diagrama de ligações ao gráfico na nuvem,
    passando pela instalação do ambiente de programação num computador
    novo.</p>
  </div>
  <div class="rodape">
    <span>ESP32-WROOM-32 &nbsp;·&nbsp; firmware rev. 11</span>
    <span>dezembro de 2026</span>
  </div>
</section>

<section class="sumario">
  <h2>Sumário</h2>
  <div class="sum-cols">{SUM}</div>
</section>
{''.join(capitulos)}
</body></html>"""

open(RAIZ + 'out/manual-geral.html', 'w', encoding='utf-8').write(HTML)
print(f'manual-geral.html: {len(HTML):,} bytes')
for c, t, i in sumario_itens:
    print(f'  {c:2d}. {t:48s} {len(i):2d} seções')
print(f'  figuras: {sum(len(re.findall(chr(60)+"img", c)) for c in capitulos)}')
