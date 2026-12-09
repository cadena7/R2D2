# Velocidad y tiempos teóricos del ClearPath de R2D2

Referencia para el **CPM-SDSK-3432P-ELS**, con fuente IPC-5 de 75 VDC y resolución de mando de **12 800 pulsos por vuelta del motor** en MSP. Teknic publica **2380 rpm** como máxima del modelo. Para un cambio de filtro, el mínimo depende también de cuánta masa hay que acelerar y detener. En el modelo de disco de R2D2, el límite ideal para **180° de reposo a reposo** es de aproximadamente **0,20 s de movimiento**, aun cuando a velocidad máxima bastarían 0,013 s para pasar por ese mismo arco. [Ficha Teknic y curva par–velocidad del modelo](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/) · [Análisis mecánico del proyecto, pág. 2](../../Componentes/R2D2_analisis_termico_motor.pdf#page=2)

## Qué velocidad permite cada parte del sistema

| Elemento | Dato documentado o configurado | Consecuencia a 12 800 pulsos/vuelta |
|---|---|---|
| Motor ClearPath | 2380 rpm máximas de catálogo, 698 oz·in de par pico (≈4,93 N·m). Teknic ofrece curvas según tensión y enfriamiento. | Alcanzar 2380 rpm requiere unos 507 733 pulsos/s. El par disponible para acelerar depende de las rpm y de la tensión. |
| Entrada Step + Direction del motor | Hasta 667 kHz con ciclo de trabajo de 50 % | La entrada admite la frecuencia calculada. |
| ClearCore en el modo del proyecto | `CLOCK_RATE_NORMAL`, 500 kHz, pulso de 1 µs | Techo de mando de **2343,75 rpm**. Teknic advierte que el modo de 2 MHz puede causar errores con ClearPath. |
| Programa de banco | `VEL = 12800`, `ACEL = 12800`, `VEL_INICIO = 3200` | **60 rpm** en traslados, **60 rpm/s** de aceleración y **15 rpm** en HOME. El intérprete y el puente MQTT aceptan hasta 12 800 por parámetro. |

Fuentes de las especificaciones y de la configuración local. [Ficha del motor, seleccionar 75 VDC y sin reductora](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/) · [Manual ClearPath, pág. 151](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=151) · [Frecuencias y advertencia de Teknic para ClearCore](https://teknic-inc.github.io/ClearCore-library/_motor_driver_main.html) · [Sketch](../codigo/RuedaR2D2/RuedaR2D2.ino) · [Puente MQTT](../MQTT/puente.py)

**Piso por velocidad.** A 2343,75 rpm, atravesar 45°, 180°, una vuelta o siete vueltas tomaría respectivamente **3,2 ms, 12,8 ms, 25,6 ms y 179,2 ms**, si el eje ya estuviera a esa velocidad en todo el tramo. Para estimar una selección de filtro hay que incorporar las dos rampas y el asentamiento.

## Perfiles de mando para comparar

Tiempos de **trayectoria en segundos**, con salida y llegada a velocidad cero y rampas simétricas. Las dos primeras columnas de tiempos corresponden a una rueda de ocho filtros equidistantes con acoplamiento directo 1:1. Las dos últimas reproducen el banco actual, donde dos filtros vecinos están separados por una vuelta del motor y el mayor salto por siete. Para otra transmisión, multiplica las vueltas de rueda por las vueltas de motor por vuelta de rueda.

| VEL (pulsos/s) | ACEL (pulsos/s²) | Tope (rpm) | Rueda 45° (s) | Rueda 180° (s) | Banco 1 vuelta (s) | Banco 7 vueltas (s) |
|---:|---:|---:|---:|---:|---:|---:|
| 12800 | 12800 | 60 | 0,707 | 1,414 | 2,000 | 8,000 |
| 64000 | 12800 | 300 | 0,707 | 1,414 | 2,000 | 5,292 |
| 25600 | 51200 | 120 | 0,354 | 0,707 | 1,000 | 4,000 |
| 64000 | 128000 | 300 | 0,224 | 0,447 | 0,632 | 1,900 |
| 128000 | 256000 | 600 | 0,158 | 0,316 | 0,447 | 1,200 |

La primera fila reproduce el sketch. La segunda aísla el efecto de subir solo la velocidad. El cambio de 45° mantiene el mismo tiempo porque el eje debe empezar a frenar antes de alcanzar siquiera el tope inicial. Las tres filas siguientes comparan rampas más rápidas. Por ejemplo, **25 600 / 51 200** daría **4 s** para las siete vueltas y **0,354 s** para 45°. Son consignas para evaluar según la inercia y el par disponible.

**Cómo recalcular.** Para una distancia absoluta `D` en pulsos, velocidad máxima `V` en pulsos/s y aceleración `A` en pulsos/s²:

- Si `D ≤ V²/A`, el perfil es triangular. El pico real es `√(A·D)` y el tiempo es `2√(D/A)`.
- Si `D > V²/A`, el eje alcanza el tope y mantiene velocidad parte del trayecto. El tiempo es `D/V + V/A`.
- Para pedir un tiempo triangular concreto `T`, calcula `V_pico = 2D/T` y `A = 4D/T²`. Convierte la velocidad a rpm mediante `60·V/12800`.

## Qué cambia al montar la rueda

El análisis local supone 2 kg, 25 cm de diámetro, eje directo y rueda balanceada. Sumando el rotor, estima **J = 0,015835 kg·m²** para un disco y **0,031460 kg·m²** si la masa se concentra en el borde. Para 180° (`D = 6400` pulsos), estos son los parámetros de un movimiento triangular y el par inercial necesario. Los valores de mando están redondeados. [Hipótesis y resultados mecánicos, págs. 1–2](../../Componentes/R2D2_analisis_termico_motor.pdf#page=2)

| Tiempo objetivo (s) | VEL pico (pulsos/s) | ACEL (pulsos/s²) | Pico (rpm) | Par disco (N·m) | Par aro (N·m) |
|---:|---:|---:|---:|---:|---:|
| 0,500 | 25600 | 102400 | 120 | 0,796 | 1,581 |
| 0,300 | 42667 | 284444 | 200 | 2,211 | 4,393 |
| 0,200 | 64000 | 640000 | 300 | 4,975 | 9,883 |
| 0,100 | 128000 | 2560000 | 600 | 19,899 | 39,534 |

A **0,30 s**, el disco requiere unos **2,21 N·m** y el aro **4,39 N·m** hasta un pico de 200 rpm. A **0,20 s**, incluso el disco exige más que el pico de catálogo. Para valorar un perfil, comprueba la curva **a 75 V** en todo el intervalo de rpm, el par RMS si se repiten los movimientos, y la inercia adicional del freno y del acoplamiento. [Curva del CPM-SDSK-3432P-ELS](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/)

Si se conceden **4,9 N·m constantes** para acelerar y frenar, sin fricción ni pérdidas, el piso ideal es `T = 2√(J·θ/τ)` con θ en radianes. Para **45°** resulta **0,101 s con disco / 0,142 s con aro**. Para **180°**, **0,202 s / 0,284 s**. Son cotas optimistas. El mínimo alcanzable con filtros montados exige conocer la inercia real, la curva de par y la tolerancia de posición requerida en el haz.

## Tiempo hasta «En posicion» y ajustes futuros

- **Cambio de filtro.** A la trayectoria se suman habilitación, liberación del freno (espera de 30 ms), confirmación HLFB y aplicación del freno (20 ms). El firmware también exige estabilidad durante la preparación y la llegada. Para presupuestar el ciclo cuenta unos **0,11 s adicionales** en condiciones favorables, más cualquier demora real del servo. Por ejemplo, 0,30 s de trayectoria dejarían un ciclo del orden de **0,41 s o mayor**. La protección actual vence a los **10 s** desde el inicio de la maniobra. [Secuencia del firmware](../codigo/RuedaR2D2/RuedaR2D2.ino)
- **HOME.** Con la aceleración actual de 12 800 pulsos/s², un barrido completo de 1,1 vueltas (14 080 pulsos) tomaría **4,65 s a 3200 pulsos/s** o **2,70 s a 6400 pulsos/s**. El flanco puede llegar antes. La duración total depende además del retroceso si DI-6 arranca activa, la parada y el retorno al flanco. Duplicar la velocidad cuadruplica la distancia ideal de frenado, de **400 a 1600 pulsos** en este ejemplo. Conviene medir la repetibilidad del cero por separado. El plazo de HOME es **20 s**. [Rutina y comandos](comandos.md)
- **Dónde cambiarlo en el futuro.** En el sketch, `VELOCIDAD` gobierna traslados, `VELOCIDAD_INICIO` gobierna HOME y `ACELERACION` afecta ambos. Si quieres enviar por USB/TCP/MQTT valores mayores de 12 800, ajusta también la validación en `ejecutarLinea()` y en `Puente.recibir()`, incluido el máximo de cinco dígitos para valores de seis cifras. Conservar las unidades y los límites por parámetro permite comparar el perfil solicitado con `PERFIL`. Los tiempos calculados se verifican midiendo desde la orden hasta la respuesta de llegada y comprobando el centrado óptico. [Código ClearCore](../codigo/RuedaR2D2/RuedaR2D2.ino) · [Código MQTT](../MQTT/puente.py)
