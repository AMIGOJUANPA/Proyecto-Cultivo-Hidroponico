/*
 * Test: Arduino MEGA ↔ ESP32 (UART Hardware) ↔ Telegram
 * ==========================================================
 * Qué hace:
   - Arduino MEGA usa UART1 hardware (pines 15/16) para comunicarse con ESP32.
   - Cada vez que el estado de la bomba cambia (según niveles:
     <40cm: OFF | 40-47cm: riego posible | >=48cm: vaciado emergente),
     el Arduino envía un señal al ESP32.
   - El ESP32, que tiene su propio firmware con WiFi y Telegram,
     envía un mensaje a tu iPhone cada vez que cambia el estado.
 *   - Sirve para probar que las alarms del hidroponia llegan al celular.
 *
 * Cableado ESP32 ↔ Arduino MEGA (UART1 hardware):
 *   ESP32 GPIO1 (TX)  → Mega pin 16 (RX1 / Serial1 RX)
 *   ESP32 GPIO3 (RX)  ← Mega pin 15 (TX1 / Serial1 TX)
 *   GND               → GND (común esencial)
 *
 * Ventaja: Comunicación UART hardware estable, sin SoftwareSerial.
 * Desventaja: Requiere usar los pines 15/16 del Mega y GPIO1/GPIO3 del ESP32.
 *
 * Librerías:
 *   - Ninguna extraña necesaria para el MEGA (Serial1 viene por defecto).
 *   - El ESP32 necesita: WiFi, UniversalTelegramBot (instalado en el firmware del ESP32).
 *
 * Configurar ANTES de cargar al Arduino MEGA:
   1. Verificar que el cableado sea: ESP32 GPIO1→Mega16, ESP32 GPIO3→Mega15, GND→GND.
   2. Tener el firmware del ESP32 cargado con WiFi y Telegram (puedes usar el test_telegram_esp32.ino compilado para ESP32 o tu propio sketch).
   2. El sketch del MEGA solo envía señales; el ESP32 hace el envío real a Telegram.
 *
 * Flujo de operación:
   1. Cargar este sketch al Arduino MEGA.
   2. Cargar el firmware Telegram al ESP32.
   3. Encender ambos dispositivos.
   4. El MEGA enviará señal de "bomba cambio" cada vez que el nivel cruce umbrales.
   5. El ESP32 recibirá y enviará mensaje a tu iPhone.
   6. En el iPhone recibirás mensajes como:
      "🟢 Nivel: 35 cm - Suficiente agua. BOMBA OFF"
      o
      "🔴 Nivel ALTO: 49 cm - Vaciado emergente. BOMBA ON forzado"
 */

// ============================================================
//  INCLUDES Y CONFIGURACIÓN GENERAL
// ============================================================

// --- Pines y UART para comunicación MEGA ↔ ESP32 ---
// Usamos Serial1 del Arduino MEGA (pines 15 y 16)
#define ESP32_TX_PIN    1   // GPIO1 del ESP32, conectar al pin 16 (RX1) del Mega
#define ESP32_RX_PIN    3   // GPIO3 del ESP32, conectar al pin 15 (TX1) del Mega

// Velocidad de baudios para la UART (ambos dispositivos deben ser iguales)
const long UART_BAUD_RATE = 115200;

// ============================================================
//  UMbrales DE NIVEL (Igual que config.h actual)
// ============================================================

// Tiempos (copiados de config.h para consistencia)
const unsigned long LEVEL_INTERVAL_MS      = 2000;
const unsigned long TEMP_INTERVAL_MS       = 2000;
const unsigned long EC_INTERVAL_MS         = 10000;
const unsigned long LCD_INTERVAL_MS        = 500;
const unsigned long FLOAT_DEBOUNCE_MS      = 100;
const unsigned long SAFETY_RELEASE_MS      = 500;
const unsigned long PUMP_MIN_OFF_MS        = 1000;
const unsigned long PUMP_MAX_ON_MS         = 30UL * 60UL * 1000UL;
const unsigned long IRRIGATION_ON_MS       = 50000;                 // 50 s por ciclo
const unsigned long IRRIGATION_OFF_MS      = 10UL * 60UL * 500UL;  // 5 min entre riegos
const unsigned long STARTUP_GRACE_MS       = 3000;
const unsigned long LOW_LEVEL_CONFIRM_MS   = 2000;
const unsigned long FLOW_GRACE_MS          = 10000;
const unsigned long EC_WARMUP_MS           = 1000;

// Niveles (Igual que config.h: 40/47/48/45)
const float LEVEL_LOW_CM        = 40.0;  // menor a 40: bomba OFF (suficiente agua)
const float LEVEL_HIGH_CM       = 47.0;  // maximo normal del reservorio
const float LEVEL_EMERGENCY_CM  = 48.0;  // vaciado de emergencia: 47 cm o mas
const float LEVEL_DRAIN_TO_CM   = 45.0;  // objetivo del vaciado automatico (47 -> 45)

// ============================================================
//  ESTADOS INTERNOS DEL SISTEMA (Simulados para esta prueba)
// ============================================================

// Estado actual de nivel y bomba.
// En un escenario real, el Arduino recibiría estos valores de los sensores
// o del firmware hidroponia_mega.para este test, simulamos una secuencia.
float nivelActualCm = 45.0;  // Nivel inicial (en rango de prueba)
bool bombaEstadoActual = false;  // false = apagada, true = encendida
String ultimoMensajeEnviado = "";

// Contador para simular cambios de nivel con el tiempo
unsigned long ultimoCambioNivelMs = 0;
const unsigned long INTERVALO_SIMULACION = 10000;  // Cada 10 s cambiamos el nivel simulado

// ============================================================
//  CONFIGURACIÓN DEARDUINO MAIN (SETUP)
// ============================================================

void setup() {
  // Iniciar Puerto Serie principal del Mega (para depuración PC via USB)
  Serial.begin(9600);
  delay(2000);  // Esperar apertura Monitor Serie

  Serial.println(F("=== TEST: MEGA ↔ ESP32 UART ↔ Telegram ==="));
  Serial.println(F("Iniciando comunicacion UART1 entre MEGA y ESP32..."));

  // Iniciar UART1 del Arduino MEGA en los pines 15/16
  // RX1 (pin 16) recibe del ESP32 TX (GPIO1)
  // TX1 (pin 15) envía al ESP32 RX (GPIO3)
  Serial1.begin(UART_BAUD_RATE);

  Serial.println(F("Serial1 iniciado a ") + String(UART_BAUD_RATE) + F(" baud"));
  Serial.println(F("---"));
  Serial.println(F("Cableado esperado:"));
  Serial.println(F("  ESP32 GPIO1 (TX) → Mega pin 16 (RX1)"));
  Serial.println(F("  ESP32 GPIO3 (RX) ← Mega pin 15 (TX1)"));
  Serial.println(F("  GND → GND"));
  Serial.println(F("---"));
  Serial.println(F("Sistema listo. El MEGA simula cambios de nivel cada 10s."));
  Serial.println(F("Abrir Monitor Serie a 9600 baud para ver logs."));
  Serial.println(F(""));
}

// ============================================================
//  LOOP: Ejecución continua
// ============================================================

void loop() {
  // ---- 1. Leer datos del ESP32 por UART1 (si hay algo) ----
  // El ESP32 podría enviarnos respuestas o estados confirmados
  if (Serial1.available() > 0) {
    char c = Serial1.read();
    Serial.write(c);  // Mostrar en Monitor Serie para depuración
    // Aquí podríamosparsear comandos entrantes del ESP32 si fuera necesario
  }

  // ---- 2. Simular lectura de nivel cada intervalo ----
  unsigned long now = millis();
  if (now - ultimoCambioNivelMs >= INTERVALO_SIMULACION) {
    ultimoCambioNivelMs = now;

    // --- Simular cambio de nivel ---
    // Bajamos el nivel gradualmente para probar todos los estados
    nivelActualCm -= 0.5;  // Bajar 0.5 cm por iteración

    // Cuando llegamos abajo, reiniciamos en 47 cm (simulando que se rellena el reservorio)
    if (nivelActualCm < 30.0) {
      nivelActualCm = 47.0;
      Serial.println(F("Nivel simulado reiniciado a 47 cm (llenado)."));
    }

    // --- Aplicar lógica deumbrales (igual que config.h / firmware principal) ---
    // Determinar nuevo estado de bomba basado en el nivel actual
    bool nuevaBombaEstado = false;
    String motivoBomba;

    if (nivelActualCm < 40.0) {
      // Nivel bajo: sistema considera que "tiene suficiente agua", bomba OFF
      nuevaBombaEstado = false;
      motivoBomba = F("Suficiente agua (") + String((int)nivelActualCm) + F(" cm < 40)");
    } else if (nivelActualCm >= 48.0) {
      // Emergencia: nivel alto, vaciado forzado hasta 45 cm
      nuevaBombaEstado = true;
      motivoBomba = F("Nivel ALTO (") + String((int)nivelActualCm) + F(" cm >= 48) - Vaciado emergente");
    } else if (nivelActualCm >= 47.0) {
      // Entre 47-48 cm: máximo normal, bomba OFF (no se necesita riego)
      nuevaBombaEstado = false;
      motivoBomba = F("Maximo normal (") + String((int)nivelActualCm) + F(" cm >= 47) - No bombeo");
    } else {
      // Entre 40-47 cm: rango de riego. La bomba puede encenderse.
      // Para este test, alternamos el estado cada iteración para ver mensajes variados.
      static bool toggle = false;
      toggle = !toggle;
      nuevaBombaEstado = toggle;
      if (nuevaBombaEstado) {
        motivoBomba = F("Riego (") + String((int)nivelActualCm) + F(" cm 40-47) - BOMBA ON - 50s ciclo");
      } else {
        motivoBomba = F("Riego (") + String((int)nivelActualCm) + F(" cm 40-47) - BOMBA OFF - Pausa 5min");
      }
    }

    // --- Verificar si cambió el estado de la bomba ---
    if (nuevaBombaEstado != bombaEstadoActual) {
      bombaEstadoActual = nuevaBombaEstado;

      // --- CONSTRUIR Y ENVIAR MENSAJE AL ESP32 ---
      // El formato que se enviará a Telegram será creado aquí.
      // El ESP32 recibirá este dato y lo enviará a su vez a tu iPhone.

      String mensajeParaTelegram;
      mensajeParaTelegram += F("🧪 TEST HIDROPONIA - Estado de bomba\n");
      mensajeParaTelegram += F("• Nivel actual: ") + String((int)nivelActualCm, 1) + F(" cm\n");
      mensajeParaTelegram += F("• BOMMA: ") + (bombaEstadoActual ? F("ENCENDIDA") : F("APAGADA")) + F("\n");
      mensajeParaTelegram += F("• Razón: ") + motivoBomba + F("\n");
      mensajeParaTelegram += F("• Config: 50s ON / 5min OFF (config.h)");

      // --- ENVIAR POR UART AL ESP32 ---
      // Le mandamos la señal al ESP32. El ESP32 está escuchando en su UART.
      // Formato simple: "BOMBA:ENCENDIDO" o "BOMBA:APAGADO" + motivo.
      String señalUART = F("BOMMA:") + (bombaEstadoActual ? F("ENCENDIDO") : F("APAGADO")) + F("|") + motivoBomba;

      // Enviar por Serial1 (UART1 del Mega hacia ESP32)
      Serial1.println(señalUART);

      // También mostramos en el Monitor Serie del Mega para depuración
      Serial.println(F("---"));
      Serial.print(F("Señal enviada a ESP32 UART1: ")); Serial.println(señalUART);
      Serial.print(F("Nivel actual: ")); Serial.print(nivelActualCm, 1);
      Serial.print(F(" cm | Bomba: ")); Serial.print(bombaEstadoActual ? F("ON") : F("OFF"));
      Serial.println(F(" (cambio detectado - señal enviada al ESP32)"));
      Serial.println(F("---"));
    }
  }

  // ---- 3. Leer del Serial hardware principal (PC) si alguien escribe en el MonitorSerie ----
  // Esto es solo para depuración, no afecta la comunicación con ESP32.
  if (Serial.available() > 0) {
    char in = (char)Serial.read();
    // Podríamos interpretar comandos aquí si es necesario,
    // pero por ahora los ignoramos o los reenviamos a Serial1 si se desea.
    // Serial1.write(in);  // Descomentar si quieres reenviar comandos del PC al ESP32
  }

  // Pequeña pausa para estabilidad del loop
  delay(10);
}

// ============================================================
//  FUNCIONES AUXILIARES
// ============================================================

// Retorna el nivel actual simulado
float getNivelActual() {
  return nivelActualCm;
}

// Retorna el estado actual de la bomba
bool getBombaEstado() {
  return bombaEstadoActual;
}

// Formatea un mensaje bonito para Telegram (lo usa el ESP32 después de recibir por UART)
String formatoMensajeTelegram(String nivel, String bombaEstado, String motivo) {
  String msg;
  msg += F("🧪 TEST HIDROPONIA\n");
  msg += F("• Nivel: ") + nivel + F(" cm\n");
  msg += F("• BOMBA: ") + bombaEstado + F("\n");
  msg += F("• Razón: ") + motivo + F("\n");
  msg += F("• Config del sistema: 50s bombeo / 5min pausa");
  return msg;
}