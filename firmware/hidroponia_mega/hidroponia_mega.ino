/*
 * Sistema hidropónico de recirculación — Arduino MEGA 2560
 * ---------------------------------------------------------
 * Bomba 12 V DC con módulo de relé JQC-3FF-S-Z.
 * HC-SR04 para nivel, DS18B20 para temperatura, TDS Meter V1.0 para EC.
 * LCD I2C 16x2.
 *
 * SEGURIDAD:
 * - Sin flotadores independientes, este firmware es un prototipo.
 * - El lazo de seguridad recomendado es un relé de seguridad cableado
 *   en serie con la bomba y controlado por los flotadores NC.
 * - El relé principal debe quedar OFF durante el reset y ante falla.
 *
 * Librerías necesarias:
 *   LiquidCrystal_I2C, OneWire, DallasTemperature
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <EEPROM.h>
#include <avr/wdt.h>
#include <avr/io.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <SoftwareSerial.h>

#include "config.h"

// ============================================================
//  COMUNICACIÓN CON ESP32 (RX/TX)
// ============================================================
// SoftwareSerial en D2 (RX) y D3 (TX) del Mega para hablar con el ESP32.
// D2 (Mega) <- TX2 del ESP32 (GPIO17)
// D3 (Mega) -> RX2 del ESP32 (GPIO16)  [recomendado divisor 1kΩ+2kΩ a 3.3V]
// GND común entre ambos.
#define PIN_ESP32_RX 2
#define PIN_ESP32_TX 3
SoftwareSerial esp32Serial(PIN_ESP32_RX, PIN_ESP32_TX);

// ============================================================
//  OBJETOS
// ============================================================
LiquidCrystal_I2C* lcd = nullptr;
bool lcdReady = false;
uint8_t lcdAddr = 0;
unsigned long lastLcdInitTry = 0;
unsigned long lastLcdCheck = 0;
OneWire oneWire(PIN_DS18B20);
DallasTemperature sensors(&oneWire);

// ============================================================
//  CALIBRACIÓN
// ============================================================
struct Calibration {
  uint32_t magic;
  uint16_t version;
  float ecSlope;
  float ecOffset;
  float sensorHeightCm;
  float levelLowCm;
  float levelHighCm;
  uint16_t crc;
};

Calibration calib;

// ============================================================
//  FALLAS
// ============================================================
enum Fault {
  FAULT_LOW_LEVEL    = 1 << 0,
  FAULT_HIGH_LEVEL   = 1 << 1,
  FAULT_LEVEL_SENSOR = 1 << 2,
  FAULT_MAX_RUN      = 1 << 3,
  FAULT_NO_FLOW      = 1 << 4,
  FAULT_WATCHDOG     = 1 << 5
};

uint16_t faultFlags = 0;

// ============================================================
//  ESTADO
// ============================================================
enum State { ST_INIT, ST_IDLE, ST_IRRIGATING, ST_FAULT, ST_SAFETY };
State state = ST_INIT;

bool pumpRunning = false;
bool firstCycleDone = false;
bool levelValid = false;
bool levelReady = false;
bool lowLevelActive = false;
bool highLevelActive = false;
bool warnTemp = false;
bool warnEC = false;
bool warnLevel = false;
bool safetyActive = false;
bool safetyReleasePending = false;

float lastLevelCm = 0.0;
float lastLevelBeforePause = 0.0;  // guardado antes de cada pausa de 10 min
float lastTempC = 25.0;
float lastEC = 0.0;
float lastTDS = 0.0;

uint8_t levelFailCount = 0;

unsigned long pumpStart = 0;
unsigned long pumpStop = 0;
unsigned long bootTime = 0;
unsigned long lastLevelRead = 0;
unsigned long lastTempRequest = 0;
unsigned long lastECRead = 0;
unsigned long lastLCD = 0;
unsigned long lastStatus = 0;
unsigned long safetyReleaseSince = 0;
unsigned long lowLevelSince = 0;

bool lowLevelCandidate = false;
bool draining = false;   // vaciado automatico por nivel alto (48 -> 45 cm)
uint8_t blockReason = 0;  // 0 = ninguno, 1 = temp alta, 2 = EC alta

// Buffer para lineas recibidas del ESP32 (SoftwareSerial D2/D3)
char rxEsp32Buf[96];
uint8_t rxEsp32Len = 0;

// ============================================================
//  ENTRADAS CON DEBOUNCE
// ============================================================
class DebouncedInput {
public:
  DebouncedInput(uint8_t p, bool activeHigh)
    : pin(p), activeHigh(activeHigh), lastRaw(false), stable(false), lastChange(0) {}

  void begin() {
    // Activo en bajo: pull-up interno (contacto a GND).
    // Activo en alto: requiere pull-down externo; no usar el pull-up.
    pinMode(pin, activeHigh ? INPUT : INPUT_PULLUP);
    lastRaw = digitalRead(pin);
    stable = lastRaw;
    lastChange = millis();
  }

  bool update() {
    bool raw = digitalRead(pin);
    if (raw != lastRaw) {
      lastRaw = raw;
      lastChange = millis();
    }
    if (millis() - lastChange >= FLOAT_DEBOUNCE_MS) {
      stable = raw;
    }
    return activeHigh ? (stable == HIGH) : (stable == LOW);
  }

private:
  uint8_t pin;
  bool activeHigh;
  bool lastRaw;
  bool stable;
  unsigned long lastChange;
};

DebouncedInput floatLow(PIN_FLOAT_LOW, FLOAT_FAULT_ACTIVE_HIGH);
DebouncedInput floatHigh(PIN_FLOAT_HIGH, FLOAT_FAULT_ACTIVE_HIGH);

// ============================================================
//  PROTOTIPOS
// ============================================================
void initPins();
void loadCalibration();
void saveCalibration();
void resetCalibrationDefaults();
bool calibrationPlausible();
uint16_t crc16(const uint8_t* data, size_t len);

float readDistanceCm();
float readLevelCm();
void updateTemperature();
float readECRawVoltage();
float convertEC(float voltage, float tempC);

void pumpOn(const char* motivo = nullptr);
void pumpOff(const char* motivo = nullptr);
void enviarSenalBombaEsp32(bool encendida, const char* motivo);
const char* motivoBombaActual(bool encendida);
void escucharEsp32();
void failSafe();
void latchFault(uint16_t code);
void clearFaults();
bool faultConditionStillPresent();
void updateSafetySwitch();
bool safetySwitchEngaged();
void updateControl();

void updateLCD();
void lcdLine(uint8_t row, const char* text);
uint8_t lcdFindAddress();
bool lcdPing(uint8_t addr);
bool lcdInitAt(uint8_t addr);
void lcdService();
void lcdHardInitFast();
const char* faultText();
const char* faultTextFor(uint16_t flags);
const char* stateText();
void updateAlarm();
void updateSerial();
void printStatus();
void printBrief();
void printHelp();
void scanI2C();

uint8_t relayOffLevel();
uint8_t relayOnLevel();

// ============================================================
//  LCD I2C: deteccion, init y recuperacion
// ============================================================
uint8_t lcdFindAddress() {
  const uint8_t candidatos[] = {0x27, 0x3F};
  // El backpack PCF8574 tarda unos ms en responder despues del encendido.
  // Reintentar evita el falso "no detectado" que dejaba la LCD en blanco.
  for (uint8_t intento = 0; intento < 3; intento++) {
    wdt_reset();
    for (uint8_t i = 0; i < sizeof(candidatos); i++) {
      Wire.beginTransmission(candidatos[i]);
      if (Wire.endTransmission() == 0) return candidatos[i];
    }
    delay(100);
  }
  return 0;
}

bool lcdPing(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

bool lcdInitAt(uint8_t addr) {
  wdt_reset();
  if (lcd != nullptr) {
    delete lcd;
    lcd = nullptr;
  }
  // Igual que la prueba 01 que funciona: objeto en heap con new,
  // en lugar de asignar sobre una instancia global.
  lcd = new LiquidCrystal_I2C(addr, LCD_COLS, LCD_ROWS);
  if (lcd == nullptr) return false;

  lcd->init();        // incluye la secuencia de arranque del HD44780 (~1 s)
  wdt_reset();
  lcd->backlight();
  lcd->display();
  lcd->clear();

  // Autoprueba del backpack: si el I2C realmente llega al PCF8574, el
  // backlight parpadea 2 veces. Asi se distingue "el backpack no recibe
  // datos" (no parpadea) de "recibe pero no se ve el texto" (contraste).
  lcd->noBacklight();
  delay(180);
  lcd->backlight();
  delay(180);
  lcd->noBacklight();
  delay(180);
  lcd->backlight();
  lcd->clear();
  wdt_reset();
  Serial.println(F("LCD: autoprueba de backlight (2 parpadeos)"));

  if (!lcdPing(addr)) {
    // No bloquear el dibujado por un ACK dudoso: se intenta igual.
    Serial.println(F("LCD: init sin ACK, se dibuja igual"));
  }
  return true;
}

void lcdService() {
  wdt_reset();
  // Si ya esta lista, no se toca: se dibuja en cada refresco. No se hace
  // ping ni reinit periodicamente para no borrar la pantalla por un ACK
  // dudoso (era la causa de que quedara en blanco a ratos).
  if (lcdReady) return;

  if (millis() - lastLcdInitTry < 2000) return;
  lastLcdInitTry = millis();

  uint8_t addr = lcdFindAddress();
  if (addr == 0) return;

  if (lcdInitAt(addr)) {
    lcdAddr = addr;
    lcdReady = true;
    Serial.print(F("LCD recuperado en 0x"));
    if (addr < 16) Serial.print('0');
    Serial.println(addr, HEX);
  }
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
  wdt_disable();

  uint8_t mcusr = MCUSR;
  MCUSR = 0;
  bool wdtResetFlag = (mcusr & _BV(WDRF)) != 0;

  // Protección durante el arranque: si el bus I2C o 1-Wire se cuelga,
  // el Mega se reinicia en lugar de quedar bloqueado. Al final de setup()
  // se pasa al watchdog de 2 s.
  wdt_enable(WDTO_8S);
  wdt_reset();

  Serial.begin(SERIAL_BAUD);
  Serial.setTimeout(1000);
  delay(50);

  // Iniciar SoftwareSerial hacia el ESP32 (D2/D3, 115200 baud)
  esp32Serial.begin(115200);
  esp32Serial.println(F("MEGA:INICIADO"));
  Serial.println(F("ESP32: SoftwareSerial D2(RX)/D3(TX) @ 115200"));

  Serial.println();
  Serial.println(F("=== HIDROPONIA MEGA ==="));
  Serial.print(F("Serial "));
  Serial.print(SERIAL_BAUD);
  Serial.print(F(" baudios | mapa de pines "));
  Serial.println(PIN_MAP);

  Wire.begin();

  // El backpack necesita tiempo tras el encendido; sin esta espera la
  // deteccion fallaba y la LCD quedaba en blanco.
  Serial.println(F("Paso LCD: buscando backpack..."));
  delay(500);
  lcdAddr = lcdFindAddress();
  if (lcdAddr == 0) {
    Serial.println(F("LCD no detectado en 0x27 ni 0x3F; se reintenta en el loop"));
  } else {
    Serial.print(F("LCD en 0x"));
    if (lcdAddr < 16) Serial.print('0');
    Serial.println(lcdAddr, HEX);
    lcdReady = lcdInitAt(lcdAddr);

    if (lcdReady) {
      // Pantalla de verificacion, igual que la prueba 01 que funciona.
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
#if LCD_ROWS >= 4
      lcd->setCursor(0, 2);
      lcd->print(F("D20=SDA  D21=SCL"));
      lcd->setCursor(0, 3);
      lcd->print(F("Hidroponia MEGA"));
#endif
      Serial.println(F("LCD: pantalla de prueba dibujada"));
      delay(1500);
      wdt_reset();
      lcd->clear();
    } else {
      Serial.println(F("LCD no responde tras init(); se reintenta en el loop"));
    }
  }

  initPins();
  Serial.println(F("Paso pines: OK"));
  safetyActive = safetySwitchEngaged();
  Serial.print(F("Switch seguridad (D"));
  Serial.print(PIN_SAFETY);
  Serial.print(F("): "));
  Serial.println(safetyActive ? F("ACTIVADO (bomba OFF)") : F("libre"));
  wdt_reset();

  sensors.begin();
  sensors.setResolution(12);      // 12 bits = 0,0625 C, igual que la prueba 03
  // Lectura bloqueante (comportamiento por defecto): requestTemperatures()
  // espera la conversion. Asi se obtiene el mismo valor exacto que la prueba 03.
  sensors.setWaitForConversion(true);
  Serial.print(F("DS18B20: "));
  Serial.print(sensors.getDeviceCount());
  Serial.println(F(" dispositivo(s) en el bus"));
  wdt_reset();

#if EC_USE_2V56
  analogReference(INTERNAL2V56);
#endif
  analogRead(PIN_EC);   // descartar primera lectura
  delay(10);
  wdt_reset();

  loadCalibration();
  wdt_reset();

  // Lectura inicial de nivel: permite que el ciclo de riego arranque de
  // inmediato (bomba ON durante IRRIGATION_ON_MS) sin esperar los 2 s del
  // primer muestreo del loop.
  {
    float lvl0 = readLevelCm();
    levelReady = true;
    if (lvl0 >= 0.0) {
      lastLevelCm = lvl0;
      levelValid = true;
    } else {
      levelValid = false;
    }
  }
  wdt_reset();

  pumpOff();
  pumpStop = millis() - PUMP_MIN_OFF_MS;
  bootTime = millis();

  if (USE_FLOATS) {
    floatLow.begin();
    floatHigh.begin();
  }

  if (wdtResetFlag) {
    faultFlags |= FAULT_WATCHDOG;
  }

  if (lcdReady) {
    lcd->clear();
    lcd->setCursor(0, 0);
    lcd->print(F("Hidroponia MEGA"));
    lcd->setCursor(0, 1);
    lcd->print(F("Iniciando..."));

#if LCD_ROWS >= 4
    lcd->setCursor(0, 2);
    lcd->print(F("Mapa pines "));
    lcd->print((int)PIN_MAP);
    lcd->setCursor(0, 3);
    lcd->print(USE_FLOATS ? F("Flotadores OK") : F("SIN FLOTADORES"));
#endif

    delay(1500);
    wdt_reset();
    lcd->clear();

    // Dibujar la pantalla principal de inmediato, sin esperar los 500 ms
    // del loop ni la primera lectura del HC-SR04.
    updateLCD();
    Serial.println(F("LCD: pantalla principal dibujada"));
  } else {
    Serial.println(F("LCD: sin pantalla; se reintenta cada 2 s"));
  }

  wdt_enable(WDTO_2S);
  wdt_reset();
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
  wdt_reset();

  // El switch de seguridad se revisa primero: si esta activo, la bomba
  // se apaga de inmediato y no se riega.
  updateSafetySwitch();

  // Flotadores
  if (USE_FLOATS) {
    lowLevelActive = floatLow.update();
    highLevelActive = floatHigh.update();
  }

  // Nivel ultrasónico
  if (millis() - lastLevelRead >= LEVEL_INTERVAL_MS) {
    lastLevelRead = millis();
    float lvl = readLevelCm();
    levelReady = true;
    if (lvl < 0) {
      if (levelFailCount < 255) levelFailCount++;
      if (levelFailCount >= 3) {
        levelValid = false;
        warnLevel = true;
      }
    } else {
      levelFailCount = 0;
      lastLevelCm = lvl;
      levelValid = true;
      warnLevel = false;
    }
  }

  // Temperatura: lectura bloqueante cada TEMP_INTERVAL_MS, igual que la
  // prueba 03. requestTemperatures() espera a que termine la conversion.
  if (millis() - lastTempRequest >= TEMP_INTERVAL_MS) {
    lastTempRequest = millis();
    updateTemperature();
  }

  // EC/TDS
  if (millis() - lastECRead >= EC_INTERVAL_MS) {
    lastECRead = millis();
    float v = readECRawVoltage();
    float ec = convertEC(v, warnTemp ? 25.0 : lastTempC);
    lastEC = ec;
    lastTDS = ec * EC_TDS_FACTOR;
    warnEC = (lastEC < EC_MIN_PLAUSIBLE) || (lastEC > EC_MAX_PLAUSIBLE);
  }

  updateSafetySwitch();
  updateControl();
  updateAlarm();

  if (millis() - lastLCD >= LCD_INTERVAL_MS) {
    lastLCD = millis();
    lcdService();
    updateLCD();
  }

  updateSerial();
  escucharEsp32();

  // Resumen automatico: sin esto el monitor queda mudo hasta que se
  // escribe un comando, y parece que el programa se colgo.
  if (millis() - lastStatus >= STATUS_INTERVAL_MS) {
    lastStatus = millis();
    printBrief();
  }

  wdt_reset();
}

// ============================================================
//  PINES
// ============================================================
void initPins() {
  // Pines que en alguno de los mapas fue la entrada del rele. Dejarlos en
  // nivel de reposo evita que un pin flotante active la bomba si el
  // cableado no coincide exactamente con el mapa elegido.
  const uint8_t relayCandidates[] = {2, 5, 13, 44};
  const uint8_t relayCandidateCount = sizeof(relayCandidates) / sizeof(relayCandidates[0]);
  for (uint8_t i = 0; i < relayCandidateCount; i++) {
    if (relayCandidates[i] != PIN_RELAY) {
      pinMode(relayCandidates[i], OUTPUT);
      digitalWrite(relayCandidates[i], relayOffLevel());
    }
  }

  // Relé OFF antes de configurar la salida
  digitalWrite(PIN_RELAY, relayOffLevel());
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, relayOffLevel());

  pinMode(PIN_TRIG, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_ECHO, INPUT);

#if USE_EC_POWER
  digitalWrite(PIN_EC_POWER, EC_POWER_ACTIVE_HIGH ? LOW : HIGH);
  pinMode(PIN_EC_POWER, OUTPUT);
  digitalWrite(PIN_EC_POWER, EC_POWER_ACTIVE_HIGH ? LOW : HIGH);
#endif

  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);

  pinMode(PIN_SAFETY, INPUT_PULLUP);

#if !USE_FLOATS
  // Entradas no usadas: evitar pines flotantes junto al relé.
  pinMode(PIN_FLOAT_LOW, INPUT_PULLUP);
  pinMode(PIN_FLOAT_HIGH, INPUT_PULLUP);
#endif

#if USE_FLOW_SWITCH
  pinMode(PIN_FLOW, FLOW_ACTIVE_LOW ? INPUT_PULLUP : INPUT);
#else
  // Entrada no usada: evitar pin flotante.
  pinMode(PIN_FLOW, INPUT_PULLUP);
#endif
}

uint8_t relayOffLevel() {
  return RELAY_ACTIVE_LOW ? HIGH : LOW;
}

uint8_t relayOnLevel() {
  return RELAY_ACTIVE_LOW ? LOW : HIGH;
}

// ============================================================
//  CALIBRACIÓN / EEPROM
// ============================================================
uint16_t crc16(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (uint8_t j = 0; j < 8; j++) {
      if (crc & 0x8000) crc = (crc << 1) ^ 0x1021;
      else crc <<= 1;
    }
  }
  return crc;
}

void resetCalibrationDefaults() {
  // Poner a cero también el padding de la struct para que el CRC sea
  // determinista entre compilaciones y no se reescriba la EEPROM en cada boot.
  memset(&calib, 0, sizeof(calib));
  calib.magic = EEPROM_MAGIC;
  calib.version = EEPROM_VERSION;
  calib.ecSlope = EC_SLOPE_DEFAULT;
  calib.ecOffset = EC_OFFSET_DEFAULT;
  calib.sensorHeightCm = SENSOR_HEIGHT_CM;
  calib.levelLowCm = LEVEL_LOW_CM;
  calib.levelHighCm = LEVEL_HIGH_CM;
  calib.crc = crc16((const uint8_t*)&calib, offsetof(Calibration, crc));
  EEPROM.put(0, calib);
}

bool calibrationPlausible() {
  if (!isfinite(calib.ecSlope) || calib.ecSlope <= 0.0) return false;
  if (!isfinite(calib.ecOffset)) return false;
  if (!isfinite(calib.sensorHeightCm) || calib.sensorHeightCm <= 0.0) return false;
  if (!isfinite(calib.levelLowCm) || !isfinite(calib.levelHighCm)) return false;
  if (calib.levelLowCm < 0.0) return false;
  if (calib.levelHighCm <= calib.levelLowCm + LEVEL_HYST_CM) return false;
  if (calib.levelHighCm > calib.sensorHeightCm) return false;
  return true;
}

void loadCalibration() {
  EEPROM.get(0, calib);
  uint16_t crc = crc16((const uint8_t*)&calib, offsetof(Calibration, crc));
  bool crcValid = (calib.magic == EEPROM_MAGIC) && (calib.crc == crc);

  // Migracion v3 -> v4: conserva la calibracion EC y la altura del sensor,
  // pero fuerza el nuevo maximo de nivel (45 cm). Evita que un valor viejo
  // de 50 cm guardado en EEPROM pise el cambio.
  if (crcValid && calib.version == 3) {
    calib.version = EEPROM_VERSION;
    calib.levelHighCm = LEVEL_HIGH_CM;
    if (calib.levelLowCm >= calib.levelHighCm) {
      calib.levelLowCm = LEVEL_LOW_CM;
    }
    if (calibrationPlausible()) {
      saveCalibration();
      Serial.println(F("Calibracion v4: nivel alto 45 cm"));
      return;
    }
  }

  // Si ya es v4 pero el maximo quedo por encima de 45, corregirlo.
  if (crcValid && calib.version == EEPROM_VERSION && calib.levelHighCm > LEVEL_HIGH_CM) {
    calib.levelHighCm = LEVEL_HIGH_CM;
    if (calib.levelLowCm >= calib.levelHighCm) {
      calib.levelLowCm = LEVEL_LOW_CM;
    }
    if (calibrationPlausible()) {
      saveCalibration();
      Serial.println(F("Calibracion: nivel alto limitado a 45 cm"));
      return;
    }
  }

  // Si ya es v4 pero el maximo quedaron por debajo del nuevo l�mite, actualizarlo.
  // Esto sucede cuando se baja el umbral en config.h y la EEPROM todav�a tiene el valor viejo.
  if (crcValid && calib.version == EEPROM_VERSION && calib.levelHighCm < LEVEL_HIGH_CM) {
    calib.levelHighCm = LEVEL_HIGH_CM;
    if (calib.levelLowCm >= calib.levelHighCm) {
      calib.levelLowCm = LEVEL_LOW_CM;
    }
    if (calibrationPlausible()) {
      saveCalibration();
      Serial.println(F("Calibracion: nivel alto actualizado a nuevo l�mite"));
    }
  }

  bool invalid = !crcValid ||
                 (calib.version != EEPROM_VERSION) ||
                 !calibrationPlausible();
  if (invalid) {
    resetCalibrationDefaults();
    Serial.println(F("Calibracion: valores por defecto"));
  }
}

void saveCalibration() {
  calib.crc = crc16((const uint8_t*)&calib, offsetof(Calibration, crc));
  EEPROM.put(0, calib);
}

// ============================================================
//  SENSORES
// ============================================================
float readDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (duration == 0) return -1.0;
  return duration / 58.0;
}

float readLevelCm() {
  const int N = 7;
  float samples[N];
  int valid = 0;

  for (int i = 0; i < N; i++) {
    float d = readDistanceCm();
    if (d >= LEVEL_MIN_VALID_CM && d <= LEVEL_MAX_VALID_CM) {
      samples[valid++] = d;
    }
    delay(20);
  }

  if (valid < 3) return -1.0;

  // Ordenar para mediana
  for (int i = 1; i < valid; i++) {
    float key = samples[i];
    int j = i - 1;
    while (j >= 0 && samples[j] > key) {
      samples[j + 1] = samples[j];
      j--;
    }
    samples[j + 1] = key;
  }

  float median = samples[valid / 2];
  float level = calib.sensorHeightCm - median;

  if (level < 0.0) level = 0.0;
  if (level > calib.sensorHeightCm) level = calib.sensorHeightCm;
  return level;
}

void updateTemperature() {
  // Igual que la prueba 03: peticion bloqueante y lectura del primer
  // dispositivo. Devuelve la temperatura real con resolucion de 0,0625 C.
  sensors.requestTemperatures();
  float t = sensors.getTempCByIndex(0);

  if (t == DEVICE_DISCONNECTED_C || t == 85.0 || t < -5.0 || t > 60.0) {
    warnTemp = true;
  } else {
    lastTempC = t;
    warnTemp = false;
  }
}

float readECRawVoltage() {
#if USE_EC_POWER
  wdt_reset();
  digitalWrite(PIN_EC_POWER, EC_POWER_ACTIVE_HIGH ? HIGH : LOW);
  delay(EC_WARMUP_MS);
#endif

  // Descartar las primeras lecturas
  for (uint8_t i = 0; i < 8; i++) analogRead(PIN_EC);

  uint32_t sum = 0;
  for (uint8_t i = 0; i < 32; i++) {
    sum += analogRead(PIN_EC);
    delayMicroseconds(200);
  }

#if USE_EC_POWER
  digitalWrite(PIN_EC_POWER, EC_POWER_ACTIVE_HIGH ? LOW : HIGH);
#endif

  float vref = EC_USE_2V56 ? 2.56 : 5.0;
  wdt_reset();
  return (sum / 32.0) * vref / 1023.0;
}

float convertEC(float voltage, float tempC) {
  float ec = calib.ecSlope * voltage + calib.ecOffset;
  if (ec < 0.0) ec = 0.0;

#if !EC_MODULE_COMPENSATED
  ec = ec / (1.0 + 0.02 * (tempC - 25.0));
#endif

  return ec;
}

// ============================================================
//  CONTROL DE BOMBA
// ============================================================
// Motivo legible del estado actual de la bomba, para el aviso a Telegram.
const char* motivoBombaActual(bool encendida) {
  static char buf[64];
  if (faultFlags) {
    snprintf(buf, sizeof(buf), "Falla: %s", faultText());
    return buf;
  }
  if (safetyActive) return "Switch de seguridad activo";
  if (draining) return encendida ? "Vaciado de emergencia (nivel alto)"
                                 : "Vaciado completo";
  if (warnTemp || lastTempC > 28.0) return "Temperatura alta (>28 C)";
  if (!levelValid) return "Sensor de nivel sin lectura";
  if (lastLevelCm < calib.levelLowCm) return "Nivel bajo: suficiente agua";
  if (lastLevelCm >= LEVEL_EMERGENCY_CM) return "Nivel de emergencia";
  if (lastLevelCm >= calib.levelHighCm) return "Nivel alto";
  if (encendida) return "Riego por ciclo (50 s ON)";
  return "Pausa entre riegos (5 min)";
}

// Envía al ESP32 el estado de la bomba con las lecturas reales para que el
// puente de Telegram arme el aviso (mismo esquema que test_telegram_esp32):
//   BOMBA:1|N=45.2|T=24.5|EC=1250|M=Riego por ciclo (50 s ON)
// Compatible con el formato anterior "BOMBA:1|motivo" (el ESP32 lo soporta).
void enviarSenalBombaEsp32(bool encendida, const char* motivo) {
  String linea = F("BOMBA:");
  linea += encendida ? F("1") : F("0");
  linea += F("|N=");
  if (levelValid) linea += String(lastLevelCm, 1);
  else linea += F("--");
  linea += F("|T=");
  linea += String(lastTempC, 1);
  linea += F("|EC=");
  linea += String((long)(lastEC + 0.5));
  linea += F("|M=");
  linea += motivo;

  esp32Serial.println(linea);

  Serial.print(F("Senal ESP32: "));
  Serial.println(linea);
}

// Lee lo que el ESP32 envíe por SoftwareSerial y lo muestra en el monitor
// Serie del Mega (diagnostico; no bloquea el control).
void escucharEsp32() {
  while (esp32Serial.available() > 0) {
    char c = (char)esp32Serial.read();
    if (c == '\n') {
      while (rxEsp32Len > 0 && rxEsp32Buf[rxEsp32Len - 1] == '\r') rxEsp32Len--;
      rxEsp32Buf[rxEsp32Len] = '\0';
      if (rxEsp32Len > 0) {
        Serial.print(F("[ESP32] "));
        Serial.println(rxEsp32Buf);
      }
      rxEsp32Len = 0;
    } else if (c != '\r') {
      if (rxEsp32Len < sizeof(rxEsp32Buf) - 1) {
        rxEsp32Buf[rxEsp32Len++] = c;
      }
    }
  }
}

void pumpOn(const char* motivo) {
  if (pumpRunning) return;
  if (faultFlags) return;
  if (millis() - pumpStop < PUMP_MIN_OFF_MS) return;
  digitalWrite(PIN_RELAY, relayOnLevel());
  pumpRunning = true;
  pumpStart = millis();
  lowLevelCandidate = false;
  enviarSenalBombaEsp32(true, motivo ? motivo : motivoBombaActual(true));
}

void pumpOff(const char* motivo) {
  bool wasRunning = pumpRunning;
  digitalWrite(PIN_RELAY, relayOffLevel());
  pumpRunning = false;
  if (wasRunning) {
    pumpStop = millis();
    enviarSenalBombaEsp32(false, motivo ? motivo : motivoBombaActual(false));
  }
}

void failSafe() {
  pumpOff();
}

void latchFault(uint16_t code) {
  if (!(faultFlags & code)) {
    faultFlags |= code;
    Serial.print(F("FALLA: "));
    Serial.println(faultTextFor(code));
  }
  state = ST_FAULT;
  pumpOff();
}

void clearFaults() {
  pumpOff();
  faultFlags = 0;
  state = ST_IDLE;
  lowLevelCandidate = false;
  // Tras borrar una falla no se salta la secuencia: se exige la espera
  // mínima de bomba apagada y la ventana de arranque.
  firstCycleDone = false;
  bootTime = millis();
  pumpStop = millis();
  Serial.println(F("Fallas borradas"));
}

bool faultConditionStillPresent() {
  if (USE_FLOATS) {
    if (lowLevelActive || highLevelActive) return true;
  }
  // No borrar falla de sensor mientras la lectura siga inválida.
  if ((faultFlags & FAULT_LEVEL_SENSOR) && levelReady && !levelValid) return true;
  return false;
}

bool safetySwitchEngaged() {
  int level = digitalRead(PIN_SAFETY);
  return SAFETY_ACTIVE_LOW ? (level == LOW) : (level == HIGH);
}

void updateSafetySwitch() {
  bool engaged = safetySwitchEngaged();

  // Al activarse, se apaga todo de inmediato (sin espera).
  if (engaged) {
    safetyReleasePending = false;
    if (!safetyActive) {
      safetyActive = true;
      pumpOff();
      state = ST_SAFETY;
      Serial.println(F("SEGURIDAD ACTIVADA: riego bloqueado (el vaciado de emergencia sigue activo)"));
    }
    return;
  }

  // Al liberarse, se exige que quede libre SAFETY_RELEASE_MS para evitar
  // que un rebote del switch reanude el riego por accidente.
  if (!safetyActive) return;

  if (!safetyReleasePending) {
    safetyReleasePending = true;
    safetyReleaseSince = millis();
    return;
  }
  if (millis() - safetyReleaseSince < SAFETY_RELEASE_MS) return;

  safetyActive = false;
  safetyReleasePending = false;
  firstCycleDone = false;   // reanudar con la ventana de arranque
  bootTime = millis();
  pumpStop = millis();
  state = ST_IDLE;
  Serial.println(F("SEGURIDAD LIBERADA: reanudando"));
}

void updateControl() {
  blockReason = 0;

  // Fallas primero: ante cualquier falla, todo apagado (tambien el vaciado).
  if (faultFlags) {
    failSafe();
    state = ST_FAULT;
    return;
  }

  // Emergencia por nivel alto: se vacia hasta 44 cm INCLUSO si el switch
  // de seguridad esta activo. Es una proteccion por exceso de agua, asi
  // que tiene prioridad sobre el switch de seguridad.
  if (levelReady && levelValid) {
    if (lastLevelCm >= LEVEL_EMERGENCY_CM && !draining) {
      draining = true;
      Serial.println(F("NIVEL ALTO: vaciando hasta 45 cm"));
    }

    if (draining) {
      if (lastLevelCm <= LEVEL_DRAIN_TO_CM) {
        draining = false;
        pumpOff("Vaciado completo (nivel <= 45 cm)");
        pumpStop = millis();
        lastLevelBeforePause = lastLevelCm;
        firstCycleDone = true;   // la pausa de 10 min empieza ahora
        state = ST_IDLE;
        Serial.println(F("Vaciado completo: nivel <= 45 cm"));
        return;
      }

      if (!pumpRunning) pumpOn();
      if (pumpRunning) {
        // Proteccion: si el nivel no baja, no dejar la bomba encendida
        // indefinidamente.
        if (millis() - pumpStart >= PUMP_MAX_ON_MS) {
          latchFault(FAULT_MAX_RUN);
          return;
        }
        state = ST_IRRIGATING;
        return;
      }

      state = ST_IDLE;
      return;
    }
  }

  // Prioridad: switch de seguridad. Todo apagado (la emergencia de nivel
  // alto ya se atendio arriba).
  if (safetyActive) {
    pumpOff();
    state = ST_SAFETY;
    return;
  }

  // Flotadores (si se instalan): seguridad fisica primero.
  if (USE_FLOATS) {
    if (lowLevelActive) {
      latchFault(FAULT_LOW_LEVEL);
      return;
    }
    if (highLevelActive) {
      latchFault(FAULT_HIGH_LEVEL);
      return;
    }
  }

  if (!levelReady) {
    pumpOff();
    state = ST_IDLE;
    return;
  }

  if (!levelValid) {
    // No evaluar umbrales con una lectura vieja. Solo fallar tras
    // 3 lecturas inválidas consecutivas; mientras tanto, bomba OFF.
    if (levelFailCount >= 3) {
      latchFault(FAULT_LEVEL_SENSOR);
    } else {
      pumpOff();
      state = ST_IDLE;
    }
    return;
  }

  // Control por nivel ultrasonico (revisado cada LEVEL_INTERVAL_MS):
  // - nivel < 40 cm                    -> bomba OFF
  // - nivel entre 40 y 47 cm           -> riego por ciclos
  // - nivel >= 48 cm (emergencia)      -> vaciado continuo hasta 45 cm
  //   (se atiende arriba, incluso con el switch de seguridad activo)
  const float minLevel = calib.levelLowCm;   // 40 cm por defecto
  const float maxLevel = calib.levelHighCm;  // 47 cm por defecto

  // Temperatura muy alta (> 28 C): no bombear.
  if (lastTempC > 28.0) {
    pumpOff();
    blockReason = 1;
    state = ST_IDLE;
    return;
  }

  // EC muy alta (agua con exceso de nutrientes): no bombear.
  // EC en uS/cm; 1000 uS/cm = 2,5 mS/cm, dentro del rango ideal 0,25-3,0 mS/cm.
  // Se eleva el umbral para evitar apagones de bomba por lecturas puntuales.

  const bool levelNeedsWater = (lastLevelCm > minLevel && lastLevelCm < maxLevel);

  if (!levelNeedsWater) {
    pumpOff();
    state = ST_IDLE;
    return;
  }

  // Sin ventana de espera al arrancar: si el nivel esta en rango, el ciclo
  // empieza de inmediato con la bomba ON durante IRRIGATION_ON_MS, segun
  // los tiempos de config.h.

  if (pumpRunning) {
    // Lleva 30 s regando: parar para revisar nivel en la próxima lectura.
    if (millis() - pumpStart >= IRRIGATION_ON_MS) {
      pumpOff();
      // Guardar nivel antes de la pausa de 10 min, para comparar después.
      lastLevelBeforePause = lastLevelCm;
      state = ST_IDLE;
      return;
    }
  } else {
    // Pausa de 10 min entre riegos. Al terminar la pausa,
    // comparar el nivel actual con el guardado antes de la pausa.
    // Si bajo al menos 2 cm, se considera que niveló y se reanuda normal.
    // Si no bajo 2 cm, hacer otro pulso de 30 s y repetir la pausa de 10 min.
    if (firstCycleDone && (millis() - pumpStop < IRRIGATION_OFF_MS)) {
      state = ST_IDLE;
      return;
    }
    if (millis() - pumpStop < PUMP_MIN_OFF_MS) {
      state = ST_IDLE;
      return;
    }

    // Evaluar si el nivel bajo lo suficiente tras la pausa de 10 min
    if (levelValid && lastLevelBeforePause > 0.0) {
      float diff = lastLevelBeforePause - lastLevelCm; // positivo si bajo
      if (diff >= 2.0) {
        // Bajo al menos 2 cm: reanudar ciclo normal
        pumpOn();
        firstCycleDone = true;
      } else {
        // No bajo 2 cm: otro pulso de 30 s. Al parar la bomba se
        // actualiza pumpStop y empieza de nuevo la pausa de 10 min.
        pumpOn();
        firstCycleDone = true;
      }
    } else {
      // Sin datos previos: reanudar normal
      pumpOn();
      firstCycleDone = true;
    }
  }

#if USE_FLOW_SWITCH
  if (pumpRunning && (millis() - pumpStart > FLOW_GRACE_MS)) {
    bool flowOk = FLOW_ACTIVE_LOW ? (digitalRead(PIN_FLOW) == LOW)
                                  : (digitalRead(PIN_FLOW) == HIGH);
    if (!flowOk) {
      latchFault(FAULT_NO_FLOW);
      return;
    }
  }
#endif

  if (pumpRunning && (millis() - pumpStart >= PUMP_MAX_ON_MS)) {
    latchFault(FAULT_MAX_RUN);
    return;
  }

  state = pumpRunning ? ST_IRRIGATING : ST_IDLE;
}

// ============================================================
//  LCD
// ============================================================
const char* faultTextFor(uint16_t flags) {
  if (flags & FAULT_LOW_LEVEL)    return "NIVEL BAJO";
  if (flags & FAULT_HIGH_LEVEL)   return "NIVEL ALTO";
  if (flags & FAULT_LEVEL_SENSOR) return "SENSOR NIVEL";
  if (flags & FAULT_MAX_RUN)      return "BOMBA BLOQ.";
  if (flags & FAULT_NO_FLOW)      return "SIN CAUDAL";
  if (flags & FAULT_WATCHDOG)     return "WDT RESET";
  return "OK";
}

const char* faultText() {
  return faultTextFor(faultFlags);
}

const char* stateText() {
  if (faultFlags) return "FALLA";
  // El vaciado de emergencia puede correr con el switch de seguridad
  // activo, por eso se informa antes que SEGURIDAD.
  if (draining) return "VACIANDO";
  if (safetyActive) return "SEGURIDAD";
  if (pumpRunning) return "RIEGO";
  return "IDLE";
}

void scanI2C() {
  Wire.begin();
  Serial.print(F("I2C:"));
  uint8_t found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print(F(" 0x"));
      if (addr < 16) Serial.print('0');
      Serial.print(addr, HEX);
      found++;
    }
  }
  if (found == 0) Serial.print(F(" (nada detectado)"));
  Serial.println();
}

// Devuelve true si hay un proximo riego programado y deja los segundos
// que faltan en *secs. Si la bomba esta encendida, suma lo que le queda
// de pulso mas la pausa completa.
bool nextIrrigationSeconds(unsigned long* secs) {
  if (draining) return false;   // vaciado continuo: no hay proximo riego
  if (pumpRunning) {
    unsigned long elapsed = millis() - pumpStart;
    unsigned long remPump = (elapsed < IRRIGATION_ON_MS) ? (IRRIGATION_ON_MS - elapsed) : 0;
    *secs = (remPump + IRRIGATION_OFF_MS + 999UL) / 1000UL;
    return true;
  }
  if (firstCycleDone) {
    unsigned long elapsed = millis() - pumpStop;
    *secs = (elapsed < IRRIGATION_OFF_MS) ? ((IRRIGATION_OFF_MS - elapsed + 999UL) / 1000UL) : 0;
    return true;
  }
  return false;
}

void lcdLine(uint8_t row, const char* text) {
  if (!lcdReady || lcd == nullptr) return;

  // avr-libc NO soporta el ancho variable: snprintf("%-*s", ...) ABORTA la
  // salida y deja el buffer vacio. Por eso el log no se veia en la LCD
  // (la pantalla de arranque si, porque usa lcd->print directo). El relleno
  // a 20 columnas se hace a mano, sin printf.
  char buf[LCD_COLS + 1];
  uint8_t len = 0;
  while (text[len] != '\0' && len < LCD_COLS) {
    buf[len] = text[len];
    len++;
  }
  while (len < LCD_COLS) {
    buf[len++] = ' ';
  }
  buf[LCD_COLS] = '\0';

  lcd->setCursor(0, row);
  lcd->print(buf);
}

// Reafirma la configuracion del HD44780 SIN cambiar de modo. Se llama antes
// de cada dibujo (pedido: reinicializar antes de mostrar el log).
//
// IMPORTANTE: aqui NO se deben usar command(0x33)/command(0x32). Esos bytes
// son la secuencia de arranque en 8 bits. command() parte cada byte en dos
// nibbles, asi que el controlador (ya en 4 bits) interpreta 0x33 como
// "Function Set con DL=1" y se pasa a 8 bits. Como el backpack PCF8574 solo
// tiene D4-D7 conectados, el resto se lee como 0, la sincronizacion se
// rompe y la pantalla queda en blanco. En 4 bits solo se reenvian comandos
// validos en 4 bits.
void lcdHardInitFast() {
  if (!lcdReady || lcd == nullptr) return;

  lcd->backlight();       // expander con backlight ON
  lcd->display();         // display ON, cursor y parpadeo OFF (0x0C)
  lcd->command(0x28);     // 4 bits, 2 lineas, fuente 5x8
  lcd->command(0x06);     // entrada a la izquierda, sin desplazamiento
}

void updateLCD() {
  if (!lcdReady || lcd == nullptr) return;

  // Reinicializar ANTES de dibujar (pedido: reinit antes de mostrar el log).
  lcdHardInitFast();

  // Alarmas: EC o Temperatura alta toman prioridad absoluta sobre el formato.
  // Cuando activan, limpian la LCD y muestran el mensaje más abajo "Revisar tanque".
  if (warnEC) {
    lcdLine(0, "Demasiada Conductividad en el agua");
    lcdLine(1, "Revisar tanque");
    return;
  }
  if (warnTemp) {
    lcdLine(0, "Temperatura muy alta");
    lcdLine(1, "Revisar tanque");
    return;
  }

  char line[LCD_COLS + 1];   // 16 columnas + NUL

  // Temporizador: cuenta regresiva al proximo riego (mm:ss), igual que el
  // log serial.
  unsigned long nextSec = 0;
  bool haveNext = nextIrrigationSeconds(&nextSec);
  char proxBuf[10];
  if (haveNext) {
    snprintf(proxBuf, sizeof(proxBuf), "%02lu:%02lu", nextSec / 60UL, nextSec % 60UL);
  } else {
    snprintf(proxBuf, sizeof(proxBuf), "--:--");
  }

  // Los estados criticos tienen prioridad sobre el formato normal.
  if (faultFlags) {
    lcdLine(0, "FALLA");
    snprintf(line, sizeof(line), "%s", faultText());
    lcdLine(1, line);
    return;
  }
  if (draining) {
    lcdLine(0, "VACIANDO a 43cm");
    if (levelValid) {
      long l10 = (long)(lastLevelCm * 10.0 + 0.5);
      snprintf(line, sizeof(line), "Niv %ld.%ldcm", l10 / 10, l10 % 10);
    } else {
      snprintf(line, sizeof(line), "Niv ---");
    }
    lcdLine(1, line);
    return;
  }

  // ARRIBA: [temporizador] + nivel.
  if (safetyActive) {
    snprintf(line, sizeof(line), "[%s] SEG", proxBuf);
  } else if (levelValid) {
    long l10 = (long)(lastLevelCm * 10.0 + 0.5);
    snprintf(line, sizeof(line), "[%s] Niv %ld.%ld", proxBuf, l10 / 10, l10 % 10);
  } else {
    snprintf(line, sizeof(line), "[%s] Niv ---", proxBuf);
  }
  lcdLine(0, line);

  // ABAJO: EC + temperatura con 2 decimales (enteros: en AVR "%f" falla).
  if (warnTemp) {
    snprintf(line, sizeof(line), "EC %ld T--.--C", (long)(lastEC + 0.5));
  } else {
    long t100 = (long)(lastTempC * 100.0 + (lastTempC >= 0.0 ? 0.5 : -0.5));
    long whole = t100 / 100;
    long frac = t100 % 100;
    if (frac < 0) frac = -frac;
    snprintf(line, sizeof(line), "EC %ld T%ld.%02ldC",
             (long)(lastEC + 0.5), whole, frac);
  }
  lcdLine(1, line);
}

void updateAlarm() {
  bool alarm = (faultFlags != 0);
  bool warning = (warnTemp || warnEC || warnLevel);

  if (!alarm && !warning) {
    digitalWrite(PIN_LED, LOW);
#if BUZZER_ACTIVE
    digitalWrite(PIN_BUZZER, LOW);
#else
    noTone(PIN_BUZZER);
#endif
    return;
  }

  unsigned long period = alarm ? 250UL : 1000UL;
  bool on = ((millis() / period) % 2) == 0;

  digitalWrite(PIN_LED, on ? HIGH : LOW);

#if BUZZER_ACTIVE
  digitalWrite(PIN_BUZZER, (alarm && on) ? HIGH : LOW);
#else
  if (alarm && on) tone(PIN_BUZZER, 2000);
  else noTone(PIN_BUZZER);
#endif
}

// ============================================================
//  SERIAL / CALIBRACIÓN
// ============================================================
void printBrief() {
  unsigned long proxSec = 0;
  char proxBuf[10];
  if (nextIrrigationSeconds(&proxSec)) {
    snprintf(proxBuf, sizeof(proxBuf), "%02lu:%02lu", proxSec / 60UL, proxSec % 60UL);
  } else {
    snprintf(proxBuf, sizeof(proxBuf), "--:--");
  }

  Serial.print('[');
  Serial.print(F("prox "));
  Serial.print(proxBuf);
  Serial.print(F("] "));
  Serial.print(stateText());
  Serial.print(F(" | niv "));
  if (levelValid) {
    Serial.print(lastLevelCm, 1);
    Serial.print(F("cm"));
  } else {
    Serial.print(F("---"));
  }
  Serial.print(F(" | T "));
  Serial.print(lastTempC, 2);
  Serial.print(F("C | EC "));
  Serial.print(lastEC, 0);
  Serial.print(F(" | bomba "));
  Serial.print(pumpRunning ? F("ON") : F("OFF"));
  // El estado ya dice VACIANDO cuando corresponde; solo se agrega el
  // motivo de bloqueo cuando aplica.
  if (!draining) {
    if (blockReason == 1) {
      Serial.print(F(" | BLOQUEO temp alta"));
    } else if (blockReason == 2) {
      Serial.print(F(" | BLOQUEO EC alta"));
    }
  }
  if (faultFlags) {
    Serial.print(F(" | FALLA "));
    Serial.print(faultText());
  }
  Serial.println();
}

void printStatus() {
  Serial.print(F("Estado: "));
  Serial.println(stateText());

  Serial.print(F("Nivel: "));
  Serial.print(lastLevelCm, 1);
  Serial.print(F(" cm "));
  Serial.println(levelValid ? F("OK") : F("?"));

  Serial.print(F("Temp: "));
  Serial.print(lastTempC, 2);
  Serial.print(F(" C "));
  Serial.println(warnTemp ? F("?") : F("OK"));

  Serial.print(F("EC: "));
  Serial.print(lastEC, 0);
  Serial.print(F(" uS/cm  TDS: "));
  Serial.print(lastTDS, 0);
  Serial.println(F(" ppm"));

  Serial.print(F("Fallas: 0x"));
  Serial.println(faultFlags, HEX);

  Serial.print(F("Flotadores: "));
  Serial.println(USE_FLOATS ? F("SI") : F("NO"));

  Serial.print(F("Bomba: "));
  Serial.println(pumpRunning ? F("ON") : F("OFF"));

  Serial.print(F("Nivel bajo: "));
  Serial.print(calib.levelLowCm, 1);
  Serial.print(F(" cm  alto: "));
  Serial.println(calib.levelHighCm, 1);

  Serial.print(F("EC slope: "));
  Serial.print(calib.ecSlope, 2);
  Serial.print(F(" offset: "));
  Serial.println(calib.ecOffset, 2);
}

void printHelp() {
  Serial.println(F("Comandos:"));
  Serial.println(F("  s              estado"));
  Serial.println(F("  d              valores crudos"));
  Serial.println(F("  l <cm>         altura sensor-fondo"));
  Serial.println(F("  a <cm>         umbral OFF (nivel bajo, por defecto 40)"));
  Serial.println(F("  b <cm>         umbral max ON (nivel alto, por defecto 50)"));
  Serial.println(F("  e <slope> <off> calibracion EC"));
  Serial.println(F("  x              reset calibracion"));
  Serial.println(F("  r              borrar fallas"));
  Serial.println(F("  h              ayuda"));
}

void updateSerial() {
  wdt_reset();

  if (!Serial.available()) return;

  char buf[64];
  size_t len = Serial.readBytesUntil('\n', buf, sizeof(buf) - 1);
  wdt_reset();
  if (len == 0) return;
  buf[len] = '\0';

  while (len > 0 && (buf[len - 1] == '\r' || buf[len - 1] == '\n' || buf[len - 1] == ' ')) {
    buf[--len] = '\0';
  }
  if (len == 0) return;

  char cmd = (char)toupper(buf[0]);
  char* p = buf + 1;
  char* end = nullptr;

  switch (cmd) {
    case 'S':
      printStatus();
      break;

    case 'D': {
      // Alimentar el módulo EC durante la lectura; analogRead directo
      // devolvería 0 si el módulo está apagado.
      float v = readECRawVoltage();
      float ec = convertEC(v, warnTemp ? 25.0 : lastTempC);
      Serial.print(F("V_EC="));
      Serial.print(v, 3);
      Serial.print(F(" dist="));
      Serial.print(readDistanceCm(), 1);
      Serial.print(F(" nivel="));
      Serial.print(lastLevelCm, 1);
      Serial.print(F(" temp="));
      Serial.print(lastTempC, 2);
      Serial.print(F(" EC="));
      Serial.print(ec, 0);
      Serial.print(F(" TDS="));
      Serial.println(ec * EC_TDS_FACTOR, 0);
      break;
    }

    case 'L': {
      float v = strtod(p, &end);
      if (end == p || !isfinite(v) || v < 10.0 || v > 500.0 || v < calib.levelHighCm) {
        Serial.println(F("Uso: l <altura_cm>, >= nivel alto"));
      } else {
        calib.sensorHeightCm = v;
        saveCalibration();
        Serial.print(F("Altura sensor: "));
        Serial.println(v, 1);
      }
      break;
    }

    case 'A': {
      float v = strtod(p, &end);
      if (end == p || !isfinite(v) || v < 0.0 || v > 200.0 ||
          v + LEVEL_HYST_CM >= calib.levelHighCm) {
        Serial.println(F("Uso: a <nivel_bajo_cm>, menor que alto - histeresis"));
      } else {
        calib.levelLowCm = v;
        saveCalibration();
        Serial.print(F("Nivel bajo: "));
        Serial.println(v, 1);
      }
      break;
    }

    case 'B': {
      float v = strtod(p, &end);
      if (end == p || !isfinite(v) || v < 0.0 || v > 200.0 ||
          v <= calib.levelLowCm + LEVEL_HYST_CM ||
          v > LEVEL_EMERGENCY_CM) {
        Serial.println(F("Uso: b <nivel_alto_cm>, mayor que bajo y <= 45"));
      } else {
        calib.levelHighCm = v;
        saveCalibration();
        Serial.print(F("Nivel alto: "));
        Serial.println(v, 1);
      }
      break;
    }

    case 'E': {
      float slope = strtod(p, &end);
      if (end == p || !isfinite(slope) || slope <= 0.0) {
        Serial.println(F("Uso: e <slope> <offset>"));
        break;
      }
      p = end;
      float offset = strtod(p, &end);
      if (end == p || !isfinite(offset)) {
        Serial.println(F("Uso: e <slope> <offset>"));
        break;
      }
      calib.ecSlope = slope;
      calib.ecOffset = offset;
      saveCalibration();
      Serial.print(F("EC slope: "));
      Serial.print(slope, 2);
      Serial.print(F(" offset: "));
      Serial.println(offset, 2);
      break;
    }

    case 'X':
      resetCalibrationDefaults();
      Serial.println(F("Calibracion reseteada"));
      break;

    case 'R':
      if (faultFlags && !faultConditionStillPresent()) {
        clearFaults();
      } else if (faultFlags) {
        Serial.println(F("Falla presente: no se borra"));
      } else {
        Serial.println(F("Sin fallas"));
      }
      break;

    case 'H':
      printHelp();
      break;

    default:
      printHelp();
      break;
  }

  wdt_reset();
}
