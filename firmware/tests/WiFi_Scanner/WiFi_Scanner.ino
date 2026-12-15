/*
 * WiFi_Scanner — Escaneo de redes 2.4 GHz y 5 GHz con canal y RSSI
 * ==============================================================
 * Placa: ESP32 Dev Module (ESP32-WROOM-32 o similar).
 *
 * Qué hace:
 *   - Escanea todas las redes WiFi visibles (2.4 GHz y 5 GHz).
 *   - Muestra para cada red:
 *       • SSID (nombre)
 *       • Canal (frequency channel)
 *       • RSSI (señal en dBm: negativo = más débil)
 *       • Tipo de seguridad (abierta, WPA, WPA2, WPA3, etc.)
 *   - Clasifica automáticamente si cada red es de 2.4 GHz o 5 GHz
 *     basándose en el canal (canales ≤ 14 suelen ser 2.4 GHz).
 *   - Al final, muestra un resumen contando cuántas redes de cada banda se encontraron.
 *
 * Uso:
 *   1. Cargar este sketch al ESP32.
 *   2. Abrir el Monitor Serie a 115200 baudios.
 *   2. Ver la lista completa de redes y sus canales.
 *   3. Anotar el SSID y canal de la red que deseas usar.
 *   4. Configurar ese SSID en tu otro sketch (ej. hidroponia_mega o esp32_telegram_bridge).
 *
 * Notas:
 *   - El ESP32 solo puede escanear activamente un rango de frecuencia a la vez,
 *     pero la librería WiFi.scanNetworks()返回所有可见 redes con su información
 *     de canal. Los canales 1-14 (typicalmente) son 2.4 GHz, y a partir de 36 son 5 GHz.
 *   - Este sketch NO se conecta a ninguna red; solo escanea y muestra información.
 *   - Tarda unos segundos en completar el escaneo (hasta ~15 s si hay muchas redes).
 */

#include <WiFi.h>

// Número máximo de redes a mostrar (según el firmware ESP32, hasta ~20-25)
#define MAX_REDES_MOSTRAR 25

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("=== WiFi_Scanner: Escaneo de redes 2.4 GHz y 5 GHz ===");
  Serial.println("Esperando a que el WiFi inicialice...");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  // Escaneo: false = no incluir redes ocultas, true = incluir
  // El escaneo puede tardar unos segundos dependiendo de la cantidad de redes.
  Serial.println("Iniciando escaneo... (esto puede tomar 5-10 seg)");
  int n = WiFi.scanNetworks(true, true); // true, true = incluir redes ocultas y mostrar RSSI

  if (n <= 0) {
    Serial.println("No se detectaron redes. Revisar antena o posición del ESP32.");
  } else {
    Serial.print("Se detectaron ");
    Serial.print(n);
    Serial.println(" redes.");
    Serial.println();

    // Variables para contar bandas
    int redes24 = 0;
    int redes5 = 0;
    int redesOtro = 0;

    Serial.println("--- Lista de redes ---");
    Serial.print("SSID");
    Serial.print("\t\t");
    Serial.print("Canal");
    Serial.print("\t");
    Serial.print("RSSI (dBm)");
    Serial.print("\t");
    Serial.print("Seguridad");
    Serial.print("\t");
    Serial.println("Band");

    for (int i = 0; i < n && i < MAX_REDES_MOSTRAR; i++) {
      String ssid = WiFi.SSID(i);
      int canal = WiFi.channel(i);
      int rssi = WiFi.RSSI(i);
      int encType = WiFi.encryptionType(i);

      // Clasificar banda basándose en el canal
      // Canales 1-14 son típicamente 2.4 GHz; a partir de 36 son 5 GHz
      String banda;
      if (canal >= 1 && canal <= 14) {
        banda = "2.4 GHz";
        redes24++;
      } else if (canal >= 36 && canal <= 165) {
        banda = "5 GHz";
        redes5++;
      } else {
        banda = "Otro";
        redesOtro++;
      }

      // Mapear tipo de seguridad a texto
      String seguridad;
      switch (encType) {
        case WIFI_AUTH_OPEN:  seguridad = "Abierta"; break;
        case WIFI_AUTH_WEP:   seguridad = "WEP"; break;
        case WIFI_AUTH_WPA_PSK: seguridad = "WPA-PSK"; break;
        case WIFI_AUTH_WPA2_PSK: seguridad = "WPA2-PSK"; break;
        case WIFI_AUTH_WPA_WPA2_PSK: seguridad = "WPA/WPA2-PSK"; break;
        case WIFI_AUTH_WPA2_ENTERPRISE: seguridad = "WPA2-Enterprise"; break;
        case WIFI_AUTH_WPA3_PSK: seguridad = "WPA3-PSK"; break;
        default: seguridad = "Desconocida"; break;
      }

      // Imprimir fila formateada
      // Anchos aproximados para alineación en terminal
      Serial.print(ssid);
      // Rellenar hasta 20 caracteres
      int spaces = 20 - ssid.length();
      while (spaces-- > 0) Serial.print(" ");
      
      Serial.print(canal);
      Serial.print("\t\t");
      Serial.print(rssi);
      Serial.print("\t\t");
      Serial.print(seguridad);
      Serial.print("\t\t");
      Serial.println(banda);
    }

    Serial.println("--- Resumen ---");
    Serial.print("Redes 2.4 GHz encontradas: ");
    Serial.println(redes24);
    Serial.print("Redes 5 GHz encontradas: ");
    Serial.println(redes5);
    if (redesOtro > 0) {
      Serial.print("Otras redes (canal fuera de rangos típicos): ");
      Serial.println(redesOtro);
    }
    Serial.println();
    Serial.println("Observaciones:");
    Serial.println("- Canales 1-13 (y a veces 14) son típicamente 2.4 GHz.");
    Serial.println("- Canales 36, 40, 44, 48, 52-64, 100-165 son típicamente 5 GHz.");
    Serial.println("- El RSSI negativo indica señal más débil; -50 a -60 es buena, -70 es regular, -80+ es débil.");
    Serial.println("- Anota el SSID y canal de la red que quieras usar en tu otro sketch.");
  }
}

void loop() {
  // Nada: el scanner se ejecuta una sola vez al encender
  delay(10000); // Reducir ruido en el loop, pero realmente no hace nada útil
}