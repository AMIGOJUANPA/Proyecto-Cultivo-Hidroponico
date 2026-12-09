# Sistema hidropónico de recirculación — Arduino MEGA 2560

## Estado del diseño

| Elemento | Confirmado | Implicación |
|----------|-----------|-------------|
| Arduino MEGA 2560 + protoboard | Sí | Prototipo, no PCB final. |
| Sensor HC-SR04 | Sí | Nivel del reservorio. No es sensor de seguridad. |
| LCD | I2C con backpack | D20/D21. |
| Temperatura | DS18B20 de 3 cables | D4 con pull-up 4,7 kΩ. |
| Bomba | **120 V AC confirmada** | Relé en D44 conmuta la línea; el Arduino nunca la alimenta. Falta corriente nominal y de arranque del motor. |
| Módulo de relé | JQC3F-05VDC-C, 1 canal, LED verde/rojo | Entrada VCC/GND/IN y contactos NO/COM/NC. Bobina 5 V DC. Verificar nivel activo, capacidad de contacto y que conmute la bomba (no el TDS). |
| EC/TDS | TDS Meter V1.0, salida 0–2,3 V | Confirmar alimentación del módulo y si la sonda recibe AC o DC. |
| Flotadores | **No instalados** | El relé principal no es una protección independiente. Se recomiendan 2 SPDT: bajo en reservorio, alto en mesa/canal. |
| DS18B20 | D4 va al módulo TDS y de ahí a la sonda | Verificar si el bus 1-Wire se comparte sin conflicto; si no, usar una segunda sonda directa a D4. |

## Mapa de pines final

| Pin | Función | Condición |
|-----|---------|-----------|
| D48 | HC-SR04 Sensor Ultrasonido TRIG | Directo. |
| D46 | HC-SR04 Sensor Ultrasonido ECHO | 1 kΩ serie opcional; 100 pF a GND si el cable es largo. |
| D4 | DS18B20 DATA | Pull-up 4,7 kΩ a 5 V. |
| D44 | Relé IN | 10 kΩ a 5 V si es activo bajo; a GND si es activo alto. |
| D20 | LCD SDA | I2C. |
| D21 | LCD SCL | I2C. |
| A0 | EC/TDS OUT | 1 kΩ serie + 100 nF a GND. Referencia 2,56 V o 5 V según módulo. |
| A1 | Reserva analógica | Libre. |
| A2 | Reserva | Libre al usar DS18B20. |
| D7 / D8 | Buzzer / LED de alarma | Opcionales, no incluidos en el mapa confirmado. |
| D9 / D10 | Flotador bajo / alto | Opcionales (`USE_FLOATS 0`). |
| D14 / D23 | Switch de seguridad (apaga todo) / flow switch | D14 = TX3: no usar Serial3. Switch a GND con pull-up interno; al activarse corta el riego. |

> **Mapa confirmado (diciembre 2026).** El firmware usa `PIN_MAP 2` en `config.h`. Los mapas anteriores (D30/D31/D2/D6 y D2/D3/D4/D5/D6) quedan seleccionables con `PIN_MAP 1` y `PIN_MAP 0`, pero el cableado real es el de esta tabla. El relé se movió de D13 a **D44** porque D13 comparte el LED integrado de la placa y no activaba el módulo de forma fiable; D44 es una salida digital limpia.

## Decisiones críticas

1. **La bomba es de 120 V AC.** El relé solo conmuta la línea; el Arduino nunca la alimenta. Se necesita un contacto apto para la corriente de arranque del motor, breaker/RCD, tierra y caja cerrada; **nada de protoboard**. Falta medir la corriente nominal y de arranque para elegir el contacto y el calibre del cable.
3. **TDS Meter V1.0.** “Se conecta a la corriente del toma” describe la alimentación del módulo, no la excitación de la sonda. Si es un clon del DFRobot SEN0244, puede tener excitación AC y entrada para DS18B20; si es una versión DC, la sonda se polariza. Hay que medir la sonda en AC/DC. No compartas el mismo DS18B20 entre el módulo TDS y el Arduino sin verificar el bus: usa dos sondas o deja que el módulo compense.
4. **Relé JQC-3FF-S-Z.** Es un relé de bobina de 5 V, contacto SPDT. El módulo suele ser activo en bajo. Verifica si tiene jumper JD-VCC y si la masa del opto está realmente separada. El contacto del relé es la barrera de conmutación, no de seguridad.
5. **DS18B20.** D4 va al módulo TDS y de ahí a la sonda. Si el módulo maneja el bus o carga el dato con otra pull-up, el Arduino no podrá leerla. Verifica el bus; si hay duda, añade una segunda sonda DS18B20 directa a D4.

## Archivos

- `docs/01_revision_pines.md` — validación y correcciones del mapa de pines.
- `docs/02_diagrama_conexiones.md` — diagramas ASCII de control y potencia para bomba de 120 V AC.
- `docs/03_lista_materiales.md` — lista de materiales adicional.
- `docs/04_firmware_estructura.md` — pseudocódigo, máquina de estados y estructura del sketch.
- `docs/05_calibracion.md` — calibración de HC-SR04, EC/TDS, DS18B20 y pruebas de seguridad.
- `docs/06_riesgos.md` — riesgos y mitigaciones.
- `docs/07_revision_firmware.md` — compilación, correcciones aplicadas, variantes y pendientes.
- `firmware/README.md` — cómo compilar y cargar el sketch.
- `firmware/hidroponia_mega/` — sketch parametrizable.
- `firmware/tests/` — pruebas independientes por componente.

## Pruebas por componente

`firmware/tests/` contiene 9 sketchs independientes: escáner I2C, LCD, HC-SR04, DS18B20, TDS/EC, relé, buzzer/LED, flotadores/flow y botón de reset. Todos compilan para Mega 2560. Cableado, comandos y criterios de aceptación en `firmware/tests/README.md`.

> La prueba de relé se hace con la bomba y los 120 V AC desconectados. Verifica clic, LED del módulo y estado de D44; no conectes nada de red a la protoboard.

## Próximos pasos

1. Medir la **corriente nominal y de arranque** de la bomba de 120 V AC.
2. Elegir un **contacto o contactor apto para motor** y armar la etapa de potencia con breaker/RCD, tierra y caja cerrada; nada de protoboard.
3. Confirmar el **modelo exacto del TDS Meter V1.0** y medir si la sonda recibe AC o DC.
4. Verificar el **bus D4 compartido** entre el módulo TDS y la DS18B20; si hay contención, usar una segunda sonda.
5. Decidir si se instalan los **dos flotadores SPDT** y el relé de seguridad.
6. Calibrar el HC-SR04 con el reservorio real.
7. Calibrar EC/TDS con solución patrón a 25 °C.
