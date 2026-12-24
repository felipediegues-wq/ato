#!/usr/bin/env python3
"""Povoa o banco do ATO com amostras realistas, enquanto o ESP32 está na
bancada.

Serve para duas coisas:

  1. dar movimento ao banco, para o projeto gratuito do Supabase não ser
     pausado por falta de atividade;
  2. encher os gráficos do portal, para dar para ver se eles estão certos
     sem esperar dias de dados reais.

Grava pela MESMA função que o firmware usa, `registrar_amostra`, com o
mesmo token de escrita. Então o que o portal mostra é exatamente o que ele
mostraria com o ESP32 ligado — sem caminho paralelo que possa mascarar um
erro.

Toda amostra daqui vai com `estado = 'SIMULADO'`. É assim que se separa o
que é teste do que é real, e é assim que se apaga depois (veja --limpar).

CREDENCIAIS
-----------
Nunca ficam neste arquivo. O script lê, nesta ordem:

  1. as variáveis de ambiente SB_URL, SB_ANON e SB_TOKEN;
  2. um arquivo `.env` ao lado deste script (está no .gitignore);
  3. a URL e a chave anônima do config.js, se faltarem acima.

O SB_TOKEN é a senha de escrita do banco. Ele existe só no firmware e na
sua máquina — nunca num arquivo versionado.

USO
---
    python3 scripts/simular.py --uma                 uma amostra e sai
    python3 scripts/simular.py --continuo            uma por minuto, sem parar
    python3 scripts/simular.py --continuo --veloc 60 um minuto simulado por
                                                     segundo real
    python3 scripts/simular.py --limpar              mostra o SQL de limpeza
"""
import argparse
import json
import math
import os
import random
import re
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime, timedelta, timezone

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARCA = 'SIMULADO'          # o que vai no campo `estado` de toda amostra daqui

# ---- parâmetros do aquário, iguais aos padrões do firmware ---------------
SP_TEMP   = 25.5            # setpoint da resistência, °C
HIST_TEMP = 0.3             # histerese da resistência
SP_VENT   = 27.0            # setpoint do ventilador
HIST_VENT = 0.3
LIGA_PCT  = 40.0            # abaixo disto a reposição liga
DESL_PCT  = 60.0            # acima disto ela desliga
VAZAO_REF = 761             # L/h medidos no retorno, com a tubulação real


# =========================================================== credenciais ==
def _le_env():
    cam = os.path.join(RAIZ, 'scripts', '.env')
    if not os.path.exists(cam):
        return {}
    d = {}
    for linha in open(cam, encoding='utf-8'):
        linha = linha.strip()
        if linha and not linha.startswith('#') and '=' in linha:
            k, v = linha.split('=', 1)
            d[k.strip()] = v.strip().strip('"').strip("'")
    return d


def _le_config_js():
    """Pega URL e chave anônima do config.js, que já estão publicados."""
    cam = os.path.join(RAIZ, 'config.js')
    if not os.path.exists(cam):
        return {}
    s = open(cam, encoding='utf-8').read()
    d = {}
    for chave, alvo in (('SUPABASE_URL', 'SB_URL'),
                        ('SUPABASE_ANON', 'SB_ANON')):
        m = re.search(chave + r"\s*:\s*['\"]([^'\"]+)['\"]", s)
        if m:
            d[alvo] = m.group(1)
    return d


def credenciais():
    env = _le_env()
    cfg = _le_config_js()
    c = {}
    for k in ('SB_URL', 'SB_ANON', 'SB_TOKEN'):
        c[k] = os.environ.get(k) or env.get(k) or cfg.get(k)

    faltam = [k for k, v in c.items() if not v]
    if 'SB_URL' in c and c['SB_URL'] and 'SEUPROJETO' in c['SB_URL']:
        faltam.append('SB_URL (ainda é o exemplo)')
    if faltam:
        sys.exit(
            'Faltam credenciais: ' + ', '.join(faltam) + '\n\n'
            'Crie scripts/.env com:\n\n'
            '    SB_URL=https://SEUPROJETO.supabase.co\n'
            '    SB_ANON=<a chave anônima>\n'
            '    SB_TOKEN=<o mesmo SB_TOKEN do firmware>\n\n'
            'O arquivo está no .gitignore e não vai para o GitHub.')
    c['SB_URL'] = c['SB_URL'].rstrip('/')
    return c


# ============================================================== o modelo ==
class Aquario:
    """Um aquário de 72 L com sump interno, simulado por minutos.

    Nada aqui é aleatório de propósito: cada curva tem um motivo físico, e
    é isso que faz o gráfico parecer de verdade. O ruído entra por cima,
    pequeno, como ruído de sensor.
    """

    def __init__(self, inicio=None):
        self.t = inicio or datetime.now(timezone.utc)
        self.temp = SP_TEMP + 0.2
        self.nivel = 58.0            # % da faixa útil do sump
        self.aquecedor = False
        self.ventilador = False
        self.bomba = False
        self.heap = 182.0
        self.ciclos = 0

    # -- temperatura -------------------------------------------------------
    def _ambiente(self):
        """Temperatura da sala: mínima às 5h, máxima às 15h, hora local."""
        h = (self.t - timedelta(hours=3)).hour + \
            (self.t.minute / 60.0)       # UTC-3
        return 26.0 + 3.2 * math.sin(2 * math.pi * (h - 9.0) / 24.0)

    def _passo_temperatura(self, dt_min):
        # a água persegue o ambiente devagar: 72 L têm muita inércia
        deriva = (self._ambiente() - self.temp) * 0.004 * dt_min
        if self.aquecedor:
            deriva += 0.018 * dt_min
        if self.ventilador:
            # resfriamento por evaporação; depende de quanto está acima da sala
            deriva -= 0.012 * dt_min
        self.temp += deriva + random.gauss(0, 0.004)

        # histerese da resistência: liga abaixo, desliga acima
        if self.temp < SP_TEMP - HIST_TEMP:
            self.aquecedor = True
        elif self.temp > SP_TEMP + HIST_TEMP:
            self.aquecedor = False
        # histerese do ventilador: invertida
        if self.temp > SP_VENT + HIST_VENT:
            self.ventilador = True
        elif self.temp < SP_VENT - HIST_VENT:
            self.ventilador = False
        # o ventilador tem prioridade, igual ao firmware
        if self.ventilador and self.aquecedor:
            self.aquecedor = False

    # -- nível -------------------------------------------------------------
    def _passo_nivel(self, dt_min):
        # evaporação ~1,5 L/dia; o ventilador ligado aumenta bem
        evap = 0.052 * dt_min            # % da faixa por minuto
        if self.ventilador:
            evap *= 2.1
        self.nivel -= evap

        if self.bomba:
            # ~8 %/min: a bomba de reposição vence a faixa de 20 pontos em
            # uns 2,5 min. Mais lento que isso e o firmware real abriria
            # ALM_TIMEOUT antes de o nível chegar.
            self.nivel += 8.0 * dt_min
            if self.nivel >= DESL_PCT:
                self.bomba = False
                self.ciclos += 1
        elif self.nivel <= LIGA_PCT:
            self.bomba = True
        self.nivel = max(0.0, min(100.0, self.nivel))

    # -- pH ----------------------------------------------------------------
    def _ph(self):
        """Oscilação diária de recife: cai de madrugada, sobe à tarde.

        De noite só há respiração, que solta CO2 e acidifica; de dia a
        fotossíntese consome CO2 e o pH sobe. A amplitude de ~0,2 é típica.
        """
        h = (self.t - timedelta(hours=3)).hour + (self.t.minute / 60.0)
        return 8.10 + 0.20 * math.sin(2 * math.pi * (h - 10.0) / 24.0) \
            + random.gauss(0, 0.012)

    # -- vazão -------------------------------------------------------------
    def _vazao(self):
        # a bomba de retorno roda sempre; o ruído é de contagem de pulsos
        return max(0, int(random.gauss(VAZAO_REF, 11)))

    def passo(self, dt_min=1.0):
        self.t += timedelta(minutes=dt_min)
        self._passo_temperatura(dt_min)
        self._passo_nivel(dt_min)
        self.heap += random.gauss(0, 0.6)
        self.heap = max(150.0, min(205.0, self.heap))

    def amostra(self):
        vaz = self._vazao()
        # distância do transdutor até a água: o inverso do nível. A faixa
        # fica acima dos 200 mm de zona morta do AJ-SR04M mesmo a 100 %.
        dist = int(round(350 - (self.nivel / 100.0) * 150))
        return {
            'p_nivel_pct':  round(self.nivel, 1),
            'p_dist_mm':    dist,
            'p_temp_c':     round(self.temp, 1),
            'p_ph':         round(self._ph(), 2),
            'p_vazao_lh':   vaz,
            'p_vazao_pct':  int(round(100.0 * vaz / VAZAO_REF)),
            'p_bomba':      self.bomba,
            'p_aquecedor':  self.aquecedor,
            'p_ventilador': self.ventilador,
            'p_boia_hh':    False,
            'p_boia_low':   False,
            'p_estado':     MARCA,
            'p_alarme':     '',
            'p_heap_kb':    int(self.heap),
        }


# ============================================================== gravação ==
def grava(cred, amostra):
    corpo = dict(amostra)
    corpo['p_token'] = cred['SB_TOKEN']
    req = urllib.request.Request(
        cred['SB_URL'] + '/rest/v1/rpc/registrar_amostra',
        data=json.dumps(corpo).encode(),
        headers={'apikey': cred['SB_ANON'],
                 'Authorization': 'Bearer ' + cred['SB_ANON'],
                 'Content-Type': 'application/json',
                 'Prefer': 'return=minimal'},
        method='POST')
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, ''
    except urllib.error.HTTPError as e:
        # o corpo do erro pode conter o token numa mensagem do Postgres
        texto = e.read().decode('utf-8', 'replace')[:300]
        return e.code, texto.replace(cred['SB_TOKEN'], '<TOKEN>')
    except urllib.error.URLError as e:
        return 0, str(e.reason)


SQL_LIMPEZA = f"""-- Apaga tudo que este simulador gravou, e nada mais.
-- Rode no SQL Editor do Supabase. Confira a contagem antes de apagar:

select count(*) from aquario where estado = '{MARCA}';

delete from aquario where estado = '{MARCA}';
"""


def main():
    p = argparse.ArgumentParser(
        description='Povoa o banco do ATO com amostras realistas.')
    g = p.add_mutually_exclusive_group()
    g.add_argument('--uma', action='store_true',
                   help='grava uma amostra e sai (para cron)')
    g.add_argument('--continuo', action='store_true',
                   help='grava sem parar, até Ctrl-C')
    g.add_argument('--limpar', action='store_true',
                   help='mostra o SQL que apaga as amostras simuladas')
    p.add_argument('--intervalo', type=float, default=60,
                   help='segundos entre gravações (padrão 60; a função '
                        'recusa duas em menos de 30 s)')
    p.add_argument('--veloc', type=float, default=1.0,
                   help='quantos minutos simulados por intervalo real — '
                        '10 enche um dia de gráfico em 2,4 h. Acima de ~5 '
                        'as amostras pulam por cima dos ciclos de '
                        'reposição, que duram só uns 2,5 min')
    a = p.parse_args()

    if a.limpar:
        print(SQL_LIMPEZA)
        return

    if not (a.uma or a.continuo):
        p.error('escolha --uma, --continuo ou --limpar')

    if a.continuo and a.intervalo < 30:
        print(f'aviso: a função recusa gravações a menos de 30 s; '
              f'{a.intervalo:g} s vai ter rejeições.', file=sys.stderr)

    cred = credenciais()
    aq = Aquario()
    print(f'gravando em {cred["SB_URL"]} · estado = {MARCA}')

    n = ok = 0
    try:
        while True:
            am = aq.amostra()
            cod, erro = grava(cred, am)
            n += 1
            if cod in (200, 201, 204):
                ok += 1
                marca = '·'
            else:
                marca = f'FALHOU {cod} {erro}'
            print(f'{aq.t:%d/%m %H:%M} UTC  '
                  f'nível {am["p_nivel_pct"]:5.1f}%  '
                  f'{am["p_temp_c"]:4.1f} °C  '
                  f'pH {am["p_ph"]:.2f}  '
                  f'{am["p_vazao_lh"]:4d} L/h  '
                  f'{"BOMBA " if am["p_bomba"] else "      "}'
                  f'{"AQUEC " if am["p_aquecedor"] else "      "}'
                  f'{"VENT" if am["p_ventilador"] else "    "}  {marca}',
                  flush=True)
            if a.uma:
                break
            aq.passo(a.veloc)
            time.sleep(a.intervalo)
    except KeyboardInterrupt:
        print()

    print(f'{ok}/{n} gravadas · {aq.ciclos} ciclo(s) de reposição simulados')
    if ok < n:
        sys.exit(1)


if __name__ == '__main__':
    main()
