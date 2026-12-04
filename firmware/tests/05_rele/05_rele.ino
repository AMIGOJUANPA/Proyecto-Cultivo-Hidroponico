/*
 * Prueba 05 — Módulo de relé
 * Placa: Arduino MEGA 2560
 *
 * Cableado de control:
 *   VCC -> 5V
 *   GND -> GND
 *   IN  -> D13
 *   Pull-up externo de 10 kΩ de D13 a 5V si el módulo es activo en bajo.
 *   Pull-down de 10 kΩ de D13 a GND si es activo en alto.
 *
 * SEGURIDAD:
 *   - Haz esta prueba con la BOMBA DESCONECTADA.
 *   - Usa solo el LED del módulo o una carga ficticia de 12 V DC.
 *   - Si la bomba es de 220 V AC, no conectes nada de red a este montaje.
 *
 * Comandos por serial (9600):
 *   S = 20 ciclos OFF/ON
 *   1 = relé ON manual
 *   0 = relé OFF manual
 *   X = detener y OFF
 *   ? = ayuda
 *
 * El relé arranca OFF y se fuerza OFF antes de configurar el pin.
 */

const uint8_t PIN_RELAY = 13;
#define RELAY_ACTIVE_LOW 1

const uint8_t RELAY_ON  = RELAY_ACTIVE_LOW ? LOW : HIGH;
const uint8_t RELAY_OFF = RELAY_ACTIVE_LOW ? HIGH : LOW;

const uint16_t CICLOS_TOTAL = 20;
const uint32_t ON_MS = 1000;
const uint32_t OFF_MS = 2000;

enum Modo { MODO_OFF, MODO_MANUAL_ON, MODO_CICLOS };
Modo modo = MODO_OFF;

bool relayOn = false;
unsigned long ultimoCambio = 0;
uint16_t ciclosHechos = 0;

void aplicarRele(bool encendido) {
  digitalWrite(PIN_RELAY, encendido ? RELAY_ON : RELAY_OFF);
  relayOn = encendido;
}

void ayuda() {
  Serial.println(F("Comandos:"));
  Serial.println(F("  S = 20 ciclos (OFF 2 s / ON 1 s)"));
  Serial.println(F("  1 = ON manual"));
  Serial.println(F("  0 = OFF manual"));
  Serial.println(F("  X = detener y OFF"));
  Serial.println(F("  ? = esta ayuda"));
}

void setup() {
  // Primero el nivel seguro, después el pin como salida.
  digitalWrite(PIN_RELAY, RELAY_OFF);
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, RELAY_OFF);
  relayOn = false;

  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 05: RELE ==="));
  Serial.println(F("BOMBA DESCONECTADA. Usa carga ficticia de 12 V DC."));
  Serial.print(F("D13=IN  logica="));
  Serial.println(RELAY_ACTIVE_LOW ? F("ACTIVO EN BAJO") : F("ACTIVO EN ALTO"));
  Serial.println(F("El rele debe estar OFF ahora."));
  ayuda();
}

void loop() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\r' || c == '\n' || c == ' ') continue;

    if (c == 'S' || c == 's') {
      modo = MODO_CICLOS;
      ciclosHechos = 0;
      aplicarRele(false);
      ultimoCambio = millis();
      Serial.println(F("Iniciando 20 ciclos..."));
    } else if (c == '1') {
      modo = MODO_MANUAL_ON;
      aplicarRele(true);
      Serial.println(F("Rele ON manual."));
    } else if (c == '0' || c == 'X' || c == 'x') {
      modo = MODO_OFF;
      aplicarRele(false);
      Serial.println(F("Rele OFF."));
    } else if (c == '?') {
      ayuda();
    } else {
      Serial.print(F("Comando desconocido: "));
      Serial.println(c);
    }
  }

  if (modo != MODO_CICLOS) return;

  uint32_t espera = relayOn ? ON_MS : OFF_MS;
  if (millis() - ultimoCambio < espera) return;

  ultimoCambio = millis();

  if (relayOn) {
    aplicarRele(false);
    Serial.println(F("  OFF"));
    if (ciclosHechos >= CICLOS_TOTAL) {
      modo = MODO_OFF;
      Serial.println(F("Fin: 20 ciclos completados. Rele OFF."));
    }
  } else {
    if (ciclosHechos >= CICLOS_TOTAL) {
      modo = MODO_OFF;
      return;
    }
    aplicarRele(true);
    ciclosHechos++;
    Serial.print(F("  ON  ciclo "));
    Serial.print(ciclosHechos);
    Serial.print('/');
    Serial.println(CICLOS_TOTAL);
  }
}
