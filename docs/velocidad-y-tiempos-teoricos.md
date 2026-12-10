# Velocidad y tiempos teóricos del ClearPath de R2D2

Referencia para el **CPM-SDSK-3432P-ELS**, con fuente IPC-5 de 75 VDC y resolución de mando de **6400 pulsos por vuelta del motor** en MSP. Teknic publica **2380 rpm** como máxima del modelo. Para un cambio de filtro, el mínimo depende también de cuánta masa hay que acelerar y detener. En el modelo de disco de R2D2, el límite ideal para **180° de reposo a reposo** es de aproximadamente **0,20 s de movimiento**, aun cuando a velocidad máxima bastarían 0,013 s para pasar por ese mismo arco. [Ficha Teknic y curva par–velocidad del modelo](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/) · [Análisis mecánico del proyecto, pág. 2](R2D2_analisis_termico_motor.pdf#page=2)

## Qué mover en el código para probar el motor solo

**La aceleración se elige.** El valor de arranque de 25600 pulsos/s² hace que el eje gane 240 rpm por cada segundo de rampa. Puedes subirlo para alcanzar antes la velocidad pedida o bajarlo para que arranque y frene más suavemente. HOME usa una rampa independiente de 6400 pulsos/s² (60 rpm/s).

En Arduino IDE abre **RuedaR2D2.ino** y busca `uint32_t VELOCIDAD_INICIO`. Ahí están juntas las cuatro variables del perfil, debajo de la tabla de posiciones y justo antes de los plazos de protección. Si editas sus valores iniciales, compila y carga el sketch. Para comparar perfiles sin recompilar, envía los comandos de la tabla con el eje en reposo. Los cambios por comando duran hasta el reinicio. [Bloque de configuración del sketch](../codigo/RuedaR2D2/RuedaR2D2.ino#L110-L113) · [Comandos por USB, TCP y MQTT](comandos.md)

| Variable real del sketch | Valor al encender | Comando equivalente en RAM | Qué cambia al moverla |
|---|---:|---|---|
| `VELOCIDAD_INICIO` | 1600 pulsos/s (15 rpm) | `VEL_INICIO 1600` | Tope de velocidad para buscar la marca DI-6. Subirlo puede acortar el barrido y aumenta la distancia recorrida al frenar después del flanco. |
| `VELOCIDAD` | 21333 pulsos/s (200 rpm) | `VEL 21333` | Tope entre filtros. Subirlo acorta un recorrido si hay distancia suficiente para acelerar; en uno corto el eje puede tener que frenar antes de alcanzar el tope. |
| `ACELERACION_INICIO` | 6400 pulsos/s² (60 rpm/s) | `ACEL_INICIO 6400` | Aceleración y frenado durante la búsqueda, incluida la corrección al flanco. |
| `ACELERACION` | 25600 pulsos/s² (240 rpm/s) | `ACEL 25600` | Pendiente de las rampas de arranque y frenado. Al duplicarla, llegar a una misma velocidad requiere la mitad de tiempo y aproximadamente el doble de par inercial para la misma carga. Afecta también al frenado controlado del sketch. |

### Cómo elegir una aceleración

Elige primero **qué velocidad quieres alcanzar** y **en cuántos segundos desde reposo**. Con la resolución del proyecto, `ACEL = (rpm deseadas / segundos de rampa) × 6400 / 60`. Por ejemplo, alcanzar **90 rpm en 1,5 s** da `ACEL 6400`; alcanzarlas en **0,75 s** da `ACEL 12800`. Ese tiempo corresponde solo a acelerar. Para llegar a 90 rpm y volver al reposo con la primera rampa se requieren **2,25 vueltas** en total; si solo ordenas una vuelta, el pico será de **60 rpm**.

### Prueba comparativa de banco

Con el motor sujeto, el freno operativo, la marca de HOME instalada y el eje sin rueda, conserva `VEL_INICIO 1600` y `ACEL_INICIO 6400`. Cada fila da dos comandos para el traslado: envía cada uno en su propia línea con Enter. La tabla está ordenada por el tiempo ideal de **1 → 8**, de menor a mayor. Los tiempos suponen salida y llegada en reposo; al cronometrar hasta la confirmación se suman habilitación, freno y asentamiento del servo.

| Perfil | Velocidad (pulsos/s) | Aceleración (pulsos/s²) | Tope (rpm) | Rampa (rpm/s) | Pico en 1 vuelta (rpm) | 1 → 2 (1 vuelta) | 1 → 8 (7 vueltas) |
|---|---|---|---:|---:|---:|---:|---:|
| Rápido de banco | `VEL 96000` | `ACEL 384000` | 900 | 3600 | 465 | 0,26 s | 0,72 s |
| 600 rpm | `VEL 64000` | `ACEL 256000` | 600 | 2400 | 379 | 0,32 s | 0,95 s |
| 450 rpm | `VEL 48000` | `ACEL 192000` | 450 | 1800 | 329 | 0,37 s | 1,18 s |
| 300 rpm | `VEL 32000` | `ACEL 128000` | 300 | 1200 | 268 | 0,45 s | 1,65 s |
| 240 rpm | `VEL 25600` | `ACEL 64000` | 240 | 600 | 190 | 0,63 s | 2,15 s |
| 180 rpm | `VEL 19200` | `ACEL 38400` | 180 | 360 | 147 | 0,82 s | 2,83 s |
| Perfil de arranque | `VEL 21333` | `ACEL 25600` | 200 | 240 | 120 | 1,00 s | 2,93 s |
| 120 rpm | `VEL 12800` | `ACEL 25600` | 120 | 240 | 120 | 1,00 s | 4,00 s |
| Rampa intermedia | `VEL 12800` | `ACEL 12800` | 120 | 120 | 85 | 1,41 s | 4,50 s |
| Rampa suave | `VEL 12800` | `ACEL 3200` | 120 | 30 | 42 | 2,83 s | 7,48 s |

**Por qué es factible en teoría la primera fila.** En el salto de siete vueltas, el motor acelera hasta 900 rpm en 0,25 s, mantiene esa velocidad durante unos 0,22 s y frena en 0,25 s. El pico queda por debajo de las 2380 rpm de catálogo. Con la inercia de rotor del modelo del proyecto (≈0,00021 kg·m²), la rampa requiere unos 0,08 N·m solo para acelerar el rotor. El freno liberado y el acoplamiento añaden inercia; la llegada real a ese ritmo queda por medir. Empieza las pruebas en **Perfil de arranque** y avanza hacia las filas superiores tras confirmar el recorrido corto. Para aislar el efecto de la aceleración, compara las tres últimas filas: las tres usan 120 rpm. [Análisis del proyecto](R2D2_analisis_termico_motor.pdf#page=2) · [Ficha y curva del motor](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/)

1. Envía `PERFIL` y anota la lectura inicial por pares: velocidad y aceleración de HOME, luego velocidad y aceleración entre filtros. Envía `H` y espera la confirmación del filtro 1.
2. Cronometra desde la orden `2` hasta `En posicion. Filtro 2`. Regresa con `1`. Repite el mismo trayecto con cada rampa. Con ACEL 3200 limita la prueba al recorrido corto. Con el perfil de arranque mide también las siete vueltas y comprueba el margen real frente a 6 s. Registra también vibración, ruido y cualquier falla de seguimiento o de llegada.
3. Si el eje oscila, el freno sigue sujetando o aparecen fallas, interrumpe la prueba y revisa la causa antes de aumentar la consigna. Para volver al perfil inicial envía, en líneas separadas, `VEL_INICIO 1600`, `VEL 21333`, `ACEL 25600` y `ACEL_INICIO 6400`; verifica `PERFIL VEL_INICIO=1600 ACEL_INICIO=6400 VEL=21333 ACEL=25600`.

**Dos ejemplos de límites distintos.** Si reduces `VEL` a 3200 pulsos/s (30 rpm), siete vueltas ya requieren **al menos 14 s** incluso sin rampas: el plazo de 6 s para un cambio vencerá. En el extremo rápido, pedir **180° en 0,20 s** con la rueda montada exigiría unos **4,98 N·m** para el disco ideal y **9,88 N·m** para la masa concentrada en el borde. Ambos superan el pico de catálogo de **4,93 N·m**, aun antes de sumar pérdidas. Ese caso sirve para descartar una consigna. El perfil de trabajo con filtros se determina con la carga instalada, su entonación y mediciones de llegada. [Modelo de la rueda montada](#qué-cambia-al-montar-la-rueda) · [Curva del motor](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/)

## Qué velocidad permite cada parte del sistema

| Elemento | Dato documentado o configurado | Consecuencia a 6400 pulsos/vuelta |
|---|---|---|
| Motor ClearPath | 2380 rpm máximas de catálogo, 698 oz·in de par pico (≈4,93 N·m). Teknic ofrece curvas según tensión y enfriamiento. | Alcanzar 2380 rpm requiere unos 253 867 pulsos/s. El par disponible para acelerar depende de las rpm y de la tensión. |
| Entrada Step + Direction del motor | Hasta 667 kHz con ciclo de trabajo de 50 % | La entrada admite la frecuencia calculada. |
| ClearCore en el modo del proyecto | `CLOCK_RATE_NORMAL`, 500 kHz, pulso de 1 µs | Techo de mando de **4687,5 rpm** de generación de pulsos (el motor tiene un máximo de catálogo de 2380 rpm). Teknic advierte que el modo de 2 MHz puede causar errores con ClearPath. |
| Programa de banco | `VEL = 21333`, `ACEL = 25600`, `VEL_INICIO = 1600` | **200 rpm** en traslados, **240 rpm/s** de aceleración y **15 rpm** en HOME. Por USB, TCP o MQTT, el máximo configurable de velocidad es 253 866 pulsos/s (≈2380 rpm). |

Fuentes de las especificaciones y de la configuración local. [Ficha del motor, seleccionar 75 VDC y sin reductora](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/) · [Manual ClearPath, pág. 151](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=151) · [Frecuencias y advertencia de Teknic para ClearCore](https://teknic-inc.github.io/ClearCore-library/_motor_driver_main.html) · [Sketch](../codigo/RuedaR2D2/RuedaR2D2.ino) · [Puente MQTT](../MQTT/puente.py)

**Piso por velocidad.** A 2380 rpm, atravesar 45°, 180°, una vuelta o siete vueltas tomaría respectivamente **3,15 ms, 12,61 ms, 25,21 ms y 176,47 ms**, si el eje ya estuviera a esa velocidad en todo el tramo. Para estimar una selección de filtro hay que incorporar las dos rampas y el asentamiento.

## Equivalencias para editar el sketch

Con MSP en 6400 pulsos/vuelta, multiplica las rpm del eje por 6400 y divide entre 60. Escribe el resultado entero en `VELOCIDAD_INICIO` (HOME) o `VELOCIDAD` (traslados). Para probar el mismo valor en RAM usa `VEL_INICIO` o `VEL`, respectivamente.

| rpm | pulsos/s | rpm | pulsos/s | rpm | pulsos/s | rpm | pulsos/s | rpm | pulsos/s |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 15 | 1 600 | 30 | 3 200 | 60 | 6 400 | 90 | 9 600 | 120 | 12 800 |
| 200 | 21 333 | 250 | 26 666 | 300 | 32 000 | 600 | 64 000 | 900 | 96 000 |
| 1200 | 128 000 | 1500 | 160 000 | 1800 | 192 000 | 2100 | 224 000 | 2380 | 253 866 |

En banco, HOME usa **15 rpm** y los traslados hasta **200 rpm**. Las **2380 rpm** corresponden al máximo de catálogo del motor. Las equivalencias se redondean hacia abajo al pulso/s entero, igual que en el sketch.

Al pasar de 60 a 90 rpm con la misma rampa de 60 rpm/s, el traslado de siete vueltas baja de 8,00 a 6,17 s de movimiento. En una vuelta el eje alcanza justo 60 rpm antes de frenar y tarda 2,00 s con ambos topes. La velocidad máxima efectiva en cada cambio depende de la distancia y de la aceleración.

## Perfiles de mando para comparar

Tiempos de **trayectoria en segundos**, con salida y llegada a velocidad cero y rampas simétricas. Las dos primeras columnas de tiempos corresponden a una rueda de ocho filtros equidistantes con acoplamiento directo 1:1. Las dos últimas reproducen el banco actual, donde dos filtros vecinos están separados por una vuelta del motor y el mayor salto por siete. Para otra transmisión, multiplica las vueltas de rueda por las vueltas de motor por vuelta de rueda.

| VEL (pulsos/s) | ACEL (pulsos/s²) | Tope (rpm) | Rueda 45° (s) | Rueda 180° (s) | Banco 1 vuelta (s) | Banco 7 vueltas (s) |
|---:|---:|---:|---:|---:|---:|---:|
| 9600 | 6400 | 90 | 0,707 | 1,414 | 2,000 | 6,167 |
| 32000 | 6400 | 300 | 0,707 | 1,414 | 2,000 | 5,292 |
| 21333 | 25600 | 200 | 0,354 | 0,707 | 1,000 | 2,933 |
| 32000 | 64000 | 300 | 0,224 | 0,447 | 0,632 | 1,900 |
| 64000 | 128000 | 600 | 0,158 | 0,316 | 0,447 | 1,200 |

La tercera fila reproduce el sketch. La segunda, comparada con la primera, aísla el efecto de subir solo la velocidad. El cambio de 45° mantiene el mismo tiempo porque el eje debe empezar a frenar antes de alcanzar siquiera el tope de 90 rpm. Las tres filas siguientes comparan rampas más rápidas. Por ejemplo, **21 333 / 25 600** daría **2,933 s** para las siete vueltas y **0,354 s** para 45°. Son consignas para evaluar según la inercia y el par disponible.

**Cómo recalcular.** Para una distancia absoluta `D` en pulsos, velocidad máxima `V` en pulsos/s y aceleración `A` en pulsos/s²:

- Si `D ≤ V²/A`, el perfil es triangular. El pico real es `√(A·D)` y el tiempo es `2√(D/A)`.
- Si `D > V²/A`, el eje alcanza el tope y mantiene velocidad parte del trayecto. El tiempo es `D/V + V/A`.
- Para pedir un tiempo triangular concreto `T`, calcula `V_pico = 2D/T` y `A = 4D/T²`. Convierte la velocidad a rpm mediante `60·V/6400`.

## Qué cambia al montar la rueda

El análisis local supone 2 kg, 25 cm de diámetro, eje directo y rueda balanceada. Sumando el rotor, estima **J = 0,015835 kg·m²** para un disco y **0,031460 kg·m²** si la masa se concentra en el borde. Para 180° (`D = 3200` pulsos), estos son los parámetros de un movimiento triangular y el par inercial necesario. Los valores de mando están redondeados. [Hipótesis y resultados mecánicos, págs. 1–2](R2D2_analisis_termico_motor.pdf#page=2)

| Tiempo objetivo (s) | VEL pico (pulsos/s) | ACEL (pulsos/s²) | Pico (rpm) | Par disco (N·m) | Par aro (N·m) |
|---:|---:|---:|---:|---:|---:|
| 0,500 | 12800 | 51200 | 120 | 0,796 | 1,581 |
| 0,300 | 21334 | 142222 | 200 | 2,211 | 4,393 |
| 0,200 | 32000 | 320000 | 300 | 4,975 | 9,883 |
| 0,100 | 64000 | 1280000 | 600 | 19,899 | 39,534 |

A **0,30 s**, el disco requiere unos **2,21 N·m** y el aro **4,39 N·m** hasta un pico de 200 rpm. A **0,20 s**, incluso el disco exige más que el pico de catálogo. Para valorar un perfil, comprueba la curva **a 75 V** en todo el intervalo de rpm, el par RMS si se repiten los movimientos, y la inercia adicional del freno y del acoplamiento. [Curva del CPM-SDSK-3432P-ELS](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/)

Si se conceden **4,9 N·m constantes** para acelerar y frenar, sin fricción ni pérdidas, el piso ideal es `T = 2√(J·θ/τ)` con θ en radianes. Para **45°** resulta **0,101 s con disco / 0,142 s con aro**. Para **180°**, **0,202 s / 0,284 s**. Son cotas optimistas. El mínimo alcanzable con filtros montados exige conocer la inercia real, la curva de par y la tolerancia de posición requerida en el haz.

## Tiempo hasta «En posicion» y ajustes futuros

Con `USAR_FRENO = false` se omiten los 30 ms de liberación y 20 ms de aplicación incluidos en la estimación siguiente; se mantienen las esperas de estabilidad HLFB.

- **Cambio de filtro.** A la trayectoria se suman habilitación, liberación del freno (espera de 30 ms), confirmación HLFB y aplicación del freno (20 ms). El firmware también exige estabilidad durante la preparación y la llegada. Para presupuestar el ciclo cuenta unos **0,11 s adicionales** en condiciones favorables, más cualquier demora real del servo. Por ejemplo, 0,30 s de trayectoria dejarían un ciclo del orden de **0,41 s o mayor**. La protección actual vence a los **6 s** desde el inicio de la maniobra. [Secuencia del firmware](../codigo/RuedaR2D2/RuedaR2D2.ino)
- **HOME.** Con la aceleración de HOME de 6400 pulsos/s², un barrido completo de 1,1 vueltas (7040 pulsos) tomaría **4,65 s a 1600 pulsos/s** o **2,70 s a 3200 pulsos/s**. El flanco puede llegar antes. La duración total depende además del retroceso si DI-6 arranca activa, la parada y el retorno al flanco. Duplicar la velocidad cuadruplica la distancia ideal de frenado, de **200 a 800 pulsos** en este ejemplo. Conviene medir la repetibilidad del cero por separado. El plazo de HOME es **10 s**. [Rutina y comandos](comandos.md)
- **Dónde cambiarlo en el futuro.** En el sketch, `VELOCIDAD` gobierna traslados, `VELOCIDAD_INICIO` gobierna HOME y `ACELERACION` gobierna la rampa entre filtros y `ACELERACION_INICIO` la de HOME. Puedes probar `VEL 32000` (300 rpm) directamente por USB, TCP o MQTT y comprobar el ajuste con `PERFIL`. El firmware calcula el techo de velocidad como el menor entre 500 000 pulsos/s y la frecuencia correspondiente a 2380 rpm para `PULSOS_MOTOR`. La aceleración usa su propio rango de entrada de 32 bits sin signo. Los tiempos calculados se verifican midiendo desde la orden hasta la respuesta de llegada y comprobando el centrado óptico. [Código ClearCore](../codigo/RuedaR2D2/RuedaR2D2.ino) · [Código MQTT](../MQTT/puente.py)
