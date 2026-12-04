/*
 * Prueba 00 — Escáner I2C
 * Placa: Arduino MEGA 2560
 *
 * Cableado:
 *   SDA -> D20
 *   SCL -> D21
 *   5V  -> 5V del backpack LCD
 *   GND -> GND
 *
 * Qué hace:
 *   Recorre las direcciones I2C 0x01..0x7F y muestra las que responden.
 *   La mayoría de backpacks LCD usan 0x27 o 0x3F.
 *
 * Monitor serial: 9600
 */

#include <Wire.h>

void setup() {
  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 00: ESCANER I2C ==="));
  Serial.println(F("SDA = D20, SCL = D21, 5V y GND del backpack"));
  Serial.println(F("Buscando dispositivos..."));

  Wire.begin();

  uint8_t encontrados = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print(F("  Encontrado: 0x"));
      if (addr < 16) Serial.print('0');
      Serial.println(addr, HEX);
      encontrados++;
    }
  }

  if (encontrados == 0) {
    Serial.println(F("No se encontro ningun dispositivo."));
    Serial.println(F("Revisa: 5V, GND, SDA/SCL no invertidos, backpack conectado."));
    Serial.println(F("Si el backpack tiene pull-ups, no hacen falta externas."));
  } else {
    Serial.print(F("Total: "));
    Serial.println(encontrados);
    Serial.println(F("Anota la direccion para la prueba 01_lcd."));
  }
}

void loop() {
  // Sin bucle: es una prueba de un solo paso.
}
