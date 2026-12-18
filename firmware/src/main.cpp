/* ============================================================================
   PROJETO ATO - REPOSICAO AUTOMATICA DE AGUA
   Aquario marinho 60x40x30 (72 L) - controle de nivel do sump

   Placa .......: ESP32-WROOM-32
   Nivel .......: AJ-SR04M (ultrassonico a prova d'agua, pad R19 VAZIO)
                  escala em PORCENTAGEM, com faixa configuravel pela web
   Boias .......: MD-5210P vertical (alta no AQUARIO / LOW no reservatorio)
   Fluxo .......: YF-S201C G1/2 na SAIDA DA BOMBA DE RETORNO (900 L/h)
                  vigia a saturacao do rotor, nao a reposicao
   pH ..........: modulo 0-14 com eletrodo de vidro
   Temperatura .: DS18B20 a prova d'agua, com DOIS atuadores por rele:
                  resistencia (aquece) e ventilador sobre o sump (resfria
                  por evaporacao). Os dois por histerese, nunca juntos.
   Saidas ......: 4 reles - reposicao, resistencia, ventilador, sirene
   Retorno .....: NAO e comandado. O ATO so MEDE a vazao dela, para avisar
                  quando o rotor estiver sujo. A bomba vai direto na tomada.
   Saida .......: modulo rele optoacoplado -> bomba submersa 127 V AC
   Display .....: OLED SSD1306 0,96" 128x64 I2C (variante azul/amarela)
   Painel ......: chave 0/1 (0 = MANUAL, 1 = AUTOMATICO), 3 botoes de pulso
                  (tela anterior, proxima tela, bomba de reposicao) e 3 LEDs
   Interface ...: pagina web na rede local + OTA

   FILOSOFIA FAIL-SAFE: em qualquer duvida, a bomba fica DESLIGADA.
   ============================================================================ */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <esp_task_wdt.h>

/* ----------------------------------------------------------------------------
   1. REDE
   ---------------------------------------------------------------------------- */
#define WIFI_SSID     "SUA_REDE_WIFI"
#define WIFI_SENHA    "SUA_SENHA_WIFI"
#define HOSTNAME      "ato-aquario"      // acesse http://ato-aquario.local
#define OTA_SENHA     "ato12345"

// Se o WiFi nao conectar em 20 s, o ESP32 cria a propria rede:
#define AP_SSID       "ATO-Aquario"
#define AP_SENHA      "aquario123"       // conecte e acesse http://192.168.4.1

/* ----------------------------------------------------------------------------
   1b. TELEGRAM  -  acesso pelo celular de qualquer lugar

   Preencha TOKEN e CHAT_ID seguindo o passo a passo do manual. Enquanto
   estiverem com os valores de exemplo, deixe TG_ATIVO em 0: o firmware
   compila e funciona igual, so sem a parte remota.
   ---------------------------------------------------------------------------- */
#define TG_ATIVO      0                  // 1 = liga o acesso remoto
#define TG_TOKEN      "COLE_AQUI_O_TOKEN_DO_BOTFATHER"
#define TG_CHAT_ID    "COLE_AQUI_O_SEU_CHAT_ID"

// Deixe em 1. So mude para 0 se precisar diagnosticar falha de certificado -
// sem verificacao, qualquer um no meio do caminho consegue se passar pelo
// Telegram e mandar comandos para o seu aquario.
#define TG_VERIFICAR_CERT 1

/* ----------------------------------------------------------------------------
   1c. REGISTRO HISTORICO  -  planilha do Google

   Uma amostra a cada N minutos vira uma linha na planilha, de onde sai o
   grafico de tendencia. Cole aqui a URL que o Apps Script gerou ao publicar
   (termina em /exec) e o mesmo token que esta no Codigo.gs.

   Isto NAO usa uma segunda conexao: o envio acontece na mesma tarefa do
   Telegram, um de cada vez, entao o pico de memoria continua sendo o de
   UMA conexao TLS.
   ---------------------------------------------------------------------------- */
/* Para onde vai o historico:
     0 = nenhum lugar, registro desligado
     1 = planilha do Google, via Apps Script   (ver GOOGLE.md)
     2 = Supabase, tabela Postgres via REST    (ver SUPABASE.md)       */
#define LOG_DESTINO   0

/* ---- destino 1: planilha do Google ---- */
#define GS_URL        "https://script.google.com/macros/s/COLE_AQUI/exec"
#define GS_TOKEN      "troque-este-token"

/* ---- destino 2: Supabase ----
   O endereco e a chave aparecem no painel do projeto, em
   Project Settings -> API. Use a chave "anon" (publica), NUNCA a
   "service_role": a service_role ignora todas as politicas de seguranca e
   daria acesso total ao banco a quem a tivesse.

   A anon sozinha NAO grava nada. Depois do 10-seguranca.sql ela perdeu a
   permissao de inserir na tabela e so consegue chamar a funcao
   registrar_amostra(), que confere o SB_TOKEN antes de gravar. E essa
   separacao que permite publicar um painel web: a pagina leva a chave anon
   no navegador de quem abre, e com ela sozinha ninguem le nem escreve.

   O SB_TOKEN e o segredo de verdade deste aparelho. Ele vive aqui dentro e
   em nenhum outro lugar - nunca numa pagina, nunca num repositorio. Para
   gerar e cadastrar, veja a secao 4 do 10-seguranca.sql.               */
#define SB_URL        "https://SEUPROJETO.supabase.co"
#define SB_ANON       "COLE_AQUI_A_CHAVE_ANON"
#define SB_TOKEN      "COLE_AQUI_O_TOKEN_DO_DISPOSITIVO"

#define LOG_ATIVO     (LOG_DESTINO != 0)

// A tarefa de nuvem so sobe se pelo menos um dos dois estiver ligado.
#define USA_NUVEM     (TG_ATIVO || LOG_ATIVO)

/* ----------------------------------------------------------------------------
   2. PINOS
   ---------------------------------------------------------------------------- */
#define PIN_SDA        21   // OLED
#define PIN_SCL        22   // OLED

/* ---- entradas ---- */
#define PIN_TRIG       13   // ultrassonico, saida de disparo
#define PIN_ECHO       34   // ENTRADA-ONLY: divisor 1k/2k2 obrigatorio
#define PIN_BOIA_HH    32   // boia de nivel alto, no AQUARIO (nao no sump)
#define PIN_BOIA_LOW   33   // boia de nivel baixo do reservatorio
#define PIN_FLUXO      35   // ENTRADA-ONLY: 15k para GND (ver nota abaixo)
#define PIN_PH         36   // VP, ENTRADA-ONLY, ADC1: divisor 1k/2k2
#define PIN_DS18B20    17   // TX2, pull-up de 4k7 para 3V3
/* ---- nota do fluximetro ---------------------------------------------------
   O YF-S201C tem saida a COLETOR ABERTO com pull-up interno de 10k para 5 V.
   Por isso ele NAO leva o divisor 1k/2k2 dos outros sinais de 5 V: os tres
   resistores em serie dariam 5 x 2k2/(10k+1k+2k2) = 0,83 V no pino, abaixo
   do limiar, e o ESP32 nao veria pulso nenhum - sem falha visivel.
   O certo e UM resistor de 15k do sinal para o GND, que forma o divisor
   com o pull-up interno: 5 x 15/(10+15) = 3,0 V. Medido em campo com o
   pull-up real de 9,8k: 3,02 V.
   -------------------------------------------------------------------------- */
/* ---- chave seletora AUTO / MANUAL ----------------------------------------
   CHAVE_DOIS_CONTATOS = 0  (padrao)
       Uma GPIO so, com pull-up interno:
           contato FECHADO (pino em GND) -> AUTOMATICO
           contato ABERTO                -> MANUAL
       Serve qualquer chave simples de dois terminais. Fio rompido le
       "aberto" e cai em MANUAL, que nao aciona nada - a falha ja vai para
       o lado seguro sozinha. O GPIO 23 fica livre para o ventilador.

   CHAVE_DOIS_CONTATOS = 1
       Chave de duas saidas, um contato por posicao. Alem do modo, permite
       distinguir FIO ROMPIDO (nenhum contato fechado -> MODO_FALHA) de
       "alguem deixou em manual". Custa o GPIO 23 - o mesmo do ventilador,
       entao os dois nao convivem (ver o #error mais abaixo) - e uma chave
       de 3 terminais.
   -------------------------------------------------------------------------- */
#define CHAVE_DOIS_CONTATOS  0

#define PIN_CH_AUTO    19   // chave fechada = AUTOMATICO
#if CHAVE_DOIS_CONTATOS
#define PIN_CH_MANUAL  23   // segundo contato, so no modo de dois contatos
#endif
#define PIN_BT_PROX    14   // botao de pulso: proxima tela
#define PIN_BT_ANT     39   // VN, ENTRADA-ONLY: tela anterior, pull-up externo 10k
#define PIN_BT_BOMBA    5   // botao de pulso: bomba de reposicao, so em MANUAL

/* ---- resfriamento por ventilador -----------------------------------------
   VENTILADOR = 0 compila o firmware sem nada de resfriamento, para quem
   montou so a resistencia. Em 1, o rele do ventilador ocupa o GPIO 23 - que
   e o ULTIMO pino de uso geral da placa, e e o mesmo que a montagem de chave
   com dois contatos usaria. As duas coisas nao cabem juntas.
   -------------------------------------------------------------------------- */
#define VENTILADOR 1

#if VENTILADOR && CHAVE_DOIS_CONTATOS
#error "GPIO 23 nao cabe nos dois: ou CHAVE_DOIS_CONTATOS 0, ou VENTILADOR 0."
#endif

/* ---- saidas: quatro reles ---- */
#define PIN_RELE_REPOSICAO 25  // rele 1, contato NO,  pull para desligado
#define PIN_RELE_AQUECEDOR 16  // rele 2, contato NO,  pull para desligado
#define PIN_RELE_SIRENE    18  // rele 3, contato NO,  pull para desligado
#if VENTILADOR
#define PIN_RELE_VENTILADOR 23 // rele 4, contato NO,  pull para desligado
#endif

/* ---- sinalizacao ---- */
#define PIN_LED_AUTO   26   // verde  - sistema em automatico
#define PIN_LED_MANUAL 27   // amarelo- sistema em manual
#define PIN_LED_ALARME  4   // vermelho- qualquer alarme

/* ----------------------------------------------------------------------------
   3. POLARIDADES - ajuste conforme o seu hardware
   ---------------------------------------------------------------------------- */
#define RELE_ATIVO_LOW      true   // maioria dos modulos optoacoplados chineses
#define BOIA_HH_ATIVA_LOW   true   // LOW = nivel alto no aquario
#define BOIA_LOW_ATIVA_LOW  true   // LOW = reservatorio vazio

/* ----------------------------------------------------------------------------
   4. PARAMETROS PADRAO (regravaveis pela web, guardados na NVS)
   ---------------------------------------------------------------------------- */
/* Versao do formato de configuracao.
   Sempre que o SIGNIFICADO de um parametro gravado mudar - como aconteceu ao
   trocar milimetros por porcentagem - incremente este numero. No boot, o
   firmware compara com o que esta na memoria: se nao bater, descarta tudo e
   volta aos padroes. Sem isso o sistema le valores antigos com significado
   novo, e nada faz sentido.                                               */
#define CFG_VERSAO 4

struct Config {
  /* ---- escala do nivel -------------------------------------------------
     O sensor entrega DISTANCIA em mm. Estas duas medidas definem a regra
     de tres que transforma milimetros em porcentagem de sump cheio:

        dist_100pc  -> sump cheio   (sensor perto da agua)
        dist_0pc    -> sump vazio   (sensor longe da agua)

     Exemplo do projeto: 200 mm = 100 %, 600 mm = 0 %.
     Medir os dois valores na instalacao e o unico ajuste de escala.     */
  uint16_t dist_100pc  = 200;   // mm ate a agua com o sump cheio
  uint16_t dist_0pc    = 600;   // mm ate a agua com o sump vazio

  /* ---- setpoints, agora em PORCENTAGEM (guardados x10) ---------------- */
  uint16_t liga_pct    = 400;   // 40,0 % - abaixo disso a bomba LIGA
  uint16_t desliga_pct = 600;   // 60,0 % - acima disso a bomba DESLIGA
  uint16_t hh_pct      = 900;   // 90,0 % - acima disso dispara o alarme HH
  uint16_t timeout_s   = 180;   // tempo maximo de bomba ligada
  uint16_t dist_min_mm = 200;   // zona morta do AJ-SR04M
  uint16_t dist_max_mm = 6000;  // alcance util do AJ-SR04M

  // ---- vazao da bomba de retorno ---------------------------------------
  // O fluximetro fica na SAIDA DA BOMBA DE RETORNO, que roda o tempo todo.
  // Guardamos a vazao de referencia medida com o rotor limpo e alarmamos
  // quando ela cai abaixo de uma fracao dela.
  uint16_t fluxo_ref_lh    = 900;  // L/h de referencia, com a bomba limpa
  uint8_t  fluxo_alerta_pc = 80;   // aviso de limpeza abaixo desta fracao
  uint8_t  fluxo_alarme_pc = 60;   // alarme abaixo desta fracao
  uint16_t fluxo_atraso_s  = 120;  // tempo abaixo do limite antes de acusar

  // ---- pH ---------------------------------------------------------------
  // Calibracao de dois pontos: guardamos a leitura crua do ADC em duas
  // solucoes tampao conhecidas e interpolamos entre elas.
  uint16_t ph_adc_baixo = 2030;    // leitura na solucao de pH 4,00
  uint16_t ph_adc_alto  = 1500;    // leitura na solucao de pH 6,86
  uint16_t ph_ref_baixo = 400;     // pH x100
  uint16_t ph_ref_alto  = 686;     // pH x100
  uint16_t ph_min_x100  = 780;     // alarme abaixo de 7,80
  uint16_t ph_max_x100  = 850;     // alarme acima de 8,50
  uint8_t  ph_ativo     = 1;       // 0 desativa o monitoramento

  // ---- controle de temperatura -----------------------------------------
  // Todos os valores de temperatura sao guardados multiplicados por 10.
  uint8_t  temp_ativo   = 1;       // 0 desliga o aquecedor por completo
  int16_t  sp_temp_x10  = 255;     // 25,5 C - setpoint, ajustado pela web
  int16_t  sp_min_x10   = 220;     // limite inferior aceito (22,0 C)
  int16_t  sp_max_x10   = 300;     // limite superior aceito (30,0 C)
  int16_t  temp_corte_x10 = 290;   // corte de seguranca: acima disso, desliga e trava
  uint16_t histerese_x10  = 5;     // 0,5 C - liga em SP-h, desliga em SP+h
  uint16_t tempo_min_s    = 30;    // tempo minimo em cada estado (anti curto-ciclo)
  uint16_t frio_min     = 30;      // min abaixo do setpoint ate acusar falha
  uint16_t nivel_seg_pct = 50;     // 5,0 % abaixo do "liga" bloqueia o aquecedor

  // ---- resfriamento por ventilador --------------------------------------
  // Mesma ideia da resistencia, com o sinal trocado: liga ACIMA do setpoint.
  // O ventilador sopra sobre a agua do sump e resfria por evaporacao, entao
  // cada hora ligado tambem gasta agua do reservatorio de reposicao.
  uint8_t  vent_ativo    = 1;      // 0 desliga o resfriamento por completo
  int16_t  sp_vent_x10   = 270;    // 27,0 C - acima disso o ventilador LIGA
  uint16_t vent_hist_x10 = 3;      // 0,3 C - liga em SP+h, desliga em SP-h
  uint16_t vent_tmin_s   = 60;     // tempo minimo em cada estado
  uint16_t vent_quente_min = 60;   // min ligado sem a agua cair ate acusar


  // ---- registro historico ------------------------------------------------
  uint16_t log_min      = 5;       // minutos entre uma amostra e a seguinte

  // ---- display -----------------------------------------------------------
  uint8_t  disp_modo    = 0;       // 0 = roda as telas, 1 = fica numa so
  uint8_t  disp_tela    = 0;       // qual tela, quando o modo e fixo (0 a 4)
  uint16_t rodizio_s    = 6;       // segundos em cada tela, no modo rodizio
  uint8_t  disp_alarme  = 1;       // 1 = alarme puxa a tela do problema
} cfg;

Preferences nvs;

/* ----------------------------------------------------------------------------
   5. ESTADO
   ---------------------------------------------------------------------------- */
/* A chave tem duas posicoes. Na montagem padrao (CHAVE_DOIS_CONTATOS = 0):

     posicao 1 -> contato FECHADO -> MODO_AUTO,   acende o LED verde
     posicao 0 -> contato ABERTO  -> MODO_MANUAL, acende o LED amarelo

   Em MODO_MANUAL o firmware nao repoe agua sozinho. Quem liga a bomba e o
   botao de pulso do painel (PIN_BT_BOMBA), e so enquanto ele estiver
   pressionado.

   O AQUECEDOR NAO OBEDECE A ESSA CHAVE, de proposito: ele e um subsistema
   separado, com os proprios alarmes. Deixar o aquario sem aquecimento
   porque alguem virou a chave do ATO para manual seria pior do que o
   problema que a chave resolve. Quem corta o aquecedor junto e a parada de
   emergencia remota, que e uma decisao consciente de quem esta olhando.

   MODO_FALHA so existe com CHAVE_DOIS_CONTATOS = 1, onde nenhum contato
   fechado significa fio rompido. Ele se comporta como desligado.          */
enum Modo    { MODO_FALHA, MODO_AUTO, MODO_MANUAL };
enum Estado  { EST_DESLIGADO, EST_NORMAL, EST_REPONDO, EST_ALARME };
enum Alarme  { ALM_NENHUM, ALM_HH, ALM_RESERVATORIO, ALM_SENSOR, ALM_TIMEOUT,
               ALM_PARADA, ALM_FILTRO };

/* A vazao da bomba de retorno tem lista propria: ela nao para a reposicao
   de agua, so avisa que o rotor precisa de limpeza.                        */
enum AlarmeFluxo { AFX_NENHUM, AFX_LIMPAR, AFX_CRITICO, AFX_PARADA };

/* O aquecedor tem a propria lista de falhas, separada da do ATO de proposito:
   um problema de temperatura nao deve parar a reposicao de agua, nem o
   contrario. Os dois subsistemas alarmam de forma independente.            */
enum AlarmeTemp { ALT_NENHUM, ALT_SENSOR, ALT_CORTE, ALT_NIVEL, ALT_SEM_AQUEC,
                  ALT_SEM_RESFRIA };

Modo    modo         = MODO_FALHA;
Estado  estado       = EST_DESLIGADO;

/* Botao de pulso da bomba, ja filtrado. So vale em MODO_MANUAL.
   'botaoLiberado' comeca falso de proposito: se o botao estiver preso,
   com defeito ou com o fio em curto no momento em que o ESP32 liga, a
   bomba NAO parte sozinha - e preciso soltar o botao uma vez para que ele
   passe a valer. Sem isso, um botao travado viraria uma bomba ligada
   indefinidamente a cada queda de energia.                               */
bool    botaoBomba     = false;
bool    botaoLiberado  = false;

/* Parada de emergencia pedida de fora (celular). Corta a reposicao e a
   resistencia e FICA TRAVADA ate alguem rearmar - de proposito: se voce
   parou o sistema de longe, foi porque viu algo errado, e nada deve voltar
   a ligar sozinho antes de alguem olhar o aquario. Sobrevive a reboot.   */
bool    paradaRemota = false;

/* Estado do canal com o Telegram. Escrito pela tarefa do core 0 e lido pelo
   core 1 (pagina web e display). Sao escalares de 32 bits alinhados, cuja
   leitura e escrita o Xtensa faz numa instrucao so - nao ha como ler "meio
   valor", entao nao precisa de mutex aqui.                                */
volatile bool     tgOnline   = false;
volatile uint32_t tgUltimoOk = 0;      // millis do ultimo contato que deu certo
volatile uint32_t tgFalhas   = 0;

/* Registro historico na planilha. */
volatile uint32_t logEnviadas = 0;     // linhas gravadas com sucesso
volatile uint32_t logFalhas   = 0;
volatile uint32_t logUltimoOk = 0;
Alarme  alarme       = ALM_NENHUM;

bool     bombaLigada   = false;
uint16_t medidaBruta   = 0;      // leitura crua do sensor, em mm
int16_t  nivelPct      = 0;      // nivel em porcentagem x10 (0 a 1000)
bool     leituraValida = false;
bool     boiaHH        = false;  // true = nivel alto no aquario
bool     boiaLOW       = false;  // true = reservatorio vazio
uint8_t  falhasSensor  = 0;
uint8_t  acertosSensor = 0;

uint32_t tBombaLigou   = 0;
uint32_t segundosBomba = 0;      // duracao do ciclo atual
uint32_t ciclosHoje    = 0;
uint32_t ultimaReposicao = 0;    // millis do fim da ultima reposicao

/* ---- medidor de fluxo ---------------------------------------------------- */
volatile uint32_t pulsosFluxo = 0;       // incrementado pela interrupcao
float     mediaFluxo     = 0.0f;         // filtro exponencial simples
uint16_t  fluxoAtual_lh  = 0;            // L/h instantaneo, media movel
uint8_t   fluxoPercent   = 0;            // % da vazao de referencia
AlarmeFluxo alarmeFluxo  = AFX_NENHUM;
uint32_t  tFluxoBaixo    = 0;            // millis desde que caiu do limite

/* ---- pH ------------------------------------------------------------------ */
int16_t  phAtual_x100 = 0;               // pH multiplicado por 100
bool     phValido     = false;
uint16_t phAdcBruto   = 0;
bool     phForaFaixa  = false;

/* ---- temperatura --------------------------------------------------------- */
OneWire            umFio(PIN_DS18B20);
DallasTemperature  ds18b20(&umFio);

AlarmeTemp alarmeTemp   = ALT_NENHUM;
int16_t  tempAtual_x10  = 0;
bool     tempValida     = false;
int16_t  spEfetivo_x10  = 255;      // o que a histerese persegue
bool     aquecedorOn    = false;
int16_t  ligaEm_x10     = 250;      // limiares calculados a partir do setpoint
int16_t  desligaEm_x10  = 260;
uint32_t tTrocaEstado   = 0;        // millis da ultima mudanca do aquecedor
uint32_t tFrioDesde     = 0;        // millis desde que ficou abaixo do setpoint
uint8_t  falhasTemp     = 0;

/* ---- ventilador ---------------------------------------------------------- */
bool     ventiladorOn     = false;
int16_t  ventLigaEm_x10   = 273;    // limiares calculados a partir do setpoint
int16_t  ventDesligaEm_x10 = 267;
uint32_t tTrocaVent       = 0;      // millis da ultima mudanca do ventilador
uint32_t tQuenteDesde     = 0;      // millis desde que ficou acima do setpoint


/* ---- interface do display ------------------------------------------------ */
#define N_TELAS 5
uint8_t  telaAtual      = 0;
uint32_t tUltimoBotao   = 0;        // 0 = rodizio automatico ligado
uint32_t tTroca         = 0;
bool     sireneOn       = false;

/* O YF-S201C entrega 450 pulsos por litro de agua. */
#define PULSOS_POR_LITRO 450.0f

void IRAM_ATTR contarPulso() { pulsosFluxo++; }

/* ----------------------------------------------------------------------------
   6. OBJETOS
   ---------------------------------------------------------------------------- */
#define OLED_LARG   128
#define OLED_ALT     64
#define OLED_ADDR  0x3C   // jumper de fabrica; 0x3D se voce mover o jumper
Adafruit_SSD1306 oled(OLED_LARG, OLED_ALT, &Wire, -1);
AsyncWebServer server(80);
bool oledOk = false;

/* ============================================================================
   LEITURA DO SENSOR - mediana de 5 amostras
   ============================================================================ */
static uint16_t umPulso() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(4);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  uint32_t us = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (us == 0) return 0;
  // 343 m/s -> 0,343 mm/us, ida e volta -> divide por 2
  return (uint16_t)(us * 0.1715f);
}

/* Converte a distancia medida em porcentagem de sump cheio, x10.

   O sensor mede a DISTANCIA ate a agua: quanto MENOR a distancia, MAIS
   agua tem no sump. A regra de tres inverte esse sentido e entrega um
   numero que cresce junto com o nivel - muito mais facil de ajustar.     */
static int16_t mmParaPorcento(uint16_t mm) {
  int32_t d0  = cfg.dist_0pc;            // sump vazio  -> 0 %
  int32_t d100 = cfg.dist_100pc;         // sump cheio  -> 100 %
  int32_t span = d0 - d100;
  if (span <= 0) return 0;               // faixa invalida

  int32_t pct = (d0 - (int32_t)mm) * 1000 / span;
  return (int16_t)constrain(pct, -100L, 1100L);   // deixa sobra para alarmar
}

static void lerSensor() {
  uint16_t a[5];
  for (uint8_t i = 0; i < 5; i++) {
    a[i] = umPulso();
    delay(60);                       // o AJ-SR04M precisa de intervalo entre disparos
  }
  // ordenacao por insercao (5 elementos)
  for (uint8_t i = 1; i < 5; i++) {
    uint16_t v = a[i]; int8_t j = i - 1;
    while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; j--; }
    a[j + 1] = v;
  }
  uint16_t mediana = a[2];

  bool ok = (mediana >= cfg.dist_min_mm && mediana <= cfg.dist_max_mm);

  if (ok) {
    medidaBruta = mediana;
    nivelPct    = mmParaPorcento(mediana);
    falhasSensor = 0;
    if (acertosSensor < 10) acertosSensor++;
    leituraValida = true;
  } else {
    acertosSensor = 0;
    if (falhasSensor < 250) falhasSensor++;
    if (falhasSensor >= 5) leituraValida = false;
  }
}

/* ============================================================================
   VAZAO DA BOMBA DE RETORNO  -  chamado uma vez por segundo

   O fluximetro fica na saida da bomba de retorno, que roda continuamente.
   O que interessa nao e um valor absoluto, e sim a QUEDA em relacao a vazao
   de referencia gravada com o rotor limpo. Calcificacao e sujeira derrubam a
   vazao aos poucos, e e essa tendencia que avisa a hora da limpeza.
   ============================================================================ */
static void lerFluxo() {
  noInterrupts();
  uint32_t p = pulsosFluxo;
  pulsosFluxo = 0;
  interrupts();

  // 450 pulsos por litro -> L/h
  float lh = p * 3600.0f / PULSOS_POR_LITRO;

  // media exponencial: a vazao pulsa com o rotor, nao interessa o instante
  mediaFluxo = (mediaFluxo * 0.85f) + (lh * 0.15f);
  fluxoAtual_lh = (uint16_t)lroundf(mediaFluxo);

  uint16_t ref = cfg.fluxo_ref_lh ? cfg.fluxo_ref_lh : 1;
  fluxoPercent = (uint8_t)constrain((int)(fluxoAtual_lh * 100L / ref), 0, 255);

  /* ---- avaliacao ------------------------------------------------------- */
  AlarmeFluxo novo = AFX_NENHUM;
  if (fluxoAtual_lh < 30)                       novo = AFX_PARADA;
  else if (fluxoPercent < cfg.fluxo_alarme_pc)  novo = AFX_CRITICO;
  else if (fluxoPercent < cfg.fluxo_alerta_pc)  novo = AFX_LIMPAR;

  // So confirma depois do atraso: bolha ou variacao de nivel nao conta
  if (novo == AFX_NENHUM) {
    tFluxoBaixo = 0;
    alarmeFluxo = AFX_NENHUM;
  } else {
    if (tFluxoBaixo == 0) tFluxoBaixo = millis();
    else if ((millis() - tFluxoBaixo) / 1000UL >= cfg.fluxo_atraso_s)
      alarmeFluxo = novo;
  }

}

/* ============================================================================
   pH  -  media de 16 leituras, convertida por calibracao de dois pontos
   ============================================================================ */
static void lerPh() {
  if (!cfg.ph_ativo) { phValido = false; return; }

  uint32_t soma = 0;
  for (uint8_t i = 0; i < 16; i++) { soma += analogRead(PIN_PH); delayMicroseconds(200); }
  phAdcBruto = soma / 16;

  // Fora da faixa util do ADC: eletrodo desligado ou cabo rompido.
  if (phAdcBruto < 60 || phAdcBruto > 4030) { phValido = false; return; }

  int32_t dAdc = (int32_t)cfg.ph_adc_alto - (int32_t)cfg.ph_adc_baixo;
  if (dAdc == 0) { phValido = false; return; }      // calibracao invalida

  int32_t dPh = (int32_t)cfg.ph_ref_alto - (int32_t)cfg.ph_ref_baixo;
  phAtual_x100 = cfg.ph_ref_baixo +
                 (int32_t)((phAdcBruto - (int32_t)cfg.ph_adc_baixo) * dPh / dAdc);
  phValido = true;

  phForaFaixa = (phAtual_x100 < (int16_t)cfg.ph_min_x100 ||
                 phAtual_x100 > (int16_t)cfg.ph_max_x100);
}

/* ============================================================================
   TEMPERATURA  -  DS18B20 + histerese + rele

   O DS18B20 leva 750 ms para converter em 12 bits. Em vez de travar o loop,
   pedimos a conversao e voltamos para buscar o resultado no ciclo seguinte.

   O controle e por histerese simples, nao PID: liga em SP-h, desliga em
   SP+h, com tempo minimo em cada estado para o rele nao ficar chaveando.
   Agua de 72 L tem inercia termica de sobra - PID aqui so acrescentaria
   parametros para alguem errar.
   ============================================================================ */
static void acionarAquecedor(bool ligar) {
  if (ligar != aquecedorOn) tTrocaEstado = millis();
  aquecedorOn = ligar;
  digitalWrite(PIN_RELE_AQUECEDOR, RELE_ATIVO_LOW ? (ligar ? LOW : HIGH)
                                                  : (ligar ? HIGH : LOW));
}

static void lerTemperatura() {
  static bool conversaoPedida = false;

  if (!conversaoPedida) {
    ds18b20.requestTemperatures();
    conversaoPedida = true;
    return;                                  // volta daqui a 1 s
  }
  conversaoPedida = false;

  float t = ds18b20.getTempCByIndex(0);
  if (t <= -100.0f || t > 85.0f) {           // -127 = sensor ausente
    if (falhasTemp < 250) falhasTemp++;
    if (falhasTemp >= 3) tempValida = false;
    return;
  }
  falhasTemp = 0;
  tempAtual_x10 = (int16_t)lroundf(t * 10.0f);
  tempValida = true;
}

static void acionarVentilador(bool ligar) {
#if VENTILADOR
  if (ligar != ventiladorOn) tTrocaVent = millis();
  ventiladorOn = ligar;
  digitalWrite(PIN_RELE_VENTILADOR, RELE_ATIVO_LOW ? (ligar ? LOW : HIGH)
                                                   : (ligar ? HIGH : LOW));
#else
  (void)ligar;
#endif
}

static void controlarTemperatura() {
  /* ---- setpoint em uso ---- */
  spEfetivo_x10 = constrain(cfg.sp_temp_x10, cfg.sp_min_x10, cfg.sp_max_x10);

  ligaEm_x10    = spEfetivo_x10 - (int16_t)cfg.histerese_x10;
  desligaEm_x10 = spEfetivo_x10 + (int16_t)cfg.histerese_x10;

  /* ---- parada de emergencia remota: corta o aquecedor junto ---- */
  if (paradaRemota) { acionarAquecedor(false); return; }

  /* ---- desligado por configuracao ---- */
  if (!cfg.temp_ativo) {
    acionarAquecedor(false);
    alarmeTemp = ALT_NENHUM;
    return;
  }

  /* ---- alarme travado: so sai pelo rearme ---- */
  if (alarmeTemp == ALT_CORTE) { acionarAquecedor(false); return; }

  /* ---- sensor fora do ar: fail-safe e desligar ---- */
  if (!tempValida) {
    acionarAquecedor(false);
    alarmeTemp = ALT_SENSOR;
    return;
  }
  if (alarmeTemp == ALT_SENSOR) alarmeTemp = ALT_NENHUM;

  /* ---- corte de seguranca por temperatura alta ---- */
  if (tempAtual_x10 >= cfg.temp_corte_x10) {
    acionarAquecedor(false);
    alarmeTemp = ALT_CORTE;
    return;
  }

  /* ---- nivel baixo demais: aquecedor pode ficar exposto ao ar ---- */
  if (leituraValida &&
      nivelPct < (int16_t)cfg.liga_pct - (int16_t)cfg.nivel_seg_pct) {
    acionarAquecedor(false);
    alarmeTemp = ALT_NIVEL;
    return;
  }
  if (alarmeTemp == ALT_NIVEL) alarmeTemp = ALT_NENHUM;

  /* ---- histerese --------------------------------------------------------
     Liga quando a agua cai ate SP - h; desliga quando sobe ate SP + h.
     Entre os dois limiares nada muda: e essa banda morta que impede o
     aquecedor de ligar e desligar sem parar.

     O tempo minimo em cada estado e uma segunda trava contra curto-ciclo,
     util se alguem configurar uma histerese muito estreita.                */
  uint32_t noEstado = (millis() - tTrocaEstado) / 1000UL;
  bool podeTrocar = (noEstado >= cfg.tempo_min_s);

  if (aquecedorOn) {
    if (tempAtual_x10 >= desligaEm_x10 && podeTrocar) acionarAquecedor(false);
  } else {
    /* Trava dura: nunca aquecer e resfriar ao mesmo tempo. As duas faixas ja
       sao obrigadas a ficar separadas por 1,0 C na validacao dos ajustes, mas
       o tempo minimo em cada estado pode segurar um dos dois por um momento
       dentro da faixa do outro. Esta linha resolve sem depender disso.    */
    if (tempAtual_x10 <= ligaEm_x10 && podeTrocar && !ventiladorOn)
      acionarAquecedor(true);
  }

  /* ---- aquecedor pedindo calor e agua sem subir: alguma coisa quebrou ---- */
  if ((spEfetivo_x10 - tempAtual_x10) > 20) {          // mais de 2,0 C abaixo
    if (tFrioDesde == 0) tFrioDesde = millis();
    else if ((millis() - tFrioDesde) / 60000UL >= cfg.frio_min)
      alarmeTemp = ALT_SEM_AQUEC;
  } else {
    tFrioDesde = 0;
    if (alarmeTemp == ALT_SEM_AQUEC) alarmeTemp = ALT_NENHUM;
  }
}

/* ============================================================================
   RESFRIAMENTO  -  ventilador sobre o sump

   Espelho da resistencia, com o sinal trocado: liga ACIMA do setpoint. Roda
   DEPOIS de controlarTemperatura(), e por isso consegue ter a ultima palavra
   - quando o ventilador liga, ele desliga a resistencia na hora.

   Nao obedece a chave AUTO/MANUAL, igual a resistencia: ela manda na agua de
   reposicao, nao no clima do aquario.

   Lembrete de quem vai calibrar: resfriar aqui e EVAPORAR. Cada hora de
   ventilador tira agua do sump, que o ATO repoe do reservatorio. Em semana
   quente o reservatorio dura bem menos do que de costume.
   ============================================================================ */
static void controlarVentilador() {
#if VENTILADOR
  ventLigaEm_x10    = cfg.sp_vent_x10 + (int16_t)cfg.vent_hist_x10;
  ventDesligaEm_x10 = cfg.sp_vent_x10 - (int16_t)cfg.vent_hist_x10;

  /* ---- parada de emergencia remota: corta o ventilador junto ---- */
  if (paradaRemota) { acionarVentilador(false); return; }

  /* ---- desligado por configuracao ---- */
  if (!cfg.vent_ativo) {
    acionarVentilador(false);
    if (alarmeTemp == ALT_SEM_RESFRIA) alarmeTemp = ALT_NENHUM;
    return;
  }

  /* ---- sensor fora do ar: sem leitura nao ha como decidir ---- */
  if (!tempValida) { acionarVentilador(false); return; }

  /* ---- histerese, ao contrario da resistencia ---- */
  uint32_t noEstado = (millis() - tTrocaVent) / 1000UL;
  bool podeTrocar = (noEstado >= cfg.vent_tmin_s);

  if (ventiladorOn) {
    if (tempAtual_x10 <= ventDesligaEm_x10 && podeTrocar) acionarVentilador(false);
  } else {
    if (tempAtual_x10 >= ventLigaEm_x10 && podeTrocar) acionarVentilador(true);
  }

  /* O ventilador tem prioridade sobre a resistencia: se os dois quiserem
     agir, quem esfria ganha. Agua quente demais mata mais rapido do que agua
     fria demais.                                                          */
  if (ventiladorOn && aquecedorOn) acionarAquecedor(false);

  /* ---- ventilador soprando e a agua nao cede: falta vazao de ar, esta
     tampado, ou o dia venceu o sistema. Avisa sem travar nada.

     A margem e de 1,0 C, nao 2,0 como a da resistencia, e a razao e o corte
     de seguranca: com os padroes de fabrica - ventilador em 27,0 e corte em
     29,0 - uma margem de 2,0 so dispararia EM CIMA do corte, que ja travou o
     sistema. O aviso tem de caber na janela entre os dois, senao nao existe.

     Se alguem apertar o ventilador contra o corte a ponto de fechar essa
     janela, este aviso simplesmente nao dispara - e o proprio corte faz o
     papel de avisar, so que travando.                                    */
  if (ventiladorOn && (tempAtual_x10 - cfg.sp_vent_x10) > 10) {   // 1,0 C acima
    if (tQuenteDesde == 0) tQuenteDesde = millis();
    else if ((millis() - tQuenteDesde) / 60000UL >= cfg.vent_quente_min) {
      /* nao atropela um alarme travado, como o corte por temperatura alta */
      if (alarmeTemp == ALT_NENHUM) alarmeTemp = ALT_SEM_RESFRIA;
    }
  } else {
    tQuenteDesde = 0;
    if (alarmeTemp == ALT_SEM_RESFRIA) alarmeTemp = ALT_NENHUM;
  }
#endif
}

static void lerEntradasDigitais() {
  bool hh  = (digitalRead(PIN_BOIA_HH)  == LOW);
  bool low = (digitalRead(PIN_BOIA_LOW) == LOW);
  boiaHH  = BOIA_HH_ATIVA_LOW  ? hh  : !hh;
  boiaLOW = BOIA_LOW_ATIVA_LOW ? low : !low;

#if CHAVE_DOIS_CONTATOS
  /* Chave de duas posicoes, cada uma fechando um contato.
     Nenhum fechado = fio rompido ou chave defeituosa -> MODO_FALHA.        */
  bool cAuto   = (digitalRead(PIN_CH_AUTO)   == LOW);
  bool cManual = (digitalRead(PIN_CH_MANUAL) == LOW);
  if      (cAuto && !cManual) modo = MODO_AUTO;
  else if (cManual && !cAuto) modo = MODO_MANUAL;
  else                        modo = MODO_FALHA;
#else
  /* Um contato so. Fechado = automatico; aberto = manual.
     MODO_FALHA nao acontece nesta montagem: um fio rompido le "aberto" e
     vira MANUAL, que nao aciona nada. A falha cai sozinha no lado seguro,
     ao preco de nao saber dizer se foi o fio ou se foi voce.               */
  modo = (digitalRead(PIN_CH_AUTO) == LOW) ? MODO_AUTO : MODO_MANUAL;
#endif
}

/* ============================================================================
   BOTOES DE PULSO DO DISPLAY

   Dois botoes trocam a tela. Depois de 60 s sem ninguem apertar nada, o
   display volta a girar as telas sozinho.
   ============================================================================ */
static void lerBotoes() {
  static bool antProx = false, antAnt = false;
  static uint32_t tDebounce = 0;

  if (millis() - tDebounce < 60) return;

  bool prox = (digitalRead(PIN_BT_PROX) == LOW);
  bool ant  = (digitalRead(PIN_BT_ANT)  == LOW);

  if (prox && !antProx) {
    telaAtual = (telaAtual + 1) % N_TELAS;
    tUltimoBotao = millis();
    tDebounce = millis();
  }
  if (ant && !antAnt) {
    telaAtual = (telaAtual + N_TELAS - 1) % N_TELAS;
    tUltimoBotao = millis();
    tDebounce = millis();
  }
  antProx = prox; antAnt = ant;

  // volta ao rodizio automatico depois de um minuto parado
  if (tUltimoBotao && (millis() - tUltimoBotao > 60000UL)) tUltimoBotao = 0;
}

/* ============================================================================
   BOTAO DE PULSO DA BOMBA

   Aqui interessa o NIVEL do botao, nao a borda: a bomba anda enquanto ele
   estiver pressionado. Por isso o filtro e diferente do dos botoes de tela -
   espera o sinal ficar parado 40 ms antes de aceitar a mudanca, nos dois
   sentidos. Filtrar so a descida deixaria a bomba presa num repique.
   ============================================================================ */
static void lerBotaoBomba() {
  static bool     bruto   = false;
  static bool     estavel = false;
  static uint32_t tMudou  = 0;

  bool agora = (digitalRead(PIN_BT_BOMBA) == LOW);
  if (agora != bruto) { bruto = agora; tMudou = millis(); }
  if ((millis() - tMudou) >= 40 && estavel != bruto) estavel = bruto;

  botaoBomba = estavel;

  /* So libera quando o sinal CRU tambem esta solto. Olhar apenas o sinal
     filtrado liberaria a bomba durante os 40 ms de filtro - ou seja, com o
     botao preso no instante em que o ESP32 liga, que e exatamente o caso
     que esta trava existe para cobrir.                                    */
  if (!bruto && !estavel) botaoLiberado = true;
}

/* ============================================================================
   ACIONAMENTO DA BOMBA
   ============================================================================ */
/* Helper unico para os quatro reles. */
static inline void rele(uint8_t pino, bool acionar) {
  digitalWrite(pino, RELE_ATIVO_LOW ? (acionar ? LOW : HIGH)
                                    : (acionar ? HIGH : LOW));
}

static void acionarBomba(bool ligar) {
  if (ligar && !bombaLigada) {
    tBombaLigou = millis();
    ciclosHoje++;
  }
  if (!ligar && bombaLigada) {
    ultimaReposicao = millis();
    segundosBomba = 0;
  }
  bombaLigada = ligar;
  rele(PIN_RELE_REPOSICAO, ligar);
}

/* A parada de emergencia e gravada separada da configuracao: ela nao e um
   ajuste, e um estado operacional. Fica no NVS para que uma queda de energia
   durante a parada nao traga o sistema de volta ligando bomba sozinho.    */
static void gravarParada(bool parar) {
  paradaRemota = parar;
  nvs.begin("ato", false);
  nvs.putUChar("prem", parar ? 1 : 0);
  nvs.end();
  if (parar) {
    acionarBomba(false);
    acionarAquecedor(false);
    acionarVentilador(false);
  }
}

static void dispararAlarme(Alarme a) {
  acionarBomba(false);
  alarme = a;
  estado = EST_ALARME;
}

/* ============================================================================
   MAQUINA DE ESTADOS
   ============================================================================ */
static void controlar() {
  if (bombaLigada) segundosBomba = (millis() - tBombaLigou) / 1000;

  /* --- Prioridade 1: protecoes de hardware, valem em QUALQUER modo --------- */
  if (boiaHH) {
    /* A boia fica no AQUARIO. Num sump interno o volume total nao muda
       sozinho, entao o nivel do sump diz QUAL e a causa:

         sump tambem alto -> entrou agua demais no sistema (a reposicao
                             passou do ponto, ou alguem encheu na mao)
         sump BAIXO       -> o volume so se redistribuiu. Se o aquario subiu
                             enquanto o sump desceu, o que esta entre os dois
                             esta restrito: perlon e midias sujos.

       A segunda e a traicoeira. Sem este cruzamento o ATO ve "sump baixo",
       conclui evaporacao e comeca a repor - enchendo um aquario que ja esta
       alto. Quando o filtro cede, tudo despenca no sump de uma vez.

       Sem leitura valida do ultrassonico nao da para inferir nada, e fica o
       alarme generico.                                                    */
    if (leituraValida && nivelPct <= (int16_t)cfg.desliga_pct)
      dispararAlarme(ALM_FILTRO);
    else
      dispararAlarme(ALM_HH);
    return;                                                    // trava ate reset
  }

  if (paradaRemota) {                                          // parada pelo celular
    acionarBomba(false);
    alarme = ALM_PARADA;
    estado = EST_ALARME;
    return;
  }

  if (alarme == ALM_HH || alarme == ALM_TIMEOUT ||
      alarme == ALM_FILTRO) {                                  // alarmes travados
    acionarBomba(false);
    estado = EST_ALARME;
    return;
  }

  if (boiaLOW) {                                               // auto-recupera
    acionarBomba(false);
    alarme = ALM_RESERVATORIO;
    estado = EST_ALARME;
    return;
  }
  if (alarme == ALM_RESERVATORIO) alarme = ALM_NENHUM;

  /* --- Prioridade 2: timeout da bomba -------------------------------------- */
  if (bombaLigada && segundosBomba >= cfg.timeout_s) {
    dispararAlarme(ALM_TIMEOUT);
    return;
  }

  /* --- Prioridade 3: chave seletora ---------------------------------------- */
  if (modo == MODO_FALHA) {
    acionarBomba(false);
    alarme = ALM_NENHUM;
    estado = EST_DESLIGADO;
    return;
  }

  /* MODO_MANUAL: nada acontece sozinho. A bomba anda enquanto o botao do
     painel estiver pressionado e nada mais.

     As protecoes de cima continuam valendo e nesta ordem: boia HH, parada
     remota, alarmes travados, boia do reservatorio e o timeout da bomba.
     Ou seja, segurar o botao NAO fura nenhuma delas - inclusive o timeout,
     que e justamente o que salva o aquario se o botao emperrar pressionado. */
  if (modo == MODO_MANUAL) {
    bool pedido = botaoBomba && botaoLiberado;
    acionarBomba(pedido);
    alarme = ALM_NENHUM;
    estado = pedido ? EST_REPONDO : EST_DESLIGADO;
    return;
  }

  /* --- Prioridade 4: automatico, depende do sensor ------------------------- */
  if (!leituraValida) {
    acionarBomba(false);
    alarme = ALM_SENSOR;
    estado = EST_ALARME;
    return;
  }
  if (alarme == ALM_SENSOR) {
    if (acertosSensor < 5) { acionarBomba(false); return; }    // espera estabilizar
    alarme = ALM_NENHUM;
  }

  /* Aviso antecipado por software. Com a boia la em cima no aquario, este
     limiar deixou de ser reserva dela: ele acusa o sump cheio ANTES de a
     agua chegar na boia, e so vale quando o excesso e de volume mesmo.   */
  if (nivelPct >= (int16_t)cfg.hh_pct) {
    dispararAlarme(ALM_HH);
    return;
  }

  if (bombaLigada) {
    /* Em porcentagem o sentido fica natural: sobe ate o "desliga",
       desce ate o "liga".                                            */
    if (nivelPct >= (int16_t)cfg.desliga_pct) acionarBomba(false);
  } else {
    if (nivelPct <= (int16_t)cfg.liga_pct) acionarBomba(true);
  }

  estado = bombaLigada ? EST_REPONDO : EST_NORMAL;
}

/* ============================================================================
   SINALIZACAO - LEDs e buzzer
   ============================================================================ */
/* Reune tudo o que deve fazer barulho: alarmes do ATO, da temperatura e a
   parada completa da bomba de retorno. Vazao apenas caindo nao aciona a
   sirene - e aviso de manutencao, nao emergencia.                          */
static bool haEmergencia() {
  bool a = (estado == EST_ALARME) &&
           (alarme == ALM_HH || alarme == ALM_TIMEOUT ||
            alarme == ALM_SENSOR || alarme == ALM_FILTRO);
  bool t = (alarmeTemp == ALT_CORTE || alarmeTemp == ALT_SEM_AQUEC ||
            alarmeTemp == ALT_SENSOR);
  bool f = (alarmeFluxo == AFX_PARADA || alarmeFluxo == AFX_CRITICO);
  return a || t || f;
}

static bool haAlarme() {
  return (estado == EST_ALARME) || (alarmeTemp != ALT_NENHUM) ||
         (alarmeFluxo != AFX_NENHUM) || (modo == MODO_FALHA);
}

static void sinalizar() {
  bool pisca = (millis() / 400) % 2;

  digitalWrite(PIN_LED_AUTO,   modo == MODO_AUTO);
  digitalWrite(PIN_LED_MANUAL, modo == MODO_MANUAL);
  digitalWrite(PIN_LED_ALARME, haAlarme() && pisca);

  /* Sirene intermitente: 1 s ligada, 2 s desligada. Continuo cansa e a
     pessoa acaba desligando o sistema so para calar o barulho.             */
  bool tocar = false;
  if (haEmergencia()) tocar = ((millis() / 1000) % 3) == 0;
  if (tocar != sireneOn) {
    sireneOn = tocar;
    rele(PIN_RELE_SIRENE, tocar);
  }
}

/* ============================================================================
   OLED SSD1306 128x64

   Neste modelo a faixa superior de 16 pixels e FISICAMENTE amarela e o resto
   azul - nao da para trocar por software. Por isso o titulo e o modo ficam
   nos 16 primeiros pixels, e todo o resto do painel na area azul.
   ============================================================================ */
static const char* textoEstado() {
  switch (estado) {
    case EST_NORMAL:    return "NORMAL";
    case EST_REPONDO:   return "REPONDO";
    case EST_DESLIGADO: return "DESLIGADO";
    default:            return "ALARME";
  }
}

static const char* textoAlarme() {          // usado na web e na API
  switch (alarme) {
    case ALM_HH:           return "NIVEL ALTO - AGUA DEMAIS NO SISTEMA";
    case ALM_FILTRO:       return "FILTRO SUJO - AQUARIO ALTO E SUMP BAIXO";
    case ALM_RESERVATORIO: return "RESERVATORIO VAZIO";
    case ALM_SENSOR:       return "FALHA DO SENSOR DE NIVEL";
    case ALM_TIMEOUT:      return "TEMPO EXCEDIDO";
    case ALM_PARADA:       return "PARADA DE EMERGENCIA PELO CELULAR";
    default:               return "";
  }
}

static const char* textoAlarmeFluxo() {
  switch (alarmeFluxo) {
    case AFX_LIMPAR:  return "VAZAO CAINDO - PROGRAME A LIMPEZA DO ROTOR";
    case AFX_CRITICO: return "VAZAO BAIXA - LIMPE O ROTOR DA BOMBA DE RETORNO";
    case AFX_PARADA:  return "BOMBA DE RETORNO PAROU";
    default:          return "";
  }
}

static const char* textoAlarmeTemp() {
  switch (alarmeTemp) {
    case ALT_SENSOR:    return "FALHA DO SENSOR DE TEMPERATURA";
    case ALT_CORTE:     return "CORTE POR TEMPERATURA ALTA";
    case ALT_NIVEL:     return "NIVEL BAIXO - AQUECEDOR BLOQUEADO";
    case ALT_SEM_AQUEC: return "AGUA NAO AQUECE - VERIFIQUE A RESISTENCIA";
    case ALT_SEM_RESFRIA: return "AGUA NAO ESFRIA - VENTILADOR NAO DA CONTA";
    default:            return "";
  }
}

static const char* alarmeTempCurto() {
  switch (alarmeTemp) {
    case ALT_SENSOR:    return "SEM SENSOR";
    case ALT_CORTE:     return "TEMP ALTA!";
    case ALT_NIVEL:     return "NIVEL BAIXO";
    case ALT_SEM_AQUEC: return "NAO AQUECE";
    case ALT_SEM_RESFRIA: return "NAO ESFRIA";
    default:            return "";
  }
}

static const char* alarmeCurto() {          // cabe nos 13 caracteres do OLED
  switch (alarme) {
    case ALM_HH:           return "NIVEL ALTO!";
    case ALM_FILTRO:       return "FILTRO SUJO";
    case ALM_RESERVATORIO: return "RESERV.VAZIO";
    case ALM_SENSOR:       return "FALHA SENSOR";
    case ALM_TIMEOUT:      return "TEMPO EXCED.";
    case ALM_PARADA:       return "PARADA REMOTA";
    default:               return "";
  }
}

/* Corte transversal do sump, do mesmo jeito que a pagina web mostra. */
static void desenharSump(int x, int y, int w, int h) {
  oled.drawRect(x, y, w, h, SSD1306_WHITE);

  /* Agora e direto: a porcentagem vira altura de agua na caixinha. */
  int v = leituraValida ? constrain((int)nivelPct, 0, 1000) : 500;
  int alturaAgua = (long)(h - 4) * v / 1000;
  int ySup = y + h - 2 - alturaAgua;

  for (int i = ySup + 2; i < y + h - 1; i += 2)
    oled.drawFastHLine(x + 1, i, w - 2, SSD1306_WHITE);
  if (leituraValida) oled.drawFastHLine(x + 1, ySup, w - 2, SSD1306_WHITE);

  // marcas de setpoint, pontilhadas
  const uint16_t sp[3] = { cfg.liga_pct, cfg.desliga_pct, cfg.hh_pct };
  for (uint8_t k = 0; k < 3; k++) {
    int ys = y + h - 2 - (int)((long)(h - 4) * constrain((int)sp[k], 0, 1000) / 1000);
    for (int xx = x + 2; xx < x + w - 2; xx += 3)
      oled.drawPixel(xx, ys, SSD1306_WHITE);
  }
}

/* ----------------------------------------------------------------------------
   Cabecalho comum: a faixa amarela de 16 pixels leva o nome da tela, o modo
   da chave e o numero da tela. Assim a pessoa sempre sabe onde esta.
   ---------------------------------------------------------------------------- */
static void cabecalho(const char* titulo) {
  char l[10];
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 1);
  oled.print(titulo);
  snprintf(l, sizeof(l), "%d/%d", telaAtual + 1, N_TELAS);
  oled.setCursor(OLED_LARG - strlen(l) * 6, 1);
  oled.print(l);
  oled.drawFastHLine(0, 12, OLED_LARG, SSD1306_WHITE);
}

/* Barra invertida piscando na base, para alarme. */
static void rodapeAlarme(const char* txt) {
  if ((millis() / 400) % 2) {
    oled.fillRect(0, 53, OLED_LARG, 11, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
  }
  oled.setCursor(2, 55);
  oled.print(txt);
  oled.setTextColor(SSD1306_WHITE);
}

/* ---------------- TELA 1: sump e reposicao ---------------- */
static void telaSump() {
  char l[20];
  oled.clearDisplay();
  cabecalho("SUMP / ATO");

  desenharSump(0, 17, 38, 34);

  oled.setTextSize(2);
  oled.setCursor(44, 17);
  if (leituraValida) {
    snprintf(l, sizeof(l), "%d", (nivelPct + 5) / 10);
    oled.print(l);
  } else oled.print(F("--"));
  oled.setTextSize(1);
  oled.setCursor(110, 24);
  oled.print(F("%"));

  snprintf(l, sizeof(l), "%u-%u%%  %umm", cfg.liga_pct / 10, cfg.desliga_pct / 10,
           medidaBruta);
  oled.setCursor(44, 35);
  oled.print(l);

  oled.setCursor(44, 45);
  if (bombaLigada) { snprintf(l, sizeof(l), "REPONDO %lus",
                              (unsigned long)segundosBomba); oled.print(l); }
  else             oled.print(F("bomba OFF"));

  if (estado == EST_ALARME) rodapeAlarme(alarmeCurto());
  else {
    oled.setCursor(0, 55);
    oled.print(modo == MODO_AUTO ? F("AUTOMATICO") :
               modo == MODO_MANUAL ? F("MANUAL") : F("CHAVE?"));
  }
  oled.display();
}

/* ---------------- TELA 2: temperatura ---------------- */
static void telaTemperatura() {
  char l[22];
  oled.clearDisplay();
  cabecalho("TEMPERATURA");

  oled.setTextSize(2);
  oled.setCursor(0, 17);
  if (tempValida) {
    snprintf(l, sizeof(l), "%d.%d", tempAtual_x10 / 10, abs(tempAtual_x10) % 10);
    oled.print(l);
  } else oled.print(F("--.-"));
  oled.setTextSize(1);
  oled.setCursor(52, 24);
  oled.print(F("C"));

  snprintf(l, sizeof(l), "alvo %d.%d", spEfetivo_x10 / 10, abs(spEfetivo_x10) % 10);
  oled.setCursor(66, 18);
  oled.print(l);
  snprintf(l, sizeof(l), "%d.%d-%d.%d", ligaEm_x10 / 10, abs(ligaEm_x10) % 10,
           desligaEm_x10 / 10, abs(desligaEm_x10) % 10);
  oled.setCursor(66, 28);
  oled.print(l);

  /* regua da banda de histerese */
  int16_t e0 = ligaEm_x10 - 5, e1 = desligaEm_x10 + 5;
  int16_t faixa = e1 - e0; if (faixa < 1) faixa = 1;
  const int RX = 2, RY = 40, RW = OLED_LARG - 4, RH = 7;
  oled.drawFastHLine(RX, RY + RH, RW, SSD1306_WHITE);
  int xl = RX + (long)RW * (ligaEm_x10 - e0) / faixa;
  int xd = RX + (long)RW * (desligaEm_x10 - e0) / faixa;
  for (int x = xl; x <= xd; x += 3) oled.drawPixel(x, RY + RH - 3, SSD1306_WHITE);
  oled.drawFastVLine(xl, RY + 1, RH - 1, SSD1306_WHITE);
  oled.drawFastVLine(xd, RY + 1, RH - 1, SSD1306_WHITE);
  if (tempValida) {
    int xm = constrain((int)(RX + (long)RW * (tempAtual_x10 - e0) / faixa), RX, RX + RW);
    oled.fillTriangle(xm, RY + RH - 1, xm - 3, RY, xm + 3, RY, SSD1306_WHITE);
  }

  if (alarmeTemp != ALT_NENHUM) rodapeAlarme(alarmeTempCurto());
  else {
    oled.setCursor(0, 55);
    if      (ventiladorOn) oled.print(F("ventilador LIGADO"));
    else if (aquecedorOn)  oled.print(F("resistencia LIGADA"));
    else                   oled.print(F("em repouso"));
  }
  oled.display();
}

/* ---------------- TELA 3: aquario (pH e vazao) ---------------- */
static void telaAquario() {
  char l[22];
  oled.clearDisplay();
  cabecalho("AQUARIO");

  oled.setCursor(0, 17);
  oled.print(F("pH"));
  oled.setTextSize(2);
  oled.setCursor(20, 15);
  if (phValido) {
    snprintf(l, sizeof(l), "%d.%02d", phAtual_x100 / 100, abs(phAtual_x100) % 100);
    oled.print(l);
  } else oled.print(F("--.--"));
  oled.setTextSize(1);
  if (phValido && phForaFaixa && ((millis() / 400) % 2)) {
    oled.setCursor(98, 21);
    oled.print(F("FORA"));
  }

  snprintf(l, sizeof(l), "retorno %4u L/h", fluxoAtual_lh);
  oled.setCursor(0, 34);
  oled.print(l);

  /* barra da vazao em relacao a referencia */
  oled.drawRect(0, 44, OLED_LARG, 7, SSD1306_WHITE);
  int larg = (int)((OLED_LARG - 4) * min((int)fluxoPercent, 100) / 100);
  if (larg > 0) oled.fillRect(2, 46, larg, 3, SSD1306_WHITE);
  snprintf(l, sizeof(l), "%u%% da referencia", fluxoPercent);
  oled.setCursor(0, 55);
  oled.print(l);

  if (alarmeFluxo != AFX_NENHUM) rodapeAlarme(
      alarmeFluxo == AFX_PARADA ? "RETORNO PAROU!" :
      alarmeFluxo == AFX_CRITICO ? "LIMPAR ROTOR!" : "vazao caindo");
  oled.display();
}

/* ---------------- TELA 4: boias e entradas ---------------- */
static void telaEntradas() {
  oled.clearDisplay();
  cabecalho("BOIAS / ENTRADAS");

  const char* linhas[4];
  linhas[0] = boiaHH  ? "alto aquario.ACIONADA" : "alto aquario....livre";
  linhas[1] = boiaLOW ? "LOW reserv..VAZIO"    : "LOW reserv..com agua";
  linhas[2] = leituraValida ? "sensor nivel..OK"  : "sensor nivel..FALHA";
  linhas[3] = tempValida    ? "DS18B20.......OK"  : "DS18B20.......FALHA";
  for (uint8_t i = 0; i < 4; i++) {
    oled.setCursor(0, 17 + i * 9);
    oled.print(linhas[i]);
  }

  oled.setCursor(0, 55);
  if (modo == MODO_AUTO)        oled.print(F("chave: AUTOMATICO"));
  else if (modo == MODO_MANUAL) oled.print((botaoBomba && botaoLiberado)
                                  ? F("MANUAL - botao ON")
                                  : F("MANUAL - aguardando"));
  else                          oled.print(F("CHAVE SEM CONTATO!"));
  oled.display();
}

/* ---------------- TELA 5: rede e saidas ---------------- */
static void telaRede() {
  char l[24];
  oled.clearDisplay();
  cabecalho("REDE / SAIDAS");

  oled.setCursor(0, 17);
  if (WiFi.status() == WL_CONNECTED) {
    oled.print(WiFi.localIP().toString());
    oled.setCursor(0, 27);
    oled.print(F("ato-aquario.local"));
  } else {
    oled.print(F("ATO-Aquario"));
    oled.setCursor(0, 27);
    oled.print(F("192.168.4.1"));
  }

  snprintf(l, sizeof(l), "reposicao %s", bombaLigada ? "ON " : "off");
  oled.setCursor(0, 38);  oled.print(l);
  snprintf(l, sizeof(l), "aquec %s  vent %s",
           aquecedorOn  ? "ON " : "off",
           ventiladorOn ? "ON " : "off");
  oled.setCursor(0, 47);  oled.print(l);

#if TG_ATIVO
  /* Mostra ha quanto tempo foi o ultimo contato com o Telegram. Se esse
     numero so cresce, o acesso remoto esta fora do ar - e melhor descobrir
     olhando o display do que no dia em que o alarme nao chegar.          */
  if (tgUltimoOk == 0) snprintf(l, sizeof(l), "telegram  ...");
  else {
    uint32_t min = (millis() - tgUltimoOk) / 60000UL;
    if (min < 2) snprintf(l, sizeof(l), "telegram  ok");
    else         snprintf(l, sizeof(l), "telegram %lum", (unsigned long)min);
  }
#else
  snprintf(l, sizeof(l), "telegram  off");
#endif
  oled.setCursor(0, 56);  oled.print(l);

  snprintf(l, sizeof(l), "%lu h", (unsigned long)(millis() / 3600000UL));
  oled.setCursor(OLED_LARG - strlen(l) * 6, 17);
  oled.print(l);
  oled.display();
}

/* ---------------- despachante ---------------- */
static void atualizarOled() {
  if (!oledOk) return;

  /* Os botoes sempre tem a palavra final: depois de um toque, o display
     obedece a pessoa por um minuto, seja qual for o modo configurado.    */
  if (tUltimoBotao == 0) {

    /* Alarme puxa a tela do problema, se estiver habilitado. Vale nos dois
       modos: numa emergencia, ver o alarme importa mais que a preferencia. */
    bool puxou = false;
    if (cfg.disp_alarme) {
      if      (estado == EST_ALARME)       { telaAtual = 0; puxou = true; }
      else if (alarmeTemp != ALT_NENHUM)   { telaAtual = 1; puxou = true; }
      else if (alarmeFluxo != AFX_NENHUM)  { telaAtual = 2; puxou = true; }
    }

    if (!puxou) {
      if (cfg.disp_modo == 1) {
        telaAtual = cfg.disp_tela % N_TELAS;      // fixa na escolhida
      } else if (millis() - tTroca >= (uint32_t)cfg.rodizio_s * 1000UL) {
        tTroca = millis();
        telaAtual = (telaAtual + 1) % N_TELAS;
      }
    }
  }

  switch (telaAtual) {
    case 0:  telaSump();        break;
    case 1:  telaTemperatura(); break;
    case 2:  telaAquario();     break;
    case 3:  telaEntradas();    break;
    default: telaRede();        break;
  }
}

/* ============================================================================
   PAGINA WEB
   ============================================================================ */
static const char PAGINA[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="pt-BR"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ATO - Sump</title><style>
:root{
  --abismo:#061520; --casco:#0D2433; --linha:#1A3B50; --fundo-campo:#041018;
  --agua:#2BA8D8; --espuma:#86D9F2; --alga:#3DD68C; --coral:#FF6B7D;
  --ambar:#F0A93C; --texto:#DCEBF4; --fraco:#6F91A6;
  --mono:ui-monospace,"SFMono-Regular","Cascadia Mono","Roboto Mono",monospace;
}
*{box-sizing:border-box;margin:0;padding:0}
body{background:var(--abismo);color:var(--texto);
  font:15px/1.55 system-ui,-apple-system,"Segoe UI",sans-serif;
  padding:18px 16px 56px;max-width:880px;margin:0 auto}

/* ---------- cabeçalho ---------- */
header{display:flex;align-items:baseline;gap:10px;flex-wrap:wrap;margin-bottom:16px}
h1{font-size:17px;font-weight:600;letter-spacing:.01em}
header span{font-size:13px;color:var(--fraco)}

/* ---------- abas ---------- */
.parada{display:flex;align-items:center;justify-content:space-between;gap:14px;
  flex-wrap:wrap;border:1px solid var(--linha);border-radius:12px;
  padding:13px 15px;margin-bottom:16px;background:var(--casco)}
.parada b{display:block;font-size:14px}
.parada span{font-size:13px;color:var(--fraco)}
.parada button{border:1px solid var(--coral);color:var(--coral);background:none;
  border-radius:9px;padding:10px 20px;font:inherit;font-weight:600;cursor:pointer;
  white-space:nowrap}
.parada button:hover{background:rgba(255,107,125,.1)}
.parada .aviso{flex-basis:100%}
.parada .aviso:empty{display:none}
.parada.ativa{border-color:var(--coral);background:rgba(255,107,125,.09)}
.parada.ativa b{color:var(--coral)}
.parada.ativa button{border-color:var(--alga);color:var(--alga)}
.parada.ativa button:hover{background:rgba(61,214,140,.12)}
nav{display:flex;gap:4px;overflow-x:auto;scrollbar-width:none;
  border-bottom:1px solid var(--linha);margin-bottom:20px}
nav::-webkit-scrollbar{display:none}
nav button{background:none;border:0;border-bottom:2px solid transparent;
  color:var(--fraco);font:500 14px system-ui;padding:9px 13px;cursor:pointer;
  white-space:nowrap;margin-bottom:-1px}
nav button:hover{color:var(--texto)}
nav button[aria-selected="true"]{color:var(--espuma);border-bottom-color:var(--agua)}
nav button:focus-visible{outline:2px solid var(--agua);outline-offset:-2px;border-radius:4px}
section[hidden]{display:none}

/* ---------- faixa de estado ---------- */
.estado{display:flex;justify-content:space-between;align-items:center;gap:12px;
  flex-wrap:wrap;padding:13px 17px;border-radius:9px;background:var(--casco);
  border-left:4px solid var(--alga);margin-bottom:18px}
.estado.repondo{border-color:var(--agua)}
.estado.alarme{border-color:var(--coral)}
.estado.parado{border-color:var(--fraco)}
.estado strong{font-size:18px;letter-spacing:.02em}
.estado span{font-size:13px;color:var(--fraco)}

/* ---------- painel principal: corte + leitura ---------- */
.painel{display:grid;grid-template-columns:132px 1fr;gap:18px;align-items:start}
@media(max-width:520px){.painel{grid-template-columns:100px 1fr;gap:13px}}

.corte{position:relative;border-radius:8px;overflow:hidden;background:var(--casco);
  border:1px solid var(--linha);aspect-ratio:10/17}
.corte .agua{position:absolute;left:0;right:0;bottom:0;
  background:linear-gradient(180deg,#1E7CA6 0%,#0C3E57 100%);
  transition:height .9s cubic-bezier(.4,0,.2,1)}
.corte .agua::before{content:"";position:absolute;top:0;left:0;right:0;height:2px;
  background:var(--espuma);box-shadow:0 0 10px var(--espuma)}
.sp{position:absolute;left:0;right:0;height:0;border-top:1px dashed;
  transition:bottom .4s}
.sp b{position:absolute;right:5px;top:-15px;font:600 10px var(--mono);
  letter-spacing:.02em}

.leitura{display:flex;flex-direction:column;gap:15px}
.agora{display:flex;align-items:baseline;gap:7px}
.agora b{font:600 54px/.9 var(--mono);letter-spacing:-.03em}
.agora i{font-style:normal;font-size:19px;color:var(--fraco)}
.agora-sub{font-size:12.5px;color:var(--fraco);margin-top:5px}

.dados{display:flex;flex-wrap:wrap;gap:1px;background:var(--linha);
  border:1px solid var(--linha);border-radius:7px;overflow:hidden}
.dado{flex:1 1 116px;background:var(--casco);padding:9px 11px}
.dado small{display:block;font-size:11.5px;color:var(--fraco);margin-bottom:3px}
.dado b{font:600 15px var(--mono)}
.dado.alerta{background:#2A1620}
.dado.alerta b{color:var(--coral)}
.pt{display:inline-block;width:7px;height:7px;border-radius:50%;margin-right:6px;
  vertical-align:1px}

/* ---------- blocos de subsistema ---------- */
.bloco{margin-top:15px;padding:14px 17px 15px;border-radius:9px;
  background:var(--casco);border:1px solid var(--linha)}
.bloco.alerta{border-color:var(--coral)}
.bloco h2{font-size:13px;font-weight:600;color:var(--fraco);margin-bottom:11px}
.bloco-grade{display:grid;grid-template-columns:1fr 1fr;gap:18px;align-items:center}
@media(max-width:560px){.bloco-grade{grid-template-columns:1fr;gap:13px}}
.grande{display:flex;align-items:baseline;gap:5px}
.grande b{font:600 34px/1 var(--mono);letter-spacing:-.02em}
.grande i{font-style:normal;font-size:14px;color:var(--fraco)}
.sub{font-size:12.5px;color:var(--fraco);margin-top:5px}
.sub b{font-family:var(--mono);color:var(--texto);font-weight:600}

.faixa-ctrl{position:relative;height:15px;border-radius:8px;background:var(--fundo-campo);
  border:1px solid var(--linha);overflow:hidden}
.faixa-ctrl i{position:absolute;top:0;bottom:0;background:rgba(43,168,216,.22);
  border-left:1px solid var(--agua);border-right:1px solid var(--agua)}
.faixa-ctrl u{position:absolute;top:2px;bottom:2px;width:3px;border-radius:2px;
  background:var(--ambar);transition:left .7s}
.barra{height:8px;border-radius:4px;background:var(--fundo-campo);
  border:1px solid var(--linha);overflow:hidden}
.barra i{display:block;height:100%;background:var(--agua);transition:width .7s}

.msg{font-size:13px;color:var(--coral)}
.msg:not(:empty){margin-top:10px}

/* ---------- formulários ---------- */
.card{background:var(--casco);border:1px solid var(--linha);border-radius:9px;
  padding:17px 19px;margin-bottom:16px}
.card h2{font-size:15px;font-weight:600;margin-bottom:5px}
.card p{font-size:13px;color:var(--fraco);line-height:1.6;margin-bottom:14px}
.campos{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:13px}
label{display:block;font-size:12.5px;color:var(--fraco);margin-bottom:5px}
input,select{width:100%;background:var(--fundo-campo);border:1px solid var(--linha);
  border-radius:6px;color:var(--texto);font:15px var(--mono);padding:8px 10px}
select{font-family:system-ui;font-size:14px}
.valor{font:14px/1.5 var(--mono);color:var(--texto);padding:10px 0}
input:focus,select:focus{outline:2px solid var(--agua);outline-offset:1px}
input:disabled,select:disabled{opacity:.35}
.botoes{display:flex;gap:9px;margin-top:15px;flex-wrap:wrap}
button.acao{background:var(--agua);color:#03121B;border:0;border-radius:6px;
  padding:10px 19px;font:600 14px system-ui;cursor:pointer}
button.sec{background:transparent;color:var(--texto);border:1px solid var(--linha);
  border-radius:6px;padding:10px 17px;font:500 14px system-ui;cursor:pointer}
button.sec:hover{border-color:var(--agua)}
button.perigo{color:var(--coral);border-color:#4A2630}
button:focus-visible{outline:2px solid var(--espuma);outline-offset:2px}
.aviso{font-size:13px;color:var(--alga)}
.aviso:not(:empty){margin-top:11px}
.aviso.erro{color:var(--coral)}

.barra-salvar{position:sticky;bottom:0;background:linear-gradient(180deg,
  rgba(6,21,32,0) 0%,var(--abismo) 42%);padding:16px 0 4px;margin-top:4px}
@media(prefers-reduced-motion:reduce){*{transition:none!important}}
</style></head><body>

<header>
  <h1>Reposição automática</h1>
  <span>sump de 72 L</span>
</header>

<nav role="tablist">
  <button role="tab" aria-selected="true" onclick="aba(0,this)">Painel</button>
  <button role="tab" aria-selected="false" onclick="aba(1,this)">Nível</button>
  <button role="tab" aria-selected="false" onclick="aba(2,this)">Temperatura</button>
  <button role="tab" aria-selected="false" onclick="aba(3,this)">Água</button>
  <button role="tab" aria-selected="false" onclick="aba(4,this)">Sistema</button>
</nav>

<!-- ===================== PAINEL ===================== -->
<section id="s0">
  <div class="estado" id="faixa">
    <strong id="fEstado">conectando</strong>
    <span id="fModo"></span>
  </div>

  <div class="parada" id="barraParada">
    <div>
      <b id="paradaTit">Parada de emergência</b>
      <span id="paradaSub">corta a reposição, a resistência e o ventilador, e trava até você liberar</span>
    </div>
    <button id="btParada" onclick="parada()">Parar tudo</button>
    <div class="aviso" id="avisoParada"></div>
  </div>

  <div class="painel">
    <div class="corte">
      <div class="agua" id="agua" style="height:50%"></div>
      <div class="sp" id="spHH"><b></b></div>
      <div class="sp" id="spDesl"><b></b></div>
      <div class="sp" id="spLiga"><b></b></div>
    </div>

    <div class="leitura">
      <div>
        <div class="agora"><b id="nivel">--</b><i>%</i></div>
        <div class="agora-sub">de sump cheio &nbsp;·&nbsp; <span id="bruta">--</span> mm até a água</div>
      </div>
      <div class="dados">
        <div class="dado"><small>Bomba</small><b id="cBomba">--</b></div>
        <div class="dado"><small>Boia alta do aquario</small><b id="cHH">--</b></div>
        <div class="dado"><small>Boia do reservatório</small><b id="cLOW">--</b></div>
        <div class="dado"><small>Ciclos desde o boot</small><b id="cCiclos">--</b></div>
        <div class="dado"><small>Última reposição</small><b id="cUlt">--</b></div>
      </div>
    </div>
  </div>

  <div class="bloco" id="blTemp">
    <h2>Temperatura</h2>
    <div class="bloco-grade">
      <div>
        <div class="grande"><b id="cTemp">--.-</b><i>°C</i></div>
        <div class="sub">alvo <b id="cSp">--</b> °C &nbsp;·&nbsp; <span id="cAquec">em repouso</span></div>
        <div class="sub">ventilador liga em <b id="cVtSp">--</b> °C &nbsp;·&nbsp; <span id="cVent">desligado</span></div>
      </div>
      <div>
        <div class="faixa-ctrl"><i id="cBanda"></i><u id="cAgulha"></u></div>
        <div class="sub">liga <b id="cLiga">--</b> &nbsp;·&nbsp; desliga <b id="cDesl">--</b></div>
      </div>
    </div>
    <div class="msg" id="almTemp"></div>
  </div>

  <div class="bloco" id="blAgua">
    <h2>Qualidade e circulação</h2>
    <div class="bloco-grade">
      <div>
        <div class="grande"><b id="cPh">--.--</b><i>pH</i></div>
        <div class="sub" id="phFaixa">faixa aceita --</div>
      </div>
      <div>
        <div class="barra"><i id="cBarraFx" style="width:0%"></i></div>
        <div class="sub">retorno <b id="cFluxo">--</b> L/h &nbsp;·&nbsp;
          <b id="cFluxoPc">--</b>% da referência</div>
      </div>
    </div>
    <div class="msg" id="almFluxo"></div>
  </div>
</section>

<!-- ===================== NÍVEL ===================== -->
<section id="s1" hidden>
  <div class="card">
    <h2>Escala do sensor</h2>
    <p>O sensor mede a distância até a água, em milímetros. Estas duas medidas dizem
    ao sistema o que é sump cheio e o que é sump vazio — todo o resto trabalha em
    porcentagem. Leitura agora: <b id="cCrua">--</b> mm, que equivale a
    <b id="cCalc">--</b>%.</p>
    <div class="campos">
      <div><label for="d100">Distância com 100% (mm)</label>
        <input id="d100" type="number" min="0" max="6000"></div>
      <div><label for="d0">Distância com 0% (mm)</label>
        <input id="d0" type="number" min="0" max="6000"></div>
    </div>
    <div class="botoes">
      <button class="sec" onclick="usarCrua('d100')">Copiar leitura para 100%</button>
      <button class="sec" onclick="usarCrua('d0')">Copiar leitura para 0%</button>
    </div>
  </div>

  <div class="card">
    <h2>Pontos de acionamento</h2>
    <p>A bomba liga quando o nível cai até o primeiro valor e desliga quando sobe até
    o segundo. O alto-alto dispara alarme e trava a bomba.</p>
    <div class="campos">
      <div><label for="liga">Liga a bomba (%)</label>
        <input id="liga" type="number" step="0.5" min="0" max="100"></div>
      <div><label for="desliga">Desliga (%)</label>
        <input id="desliga" type="number" step="0.5" min="0" max="100"></div>
      <div><label for="hh">Alto-alto (%)</label>
        <input id="hh" type="number" step="0.5" min="0" max="100"></div>
      <div><label for="timeout">Tempo máximo ligada (s)</label>
        <input id="timeout" type="number" min="10" max="3600"></div>
    </div>
  </div>
</section>

<!-- ===================== TEMPERATURA ===================== -->
<section id="s2" hidden>
  <div class="card">
    <h2>Controle da resistência</h2>
    <p>A histerese é a folga em torno do alvo. Com 0,5 °C e alvo em 25,5 °C, a
    resistência liga em 25,0 e desliga em 26,0. Folga menor deixa a temperatura mais
    constante e faz o aquecedor ligar mais vezes por dia.</p>
    <div class="campos">
      <div><label for="sptp">Alvo (°C)</label>
        <input id="sptp" type="number" step="0.1" min="15" max="35"></div>
      <div><label for="hist">Histerese ± (°C)</label>
        <input id="hist" type="number" step="0.1" min="0.1" max="3"></div>
      <div><label for="tcorte">Corte de segurança (°C)</label>
        <input id="tcorte" type="number" step="0.1" min="15" max="40"></div>
      <div><label for="tmin">Tempo mínimo (s)</label>
        <input id="tmin" type="number" min="0" max="600"></div>
      <div><label for="tpon">Aquecedor</label>
        <select id="tpon"><option value="1">Ligado</option><option value="0">Desligado</option></select></div>
    </div>
  </div>

  <div class="card">
    <h2>Resfriamento por ventilador</h2>
    <p>O ventilador sopra sobre a água do sump e resfria por evaporação. Liga
    acima do alvo e desliga abaixo, ao contrário da resistência. A faixa dele
    é obrigada a ficar pelo menos 1,0&nbsp;°C acima da faixa da resistência:
    sem esse intervalo os dois se revezariam em torno do mesmo ponto.</p>
    <p><b>Resfriar aqui é evaporar.</b> Cada hora de ventilador tira água do
    sump, que o ATO repõe do reservatório. Em semana quente o reservatório
    dura bem menos — vale conferir o nível com mais frequência.</p>
    <div class="campos">
      <div><label for="spvt">Liga acima de (°C)</label>
        <input id="spvt" type="number" step="0.1" min="15" max="35"></div>
      <div><label for="vthis">Histerese ± (°C)</label>
        <input id="vthis" type="number" step="0.1" min="0.1" max="3"></div>
      <div><label for="vtmin">Tempo mínimo (s)</label>
        <input id="vtmin" type="number" min="0" max="600"></div>
      <div><label for="vton">Ventilador</label>
        <select id="vton"><option value="1">Ligado</option><option value="0">Desligado</option></select></div>
    </div>
  </div>
</section>

<!-- ===================== ÁGUA ===================== -->
<section id="s3" hidden>
  <div class="card">
    <h2>pH</h2>
    <p>Fora da faixa, o painel marca o valor em vermelho. O monitoramento pode ser
    desligado se o eletrodo não estiver instalado.</p>
    <div class="campos">
      <div><label for="phmin">Mínimo (×100)</label>
        <input id="phmin" type="number" min="0" max="1400"></div>
      <div><label for="phmax">Máximo (×100)</label>
        <input id="phmax" type="number" min="0" max="1400"></div>
      <div><label for="phon">Monitoramento</label>
        <select id="phon"><option value="1">Ligado</option><option value="0">Desligado</option></select></div>
    </div>
  </div>

  <div class="card">
    <h2>Calibração do pH</h2>
    <p>Mergulhe o eletrodo na solução tampão, espere a leitura parar de variar — um a
    dois minutos — e grave o ponto. Leitura crua do conversor agora:
    <b id="cAdc">--</b>.</p>
    <div class="botoes">
      <button class="sec" onclick="cal('cal_ph_baixo',4.00)">Gravar pH 4,00</button>
      <button class="sec" onclick="cal('cal_ph_alto',6.86)">Gravar pH 6,86</button>
      <button class="sec" onclick="cal('cal_ph_alto',9.18)">Gravar pH 9,18</button>
    </div>
    <div class="aviso" id="avisoCal"></div>
  </div>

  <div class="card">
    <h2>Vazão do retorno</h2>
    <p>O ATO não liga nem desliga a bomba de retorno — só mede a vazão dela. A
    referência é a vazão com o rotor limpo: limpe o rotor, espere estabilizar por
    um minuto e grave. É a partir dela que o sistema calcula a queda.</p>
    <div class="campos">
      <div><label for="fxref">Referência (L/h)</label>
        <input id="fxref" type="number" min="0" max="9999"></div>
      <div><label for="fxale">Aviso de limpeza (%)</label>
        <input id="fxale" type="number" min="10" max="99"></div>
      <div><label for="fxalm">Alarme de vazão (%)</label>
        <input id="fxalm" type="number" min="5" max="98"></div>
    </div>
    <div class="botoes">
      <button class="sec" onclick="cmd('ref_fluxo','avisoRet')">Gravar vazão atual</button>
    </div>
    <div class="aviso" id="avisoRet"></div>
  </div>
</section>

<!-- ===================== SISTEMA ===================== -->
<section id="s4" hidden>
  <div class="card">
    <h2>Display</h2>
    <p>No modo automático as cinco telas se revezam. No modo fixo o display mostra
    sempre a mesma. Em qualquer um deles, os botões físicos têm prioridade por um
    minuto depois do toque.</p>
    <div class="campos">
      <div><label for="dmodo">Modo</label>
        <select id="dmodo" onchange="modoDisp()">
          <option value="0">Alternar telas</option>
          <option value="1">Ficar numa tela</option></select></div>
      <div><label for="drod">Segundos em cada tela</label>
        <input id="drod" type="number" min="2" max="120"></div>
      <div><label for="dtela">Tela fixa</label>
        <select id="dtela">
          <option value="0">1 · Sump</option>
          <option value="1">2 · Temperatura</option>
          <option value="2">3 · pH e vazão</option>
          <option value="3">4 · Boias</option>
          <option value="4">5 · Rede</option></select></div>
      <div><label for="dalm">Em alarme</label>
        <select id="dalm">
          <option value="1">Mostrar o problema</option>
          <option value="0">Não mudar</option></select></div>
    </div>
  </div>

  <div class="card">
    <h2>Acesso remoto</h2>
    <p>Pelo Telegram você vê o aquário e pode parar o sistema de qualquer
    lugar, sem abrir porta no roteador. Os alarmes chegam sozinhos no celular.
    O token e o seu chat ficam gravados no firmware — veja o manual.</p>
    <div class="campos">
      <div><label>Estado</label><div class="valor" id="cTg">--</div></div>
      <div><label>Memória do ESP32</label><div class="valor" id="cHeap">--</div></div>
    </div>
  </div>

  <div class="card">
    <h2>Registro histórico</h2>
    <p>Uma amostra por intervalo vira uma linha no destino configurado no
    firmware, de onde sai o gráfico de tendência. O envio usa a mesma conexão
    do Telegram, um de cada vez — por isso não pesa mais na memória do
    ESP32.</p>
    <div class="campos">
      <div><label for="lgmin">Intervalo (min)</label>
        <input id="lgmin" type="number" min="1" max="60"></div>
      <div><label>Destino</label><div class="valor" id="cLgDest">--</div></div>
      <div><label>Linhas gravadas</label><div class="valor" id="cLgEnv">--</div></div>
      <div><label>Último envio</label><div class="valor" id="cLgUlt">--</div></div>
    </div>
    <div class="aviso" id="avisoLog"></div>
  </div>

  <div class="card">
    <h2>Cópia dos ajustes</h2>
    <p>Baixe um arquivo com toda a configuração, incluindo a calibração do pH e a
    escala do sensor. Guarde depois de calibrar: se precisar trocar o ESP32 ou
    restaurar os padrões, você recupera tudo sem refazer as medidas.</p>
    <div class="botoes">
      <button class="sec" onclick="exportar()">Baixar arquivo</button>
      <button class="sec" onclick="document.getElementById('arq').click()">Restaurar de arquivo</button>
      <input id="arq" type="file" accept=".json,application/json" hidden onchange="importar(this)">
    </div>
    <div class="aviso" id="avisoBk"></div>
  </div>

  <div class="card">
    <h2>Manutenção</h2>
    <p>O rearme libera alarmes travados. A restauração devolve todos os ajustes aos
    valores de fábrica — inclusive a calibração do pH.</p>
    <div class="botoes">
      <button class="sec" onclick="cmd('reset','avisoSis')">Rearmar alarme</button>
      <button class="sec perigo" onclick="restaurar()">Restaurar padrões</button>
    </div>
    <div class="aviso" id="avisoSis"></div>
  </div>
</section>

<div class="barra-salvar" id="salvarBar" hidden>
  <button class="acao" onclick="salvar()">Salvar ajustes</button>
  <span class="aviso" id="aviso" style="margin-left:10px"></span>
</div>

<script>
var C={}, D={}, abaAtual=0;
/* todo campo editável, com o fator de escala entre a tela e o firmware */
var CAMPOS={d100:1,d0:1,liga:10,desliga:10,hh:10,timeout:1,lgmin:1,
  sptp:10,hist:10,tcorte:10,tmin:1,tpon:1,
  spvt:10,vthis:10,vtmin:1,vton:1,
  phmin:1,phmax:1,phon:1,fxref:1,fxale:1,fxalm:1,
  dmodo:1,dtela:1,drod:1,dalm:1};
/* a calibração do pH não tem campo na tela: entra só na cópia dos ajustes */
var CAL=['phab','phaa','phrb','phra'];

function aba(i,b){
  abaAtual=i;
  for(var k=0;k<5;k++) document.getElementById('s'+k).hidden = (k!==i);
  var bs=document.querySelectorAll('nav button');
  for(var k=0;k<bs.length;k++) bs[k].setAttribute('aria-selected', bs[k]===b);
  document.getElementById('salvarBar').hidden = (i===0);
  document.getElementById('aviso').textContent='';
}

function cor(e){return e=='NORMAL'?'':e=='REPONDO'?'repondo':e=='DESLIGADO'?'parado':'alarme'}
function pt(c){return '<span class="pt" style="background:var(--'+c+')"></span>'}

function pintar(d){
  C=d.cfg; D=d;
  document.getElementById('faixa').className='estado '+cor(d.estado);
  document.getElementById('fEstado').textContent = d.alarme||d.estado;
  document.getElementById('fModo').textContent =
    d.modo=='FALHA'? 'chave sem contato'
    : d.modo=='MANUAL'? (d.btBomba? 'MANUAL — botão pressionado'
                                  : 'MANUAL — nada automático')
    : 'chave em AUTO';

  /* ---- nível ---- */
  document.getElementById('nivel').textContent = d.valido? (d.nivel/10).toFixed(1):'--';
  document.getElementById('bruta').textContent = d.bruta;
  var v = d.valido? Math.min(Math.max(d.nivel,0),1000) : 500;
  document.getElementById('agua').style.height = (v/10)+'%';
  sp('spHH',  C.hh,      'coral',  'alto '+(C.hh/10).toFixed(0));
  sp('spDesl',C.desliga, 'alga',   'para '+(C.desliga/10).toFixed(0));
  sp('spLiga',C.liga,    'espuma', 'liga '+(C.liga/10).toFixed(0));

  document.getElementById('cBomba').innerHTML = d.bomba?
    pt('agua')+'ligada '+d.seg+'s' : pt('fraco')+'desligada';
  document.getElementById('cHH').innerHTML  = d.hh?  pt('coral')+'acionada':pt('alga')+'livre';
  document.getElementById('cLOW').innerHTML = d.low? pt('coral')+'vazio'   :pt('alga')+'com água';
  document.getElementById('cCiclos').textContent = d.ciclos;
  document.getElementById('cUlt').textContent = d.ultima<0? 'nenhuma' : d.ultima+' min';

  /* ---- temperatura ---- */
  document.getElementById('cTemp').textContent = d.tempOk? (d.temp/10).toFixed(1):'--.-';
  document.getElementById('cSp').textContent   = (d.sp/10).toFixed(1);
  document.getElementById('cAquec').textContent =
    !C.tpon? 'desligado' : (d.aquec? 'aquecendo':'em repouso');
  document.getElementById('cVtSp').textContent = (C.spvt/10).toFixed(1);
  document.getElementById('cVent').textContent =
    !C.vton? 'desligado' : (d.vent? 'RESFRIANDO':'em repouso');
  document.getElementById('cLiga').textContent = (d.tliga/10).toFixed(1);
  document.getElementById('cDesl').textContent = (d.tdesl/10).toFixed(1);
  var e0=d.tliga-5, e1=d.tdesl+5, fx=Math.max(e1-e0,1);
  var b=document.getElementById('cBanda');
  b.style.left=((d.tliga-e0)/fx*100)+'%';
  b.style.width=((d.tdesl-d.tliga)/fx*100)+'%';
  var ag=document.getElementById('cAgulha');
  ag.style.display = d.tempOk?'block':'none';
  if(d.tempOk) ag.style.left = Math.min(Math.max((d.temp-e0)/fx*100,0),99)+'%';
  document.getElementById('almTemp').textContent = d.almTemp||'';
  document.getElementById('blTemp').className = 'bloco'+(d.almTemp?' alerta':'');

  /* ---- água ---- */
  var ph=document.getElementById('cPh');
  ph.textContent = !C.phon? '--.--' : (d.phOk? (d.ph/100).toFixed(2):'--.--');
  ph.style.color = (C.phon && d.phOk && d.phFora)? 'var(--coral)':'';
  document.getElementById('phFaixa').textContent = !C.phon? 'monitoramento desligado'
    : 'faixa aceita '+(C.phmin/100).toFixed(2)+' a '+(C.phmax/100).toFixed(2);
  document.getElementById('cFluxo').textContent   = d.fluxo;
  document.getElementById('cFluxoPc').textContent = d.fluxoPc;
  document.getElementById('cBarraFx').style.width = Math.min(d.fluxoPc,100)+'%';
  document.getElementById('almFluxo').textContent = d.almFluxo||'';
  document.getElementById('blAgua').className = 'bloco'+(d.almFluxo?' alerta':'');

  document.getElementById('cCrua').textContent = d.bruta;
  document.getElementById('cCalc').textContent = (d.nivel/10).toFixed(1);
  document.getElementById('cAdc').textContent  = d.phAdc;

  /* ---- parada de emergência ---- */
  var bp=document.getElementById('barraParada');
  bp.className = 'parada'+(d.parado?' ativa':'');
  document.getElementById('paradaTit').textContent =
    d.parado? 'SISTEMA PARADO' : 'Parada de emergência';
  document.getElementById('paradaSub').textContent = d.parado
    ? 'reposição e resistência cortadas — a circulação segue normal'
    : 'corta a reposição, a resistência e o ventilador, e trava até você liberar';
  document.getElementById('btParada').textContent = d.parado? 'Liberar' : 'Parar tudo';

  /* ---- acesso remoto ---- */
  var tg=document.getElementById('cTg');
  if(tg){
    if(!d.tgAtivo) tg.textContent='desligado no firmware';
    else if(d.tgMin<0) tg.textContent='ainda não conectou';
    else if(d.tgOn && d.tgMin<2) tg.textContent='ligado, respondendo';
    else tg.textContent='sem contato há '+d.tgMin+' min';
  }
  var hp=document.getElementById('cHeap');
  if(hp) hp.textContent=(d.heap/1024).toFixed(0)+' kB livres';

  /* ---- registro histórico ---- */
  var ld=document.getElementById('cLgDest');
  if(ld) ld.textContent = ['desligado','planilha do Google','Supabase'][d.lgDest]||'?';
  var le=document.getElementById('cLgEnv');
  if(le){
    le.textContent = d.lgAtivo? (d.lgEnv + (d.lgFal? '  ('+d.lgFal+' falhas)':''))
                              : 'desligado no firmware';
    var lu=document.getElementById('cLgUlt');
    lu.textContent = !d.lgAtivo? '--'
                   : d.lgMin<0? 'nenhum ainda'
                   : d.lgMin<2? 'agora há pouco'
                   : 'há '+d.lgMin+' min';
    var al=document.getElementById('avisoLog');
    al.textContent = (d.lgAtivo && d.lgFal>0 && d.lgEnv===0)
      ? 'Nenhuma linha chegou na planilha. Confira a URL e o token.' : '';
    al.className = 'aviso'+((d.lgAtivo && d.lgFal>0 && d.lgEnv===0)? ' erro':'');
  }

  for(var k in CAMPOS) campo(k, C[k]/CAMPOS[k], CAMPOS[k]>1?1:undefined);
  modoDisp();
}

function sp(id,valor,c,txt){
  var e=document.getElementById(id);
  e.style.bottom=(valor/10)+'%';
  e.style.borderColor='var(--'+c+')';
  e.style.color='var(--'+c+')';
  e.firstChild.textContent=txt;
}
function campo(id,v,dec){
  var el=document.getElementById(id);
  if(el && document.activeElement!==el)
    el.value = (dec===undefined)? v : Number(v).toFixed(dec);
}
function modoDisp(){
  var fixo = document.getElementById('dmodo').value==='1';
  document.getElementById('drod').disabled  = fixo;
  document.getElementById('dtela').disabled = !fixo;
}

function ler(){
  fetch('/api/status').then(function(r){return r.json()}).then(pintar).catch(function(){
    document.getElementById('fEstado').textContent='sem resposta do controlador';
    document.getElementById('faixa').className='estado alarme';
  });
}

function salvar(){
  var q=[];
  for(var k in CAMPOS){
    var el=document.getElementById(k);
    if(el) q.push(k+'='+encodeURIComponent(el.value));
  }
  enviar(q.join('&'),'aviso');
}
function enviar(q,alvo){
  return fetch('/api/config?'+q,{method:'POST'}).then(function(r){
      return r.text().then(function(t){return {ok:r.ok,txt:t};});})
    .then(function(x){
      var e=document.getElementById(alvo);
      e.textContent=x.txt; e.className='aviso'+(x.ok?'':' erro');
      ler(); return x.ok;});
}
function cmd(a,alvo){
  fetch('/api/comando?acao='+a,{method:'POST'}).then(function(r){
      return r.text().then(function(t){return {ok:r.ok,txt:t};});})
    .then(function(x){
      var e=document.getElementById(alvo||'aviso');
      e.textContent=x.txt; e.className='aviso'+(x.ok?'':' erro');
      ler();});
}
function cal(a,v){
  fetch('/api/comando?acao='+a+'&ph='+v,{method:'POST'}).then(function(r){
      return r.text().then(function(t){return {ok:r.ok,txt:t};});})
    .then(function(x){
      var e=document.getElementById('avisoCal');
      e.textContent=x.txt; e.className='aviso'+(x.ok?'':' erro');
      ler();});
}
function usarCrua(campoId){
  var v=document.getElementById('cCrua').textContent;
  if(v=='--'||v=='0'){
    var e=document.getElementById('aviso');
    e.textContent='Sem leitura válida do sensor agora.'; e.className='aviso erro';
    return;
  }
  document.getElementById(campoId).value=v;
  var e=document.getElementById('aviso');
  e.textContent='Copiado: '+v+' mm. Agora salve os ajustes.'; e.className='aviso';
}
function parada(){
  if(D && D.parado){
    cmd('reset','avisoParada');
    return;
  }
  if(!confirm('Parar o sistema?\n\nA bomba de reposição e a resistência '
    +'desligam e ficam travadas até você liberar. A bomba de retorno não é '
    +'comandada pelo ATO, então a circulação continua.'))
    return;
  cmd('parar','avisoParada');
}
function restaurar(){
  if(!confirm('Isso apaga todos os ajustes, inclusive a calibração do pH. Continuar?'))
    return;
  cmd('padroes','avisoSis');
}

/* ---------- cópia dos ajustes ---------- */
function exportar(){
  if(!C.liga){
    document.getElementById('avisoBk').textContent='Ainda não li a configuração.';
    return;
  }
  var bk={_projeto:'ATO sump 72L', _quando:new Date().toISOString(), cfg:C};
  var a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([JSON.stringify(bk,null,2)],
    {type:'application/json'}));
  a.download='ato-config.json';
  a.click();
  URL.revokeObjectURL(a.href);
  document.getElementById('avisoBk').textContent='Arquivo baixado.';
  document.getElementById('avisoBk').className='aviso';
}
function importar(inp){
  var f=inp.files[0]; if(!f) return;
  var e=document.getElementById('avisoBk');
  var fr=new FileReader();
  fr.onload=function(){
    var o;
    try{ o=JSON.parse(fr.result); }
    catch(err){ e.textContent='Arquivo não é um JSON válido.'; e.className='aviso erro';
                inp.value=''; return; }
    var c=o.cfg||o;
    var q=[];
    for(var k in CAMPOS) if(c[k]!==undefined) q.push(k+'='+encodeURIComponent(c[k]/CAMPOS[k]));
    for(var i=0;i<CAL.length;i++){
      var k=CAL[i];
      if(c[k]!==undefined) q.push(k+'='+encodeURIComponent(c[k]));
    }
    if(!q.length){ e.textContent='Nenhum ajuste reconhecido neste arquivo.';
                   e.className='aviso erro'; inp.value=''; return; }
    enviar(q.join('&'),'avisoBk').then(function(ok){
      if(ok) e.textContent='Ajustes restaurados do arquivo.';
    });
    inp.value='';
  };
  fr.readAsText(f);
}

ler(); setInterval(ler,1500);
</script></body></html>
)rawliteral";

/* ============================================================================
   API
   ============================================================================ */
static void salvarConfig() {
  nvs.begin("ato", false);
  nvs.putUShort("cfgver",  CFG_VERSAO);
  nvs.putUShort("d100",    cfg.dist_100pc);
  nvs.putUShort("d0",      cfg.dist_0pc);
  nvs.putUShort("ligaP",   cfg.liga_pct);
  nvs.putUShort("deslP",   cfg.desliga_pct);
  nvs.putUShort("hhP",     cfg.hh_pct);
  nvs.putUShort("timeout", cfg.timeout_s);
  nvs.putUShort("fxref",   cfg.fluxo_ref_lh);
  nvs.putUChar("fxale",    cfg.fluxo_alerta_pc);
  nvs.putUChar("fxalm",    cfg.fluxo_alarme_pc);
  nvs.putUShort("phab",    cfg.ph_adc_baixo);
  nvs.putUShort("phaa",    cfg.ph_adc_alto);
  nvs.putUShort("phrb",    cfg.ph_ref_baixo);
  nvs.putUShort("phra",    cfg.ph_ref_alto);
  nvs.putUShort("phmin",   cfg.ph_min_x100);
  nvs.putUShort("phmax",   cfg.ph_max_x100);
  nvs.putUChar("phon",     cfg.ph_ativo);
  nvs.putUChar("tpon",     cfg.temp_ativo);
  nvs.putShort("sptp",     cfg.sp_temp_x10);
  nvs.putShort("spmin",    cfg.sp_min_x10);
  nvs.putShort("spmax",    cfg.sp_max_x10);
  nvs.putShort("tcorte",   cfg.temp_corte_x10);
  nvs.putUShort("hist",    cfg.histerese_x10);
  nvs.putUShort("tmin",    cfg.tempo_min_s);
  nvs.putUChar("vton",     cfg.vent_ativo);
  nvs.putShort("spvt",     cfg.sp_vent_x10);
  nvs.putUShort("vthis",   cfg.vent_hist_x10);
  nvs.putUShort("vtmin",   cfg.vent_tmin_s);
  nvs.putUShort("vtqnt",   cfg.vent_quente_min);
  nvs.putUChar("dmodo",    cfg.disp_modo);
  nvs.putUChar("dtela",    cfg.disp_tela);
  nvs.putUShort("drod",    cfg.rodizio_s);
  nvs.putUChar("dalm",     cfg.disp_alarme);
  nvs.putUShort("lgmin",   cfg.log_min);
  nvs.end();
}

static void salvarConfig();

static void carregarConfig() {
  nvs.begin("ato", true);

  /* Configuracao de outra versao, ou memoria virgem: ignora o que esta
     gravado e fica com os padroes do codigo.                            */
  uint16_t ver = nvs.getUShort("cfgver", 0);
  if (ver != CFG_VERSAO) {
    nvs.end();
    Serial.printf("Config na versao %u, esperado %u. Voltando aos padroes.\n",
                  ver, CFG_VERSAO);
    salvarConfig();
    return;
  }

  cfg.dist_100pc  = nvs.getUShort("d100",  cfg.dist_100pc);
  cfg.dist_0pc    = nvs.getUShort("d0",    cfg.dist_0pc);
  cfg.liga_pct    = nvs.getUShort("ligaP", cfg.liga_pct);
  cfg.desliga_pct = nvs.getUShort("deslP", cfg.desliga_pct);
  cfg.hh_pct      = nvs.getUShort("hhP",   cfg.hh_pct);
  cfg.timeout_s  = nvs.getUShort("timeout", cfg.timeout_s);
  cfg.fluxo_ref_lh    = nvs.getUShort("fxref", cfg.fluxo_ref_lh);
  cfg.fluxo_alerta_pc = nvs.getUChar("fxale", cfg.fluxo_alerta_pc);
  cfg.fluxo_alarme_pc = nvs.getUChar("fxalm", cfg.fluxo_alarme_pc);
  cfg.ph_adc_baixo = nvs.getUShort("phab", cfg.ph_adc_baixo);
  cfg.ph_adc_alto  = nvs.getUShort("phaa", cfg.ph_adc_alto);
  cfg.ph_ref_baixo = nvs.getUShort("phrb", cfg.ph_ref_baixo);
  cfg.ph_ref_alto  = nvs.getUShort("phra", cfg.ph_ref_alto);
  cfg.ph_min_x100  = nvs.getUShort("phmin", cfg.ph_min_x100);
  cfg.ph_max_x100  = nvs.getUShort("phmax", cfg.ph_max_x100);
  cfg.ph_ativo     = nvs.getUChar("phon", cfg.ph_ativo);
  cfg.temp_ativo   = nvs.getUChar("tpon", cfg.temp_ativo);
  cfg.sp_temp_x10  = nvs.getShort("sptp", cfg.sp_temp_x10);
  cfg.sp_min_x10   = nvs.getShort("spmin", cfg.sp_min_x10);
  cfg.sp_max_x10   = nvs.getShort("spmax", cfg.sp_max_x10);
  cfg.temp_corte_x10 = nvs.getShort("tcorte", cfg.temp_corte_x10);
  cfg.histerese_x10 = nvs.getUShort("hist", cfg.histerese_x10);
  cfg.tempo_min_s   = nvs.getUShort("tmin", cfg.tempo_min_s);
  /* Campos novos: numa NVS gravada antes do ventilador existir estas chaves
     nao estao la, e cada uma cai no padrao da struct. Por isso o CFG_VERSAO
     continua em 4 - nenhum parametro antigo mudou de significado, entao a
     calibracao do pH e a escala de nivel sobrevivem a esta atualizacao.  */
  cfg.vent_ativo    = nvs.getUChar("vton", cfg.vent_ativo);
  cfg.sp_vent_x10   = nvs.getShort("spvt", cfg.sp_vent_x10);
  cfg.vent_hist_x10 = nvs.getUShort("vthis", cfg.vent_hist_x10);
  cfg.vent_tmin_s   = nvs.getUShort("vtmin", cfg.vent_tmin_s);
  cfg.vent_quente_min = nvs.getUShort("vtqnt", cfg.vent_quente_min);
  cfg.disp_modo     = nvs.getUChar("dmodo", cfg.disp_modo);
  cfg.disp_tela     = nvs.getUChar("dtela", cfg.disp_tela);
  cfg.rodizio_s     = nvs.getUShort("drod", cfg.rodizio_s);
  cfg.disp_alarme   = nvs.getUChar("dalm", cfg.disp_alarme);
  cfg.log_min       = nvs.getUShort("lgmin", cfg.log_min);
  paradaRemota      = nvs.getUChar("prem", 0) ? true : false;
  nvs.end();
}

static void configurarServidor() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* r) {
    r->send(200, "text/html; charset=utf-8", PAGINA);
  });

  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* r) {
    long ult = (ultimaReposicao == 0) ? -1 : (long)((millis() - ultimaReposicao) / 60000UL);
    /* 1800 e folga medida, nao chute: o pior caso real - todos os alarmes
       ativos com os textos mais longos e todos os numeros no extremo - da
       986 bytes, medidos. O resto e margem para campos futuros.         */
    char j[1900];
    snprintf(j, sizeof(j),
      "{\"estado\":\"%s\",\"alarme\":\"%s\",\"modo\":\"%s\",\"btBomba\":%s,"
      "\"nivel\":%d,\"bruta\":%u,\"valido\":%s,"
      "\"bomba\":%s,\"seg\":%lu,\"hh\":%s,\"low\":%s,"
      "\"ciclos\":%lu,\"ultima\":%ld,"
      "\"fluxo\":%u,\"fluxoPc\":%u,\"almFluxo\":\"%s\","
      "\"ph\":%d,\"phOk\":%s,\"phAdc\":%u,\"phFora\":%s,"
      "\"temp\":%d,\"tempOk\":%s,\"sp\":%d,\"tliga\":%d,\"tdesl\":%d,\"aquec\":%s,"
      "\"vent\":%s,\"vtliga\":%d,\"vtdesl\":%d,"
      "\"almTemp\":\"%s\","
      "\"parado\":%s,\"tgOn\":%s,\"tgMin\":%ld,\"tgAtivo\":%d,\"heap\":%lu,"
      "\"lgAtivo\":%d,\"lgDest\":%d,\"lgEnv\":%lu,\"lgFal\":%lu,\"lgMin\":%ld,"
      "\"cfg\":{\"liga\":%u,\"desliga\":%u,\"hh\":%u,\"d100\":%u,\"d0\":%u,\"timeout\":%u,"
      "\"fxref\":%u,\"fxale\":%u,\"fxalm\":%u,\"phmin\":%u,\"phmax\":%u,\"phon\":%u,"
      "\"tpon\":%u,\"sptp\":%d,\"hist\":%u,\"tmin\":%u,"
      "\"vton\":%u,\"spvt\":%d,\"vthis\":%u,\"vtmin\":%u,"
      "\"dmodo\":%u,\"dtela\":%u,\"drod\":%u,\"dalm\":%u,\"lgmin\":%u,"
      "\"phab\":%u,\"phaa\":%u,\"phrb\":%u,\"phra\":%u,"
      "\"tcorte\":%d}}",
      textoEstado(), textoAlarme(),
      (modo == MODO_AUTO) ? "AUTO" : (modo == MODO_MANUAL) ? "MANUAL" : "FALHA",
      (botaoBomba && botaoLiberado) ? "true" : "false",
      nivelPct, medidaBruta, leituraValida ? "true" : "false",
      bombaLigada ? "true" : "false", (unsigned long)segundosBomba,
      boiaHH ? "true" : "false", boiaLOW ? "true" : "false",
      (unsigned long)ciclosHoje, ult,
      fluxoAtual_lh, fluxoPercent, textoAlarmeFluxo(),
      phAtual_x100, phValido ? "true" : "false", phAdcBruto,
      phForaFaixa ? "true" : "false",
      tempAtual_x10, tempValida ? "true" : "false", spEfetivo_x10,
      ligaEm_x10, desligaEm_x10, aquecedorOn ? "true" : "false",
      ventiladorOn ? "true" : "false", ventLigaEm_x10, ventDesligaEm_x10,
      textoAlarmeTemp(),
      paradaRemota ? "true" : "false",
      tgOnline ? "true" : "false",
      tgUltimoOk == 0 ? -1L : (long)((millis() - tgUltimoOk) / 60000UL),
      TG_ATIVO, (unsigned long)ESP.getFreeHeap(),
      LOG_ATIVO, LOG_DESTINO, (unsigned long)logEnviadas, (unsigned long)logFalhas,
      logUltimoOk == 0 ? -1L : (long)((millis() - logUltimoOk) / 60000UL),
      cfg.liga_pct, cfg.desliga_pct, cfg.hh_pct, cfg.dist_100pc, cfg.dist_0pc,
      cfg.timeout_s,
      cfg.fluxo_ref_lh, cfg.fluxo_alerta_pc, cfg.fluxo_alarme_pc,
      cfg.ph_min_x100, cfg.ph_max_x100, cfg.ph_ativo,
      cfg.temp_ativo, cfg.sp_temp_x10,
      cfg.histerese_x10, cfg.tempo_min_s,
      cfg.vent_ativo, cfg.sp_vent_x10, cfg.vent_hist_x10, cfg.vent_tmin_s,
      cfg.disp_modo, cfg.disp_tela, cfg.rodizio_s, cfg.disp_alarme, cfg.log_min,
      cfg.ph_adc_baixo, cfg.ph_adc_alto, cfg.ph_ref_baixo, cfg.ph_ref_alto,
      cfg.temp_corte_x10);
    r->send(200, "application/json", j);
  });

  server.on("/api/config", HTTP_POST, [](AsyncWebServerRequest* r) {
    Config n = cfg;
    if (r->hasParam("liga"))    n.liga_pct    = r->getParam("liga")->value().toFloat() * 10;
    if (r->hasParam("desliga")) n.desliga_pct = r->getParam("desliga")->value().toFloat() * 10;
    if (r->hasParam("hh"))      n.hh_pct      = r->getParam("hh")->value().toFloat() * 10;
    if (r->hasParam("d100"))    n.dist_100pc  = r->getParam("d100")->value().toInt();
    if (r->hasParam("d0"))      n.dist_0pc    = r->getParam("d0")->value().toInt();
    if (r->hasParam("timeout")) n.timeout_s  = r->getParam("timeout")->value().toInt();
    if (r->hasParam("fxref"))   n.fluxo_ref_lh    = r->getParam("fxref")->value().toInt();
    if (r->hasParam("fxale"))   n.fluxo_alerta_pc = r->getParam("fxale")->value().toInt();
    if (r->hasParam("fxalm"))   n.fluxo_alarme_pc = r->getParam("fxalm")->value().toInt();
    if (r->hasParam("phmin"))   n.ph_min_x100 = r->getParam("phmin")->value().toInt();
    if (r->hasParam("phmax"))   n.ph_max_x100 = r->getParam("phmax")->value().toInt();
    if (r->hasParam("phon"))    n.ph_ativo    = r->getParam("phon")->value().toInt() ? 1 : 0;
    if (r->hasParam("tpon"))    n.temp_ativo  = r->getParam("tpon")->value().toInt() ? 1 : 0;
    if (r->hasParam("sptp"))    n.sp_temp_x10 = r->getParam("sptp")->value().toFloat() * 10;
    if (r->hasParam("tcorte"))  n.temp_corte_x10 = r->getParam("tcorte")->value().toFloat() * 10;
    if (r->hasParam("hist"))    n.histerese_x10 = r->getParam("hist")->value().toFloat() * 10;
    if (r->hasParam("tmin"))    n.tempo_min_s   = r->getParam("tmin")->value().toInt();
    if (r->hasParam("vton"))    n.vent_ativo    = r->getParam("vton")->value().toInt() ? 1 : 0;
    if (r->hasParam("spvt"))    n.sp_vent_x10   = r->getParam("spvt")->value().toFloat() * 10;
    if (r->hasParam("vthis"))   n.vent_hist_x10 = r->getParam("vthis")->value().toFloat() * 10;
    if (r->hasParam("vtmin"))   n.vent_tmin_s   = r->getParam("vtmin")->value().toInt();
    if (r->hasParam("dmodo"))   n.disp_modo     = r->getParam("dmodo")->value().toInt() ? 1 : 0;
    if (r->hasParam("dtela"))   n.disp_tela     = r->getParam("dtela")->value().toInt();
    if (r->hasParam("drod"))    n.rodizio_s     = r->getParam("drod")->value().toInt();
    if (r->hasParam("dalm"))    n.disp_alarme   = r->getParam("dalm")->value().toInt() ? 1 : 0;
    if (r->hasParam("lgmin"))   n.log_min       = r->getParam("lgmin")->value().toInt();

    /* Os quatro pontos da calibracao do pH. Entram por aqui so na restauracao
       de um arquivo de copia - no uso normal quem grava sao os botoes de
       calibracao, que leem o conversor na hora.                            */
    if (r->hasParam("phab"))    n.ph_adc_baixo  = r->getParam("phab")->value().toInt();
    if (r->hasParam("phaa"))    n.ph_adc_alto   = r->getParam("phaa")->value().toInt();
    if (r->hasParam("phrb"))    n.ph_ref_baixo  = r->getParam("phrb")->value().toInt();
    if (r->hasParam("phra"))    n.ph_ref_alto   = r->getParam("phra")->value().toInt();

    if (n.dist_0pc <= n.dist_100pc + 20) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: a distancia de 0 % precisa ser pelo menos 20 mm maior que a de 100 %.");
      return;
    }
    if (n.liga_pct >= n.desliga_pct) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o 'liga' precisa ser MENOR que o 'desliga'.");
      return;
    }
    if (n.hh_pct <= n.desliga_pct) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o alto-alto precisa ser MAIOR que o 'desliga'.");
      return;
    }
    if (n.hh_pct > 1000) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o alto-alto nao pode passar de 100 %.");
      return;
    }
    if (n.timeout_s < 10 || n.timeout_s > 3600) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: tempo maximo deve ficar entre 10 e 3600 s.");
      return;
    }
    if (n.sp_temp_x10 < n.sp_min_x10 || n.sp_temp_x10 > n.sp_max_x10) {
      char m[110];
      snprintf(m, sizeof(m),
               "Nao salvo: o setpoint precisa ficar entre %d.%d e %d.%d C.",
               n.sp_min_x10 / 10, n.sp_min_x10 % 10, n.sp_max_x10 / 10, n.sp_max_x10 % 10);
      r->send(400, "text/plain; charset=utf-8", m);
      return;
    }
    if (n.ph_adc_baixo == n.ph_adc_alto) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: os dois pontos de calibracao do pH tem a mesma leitura.");
      return;
    }
    if (n.rodizio_s < 2 || n.rodizio_s > 120) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o tempo de cada tela deve ficar entre 2 e 120 s.");
      return;
    }
    if (n.disp_tela >= N_TELAS) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: tela inexistente.");
      return;
    }
    /* Abaixo de 1 minuto a planilha enche a toa e o Apps Script comeca a
       recusar por cota. Acima de 60 a tendencia perde resolucao.          */
    if (n.log_min < 1 || n.log_min > 60) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o intervalo do registro deve ficar entre 1 e 60 min.");
      return;
    }
    if (n.histerese_x10 < 1 || n.histerese_x10 > 30) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: a histerese deve ficar entre 0,1 e 3,0 C.");
      return;
    }
    if (n.temp_corte_x10 <= n.sp_temp_x10 + (int16_t)n.histerese_x10) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o corte precisa ficar acima do ponto de desligamento.");
      return;
    }
    if (n.tempo_min_s > 600) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o tempo minimo nao pode passar de 600 s.");
      return;
    }
    if (n.vent_hist_x10 < 1 || n.vent_hist_x10 > 30) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: a histerese do ventilador deve ficar entre 0,1 e 3,0 C.");
      return;
    }
    if (n.vent_tmin_s > 600) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o tempo minimo do ventilador nao pode passar de 600 s.");
      return;
    }
    /* As duas faixas tem de ficar separadas, senao resistencia e ventilador
       passam o dia se revezando em torno do mesmo ponto - gastando energia,
       agua do reservatorio e a vida dos reles. O desligamento do ventilador
       (SP - histerese) precisa ficar acima do desligamento da resistencia
       (SP + histerese), com 1,0 C de intervalo entre os dois.            */
    if ((n.sp_vent_x10 - (int16_t)n.vent_hist_x10) <
        (n.sp_temp_x10 + (int16_t)n.histerese_x10 + 10)) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: a faixa do ventilador precisa ficar pelo menos 1,0 C "
              "acima da faixa da resistencia.");
      return;
    }
    if (n.sp_vent_x10 > n.temp_corte_x10) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o ventilador precisa ligar ANTES do corte de seguranca.");
      return;
    }
    if (n.fluxo_alarme_pc >= n.fluxo_alerta_pc) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o limite de alarme precisa ser menor que o de aviso.");
      return;
    }
    if (n.ph_min_x100 >= n.ph_max_x100) {
      r->send(400, "text/plain; charset=utf-8",
              "Nao salvo: o pH minimo precisa ser menor que o maximo.");
      return;
    }
    cfg = n;
    salvarConfig();
    acionarBomba(false);   // qualquer mudanca de setpoint reinicia em estado seguro
    r->send(200, "text/plain; charset=utf-8", "Ajustes salvos.");
  });

  server.on("/api/comando", HTTP_POST, [](AsyncWebServerRequest* r) {
    String a = r->hasParam("acao") ? r->getParam("acao")->value() : "";
    if (a == "reset") {
      if (boiaHH) {
        r->send(409, "text/plain; charset=utf-8",
                "A boia do aquario ainda esta acionada. Baixe o nivel antes "
                "de rearmar - e se o sump estiver baixo, limpe o perlon e as "
                "midias, porque o problema e o dreno.");
        return;
      }
      alarme = ALM_NENHUM;
      falhasSensor = 0;
      if (alarmeTemp == ALT_CORTE && tempValida &&
          tempAtual_x10 < cfg.temp_corte_x10 - 5) {
        alarmeTemp = ALT_NENHUM;         // so libera se a agua ja esfriou 0,5 C
      }
      acionarBomba(false);
      if (paradaRemota) {
        gravarParada(false);
        r->send(200, "text/plain; charset=utf-8",
                "Alarme rearmado e parada de emergencia liberada.");
      } else {
        r->send(200, "text/plain; charset=utf-8", "Alarme rearmado.");
      }

    } else if (a == "parar") {
      gravarParada(true);
      r->send(200, "text/plain; charset=utf-8",
              "PARADO. Reposicao e resistencia cortadas ate o rearme.");
    } else if (a == "padroes") {
      /* Zera tudo e volta aos valores de fabrica do codigo. Util quando a
         configuracao fica inconsistente depois de uma troca de firmware. */
      nvs.begin("ato", false);
      nvs.clear();
      nvs.end();
      cfg = Config();
      salvarConfig();
      acionarBomba(false);
      r->send(200, "text/plain; charset=utf-8",
              "Configuracao restaurada. Confira os ajustes antes de operar.");

    } else if (a == "ref_fluxo") {
      /* Grava a vazao atual como referencia de bomba limpa. So faz sentido
         logo depois de limpar o rotor e com a bomba estabilizada.          */
      if (fluxoAtual_lh < 50) {
        r->send(409, "text/plain; charset=utf-8",
                "Vazao muito baixa para servir de referencia. A bomba esta rodando?");
        return;
      }
      cfg.fluxo_ref_lh = fluxoAtual_lh;
      salvarConfig();
      char m[80];
      snprintf(m, sizeof(m), "Referencia gravada: %u L/h", fluxoAtual_lh);
      r->send(200, "text/plain; charset=utf-8", m);

    } else if (a == "cal_ph_baixo" || a == "cal_ph_alto") {
      /* Calibracao de dois pontos: com o eletrodo mergulhado na solucao
         tampao e a leitura ja estabilizada, guardamos o valor cru do ADC. */
      if (phAdcBruto < 60 || phAdcBruto > 4030) {
        r->send(409, "text/plain; charset=utf-8",
                "Leitura fora de faixa. Confira o eletrodo antes de calibrar.");
        return;
      }
      uint16_t ref = 400;
      if (r->hasParam("ph")) ref = r->getParam("ph")->value().toFloat() * 100;
      if (a == "cal_ph_baixo") { cfg.ph_adc_baixo = phAdcBruto; cfg.ph_ref_baixo = ref; }
      else                     { cfg.ph_adc_alto  = phAdcBruto; cfg.ph_ref_alto  = ref; }
      salvarConfig();
      char m[90];
      snprintf(m, sizeof(m), "Ponto gravado: ADC %u = pH %u.%02u",
               phAdcBruto, ref / 100, ref % 100);
      r->send(200, "text/plain; charset=utf-8", m);
    } else {
      r->send(400, "text/plain; charset=utf-8", "Acao desconhecida.");
    }
  });

  server.onNotFound([](AsyncWebServerRequest* r) {
    r->send(404, "text/plain; charset=utf-8", "Pagina inexistente. Abra a raiz: /");
  });

  server.begin();
}

/* ============================================================================
   REDE
   ============================================================================ */
static void iniciarRede() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);

  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(300);
    Serial.print('.');
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nWiFi OK  http://%s.local  (%s)\n",
                  HOSTNAME, WiFi.localIP().toString().c_str());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_SENHA);
    Serial.printf("\nSem WiFi. Rede propria \"%s\" em %s\n",
                  AP_SSID, WiFi.softAPIP().toString().c_str());
  }

  MDNS.begin(HOSTNAME);
  MDNS.addService("http", "tcp", 80);

  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_SENHA);
  ArduinoOTA.onStart([]() { acionarBomba(false); });   // nunca atualizar com a bomba ligada
  ArduinoOTA.begin();
}


/* ============================================================================
   NUVEM  -  Telegram (acesso remoto) e registro historico na planilha

   Por que Telegram e nao uma porta aberta no roteador: aqui o ESP32 so faz
   conexao de SAIDA. Nada no roteador precisa ser liberado, funciona mesmo
   atras de CGNAT (que e o caso da maioria da fibra), e a notificacao chega
   no celular sem voce precisar manter nenhuma pagina aberta.

   REGRA DE OURO DESTE MODULO: ele NAO aciona rele nenhum.
   Esta tarefa roda no core 0 e so le os valores e levanta um pedido. Quem
   mexe em saida continua sendo o loop() no core 1, exatamente como antes.
   Assim, se a internet travar, o controle do aquario nem fica sabendo.
   ============================================================================ */
#if USA_NUVEM

#include <WiFiClientSecure.h>
#include <HTTPClient.h>

/* ---- codificacao de URL, usada pelo Telegram e pelo registro -----------
   Tudo que nao for letra, numero ou -_.~ vira %XX. Sem isto, um alarme como
   "NIVEL ALTO!" - que tem espaco - chegaria cortado do outro lado.
   Devolve false se a mensagem nao coube inteira no destino.                */
static bool urlEncode(const char* src, char* dst, size_t n) {
  size_t i = 0, j = 0;
  for (; src[i]; i++) {
    char c = src[i];
    bool livre = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                 (c >= '0' && c <= '9') ||
                 c == '-' || c == '_' || c == '.' || c == '~';
    if (j + (livre ? 1u : 3u) >= n) break;        // nao cabe mais
    if (livre) {
      dst[j++] = c;
    } else {
      snprintf(dst + j, n - j, "%%%02X", (unsigned char)c);
      j += 3;
    }
  }
  dst[j] = 0;
  return src[i] == 0;
}

/* ============================================================================
   TELEGRAM
   ============================================================================ */
#if TG_ATIVO

/* As duas raizes que a api.telegram.org pode apresentar. Em 10/2026 a cadeia
   e Go Daddy Root CA G2 (vale ate 2037). A ISRG Root X1 (Let's Encrypt, vale
   ate 2035) vai junto porque e para onde a maioria dos servicos migrou - se
   o Telegram trocar, continua funcionando sem voce regravar nada.
   O mbedtls aceita varios certificados PEM concatenados num bloco so.      */
static const char TG_RAIZES[] PROGMEM = R"CERT(
-----BEGIN CERTIFICATE-----
MIIDxTCCAq2gAwIBAgIBADANBgkqhkiG9w0BAQsFADCBgzELMAkGA1UEBhMCVVMx
EDAOBgNVBAgTB0FyaXpvbmExEzARBgNVBAcTClNjb3R0c2RhbGUxGjAYBgNVBAoT
EUdvRGFkZHkuY29tLCBJbmMuMTEwLwYDVQQDEyhHbyBEYWRkeSBSb290IENlcnRp
ZmljYXRlIEF1dGhvcml0eSAtIEcyMB4XDTA5MDkwMTAwMDAwMFoXDTM3MTIzMTIz
NTk1OVowgYMxCzAJBgNVBAYTAlVTMRAwDgYDVQQIEwdBcml6b25hMRMwEQYDVQQH
EwpTY290dHNkYWxlMRowGAYDVQQKExFHb0RhZGR5LmNvbSwgSW5jLjExMC8GA1UE
AxMoR28gRGFkZHkgUm9vdCBDZXJ0aWZpY2F0ZSBBdXRob3JpdHkgLSBHMjCCASIw
DQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBAL9xYgjx+lk09xvJGKP3gElY6SKD
E6bFIEMBO4Tx5oVJnyfq9oQbTqC023CYxzIBsQU+B07u9PpPL1kwIuerGVZr4oAH
/PMWdYA5UXvl+TW2dE6pjYIT5LY/qQOD+qK+ihVqf94Lw7YZFAXK6sOoBJQ7Rnwy
DfMAZiLIjWltNowRGLfTshxgtDj6AozO091GB94KPutdfMh8+7ArU6SSYmlRJQVh
GkSBjCypQ5Yj36w6gZoOKcUcqeldHraenjAKOc7xiID7S13MMuyFYkMlNAJWJwGR
tDtwKj9useiciAF9n9T521NtYJ2/LOdYq7hfRvzOxBsDPAnrSTFcaUaz4EcCAwEA
AaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMCAQYwHQYDVR0OBBYE
FDqahQcQZyi27/a9BUFuIMGU2g/eMA0GCSqGSIb3DQEBCwUAA4IBAQCZ21151fmX
WWcDYfF+OwYxdS2hII5PZYe096acvNjpL9DbWu7PdIxztDhC2gV7+AJ1uP2lsdeu
9tfeE8tTEH6KRtGX+rcuKxGrkLAngPnon1rpN5+r5N9ss4UXnT3ZJE95kTXWXwTr
gIOrmgIttRD02JDHBHNA7XIloKmf7J6raBKZV8aPEjoJpL1E/QYVN8Gb5DKj7Tjo
2GTzLH4U/ALqn83/B2gX2yKQOC16jdFU8WnjXzPKej17CuPKf1855eJ1usV2GDPO
LPAvTK33sefOT6jEm0pUBsV/fdUID+Ic/n4XuKxe9tQWskMJDE32p2u0mYRlynqI
4uJEvlz36hz1
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)CERT";

enum TgPedido { TG_NADA, TG_PARAR, TG_REARMAR };
volatile TgPedido tgPedido = TG_NADA;     // comms (core 0) -> controle (core 1)

static WiFiClientSecure tgCli;
static char     tgResp[1500];
static uint32_t tgOffset = 0;


/* ---- uma requisicao HTTPS, com Connection: close -----------------------
   Fechar a conexao a cada chamada custa um handshake, mas evita ter que
   decodificar "chunked transfer encoding" - que e onde esse tipo de codigo
   costuma quebrar em producao. Com long polling de 20 s sao umas 3 conexoes
   por minuto, o que o ESP32 aguenta de sobra.                              */
static bool tgHttp(const char* caminho) {
  tgResp[0] = 0;
  tgCli.stop();
  tgCli.setTimeout(30000);
#if TG_VERIFICAR_CERT
  tgCli.setCACert(TG_RAIZES);
#else
  tgCli.setInsecure();                 // so para diagnostico; nao deixe assim
#endif

  if (!tgCli.connect("api.telegram.org", 443)) {
    tgFalhas++;
    tgOnline = false;
    return false;
  }

  tgCli.print(F("GET "));
  tgCli.print(caminho);
  tgCli.print(F(" HTTP/1.1\r\n"
                "Host: api.telegram.org\r\n"
                "User-Agent: ATO-ESP32\r\n"
                "Connection: close\r\n\r\n"));

  /* pula o cabecalho */
  uint32_t t0 = millis();
  bool cabecalhoFim = false;
  while (tgCli.connected() && millis() - t0 < 30000) {
    if (!tgCli.available()) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }
    String linha = tgCli.readStringUntil('\n');
    if (linha.length() <= 1) { cabecalhoFim = true; break; }
  }
  if (!cabecalhoFim) { tgCli.stop(); tgFalhas++; tgOnline = false; return false; }

  /* corpo */
  size_t n = 0;
  while (tgCli.connected() && n < sizeof(tgResp) - 1 && millis() - t0 < 35000) {
    if (!tgCli.available()) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }
    int c = tgCli.read();
    if (c < 0) break;
    tgResp[n++] = (char)c;
  }
  tgResp[n] = 0;
  tgCli.stop();

  tgOnline   = true;
  tgUltimoOk = millis();
  return true;
}

/* Os buffers sao static de proposito: ficam na .bss e nao na pilha da tarefa,
   que ja precisa sobrar espaco para o handshake TLS.
   A codificacao de URL chega a triplicar o tamanho (cada espaco ou quebra de
   linha vira %20 / %0A), por isso txt e bem maior que o texto de origem.   */
static bool tgEnviar(const char* texto) {
  static char cam[1500];
  static char txt[1200];
  if (!urlEncode(texto, txt, sizeof(txt)))
    Serial.println("Telegram: mensagem cortada, aumente txt[] em tgEnviar().");
  snprintf(cam, sizeof(cam), "/bot%s/sendMessage?chat_id=%s&text=%s",
           TG_TOKEN, TG_CHAT_ID, txt);
  return tgHttp(cam);
}

/* ---- o relatorio que o /status devolve ---------------------------------- */
static void tgMontarStatus(char* b, size_t n) {
  char nivel[12], temp[12], ph[12];

  if (leituraValida) snprintf(nivel, sizeof(nivel), "%d.%d %%",
                              nivelPct / 10, abs(nivelPct % 10));
  else               snprintf(nivel, sizeof(nivel), "sem leitura");

  if (tempValida)    snprintf(temp, sizeof(temp), "%d.%d C",
                              tempAtual_x10 / 10, abs(tempAtual_x10 % 10));
  else               snprintf(temp, sizeof(temp), "sem sensor");

  if (cfg.ph_ativo && phValido) snprintf(ph, sizeof(ph), "%d.%02d",
                                         phAtual_x100 / 100, abs(phAtual_x100 % 100));
  else                          snprintf(ph, sizeof(ph), "--");

  long ult = (ultimaReposicao == 0) ? -1
           : (long)((millis() - ultimaReposicao) / 60000UL);

  snprintf(b, n,
    "%s  ATO sump 72L\n"
    "\n"
    "Nivel ......: %s\n"
    "Temperatura : %s  (alvo %d.%d)\n"
    "pH .........: %s\n"
    "Vazao ......: %u L/h  (%u%% da referencia)\n"
    "\n"
    "Reposicao ..: %s\n"
    "Resistencia : %s\n"
    "Ventilador .: %s\n"
    "Boia alta ..: %s  (aquario)\n"
    "Reservatorio: %s\n"
    "Chave ......: %s\n"
    "\n"
    "Ultima reposicao: %s\n"
    "Ciclos desde o boot: %lu\n"
    "No ar ha %lu h\n"
    "%s%s%s%s",
    paradaRemota ? "[PARADO]" : (haAlarme() ? "[ALARME]" : "[ok]"),
    nivel, temp, spEfetivo_x10 / 10, abs(spEfetivo_x10 % 10), ph,
    fluxoAtual_lh, fluxoPercent,
    bombaLigada  ? "LIGADA" : "desligada",
    aquecedorOn  ? "LIGADA" : "desligada",
    ventiladorOn ? "LIGADO" : "desligado",
    boiaHH  ? "ACIONADA" : "livre",
    boiaLOW ? "VAZIO"    : "com agua",
    modo == MODO_AUTO ? "automatico"
      : modo == MODO_MANUAL
          ? ((botaoBomba && botaoLiberado) ? "MANUAL - botao pressionado"
                                           : "MANUAL - nada automatico")
          : "SEM CONTATO",
    ult < 0 ? "nenhuma" : "",
    (unsigned long)ciclosHoje,
    (unsigned long)(millis() / 3600000UL),
    textoAlarme()[0]      ? "\n! " : "", textoAlarme(),
    textoAlarmeTemp()[0]  ? "\n! " : "", textoAlarmeTemp());
}

/* ---- avisa quando alguma coisa MUDA, nao a cada volta -------------------- */
static void tgVigiarAlarmes() {
  static bool     primeira   = true;
  static Alarme   ultAlarme  = ALM_NENHUM;
  static AlarmeTemp ultTemp  = ALT_NENHUM;
  static AlarmeFluxo ultFlux = AFX_NENHUM;
  char m[700];

  if (primeira) {                       // sincroniza sem disparar aviso no boot
    primeira  = false;
    ultAlarme = alarme; ultTemp = alarmeTemp; ultFlux = alarmeFluxo;
    snprintf(m, sizeof(m), "ATO no ar. Mande /ajuda para ver os comandos.");
    tgEnviar(m);
    return;
  }

  if (alarme != ultAlarme) {
    if (alarme == ALM_NENHUM) snprintf(m, sizeof(m), "Normalizou: nivel sem alarme.");
    else                      snprintf(m, sizeof(m), "ALARME: %s", textoAlarme());
    if (tgEnviar(m)) ultAlarme = alarme;
  }
  if (alarmeTemp != ultTemp) {
    if (alarmeTemp == ALT_NENHUM) snprintf(m, sizeof(m), "Normalizou: temperatura ok.");
    else                          snprintf(m, sizeof(m), "ALARME: %s", textoAlarmeTemp());
    if (tgEnviar(m)) ultTemp = alarmeTemp;
  }
  if (alarmeFluxo != ultFlux) {
    if (alarmeFluxo == AFX_NENHUM) snprintf(m, sizeof(m), "Normalizou: vazao ok.");
    else                           snprintf(m, sizeof(m), "AVISO: %s", textoAlarmeFluxo());
    if (tgEnviar(m)) ultFlux = alarmeFluxo;
  }
}

/* ---- leitura dos campos do JSON, sem biblioteca -------------------------
   O formato das respostas do Telegram e fixo e so precisamos de tres campos,
   entao busca direta sai mais barata em RAM que um parser completo.
   Sao duas funcoes porque texto e numero terminam de jeitos diferentes:
   texto acaba na aspa de fechamento, numero acaba na virgula ou na chave.  */
static bool tgTexto(const char* json, const char* chave, char* saida, size_t n) {
  const char* p = strstr(json, chave);
  if (!p) return false;
  p += strlen(chave);
  size_t i = 0;
  while (*p && *p != '"' && i + 1 < n) {
    if (*p == '\\' && *(p + 1)) p++;      // \" \\ \n viram o proprio caractere
    saida[i++] = *p++;
  }
  saida[i] = 0;
  return true;
}

static bool tgNumero(const char* json, const char* chave, long long* saida) {
  const char* p = strstr(json, chave);
  if (!p) return false;
  p += strlen(chave);
  while (*p == ' ') p++;
  bool neg = (*p == '-');
  if (neg) p++;
  if (*p < '0' || *p > '9') return false;      // nao era numero
  long long v = 0;
  while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
  *saida = neg ? -v : v;
  return true;
}

static void tgTratarComando(const char* texto) {
  char m[700];

  if (strncmp(texto, "/status", 7) == 0 || strncmp(texto, "/ok", 3) == 0) {
    tgMontarStatus(m, sizeof(m));
    tgEnviar(m);

  } else if (strncmp(texto, "/parar", 6) == 0) {
    if (paradaRemota) {
      tgEnviar("Ja estava parado. Mande /voltar para liberar.");
    } else {
      tgPedido = TG_PARAR;                         // quem executa e o loop()
      vTaskDelay(pdMS_TO_TICKS(600));
      snprintf(m, sizeof(m),
        "PARADO.\n\nReposicao e resistencia cortadas e travadas.\n"
        "A bomba de retorno nao e comandada pelo ATO, entao a circulacao "
        "continua normal.\n\nMande /voltar quando quiser liberar.");
      tgEnviar(m);
    }

  } else if (strncmp(texto, "/voltar", 7) == 0) {
    if (boiaHH) {
      tgEnviar("Nao liberei: a boia de nivel alto do aquario ainda esta "
               "acionada. Baixe o nivel antes - e se o sump estiver baixo, "
               "o problema e o dreno: limpe o perlon e as midias.");
    } else {
      tgPedido = TG_REARMAR;
      vTaskDelay(pdMS_TO_TICKS(600));
      tgMontarStatus(m, sizeof(m));
      tgEnviar(m);
    }

  } else if (strncmp(texto, "/ajuda", 6) == 0 || strncmp(texto, "/start", 6) == 0) {
    tgEnviar("Comandos do ATO:\n\n"
             "/status - como esta o aquario agora\n"
             "/parar  - EMERGENCIA: corta reposicao e resistencia e trava\n"
             "/voltar - libera a parada e rearma os alarmes\n"
             "/ajuda  - esta lista\n\n"
             "Alarmes chegam sozinhos, nao precisa perguntar.");

  } else {
    tgEnviar("Nao entendi. Mande /ajuda.");
  }
}

static void tgLerComandos() {
  char cam[200];
  snprintf(cam, sizeof(cam),
           "/bot%s/getUpdates?offset=%lu&limit=1&timeout=20"
           "&allowed_updates=%%5B%%22message%%22%%5D",
           TG_TOKEN, (unsigned long)tgOffset);
  if (!tgHttp(cam)) return;

  long long id = 0;
  if (!tgNumero(tgResp, "\"update_id\":", &id)) return;
  tgOffset = (uint32_t)(id + 1);           // confirma, para nao repetir

  /* So obedece o chat configurado. Qualquer outra pessoa que descubra o bot
     consegue falar com ele, mas nao consegue mexer no aquario. Note que a
     busca comeca no bloco "chat", nao em "from": num grupo os dois diferem,
     e quem vale e a conversa.                                             */
  const char* de = strstr(tgResp, "\"chat\":{\"id\":");
  if (!de) return;
  long long chat = 0;
  if (!tgNumero(de, "\"id\":", &chat)) return;
  /* Comparacao numerica de proposito: formatar com %lld depende de como o
     newlib foi compilado, e em build com "nano format" isso sai errado
     silenciosamente - e um id que nao bate viraria "ignora todo comando".  */
  if (chat != strtoll(TG_CHAT_ID, NULL, 10)) return;

  char texto[200];
  if (!tgTexto(tgResp, "\"text\":\"", texto, sizeof(texto))) return;
  tgTratarComando(texto);
}

#endif  /* TG_ATIVO */

/* ============================================================================
   REGISTRO HISTORICO NA PLANILHA
   ============================================================================ */
#if LOG_ATIVO

/* ---------------------------------------------------------------------------
   Raizes TLS dos destinos. Ficam em FLASH (PROGMEM), nao em RAM.

   Para o Google sao quatro porque ele alterna entre cadeias RSA (R1, R2) e
   ECC (R3, R4), e porque o Apps Script redireciona de script.google.com para
   script.googleusercontent.com - hosts diferentes, cadeias possivelmente
   diferentes.

   Para o Supabase sao quatro raizes de nuvens distintas, porque o projeto
   pode estar hospedado em regiao servida por AWS, Google, DigiCert ou
   Let's Encrypt. Embutindo todas, funciona em qualquer regiao sem voce
   precisar descobrir qual pegou. Todas validas ate 2035 ou depois.
   --------------------------------------------------------------------------- */
static const char LOG_RAIZES[] PROGMEM = R"CERT(
-----BEGIN CERTIFICATE-----
MIIFVzCCAz+gAwIBAgINAgPlk28xsBNJiGuiFzANBgkqhkiG9w0BAQwFADBHMQsw
CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU
MBIGA1UEAxMLR1RTIFJvb3QgUjEwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw
MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp
Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjEwggIiMA0GCSqGSIb3DQEBAQUA
A4ICDwAwggIKAoICAQC2EQKLHuOhd5s73L+UPreVp0A8of2C+X0yBoJx9vaMf/vo
27xqLpeXo4xL+Sv2sfnOhB2x+cWX3u+58qPpvBKJXqeqUqv4IyfLpLGcY9vXmX7w
Cl7raKb0xlpHDU0QM+NOsROjyBhsS+z8CZDfnWQpJSMHobTSPS5g4M/SCYe7zUjw
TcLCeoiKu7rPWRnWr4+wB7CeMfGCwcDfLqZtbBkOtdh+JhpFAz2weaSUKK0Pfybl
qAj+lug8aJRT7oM6iCsVlgmy4HqMLnXWnOunVmSPlk9orj2XwoSPwLxAwAtcvfaH
szVsrBhQf4TgTM2S0yDpM7xSma8ytSmzJSq0SPly4cpk9+aCEI3oncKKiPo4Zor8
Y/kB+Xj9e1x3+naH+uzfsQ55lVe0vSbv1gHR6xYKu44LtcXFilWr06zqkUspzBmk
MiVOKvFlRNACzqrOSbTqn3yDsEB750Orp2yjj32JgfpMpf/VjsPOS+C12LOORc92
wO1AK/1TD7Cn1TsNsYqiA94xrcx36m97PtbfkSIS5r762DL8EGMUUXLeXdYWk70p
aDPvOmbsB4om3xPXV2V4J95eSRQAogB/mqghtqmxlbCluQ0WEdrHbEg8QOB+DVrN
VjzRlwW5y0vtOUucxD/SVRNuJLDWcfr0wbrM7Rv1/oFB2ACYPTrIrnqYNxgFlQID
AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E
FgQU5K8rJnEaK0gnhS9SZizv8IkTcT4wDQYJKoZIhvcNAQEMBQADggIBAJ+qQibb
C5u+/x6Wki4+omVKapi6Ist9wTrYggoGxval3sBOh2Z5ofmmWJyq+bXmYOfg6LEe
QkEzCzc9zolwFcq1JKjPa7XSQCGYzyI0zzvFIoTgxQ6KfF2I5DUkzps+GlQebtuy
h6f88/qBVRRiClmpIgUxPoLW7ttXNLwzldMXG+gnoot7TiYaelpkttGsN/H9oPM4
7HLwEXWdyzRSjeZ2axfG34arJ45JK3VmgRAhpuo+9K4l/3wV3s6MJT/KYnAK9y8J
ZgfIPxz88NtFMN9iiMG1D53Dn0reWVlHxYciNuaCp+0KueIHoI17eko8cdLiA6Ef
MgfdG+RCzgwARWGAtQsgWSl4vflVy2PFPEz0tv/bal8xa5meLMFrUKTX5hgUvYU/
Z6tGn6D/Qqc6f1zLXbBwHSs09dR2CQzreExZBfMzQsNhFRAbd03OIozUhfJFfbdT
6u9AWpQKXCBfTkBdYiJ23//OYb2MI3jSNwLgjt7RETeJ9r/tSQdirpLsQBqvFAnZ
0E6yove+7u7Y/9waLd64NnHi/Hm3lCXRSHNboTXns5lndcEZOitHTtNCjv0xyBZm
2tIMPNuzjsmhDYAPexZ3FL//2wmUspO8IFgV6dtxQ/PeEMMA3KgqlbbC1j+Qa3bb
bP6MvPJwNQzcmRk13NfIRmPVNnGuV/u3gm3c
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIFVzCCAz+gAwIBAgINAgPlrsWNBCUaqxElqjANBgkqhkiG9w0BAQwFADBHMQsw
CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU
MBIGA1UEAxMLR1RTIFJvb3QgUjIwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw
MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp
Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjIwggIiMA0GCSqGSIb3DQEBAQUA
A4ICDwAwggIKAoICAQDO3v2m++zsFDQ8BwZabFn3GTXd98GdVarTzTukk3LvCvpt
nfbwhYBboUhSnznFt+4orO/LdmgUud+tAWyZH8QiHZ/+cnfgLFuv5AS/T3KgGjSY
6Dlo7JUle3ah5mm5hRm9iYz+re026nO8/4Piy33B0s5Ks40FnotJk9/BW9BuXvAu
MC6C/Pq8tBcKSOWIm8Wba96wyrQD8Nr0kLhlZPdcTK3ofmZemde4wj7I0BOdre7k
RXuJVfeKH2JShBKzwkCX44ofR5GmdFrS+LFjKBC4swm4VndAoiaYecb+3yXuPuWg
f9RhD1FLPD+M2uFwdNjCaKH5wQzpoeJ/u1U8dgbuak7MkogwTZq9TwtImoS1mKPV
+3PBV2HdKFZ1E66HjucMUQkQdYhMvI35ezzUIkgfKtzra7tEscszcTJGr61K8Yzo
dDqs5xoic4DSMPclQsciOzsSrZYuxsN2B6ogtzVJV+mSSeh2FnIxZyuWfoqjx5RW
Ir9qS34BIbIjMt/kmkRtWVtd9QCgHJvGeJeNkP+byKq0rxFROV7Z+2et1VsRnTKa
G73VululycslaVNVJ1zgyjbLiGH7HrfQy+4W+9OmTN6SpdTi3/UGVN4unUu0kzCq
gc7dGtxRcw1PcOnlthYhGXmy5okLdWTK1au8CcEYof/UVKGFPP0UJAOyh9OktwID
AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E
FgQUu//KjiOfT5nK2+JopqUVJxce2Q4wDQYJKoZIhvcNAQEMBQADggIBAB/Kzt3H
vqGf2SdMC9wXmBFqiN495nFWcrKeGk6c1SuYJF2ba3uwM4IJvd8lRuqYnrYb/oM8
0mJhwQTtzuDFycgTE1XnqGOtjHsB/ncw4c5omwX4Eu55MaBBRTUoCnGkJE+M3DyC
B19m3H0Q/gxhswWV7uGugQ+o+MePTagjAiZrHYNSVc61LwDKgEDg4XSsYPWHgJ2u
NmSRXbBoGOqKYcl3qJfEycel/FVL8/B/uWU9J2jQzGv6U53hkRrJXRqWbTKH7QMg
yALOWr7Z6v2yTcQvG99fevX4i8buMTolUVVnjWQye+mew4K6Ki3pHrTgSAai/Gev
HyICc/sgCq+dVEuhzf9gR7A/Xe8bVr2XIZYtCtFenTgCR2y59PYjJbigapordwj6
xLEokCZYCDzifqrXPW+6MYgKBesntaFJ7qBFVHvmJ2WZICGoo7z7GJa7Um8M7YNR
TOlZ4iBgxcJlkoKM8xAfDoqXvneCbT+PHV28SSe9zE8P4c52hgQjxcCMElv924Sg
JPFI/2R80L5cFtHvma3AH/vLrrw4IgYmZNralw4/KBVEqE8AyvCazM90arQ+POuV
7LXTWtiBmelDGDfrs7vRWGJB82bSj6p4lVQgw1oudCvV0b4YacCs1aTPObpRhANl
6WLAYv7YTVWW4tAR+kg0Eeye7QUd5MjWHYbL
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICCTCCAY6gAwIBAgINAgPluILrIPglJ209ZjAKBggqhkjOPQQDAzBHMQswCQYD
VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG
A1UEAxMLR1RTIFJvb3QgUjMwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw
WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz
IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjMwdjAQBgcqhkjOPQIBBgUrgQQAIgNi
AAQfTzOHMymKoYTey8chWEGJ6ladK0uFxh1MJ7x/JlFyb+Kf1qPKzEUURout736G
jOyxfi//qXGdGIRFBEFVbivqJn+7kAHjSxm65FSWRQmx1WyRRK2EE46ajA2ADDL2
4CejQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW
BBTB8Sa6oC2uhYHP0/EqEr24Cmf9vDAKBggqhkjOPQQDAwNpADBmAjEA9uEglRR7
VKOQFhG/hMjqb2sXnh5GmCCbn9MN2azTL818+FsuVbu/3ZL3pAzcMeGiAjEA/Jdm
ZuVDFhOD3cffL74UOO0BzrEXGhF16b0DjyZ+hOXJYKaV11RZt+cRLInUue4X
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD
VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG
A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw
WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz
IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi
AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi
QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR
HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW
BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D
9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8
p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIDQTCCAimgAwIBAgITBmyfz5m/jAo54vB4ikPmljZbyjANBgkqhkiG9w0BAQsF
ADA5MQswCQYDVQQGEwJVUzEPMA0GA1UEChMGQW1hem9uMRkwFwYDVQQDExBBbWF6
b24gUm9vdCBDQSAxMB4XDTE1MDUyNjAwMDAwMFoXDTM4MDExNzAwMDAwMFowOTEL
MAkGA1UEBhMCVVMxDzANBgNVBAoTBkFtYXpvbjEZMBcGA1UEAxMQQW1hem9uIFJv
b3QgQ0EgMTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALJ4gHHKeNXj
ca9HgFB0fW7Y14h29Jlo91ghYPl0hAEvrAIthtOgQ3pOsqTQNroBvo3bSMgHFzZM
9O6II8c+6zf1tRn4SWiw3te5djgdYZ6k/oI2peVKVuRF4fn9tBb6dNqcmzU5L/qw
IFAGbHrQgLKm+a/sRxmPUDgH3KKHOVj4utWp+UhnMJbulHheb4mjUcAwhmahRWa6
VOujw5H5SNz/0egwLX0tdHA114gk957EWW67c4cX8jJGKLhD+rcdqsq08p8kDi1L
93FcXmn/6pUCyziKrlA4b9v7LWIbxcceVOF34GfID5yHI9Y/QCB/IIDEgEw+OyQm
jgSubJrIqg0CAwEAAaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMC
AYYwHQYDVR0OBBYEFIQYzIU07LwMlJQuCFmcx7IQTgoIMA0GCSqGSIb3DQEBCwUA
A4IBAQCY8jdaQZChGsV2USggNiMOruYou6r4lK5IpDB/G/wkjUu0yKGX9rbxenDI
U5PMCCjjmCXPI6T53iHTfIUJrU6adTrCC2qJeHZERxhlbI1Bjjt/msv0tadQ1wUs
N+gDS63pYaACbvXy8MWy7Vu33PqUXHeeE6V/Uq2V8viTO96LXFvKWlJbYK8U90vv
o/ufQJVtMVT8QtPHRh8jrdkPSHCa2XV4cdFyQzR1bldZwgJcJmApzyMZFo6IQ6XU
5MsI+yMRQ+hDKXJioaldXgjUkK642M4UwtBV8ob2xJNDd2ZhwLnoQdeXeGADbkpy
rqXRfboQnoZsG4q5WTP468SQvvG5
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)CERT";

/* Monta o cliente TLS do jeito que os dois destinos precisam. O cliente e
   local na funcao que chama: nasce, envia, morre, e leva o contexto do
   mbedtls junto. Como isto roda na MESMA tarefa do Telegram, nunca ha duas
   conexoes TLS abertas ao mesmo tempo - por isso o registro nao aumenta o
   pico de memoria do ESP32.                                                */
static void logPrepararTls(WiFiClientSecure& cli) {
  cli.setTimeout(20000);
#if TG_VERIFICAR_CERT
  cli.setCACert(LOG_RAIZES);
#else
  cli.setInsecure();
#endif
}

static bool logConcluir(HTTPClient& http, int codigo, int esperado) {
  http.end();
  /* 201 e 200 valem para insercao direta; 204 e 200 para chamada de
     funcao, que devolve corpo vazio.                                    */
  if (codigo == esperado || (esperado == 201 && codigo == 200)
                         || (esperado == 204 && codigo == 200)) {
    logEnviadas++;
    logUltimoOk = millis();
    return true;
  }
  logFalhas++;
  Serial.printf("Registro: HTTP %d\n", codigo);
  return false;
}

/* ===========================================================================
   DESTINO 1 - planilha do Google via Apps Script
   =========================================================================== */
#if LOG_DESTINO == 1
static bool logEnviarAmostra() {
  WiFiClientSecure cli;
  logPrepararTls(cli);

  HTTPClient http;
  /* O Apps Script sempre responde 302 mandando para outro dominio. Sem
     seguir o redirecionamento, a linha nunca chega na planilha.           */
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setConnectTimeout(15000);
  http.setTimeout(20000);

  if (!http.begin(cli, GS_URL)) { logFalhas++; return false; }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  /* Estado, alarme e token passam pela codificacao: "NIVEL ALTO!" tem
     espaco e exclamacao, que num corpo de formulario precisam virar %XX.  */
  char est[24], alm[32], tok[120];
  urlEncode(textoEstado(), est, sizeof(est));
  urlEncode(alarmeCurto(), alm, sizeof(alm));
  urlEncode(GS_TOKEN,      tok, sizeof(tok));

  char corpo[420];
  snprintf(corpo, sizeof(corpo),
    "t=%s&nv=%d&mm=%u&tp=%d&ph=%d&fx=%u&fp=%u"
    "&bo=%d&aq=%d&hh=%d&lw=%d&st=%s&al=%s&hp=%lu",
    tok,
    leituraValida ? nivelPct : 0,
    medidaBruta,
    tempValida ? tempAtual_x10 : -9999,
    (cfg.ph_ativo && phValido) ? phAtual_x100 : -1,
    fluxoAtual_lh, fluxoPercent,
    bombaLigada ? 1 : 0, aquecedorOn ? 1 : 0,
    boiaHH ? 1 : 0, boiaLOW ? 1 : 0,
    est, alm,
    (unsigned long)ESP.getFreeHeap() / 1024UL);

  return logConcluir(http, http.POST((uint8_t*)corpo, strlen(corpo)), 200);
}
#endif  /* LOG_DESTINO == 1 */

/* ===========================================================================
   DESTINO 2 - Supabase, tabela Postgres pela API REST (PostgREST)
   =========================================================================== */
#if LOG_DESTINO == 2

/* Escreve um numero decimal em JSON a partir de um inteiro escalado, ou a
   palavra null quando a leitura nao vale. Isto importa: gravar 0 para um
   sensor em falha mentiria no grafico - uma temperatura de 0 C puxaria a
   media para baixo como se a agua tivesse esfriado. null e ignorado pelo
   avg() do Postgres, que e o comportamento certo.                         */
static void jsonDecimal(char* d, size_t n, bool valido, int32_t valor, int casas) {
  if (!valido) { snprintf(d, n, "null"); return; }
  int32_t div = (casas == 2) ? 100 : 10;
  int32_t ip  = valor / div;
  int32_t fp  = valor % div;
  if (fp < 0) fp = -fp;
  /* O sinal precisa vir da parte inteira; com -0.5 o inteiro e 0 e o menos
     se perderia, virando 0.5 no banco.                                    */
  const char* sinal = (valor < 0 && ip == 0) ? "-" : "";
  snprintf(d, n, "%s%ld.%0*ld", sinal, (long)ip, casas, (long)fp);
}

/* Escapa aspas e barras para o texto caber num campo JSON sem quebra-lo. */
static void jsonTexto(const char* src, char* dst, size_t n) {
  size_t j = 0;
  for (size_t i = 0; src[i] && j + 2 < n; i++) {
    char c = src[i];
    if (c == '"' || c == '\\') { dst[j++] = '\\'; dst[j++] = c; }
    else if ((unsigned char)c < 0x20) { continue; }   // controle: descarta
    else dst[j++] = c;
  }
  dst[j] = 0;
}

static bool logEnviarAmostra() {
  WiFiClientSecure cli;
  logPrepararTls(cli);

  HTTPClient http;
  http.setConnectTimeout(15000);
  http.setTimeout(20000);

  char url[200];
  /* Nao e mais a tabela: e a funcao que confere o token antes de gravar.
     Inserir direto em /rest/v1/aquario agora devolve 401.              */
  snprintf(url, sizeof(url), "%s/rest/v1/rpc/registrar_amostra", SB_URL);
  if (!http.begin(cli, url)) { logFalhas++; return false; }

  /* O PostgREST quer a chave nos dois cabecalhos. "return=minimal" faz o
     servidor devolver 201 sem corpo - menos bytes para o ESP32 ler.      */
  http.addHeader("apikey", SB_ANON);
  http.addHeader("Authorization", "Bearer " SB_ANON);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Prefer", "return=minimal");

  char nivel[12], temp[12], ph[12], est[24], alm[32];
  jsonDecimal(nivel, sizeof(nivel), leituraValida, nivelPct, 1);
  jsonDecimal(temp,  sizeof(temp),  tempValida,    tempAtual_x10, 1);
  jsonDecimal(ph,    sizeof(ph),    cfg.ph_ativo && phValido, phAtual_x100, 2);
  jsonTexto(textoEstado(), est, sizeof(est));
  jsonTexto(alarmeCurto(), alm, sizeof(alm));

  /* Parametros nomeados da funcao: o PostgREST casa pelo nome, nao pela
     ordem, entao acrescentar campo no futuro nao quebra nada.          */
  char corpo[520];
  snprintf(corpo, sizeof(corpo),
    "{\"p_token\":\"%s\","
    "\"p_nivel_pct\":%s,\"p_dist_mm\":%u,\"p_temp_c\":%s,\"p_ph\":%s,"
    "\"p_vazao_lh\":%u,\"p_vazao_pct\":%u,"
    "\"p_bomba\":%s,\"p_aquecedor\":%s,\"p_ventilador\":%s,"
    "\"p_boia_hh\":%s,\"p_boia_low\":%s,"
    "\"p_estado\":\"%s\",\"p_alarme\":\"%s\",\"p_heap_kb\":%lu}",
    SB_TOKEN,
    nivel, medidaBruta, temp, ph,
    fluxoAtual_lh, fluxoPercent,
    bombaLigada  ? "true" : "false", aquecedorOn  ? "true" : "false",
    ventiladorOn ? "true" : "false",
    boiaHH       ? "true" : "false", boiaLOW      ? "true" : "false",
    est, alm,
    (unsigned long)ESP.getFreeHeap() / 1024UL);

  /* Funcao que devolve void: o PostgREST responde 204 sem corpo.       */
  return logConcluir(http, http.POST((uint8_t*)corpo, strlen(corpo)), 204);
}
#endif  /* LOG_DESTINO == 2 */

#endif  /* LOG_ATIVO */

/* ============================================================================
   A TAREFA DE NUVEM  -  core 0
   ============================================================================ */
static void nuvemTarefa(void*) {
  vTaskDelay(pdMS_TO_TICKS(8000));          // deixa a rede e os sensores assentarem
#if LOG_ATIVO
  uint32_t tLog = millis();
#endif

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      tgOnline = false;
      vTaskDelay(pdMS_TO_TICKS(5000));
      continue;
    }

#if LOG_ATIVO
    /* Primeiro o registro, porque ele e rapido e tem hora marcada. Se cair
       junto com o long polling do Telegram, a amostra sairia atrasada.    */
    uint32_t intervalo = (uint32_t)cfg.log_min * 60000UL;
    if (millis() - tLog >= intervalo) {
      tLog = millis();
      logEnviarAmostra();
    }
#endif

#if TG_ATIVO
    tgVigiarAlarmes();                      // avisa primeiro, pergunta depois
    tgLerComandos();                        // bloqueia ate 20 s aqui
#else
    vTaskDelay(pdMS_TO_TICKS(2000));        // sem Telegram, so marca o tempo
#endif

    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

#endif  /* USA_NUVEM */

/* ---- consumido pelo loop(), no core 1: aqui sim pode mexer em rele ------ */
static void tgAplicarPedido() {
#if TG_ATIVO
  TgPedido p = tgPedido;
  if (p == TG_NADA) return;
  tgPedido = TG_NADA;

  if (p == TG_PARAR) {
    gravarParada(true);
  } else if (p == TG_REARMAR) {
    if (boiaHH) return;
    if (paradaRemota) gravarParada(false);
    alarme = ALM_NENHUM;
    falhasSensor = 0;
    if (alarmeTemp == ALT_CORTE && tempValida &&
        tempAtual_x10 < cfg.temp_corte_x10 - 5) alarmeTemp = ALT_NENHUM;
    acionarBomba(false);
  }
#endif
}

/* ============================================================================
   SETUP / LOOP
   ============================================================================ */
void setup() {
  /* 1. Rele em estado seguro ANTES de qualquer outra coisa */
  /* Os tres reles em estado seguro ANTES de qualquer outra coisa.
     A bomba de retorno NAO passa por aqui: ela nao e comandada pelo ATO,
     vai direto na tomada. Assim nenhum defeito deste controlador - rele
     colado, firmware travado, comando remoto errado - consegue parar a
     circulacao do aquario.                                               */
  pinMode(PIN_RELE_REPOSICAO, OUTPUT);
  pinMode(PIN_RELE_AQUECEDOR, OUTPUT);
  pinMode(PIN_RELE_SIRENE,    OUTPUT);
#if VENTILADOR
  pinMode(PIN_RELE_VENTILADOR, OUTPUT);
#endif
  uint8_t repouso = RELE_ATIVO_LOW ? HIGH : LOW;
  digitalWrite(PIN_RELE_REPOSICAO, repouso);
  digitalWrite(PIN_RELE_AQUECEDOR, repouso);
  digitalWrite(PIN_RELE_SIRENE,    repouso);
#if VENTILADOR
  digitalWrite(PIN_RELE_VENTILADOR, repouso);
#endif

  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== ATO - Reposicao Automatica de Agua ===");


  pinMode(PIN_BOIA_HH,   INPUT_PULLUP);
  pinMode(PIN_BOIA_LOW,  INPUT_PULLUP);
  pinMode(PIN_CH_AUTO,   INPUT_PULLUP);
#if CHAVE_DOIS_CONTATOS
  pinMode(PIN_CH_MANUAL, INPUT_PULLUP);
#endif
  pinMode(PIN_LED_AUTO,   OUTPUT);
  pinMode(PIN_LED_MANUAL, OUTPUT);
  pinMode(PIN_LED_ALARME, OUTPUT);
  pinMode(PIN_BT_PROX, INPUT_PULLUP);
  pinMode(PIN_BT_ANT,  INPUT);        // GPIO 39 nao tem pull-up interno
  pinMode(PIN_BT_BOMBA, INPUT_PULLUP);

  pinMode(PIN_FLUXO, INPUT);         // GPIO 35 nao tem pull-up interno
  attachInterrupt(digitalPinToInterrupt(PIN_FLUXO), contarPulso, RISING);

  analogSetPinAttenuation(PIN_PH, ADC_11db);      // faixa util ate ~3,1 V

  ds18b20.begin();
  ds18b20.setResolution(12);
  ds18b20.setWaitForConversion(false);            // nao trava o loop

  carregarConfig();

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);              // GPIO34 nao tem pull-up interno

  Wire.begin(PIN_SDA, PIN_SCL);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (oledOk) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setCursor(0, 1);  oled.print(F("ATO SUMP 72L"));
    oled.setCursor(0, 26); oled.print(F("Iniciando..."));
    oled.display();
  } else {
    Serial.println("OLED nao encontrado em 0x3C (tente 0x3D).");
  }

  iniciarRede();
  configurarServidor();

  /* Watchdog: se o loop travar, o ESP32 reinicia e o rele volta ao estado seguro */
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_config_t wdt = { .timeout_ms = 15000, .idle_core_mask = 0, .trigger_panic = true };
  esp_task_wdt_init(&wdt);
#else
  esp_task_wdt_init(15, true);
#endif
  esp_task_wdt_add(NULL);

  lerEntradasDigitais();
  lerBotoes();
  lerBotaoBomba();

#if USA_NUVEM
  /* Tudo que fala com a internet vai para o core 0, com pilha propria. O
     core 1 fica so com o loop de controle: mesmo que a internet caia e o TLS
     demore 30 s para dar timeout, a leitura de nivel e o rele nao sentem
     nada. Esta tarefa de proposito NAO entra no watchdog - ela passa a maior
     parte do tempo parada esperando resposta, e isso e normal.            */
  xTaskCreatePinnedToCore(nuvemTarefa, "nuvem", 10240, NULL, 1, NULL, 0);
#endif
}

void loop() {
  static uint32_t tSensor = 0, tOled = 0, tFluxo = 0, tPh = 0, tTemp = 0;

  esp_task_wdt_reset();
  ArduinoOTA.handle();

  lerEntradasDigitais();
  lerBotoes();
  lerBotaoBomba();

  if (millis() - tSensor >= 1000) {
    tSensor = millis();
    lerSensor();
  }

  if (millis() - tFluxo >= 1000) {
    tFluxo = millis();
    lerFluxo();
  }

  if (millis() - tPh >= 2000) {      // o pH muda devagar; 2 s e de sobra
    tPh = millis();
    lerPh();
  }

  if (millis() - tTemp >= 1000) {
    tTemp = millis();
    lerTemperatura();
    controlarTemperatura();
    controlarVentilador();      // depois: quem esfria tem a ultima palavra
  }
  tgAplicarPedido();
  controlar();
  sinalizar();

  if (millis() - tOled >= 250) {
    tOled = millis();
    atualizarOled();
  }
}
