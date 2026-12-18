#!/usr/bin/env python3
"""Impede que credenciais reais sejam publicadas no repositorio.

Neste projeto as senhas e chaves ficam dentro do proprio main.cpp, em
#defines no alto do arquivo. Isso e pratico para quem monta um aparelho so,
e perigoso na hora de publicar: basta um commit distraido depois de
preencher os valores para tudo virar publico.

ATENCAO AO SB_TOKEN. Desde o painel web, ele e a senha de ESCRITA no banco:
quem tiver esse token grava o que quiser na tabela do aquario. Ele e o
segredo mais sensivel do projeto e nunca pode sair do firmware.

    python3 scripts/conferir-segredos.py

Saida 0 = pode publicar. Saida 1 = ha credencial real no arquivo.
"""
import re
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]

# Procura o main.cpp nos dois arranjos possiveis de pasta.
CANDIDATOS = [RAIZ / 'firmware' / 'src' / 'main.cpp',
              RAIZ / 'src' / 'main.cpp']

# campo -> valor de exemplo que TEM de estar la
EXEMPLOS = {
    'WIFI_SSID':  'SUA_REDE_WIFI',
    'WIFI_SENHA': 'SUA_SENHA_WIFI',
    'TG_TOKEN':   'COLE_AQUI_O_TOKEN_DO_BOTFATHER',
    'TG_CHAT_ID': 'COLE_AQUI_O_SEU_CHAT_ID',
    'GS_TOKEN':   'troque-este-token',
    'SB_URL':     'https://SEUPROJETO.supabase.co',
    'SB_ANON':    'COLE_AQUI_A_CHAVE_ANON',
    'SB_TOKEN':   'COLE_AQUI_O_TOKEN_DO_DISPOSITIVO',
}

# campos cujo valor padrao e publico de qualquer forma (rede local): avisa,
# mas nao reprova.
AVISOS = {
    'OTA_SENHA': 'ato12345',
    'AP_SENHA':  'aquario123',
}

# padroes que denunciam credencial real, mesmo num campo que eu nao listei
PADROES = [
    (r'eyJ[A-Za-z0-9_-]{20,}\.[A-Za-z0-9_-]{20,}',
     'parece um JWT (chave anon ou service_role do Supabase)'),
    (r'\b\d{8,10}:[A-Za-z0-9_-]{30,}\b',
     'parece um token de bot do Telegram'),
    (r'https://[a-z0-9]{15,}\.supabase\.co',
     'parece a URL real de um projeto Supabase'),
    (r'"[0-9a-f]{40,}"',
     'parece o SB_TOKEN do dispositivo (chave de ESCRITA no banco)'),
    (r'AKIA[0-9A-Z]{16}',
     'parece uma chave de acesso da AWS'),
]


def valor(campo, texto):
    """Devolve o literal de um #define CAMPO "valor", ou None."""
    m = re.search(r'^#define\s+' + campo + r'\s+"([^"]*)"', texto, re.M)
    return m.group(1) if m else None


def main():
    alvo = next((c for c in CANDIDATOS if c.exists()), None)
    if alvo is None:
        print('ERRO: nao achei o main.cpp em ' +
              ' nem em '.join(str(c.relative_to(RAIZ)) for c in CANDIDATOS))
        return 1

    texto = alvo.read_text(encoding='utf-8', errors='replace')
    erros, avisos = [], []

    for campo, exemplo in EXEMPLOS.items():
        v = valor(campo, texto)
        if v is None:
            avisos.append(f'{campo}: nao encontrei o #define (mudou de nome?)')
        elif v != exemplo:
            grave = ' — e a senha de ESCRITA no banco' \
                    if campo == 'SB_TOKEN' else ''
            erros.append(f'{campo} nao esta com o valor de exemplo '
                         f'("{exemplo}"): ha credencial real no arquivo{grave}')

    for campo, padrao in AVISOS.items():
        v = valor(campo, texto)
        if v is not None and v != padrao:
            avisos.append(f'{campo} foi alterado; confira se pode ser publico')

    for padrao, oque in PADROES:
        for m in re.finditer(padrao, texto):
            linha = texto[:m.start()].count('\n') + 1
            erros.append(f'linha {linha}: {oque}')

    for a in avisos:
        print(f'aviso : {a}')

    if erros:
        print()
        for e in erros:
            print(f'ERRO  : {e}')
        print(f'\n{len(erros)} problema(s). NAO publique assim.')
        print('Devolva os valores de exemplo antes de commitar. Dica: mantenha')
        print('uma copia preenchida fora do repositorio, e nunca a versione.')
        return 1

    print(f'ok: nenhuma credencial real em {alvo.relative_to(RAIZ)}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
