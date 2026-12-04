/*
 * Prueba 01 — LCD I2C
 * Placa: Arduino MEGA 2560
 *
 * Cableado:
 *   SDA -> D20
 *   SCL -> D21
 *   5V  -> 5V del backpack
 *   GND -> GND
 *
 * Qué hace:
 *   Busca el backpack en 0x27 o 0x3F, inicializa el LCD y muestra
 *   cuatro líneas de texto. Si tu LCD es 16x2, cambia LCD_COLS/LCD_ROWS.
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

void setup() {
  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 01: LCD I2C ==="));
  Serial.print(F("Buscando LCD "));
  Serial.print(LCD_COLS);
  Serial.print('x');
  Serial.println(LCD_ROWS);

  Wire.begin();
  lcdAddr = buscarLcd();

  if (lcdAddr == 0) {
    Serial.println(F("No se encontro LCD en 0x27 ni 0x3F."));
    Serial.println(F("Ejecuta primero 00_i2c_scan."));
    return;
  }

  Serial.print(F("LCD en 0x"));
  if (lcdAddr < 16) Serial.print('0');
  Serial.println(lcdAddr, HEX);

  lcd = new LiquidCrystal_I2C(lcdAddr, LCD_COLS, LCD_ROWS);
  lcd->init();
  lcd->backlight();
  lcd->clear();

  lcd->setCursor(0, 0);
  lcd->print(F("LCD OK"));
  lcd->setCursor(0, 1);
  lcd->print(F("Addr 0x"));
  if (lcdAddr < 16) lcd->print('0');
  lcd->print(lcdAddr, HEX);
  lcd->print(' ');
  lcd->print(LCD_COLS);
  lcd->print('x');
  lcd->print(LCD_ROWS);
  if (LCD_ROWS > 2) {
    lcd->setCursor(0, 2);
    lcd->print(F("D20=SDA  D21=SCL"));
  }
}

void loop() {
  if (lcd == NULL) {
    delay(1000);
    return;
  }

  static unsigned long ultima = 0;
  if (millis() - ultima < 1000) return;
  ultima = millis();

  if (LCD_ROWS > 3) {
    lcd->setCursor(0, 3);
    lcd->print(F("Uptime: "));
    lcd->print(millis() / 1000);
    lcd->print(F(" s     "));
  }
}
