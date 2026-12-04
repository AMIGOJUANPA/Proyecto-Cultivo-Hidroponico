/*
 * Prueba 06 — Buzzer y LED de alarma
 * Placa: Arduino MEGA 2560
 *
 * Cableado:
 *   LED:    D8 -> 330 Ω -> ánodo LED -> cátodo -> GND
 *   Buzzer activo 5 V: D7 -> (+) buzzer -> (-) -> GND
 *   Si el buzzer consume más de 20 mA: transistor NPN, 1 kΩ en base
 *   y diodo 1N4148 en el colector.
 *
 * Ajusta BUZZER_ACTIVE:
 *   1 = buzzer activo (suena con HIGH)
 *   0 = buzzer pasivo (usa tone())
 *
 * Comandos por serial (9600):
 *   l = encender/apagar LED
 *   b = un beep
 *   a = secuencia de alarma
 *   m = encender/apagar demo automática
 *   ? = ayuda
 */

const uint8_t PIN_BUZZER = 7;
const uint8_t PIN_LED = 8;

#define BUZZER_ACTIVE 1

bool ledOn = false;
bool demo = false;
unsigned long ultimoDemo = 0;

void setLed(bool encendido) {
  ledOn = encendido;
  digitalWrite(PIN_LED, encendido ? HIGH : LOW);
}

void beep(uint16_t ms) {
#if BUZZER_ACTIVE
  digitalWrite(PIN_BUZZER, HIGH);
  delay(ms);
  digitalWrite(PIN_BUZZER, LOW);
#else
  tone(PIN_BUZZER, 2000, ms);
  delay(ms);
  noTone(PIN_BUZZER);
#endif
}

void alarma() {
  for (uint8_t i = 0; i < 5; i++) {
    setLed(true);
    beep(120);
    setLed(false);
    delay(120);
  }
}

void ayuda() {
  Serial.println(F("Comandos:"));
  Serial.println(F("  l = LED on/off"));
  Serial.println(F("  b = beep"));
  Serial.println(F("  a = alarma (5 beeps + LED)"));
  Serial.println(F("  m = demo automatica on/off"));
  Serial.println(F("  ? = ayuda"));
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 06: BUZZER Y LED ==="));
  Serial.println(F("LED=D8 (330 ohm)  BUZZER=D7"));
  Serial.print(F("Buzzer configurado como: "));
  Serial.println(BUZZER_ACTIVE ? F("ACTIVO") : F("PASIVO"));
  ayuda();
}

void loop() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\r' || c == '\n' || c == ' ') continue;

    if (c == 'l' || c == 'L') {
      setLed(!ledOn);
      Serial.print(F("LED "));
      Serial.println(ledOn ? F("ON") : F("OFF"));
    } else if (c == 'b' || c == 'B') {
      beep(200);
      Serial.println(F("Beep."));
    } else if (c == 'a' || c == 'A') {
      Serial.println(F("Alarma..."));
      alarma();
      Serial.println(F("Fin de alarma."));
    } else if (c == 'm' || c == 'M') {
      demo = !demo;
      ultimoDemo = millis();
      Serial.print(F("Demo "));
      Serial.println(demo ? F("ON") : F("OFF"));
    } else if (c == '?') {
      ayuda();
    } else {
      Serial.print(F("Comando desconocido: "));
      Serial.println(c);
    }
  }

  if (demo && millis() - ultimoDemo >= 3000) {
    ultimoDemo = millis();
    setLed(!ledOn);
    beep(80);
  }
}
