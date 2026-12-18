"""Reescreve os números de linha da tabela de chaves de compilação.

A tabela do capítulo FIRMWARE cita a linha de cada `#define` no main.cpp.
Esses números andam a cada edição do firmware, e um número errado manda o
leitor para o lugar errado. Em vez de corrigir à mão, este script lê o
main.cpp e reescreve a coluna. Roda antes de montar o PDF.
"""
import os
RAIZ = os.environ.get('ATO_DOC',
    os.path.join(os.path.dirname(os.path.abspath(__file__)),
                 '..')) + '/'
import re

FW  = RAIZ + '../firmware/src/main.cpp'
CAP = RAIZ + 'cap/FIRMWARE.md'

fonte = open(FW, encoding='utf-8').read().splitlines()
linha = {}
for i, ln in enumerate(fonte, 1):
    m = re.match(r'\s*#define\s+(\w+)\b', ln)
    if m and m.group(1) not in linha:
        linha[m.group(1)] = i

texto = open(CAP, encoding='utf-8').read()
trocas, perdidas = 0, []


def ajusta(m):
    global trocas
    n, chave, resto = m.group(1), m.group(2), m.group(3)
    if chave not in linha:
        perdidas.append(chave)
        return m.group(0)
    nova = str(linha[chave])
    if nova != n:
        trocas += 1
    return f'| {nova} | `{chave}`{resto}'


texto = re.sub(r'\| (\d+) \| `(\w+)`(\s*\|)', ajusta, texto)
open(CAP, 'w', encoding='utf-8').write(texto)
print(f'FIRMWARE.md: {trocas} linha(s) corrigida(s)'
      + (f' | não achei no firmware: {perdidas}' if perdidas else ''))
