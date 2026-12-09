/*
 * Prueba 05 — Módulo de relé
 * Placa: Arduino MEGA 2560
 *
 * OBJETIVO:
 *   Verificar que el Arduino cambia el pin del relé, que el módulo
 *   recibe la señal y que el relé conmuta (clic / LED).
 *
 * CABLEADO:
 *   VCC -> 5V
 *   GND -> GND
 *   IN  -> D44
 *   LCD SDA -> D20
 *   LCD SCL -> D21
 *
 * SEGURIDAD:
 *   - Haz esta prueba con la BOMBA y los 120 V AC DESCONECTADOS.
 *   - No conectes la red a la protoboard.
 *   - El relé solo conmuta; no alimenta la bomba desde el Arduino.
 *
 * IMPORTANTE:
 *   Esta prueba no puede saber automáticamente si el contacto interno
 *   cerró, porque no usa una entrada de retroalimentación. Verifica:
 *     - clic audible,
 *     - cambio de LED del módulo,
 *     - y con multímetro, continuidad COM-NO (bomba desconectada).
 *
 * Comandos por serial (9600):
 *   S = 20 ciclos OFF/ON
 *   1 = relé ON manual
 *   0 = relé OFF manual
 *   X = detener y OFF
 *   L = cambiar lógica activo en bajo / activo en alto
 *   P = cambiar pin del relé (D44/D13/D11/D6)
 *   D = mostrar diagnóstico de cableado
 *   ? = ayuda
 *
 * Monitor serial: 9600
 * Librerías: LiquidCrystal I2C
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ------------------------------------------------------------
//  CONFIGURACIÓN
// ------------------------------------------------------------
// Pin inicial del relé. Se puede cambiar en caliente con el comando P
// para descartar un pin o un cable defectuoso.
const uint8_t PINES_RELE[] = {44, 13, 11, 6};
const uint8_t PINES_RELE_TOTAL = sizeof(PINES_RELE) / sizeof(PINES_RELE[0]);
uint8_t indicePin = 0;
uint8_t PIN_RELAY = PINES_RELE[0];

// Lógica inicial. Se puede cambiar en caliente con el comando L.
#define RELAY_ACTIVE_LOW 1

#define LCD_COLS 20
#define LCD_ROWS 4

const uint16_t CICLOS_TOTAL = 20;
const uint32_t ON_MS = 1000;
const uint32_t OFF_MS = 1000;
const uint32_t LCD_INTERVAL_MS = 250;

// ------------------------------------------------------------
//  LCD
// ------------------------------------------------------------
LiquidCrystal_I2C* lcd = NULL;
uint8_t lcdAddr = 0;

uint8_t buscarLcd() {
  const uint8_t candidatos[] = {0x27, 0x3F};
  for (uint8_t i = 0; i < sizeof(candidatos); i++) {
    Wire.beginTransmission(candidatos[i]);
    if (Wire.endTransmission() == 0) return candidatos[i];
  }
  return 0;
}

void lcdLine(uint8_t row, const char* text) {
  if (lcd == NULL) return;
  lcd->setCursor(0, row);
  uint8_t len = strlen(text);
  if (len > LCD_COLS) len = LCD_COLS;
  lcd->print(text);
  for (uint8_t i = len; i < LCD_COLS; i++) lcd->print(' ');
}

// ------------------------------------------------------------
//  ESTADO
// ------------------------------------------------------------
bool activeLow = RELAY_ACTIVE_LOW;
uint8_t RELAY_ON  = RELAY_ACTIVE_LOW ? LOW : HIGH;
uint8_t RELAY_OFF = RELAY_ACTIVE_LOW ? HIGH : LOW;

void fijarLogica(bool bajo) {
  activeLow = bajo;
  RELAY_ON  = bajo ? LOW : HIGH;
  RELAY_OFF = bajo ? HIGH : LOW;
}

enum Modo { MODO_OFF, MODO_MANUAL_ON, MODO_CICLOS };
Modo modo = MODO_OFF;

bool relayOn = false;
unsigned long ultimoCambio = 0;
uint16_t ciclosHechos = 0;

void aplicarRele(bool encendido) {
  digitalWrite(PIN_RELAY, encendido ? RELAY_ON : RELAY_OFF);
  relayOn = encendido;
}

// Suelta el pin actual y toma el siguiente de la lista.
void cambiarPinRele() {
  // Deja el pin anterior en nivel de reposo, no flotando: si el cable IN
  // sigue conectado ahí, el módulo no debe activarse solo.
  digitalWrite(PIN_RELAY, RELAY_OFF);

  indicePin = (indicePin + 1) % PINES_RELE_TOTAL;
  PIN_RELAY = PINES_RELE[indicePin];

  digitalWrite(PIN_RELAY, RELAY_OFF);
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, RELAY_OFF);
  relayOn = false;
}

// ------------------------------------------------------------
//  LCD
// ------------------------------------------------------------
void actualizarLcd() {
  if (lcd == NULL) return;

  static unsigned long ultima = 0;
  if (millis() - ultima < LCD_INTERVAL_MS) return;
  ultima = millis();

  char buf[LCD_COLS + 1];

  snprintf(buf, sizeof(buf), "PRUEBA 05 - D%u", (unsigned)PIN_RELAY);
  lcdLine(0, buf);

  snprintf(buf, sizeof(buf), "RELE:%s D%u:%s",
           relayOn ? "ON " : "OFF",
           (unsigned)PIN_RELAY,
           digitalRead(PIN_RELAY) == HIGH ? "HIGH" : "LOW");
  lcdLine(1, buf);

  snprintf(buf, sizeof(buf), "Ciclos:%02u/%02u L:%s",
           (unsigned)ciclosHechos,
           (unsigned)CICLOS_TOTAL,
           activeLow ? "BAJO" : "ALTO");
  lcdLine(2, buf);

  if (modo == MODO_CICLOS) {
    lcdLine(3, "Probando...");
  } else if (relayOn) {
    lcdLine(3, "Verifica clic/LED");
  } else {
    lcdLine(3, "Si no: VCC/GND/IN");
  }
}

// ------------------------------------------------------------
//  SERIAL
// ------------------------------------------------------------
void ayuda() {
  Serial.println(F("Comandos:"));
  Serial.println(F("  S = 20 ciclos OFF/ON"));
  Serial.println(F("  1 = ON manual"));
  Serial.println(F("  0 = OFF manual"));
  Serial.println(F("  X = detener y OFF"));
  Serial.println(F("  L = cambiar logica BAJO/ALTO"));
  Serial.println(F("  P = cambiar pin del rele (44/13/11/6)"));
  Serial.println(F("  D = diagnostico de cableado"));
  Serial.println(F("  ? = esta ayuda"));
}

void diagnostico() {
  Serial.println(F("--- DIAGNOSTICO DEL RELE ---"));
  Serial.println(F("1. VCC del modulo a 5V del Arduino."));
  Serial.println(F("2. GND del modulo al GND del Arduino."));
  Serial.println(F("3. IN del modulo al pin indicado (por defecto D44)."));
  Serial.println(F("   Si D44 no responde, envia P y mueve el cable a D13."));
  Serial.println(F("4. El modulo debe compartir GND con el Arduino."));
  Serial.println(F("5. Si tiene jumper JD-VCC, debe estar puesto o con 5V."));
  Serial.println(F("6. Si tiene jumper H/L, prueba ambas posiciones."));
  Serial.println(F("7. Logica actual:"));
  Serial.print(F("   "));
  Serial.println(activeLow ? F("ACTIVO EN BAJO") : F("ACTIVO EN ALTO"));
  Serial.println(F("   Envia L para probar la otra logica."));
  Serial.println(F("8. Si el LED nunca cambia, revisa alimentacion/señal."));
  Serial.println(F("9. Si el LED cambia pero no hay clic, revisa el modulo."));
  Serial.println(F("10. Si hace clic pero la bomba no arranca, el problema"));
  Serial.println(F("    esta en el contacto o en el cableado de potencia."));
  Serial.println(F("--- FIN DEL DIAGNOSTICO ---"));
}

void imprimirEstado() {
  Serial.print(F("Rele: "));
  Serial.print(relayOn ? F("ON") : F("OFF"));
  Serial.print(F("  Pin: D"));
  Serial.print(PIN_RELAY);
  Serial.print(F("="));
  Serial.print(digitalRead(PIN_RELAY) == HIGH ? F("HIGH") : F("LOW"));
  Serial.print(F("  Logica: "));
  Serial.print(activeLow ? F("BAJO") : F("ALTO"));
  Serial.print(F("  Ciclos: "));
  Serial.print(ciclosHechos);
  Serial.print('/');
  Serial.println(CICLOS_TOTAL);
}

// ------------------------------------------------------------
//  SETUP
// ------------------------------------------------------------
void setup() {
  // Nivel seguro primero.
  digitalWrite(PIN_RELAY, RELAY_OFF);
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, RELAY_OFF);

  Serial.begin(9600);
  delay(500);

  Wire.begin();
  lcdAddr = buscarLcd();
  if (lcdAddr != 0) {
    lcd = new LiquidCrystal_I2C(lcdAddr, LCD_COLS, LCD_ROWS);
    lcd->init();
    lcd->backlight();
    lcd->clear();
    lcdLine(0, "PRUEBA RELE 05");
    lcdLine(1, "IN=D44  VCC=5V");
    lcdLine(2, "Bomba desconectada");
    lcdLine(3, "Envia S por serial");
  }

  Serial.println();
  Serial.println(F("=== PRUEBA 05: RELE ==="));
  Serial.println(F("BOMBA Y 120 V AC DESCONECTADOS."));
  Serial.print(F("Logica: "));
  Serial.println(activeLow ? F("ACTIVO EN BAJO") : F("ACTIVO EN ALTO"));
  Serial.println(F("El rele debe estar OFF ahora."));
  ayuda();
  diagnostico();

  delay(1000);
  actualizarLcd();
}

// ------------------------------------------------------------
//  LOOP
// ------------------------------------------------------------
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
      imprimirEstado();
    } else if (c == '0' || c == 'X' || c == 'x') {
      modo = MODO_OFF;
      aplicarRele(false);
      Serial.println(F("Rele OFF."));
      imprimirEstado();
    } else if (c == 'L' || c == 'l') {
      modo = MODO_OFF;
      aplicarRele(false);
      fijarLogica(!activeLow);
      aplicarRele(false);
      Serial.print(F("Logica cambiada a "));
      Serial.println(activeLow ? F("ACTIVO EN BAJO") : F("ACTIVO EN ALTO"));
      Serial.println(F("Envia 1 para activar con esta logica."));
      imprimirEstado();
    } else if (c == 'P' || c == 'p') {
      modo = MODO_OFF;
      cambiarPinRele();
      Serial.print(F("Pin del rele cambiado a D"));
      Serial.println(PIN_RELAY);
      Serial.println(F("Mueve el cable IN del modulo a ese pin."));
      Serial.println(F("Luego envia 1 y 0."));
      imprimirEstado();
    } else if (c == 'D' || c == 'd') {
      diagnostico();
    } else if (c == '?') {
      ayuda();
    } else {
      Serial.print(F("Comando desconocido: "));
      Serial.println(c);
    }
  }

  if (modo == MODO_CICLOS) {
    uint32_t espera = relayOn ? ON_MS : OFF_MS;
    if (millis() - ultimoCambio >= espera) {
      ultimoCambio = millis();

      if (relayOn) {
        aplicarRele(false);
        Serial.println(F("  OFF"));
        if (ciclosHechos >= CICLOS_TOTAL) {
          modo = MODO_OFF;
          Serial.println(F("Fin: 20 ciclos completados."));
          imprimirEstado();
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
  }

  actualizarLcd();
}
