/*
 * Prueba 07 — Flotadores y flow switch
 * Placa: Arduino MEGA 2560
 *
 * Cableado de entrada (solo contactos secos, nunca 12 V):
 *   Flotador bajo  -> D9  (NO a GND, pull-up interno)
 *   Flotador alto  -> D10 (NO a GND, pull-up interno)
 *   Flow switch    -> D23 (cierra a GND con caudal, pull-up interno)
 *
 * Ajustes:
 *   FLOAT_FAULT_ACTIVE_HIGH 0 = activo en bajo (NO a GND)
 *   FLOAT_FAULT_ACTIVE_HIGH 1 = activo en alto (NC a GND, pull-down externo)
 *   FLOW_ACTIVE_LOW 1 = el switch cierra a GND cuando hay caudal
 *
 * Qué hace:
 *   Muestra el estado de cada entrada con debounce de 100 ms.
 *   No activa bombas ni relés: es solo lectura.
 *
 * Monitor serial: 9600
 */

const uint8_t PIN_FLOAT_LOW = 9;
const uint8_t PIN_FLOAT_HIGH = 10;
const uint8_t PIN_FLOW = 23;

#define FLOAT_FAULT_ACTIVE_HIGH 0
#define FLOW_ACTIVE_LOW 1

const unsigned long DEBOUNCE_MS = 100;

class DebouncedInput {
public:
  DebouncedInput(uint8_t p, bool activoAlto)
    : pin(p), activeHigh(activoAlto), lastRaw(false), stable(false), lastChange(0) {}

  void begin() {
    pinMode(pin, activeHigh ? INPUT : INPUT_PULLUP);
    lastRaw = readRaw();
    stable = lastRaw;
    lastChange = millis();
  }

  bool readRaw() const {
    int nivel = digitalRead(pin);
    return activeHigh ? (nivel == HIGH) : (nivel == LOW);
  }

  bool update() {
    bool raw = readRaw();
    if (raw != lastRaw) {
      lastRaw = raw;
      lastChange = millis();
    }
    if (millis() - lastChange >= DEBOUNCE_MS) {
      stable = lastRaw;
    }
    return stable;
  }

  bool activo() const { return stable; }

private:
  uint8_t pin;
  bool activeHigh;
  bool lastRaw;
  bool stable;
  unsigned long lastChange;
};

DebouncedInput flotadorBajo(PIN_FLOAT_LOW, FLOAT_FAULT_ACTIVE_HIGH == 1);
DebouncedInput flotadorAlto(PIN_FLOAT_HIGH, FLOAT_FAULT_ACTIVE_HIGH == 1);
DebouncedInput flowSwitch(PIN_FLOW, FLOW_ACTIVE_LOW == 0);

void setup() {
  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 07: FLOTADORES Y FLOW SWITCH ==="));
  Serial.println(F("D9=flotador bajo  D10=flotador alto  D23=flow"));
  Serial.println(F("Solo contactos secos. No aplicar 12 V a las entradas."));
  Serial.print(F("Flotadores: "));
  Serial.println(FLOAT_FAULT_ACTIVE_HIGH ? F("activo en alto") : F("activo en bajo"));
  Serial.print(F("Flow: "));
  Serial.println(FLOW_ACTIVE_LOW ? F("activo en bajo (cierra a GND)") : F("activo en alto"));

  flotadorBajo.begin();
  flotadorAlto.begin();
  flowSwitch.begin();

  Serial.println(F("Acciona cada contacto y observa el cambio."));
}

void loop() {
  bool bajo = flotadorBajo.update();
  bool alto = flotadorAlto.update();
  bool caudal = flowSwitch.update();

  static unsigned long ultima = 0;
  static bool ultimoBajo = false;
  static bool ultimoAlto = false;
  static bool ultimoCaudal = false;

  bool cambio = (bajo != ultimoBajo) || (alto != ultimoAlto) || (caudal != ultimoCaudal);

  if (!cambio && millis() - ultima < 2000) return;
  ultima = millis();
  ultimoBajo = bajo;
  ultimoAlto = alto;
  ultimoCaudal = caudal;

  Serial.print(F("Bajo: "));
  Serial.print(bajo ? F("ACTIVO (nivel bajo)") : F("normal"));
  Serial.print(F("  |  Alto: "));
  Serial.print(alto ? F("ACTIVO (nivel alto)") : F("normal"));
  Serial.print(F("  |  Flow: "));
  Serial.println(caudal ? F("CAUDAL OK") : F("SIN CAUDAL"));
}
