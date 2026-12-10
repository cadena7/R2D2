# Comandos de la rueda R2D2

El ClearCore recibe órdenes por USB serie y por TCP desde que arranca. Ambos puertos controlan el mismo eje y comparten el filtro seleccionado, la referencia y el estado de falla. Para alternar entre puertos, espera la respuesta de la maniobra en curso.

| Orden | Cuándo usarla | Acción y respuesta |
|---|---|---|
| `?`, `EDO` o `STATUS` | Al conectar o para comprobar la última maniobra | Muestra DI-6, la orden del freno en I/O-5, el filtro confirmado y la fase actual. Durante un traslado indica, por ejemplo, `Estado: moviendo objetivo=3`; al llegar indica filtro 3 y `Estado: en_posicion`. El filtro 0 indica posición desconocida. |
| `S` o `STOP` | En reposo, durante HOME o durante un traslado | Paro operativo con la secuencia de DI-8. Una sola transmisión por USB, TCP o MQTT. |
| `EDOJ` | Consultar el estado en JSON | Una línea con las mismas claves que el estado MQTT y el perfil actual de la rueda. |
| `H` o `HOME` | Para establecer o repetir el cero | Habilita el servo, libera el freno y busca lentamente la activación de DI-6. Si empieza sobre la marca, primero retrocede. Regresa al flanco capturado, fija el cero y responde `En posicion. Filtro 1`. Admite minúsculas. |
| `1` a `8` | Después de establecer el cero | Mueve al filtro indicado, confirma la llegada mediante HLFB, aplica el freno y responde `En posicion. Filtro N`. Si ya está allí, responde `Filtro ya seleccionado.` |
| `L` | Ingeniería, eje asegurado y detenido | Energiza la bobina para liberar el freno. Responde `FRENO L OK` e invalida la referencia porque el eje podría desplazarse. |
| `F` | Ingeniería, eje detenido | Quita tensión para aplicar el freno. Responde `FRENO F OK`. Tras una liberación manual, envía HOME antes de seleccionar filtros. |
| `REBOOT` | En reposo o tras una falla técnica con parada confirmada; ver condiciones abajo | Reinicio normal del ClearCore. Acuse previsto: `REBOOT OK`. La sesión TCP se pierde y el USB puede reconectarse. |
| `PERFIL` | Consultar ajustes | Lee las dos velocidades y las dos aceleraciones activas. |
| `VEL_INICIO n` | Ajustar la búsqueda | Fija en RAM la velocidad máxima de referencia en pulsos/s. |
| `VEL n` | Ajustar los movimientos | Fija en RAM la velocidad máxima entre filtros en pulsos/s. |
| `ACEL_INICIO n` | Ajustar HOME en reposo | Rampa de aceleración y frenado de HOME en pulsos/s². |
| `ACEL n` | Ajustar la rampa | Fija en RAM la aceleración y desaceleración en pulsos/s². |

Con `AUTO_START = false`, el primer movimiento requiere una orden de HOME por comando (`H` o `HOME`) o una pulsación de DI-7. Una selección prematura recibe `Primero envia H.`. Con `AUTO_START = true`, el arranque hace la misma búsqueda y después acepta órdenes. Tras un paro operativo DI-8, consulta `?`. Cuando el botón esté libre y aparezca `Estado: esperando_home`, envía `H` o `HOME` por USB, TCP o MQTT, o pulsa de nuevo DI-7 si `PULSADOR_HOME = true`, para volver al filtro 1. Soltar el botón por sí solo mantiene el eje detenido. En una falla técnica bloqueada puedes consultar `?`. Para recuperar el movimiento, corrige la causa y reinicia.

Por USB o TCP, solo `EDO`, `?` y `STATUS` usan los separadores `###` para enmarcar las cinco líneas de estado. El puente MQTT consulta `EDOJ` por TCP y recibe un objeto JSON por línea, sin separadores. Ejemplo durante un traslado al filtro 3:

```text
### ESTADO R2D2 ###
DI-6 (sensor de HOME): libre | Freno (orden): liberado | M-0 (Enable): habilitado
Filtro (0 = desconocido): 0
Estado: moviendo objetivo=3 | REBOOT_POSIBLE: no - maniobra en curso
Pulsos desde HOME: 8200 | Pulsos destino: 12800
Red: IP 192.168.1.42
### FIN ESTADO ###
```

En el perfil de banco, al terminar HOME ambas lecturas valen **0**. Después de mandar `2` y confirmar la llegada, ambas valen **6400**. En tránsito puedes consultar el avance con `EDO` o `EDOJ`. La posición cuenta los pulsos comandados por el ClearCore. La confirmación de llegada usa HLFB. Si se configura un ciclo circular, el contador sigue el recorrido corto y se normaliza a la posición calibrada al llegar. En texto, un dato sin referencia aparece como `sin referencia`.

`REBOOT_POSIBLE` indica si el controlador aceptaría un reinicio en ese instante. La primera línea de datos incluye la marca HOME, el freno y la habilitación externa solicitada por M-0, por ejemplo `DI-6 (sensor de HOME): activa | Freno (orden): liberado | M-0 (Enable): deshabilitado`. DI-6 tiene dos lecturas: `libre` cuando el sensor de HOME no detecta la marca y `activa` cuando la detecta. En el ejemplo, `objetivo=3` es el destino solicitado. Al confirmar la llegada, la siguiente consulta muestra `Filtro (0 = desconocido): 3` y `Estado: en_posicion`; el objetivo desaparece. Para el freno, `liberado` indica que I/O-5 aceptó energizar la bobina y `aplicado` que aceptó quitarle tensión. Si la salida rechaza la orden se muestra `desconocido`. El freno carece de contacto de retorno para verificar su posición mecánica.

## Paro por comando

Por USB o TCP escribe `S` o `STOP` y pulsa **Enter**. El firmware ejecuta el paro al recibir la línea completa (CR, LF o CRLF). Acepta minúsculas. `STOP RECIBIDO` confirma la recepción de la orden. Consulta `?` o `EDOJ` para verificar el resultado de la parada.

El ClearCore invalida la referencia, solicita desaceleración si el servo está habilitado, espera hasta 3 s la confirmación de parada, aplica el freno si está configurado y deshabilita M-0. El paro usa los mismos estados que el pulsador: `paro_di8` durante el bloqueo recuperable y `esperando_home` cuando admite una nueva orden HOME. Si DI-8 está pulsado, suéltalo primero. Una falla técnica queda bloqueada. Para probarlo en banco, ordena un traslado lento, envía STOP antes de que llegue y verifica filtro desconocido y rearme con un HOME nuevo por comando o con una pulsación nueva del botón HOME habilitado. El paro por software depende del enlace y del firmware; conserva el pulsador físico disponible.

## Reinicio del controlador

La interfaz puede habilitar el botón cuando `reboot_permitido` sea `true` en una lectura vigente y haya conexión. Si vale `false`, muestra `reboot_motivo` (primer impedimento); cuando se permite, el motivo vale `null`. El estado básico muestra `REBOOT_POSIBLE: si` o, por ejemplo, `REBOOT_POSIBLE: no - freno liberado manualmente`. Tanto `?` como `EDOJ` se pueden consultar directamente por USB o TCP. La propia consulta de estado conserva el permiso informado por el firmware. El puente bloquea el botón mientras tramita una orden de operación, tiene un paro pendiente, pierde el enlace o el firmware omite el permiso. El ClearCore vuelve a comprobar las condiciones al recibir `REBOOT` + Enter. El acuse `REBOOT OK` indica aceptación. Si DI-8 se activa mientras se transmite el acuse, el firmware cancela el reinicio y atiende el paro. Consulta el estado tras la reconexión.

Desde la interfaz también puedes solicitar un único `REBOOT` en estado `falla`. Consulta y registra antes el diagnóstico. Una falla al liberar o aplicar el freno, incluso con sobrecarga del puente H, permite intentar la recuperación con `REBOOT` cuando terminó la parada, M-0 está deshabilitado, no quedan pulsos ni paro pendiente y `AUTO_START = false`. Si el servo estaba habilitado, la secuencia exige confirmación de parada por HLFB. Antes del reinicio, el sketch vuelve a pedir la aplicación del freno, espera 20 ms si se usa freno y deshabilita M-0. En falla puede continuar aunque I/O-5 rechace ese último intento. La rueda carece de contacto de confirmación mecánica: si el freno falló, asegura la rueda antes del reinicio. Tras arrancar con `AUTO_START = false`, M-0 queda deshabilitado y se requiere HOME para recuperar la referencia. Si el servo no confirmó la parada, revisa el equipo en banco. El paro operativo DI-8/STOP conserva su rearme con HOME. Reiniciar el ClearCore no corta la alimentación del motor ni garantiza borrar una falla del servo.

Por USB o TCP escribe `REBOOT` y pulsa Enter. Por MQTT publica `REBOOT` sin retención. Si liberaste manualmente el freno, termina primero el Jog, devuelve el control a M-0 y envía `F`. El comando usa el modo oficial de reinicio normal de Teknic. Al arrancar se recupera el perfil compilado y se pierde la referencia. Con `AUTO_START = false`, envía HOME cuando estés listo; con `true`, la búsqueda comienza automáticamente. [Referencia oficial de ResetBoard](https://teknic-inc.github.io/ClearCore-library/class_clear_core_1_1_sys_manager.html)

## Montaje sin freno

En el sketch, `constexpr bool USAR_FRENO = true;` habilita la secuencia de I/O-5. Para un montaje sin freno mecánico, cambia el valor a `false`, compila y carga el firmware. Un freno de resorte instalado seguirá aplicado si la bobina queda sin tensión.

Con `false`, HOME y los cambios de filtro omiten el accionamiento, las esperas de liberación y aplicación y la comprobación de sobrecarga de I/O-5. El servo mantiene el eje habilitado en posición tras la llegada. Siguen activos HLFB, la vigilancia del servo, los plazos y el paro DI-8. Al bloquearse o completar un paro, el firmware deshabilita M-0; sin alimentación o sin habilitación se pierde la sujeción por par.

La consulta básica muestra `Freno (orden): sin_freno`. En reposo operativo, `L` y `F` responden `ERR freno deshabilitado` y conservan la referencia. El puente MQTT actualizado reconoce este modo.

## USB serie

Al abrir el monitor serie, debajo del nombre del firmware y la autoría aparece el estado de Ethernet. Con dirección asignada verás, por ejemplo, `Red: IP 192.168.1.42`. Con el cable desconectado aparece `Red: sin enlace Ethernet.`. Si hay enlace y el servidor aún no asigna dirección, aparece `Red: esperando IP por DHCP.` y luego la IP cuando esté disponible. El monitor actualiza el aviso si cambia el enlace o la dirección.

Si automatizas consultas por USB, consume el saludo. Dentro del bloque `### ESTADO R2D2 ###` a `### FIN ESTADO ###`, la línea `Red: ` pertenece a la consulta. Fuera de ese bloque es un aviso de red. TCP entrega directamente las respuestas a los comandos.

Conecta el USB tipo B del ClearCore a la computadora y abre su puerto en el monitor serie de Arduino a **115200 baudios**. Envía `?`, luego `H` y, cuando confirme el filtro 1, envía `2`. Selecciona un final de línea (CR, LF o ambos). Todos los comandos se ejecutan al pulsar Enter. Tanto `H` como `HOME` inician una sola búsqueda al completar la línea.

## Estado JSON con EDOJ

El [puente MQTT](../MQTT/README.md) utiliza siempre `EDOJ` por TCP para leer el estado. En MQTT, `?`, `EDO`, `STATUS` y `EDOJ` solicitan la misma instantánea JSON. Directamente por USB o TCP, los tres primeros muestran el estado en texto y `EDOJ` entrega JSON.

Escribe `EDOJ` (todo junto; también acepta `edoj`) y pulsa Enter. En el monitor serie de Arduino selecciona **Nueva línea**, **Retorno de carro** o **Ambos**. Por TCP, abre una sesión al puerto de la rueda (8888 por defecto) y envía la misma orden terminada en CR o LF. La respuesta es un objeto JSON en una sola línea. Ejemplo de lectura directa después de confirmar el filtro 1:

```json
{"servicio":null,"controlador":true,"estado":"en_posicion","filtro":1,"posicion_pulsos":0,"destino_pulsos":0,"objetivo":null,"di6_sensor":false,"freno_orden":"aplicado","m0_habilitado":true,"perfil":{"vel_inicio":1600,"vel":21333,"acel":25600,"acel_inicio":6400},"red":"con_ip","ip":"192.168.0.104","reboot_permitido":true,"reboot_motivo":null,"detalle":null,"rechazo":null,"utc":null}
```

| Campo | Valor del ejemplo | Qué significa |
|---|---|---|
| `servicio` | `null` | Por USB o TCP el campo queda vacío. El puente MQTT indica aquí su propio estado, `activo` o `desconectado`. |
| `controlador` | `true` | El ClearCore está respondiendo. Por MQTT, `false` indica que el puente aún no tiene comunicación confirmada con él y `null` que el puente está fuera de línea. |
| `estado` | `"en_posicion"` | El firmware confirmó la llegada al filtro. Las demás fases son `sin_referencia` (requiere HOME), `buscando_inicio` (HOME en curso), `moviendo` (cambio en curso), `paro_di8` (paro operativo activo o pendiente de rearme), `esperando_home` (listo para recibir un nuevo HOME) y `falla` (movimiento bloqueado por falla). |
| `filtro` | `1` | Número del filtro cuya llegada está confirmada, de 1 a 8. Vale `null` durante una maniobra o cuando se pierde la referencia. |
| `posicion_pulsos` | `0` | Posición comandada por M-0 en el instante de la consulta, en pulsos con signo desde HOME. Cero es el origen del filtro 1. Vale `null` hasta establecer la referencia o si se pierde. La lectura del encoder interno se consulta en MSP. |
| `destino_pulsos` | `0` | Posición calibrada del destino en pulsos desde HOME. Durante un traslado muestra la meta y al llegar conserva la del filtro confirmado. El destino de HOME es 0. Sin destino ni filtro confirmado vale `null`. |
| `objetivo` | `null` | Número de filtro solicitado durante una maniobra. HOME tiene objetivo 1. Aquí está vacío porque la maniobra ya terminó. |
| `di6_sensor` | `false` | El sensor de proximidad está libre al tomar la lectura. `true` indica que detecta metal. El cero de HOME se conserva aunque el sensor vuelva a quedar libre. |
| `freno_orden` | `"aplicado"` | El ClearCore ordenó quitar tensión a la bobina. `liberado` corresponde a energizarla, `desconocido` a una orden sin confirmar y `sin_freno` a una configuración con el freno desactivado. La posición mecánica del freno carece de realimentación. |
| `m0_habilitado` | `true` | El ClearCore mantiene activa la señal Enable de M-0. Es compatible con el eje detenido y el freno aplicado. La llegada se comprueba por separado mediante HLFB. |
| `perfil` | Objeto de cuatro valores | Ajustes de movimiento vigentes en RAM. Las velocidades son topes y las aceleraciones definen las rampas. Al reiniciar se recuperan los valores del sketch. |
| `perfil.vel_inicio` | `1600` | Velocidad máxima de búsqueda de HOME, en pulsos/s. Equivale a 15 rpm del motor con 6400 pulsos/vuelta. |
| `perfil.vel` | `21333` | Velocidad máxima entre filtros, en pulsos/s. Equivale aproximadamente a 200 rpm del motor. |
| `perfil.acel` | `25600` | Aceleración entre filtros, en pulsos/s². Equivale a 240 rpm/s del motor. |
| `perfil.acel_inicio` | `6400` | Aceleración de HOME, en pulsos/s². Equivale a 60 rpm/s del motor. |
| `red` | `"con_ip"` | Ethernet tiene enlace y una IPv4 válida. También puede indicar `sin_enlace` (sin enlace físico), `esperando_dhcp` (enlace activo, pendiente de dirección) o `sin_ip` (modo estático sin dirección válida). |
| `ip` | `"192.168.0.104"` | Dirección IPv4 del ClearCore en esa consulta. Vale `null` cuando no hay una dirección disponible. |
| `reboot_permitido` | `true` | El firmware permitiría `REBOOT` en ese instante. Vuelve a comprobarlo al recibir la orden. El puente MQTT también considera si está ocupado o sin enlace. |
| `reboot_motivo` | `null` | Texto del primer impedimento para reiniciar. Aquí está vacío porque el reinicio está permitido. |
| `detalle` | `null` | En la respuesta directa aparece el motivo registrado al entrar en paro o falla. Aquí no hay diagnóstico pendiente. En MQTT también puede contener un acuse o un diagnóstico del puente. |
| `rechazo` | `null` | El ClearCore deja este campo vacío en `EDOJ`. El puente MQTT lo usa para explicar por qué se rechazó una orden. |
| `utc` | `null` | El ClearCore deja la hora vacía. El puente añade la fecha y hora UTC cuando publica el estado. Su mensaje de desconexión predefinido lleva `null`. |

## Ethernet TCP

1. Alimenta el ClearCore y conecta el puerto rotulado **ETHERNET** a la red del laboratorio. Puede operar con el USB desconectado.
2. De fábrica en este sketch, `IP_ESTATICA = false` solicita la IP por **DHCP**. Consulta la dirección concedida en el servidor DHCP de instrumentación. Para usar **IP estática**, completa `IP_RUEDA` y `MASCARA` con sus cuatro octetos entre llaves, separados por comas. Si la red lo requiere, completa también `PUERTA_ENLACE` y `DNS_RED`. Cambia la bandera a `true` y sube el sketch por USB. La plantilla deja pendientes los valores del observatorio. [Red Ethernet del ClearCore](https://teknic-inc.github.io/ClearCore-library/_ethernet_main.html)
3. Define `CLEARCORE_HOST` en el puente MQTT con la dirección efectiva o el nombre DNS de la rueda. Desde macOS o Linux, con esa variable definida en la terminal, prueba `nc "$CLEARCORE_HOST" 8888`. En Windows puedes usar PuTTY en modo **Raw** con la misma IP y puerto.
4. Escribe una orden por línea y pulsa **Enter**. El servidor acepta CR, LF o CRLF. La respuesta vuelve por esa conexión. Ejemplo de una sesión, con una maniobra terminada antes de enviar la siguiente.

```text
HOME
En posicion. Filtro 1
3
En posicion. Filtro 3
```

El controlador atiende una sesión TCP a la vez. Cierra la sesión para cederla a otra computadora. Durante HOME o un traslado puedes consultar `?`, `EDO`, `STATUS` o `EDOJ` desde USB o la sesión TCP. La fase abarca preparación, giro y asentamiento. La llegada exige pulsos terminados, HLFB estable durante 30 ms y una comprobación posterior a la orden de aplicar el freno. HLFB confirma la posición del eje; la alineación óptica requiere calibración. La desconexión del terminal permite que la maniobra en curso termine. Al reconectar, consulta `?` para conocer el resultado antes de repetir una orden.

### Configurar el puerto y cargarlo por USB

1. Abre el [sketch RuedaR2D2](../codigo/RuedaR2D2/RuedaR2D2.ino) en Arduino IDE. La línea `constexpr uint16_t PUERTO_TCP = 8888;` define el puerto de escucha. Para usar 8888, basta con cargar el sketch tal como está. Para usar otro puerto, cambia ese número antes de subirlo.
2. Conecta la computadora al **USB tipo B del ClearCore**. En Arduino IDE selecciona la placa **Teknic ClearCore** y el puerto USB/COM correspondiente. Pulsa **Verificar** y luego **Subir**. [Guía de carga](programacion.md#cargar-el-ejemplo-completo-de-la-rueda)
3. En cada arranque, el ClearCore abre el servidor TCP en el puerto compilado. Puedes retirar el USB y operar por Ethernet con el controlador alimentado. Si cambiaste el número, usa el mismo en tu cliente TCP y en `CLEARCORE_PORT` del [puente MQTT](../MQTT/README.md). La variable `MQTT_PORT` corresponde al broker.

## Alias y ajustes en RAM por USB y TCP

Las mayúsculas y minúsculas son intercambiables. `H`, `h` y `HOME` ejecutan la misma referencia. Los números `1` a `8` seleccionan filtros. **`?`, `EDO` y `STATUS` devuelven el mismo estado.** Por USB y TCP termina cada orden con Enter (CR, LF o CRLF).

| Orden de ejemplo | Resultado |
|---|---|
| `PERFIL` | Lee los cuatro valores activos con etiquetas: primero velocidad y aceleración de HOME, después velocidad y aceleración del cambio de filtro. |
| `VEL_INICIO 1600` | Usa 1600 pulsos/s en la siguiente búsqueda de referencia. |
| `VEL 12800` | Limita a 12800 pulsos/s el siguiente movimiento entre filtros. |
| `ACEL 25600` | Usa 25600 pulsos/s² para aceleración y desaceleración. |

Envía una orden por vez con un espacio entre nombre y valor. Con 6400 pulsos/vuelta, `VEL` y `VEL_INICIO` admiten enteros de 1 a 253 866 pulsos/s por USB, TCP y MQTT. El sketch calcula el máximo con las 2380 rpm de catálogo, redondea hacia abajo y respeta los 500 kHz de ClearCore. Para `ACEL` y `ACEL_INICIO`, la API acepta de 1 a 4 294 967 295 pulsos/s²; la rampa físicamente alcanzable depende del par y de la carga. Cada escritura válida responde con los cuatro valores leídos de RAM, por ejemplo `PERFIL VEL_INICIO=1600 ACEL_INICIO=6400 VEL=21333 ACEL=25600`. Una orden mal formada devuelve un error. Los cambios de perfil se aceptan en reposo. El plazo total desde que se solicita la habilitación es **10 s para HOME** y **6 s para cambiar filtro**, incluyendo la preparación y el asentamiento. Al vencer, la rueda invalida la referencia, solicita desaceleración y espera confirmación de parada hasta 3 s adicionales. Luego ordena aplicar el freno, espera 20 ms, deshabilita M-0 y bloquea el movimiento. El puente admite 15 s para HOME y 11 s para filtros para recibir el diagnóstico. Al reiniciar el ClearCore se cargan los valores de arranque indicados en ese ejemplo.

 
**Pruebas con el motor solo.** Con 6400 pulsos por vuelta, una rampa simétrica de 25600 pulsos/s² y el eje partiendo y terminando en reposo, el recorrido entre filtros vecinos tarda 1,00 s. El recorrido más largo (1 ↔ 8, siete vueltas) tarda 4,00 s. Quedan 2,00 s del plazo para preparación, freno y confirmación HLFB. Si tarda en habilitarse o asentarse, la protección sigue actuando al cumplirse el plazo. En HOME, la búsqueda de 1,1 vueltas a 1600 pulsos/s tarda unos 4,65 s con rampas. El ciclo completo también puede incluir retroceso inicial, parada en el flanco, corrección y confirmaciones. Para validar en banco, mide desde la orden hasta la respuesta de llegada con HOME empezando dentro y fuera de la marca, y después con 1 → 2, 1 → 8 y 8 → 1. Registra el mayor tiempo frente al plazo correspondiente. Repite la medición al instalar la rueda.

**Freno y eje trabado.** El freno de dos hilos carece de contacto de confirmación mecánica. El sketch comprueba la aceptación de la orden, la sobrecarga del puente H y el estado del servo. Configura y comprueba en MSP el límite de par y la protección por error de seguimiento con la carga real, para que el servo pueda disparar ante un atasco antes del plazo. Para comprobar físicamente que el freno liberó o sujetó hace falta realimentación adicional. Deshabilitar M-0 retira la habilitación de par; la fuente IPC-5 sigue energizada. [Manual del ClearPath](https://teknic.com/files/downloads/clearpath_user_manual.pdf)
