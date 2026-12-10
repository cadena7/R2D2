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
| `?`, `EDO`, `STATUS` o `EDOJ` | Solicita el estado JSON. Con el puente libre y conectado, envía `EDOJ` por TCP. Durante un movimiento del puente solicita una lectura al ClearCore y agrupa las consultas pendientes. Durante otras órdenes o sin enlace publica la última instantánea disponible. |
| `HOME` o `H` | Busca la marca y establece el filtro 1 |
| `1` … `8` | Mueve al filtro indicado cuando existe referencia |
| `L` | Orden de ingeniería para liberar el freno con el eje asegurado y detenido. Invalida la referencia. |
| `F` | Orden de ingeniería para aplicar el freno. Tras `L`, se requiere HOME para volver a seleccionar filtros. |

La respuesta a la prueba se publica en `detalle` como `FRENO L OK` o `FRENO F OK` tras consultar el controlador. Confirma el mando eléctrico. La bobina carece de contacto de posición. El operador debe enviar `F` al terminar la prueba.

La interfaz puede habilitar el botón cuando `reboot_permitido` sea `true` en una lectura vigente y haya conexión. Si vale `false`, muestra `reboot_motivo` (primer impedimento); cuando se permite, el motivo vale `null`. El estado básico muestra `REBOOT_POSIBLE: si` o, por ejemplo, `REBOOT_POSIBLE: no - freno liberado manualmente`. Tanto `?` como `EDOJ` se pueden consultar directamente por USB o TCP. La propia consulta de estado conserva el permiso informado por el firmware. El puente bloquea el botón mientras tramita una orden de operación, tiene un paro pendiente, pierde el enlace o el firmware omite el permiso. El ClearCore vuelve a comprobar las condiciones al recibir `REBOOT` + Enter. El acuse `REBOOT OK` indica aceptación. Si DI-8 se activa mientras se transmite el acuse, el firmware cancela el reinicio y atiende el paro. Consulta el estado tras la reconexión.

Desde la interfaz también puedes solicitar un único `REBOOT` en estado `falla`. Consulta y registra antes el diagnóstico. Una falla al liberar o aplicar el freno, incluso con sobrecarga del puente H, permite intentar la recuperación con `REBOOT` cuando terminó la parada, M-0 está deshabilitado, no quedan pulsos ni paro pendiente y `AUTO_START = false`. Si el servo estaba habilitado, la secuencia exige confirmación de parada por HLFB. Antes del reinicio, el sketch vuelve a pedir la aplicación del freno, espera 20 ms si se usa freno y deshabilita M-0. En falla puede continuar aunque I/O-5 rechace ese último intento. La rueda carece de contacto de confirmación mecánica: si el freno falló, asegura la rueda antes del reinicio. Tras arrancar con `AUTO_START = false`, M-0 queda deshabilitado y se requiere HOME para recuperar la referencia. Si el servo no confirmó la parada, revisa el equipo en banco. El paro operativo DI-8/STOP conserva su rearme con HOME. Reiniciar el ClearCore no corta la alimentación del motor ni garantiza borrar una falla del servo.

Para reiniciar el ClearCore publica `REBOOT` sin retención en `oan/control/1.5m/r2d2/rueda/cmd`. Tras el acuse, el puente publica la pérdida temporal de enlace y vuelve a consultar el controlador al reconectar. El puente no reenvía el reinicio.

Para solicitar el paro operativo publica `S` o `STOP` en `oan/control/1.5m/r2d2/rueda/cmd` sin retención. El puente lo transmite incluso mientras espera el fin de HOME o de un traslado. Sin enlace al controlador, publica un rechazo y descarta la solicitud. Comprueba el resultado en el tópico de estado: filtro desconocido y `paro_di8`, `esperando_home` o `falla`. Tras un paro recuperable, espera `esperando_home` y envía HOME o pulsa el botón HOME habilitado en DI-7. Actualiza juntos el puente y el firmware para usar este comando.

El servicio atiende una maniobra a la vez. Rechaza órdenes inválidas, durante una maniobra, sin conexión confirmada o con falla. Una entrega marcada como retenida se descarta. Usa siempre retain desactivado en el publicador: MQTT 3.1.1 puede entregar las publicaciones en vivo sin la marca de retención. Después de perder un enlace, espera el estado actualizado antes de decidir si corresponde enviar una nueva orden.

## Estado para la interfaz

Suscríbete a `oan/control/1.5m/r2d2/rueda/estado`. Cada publicación es una instantánea JSON con QoS 1 y retención.

### Ejemplos para la interfaz

Estos mensajes ilustran una orden de selección del filtro 3 con freno habilitado y el perfil de banco.

**Movimiento hacia el filtro 3.** La interfaz puede mostrar «Moviendo al filtro 3». El destino está en `objetivo` y el filtro confirmado sigue en `null`.

```json
{
  "servicio": "activo",
  "controlador": true,
  "red": "con_ip",
  "ip": "192.168.1.42",
  "estado": "moviendo",
  "filtro": null,
  "objetivo": 3,
  "posicion_pulsos": 8200,
  "destino_pulsos": 12800,
  "di6_sensor": false,
  "freno_orden": "liberado",
  "reboot_permitido": false,
  "reboot_motivo": "maniobra en curso",
  "m0_habilitado": true,
  "perfil": {
    "vel_inicio": 1600,
    "vel": 21333,
    "acel": 25600,
    "acel_inicio": 6400
  },
  "detalle": null,
  "rechazo": null,
  "utc": "2026-12-08T20:15:28+00:00"
}
```

**Llegada confirmada al filtro 3.** La interfaz puede mostrar «Filtro 3 en posición». El puente ya comprobó la llegada. En esta publicación todavía está cerrando la orden y actualizará el permiso de reinicio en el siguiente sondeo.

```json
{
  "servicio": "activo",
  "controlador": true,
  "red": "con_ip",
  "ip": "192.168.1.42",
  "estado": "en_posicion",
  "filtro": 3,
  "objetivo": null,
  "posicion_pulsos": 12800,
  "destino_pulsos": 12800,
  "di6_sensor": false,
  "freno_orden": "aplicado",
  "reboot_permitido": false,
  "reboot_motivo": "Puente ocupado",
  "m0_habilitado": true,
  "perfil": {
    "vel_inicio": 1600,
    "vel": 21333,
    "acel": 25600,
    "acel_inicio": 6400
  },
  "detalle": "En posicion. Filtro 3",
  "rechazo": null,
  "utc": "2026-12-08T20:15:30+00:00"
}
```

**Falla durante el traslado.** Como desenlace alternativo, el cambio excedió el plazo de 6 segundos y el servo tampoco confirmó la parada de respaldo. La interfaz puede mostrar «Falla», presentar `detalle` y mantener deshabilitado el botón de reinicio mientras `reboot_permitido` sea `false`.

```json
{
  "servicio": "activo",
  "controlador": true,
  "red": "con_ip",
  "ip": "192.168.1.42",
  "estado": "falla",
  "filtro": null,
  "objetivo": null,
  "posicion_pulsos": null,
  "destino_pulsos": null,
  "di6_sensor": false,
  "freno_orden": "aplicado",
  "reboot_permitido": false,
  "reboot_motivo": "parada del eje sin confirmar",
  "m0_habilitado": false,
  "perfil": {
    "vel_inicio": 1600,
    "vel": 21333,
    "acel": 25600,
    "acel_inicio": 6400
  },
  "detalle": "Cambio de filtro excedio 6000 ms. Parada sin confirmar. Revisar rueda y freno.",
  "rechazo": null,
  "utc": "2026-12-08T20:15:37+00:00"
}
```

### Campos del mensaje

El puente publica la lectura del sensor HOME como `di6_sensor`. También acepta `di6` de versiones anteriores del firmware. Actualiza primero el puente y usa `di6_sensor` en los clientes MQTT.

| Campo | Interpretación |
|---|---|
| `servicio` | `activo` o `desconectado`. El último testamento MQTT marca la pérdida de conexión del puente cuando el broker la detecta. |
| `controlador` | `true` después de una consulta TCP válida, `false` cuando está pendiente o falla la comunicación y `null` cuando el puente está fuera de línea. |
| `estado` | `sin_controlador`, `orden_enviada`, `sin_referencia`, `buscando_inicio`, `moviendo`, `en_posicion`, `paro_di8`, `esperando_home`, `falla` o `desconocido`. |
| `filtro`, `objetivo` | Filtro confirmado y destino solicitado, respectivamente. Un valor desconocido se publica como `null`. |
| `freno_orden` | Misma orden eléctrica que muestra `?`: `aplicado` (bobina sin tensión), `liberado` (bobina energizada), `desconocido` (sin orden aceptada) o `sin_freno` (`USAR_FRENO = false`). El freno carece de sensor de posición mecánica. El puente publica `null` si todavía espera la lectura, pierde el enlace o consulta un firmware anterior que omite el campo. |
| `posicion_pulsos`, `destino_pulsos` | Posición comandada actual de M-0 y posición calibrada del destino en pulsos con signo desde HOME. En el banco ambas valen 0 al llegar al filtro 1 y 6400 al llegar al 2. Durante HOME solo se conoce el destino (0). Sin lectura, sin referencia ni destino o con firmware anterior se publican como `null`. |
| `m0_habilitado` | Habilitación externa solicitada por M-0: `true` o `false`. Sin lectura, con firmware anterior o sin enlace: `null`. |
| `di6_sensor` | Última consulta de la marca NPN. `true` indica marca activa. Sin una lectura disponible se publica `null`. |
| `red`, `ip` | Estado Ethernet y dirección IPv4 informados por el ClearCore en EDOJ. Sin lectura vigente ambos valen `null`. |
| `perfil` | Ajustes activos en RAM. `vel_inicio` y `vel` se expresan en pulsos/s. `acel_inicio` y `acel` se expresan en pulsos/s². Vale `null` sin lectura disponible. |
| `reboot_permitido`, `reboot_motivo` | Permiso efectivo de reinicio y motivo del bloqueo. El motivo vale `null` cuando se permite. El puente también bloquea el botón cuando está ocupado o sin enlace. |
| `detalle`, `rechazo` | Respuesta del controlador o diagnóstico de transporte, y motivo del rechazo de una orden si lo hubo. |
| `utc` | Hora UTC de publicación. El testamento predeterminado lleva `null`. |

**Criterio de llegada para la interfaz.** Muestra «llegó» cuando el servicio esté activo, el controlador conectado, el estado sea `en_posicion` y el filtro coincida con el solicitado. `orden_enviada` indica que el puente transmitió el comando. Al enviar HOME o un filtro, el puente solicita también `EDOJ` y publica `moviendo` o `buscando_inicio` cuando el ClearCore informa que está ejecutando esa maniobra. Incluye preparación y asentamiento. Una orden muy corta puede pasar directamente a la llegada confirmada. El puente consulta `EDOJ` después del acuse de llegada y comprueba el destino antes de publicar la llegada. El estado describe los datos disponibles del controlador, incluida la limitación de lazo abierto del freno.

Tras pulsar DI-8, el puente publica `paro_di8` mientras el botón está activo o la liberación sigue pendiente. Cuando publique `esperando_home`, envía `H` o `HOME` al tópico de comandos, o pulsa de nuevo el botón HOME si DI-7 está habilitado. El puente espera la referencia confirmada. La interfaz debe exigir la orden del operador y mantenerla sin retención. Actualiza el puente y el sketch juntos para reconocer los dos estados.

## Comprobación y recuperación

Con los hosts configurados, observa primero el estado y espera una conexión válida. Desde otra terminal puedes enviar las órdenes de prueba, esperando la llegada entre mensajes:

```sh
mosquitto_sub -h "$MQTT_HOST" -t oan/control/1.5m/r2d2/rueda/estado -v
```

```sh
mosquitto_pub -h "$MQTT_HOST" -t oan/control/1.5m/r2d2/rueda/cmd -m HOME
mosquitto_pub -h "$MQTT_HOST" -t oan/control/1.5m/r2d2/rueda/cmd -m 3
```

El puente usa `EDOJ` para todas las consultas de estado y requiere un firmware que responda en JSON. Una respuesta inválida invalida la lectura y activa la reconexión. En reposo, el puente espera 0,5 s desde la última respuesta antes del siguiente sondeo automático. Hay como máximo dos sondeos automáticos por segundo en reposo. Para un movimiento propio se intercala una consulta inicial de fase y después se atienden consultas de estado a petición hasta recibir la respuesta final del movimiento. El sondeo periódico también detecta maniobras iniciadas por USB o por el pulsador. La respuesta de llegada dispara enseguida la consulta de confirmación. Si pierde TCP, invalida el filtro y reintenta con espera creciente de 1 a 30 segundos. Si se corta una maniobra, el eje podría terminarla físicamente. Al recuperar TCP, la primera operación es consultar el estado. El puente nunca repite el movimiento por reconexión. Paho mantiene su propio ciclo de reconexión al broker y vuelve a publicar la instantánea al recuperar MQTT. Si la propia interfaz pierde el broker, debe marcar los datos como desconectados hasta volver a recibir estado.

## Dependencias y órdenes de ingeniería

Para la computadora definitiva está preparado [install.sh](install.sh). Ejecutado desde el checkout en Ubuntu con `python3-venv` disponible, crea `.venv` bajo MQTT e instala las versiones de [requirements.txt](requirements.txt). La muestra de Supervisor usa el intérprete de ese entorno.

En `oan/control/1.5m/r2d2/rueda/cmd`, `h` y `home` son equivalentes. `?`, `edo`, `edoj` y `status` solicitan el mismo estado. Con la rueda libre se consulta por TCP. Durante un movimiento del puente puedes pedir otra lectura de los pulsos. Durante otras órdenes o sin enlace se publica la instantánea disponible. Para leer los ajustes envía `PERFIL`. Por USB o TCP el firmware responde en una línea con los pares de HOME y de cambio de filtro: `PERFIL VEL_INICIO=1600 ACEL_INICIO=6400 VEL=21333 ACEL=25600` con los valores de arranque. Actualiza el puente antes del firmware para interpretar las etiquetas. Para escribirlos envía, por ejemplo, `VEL_INICIO 1600`, `VEL 21333` o `ACEL_INICIO 6400` para HOME y `ACEL 25600` para filtros. También puedes enviar `VEL 32000` para pedir 300 rpm. El firmware valida la velocidad según la resolución y el motor; actualiza tanto el puente como el sketch para usar el rango ampliado. La respuesta llega por `oan/control/1.5m/r2d2/rueda/estado` en el campo `perfil`, por ejemplo `{"vel_inicio":1600,"vel":21333,"acel":25600,"acel_inicio":6400}`. Cada consulta `EDOJ` actualiza también el perfil, incluidos los cambios hechos por USB. Un rechazo se indica en `rechazo`. Los ajustes se pierden al reiniciar el controlador. [Unidades, rangos y valores de arranque](../docs/comandos.md#alias-y-ajustes-en-ram-por-usb-y-tcp)
