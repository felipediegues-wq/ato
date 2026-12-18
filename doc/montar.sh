#!/usr/bin/env bash
# Monta o manual geral do zero: figuras, tabelas e PDF.
#
# Tudo que tem número de GPIO, número de linha do firmware ou contagem de
# relés é GERADO a partir de firmware/src/main.cpp. Depois de mexer no
# firmware, rode isto e o manual acompanha sozinho.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p img out

echo "== figuras =="
for g in figuras.py boias.py geral.py fluximetro_caderno.py; do
  python3 "gen/$g"
done

echo "== tabelas lidas do firmware =="
python3 gen/sincroniza_chaves.py
python3 gen/mapa_codigo.py

echo "== HTML =="
python3 gen/manual.py | tail -3

echo "== PDF =="
# o Chromium só carrega as imagens locais por file://
sed -i 's|<img src="/|<img src="file:///|g; s|file:///file:///|file:///|g' \
    out/manual-geral.html
ABS="$(cd out && pwd)"
google-chrome --headless --disable-gpu --no-sandbox \
  --virtual-time-budget=60000 --run-all-compositor-stages-before-draw \
  --no-pdf-header-footer \
  --print-to-pdf="$ABS/ATO-manual-geral.pdf" \
  "file://$ABS/manual-geral.html" 2>/dev/null

python3 - <<'PY'
import pymupdf, os
p = os.path.join(os.path.dirname(os.path.abspath('.')), 'out',
                 'ATO-manual-geral.pdf')
p = 'out/ATO-manual-geral.pdf'
d = pymupdf.open(p)
print(f'pronto: {p} — {d.page_count} páginas, '
      f'{os.path.getsize(p)/1e6:.1f} MB')
PY
