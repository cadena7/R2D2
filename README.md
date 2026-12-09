# R2D2 · Puesta en marcha de la rueda de ocho filtros

**Son dos USB y dos tareas independientes.** Primero configura el servo ClearPath desde Windows con MSP. Después carga el programa de la rueda al ClearCore desde Arduino IDE. Durante la operación, el ClearCore manda los movimientos al motor por el cable de control de ocho pines. Ambos equipos conservan su configuración al desconectar la PC.

| Tarea | Desde la PC hacia | Cable de datos | Qué queda en el equipo |
|---|---|---|---|
| Configurar y diagnosticar el servo | Puerto Micro-B trasero del ClearPath | USB A a Micro-B, `CPM-CABLE-USB-120`, incluido en la cotización | Modo de mando, resolución de entrada, ajuste del lazo y configuración de HLFB |
| Programar y ver mensajes | Puerto USB tipo B del ClearCore | Cable USB de datos tipo impresora, por ejemplo `CPM-CABLE-USB-120AB`. No aparece como partida en la cotización | Programa de referencia, selección de filtros, freno y diagnóstico |

Si la PC solo tiene USB-C, usa un cable de datos o adaptador con el conector adecuado en el extremo del equipo. El motor necesita su fuente IPC-5 y el controlador su alimentación de 24 V para estas pruebas. [Accesorios USB de ClearCore](https://teknic.com/products/io-motion-controller/clcr-4-13/)

## Puesta en marcha, en orden

1. [Cableado del motor, sensor, freno y pulsadores](docs/conexiones.md). Con las fuentes apagadas, identifica la alimentación del motor, los 24 V del ClearCore y las borneras.
2. [Entonación del motor con ClearPath MSP](docs/entonacion.md). Conecta la PC al **Micro-B del motor**, libera el freno para el Auto-Tune y guarda el ajuste y su respaldo `.mtr`. Si el freno está montado y depende de I/O-5, puedes cargar antes un [diagnóstico temporal del freno](docs/programacion.md#diagnóstico-temporal-del-sensor-y-del-freno) en el ClearCore.
3. [Carga del sketch definitivo en el ClearCore](docs/programacion.md#cargar-el-ejemplo-completo-de-la-rueda). Con el eje detenido y el freno aplicado, conecta el **USB tipo B del ClearCore**. Verifica y sube `RuedaR2D2.ino` desde Arduino IDE. Esta carga sustituye el diagnóstico temporal si lo utilizaste.
4. [Pruebas de la rueda](docs/programacion.md). Consulta `?`, comprueba la referencia con `H` y verifica la posición de los filtros y el pulsador de paro.

## Referencias de operación

- [Comandos por USB y TCP](docs/comandos.md)
- [Servicio MQTT y configuración de Supervisor](MQTT/README.md)
- [Velocidades y tiempos teóricos de la rueda y del banco](docs/velocidad-y-tiempos-teoricos.md)

El diseño usa el encoder incremental interno del servo y una marca de referencia en la rueda. Al encender, el programa debe recuperar el cero antes de aceptar una selección de filtro. El ángulo entre filtros consecutivos es de 45° si están uniformemente espaciados.

## Referencia y selección por USB o Ethernet

Consulta la [guía de comandos USB y TCP](docs/comandos.md) para conectar el monitor serie o abrir una sesión en el puerto 8888.

El diseño mecánico del proyecto (R2D2_2025.pdf, pág. 4) y el análisis térmico (R2D2_analisis_termico_motor.pdf, pág. 1) especifican ocho filtros. El monitor serie funciona a 115200 baudios. Espera la respuesta antes de enviar el siguiente.

| Orden | Acción |
|---|---|
| `?`, `EDO` o `STATUS` | Consultar DI-6, el último filtro confirmado y la condición de falla. El filtro 0 significa posición desconocida. |
| `H` o `HOME` | Buscar lentamente el flanco de activación del NPN y establecer allí el centro del filtro 1. |
| `1` a `8` | Ir a la posición del filtro una vez establecida la referencia. |

Los comandos `PERFIL`, `VEL_INICIO`, `VEL` y `ACEL` permiten leer y ajustar el perfil en RAM. [Sintaxis y rangos](docs/comandos.md#alias-y-ajustes-en-ram-por-usb-y-tcp)

| Filtro | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Vueltas del motor desde inicio | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
| Pulsos con MSP a 12 800 | 0 | 12 800 | 25 600 | 38 400 | 51 200 | 64 000 | 76 800 | 89 600 |

**Prueba con el motor solo.** En MSP configura *Input Resolution* a 12800 pulsos/vuelta, o ajusta `PULSOS_MOTOR` al valor que tenga el servo. Pon una marca que active DI-6 una vez por vuelta del eje. Cada filtro añade una vuelta completa desde el cero establecido por la última referencia. De 8 a 1 el eje retrocede siete vueltas. La marca pasa por el sensor durante el recorrido y el contador conserva la referencia. [Especificaciones del CPM-SDSK-3432P-ELS](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/)

**Arranque.** Con `AUTO_START = false` (valor entregado), el equipo espera `H`. Con `true`, busca la marca una vez al encender o reiniciar, incluso sin monitor serie. Al completar la referencia aplica el freno en el filtro 1 y espera órdenes. Una búsqueda fallida bloquea los movimientos.

**Al montar la rueda.** Introduce los centros medidos en pulsos en `POSICION_FILTRO`, conservando el filtro 1 en cero. Para recuperar el camino más corto, fija `CICLO_POSICIONES` y `PERIODO_MARCA` a los pulsos medidos por vuelta de rueda con una marca. Cada centro debe estar entre cero y el ciclo menos uno. Revisa también el sentido, la velocidad y el plazo para los nuevos recorridos.

## MQTT

El [puente MQTT para Ubuntu](MQTT/README.md) recibe las órdenes en `oan/control/1.5m/r2d2/rueda/cmd`, controla el ClearCore por TCP y publica el estado confirmado en `oan/control/1.5m/r2d2/rueda/estado`. Las direcciones del broker y del controlador se configuran en la computadora que ejecuta el servicio.
