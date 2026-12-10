#pragma once
#include <Arduino.h>

// ============================================================
//  MAPA DE PINES
// ============================================================
// El proyecto tenia varios mapas incompatibles. El confirmado por el
// usuario (diciembre 2026) es el MAPA 2:
//
//   PIN_MAP 2 -> CONFIRMADO: D48/D46 TRIG/ECHO (segun prueba 02), D4 DS18B20,
//                D44 rele, D20/D21 LCD, A0 EC/TDS. Modulo EC alimentado de 5 V.
//   PIN_MAP 1 -> README "final": D30/D31 TRIG/ECHO, D6 DS18B20, D2 rele.
//   PIN_MAP 0 -> mapa antiguo: D2/D3 TRIG/ECHO, D4 DS18B20, D5 rele,
//                D6 alimentacion del modulo EC.
//
// Si el cableado no coincide con el mapa elegido, un pin puede activar
// el rele. Verifica con la bomba desconectada antes de energizar.
#ifndef PIN_MAP
#define PIN_MAP 2
#endif

#if PIN_MAP == 2
  #define PIN_TRIG        48
  #define PIN_ECHO        46
  #define PIN_DS18B20     4
  #define PIN_RELAY       44
  #define PIN_SAFETY      14   // switch de seguridad (apaga todo). D14 = TX3: no usar Serial3.
  #define USE_EC_POWER    0
  #define PIN_EC_POWER    255
#elif PIN_MAP == 1
  #define PIN_TRIG        30
  #define PIN_ECHO        31
  #define PIN_DS18B20     6
  #define PIN_RELAY       2
  #define PIN_SAFETY      22
  #define USE_EC_POWER    0
  #define PIN_EC_POWER    255
#else
  #define PIN_TRIG        2
  #define PIN_ECHO        3
  #define PIN_DS18B20     4
  #define PIN_RELAY       5
  #define PIN_SAFETY      22
  #define USE_EC_POWER    1
  #define PIN_EC_POWER    6
#endif

#define PIN_BUZZER      7
#define PIN_LED         8
#define PIN_FLOAT_LOW   9
#define PIN_FLOAT_HIGH  10
#define PIN_EC          A0
#define PIN_FLOW        23

// Switch de seguridad (PIN_SAFETY). Mientras este activo, la bomba queda
// apagada y no se riega, sin importar el nivel ni los umbrales.
// SAFETY_ACTIVE_LOW = 1: el switch cierra a GND cuando se activa (LOW).
// SAFETY_ACTIVE_LOW = 0: el switch entrega 5 V cuando se activa (HIGH).
#define SAFETY_ACTIVE_LOW  1

// ============================================================
//  OPCIONES DE HARDWARE
// ============================================================
#define RELAY_ACTIVE_LOW       1   // JQC-3FF-S-Z: probablemente 1. Con 1, poner
                                   // pull-up externo de 10 kΩ en el pin del relé
                                   // (D44 con PIN_MAP 2, D2 con PIN_MAP 1,
                                   // D5 con PIN_MAP 0).
#define USE_FLOATS             0   // cambiar a 1 al instalar los 2 flotadores
#define EC_POWER_ACTIVE_HIGH   1   // Solo aplica con USE_EC_POWER 1 (PIN_MAP 0).
                                   // Con PIN_MAP 2 el módulo EC queda siempre a 5 V.
#define EC_USE_2V56            1   // 1: referencia interna 2,56 V; 0: 5 V
#define EC_MODULE_COMPENSATED  0   // 1 si el módulo TDS ya compensa temperatura
#define USE_FLOW_SWITCH        0   // 1 si se instala flow switch
#define FLOW_ACTIVE_LOW        1   // 1 si el flow switch cierra a GND con caudal
#define FLOAT_FAULT_ACTIVE_HIGH 0  // 0: NO a GND, pull-up interno (activo bajo).
                                   // 1: NC a GND, pull-up externo (activo alto;
                                   //    rotura de cable = falla).
                                   // El NC del lazo de seguridad es independiente.
#define BUZZER_ACTIVE          1   // 1: buzzer activo; 0: pasivo con tone()

// ============================================================
//  LCD
// ============================================================
// LCD I2C por el bus por hardware del Mega: SDA = D20, SCL = D21.
// LiquidCrystal_I2C usa Wire.begin(); en el Mega eso ya es D20/D21.
// La pantalla fisica es 16x2.
#define LCD_ADDR   0x27
#define LCD_COLS   16
#define LCD_ROWS   2

// ============================================================
//  SERIAL
// ============================================================
// 9600 funciona con el Monitor Serie por defecto. Si prefieres 115200,
// cambia este valor Y pon el mismo baudios en el monitor.
#define SERIAL_BAUD 9600
const unsigned long STATUS_INTERVAL_MS     = 2000;  // resumen automatico por serial (cada 2 s)

// ============================================================
//  TIEMPOS
// ============================================================
const unsigned long LEVEL_INTERVAL_MS      = 2000;  // revisar nivel cada 2 s
const unsigned long TEMP_INTERVAL_MS       = 2000;
const unsigned long EC_INTERVAL_MS         = 10000;
const unsigned long LCD_INTERVAL_MS        = 500;
const unsigned long FLOAT_DEBOUNCE_MS      = 100;
const unsigned long SAFETY_RELEASE_MS      = 500;   // debe estar liberado este tiempo para reanudar
const unsigned long PUMP_MIN_OFF_MS        = 1000;  // pausa minima anti-ciclo corto
const unsigned long PUMP_MAX_ON_MS         = 30UL * 60UL * 1000UL;
const unsigned long IRRIGATION_ON_MS       = 40000;                 // bombeo 40 s por ciclo
const unsigned long IRRIGATION_OFF_MS      = 10UL * 60UL * 1000UL;  // pausa 10 min entre riegos
const unsigned long STARTUP_GRACE_MS       = 3000;
const unsigned long LOW_LEVEL_CONFIRM_MS   = 2000;
const unsigned long FLOW_GRACE_MS          = 10000;
const unsigned long EC_WARMUP_MS           = 1000;

// ============================================================
//  NIVEL  (calibrar con regla)
// ============================================================
const float SENSOR_HEIGHT_CM    = 50.0;  // cara del sensor al fondo
const float LEVEL_LOW_CM        = 40.0;  // menor a 40: bomba OFF
const float LEVEL_HIGH_CM       = 45.0;  // maximo normal del reservorio
const float LEVEL_EMERGENCY_CM  = 47.0;  // vaciado de emergencia: 45 cm o mas
const float LEVEL_DRAIN_TO_CM   = 43.0;  // objetivo del vaciado automatico (45 -> 42)
const float LEVEL_HYST_CM       = 0.0;   // sin histeresis: umbral exacto pedido
const float LEVEL_MIN_VALID_CM  = 2.0;
const float LEVEL_MAX_VALID_CM  = 200.0;

// ============================================================
//  EC/TDS  (calibrar con solución patrón)
// ============================================================
const float EC_SLOPE_DEFAULT    = 1000.0; // µS/cm por voltio
const float EC_OFFSET_DEFAULT   = 0.0;
const float EC_TDS_FACTOR       = 0.5;
const float EC_MIN_PLAUSIBLE    = 10.0;  // por debajo: sonda desconectada o seca
const float EC_MAX_PLAUSIBLE    = 5000.0;

// ============================================================
//  EEPROM
// ============================================================
#define EEPROM_MAGIC    0x48594452UL
#define EEPROM_VERSION  4  // v4: nivel alto 45 cm y vaciado automatico hasta 42 cm
