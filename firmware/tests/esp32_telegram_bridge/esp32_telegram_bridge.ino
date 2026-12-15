/*
 * ESP32 — Puente Arduino MEGA ↔ Telegram (Mensajes a iPhone)
 * ==========================================================
 * Placa: ESP32 Dev Module (ESP32-WROOM-32 o similar; elegir la placa real
 *        en Arduino IDE > Herramientas > Placa).
 *
 * Qué hace:
 *   - Escucha por su UART2 (Serial2: GPIO16 = RX, GPIO17 = TX) los mensajes
 *     que le envía el Arduino MEGA:
 *       "MEGA:INICIADO"
 *       "BOMBA:1|riego"
 *       "BOMBA:0|apagada"
 *   - Al recibir un cambio de bomba, envía un mensaje a Telegram al iPhone.
 *   - UART0 (Serial USB) queda libre solo para depuración/carga.
 *
 * Cableado (Mega D2/D3 <-> ESP32 UART2 GPIO16/GPIO17):
 *   ESP32 GPIO17 (TX2) -> Mega D2 (SoftwareSerial RX)
 *   ESP32 GPIO16 (RX2) <- Mega D3 (SoftwareSerial TX)
 *                         OJO: Mega TX es 5V. Usar divisor 1kΩ + 2kΩ:
 *                         D3 ---[1kΩ]---+--- GPIO16
 *                                       |
 *                                     [2kΩ]
 *                                       |
 *                                      GND
 *   GND Mega <-> GND ESP32 (común)
 *
 * Ventaja: UART2 no está conectado al chip USB; no interfiere al flashear
 * ni al usar el Monitor Serie del ESP32.
 * Alimentación: USB para el ESP32 (o 5V/VIN según placa), GND común.
 *
 * Librerías (Gestor de Librerías de Arduino IDE):
 *   - UniversalTelegramBot (Mike Kazantsev)
 *   - WiFi / WiFiClientSecure (vienen con el core ESP32)
 *
 * Configurar ANTES de cargar:
 *   1. WIFI_SSID / WIFI_PASS
 *   2. BOT_TOKEN (de @BotFather)
 *   3. CHAT_ID (tu ID numérico; usar @userinfobot en Telegram)
 *
 * SI NO CONECTA AL WiFi, revisar en este orden:
 *   - El ESP32 SOLO usa WiFi de 2.4 GHz. Si la red es de 5 GHz (o el router
 *     usa el mismo nombre para 2.4 y 5 GHz con "band steering"), no conecta.
 *     Crear/activar una red 2.4 GHz separada y usar ese nombre.
 *   - Usar seguridad WPA2-PSK. Algunos routers en "WPA3 only" no conectan.
 *   - SSID y clave exactos (sin espacios al final, respetar mayúsculas).
 *   - Router con DHCP activo y sin filtrado MAC.
 *   - Al encender, este sketch imprime un ESCANEO de redes 2.4 GHz.
 *     Si tu red no aparece ahí, el problema es la banda/nombre, no la clave.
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

const unsigned long WIFI_CONNECT_TIMEOUT_MS = 60000UL;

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

// Extrae el valor de un campo "|CLAVE=valor" de la linea recibida del Mega.
String campoUART(const String& linea, const String& clave) {
  String patron = "|";
  patron += clave;
  patron += "=";
  int ini = linea.indexOf(patron);
  if (ini < 0) return "";
  ini += patron.length();
  int fin = linea.indexOf('|', ini);
  return (fin < 0) ? linea.substring(ini) : linea.substring(ini, fin);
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
    // Formato nuevo: BOMBA:1|N=45.2|T=24.5|EC=1250|M=motivo
    // Formato anterior: BOMBA:1|motivo
    bool encendida = linea.startsWith(F("BOMBA:1"));
    String nivel  = campoUART(linea, "N");
    String temp   = campoUART(linea, "T");
    String ec     = campoUART(linea, "EC");
    String motivo = campoUART(linea, "M");

    if (nivel.length() == 0 && motivo.length() == 0) {
      // Compatibilidad con el formato anterior "BOMBA:1|motivo"
      int barra = linea.indexOf('|');
      if (barra >= 0) {
        String resto = linea.substring(barra + 1);
        if (resto.indexOf('=') < 0) motivo = resto;
      }
    }
    if (nivel.length() == 0) nivel = "---";
    if (nivel == "--") nivel = "---";
    if (motivo.length() == 0) motivo = "sin dato";

    String msg;
    msg = F("🧪 HIDROPONIA - Estado de bomba\n");
    msg += F("• Nivel actual: ") + nivel + F(" cm\n");
    msg += F("• BOMBA: ") + (encendida ? F("ENCENDIDA") : F("APAGADA")) + F("\n");
    msg += F("• Razón: ") + motivo + F("\n");
    if (temp.length() > 0 || ec.length() > 0) {
      msg += F("• Temp: ") + (temp.length() > 0 ? temp : String("--")) + F(" C");
      msg += F(" | EC: ") + (ec.length() > 0 ? ec : String("--")) + F(" uS/cm\n");
    }
    msg += F("• Config: 50s ON / 5min OFF (config.h)");
    enviarTelegram(msg);
    return;
  }

  // Cualquier otro mensaje (para depurar)
  enviarTelegram(F("ℹ️ MEGA: ") + linea);
}

// ============================================================
//  WiFi: diagnóstico y conexión
// ============================================================
const char* wifiStatusName(wl_status_t s) {
  switch (s) {
    case WL_IDLE_STATUS:     return "IDLE (iniciando)";
    case WL_NO_SSID_AVAIL:   return "NO_SSID_AVAIL (red no encontrada)";
    case WL_SCAN_COMPLETED:  return "SCAN_COMPLETED";
    case WL_CONNECTED:       return "CONNECTED";
    case WL_CONNECT_FAILED:  return "CONNECT_FAILED (clave/seguridad)";
    case WL_CONNECTION_LOST: return "CONNECTION_LOST";
    case WL_DISCONNECTED:    return "DISCONNECTED (reintentando)";
    default:                 return "DESCONOCIDO";
  }
}

// Escanea y muestra las redes visibles. El ESP32 solo ve redes de 2.4 GHz:
// si la red del usuario no aparece aqui, es de 5 GHz, esta oculta o el
// nombre no coincide exactamente.
void escanearRedes() {
  Serial.println(F("[WiFi] Escaneando redes 2.4 GHz..."));
  int n = WiFi.scanNetworks(false, true);  // incluir ocultas
  if (n <= 0) {
    Serial.println(F("[WiFi] No se encontro ninguna red. Revisar antena/router."));
    return;
  }

  bool encontrada = false;
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) ssid = "(oculta)";
    if (WiFi.SSID(i) == WIFI_SSID) encontrada = true;

    Serial.print(F("  "));
    Serial.print(i + 1);
    Serial.print(F(") "));
    Serial.print(ssid);
    Serial.print(F("  RSSI "));
    Serial.print(WiFi.RSSI(i));
    Serial.print(F(" dBm  canal "));
    Serial.print(WiFi.channel(i));
    Serial.print(F("  "));
    Serial.println(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? F("abierta") : F("con clave"));
  }

  Serial.print(F("[WiFi] Red configurada \""));
  Serial.print(WIFI_SSID);
  Serial.print(F("\": "));
  Serial.println(encontrada ? F("VISIBLE en 2.4 GHz") : F("NO aparece (revisar banda/nombre)"));
}

void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect(false);
  delay(200);

  Serial.print(F("[WiFi] SSID: \""));
  Serial.print(WIFI_SSID);
  Serial.print(F("\" ("));
  Serial.print(strlen(WIFI_SSID));
  Serial.println(F(" caracteres)"));
  Serial.print(F("[WiFi] Clave: "));
  Serial.print(strlen(WIFI_PASS));
  Serial.println(F(" caracteres (no se muestra)"));

  escanearRedes();

  Serial.print(F("[WiFi] Conectando a \""));
  Serial.print(WIFI_SSID);
  Serial.println(F("\"..."));
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long inicio = millis();
  wl_status_t ultimo = WL_IDLE_STATUS;
  while (WiFi.status() != WL_CONNECTED &&
         millis() - inicio < WIFI_CONNECT_TIMEOUT_MS) {
    wl_status_t st = WiFi.status();
    if (st != ultimo) {
      Serial.println();
      Serial.print(F("[WiFi] Estado: "));
      Serial.println(wifiStatusName(st));
      ultimo = st;
    }
    Serial.print('.');
    delay(500);
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(F("[WiFi] CONECTADO"));
    Serial.print(F("  IP: "));
    Serial.println(WiFi.localIP());
    Serial.print(F("  Gateway: "));
    Serial.println(WiFi.gatewayIP());
    Serial.print(F("  Mascara: "));
    Serial.println(WiFi.subnetMask());
    Serial.print(F("  DNS: "));
    Serial.println(WiFi.dnsIP());
    Serial.print(F("  Canal: "));
    Serial.print(WiFi.channel());
    Serial.print(F("  RSSI: "));
    Serial.print(WiFi.RSSI());
    Serial.println(F(" dBm"));
    Serial.print(F("  MAC STA: "));
    Serial.println(WiFi.macAddress());

    client.setInsecure();  // Prueba rápida; para producción usar certificado raíz
    enviarTelegram(F("🔌 ESP32 conectado. Escuchando al MEGA por UART2 (GPIO16/GPIO17)."));
  } else {
    Serial.print(F("[WiFi] FALLO. Estado final: "));
    Serial.println(wifiStatusName(WiFi.status()));
    Serial.println(F("[WiFi] Revisar:"));
    Serial.println(F("  1) Red de 2.4 GHz (el ESP32 no usa 5 GHz)."));
    Serial.println(F("  2) Seguridad WPA2-PSK (WPA3-only puede fallar)."));
    Serial.println(F("  3) SSID y clave exactos, sin espacios extra."));
    Serial.println(F("  4) DHCP activo y sin filtrado MAC en el router."));
    Serial.println(F("  5) Si el escaneo no mostro tu red, es de 5 GHz u oculta."));
  }
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
  // UART0 (Serial): solo depuración por USB / Monitor Serie
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println(F("=== ESP32: Puente MEGA <-> Telegram ==="));

  // UART2: GPIO16 = RX (recibe del Mega), GPIO17 = TX
  Serial2.begin(115200, SERIAL_8N1, 16, 17);
  Serial.println(F("UART2 iniciado: RX=GPIO16, TX=GPIO17 @ 115200"));

  conectarWiFi();
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
  // Reintentar WiFi si se cayó
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastWifiTry = 0;
    static wl_status_t lastStatus = WL_IDLE_STATUS;
    wl_status_t st = WiFi.status();
    if (st != lastStatus) {
      lastStatus = st;
      Serial.print(F("[WiFi] Estado: "));
      Serial.println(wifiStatusName(st));
    }
    if (millis() - lastWifiTry > 15000UL) {
      lastWifiTry = millis();
      Serial.println(F("[WiFi] Reintentando conexion..."));
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }

  // Leer bytes del Mega por UART2 (GPIO16 RX)
  while (Serial2.available() > 0) {
    char c = (char)Serial2.read();
    if (c == '\n') {
      procesarLineaMega(rxLine);
      rxLine = "";
    } else if (c != '\r') {
      if (rxLine.length() < 200) rxLine += c;  // límite de seguridad
    }
  }

  delay(5);
}
