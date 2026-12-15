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
 *   - Si tu router emite 2.4 y 5 GHz con el MISMO nombre (SSID), este sketch
 *     escaneará y se conectará automáticamente a la de 2.4 GHz (canal ≤ 14).
 *   - Si el router tiene NOMBRES DISTINTOS para 2.4 y 5 GHz, pon el nombre de
 *     la red de 2.4 GHz en WIFI_SSID.
 *   - Usar seguridad WPA2-PSK. Algunos routers en "WPA3 only" no conectan.
 *   - SSID y clave exactos (sin espacios al final, respetar mayúsculas).
 *   - Router con DHCP activo y sin filtrado MAC.
 *   - Al encender, este sketch imprime un ESCANEO de redes; fijate en el
 *     canal que aparece: ≤ 14 = 2.4 GHz, > 14 = 5 GHz.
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

// Variables para guardar el canal 2.4 GHz encontrado durante el escaneo
int canal24Seleccionado = -1;  // Canal válido ≤ 14, o -1 si no hay 2.4 GHz
int rssi24Mejor = -1000;       // Mejor señal recibida de las redes 2.4 GHz

// ============================================================
//  TELEGRAM
// ============================================================
bool enviarTelegram(const String& texto) {
  if (CHAT_ID == 0) {
    Serial.println("[ESP32] CHAT_ID sin configurar; no se envia.");
    return false;
  }
  bool ok = bot.sendMessage(String(CHAT_ID), texto, "");
  Serial.print("[ESP32] Telegram ");
  Serial.println(ok ? "ENVIADO OK" : "ERROR");
  return ok;
}

// ============================================================
//  PROCESAR MENSAJE DEL MEGA
// ============================================================
void procesarLineaMega(String linea) {
  linea.trim();
  if (linea.length() == 0) return;

  Serial.print("[ESP32] Recibido: ");
  Serial.println(linea);

  if (linea == "MEGA:INICIADO") {
    enviarTelegram(" Hidroponia MEGA iniciado.");
    return;
  }

  if (linea.startsWith("BOMBA:")) {
    // Formato nuevo: BOMBA:1|N=45.2|T=24.5|EC=1250|M=motivo
    // Formato anterior: BOMBA:1|motivo
    bool encendida = linea.startsWith("BOMBA:1");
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
    msg = "HIDROPONIA - Estado de bomba\n";
    msg += "Nivel actual: " + nivel + " cm\n";
    msg += String("BOMBA: ") + (encendida ? "ENCENDIDA" : "APAGADA") + "\n";
    msg += "Razon: " + motivo + "\n";
    if (temp.length() > 0 || ec.length() > 0) {
      msg += "Temp: " + (temp.length() > 0 ? temp : "--") + " C";
      msg += " | EC: " + (ec.length() > 0 ? ec : "--") + " uS/cm\n";
    }
    msg += "Config: 50s ON / 5min OFF (config.h)";
    enviarTelegram(msg);
    return;
  }

  // Cualquier otro mensaje (para depurar)
  enviarTelegram("[ESP32] MEGA: " + linea);
}

// Helper: extrae un campo "|CLAVE=valor" de una línea UART.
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
//  WiFi: escaneo y conexión FORZADA a 2.4 GHz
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

// Escanea redes y busca la configurada (WIFI_SSID) preferentemente en 2.4 GHz.
// Si la encuentra en 2.4 (canal ≤ 14), guarda el canal y la RSSI para conectar después.
// Si solo hay 5 GHz, avisa pero no conecta forzadamente (deja que intente normal).
void escanearRedesPrioridad24() {
  Serial.println("[WiFi] Escaneando redes para priorizar 2.4 GHz...");
  int n = WiFi.scanNetworks(false, true);  // incluir ocultas
  if (n <= 0) {
    Serial.println("[WiFi] No se encontro ninguna red. Revisar antena/router.");
    canal24Seleccionado = -1;
    rssi24Mejor = -1000;
    return;
  }

  canal24Seleccionado = -1;
  rssi24Mejor = -1000;

  // Recorremos todos los resultados
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid == WIFI_SSID) {
      int canal = WiFi.channel(i);
      int rssi = WiFi.RSSI(i);
      bool es24 = (canal <= 14);
      Serial.print("  Found SSID=");
      Serial.print(ssid);
      Serial.print(" canal=");
      Serial.print(canal);
      Serial.print(" RSSI=");
      Serial.print(rssi);
      Serial.print(" es24=");
      Serial.println(es24);

      // Si es 2.4 GHz y tiene mejor señal que la actual, guardarla
      if (es24 && rssi > rssi24Mejor) {
        rssi24Mejor = rssi;
        canal24Seleccionado = canal;
      }
    }
  }

  // Mostrar resultado
  if (canal24Seleccionado >= 0) {
    Serial.print("[WiFi] Red 2.4 GHz seleccionada: canal ");
    Serial.print(canal24Seleccionado);
    Serial.print(" RSSI ");
    Serial.print(rssi24Mejor);
    Serial.println(" dBm");
  } else {
    Serial.println("[WiFi] No hay red 2.4 GHz visible con este SSID. Solo 5 GHz disponible.");
    Serial.println("[WiFi] El sketch intentará conectar normalmente; puede conectar a 5 GHz o fallar.");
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
  Serial.println("=== ESP32: Puente MEGA <-> Telegram ===");

  // UART2: GPIO16 = RX (recibe del Mega), GPIO17 = TX
  Serial2.begin(115200, SERIAL_8N1, 16, 17);
  Serial.println("UART2 iniciado: RX=GPIO16, TX=GPIO17 @ 115200");

  // Paso 1: Escaneo para elegir 2.4 GHz si está disponible
  escanearRedesPrioridad24();

  // Paso 2: Conexión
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
      Serial.print("[WiFi] Estado: ");
      Serial.println(wifiStatusName(st));
    }
    if (millis() - lastWifiTry > 15000UL) {
      lastWifiTry = millis();
      Serial.println("[WiFi] Reintentando conexion...");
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

// ============================================================
//  CONEXIÓN WiFi
// ============================================================
void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect(false);
  delay(200);

  Serial.print("[WiFi] SSID configurado: \"");
  Serial.print(WIFI_SSID);
  Serial.print("\" (");
  Serial.print(strlen(WIFI_SSID));
  Serial.println(" caracteres)");

  // Si tenemos un canal 2.4 GHz elegido, intentamos conectar con él forzadamente.
  // Si no (canal24Seleccionado == -1), conectamos normalmente y dejamos que el
  // WiFi elija (puede ser 5 GHz).
  if (canal24Seleccionado >= 0) {
    Serial.print("[WiFi] Conectando a 2.4 GHz con canal forzado ");
    Serial.println(canal24Seleccionado);
    WiFi.begin(WIFI_SSID, WIFI_PASS, canal24Seleccionado);
  } else {
    Serial.println("[WiFi] Sin canal 2.4 GHz definido; conectando automáticamente.");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }

  unsigned long inicio = millis();
  wl_status_t ultimo = WL_IDLE_STATUS;
  while (WiFi.status() != WL_CONNECTED &&
         millis() - inicio < 60000UL) {
    wl_status_t st = WiFi.status();
    if (st != ultimo) {
      Serial.println();
      Serial.print("[WiFi] Estado: ");
      Serial.println(wifiStatusName(st));
      ultimo = st;
    }
    Serial.print('.');
    delay(500);
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[WiFi] CONECTADO");
    Serial.print("  IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("  Gateway: ");
    Serial.println(WiFi.gatewayIP());
    Serial.print("  Mascara: ");
    Serial.println(WiFi.subnetMask());
    Serial.print("  DNS: ");
    Serial.println(WiFi.dnsIP());
    Serial.print("  Canal: ");
    Serial.print(WiFi.channel());
    Serial.print("  RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    // Confirmar si efectivamente es 2.4 GHz
    if (WiFi.channel() <= 14) {
      Serial.println("[WiFi] Confirmado: RED 2.4 GHz activa");
    } else {
      Serial.println("[WiFi] ADVERTENCIA: Conectado a 5 GHz.");
    }
    Serial.print("  MAC STA: ");
    Serial.println(WiFi.macAddress());

    client.setInsecure();
    enviarTelegram(" ESP32 conectado. Escuchando al MEGA por UART2 (GPIO16/GPIO17).");
  } else {
    Serial.print("[WiFi] FALLO. Estado final: ");
    Serial.println(wifiStatusName(WiFi.status()));
    Serial.println("[WiFi] Revisar:");
    Serial.println("  1) Si router tiene 2.4 y 5 con MISMO nombre, este sketch elegira la 2.4 automáticamente.");
    Serial.println("  2) Si el problema persiste, ingresar al router y crear una red 2.4 GHz con nombre distinto (ej. Casa_2.4).");
    Serial.println("  3) Seguridad WPA2-PSK (WPA3-only puede fallar).");
    Serial.println("  4) SSID y clave exactos, sin espacios extra.");
    Serial.println("  5) DHCP activo y sin filtrado MAC en el router.");
  }
}

// ============================================================
//  SETUP
// ============================================================
// (Setup code moved to top; see setup() above)

// ============================================================
//  LOOP
// ============================================================
// (Loop code moved to top; see loop() above)
