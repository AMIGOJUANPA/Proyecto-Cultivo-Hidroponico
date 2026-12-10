# Pruebas de componentes

Sketchs independientes para verificar cada componente del sistema **antes** de conectar la bomba real o cargar el firmware completo. No sustituyen a `hidroponia_mega`; sirven para validar cableado, pines, niveles lógicos y calibración básica.

Monitor serial: **9600 baudios**.

## Mapa de pines usado

Estos sketchs usan el mapa **confirmado en diciembre de 2026**, el mismo que `firmware/hidroponia_mega/config.h` (`PIN_MAP 2`):

| Función | Pin |
|---------|-----|
| HC-SR04 TRIG / ECHO | D48 / D46 |
| DS18B20 DATA | D4 |
| Relé IN | D44 |
| Buzzer / LED | D7 / D8 |
| Flotador bajo / alto | D9 / D10 |
| LCD SDA / SCL | D20 / D21 |
| Switch de seguridad (apaga todo) | D14 |
| Flow switch | D23 |
| EC/TDS OUT | A0 |

Si tu cableado físico usa otro mapa, cambia las constantes al inicio de cada sketch **antes** de cargarlo. El `README.md` de la raíz debe mantenerse sincronizado con `config.h`; si no coinciden, prevalece el mapa que esté realmente cableado.

> **Mapa confirmado (diciembre 2026):** D48/D46 (HC-SR04), D4 (DS18B20), D44 (relé), D20/D21 (LCD), A0 (EC/TDS). El firmware principal y estos sketchs usan ese mapa. Los mapas anteriores quedan en `config.h` como `PIN_MAP 1` y `PIN_MAP 0`, pero el cableado real es el de la tabla. La prueba de relé se hace con la bomba desconectada y verifica clic, LED y estado de D44.

## Seguridad antes de empezar

1. **La bomba es de 120 V AC.** No uses la prueba de relé con la bomba conectada ni pruebes la red en protoboard. El diseño de 12 V DC no aplica.
2. **La prueba de relé se hace con la bomba y los 120 V AC desconectados.** Verifica el clic, el LED del módulo y el estado de D44. Nunca conectes 120 V AC a la protoboard.
3. **No alimentes la bomba desde el Arduino.** El relé solo conmuta; la potencia va por su propia fuente y cables.
4. **Masa común:** Arduino GND, sensores GND, módulo TDS GND y módulo relé GND deben compartir referencia. La corriente de la bomba no debe circular por el cable de GND de los sensores.
5. **D4 compartido:** si el módulo TDS está conectado entre D4 y la DS18B20, prueba primero la DS18B20 **sin** el módulo. Si falla con el módulo conectado, usa una segunda DS18B20 directa a D4.
6. **TDS:** “corriente del toma” describe la alimentación del módulo, no la excitación de la sonda. Esta prueba mide la salida; para saber si la sonda recibe AC o DC hay que medir entre electrodos con multímetro/osciloscopio.
7. **Flotadores y flow switch:** estas entradas son solo de lectura. El lazo de seguridad NC con relé cableado es independiente y debe probarse con la bomba desconectada.

## Orden recomendado

| # | Sketch | Pines | Verifica |
|---|--------|-------|----------|
| 00 | `00_i2c_scan` | D20 SDA, D21 SCL | Bus I2C y dirección del backpack LCD. |
| 01 | `01_lcd` | D20, D21 | LCD, contraste, backlight y filas/columnas. |
| 02 | `02_hcsr04` | D48 TRIG, D46 ECHO | Distancia, eco válido y estabilidad. |
| 03 | `03_ds18b20` | D4 | Bus 1-Wire, ROM y temperatura. |
| 04 | `04_tds_ec` | A0 | Salida analógica y EC estimada (módulo siempre a 5 V en PIN_MAP 2). |
| 05 | `05_rele` | D44, D20/D21 | LCD, estado de D44, clic/LED y 20 ciclos. |
| 06 | `06_buzzer_led` | D7, D8 | Buzzer y LED de alarma. |
| 07 | `07_flotadores_flow` | D9, D10, D23 | Entradas digitales de nivel y caudal. |
| 08 | `08_boton_reset` | D14 | Pulsador, debounce y umbral de 2 s. |
| 10 | `10_lcd_layout` | D20, D21 | El formato de 4 filas del firmware (`[prox] IDLE`, `niv`, `T | EC`, `bomba`). |

## Prueba 05: relé

La LCD muestra el estado del relé y el nivel real de D44. Si no tienes LCD, el monitor serial muestra lo mismo.

| Comando | Acción |
|---------|--------|
| `S` | 20 ciclos OFF/ON |
| `1` | Relé ON manual |
| `0` | Relé OFF manual |
| `X` | Detener y OFF |
| `L` | Cambiar lógica activo en bajo / activo en alto |
| `P` | Cambiar pin del relé: D44 → D13 → D11 → D6 |
| `D` | Diagnóstico de cableado |
| `?` | Ayuda |

Con la bomba desconectada, verifica:

1. Al enviar `1`, el LED del módulo debe cambiar y debe oírse un clic.
2. Al enviar `0`, debe volver al estado de reposo.
3. La LCD debe mostrar `RELE:ON`/`RELE:OFF` y el nivel del pin (`HIGH`/`LOW`) según la lógica.

Si el módulo nunca reacciona, envía `L` y vuelve a probar `1`/`0`: hay módulos activos en bajo y otros activos en alto. La LCD muestra la lógica actual como `L:BAJO` o `L:ALTO`.

Si al tocar `IN` a mano contra `GND` o `5 V` el relé sí hace clic, pero con el sketch no, el problema está en el pin o en el cable, no en el módulo. En ese caso envía `P` y mueve el cable `IN` al pin que indica el monitor serial (D13, luego D11) y repite `1`/`0`.

Esta prueba **no detecta automáticamente** si el contacto interno se pegó o no cerró, porque no usa una entrada de retroalimentación. Para comprobar el contacto, con la bomba y los 120 V AC desconectados, mide continuidad entre `COM` y `NO` con el relé activado: debe cerrar. Si no cierra, el módulo o el contacto están fallando.

## Compilar y cargar

Con Arduino CLI:

```powershell
arduino-cli compile --fqbn arduino:avr:mega firmware/tests/00_i2c_scan
arduino-cli upload -p COM3 --fqbn arduino:avr:mega firmware/tests/00_i2c_scan
```

Cambia `COM3` por el puerto real. Para cada prueba, reemplaza la carpeta. Si usas Arduino IDE, abre el `.ino` de la carpeta, selecciona **Arduino Mega or Mega 2560** y el puerto, y carga.

`01_lcd` y `05_rele` necesitan `LiquidCrystal I2C`; `03_ds18b20` necesita `OneWire` y `DallasTemperature`. Las demás usan únicamente el core de Arduino.

## Criterios de aceptación

| Prueba | Pasa si… | Falla típica |
|--------|----------|--------------|
| 00 I2C | Aparece `0x27` o `0x3F`. | Sin dirección: SDA/SCL invertidos, sin 5 V, sin GND o backpack defectuoso. |
| 01 LCD | Se leen las 4 líneas sin caracteres basura. | Contraste, dirección equivocada o backpack de 16x2 configurado como 20x4. |
| 02 HC-SR04 | Distancia estable y coherente con una regla; sin ecos de 0 cm. | Eco perdido, cable largo, superficie con espuma o sensor alimentado a 3,3 V. |
| 03 DS18B20 | Aparece una ROM y temperatura entre −55 y 125 °C, sin −127 ni 85. | D4 sin pull-up, sonda desconectada, bus compartido con el TDS. |
| 04 TDS | A0 entrega lectura estable en solución (y cambia si la sonda entra/sale). | Sonda seca/desconectada, referencia equivocada (`USE_2V56`), módulo sin 5 V/GND o salida > referencia. |
| 05 Relé | LCD muestra el cambio de D44, el módulo hace clic/cambia LED y 20 ciclos sin fallar. | Módulo sin 5 V/GND, `IN` mal conectado, lógica invertida o módulo dañado. |
| 06 Buzzer/LED | LED enciende y buzzer suena con el patrón pedido. | Buzzer pasivo configurado como activo, polaridad o transistor mal cableado. |
| 07 Flotadores/flow | El estado cambia al accionar el contacto, sin rebotes. | Contacto NC/NO equivocado, falta de pull-up o cable roto. |
| 08 Reset | Muestra pulsación y “RESET VALIDO” a los 2 s. | Botón entre VCC y pin, falta de GND o pin equivocado. |

## Estado de compilación

Los 9 sketchs compilan sin errores con Arduino CLI 1.5.1, core `arduino:avr` 1.8.8 y placa `arduino:avr:mega`:

| Sketch | Flash | RAM global |
|--------|------:|-----------:|
| 00_i2c_scan | 5 032 B (1 %) | 404 B (4 %) |
| 01_lcd | 6 632 B (2 %) | 441 B (5 %) |
| 02_hcsr04 | 5 898 B (2 %) | 200 B (2 %) |
| 03_ds18b20 | 8 126 B (3 %) | 245 B (2 %) |
| 04_tds_ec | 5 090 B (2 %) | 212 B (2 %) |
| 05_rele | 10 884 B (4 %) | 654 B (7 %) |
| 06_buzzer_led | 3 582 B (1 %) | 194 B (2 %) |
| 07_flotadores_flow | 3 694 B (1 %) | 219 B (2 %) |
| 08_boton_reset | 3 726 B (1 %) | 203 B (2 %) |

## Registro de resultados

Anota fecha, resultado y observaciones:

| Prueba | Fecha | Resultado | Observaciones |
|--------|-------|-----------|---------------|
| 00 I2C | | | |
| 01 LCD | | | |
| 02 HC-SR04 | | | |
| 03 DS18B20 | | | |
| 04 TDS/EC | | | |
| 05 Relé | | | |
| 06 Buzzer/LED | | | |
| 07 Flotadores/flow | | | |
| 08 Reset | | | |

## Después de las pruebas

1. Corrige el cableado y vuelve a probar el componente afectado.
2. Carga `hidroponia_mega` solo cuando las pruebas 02–05 pasen.
3. Mantén la bomba desconectada hasta verificar el relé y el lazo de seguridad.
4. Sin flotadores, el sistema sigue siendo un prototipo y no debe operar sin supervisión.
