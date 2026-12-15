/*
 * ESP32 — Puente Arduino MEGA ↔ Telegram (Mensajes a iPhone)
 * ==========================================================
 * Placa: ESP32 Dev Module (ESP32-WROOM-32 o similar; elegir la placa real
 *        en Arduino IDE > Herramientas > Placa).
 *
 * Qué hace:
 *   - Escucha por su UART0 (Serial: GPIO3 = RX, GPIO1 = TX) los mensajes
 *     que le envía el Arduino MEGA:
 *       "MEGA:INICIADO"
 *       "BOMBA:1|riego"
 *       "BOMBA:0|apagada"
 *   - Al recibir un cambio de bomba, envía un mensaje a Telegram al iPhone.
 *
 * Cableado (Mega D2/D3 <-> ESP32 GPIO1/GPIO3):
 *   ESP32 GPIO1 (TX)  -> Mega D2 (SoftwareSerial RX)
 *   ESP32 GPIO3 (RX)  <- Mega D3 (SoftwareSerial TX)
 *                        OJO: Mega TX es 5V. Usar divisor 1kΩ + 2kΩ:
 *                        D3 ---[1kΩ]---+--- GPIO3
 *                                      |
 *                                    [2kΩ]
 *                                      |
 *                                     GND
 *   GND Mega <-> GND ESP32 (común)
 *
 * ⚠️ Al flashear el ESP32 por USB, desconectar el cable del Mega al GPIO3
 *    (el USB-UART de la placa también escribe en RX0 y puede interferir).
 *    Alimentación: USB para el ESP32 (o 5V/VIN según placa), GND común.
 *
 * Librerías (Gestor de Librerías de Arduino IDE):
 *   - UniversalTelegramBot (Mike Kazantsev)
 *   - WiFi / WiFiClientSecure (vienen con el core ESP32)
 *
 * Configurar ANTES de cargar:
 *   1. WIFI_SSID / WIFI_PASS
 *   2. BOT_TOKEN (de @BotFather)
 *   3. CHAT_ID (tu ID numérico; usar @userinfobot en Telegram)
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>

// ============================================================
//  CONFIGURACIÓN (CAMBIAR)
// ============================================================
const char* WIFI_SSID = "TU_REDE_WIFI_AQUÍ";
const char* WIFI_PASS = "TU_CONTRASEÑA_AQUÍ";

const char* BOT_TOKEN = "TU_TOKEN_BOT_AQUÍ";
const long  CHAT_ID   = 0;  // Reemplazar por tu ID numérico real (ej. 1234567890)

// ============================================================
//  OBJETOS
// ============================================================
WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

// Buffer para armar líneas recibidas del Mega
String rxLine = "";

// ============================================================
//  TELEGRAM
// ============================================================
bool enviarTelegram(const String& texto) {
  if (CHAT_ID == 0) {
    Serial.println(F("[ESP32] CHAT_ID sin configurar; no se envia."));
    return false;
  }
  bool ok = bot.sendMessage(CHAT_ID, texto, "");
  Serial.print(F("[ESP32] Telegram "));
  Serial.println(ok ? F("ENVIADO OK") : F("ERROR"));
  return ok;
}

// ============================================================
//  PROCESAR MENSAJE DEL MEGA
// ============================================================
void procesarLineaMega(String linea) {
  linea.trim();
  if (linea.length() == 0) return;

  Serial.print(F("[ESP32] Recibido: "));
  Serial.println(linea);

  if (linea == F("MEGA:INICIADO")) {
    enviarTelegram(F("✅ Hidroponia MEGA iniciado."));
    return;
  }

  if (linea.startsWith(F("BOMBA:"))) {
    // Formato esperado: BOMBA:1|riego  o  BOMBA:0|apagada
    bool encendida = linea.startsWith(F("BOMBA:1"));
    int barra = linea.indexOf('|');
    String motivo = (barra >= 0) ? linea.substring(barra + 1) : String("");

    String msg;
    if (encendida) {
      msg = F("🚿 BOMBA ENCENDIDA\n");
      msg += F("Motivo: ") + motivo + F("\n");
      msg += F("⏱️ Ciclo: 50s ON / 5min OFF (config.h)");
    } else {
      msg = F("⏹️ BOMBA APAGADA\n");
      msg += F("Motivo: ") + motivo;
    }
    enviarTelegram(msg);
    return;
  }

  // Cualquier otro mensaje (para depurar)
  enviarTelegram(F("ℹ️ MEGA: ") + linea);
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
  // UART0: GPIO3 = RX (recibe del Mega), GPIO1 = TX
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println(F("=== ESP32: Puente MEGA <-> Telegram ==="));

  // WiFi
  Serial.print(F("Conectando a WiFi: "));
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 40) {
    delay(500);
    Serial.print(F("."));
    intentos++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print(F("WiFi OK. IP: "));
    Serial.println(WiFi.localIP());
    client.setInsecure();  // Prueba rápida; para producción usar certificado raíz
    enviarTelegram(F("🔌 ESP32 conectado. Escuchando al MEGA por GPIO1/GPIO3."));
  } else {
    Serial.println(F("WiFi FALLIDA. Se reintenta en loop."));
  }
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
  // Reintentar WiFi si se cayó
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastWifiTry = 0;
    if (millis() - lastWifiTry > 10000UL) {
      lastWifiTry = millis();
      Serial.println(F("[ESP32] Reintentando WiFi..."));
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }

  // Leer bytes del Mega por UART0 (GPIO3 RX)
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      procesarLineaMega(rxLine);
      rxLine = "";
    } else if (c != '\r') {
      if (rxLine.length() < 200) rxLine += c;  // límite de seguridad
    }
  }

  delay(5);
}
