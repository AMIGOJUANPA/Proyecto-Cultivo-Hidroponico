/*
 * Prueba 10 — LCD I2C con el formato del firmware
 * Placa: Arduino MEGA 2560
 *
 * Cableado:
 *   SDA -> D20
 *   SCL -> D21
 *   5V  -> 5V del backpack
 *   GND -> GND
 *
 * Qué hace:
 *   Inicializa la LCD igual que la prueba 01 (que funciona) y muestra el
 *   mismo formato de 4 filas que usa hidroponia_mega:
 *
 *     [prox 08:31] IDLE
 *     niv 44.6cm
 *     T 24.75C | EC 394
 *     bomba OFF
 *
 *   Si esto se ve bien pero el firmware principal no, el problema está en
 *   el resto del firmware, no en la LCD ni en el formato.
 *
 * Monitor serial: 9600
 * Librería: LiquidCrystal I2C
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define LCD_COLS 20
#define LCD_ROWS 4

LiquidCrystal_I2C* lcd = NULL;
uint8_t lcdAddr = 0;

uint8_t buscarLcd() {
  const uint8_t candidatos[] = {0x27, 0x3F};
  for (uint8_t i = 0; i < sizeof(candidatos); i++) {
    Wire.beginTransmission(candidatos[i]);
    if (Wire.endTransmission() == 0) {
      return candidatos[i];
    }
  }
  return 0;
}

void escribirFila(uint8_t fila, const char* texto) {
  char buf[LCD_COLS + 1];
  // avr-libc no soporta el ancho variable ("%-*s"): aborta la salida.
  // Relleno manual a LCD_COLS columnas.
  uint8_t len = 0;
  while (texto[len] != '\0' && len < LCD_COLS) {
    buf[len] = texto[len];
    len++;
  }
  while (len < LCD_COLS) buf[len++] = ' ';
  buf[LCD_COLS] = '\0';
  lcd->setCursor(0, fila);
  lcd->print(buf);
}

void setup() {
  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 10: LCD FORMATO FIRMWARE ==="));

  Wire.begin();
  lcdAddr = buscarLcd();

  if (lcdAddr == 0) {
    Serial.println(F("No se encontro LCD en 0x27 ni 0x3F."));
    return;
  }

  Serial.print(F("LCD en 0x"));
  if (lcdAddr < 16) Serial.print('0');
  Serial.println(lcdAddr, HEX);

  lcd = new LiquidCrystal_I2C(lcdAddr, LCD_COLS, LCD_ROWS);
  lcd->init();
  lcd->backlight();
  lcd->clear();

  Serial.println(F("LCD inicializada. Mostrando formato de 4 filas..."));
}

void loop() {
  if (lcd == NULL) {
    delay(1000);
    return;
  }

  static unsigned long ultima = 0;
  static unsigned long segundos = 0;
  if (millis() - ultima < 1000) return;
  ultima = millis();
  segundos++;

  // Valores de ejemplo, iguales a los del log.
  char fila0[LCD_COLS + 1];
  char fila1[LCD_COLS + 1];
  char fila2[LCD_COLS + 1];
  char fila3[LCD_COLS + 1];

  snprintf(fila0, sizeof(fila0), "[prox %02lu:%02lu] IDLE",
           (segundos / 60) % 100, segundos % 60);

  long l10 = 446;  // 44.6 cm
  snprintf(fila1, sizeof(fila1), "niv %ld.%ldcm", l10 / 10, l10 % 10);

  long t100 = 2475;  // 24.75 C
  snprintf(fila2, sizeof(fila2), "T %ld.%02ldC | EC 394",
           t100 / 100, t100 % 100);

  snprintf(fila3, sizeof(fila3), "bomba OFF");

  escribirFila(0, fila0);
  escribirFila(1, fila1);
  escribirFila(2, fila2);
  escribirFila(3, fila3);

  // Eco por serial para confirmar que el sketch corre.
  Serial.print(F("LCD0: ")); Serial.println(fila0);
  Serial.print(F("LCD1: ")); Serial.println(fila1);
  Serial.print(F("LCD2: ")); Serial.println(fila2);
  Serial.print(F("LCD3: ")); Serial.println(fila3);
}
