/* ============================================================================
   Teste da boia de nivel alto do AQUARIO e do diagnostico de filtro sujo.

   A boia saiu do sump e foi para o aquario. Como num sump interno o volume
   total nao muda sozinho, o nivel do sump diz QUAL e a causa quando ela
   fecha:

     sump alto  -> entrou agua demais no sistema
     sump BAIXO -> o volume se redistribuiu: o dreno esta restrito,
                   ou seja, perlon e midias sujos

   Este teste cobre a fronteira entre os dois, as travas e o caso em que
   nao da para inferir nada.

     g++ -std=gnu++17 -Iinc -I. t_filtro.cpp -o t_filtro && ./t_filtro
   ============================================================================ */
#include "stubs.h"

static unsigned long RELOGIO = 100000;    // nao comeca em 0, para pegar
unsigned long millis() { return RELOGIO; } // aritmetica que supoe boot recente
unsigned long micros() { return RELOGIO * 1000; }

HardwareSerial Serial;
TwoWire Wire;
WiFiClass WiFi;
MDNSResponder MDNS;
ArduinoOTAClass ArduinoOTA;
EspClass ESP;
void delay(unsigned long) {}
void delayMicroseconds(unsigned int) {}
void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t, uint8_t) {}
int  digitalRead(uint8_t) { return 0; }
int  analogRead(uint8_t) { return 0; }
void analogSetPinAttenuation(uint8_t, int) {}
void analogReadResolution(int) {}
unsigned long pulseIn(uint8_t, uint8_t, unsigned long) { return 0; }
uint8_t digitalPinToInterrupt(uint8_t p) { return p; }
void attachInterrupt(uint8_t, void (*)(void), int) {}
void noInterrupts() {}
void interrupts() {}
void vTaskDelay(uint32_t) {}
void xTaskCreatePinnedToCore(void (*)(void*), const char*, uint32_t, void*,
                             int, void*, int) {}
void esp_task_wdt_init(const esp_task_wdt_config_t*) {}
void esp_task_wdt_init(uint32_t, bool) {}
void esp_task_wdt_add(void*) {}
void esp_task_wdt_reset() {}

#include "../src/main.cpp"


/* -------------------------------------------------------------------------- */
static int erros = 0;

static const char* nomeAlarme(Alarme a) {
  switch (a) {
    case ALM_NENHUM:       return "NENHUM";
    case ALM_HH:           return "HH (agua demais)";
    case ALM_RESERVATORIO: return "RESERVATORIO";
    case ALM_SENSOR:       return "SENSOR";
    case ALM_TIMEOUT:      return "TIMEOUT";
    case ALM_PARADA:       return "PARADA";
    case ALM_FILTRO:       return "FILTRO SUJO";
  }
  return "?";
}

static void estado_inicial() {
  RELOGIO = 100000;
  cfg = Config();                 /* liga 40,0 / desliga 60,0 / hh 90,0 */
  modo          = MODO_AUTO;
  boiaHH        = false;
  boiaLOW       = false;
  leituraValida = true;
  tempValida    = true;
  nivelPct      = 500;
  paradaRemota  = false;
  alarme        = ALM_NENHUM;
  estado        = EST_NORMAL;
  bombaLigada   = false;
  botaoBomba    = false;
  botaoLiberado = true;
  tBombaLigou   = RELOGIO;
  segundosBomba = 0;
}

static void confere(const char* oque, Alarme esperado) {
  bool ok = (alarme == esperado);
  if (!ok) erros++;
  printf("  %-54s %-18s %s\n", oque, nomeAlarme(alarme),
         ok ? "ok" : "ERRO");
}

static void confereBomba(const char* oque, bool esperado) {
  bool ok = (bombaLigada == esperado);
  if (!ok) erros++;
  printf("  %-54s %-18s %s\n", oque,
         bombaLigada ? "LIGADA" : "parada", ok ? "ok" : "ERRO");
}

int main() {
  printf("\nSetpoints de fabrica: liga %d%%, desliga %d%%, alto %d%%\n\n",
         Config().liga_pct / 10, Config().desliga_pct / 10,
         Config().hh_pct / 10);

  /* ---------------------------------------------------------------- A */
  printf("A) A boia fechada, e o sump dizendo qual e a causa\n");
  estado_inicial();
  boiaHH = true; nivelPct = 950;       /* 95%: cheio dos dois lados */
  controlar();
  confere("aquario alto + sump a 95% -> agua demais", ALM_HH);

  estado_inicial();
  boiaHH = true; nivelPct = 300;       /* 30%: o sump esvaziou */
  controlar();
  confere("aquario alto + sump a 30% -> FILTRO SUJO", ALM_FILTRO);

  /* ---------------------------------------------------------------- B */
  printf("\nB) A fronteira, no ponto de desliga (60%%)\n");
  estado_inicial();
  boiaHH = true; nivelPct = 600;
  controlar();
  confere("sump exatamente em 60% -> filtro", ALM_FILTRO);

  estado_inicial();
  boiaHH = true; nivelPct = 601;
  controlar();
  confere("sump em 60,1% -> agua demais", ALM_HH);

  /* ---------------------------------------------------------------- C */
  printf("\nC) Sem leitura do ultrassonico nao da para inferir\n");
  estado_inicial();
  boiaHH = true; nivelPct = 300; leituraValida = false;
  controlar();
  confere("boia fechada, sensor cego -> alarme generico", ALM_HH);

  /* ---------------------------------------------------------------- D */
  printf("\nD) Os dois bloqueiam a reposicao\n");
  estado_inicial();
  bombaLigada = true; boiaHH = true; nivelPct = 300;
  controlar();
  confereBomba("filtro sujo com a bomba ligada", false);

  estado_inicial();
  bombaLigada = true; boiaHH = true; nivelPct = 950;
  controlar();
  confereBomba("agua demais com a bomba ligada", false);

  /* ---------------------------------------------------------------- E */
  printf("\nE) Travam: nao saem quando a boia solta\n");
  estado_inicial();
  boiaHH = true; nivelPct = 300;
  controlar();
  confere("dispara o filtro", ALM_FILTRO);
  boiaHH = false; nivelPct = 450;      /* alguem limpou, nivel voltou */
  controlar();
  confere("boia solta, nivel normal: CONTINUA travado", ALM_FILTRO);
  confereBomba("  e a bomba segue parada", false);
  alarme = ALM_NENHUM;                 /* o rearme pela web/telegram */
  controlar();
  confere("depois do rearme, limpa", ALM_NENHUM);

  /* ---------------------------------------------------------------- F */
  printf("\nF) O modo MANUAL nao fura a boia\n");
  estado_inicial();
  modo = MODO_MANUAL; botaoBomba = true; botaoLiberado = true;
  boiaHH = true; nivelPct = 300;
  controlar();
  confere("botao pressionado com o aquario alto", ALM_FILTRO);
  confereBomba("  a bomba nao parte", false);

  /* ---------------------------------------------------------------- G */
  printf("\nG) O aviso por software do sump, sem a boia\n");
  estado_inicial();
  boiaHH = false; nivelPct = 920;      /* acima de hh_pct = 90% */
  controlar();
  confere("sump a 92% sem a boia -> agua demais", ALM_HH);

  estado_inicial();
  boiaHH = false; nivelPct = 300;      /* sump baixo e so */
  controlar();
  confere("sump a 30% sem a boia -> sem alarme, repoe", ALM_NENHUM);
  confereBomba("  e a bomba parte", true);

  printf("\n%s\n", erros == 0 ? "Todos os casos corretos."
                              : "HA CASOS ERRADOS - veja acima.");
  return erros ? 1 : 0;
}
