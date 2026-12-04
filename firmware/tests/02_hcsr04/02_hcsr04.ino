/*
 * Prueba 02 — HC-SR04
 * Placa: Arduino MEGA 2560
 *
 * Cableado:
 *   VCC  -> 5V
 *   GND  -> GND
 *   TRIG -> D52
 *   ECHO -> D53 (1 kΩ en serie opcional)
 *
 * Qué hace:
 *   Toma 5 lecturas, descarta ecos inválidos y muestra la mediana,
 *   la dispersión y la altura de agua calculada.
 *
 * Ajusta SENSOR_HEIGHT_CM a la distancia real desde la cara del sensor
 * hasta el fondo del reservorio.
 *
 * Monitor serial: 9600
 */

const uint8_t PIN_TRIG = 48;
const uint8_t PIN_ECHO = 46;

// Distancia de la cara del sensor al fondo del reservorio.
const float SENSOR_HEIGHT_CM = 50.0;

// 343 m/s a 20 °C -> 0,0343 cm/µs; ida y vuelta -> dividir por 2.
const float CM_POR_US = 0.0343 / 2.0;

const uint8_t MUESTRAS = 5;

float leerDistanciaCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (us == 0) return -1.0;
  return us * CM_POR_US;
}

void setup() {
  Serial.begin(9600);
  delay(500);

  Serial.println();
  Serial.println(F("=== PRUEBA 02: HC-SR04 ==="));
  Serial.println(F("TRIG=D52  ECHO=D53  VCC=5V  GND=GND"));
  Serial.print(F("Altura configurada: "));
  Serial.print(SENSOR_HEIGHT_CM, 1);
  Serial.println(F(" cm"));

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);
}

void loop() {
  float valores[MUESTRAS];
  uint8_t validas = 0;

  for (uint8_t i = 0; i < MUESTRAS; i++) {
    float d = leerDistanciaCm();
    if (d > 0.0 && d < 400.0) {
      valores[validas++] = d;
    }
    delay(60);
  }

  Serial.println(F("-----------------------------"));

  if (validas == 0) {
    Serial.println(F("SIN ECO VALIDO"));
    Serial.println(F("Revisa VCC=5V, GND, TRIG/ECHO y que la superficie refleje."));
    delay(1000);
    return;
  }

  // Orden simple para obtener la mediana.
  for (uint8_t i = 0; i < validas - 1; i++) {
    for (uint8_t j = i + 1; j < validas; j++) {
      if (valores[j] < valores[i]) {
        float tmp = valores[i];
        valores[i] = valores[j];
        valores[j] = tmp;
      }
    }
  }

  float mediana = valores[validas / 2];
  float minima = valores[0];
  float maxima = valores[validas - 1];
  float dispersion = maxima - minima;

  Serial.print(F("Validas: "));
  Serial.print(validas);
  Serial.print('/');
  Serial.println(MUESTRAS);
  Serial.print(F("Distancia: "));
  Serial.print(mediana, 2);
  Serial.println(F(" cm"));
  Serial.print(F("Dispersion: "));
  Serial.print(dispersion, 2);
  Serial.println(F(" cm"));

  float nivel = SENSOR_HEIGHT_CM - mediana;
  if (nivel >= 0.0) {
    Serial.print(F("Altura de agua: "));
    Serial.print(nivel, 2);
    Serial.println(F(" cm"));
  } else {
    Serial.println(F("Agua por encima de la altura configurada."));
  }

  if (dispersion > 3.0) {
    Serial.println(F("AVISO: lectura inestable (espuma, oleaje o eco falso)."));
  }

  delay(500);
}
