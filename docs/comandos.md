# Comandos de la rueda R2D2

El ClearCore recibe órdenes por USB serie y por TCP desde que arranca. Ambos puertos controlan el mismo eje y comparten el filtro seleccionado, la referencia y el estado de falla. Para alternar entre puertos, espera la respuesta de la maniobra en curso.

| Orden | Cuándo usarla | Acción y respuesta |
|---|---|---|
| `?`, `EDO` o `STATUS` | Al conectar o para comprobar la última maniobra | Muestra DI-6 activa o libre, el último filtro confirmado y si hay una falla bloqueada. El filtro 0 indica posición desconocida. |
| `H` o `HOME` | Para establecer o repetir el cero | Habilita el servo, libera el freno y busca lentamente la activación de DI-6. Si empieza sobre la marca, primero retrocede. Regresa al flanco capturado, fija el cero y responde `En posicion. Filtro 1`. Admite minúsculas. |
| `1` a `8` | Después de establecer el cero | Mueve al filtro indicado, confirma la llegada mediante HLFB, aplica el freno y responde `En posicion. Filtro N`. Si ya está allí, responde `Filtro ya seleccionado.` |
| `PERFIL` | Consultar ajustes | Lee la velocidad de inicio, la velocidad entre filtros y la aceleración activas. |
| `VEL_INICIO n` | Ajustar la búsqueda | Fija en RAM la velocidad máxima de referencia en pulsos/s. |
| `VEL n` | Ajustar los movimientos | Fija en RAM la velocidad máxima entre filtros en pulsos/s. |
| `ACEL n` | Ajustar la rampa | Fija en RAM la aceleración y desaceleración en pulsos/s². |

Con `AUTO_START = false`, el primer movimiento requiere `H` o `HOME`. Una selección prematura recibe `Primero envia H.`. Con `AUTO_START = true`, el arranque hace la misma búsqueda y después acepta órdenes. Tras un paro operativo DI-8, consulta `?`. Cuando el botón esté libre y aparezca `PARO: esperando HOME.`, envía una nueva orden H o HOME por USB o red para volver al filtro 1. Soltar el botón por sí solo mantiene el eje detenido. En una falla técnica bloqueada puedes consultar `?`. Para recuperar el movimiento, corrige la causa y reinicia.

## USB serie

Conecta el USB tipo B del ClearCore a la computadora y abre su puerto en el monitor serie de Arduino a **115200 baudios**. Envía `?`, luego `H` y, cuando confirme el filtro 1, envía `2`. Los comandos cortos se ejecutan al recibir el carácter. Puedes usar el monitor con o sin final de línea. Si escribes `HOME`, la H inicia la búsqueda.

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

El controlador atiende una sesión TCP a la vez. Cierra la sesión para cederla a otra computadora. El firmware procesa órdenes de forma secuencial. Durante un movimiento mantiene la conexión TCP y atiende las siguientes órdenes cuando termina la maniobra. La desconexión del terminal permite que la maniobra en curso termine. Al reconectar, consulta `?` para conocer el resultado antes de repetir una orden.

### Configurar el puerto y cargarlo por USB

1. Abre el [sketch RuedaR2D2](../codigo/RuedaR2D2/RuedaR2D2.ino) en Arduino IDE. La línea `constexpr uint16_t PUERTO_TCP = 8888;` define el puerto de escucha. Para usar 8888, basta con cargar el sketch tal como está. Para usar otro puerto, cambia ese número antes de subirlo.
2. Conecta la computadora al **USB tipo B del ClearCore**. En Arduino IDE selecciona la placa **Teknic ClearCore** y el puerto USB/COM correspondiente. Pulsa **Verificar** y luego **Subir**. [Guía de carga](programacion.md#cargar-el-ejemplo-completo-de-la-rueda)
3. En cada arranque, el ClearCore abre el servidor TCP en el puerto compilado. Puedes retirar el USB y operar por Ethernet con el controlador alimentado. Si cambiaste el número, usa el mismo en tu cliente TCP y en `CLEARCORE_PORT` del [puente MQTT](../MQTT/README.md). La variable `MQTT_PORT` corresponde al broker.

## Alias y ajustes en RAM por USB y TCP

Las mayúsculas y minúsculas son intercambiables. `H`, `h` y `HOME` ejecutan la misma referencia. Los números `1` a `8` seleccionan filtros. **`?`, `EDO` y `STATUS` devuelven el mismo estado.** Termina los comandos de texto con Enter (CR o LF). En USB también se conserva la ejecución inmediata de los comandos cortos.

| Orden de ejemplo | Resultado |
|---|---|
| `PERFIL` | Lee los tres valores activos en orden de velocidad de inicio, velocidad entre filtros y aceleración. |
| `VEL_INICIO 3200` | Usa 3200 pulsos/s en la siguiente búsqueda de referencia. |
| `VEL 12800` | Limita a 12 800 pulsos/s el siguiente movimiento entre filtros. |
| `ACEL 12800` | Usa 12 800 pulsos/s² para aceleración y desaceleración. |

Envía una orden por vez con un espacio entre nombre y valor. Se admiten enteros de 1 a 12 800 (límite elegido para el protocolo de banco). Cada escritura válida responde con los tres valores leídos de RAM, por ejemplo `PERFIL 3200 12800 12800`. Una orden mal formada devuelve un error. El controlador procesa las órdenes entre maniobras. El plazo total desde que se solicita la habilitación es **20 s para HOME** y **10 s para cambiar filtro**, incluyendo la preparación y el asentamiento. Al vencer, la rueda invalida la referencia, solicita desaceleración y espera confirmación de parada hasta 3 s adicionales. Luego ordena aplicar el freno, espera 20 ms, deshabilita M-0 y bloquea el movimiento. El puente admite 25 s para HOME y 15 s para filtros para recibir el diagnóstico. Al reiniciar el ClearCore se cargan **3200, 12 800 y 12 800**, respectivamente.

 
**Pruebas con el motor solo.** Con 12 800 pulsos por vuelta, una rampa simétrica de 12 800 pulsos/s² y el eje partiendo y terminando en reposo, el recorrido entre filtros vecinos tarda 2,00 s. El recorrido más largo (1 ↔ 8, siete vueltas) tarda 8,00 s. Frente a la protección de 10 s quedan 2,00 s para preparación, freno y confirmación HLFB. Las esperas programadas consumen al menos 0,11 s de ese margen. Si tarda en habilitarse o asentarse, la protección sigue actuando al cumplirse el plazo. En HOME, la búsqueda de 1,1 vueltas a 3200 pulsos/s tarda unos 4,65 s con rampas. El ciclo completo también puede incluir retroceso inicial, parada en el flanco, corrección y confirmaciones. Para validar en banco, mide desde la orden hasta la respuesta de llegada con HOME empezando dentro y fuera de la marca, y después con 1 → 2, 1 → 8 y 8 → 1. Registra el mayor tiempo frente al plazo correspondiente. Repite la medición al instalar la rueda.

**Freno y eje trabado.** El freno de dos hilos carece de contacto de confirmación mecánica. El sketch comprueba la aceptación de la orden, la sobrecarga del puente H y el estado del servo. Configura y comprueba en MSP el límite de par y la protección por error de seguimiento con la carga real, para que el servo pueda disparar ante un atasco antes del plazo. Para comprobar físicamente que el freno liberó o sujetó hace falta realimentación adicional. Deshabilitar M-0 retira la habilitación de par; la fuente IPC-5 sigue energizada. [Manual del ClearPath](https://teknic.com/files/downloads/clearpath_user_manual.pdf)
