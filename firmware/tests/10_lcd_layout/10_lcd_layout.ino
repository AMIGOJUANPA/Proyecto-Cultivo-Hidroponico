/*
 * Prueba 10 — LCD I2C 16x2 con el formato del firmware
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
 *   mismo formato de 2 filas que usa hidroponia_mega (LCD 16x2):
 *
 *     [10:16] Niv 44.6
 *     EC 394 T24.75C
 *
 *   Si esto se ve bien pero el firmware principal no, el problema está en
 *   el resto del firmware, no en la LCD ni en el formato.
 *
 * Monitor serial: 9600
 * Librería: LiquidCrystal I2C
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define LCD_COLS 16
#define LCD_ROWS 2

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
  Serial.println(F("=== PRUEBA 10: LCD 16x2 FORMATO FIRMWARE ==="));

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

  Serial.println(F("LCD inicializada. Mostrando formato de 2 filas..."));
}

void loop() {
  if (lcd == NULL) {
    delay(1000);
    return;
  }

  static unsigned long ultima = 0;
  static unsigned long segundos = 616;  // arranca en 10:16
  if (millis() - ultima < 1000) return;
  ultima = millis();
  if (segundos > 0) segundos--;

  char fila0[LCD_COLS + 1];
  char fila1[LCD_COLS + 1];

  // ARRIBA: [temporizador] + nivel.
  long l10 = 446;  // 44.6 cm
  snprintf(fila0, sizeof(fila0), "[%02lu:%02lu] Niv %ld.%ld",
           segundos / 60, segundos % 60, l10 / 10, l10 % 10);

  // ABAJO: EC + temperatura (2 decimales).
  long t100 = 2475;  // 24.75 C
  snprintf(fila1, sizeof(fila1), "EC 394 T%ld.%02ldC", t100 / 100, t100 % 100);

  escribirFila(0, fila0);
  escribirFila(1, fila1);

  // Eco por serial para confirmar que el sketch corre.
  Serial.print(F("Fila0: ")); Serial.println(fila0);
  Serial.print(F("Fila1: ")); Serial.println(fila1);
}
