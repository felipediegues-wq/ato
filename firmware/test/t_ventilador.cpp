/* ============================================================================
   Teste do resfriamento por ventilador.

   Roda no PC, com relogio e temperatura sob controle do teste. Verifica a
   histerese invertida, o tempo minimo em cada estado, as travas de seguranca,
   o intertravamento com a resistencia e o alarme de "nao esfria".

     g++ -std=gnu++17 -Iinc -I. t_ventilador.cpp -o t_ventilador && ./t_ventilador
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

static void avancar(unsigned long seg) { RELOGIO += seg * 1000UL; }

static void estado_inicial() {
  RELOGIO = 100000;
  cfg = Config();                 // padroes de fabrica
  tempValida   = true;
  leituraValida = true;
  nivelPct     = 500;             // 50 %, bem acima do bloqueio do aquecedor
  paradaRemota = false;
  alarmeTemp   = ALT_NENHUM;
  ventiladorOn = false;
  aquecedorOn  = false;
  tTrocaVent   = 0;
  tTrocaEstado = 0;
  tQuenteDesde = 0;
  tFrioDesde   = 0;
}

/* Uma passada do loop: temperatura nova, resistencia, ventilador. */
static void passo(int decimos) {
  tempAtual_x10 = (int16_t)decimos;
  controlarTemperatura();
  controlarVentilador();
}

static void confere(const char* oque, bool valor, bool esperado) {
  bool ok = (valor == esperado);
  if (!ok) erros++;
  printf("  %-52s %-9s %s\n", oque,
         valor ? "ligado" : "parado", ok ? "ok" : "ERRO");
}

static void confereAlarme(const char* oque, AlarmeTemp esperado) {
  bool ok = (alarmeTemp == esperado);
  if (!ok) erros++;
  printf("  %-52s %-9d %s\n", oque, (int)alarmeTemp, ok ? "ok" : "ERRO");
}

int main() {
  printf("\nSetpoint do ventilador: %d.%d C, histerese %d.%d, "
         "tempo minimo %u s\n",
         Config().sp_vent_x10 / 10, Config().sp_vent_x10 % 10,
         Config().vent_hist_x10 / 10, Config().vent_hist_x10 % 10,
         Config().vent_tmin_s);
  printf("  -> liga em 27.3 C, desliga em 26.7 C\n\n");

  /* ---------------------------------------------------------------- A */
  printf("A) Histerese invertida\n");
  estado_inicial();
  passo(260);  confere("agua a 26,0 C", ventiladorOn, false);
  avancar(120);
  passo(272);  confere("27,2 C - ainda abaixo do ponto de liga", ventiladorOn, false);
  avancar(120);
  passo(273);  confere("27,3 C - liga", ventiladorOn, true);
  avancar(120);
  passo(270);  confere("voltou a 27,0 C - continua ligado", ventiladorOn, true);
  avancar(120);
  passo(267);  confere("26,7 C - desliga", ventiladorOn, false);

  /* ---------------------------------------------------------------- B */
  printf("\nB) Tempo minimo em cada estado (60 s)\n");
  estado_inicial();
  avancar(120);
  passo(280);  confere("28,0 C - liga", ventiladorOn, true);
  avancar(10);
  passo(250);  confere("caiu para 25,0 C depois de 10 s - segura", ventiladorOn, true);
  avancar(55);
  passo(250);  confere("passados 65 s no total - desliga", ventiladorOn, false);

  /* ---------------------------------------------------------------- C */
  printf("\nC) Travas de seguranca\n");
  estado_inicial();
  avancar(120);
  passo(300);  confere("30,0 C - ligado", ventiladorOn, true);
  paradaRemota = true;
  avancar(120);
  passo(300);  confere("parada de emergencia - desliga", ventiladorOn, false);

  estado_inicial();
  cfg.vent_ativo = 0;
  avancar(120);
  passo(300);  confere("desligado na configuracao", ventiladorOn, false);

  estado_inicial();
  avancar(120);
  passo(300);  confere("30,0 C - ligado", ventiladorOn, true);
  tempValida = false;
  avancar(120);
  passo(300);  confere("sensor sem leitura valida - desliga", ventiladorOn, false);

  /* ---------------------------------------------------------------- D */
  printf("\nD) Nunca os dois juntos\n");
  estado_inicial();
  avancar(120);
  passo(240);  confere("24,0 C - resistencia ligada", aquecedorOn, true);
  avancar(120);
  passo(280);  confere("subiu para 28,0 C - ventilador liga", ventiladorOn, true);
  confere("  ... e a resistencia cai junto", aquecedorOn, false);

  estado_inicial();
  avancar(120);
  passo(300);  confere("30,0 C - ventilador ligado", ventiladorOn, true);
  avancar(120);
  /* temperatura despenca, mas o tempo minimo ainda segura o ventilador */
  tempAtual_x10 = 200;
  controlarTemperatura();
  confere("20,0 C com ventilador preso pelo tempo minimo:", aquecedorOn, false);

  /* ---------------------------------------------------------------- E */
  printf("\nE) Alarme de agua que nao esfria\n");
  /* 28,5 C fica na janela que importa: 1,0 C acima do ponto do ventilador
     (27,0) e ainda abaixo do corte de seguranca (29,0). Se o aviso nao
     couber nessa faixa, ele nunca dispara - foi o que este teste pegou. */
  estado_inicial();
  avancar(120);
  passo(285);  confere("28,5 C, ventilador ligado", ventiladorOn, true);
  confereAlarme("  logo no comeco, sem alarme (ALT_NENHUM=0)", ALT_NENHUM);
  for (int m = 0; m < 59; m++) { avancar(60); passo(285); }
  confereAlarme("  59 min depois, ainda sem alarme", ALT_NENHUM);
  avancar(120);
  passo(285);
  confereAlarme("  passados 60 min, acusa (ALT_SEM_RESFRIA=5)", ALT_SEM_RESFRIA);
  avancar(120);
  passo(275);  /* cedeu: 27,5 esta a menos de 1,0 C do setpoint */
  confereAlarme("  a agua cedeu - alarme sai sozinho", ALT_NENHUM);

  printf("\nF) Nao atropela alarme travado\n");
  estado_inicial();
  avancar(120);
  passo(295);  /* acima do corte de 29,0: trava ALT_CORTE */
  confereAlarme("  29,5 C dispara o corte (ALT_CORTE=2)", ALT_CORTE);
  confere("  ventilador segue trabalhando no corte", ventiladorOn, true);
  for (int m = 0; m < 70; m++) { avancar(60); passo(295); }
  confereAlarme("  70 min depois, o corte continua travado", ALT_CORTE);

  printf("\n%s\n", erros == 0 ? "Todos os casos corretos."
                              : "HA CASOS ERRADOS - veja acima.");
  return erros ? 1 : 0;
}
