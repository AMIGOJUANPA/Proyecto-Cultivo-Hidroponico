/*
 * Prueba 03 — DS18B20
 * Placa: Arduino MEGA 2560
 *
 * Cableado:
 *   VCC  -> 5V
 *   GND  -> GND
 *   DATA -> D4
 *   Pull-up de 4,7 kΩ entre DATA y 5V
 *
 * Qué hace:
 *   Detecta los dispositivos 1-Wire en D4, muestra su dirección ROM
 *   y la temperatura. Sirve para verificar la sonda y el pull-up.
 *
 * Importante:
 *   Si D4 está compartido con el módulo TDS, prueba primero SIN el módulo.
 *   Si con el módulo conectado la sonda desaparece, usa una segunda DS18B20
 *   directa a D4.
 *
 * Monitor serial: 9600
 * Librerías: OneWire, DallasTemperature
 */

#include <OneWire.h>
#include <DallasTemperature.h>

const uint8_t PIN_DS18B20 = 4;

OneWire oneWire(PIN_DS18B20);
DallasTemperature sensors(&oneWire);

void imprimirDireccion(DeviceAddress addr) {
  for (uint8_t i = 0; i < 8; i++) {
    if (addr[i] < 16) Serial.print('0');
    Serial.print(addr[i], HEX);
    if (i < 7) Serial.print(':');
  }
}

void setup() {
  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 03: DS18B20 ==="));
  Serial.println(F("DATA=D4  VCC=5V  GND=GND  pull-up=4.7k a 5V"));

  sensors.begin();
  sensors.setResolution(12);

  uint8_t cantidad = sensors.getDeviceCount();
  Serial.print(F("Dispositivos encontrados: "));
  Serial.println(cantidad);

  if (cantidad == 0) {
    Serial.println(F("No hay DS18B20."));
    Serial.println(F("Revisa DATA en D4, VCC, GND y el pull-up de 4,7 kΩ."));
    Serial.println(F("Si el modulo TDS esta conectado, desconectalo y reintenta."));
    return;
  }

  for (uint8_t i = 0; i < cantidad; i++) {
    DeviceAddress addr;
    if (sensors.getAddress(addr, i)) {
      Serial.print(F("  Sonda "));
      Serial.print(i);
      Serial.print(F(": "));
      imprimirDireccion(addr);
      Serial.println();
    }
  }
}

void loop() {
  if (sensors.getDeviceCount() == 0) {
    delay(2000);
    return;
  }

  sensors.requestTemperatures();

  uint8_t cantidad = sensors.getDeviceCount();
  for (uint8_t i = 0; i < cantidad; i++) {
    DeviceAddress addr;
    if (!sensors.getAddress(addr, i)) continue;

    float t = sensors.getTempC(addr);

    Serial.print(F("Sonda "));
    Serial.print(i);
    Serial.print(F(": "));

    if (t == DEVICE_DISCONNECTED_C) {
      Serial.println(F("DESCONECTADA (-127 C)"));
    } else if (t == 85.0) {
      Serial.println(F("85.0 C (valor de reset; lectura no valida)"));
    } else if (t < -55.0 || t > 125.0) {
      Serial.print(F("FUERA DE RANGO: "));
      Serial.print(t, 2);
      Serial.println(F(" C"));
    } else {
      Serial.print(t, 2);
      Serial.println(F(" C"));
    }
  }

  Serial.println(F("-----------------------------"));
  delay(1000);
}
