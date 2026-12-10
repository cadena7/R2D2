# Entonación del motor ClearPath CPM-SDSK-3432P-ELS

La entonación ajusta la respuesta del servo a la inercia y a la mecánica que mueve. Se hace desde **ClearPath MSP en Windows**, con un cable USB de datos al **Micro-B trasero del motor**. El motor conserva el ajuste al apagarlo. Para uso diario, el ClearCore recibe las órdenes de la rueda por USB o TCP y envía paso y dirección por M-0. El protocolo de la rueda admite consulta, referencia y selección de filtro. [Manual ClearPath MC/SD, pág. 32](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=32) · [Comandos de la rueda](comandos.md)

## Prueba de banco sin rueda

Puedes probar **el motor solo, sin ejecutar Auto-Tune**. El asistente de ClearPath MSP ofrece un ajuste de fábrica para el eje sin carga. Hay dos pruebas distintas: **Jog** permite comprobar el giro desde Windows, y **HOME seguido de un cambio de filtro** comprueba el control desde el Arduino del ClearCore. Para la segunda necesitas una marca que active el sensor de HOME durante el giro. [Asistente de Teknic, pág. 19](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=19) · [Secuencia del firmware](comandos.md)

1. **Prepara el banco.** Sujeta el cuerpo del motor y deja espacio libre alrededor del eje. Con las fuentes apagadas, comprueba M-0 y el cableado de alimentación y freno. Si ya está instalado el sketch de la rueda con `AUTO_START = false` y `USAR_FRENO = true`, puedes controlar el freno desde el monitor serie siguiendo el paso 5. El diagnóstico temporal también permite hacer la prueba. Alimenta el sistema y abre **ClearPath MSP** en Windows con un cable de datos al Micro-B trasero **del motor**. El USB tipo B **del ClearCore** sirve para el sketch y su monitor serie. [Conexión y primera puesta en marcha, págs. 18–19](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=18) · [Diagnóstico de freno y sensor](programacion.md#diagnóstico-temporal-del-sensor-y-del-freno)
2. **Selecciona el ajuste sin carga.** En el aviso de primera conexión, elige la opción inferior **“This motor is not connected to mechanics. Run with ‘no load’ tuning values.”** y pulsa **Next**. Si ya entraste a MSP, guarda primero la configuración actual mediante **File → Save Configuration…**. Si el asistente ya no aparece, el nombre «Free Spin» por sí solo no permite identificar qué ajuste quedó cargado. Recupera un respaldo conocido del mismo motor en vacío si lo tienes. Si desconoces el ajuste, conserva el respaldo y verifica la pantalla antes de ordenar movimiento. [Pantalla de selección, pág. 19](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=19) · [Guardar y cargar configuraciones, pág. 70](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=70)

   ![Asistente de primera conexión. La opción inferior permite probar el eje libre.](img/msp-sin-carga.png)

   Asistente de primera conexión. La opción inferior permite probar el eje libre.

3. **Configura la entrada que usará M-0.** En **Mode → Step and Direction**, selecciona el formato **Step + Direction**, pon **Input Resolution = 6400 pulses/rev** y deja **Homing deshabilitado**. Si aparece el selector de unidades, puedes usar RPM para leer el tablero. El HOME de esta rueda lo ejecuta el ClearCore al recibir `H`: busca el flanco del sensor en DI-6. Habilitar también el homing interno del motor introduciría una segunda secuencia al habilitar el servo. [Pantalla de MSP, pág. 20](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=20) · [Controles de Step and Direction, pág. 152](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=152)

   ![Controles de entrada de MSP. La captura del fabricante muestra Homing activado como ejemplo. En R2D2 selecciona Disabled y comprueba Input Resolution = 6400.](img/msp-entrada.png)

   Controles de entrada de MSP. La captura del fabricante muestra Homing activado como ejemplo. En R2D2 selecciona Disabled y comprueba Input Resolution = 6400.

   ![Homing en Disabled señalado en la pantalla de primera puesta en marcha, página 20 del manual.](img/msp-homing-disabled.png)

   Esta segunda captura muestra la selección correcta para la rueda: **Disabled**.

4. **Configura la confirmación de llegada.** En **Advanced → High-Level Feedback…** selecciona **ASG-Position w/Measured Torque**, la variante **sin “Latched”**, y la portadora **482 Hz**. En **Move Done Settings**, **In-Range Position Window (cnts)** es el error permitido a cada lado del objetivo y **Verify Time (ms)** es el tiempo continuo que debe permanecer dentro de esa ventana. Para la primera prueba **conserva y anota ambos valores que muestra tu motor**. Por ejemplo, con 10 cuentas y 10,1 ms, el eje debe permanecer a ±10 cuentas del objetivo durante al menos 10,1 ms. Son valores ilustrativos de la captura de Teknic. La frecuencia de 482 Hz corresponde al reporte PWM de par durante el movimiento. Al asentarse el eje, HLFB queda activo; el sketch exige además que termine el tren de pulsos y que la confirmación permanezca estable 30 ms. Esa medición corresponde al eje del motor. La alineación óptica de los filtros se verificará en la rueda montada. [Menú y diálogo HLFB, pág. 74](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=74) · [Criterio Move Done, págs. 56–57](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=56) · [Captura de MSP con el modo y los campos, pág. 26](https://www.teknic.com/files/downloads/clearlink_ethernet-ip_object_reference.pdf#page=26)

   ![Diálogo HLFB de MSP. Comprueba el modo arriba a la izquierda, 482 Hz abajo a la izquierda y los dos criterios de llegada a la derecha. Confirma con OK. La captura procede de la guía ClearLink; en R2D2 el homing lo ejecuta el ClearCore.](img/msp-hlfb-482.png)

   Diálogo HLFB de MSP. Comprueba el modo arriba a la izquierda, 482 Hz abajo a la izquierda y los dos criterios de llegada a la derecha. Confirma con OK. La captura procede de la guía ClearLink; en R2D2 el homing lo ejecuta el ClearCore.

5. **Si quieres comprobar el giro únicamente desde Windows**, deja deshabilitada la salida de habilitación externa de M-0. Con el eje libre y el freno físicamente liberado, marca **Override Inputs**, marca **Enable** en MSP y mantén pulsado brevemente **Jog CW** o **Jog CCW**. Suelta Jog y espera el paro. Desmarca **Enable** y después **Override Inputs** para devolver el control a M-0. Con el eje detenido y el mando devuelto al ClearCore, envía `F` + Enter para aplicar el freno. [Secuencia de Jog, págs. 20–21](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=20) · [Condición de Override Inputs, pág. 152](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=152)

   **Si Jog aparece en gris**, fíjate primero en la casilla **Override Inputs**:

   - **Si tampoco puedes marcar Override Inputs**, comprueba el estado de la habilitación externa. Con el firmware de rueda y `AUTO_START = false`, M-0 arranca deshabilitado. Si ya hiciste HOME o moviste un filtro, detén y asegura el eje, aplica el freno y reinicia el ClearCore. Antes de cualquier HOME, envía `L` + Enter por el USB del ClearCore; espera `FRENO L OK` y comprueba la liberación física. `L` solo actúa sobre I/O-5 y conserva la habilitación previa de M-0. Envía `?` + Enter y verifica **M-0 (Enable): deshabilitado** antes de marcar Override Inputs. En `EDOJ` la misma lectura es `"m0_habilitado":false`. Durante Jog evita órdenes de movimiento por USB, TCP, MQTT o DI-7. El movimiento está bajo mando de MSP.
   - **Si ya puedes marcar Override Inputs**, vuelve a MSP, conectado por el Micro-B **del motor**. Con `?` mostrando **M-0 (Enable): deshabilitado**, marca **Override Inputs** y después **Enable** en MSP. Esta casilla habilita el servo desde MSP para probar Jog. Durante la prueba, `?` seguirá mostrando M-0 deshabilitado porque informa únicamente de la orden externa del ClearCore. Con el eje despejado, mantén pulsado **Jog CW** o **Jog CCW** y suéltalo para detener el giro. Si los botones siguen grises con ambas casillas marcadas, revisa el campo **Exceptions** de MSP antes de continuar. [Controles de Jog, págs. 20–21](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=20) · [Indicadores y excepciones, pág. 23](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=23)

   ![Mandos locales de Jog con Override Inputs activo. Los campos Vel. y Accel. de esta pantalla gobiernan la prueba desde MSP. Para pasar el mando a M-0, suelta Jog, detén el eje y desmarca Enable y Override Inputs.](img/msp-jog.png)

   Mandos locales de Jog con Override Inputs activo. Los campos Vel. y Accel. de esta pantalla gobiernan la prueba desde MSP. Para pasar el mando a M-0, suelta Jog, detén el eje y desmarca Enable y Override Inputs.

6. **Guarda el respaldo y pasa al sketch.** Antes de retirar el USB, vuelve a abrir el diálogo HLFB y comprueba que conservó el modo y la portadora. En el tablero verifica **Step + Direction**, **6400**, **Homing → Disabled** y **Override Inputs** desmarcado. Guarda la configuración como `R2D2_motor_solo.mtr`. Los ajustes residen en el motor; el archivo es tu copia en Windows. Con el eje detenido y el freno aplicado, desconecta el USB del motor. Si ya tienes el sketch de rueda, continúa al paso 7. Si utilizaste el diagnóstico temporal, carga ahora el firmware de rueda por el USB del ClearCore. [Persistencia, pág. 32](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=32) · [Respaldo, pág. 70](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=70) · [Cargar el sketch](programacion.md#cargar-el-ejemplo-completo-de-la-rueda)
7. **Comprueba HOME y una vuelta física.** En el monitor serie del ClearCore, selecciona 115200 baudios y final de línea LF. Envía cada orden con Enter. Envía `PERFIL`; al arrancar debe responder `PERFIL VEL_INICIO=1600 ACEL_INICIO=6400 VEL=12800 ACEL=25600`. Con el eje inmóvil, consulta `?`, acerca una pieza de acero **a la cara sensible del sensor de proximidad** y vuelve a consultar; DI-6 debe pasar de libre a activa y volver a libre al retirar la pieza. Para la prueba dinámica usa una marca solidaria al eje que pase frente al sensor, con holgura y las manos fuera del recorrido. Envía `H` y espera `En posicion. Filtro 1`. Envía `2`: una marca visual en el eje debe dar **una vuelta completa**. Envía `1` y comprueba el regreso. Si el eje carece de marca detectable, quédate en la prueba Jog hasta preparar la referencia. [Señales externas del motor, pág. 151](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=151) · [Órdenes y respuestas del firmware](comandos.md)

Si aparece **“M-0 sin confirmacion HLFB al habilitar.”**, el firmware esperó hasta 5 s antes de ordenar la liberación del freno. Revisa la habilitación desde M-0, que **Override Inputs** esté desmarcado, el cable de retorno HLFB, el modo sin enclavamiento y la portadora de 482 Hz. Si MSP muestra una advertencia, coloca el cursor sobre el triángulo y registra el mensaje y cualquier excepción del tablero. Un fallo de HOME después de que el eje empieza a girar requiere revisar también la transición de DI-6. [Indicadores y excepciones, pág. 23](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=23) · [Diagnóstico del controlador](comandos.md)

## Por qué usamos 6400 pulsos por vuelta

El **CPM-SDSK-3432P-ELS** tiene encoder interno de 12 800 cuentas/vuelta y **6400 posiciones comandables/vuelta**. La opción **Input Resolution** determina cuántos pulsos externos significan una vuelta. Teknic indica expresamente **6400** para obtener una relación 1:1 en un modelo Enhanced como éste. Usa el mismo valor en MSP y en `PULSOS_MOTOR` del sketch. Si el motor queda a 12 800 y el sketch envía 6400, el desplazamiento físico será media vuelta. [Encoder y resolución, págs. 196–198](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=196)

| Pulsos/vuelta en MSP | Frecuencia de paso a 60 rpm | Frecuencia de paso a 2380 rpm |
|---:|---:|---:|
| **6400** | **6,4 kHz** | **253,9 kHz** |
| 8000 | 8 kHz | 317,3 kHz |
| 12 800 | 12,8 kHz | 507,7 kHz |

La frecuencia requerida es `rpm × pulsos_por_vuelta / 60`. A 6400 se necesita la mitad de frecuencia de paso que a 12 800 para la misma velocidad. Esto da margen al generador de pulsos del ClearCore (hasta 500 kHz en su modo normal). Las **2380 rpm** son la especificación del modelo a 75 V; la velocidad alcanzable con la rueda dependerá también del par, de la inercia, del recorrido y de la aceleración permitida. El texto exacto del aviso que viste en MSP hace falta para atribuirle un límite de **1800 rpm**. Si reaparece, registra el mensaje y la resolución seleccionada. [Ficha del modelo](https://teknic.com/model-info/CPM-SDSK-3432P-ELS/) · [Generador Step/Dir del ClearCore](https://teknic-inc.github.io/ClearCore-library/_motor_driver_main.html) · [Avisos de MSP, pág. 23](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=23)

El perfil de banco utiliza **15 rpm** en HOME y hasta **120 rpm** entre filtros. El filtro 1 sigue en cero y el filtro 8 a siete vueltas (44 800 pulsos). Con la rueda instalada habrá que medir las posiciones y el tiempo entre filtros, incluyendo el asentamiento y el freno. [Perfil de velocidad](#velocidad-y-aceleración-de-la-rueda) · [Tiempos de movimiento](velocidad-y-tiempos-teoricos.md)

## Auto-Tune con la rueda montada

1. Instala la rueda con la transmisión y carga representativas. Guarda primero el respaldo del banco. Comprueba que la mecánica tenga recorrido libre y, si el freno está instalado, libera y verifica el freno antes de permitir que MSP mueva el eje. [Preparación mecánica, pág. 19](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=19) · [Diagnóstico del freno](programacion.md#diagnóstico-temporal-del-sensor-y-del-freno)

   Si aparece el diálogo inicial **ClearPath Tuning**, la primera opción, **Auto-tune the motor and connected mechanical system**, corresponde a la rueda montada. Antes de iniciar el asistente, deja el servo deshabilitado y la estructura firmemente sujeta. [Preparación del Auto-Tune, pág. 24](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=24)

   ![Parte superior del asistente de MSP con la opción de entonar el motor y la mecánica conectada.](img/msp-autotune-asistente.png)

2. Si ya estás en el tablero de MSP, abre **Setup → Tuning → Auto-tune…** para iniciar el mismo procedimiento. [Auto-Tune, pág. 24](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=24)

   ![Menú Setup de MSP con el submenú Tuning abierto y Auto-tune resaltado.](img/msp-autotune-menu.png)

3. **Antes de autorizar el primer movimiento**, confirma en el monitor del ClearCore con `?` que **M-0 (Enable)** aparece **deshabilitado**. Mantén el mando de movimiento en MSP durante toda la sesión. Con la rueda asegurada y el eje detenido, libera el freno instalado mediante `L` + Enter y comprueba físicamente la liberación. Evita órdenes de HOME o filtro y mantén Windows despierto y el USB del motor conectado. Si entraste por el diálogo inicial y ya elegiste la primera opción, pulsa **Next**. [Preparación y asistente, págs. 19 y 24](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=24) · [Prueba del freno](comandos.md)

4. **Responde según el recorrido físico del montaje.** El manual MC/SD rev. 3.30 muestra el acceso al asistente y remite a las instrucciones en pantalla para las pruebas internas. Si tu versión pide definir el movimiento permitido, usa estos criterios. [Asistente de MSP, pág. 72](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=72) · [Vídeo de Teknic sobre el Auto-Tune](https://www.youtube.com/watch?v=GcPPqOGBIFU)

   | Si MSP pide confirmar… | Qué elegir o comprobar en R2D2 |
   |---|---|
   | La mecánica que va a mover | Rueda acoplada, transmisión definitiva y distribución de masa representativa de los ocho filtros. |
   | Si se admite giro continuo | Autorízalo únicamente si el montaje permite vueltas sucesivas en **ambos sentidos**, sin topes, interferencias ni cables que se enrollen. La marca de HOME en DI-6 solo identifica una posición. |
   | Un recorrido limitado | Usa el recorrido libre medido desde la posición de partida en cada sentido. Comprueba si la pantalla expresa la distancia en vueltas del **motor** o de la **rueda** y aplica la relación de transmisión real. Las siete vueltas del perfil de banco simulan posiciones y no definen el recorrido físico. Si falta esa medida, detén aquí el asistente antes de autorizar el movimiento. |

5. **Ejecuta las pruebas y espera el resultado de MSP.** Mantén el freno liberado y el recorrido despejado. Durante la identificación puede haber pausas, zumbidos y cambios de movimiento. Teknic indica que habitualmente tarda entre **5 y 15 minutos**, y que puede llegar a **30 minutos**. Usa la indicación final del asistente para saber que concluyó, incluso si el eje ya se detuvo. El manual no reproduce las pantallas intermedias ni el diálogo final de éxito. [Durante el Auto-Tune, pág. 24](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=24)

6. **Distingue un ajuste terminado de un intento interrumpido.** Si MSP indica que la entonación concluyó correctamente, comprueba el campo **Exceptions** y registra el resultado. Si informa que no pudo completar el Auto-Tune, aparece un *shutdown* o se perdió la comunicación, conserva el respaldo anterior y anota el mensaje exacto. Antes de repetir revisa la causa que señala MSP, la liberación del freno, las fijaciones y la alimentación del servo. [Indicadores de MSP, pág. 23](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=23) · [Auto-Tune que no termina, pág. 25](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=25)

7. **Guarda el resultado y comprueba la rueda.** Con el eje detenido, devuelve el mando al ClearCore y aplica el freno con `F`. Revisa los ajustes de entrada y HLFB de los pasos 3 y 4 de banco. Guarda el ajuste mediante **File → Save Configuration…** (`Ctrl+S`) como `R2D2_rueda_montada.mtr`. Para validar el conjunto, una vez configurados en el sketch el recorrido de HOME y las posiciones reales, ejecuta HOME y un cambio corto entre dos filtros. Comprueba que `EDO` indique `en_posicion` con el filtro solicitado y verifica físicamente su alineación. Repite la entonación si cambia apreciablemente la carga o la transmisión. [Guardar la configuración, pág. 70](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=70) · [Criterio de llegada](comandos.md)

   ![Extracto de la página 70 del manual de Teknic que identifica Save Configuration, el atajo Ctrl+S y el formato .mtr.](img/msp-autotune-respaldo.png)

## Entonación manual en MSP

Después de ejecutar Auto-Tune con la carga montada, puedes afinar la respuesta en **Setup → Tuning → Fine Tuning…**. MSP ofrece un deslizador para equilibrar el ruido audible y la rigidez dinámica del eje. La captura corresponde al manual de Teknic, revisión 3.30. [Manual ClearPath MC/SD, pág. 72](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=72)

![Ventana Fine Tuning de MSP con la casilla Apply Fine Tuning y el deslizador entre Quietness y Stiffness.](img/msp-fine-tuning.png)

1. Guarda el resultado del Auto-Tune en un archivo `.mtr` para conservar una referencia.
2. Marca **Apply Fine Tuning**. Mueve el deslizador un poco hacia **Quietness** (izquierda) para reducir el ruido audible, o hacia **Stiffness** (derecha) para que el servo se oponga con mayor firmeza a las perturbaciones de la carga.
3. Repite el mismo movimiento de prueba con la misma carga y el freno liberado durante el giro. Compara el ruido, la vibración y cómo se asienta el eje al llegar. Puedes desmarcar **Apply Fine Tuning** para comparar con el ajuste de base. Guarda la configuración elegida en otro archivo `.mtr`.

## Velocidad y aceleración de la rueda

En modo **Step and Direction** y formato **Step + Direction**, el ClearCore define el perfil del movimiento mediante la frecuencia de los pulsos y la rapidez con que la cambia. Los comandos `VEL_INICIO`, `VEL`, `ACEL` y `ACEL_INICIO` permiten probar cambios en RAM por USB, TCP o mediante el puente MQTT. Usa `PERFIL` para leer los valores activos. Para cambiar los valores de arranque, edita el sketch. [Sketch](../codigo/RuedaR2D2/RuedaR2D2.ino) · [Comandos disponibles](comandos.md)

| Constante | Función | Ajuste de banco | Equivalente en el eje del motor a 6400 pulsos/vuelta |
|---|---|---:|---:|
| `VELOCIDAD_INICIO` | Velocidad máxima al buscar la marca | 1600 pulsos/s | 15 rpm |
| `VELOCIDAD` | Velocidad máxima entre filtros | 12800 pulsos/s | 120 rpm |
| `ACELERACION_INICIO` | Rampa de HOME | 6400 pulsos/s² | 60 rpm/s |
| `ACELERACION` | Rampa de velocidad y desaceleración de la parada controlada | 25600 pulsos/s² | 240 rpm/s |

## Ganancias del lazo interno (Kp, Ki y Kd)

Para el CPM-SDSK-3432P-ELS, el manual público de MSP documenta Auto-Tune y el ajuste manual de rigidez y ruido mediante Fine Tuning. No encontré una interfaz documentada para que el usuario escriba Kp, Ki y Kd por separado en este modelo. Los comandos de perfil del ClearCore cambian el tren de pulsos que recibe el servo. El lazo que sigue esa consigna reside dentro del ClearPath. [Menú de entonación de MSP, pág. 72](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=72)
