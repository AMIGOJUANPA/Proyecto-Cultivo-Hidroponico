/*
 * Prueba 08 — Botón de reset de fallas
 * Placa: Arduino MEGA 2560
 *
 * Cableado:
 *   D14 -> pulsador -> GND
 *   Pull-up interno activado; no hace falta resistencia externa.
 *
 * Qué hace:
 *   Mide la pulsación con debounce y avisa cuando se alcanzan los 2 s
 *   que el firmware principal usa para borrar fallas.
 *
 * Monitor serial: 9600
 */

const uint8_t PIN_RESET = 14;
const unsigned long DEBOUNCE_MS = 50;
const unsigned long HOLD_MS = 2000;

bool estable = false;
bool ultimoRaw = false;
bool reportado = false;
unsigned long ultimoCambio = 0;
unsigned long inicioPulsacion = 0;
unsigned long ultimoAviso = 0;

bool leerRaw() {
  return digitalRead(PIN_RESET) == LOW;
}

void setup() {
  pinMode(PIN_RESET, INPUT_PULLUP);

  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 08: BOTON DE RESET ==="));
  Serial.println(F("D14 -> pulsador -> GND (pull-up interno)"));
  Serial.print(F("Umbral: "));
  Serial.print(HOLD_MS);
  Serial.println(F(" ms"));

  ultimoRaw = leerRaw();
  estable = ultimoRaw;
  ultimoCambio = millis();
  if (estable) {
    inicioPulsacion = millis();
    Serial.println(F("Boton detectado como presionado al arrancar."));
  }
}

void loop() {
  bool raw = leerRaw();

  if (raw != ultimoRaw) {
    ultimoRaw = raw;
    ultimoCambio = millis();
  }

  if (millis() - ultimoCambio >= DEBOUNCE_MS && raw != estable) {
    estable = raw;
    if (estable) {
      inicioPulsacion = millis();
      reportado = false;
      Serial.println(F("PRESIONADO"));
    } else {
      unsigned long duracion = millis() - inicioPulsacion;
      Serial.print(F("LIBERADO tras "));
      Serial.print(duracion);
      Serial.println(F(" ms"));
      if (!reportado) {
        Serial.println(F("Pulsacion corta: no alcanzo el umbral."));
      }
      reportado = false;
    }
  }

  if (estable) {
    unsigned long duracion = millis() - inicioPulsacion;

    if (duracion >= HOLD_MS && !reportado) {
      reportado = true;
      Serial.println(F("RESET VALIDO: 2 s alcanzados."));
    }

    if (millis() - ultimoAviso >= 500) {
      ultimoAviso = millis();
      Serial.print(F("Manteniendo... "));
      Serial.print(duracion);
      Serial.println(F(" ms"));
    }
  }
}
