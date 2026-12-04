/*
 * Prueba 04 — TDS / EC
 * Placa: Arduino MEGA 2560
 *
 * Cableado (PIN_MAP 2 confirmado):
 *   VCC del módulo -> 5V (confirma en la placa)
 *   GND del módulo -> GND
 *   OUT del módulo -> A0 (1 kΩ serie + 100 nF a GND recomendados)
 *
 * Si tu montaje usa control de alimentación por D6 (PIN_MAP 0), pon
 * USE_EC_POWER 1 y conecta D6 al high-side switch del módulo.
 *
 * Qué hace:
 *   1. Si USE_EC_POWER=1: apaga/enciende D6 y verifica que A0 cae/sube.
 *   2. Mide A0 y calcula EC/TDS con una pendiente inicial.
 *
 * Ajustes:
 *   USE_EC_POWER 0 si el módulo está siempre alimentado (PIN_MAP 2).
 *   USE_2V56 1 si la salida del módulo nunca supera 2,56 V.
 *   EC_SLOPE y EC_OFFSET se calibran con solución patrón.
 *
 * Monitor serial: 9600
 */

const uint8_t PIN_EC_POWER = 6;   // solo se usa si USE_EC_POWER=1
const uint8_t PIN_EC = A0;

#define USE_EC_POWER          0    // PIN_MAP 2: módulo alimentado siempre a 5 V
#define EC_POWER_ACTIVE_HIGH  1
#define USE_2V56              1

#if USE_2V56
const float VREF = 2.56;
#else
const float VREF = 5.00;
#endif

// Valor inicial; calibrar con solución patrón.
const float EC_SLOPE  = 1000.0;  // µS/cm por voltio
const float EC_OFFSET = 0.0;     // µS/cm
const float EC_TDS_FACTOR = 0.5;

const uint8_t MUESTRAS = 32;
const uint8_t DESCARTE = 8;

float ultimoRawPromedio = 0.0;
uint16_t ultimoRawMin = 1023;
uint16_t ultimoRawMax = 0;

void setEcPower(bool encendido) {
#if USE_EC_POWER
  uint8_t nivel;
  if (EC_POWER_ACTIVE_HIGH) {
    nivel = encendido ? HIGH : LOW;
  } else {
    nivel = encendido ? LOW : HIGH;
  }
  digitalWrite(PIN_EC_POWER, nivel);
#else
  (void)encendido;
#endif
}

float leerVoltaje() {
  for (uint8_t i = 0; i < DESCARTE; i++) {
    analogRead(PIN_EC);
  }

  uint32_t suma = 0;
  ultimoRawMin = 1023;
  ultimoRawMax = 0;

  for (uint8_t i = 0; i < MUESTRAS; i++) {
    uint16_t raw = analogRead(PIN_EC);
    suma += raw;
    if (raw < ultimoRawMin) ultimoRawMin = raw;
    if (raw > ultimoRawMax) ultimoRawMax = raw;
  }

  ultimoRawPromedio = (float)suma / (float)MUESTRAS;
  return ultimoRawPromedio * (VREF / 1023.0);
}

void imprimirLectura(const __FlashStringHelper* etiqueta) {
  float v = leerVoltaje();
  float ec = v * EC_SLOPE + EC_OFFSET;
  float tds = ec * EC_TDS_FACTOR;

  Serial.print(etiqueta);
  Serial.print(F(" raw="));
  Serial.print(ultimoRawPromedio, 1);
  Serial.print(F(" ["));
  Serial.print(ultimoRawMin);
  Serial.print('-');
  Serial.print(ultimoRawMax);
  Serial.print(F("] V="));
  Serial.print(v, 3);
  Serial.print(F(" EC="));
  Serial.print(ec, 1);
  Serial.print(F(" uS/cm TDS="));
  Serial.print(tds, 1);
  Serial.println(F(" ppm"));

  if (ultimoRawPromedio <= 2.0) {
    Serial.println(F("  SIN SENAL: modulo sin alimentacion, sonda desconectada o cable suelto."));
  } else if (ultimoRawPromedio >= 1020.0) {
    Serial.println(F("  SATURADO: salida mayor que la referencia. Usa USE_2V56 0."));
  } else if (ec < 10.0) {
    Serial.println(F("  EC muy baja: sonda seca, desconectada o fuera de solucion."));
  }
}

void setup() {
  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 04: TDS / EC ==="));
  Serial.print(F("A0="));
  Serial.print(PIN_EC);
#if USE_EC_POWER
  Serial.print(F("  D6="));
  Serial.print(PIN_EC_POWER);
#endif
  Serial.print(F("  VREF="));
  Serial.print(VREF, 2);
  Serial.println(F(" V"));

#if USE_EC_POWER
  // Dejar el módulo apagado antes de configurar el pin.
  digitalWrite(PIN_EC_POWER, EC_POWER_ACTIVE_HIGH ? LOW : HIGH);
  pinMode(PIN_EC_POWER, OUTPUT);
  digitalWrite(PIN_EC_POWER, EC_POWER_ACTIVE_HIGH ? LOW : HIGH);
  Serial.println(F("D6 configurado como high-side (OFF al arrancar)."));
#else
  Serial.println(F("USE_EC_POWER=0: modulo siempre alimentado (PIN_MAP 2)."));
#endif

#if USE_2V56
  analogReference(INTERNAL2V56);
#else
  analogReference(DEFAULT);
#endif
  delay(20);
  analogRead(PIN_EC);  // descartar primera lectura tras cambiar referencia

#if USE_EC_POWER
  Serial.println(F("Probando D6..."));
  setEcPower(false);
  delay(1000);
  imprimirLectura(F("D6 OFF:"));

  setEcPower(true);
  delay(2000);
  imprimirLectura(F("D6 ON :"));
  Serial.println(F("Si D6 OFF no baja a ~0, el modulo no esta cortado por D6."));
#else
  setEcPower(true);
  delay(2000);
  imprimirLectura(F("Inicio:"));
#endif
  Serial.println(F("Siguiente: lecturas cada segundo."));
}

void loop() {
  static unsigned long ultima = 0;
  if (millis() - ultima < 1000) return;
  ultima = millis();

  imprimirLectura(F("Lectura:"));
}
