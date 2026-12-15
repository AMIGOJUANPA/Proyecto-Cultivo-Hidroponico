/*
 * MACADRRESSS — Muestra la dirección MAC del ESP32
 * =================================================
 * Placa: ESP32 Dev Module (elegir la placa real en Arduino IDE).
 *
 * Qué hace:
 *   - Inicia el Monitor Serie a 115200 y muestra la dirección MAC de
 *     WiFi del ESP32 en formato AA:BB:CC:DD:EE:FF.
 *   - Sirve para identificarlo en el router (filtrado MAC / IP fija)
 *     o para anotar el dispositivo antes de cargar el puente Telegram.
 *
 * Uso:
 *   1. Cargar este sketch al ESP32 (por USB).
 *   2. Abrir el Monitor Serie de Arduino IDE a 115200 baud.
 *   3. Anotar la línea "WiFi MAC (STA): XX:XX:XX:XX:XX:XX".
 *
 * Nota: el Arduino MEGA no tiene MAC propia; la MAC es la del ESP32.
 */

#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println(F("=== MACADRRESSS: MAC del ESP32 ==="));

  // WiFi.macAddress() devuelve la MAC de la interfaz STA (la que se usa
  // para conectarse al router). Iniciar el modo STA asegura que esté lista.
  WiFi.mode(WIFI_STA);
  delay(100);

  Serial.print(F("WiFi MAC (STA): "));
  Serial.println(WiFi.macAddress());

  // Datos útiles del chip para identificar la placa
  Serial.print(F("Modelo: "));
  Serial.println(ESP.getChipModel());
  Serial.print(F("Revision: "));
  Serial.println(ESP.getChipRevision());
  Serial.print(F("Cores: "));
  Serial.println(ESP.getChipCores());
  Serial.print(F("Flash: "));
  Serial.print(ESP.getFlashChipSize() / (1024 * 1024));
  Serial.println(F(" MB"));

  Serial.println(F("-----------------------------------"));
  Serial.println(F("Anota la WiFi MAC (STA)."));
}

void loop() {
  // Nada por hacer: el dato se muestra una sola vez al encender.
}
