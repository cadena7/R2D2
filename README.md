# R2D2 · Rueda rápida de filtros

**Desarrollado y programado por Edgar Omar Cadena Zepeda.**
Firmware y documentación de la rueda R2D2.

El proyecto R2D2 permite seleccionar uno de ocho filtros en el haz del telescopio de 1.5 m. El ClearCore controla el servo y el freno, toma la referencia con un sensor de proximidad y comunica el filtro confirmado a la interfaz de instrumentación mediante el puente MQTT.

[Pruebas de cambios de filtro por TCP desde macOS, Ubuntu o Windows](pruebas/README.md)

## Puesta en marcha de la rueda de ocho filtros

**Son dos USB y dos tareas independientes.** Primero configura el servo ClearPath desde Windows con MSP. Después carga el programa de la rueda al ClearCore desde Arduino IDE. Durante la operación, el ClearCore manda los movimientos al motor por el cable de control de ocho pines. Ambos equipos conservan su configuración al desconectar la PC.

| Tarea | Desde la PC hacia | Cable de datos | Qué queda en el equipo |
|---|---|---|---|
| Configurar y diagnosticar el servo | Puerto Micro-B trasero del ClearPath | USB A a Micro-B, `CPM-CABLE-USB-120`, incluido en la cotización | Modo de mando, resolución de entrada, ajuste del lazo y configuración de HLFB |
| Programar y ver mensajes | Puerto USB tipo B del ClearCore | Cable USB de datos tipo impresora, por ejemplo `CPM-CABLE-USB-120AB`. No aparece como partida en la cotización | Programa de referencia, selección de filtros, freno y diagnóstico |

Si la PC solo tiene USB-C, usa un cable de datos o adaptador con el conector adecuado en el extremo del equipo. El motor necesita su fuente IPC-5 y el controlador su alimentación de 24 V para estas pruebas. [Accesorios USB de ClearCore](https://teknic.com/products/io-motion-controller/clcr-4-13/)

## Puesta en marcha, en orden

1. [Cableado del motor, sensor, freno y pulsadores](docs/conexiones.md). Con las fuentes apagadas, identifica la alimentación del motor, los 24 V del ClearCore y las borneras.
2. [Prueba de banco sin rueda en ClearPath MSP](docs/entonacion.md#prueba-de-banco-sin-rueda). Configura el motor desde su Micro-B, prueba Jog y verifica HOME y una vuelta con el ClearCore. Cuando instales la rueda, sigue la [entonación con la carga montada](docs/entonacion.md#auto-tune-con-la-rueda-montada).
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
| `S` o `STOP` | Solicitar el paro operativo por USB, TCP o MQTT. Para volver a mover, esperar `esperando_home` y enviar `H`/`HOME` o pulsar de nuevo DI-7 si está habilitado. |
| `REBOOT` | Reiniciar el ClearCore en reposo mediante USB, TCP o MQTT. |
| `EDOJ` | Leer el [estado JSON por USB o TCP](docs/comandos.md#estado-json-con-edoj), incluidos los pulsos actuales desde HOME, los pulsos de destino y el perfil activo. |
| `?`, `EDO` o `STATUS` | Consultar DI-6, la fase, el destino en movimiento y el filtro confirmado al llegar. El filtro 0 significa posición desconocida. |
| `H` o `HOME` | Buscar lentamente el flanco de activación del NPN y establecer allí el centro del filtro 1. |
| `1` a `8` | Ir a la posición del filtro una vez establecida la referencia. |

Los comandos `PERFIL`, `VEL_INICIO`, `VEL`, `ACEL` y `ACEL_INICIO` permiten leer y ajustar el perfil en RAM. En banco, HOME usa 1600 pulsos/s (15 rpm) y los cambios de filtro hasta 21333 pulsos/s (200 rpm). [Tabla de equivalencias](docs/velocidad-y-tiempos-teoricos.md#equivalencias-para-editar-el-sketch) [Sintaxis y rangos](docs/comandos.md#alias-y-ajustes-en-ram-por-usb-y-tcp)

| Filtro | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Vueltas del motor desde inicio | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
| Pulsos con MSP a 6400 | 0 | 6400 | 12 800 | 19 200 | 25 600 | 32 000 | 38 400 | 44 800 |

**Freno opcional.** El sketch arranca con `USAR_FRENO = true`. Para un montaje sin freno físico, cambia la bandera a `false` y vuelve a cargarlo. [Funcionamiento sin freno](docs/comandos.md#montaje-sin-freno)

**Prueba con el motor solo.** En MSP configura *Input Resolution* a 6400 pulsos/vuelta, o ajusta `PULSOS_MOTOR` al valor que tenga el servo. Pon una marca que active DI-6 una vez por vuelta del eje. Cada filtro añade una vuelta completa desde el cero establecido por la última referencia. De 8 a 1 el eje retrocede siete vueltas. La marca pasa por el sensor durante el recorrido y el contador conserva la referencia. [Especificaciones del CPM-SDSK-3432P-ELS](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/)

**Arranque.** Con `AUTO_START = false` (valor entregado), el equipo espera `H`. Con `true`, busca la marca una vez al encender o reiniciar, incluso sin monitor serie. Al completar la referencia aplica el freno en el filtro 1 y espera órdenes. Una búsqueda fallida bloquea los movimientos.

**Al montar la rueda.** Introduce los centros medidos en pulsos en `POSICION_FILTRO`, conservando el filtro 1 en cero. Para recuperar el camino más corto, fija `CICLO_POSICIONES` y `PERIODO_MARCA` a los pulsos medidos por vuelta de rueda con una marca. Cada centro debe estar entre cero y el ciclo menos uno. Revisa también el sentido, la velocidad y el plazo para los nuevos recorridos.

## MQTT

El [puente MQTT para Ubuntu](MQTT/README.md) recibe las órdenes en `oan/control/1.5m/r2d2/rueda/cmd`, controla el ClearCore por TCP y publica el estado confirmado en `oan/control/1.5m/r2d2/rueda/estado`. Las direcciones del broker y del controlador se configuran en la computadora que ejecuta el servicio.
