# Puente MQTT de la rueda R2D2

La interfaz del observatorio publica una orden en el broker. El proceso Python en Ubuntu la entrega por TCP al ClearCore y publica la respuesta y las lecturas de estado. Debe haber una sola instancia del puente por rueda. El servicio ocupa la sesión TCP del controlador. Durante el control remoto, usa MQTT para las maniobras y reserva el USB para el diagnóstico local coordinado.

## Configuración

El [servicio](puente.py) usa Python 3.10 o posterior y `paho-mqtt==1.6.1`. El [ejemplo de Supervisor](supervisor.conf.example) muestra el directorio, el intérprete, las variables y la política de reinicio. Ajusta la ruta al repositorio en Ubuntu y elige un intérprete con Paho disponible. El argumento `-B` evita escribir bytecode. [Paho MQTT 1.6.1](https://pypi.org/project/paho-mqtt/1.6.1/)

| Variable | Valor inicial | Uso |
|---|---|---|
| `MQTT_HOST` | Vacío | IP o nombre del broker del observatorio |
| `MQTT_PORT` | 1883 | Puerto MQTT 3.1.1 sobre TCP |
| `CLEARCORE_HOST` | Vacío | IP o nombre del controlador |
| `CLEARCORE_PORT` | 8888 | Debe coincidir con `PUERTO_TCP` en el sketch |

Una dirección vacía deja ese enlace en espera de configuración. Después de editar las variables de Supervisor, aplica la configuración al proceso. El ejemplo presupone un broker de laboratorio con acceso por TCP sin credenciales.

## Órdenes de la interfaz

Publica **texto ASCII**, una orden por mensaje, en `oan/control/1.5m/r2d2/rueda/cmd`, con **QoS 0 y retain desactivado**. El puente abre una sesión limpia y se suscribe al conectar. El protocolo TCP completo se describe en la [guía del controlador](../docs/comandos.md).

| Mensaje | Operación |
|---|---|
| `HOME` o `H` | Busca la marca y establece el filtro 1 |
| `1` … `8` | Mueve al filtro indicado cuando existe referencia |

El servicio atiende una maniobra a la vez. Rechaza órdenes inválidas, durante una maniobra, sin conexión confirmada o con falla. Una entrega marcada como retenida se descarta. Usa siempre retain desactivado en el publicador: MQTT 3.1.1 puede entregar las publicaciones en vivo sin la marca de retención. Después de perder un enlace, espera el estado actualizado antes de decidir si corresponde enviar una nueva orden.

## Estado para la interfaz

Suscríbete a `oan/control/1.5m/r2d2/rueda/estado`. Cada publicación es una instantánea JSON con QoS 1 y retención. Por ejemplo, al comprobar la llegada al filtro 3:

```json
{"servicio":"activo","controlador":true,"estado":"en_posicion","filtro":3,"objetivo":null,"di6":false,"detalle":"En posicion. Filtro 3","rechazo":null,"utc":"2026-12-08T20:15:30+00:00"}
```

| Campo | Interpretación |
|---|---|
| `servicio` | `activo` o `desconectado`. El último testamento MQTT marca la pérdida de conexión del puente cuando el broker la detecta. |
| `controlador` | `true` después de una consulta TCP válida, `false` cuando está pendiente o falla la comunicación y `null` cuando el puente está fuera de línea. |
| `estado` | `sin_controlador`, `sin_referencia`, `buscando_inicio`, `moviendo`, `en_posicion`, `paro_di8`, `esperando_home`, `falla` o `desconocido`. |
| `filtro`, `objetivo` | Filtro confirmado y destino solicitado, respectivamente. Un valor desconocido se publica como `null`. |
| `di6` | Última consulta de la marca NPN. `true` indica marca activa. Durante la maniobra o sin datos se publica `null`. |
| `detalle`, `rechazo` | Respuesta del controlador o diagnóstico de transporte, y motivo del rechazo de una orden si lo hubo. |
| `utc` | Hora UTC de publicación. El testamento predeterminado lleva `null`. |

**Criterio de llegada para la interfaz.** Muestra «llegó» cuando el servicio esté activo, el controlador conectado, el estado sea `en_posicion` y el filtro coincida con el solicitado. `moviendo` y `buscando_inicio` significan que el puente envió la orden y espera el resultado. El sketch atiende las órdenes en serie y entrega la respuesta final después de comprobar HLFB y accionar el freno. El puente consulta `?` después de esa respuesta y comprueba el destino antes de publicar la llegada. El estado describe los datos disponibles del controlador, incluida la limitación de lazo abierto del freno.

Tras pulsar DI-8, el puente publica `paro_di8` mientras el botón está activo o la liberación sigue pendiente. Cuando publique `esperando_home`, envía una nueva orden `HOME` al tópico de comandos. El puente espera la referencia confirmada. La interfaz debe exigir la orden del operador y mantenerla sin retención. Actualiza el puente y el sketch juntos para reconocer los dos estados.

## Comprobación y recuperación

Con los hosts configurados, observa primero el estado y espera una conexión válida. Desde otra terminal puedes enviar las órdenes de prueba, esperando la llegada entre mensajes:

```sh
mosquitto_sub -h "$MQTT_HOST" -t oan/control/1.5m/r2d2/rueda/estado -v
```

```sh
mosquitto_pub -h "$MQTT_HOST" -t oan/control/1.5m/r2d2/rueda/cmd -m HOME
mosquitto_pub -h "$MQTT_HOST" -t oan/control/1.5m/r2d2/rueda/cmd -m 3
```

En reposo, el puente espera 0,5 s desde la última respuesta antes del siguiente sondeo automático. Hay como máximo dos sondeos automáticos por segundo y una sola petición TCP pendiente. Durante un movimiento enviado por el puente, el sondeo periódico se suspende. La respuesta de llegada dispara enseguida la consulta de confirmación. Si pierde TCP, invalida el filtro y reintenta con espera creciente de 1 a 30 segundos. Si se corta una maniobra, el eje podría terminarla físicamente. Al recuperar TCP, la primera operación es consultar el estado. El puente nunca repite el movimiento por reconexión. Paho mantiene su propio ciclo de reconexión al broker y vuelve a publicar la instantánea al recuperar MQTT. Si la propia interfaz pierde el broker, debe marcar los datos como desconectados hasta volver a recibir estado.

## Dependencias y órdenes de ingeniería

Para la computadora definitiva está preparado [install.sh](install.sh). Ejecutado desde el checkout en Ubuntu con `python3-venv` disponible, crea `.venv` bajo MQTT e instala las versiones de [requirements.txt](requirements.txt). La muestra de Supervisor usa el intérprete de ese entorno.

En `oan/control/1.5m/r2d2/rueda/cmd`, `h` y `home` son equivalentes. `?`, `edo` y `status` solicitan el mismo estado. Con la rueda libre se consulta por TCP. Durante una orden o sin enlace se publica la instantánea disponible. Para leer los ajustes envía `PERFIL`. Para escribirlos envía, por ejemplo, `VEL_INICIO 3200`, `VEL 12800` o `ACEL 12800`. Usa el sketch que incluye estos comandos. La respuesta llega por `oan/control/1.5m/r2d2/rueda/estado` en el campo `perfil`, por ejemplo `{"vel_inicio":3200,"vel":12800,"acel":12800}`. Es la última lectura explícita de los tres parámetros. Envía `PERFIL` al conectar o después de ajustar por USB para actualizarla. Un rechazo se indica en `rechazo`. Los ajustes se pierden al reiniciar el controlador. [Unidades, rangos y valores de arranque](../docs/comandos.md#alias-y-ajustes-en-ram-por-usb-y-tcp)
