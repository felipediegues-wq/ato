"""Regenera o mapa do código do capítulo SOFTWARE a partir do main.cpp.

A tabela "onde está cada coisa" cita linhas do firmware. Mantida à mão ela
envelhece a cada edição e manda o leitor para o lugar errado — foi o que
aconteceu entre a rev. 9 e a rev. 11. Aqui cada linha da tabela é achada
por uma âncora (um trecho literal do código), e o número sai do arquivo.

Se uma âncora não for encontrada, o script falha e diz qual: isso quer
dizer que o firmware mudou de forma que a descrição também precisa mudar.
"""
import os
RAIZ = os.environ.get('ATO_DOC',
    os.path.join(os.path.dirname(os.path.abspath(__file__)),
                 '..')) + '/'
import re
import sys

FW  = RAIZ + '../firmware/src/main.cpp'
CAP = RAIZ + 'cap/SOFTWARE.md'

# (âncora literal, seção, descrição)
MAPA = [
    ('   1. REDE',                '1. Rede',
     'SSID, senha, hostname, OTA, rede de emergência'),
    ('   1b. TELEGRAM',           '1b. Telegram',
     'token, chat ID, verificação de certificado'),
    ('   1c. REGISTRO HISTORICO', '1c. Registro histórico',
     'destino do log, Google, Supabase'),
    ('   2. PINOS',               '2. Pinos',
     'os `#define` de GPIO, um por função'),
    ('   3. POLARIDADES',         '3. Polaridades',
     'relé e boias ativos em nível baixo'),
    ('   4. PARAMETROS PADRAO',   '4. Parâmetros padrão',
     'a `struct Config` e o `CFG_VERSAO`'),
    ('   5. ESTADO',              '5. Estado',
     'os enums e as variáveis globais'),
    ('   6. OBJETOS',             '6. Objetos',
     'OLED, servidor, DS18B20'),
    ('static void lerSensor()',          'Leitura do nível',
     'mediana de 5 amostras do ultrassônico'),
    ('static void lerFluxo()',           'Vazão',
     'contagem de pulsos por interrupção'),
    ('static void lerPh()',              'pH',
     'média de 16 leituras, calibração de dois pontos'),
    ('static void lerTemperatura()',     'Temperatura',
     'leitura em duas etapas, sem travar o laço'),
    ('static void controlarTemperatura()', 'Controle da resistência',
     'histerese, corte de segurança e as travas'),
    ('static void controlarVentilador()',  '**Controle do ventilador**',
     'histerese invertida; tem prioridade sobre a resistência'),
    ('static void lerBotoes()',          'Botões do display',
     'filtro de repique'),
    ('static void lerBotaoBomba()',      'Botão da bomba',
     'filtro + trava de boot'),
    ('static void acionarBomba(',        'Acionamento da bomba',
     'o único lugar que mexe no relé da reposição'),
    ('static void controlar()',          '**Máquina de estados**',
     'o coração do sistema; o diagnóstico de filtro sujo está aqui'),
    ('static void sinalizar()',          'Sinalização',
     'LEDs e sirene'),
    ('   PAGINA WEB',                    'Página web',
     'o HTML inteiro, em `PROGMEM`'),
    ('   API',                           'API',
     'as rotas HTTP'),
    ('   REDE',                          'Rede',
     'Wi-Fi, mDNS, OTA'),
    ('   TELEGRAM',                      'Telegram',
     'envio e *long polling*'),
    ('   REGISTRO HISTORICO NA PLANILHA', 'Registro histórico',
     'montagem da amostra'),
    ('   A TAREFA DE NUVEM',             '**Tarefa de nuvem**',
     'o que roda no núcleo 0'),
    ('void setup()',                     'setup / loop',
     'a partida e o laço principal'),
]

fonte = open(FW, encoding='utf-8').read().splitlines()


def acha(ancora, depois=0):
    for i, ln in enumerate(fonte, 1):
        if i > depois and ln.startswith(ancora):
            return i
    return None


linhas, pos, faltam = [], 0, []
for ancora, secao, desc in MAPA:
    n = acha(ancora, pos)
    if n is None:
        faltam.append(ancora)
        continue
    pos = n
    linhas.append(f'| {n} | {secao} | {desc} |')

if faltam:
    sys.exit('âncoras não encontradas no main.cpp: ' + repr(faltam))

tabela = ('| Linha | Seção | O que tem |\n|---|---|---|\n'
          + '\n'.join(linhas) + '\n')

texto = open(CAP, encoding='utf-8').read()
novo, n = re.subn(r'\| Linha \| Seção \| O que tem \|\n\|---\|---\|---\|\n'
                  r'(?:\|[^\n]*\|\n)+', tabela, texto, count=1)
if n != 1:
    sys.exit('não achei a tabela do mapa em SOFTWARE.md')
open(CAP, 'w', encoding='utf-8').write(novo)
print(f'SOFTWARE.md: mapa regerado com {len(linhas)} linhas '
      f'(main.cpp tem {len(fonte)})')
