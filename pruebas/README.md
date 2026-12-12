# Prueba de movimientos por TCP

Con la rueda ya referenciada y en reposo, deja libre la única sesión TCP del ClearCore. Si el puente MQTT está activo, detén el servicio durante la prueba para evitar su reconexión automática. Reserva también el control por USB y el pulsador HOME durante la prueba.

Desde la raíz del repositorio, con Python 3.8 o posterior y su biblioteca estándar, ejecuta el comando de tu terminal.

| Terminal | Comando |
|---|---|
| macOS o Ubuntu | `bash pruebas/movimientos.sh` |
| Windows PowerShell | `.\pruebas\movimientos.ps1` |
| Windows con ejecución de scripts restringida | `py -3 -B .\pruebas\movimientos.py` |

Introduce la IPv4, el puerto (Enter acepta 8888), el número de cambios y la pausa en segundos (`0`, `0.5` o `0,5`). Después elige el modo de movimiento.

- **Secuencial** (`S` o Enter). Avanza un filtro por cambio. Desde el 7, tres cambios recorren 8, 1 y 2.
- **Aleatorio** (`A`). Cada cambio elige con igual probabilidad uno de los siete filtros distintos del último confirmado por `EDOJ`. Puede volver a un filtro anterior tras pasar por otro.

En el perfil de banco, **de 8 a 1 el motor retrocede siete vueltas**.

La prueba consulta `EDOJ` al inicio y exige `en_posicion`. Solo manda selectores del 1 al 8 y consultas `EDOJ`. Tras recibir el acuse de llegada comprueba el filtro confirmado por el controlador. La pausa empieza entonces y se omite al terminar. Esta comprobación depende del servo y del firmware. La alineación óptica requiere verificación física.

Al primer rechazo, fallo de comunicación o posición sin confirmar, la prueba termina y cuenta ese intento como fallido. El aviso muestra el intento, el total previsto, los filtros de origen y destino y el motivo. Si falla la conexión inicial, se registran cero intentos. Interrumpir la prueba por pérdida de enlace no garantiza que el eje se detenga. Los cambios pendientes quedan fuera del total de intentos. Los resultados se muestran únicamente en la terminal. Al finalizar, vuelve a iniciar el puente si lo detuviste.

## Tiempos de cambio

Cada cambio se mide en segundos desde el envío del número de filtro hasta que `EDOJ` confirma la llegada al destino. La medición incluye la comunicación TCP y excluye la consulta inicial y las pausas. La terminal muestra cada duración con tres decimales. El resumen calcula el mínimo, el máximo y el promedio de los cambios confirmados, incluso si la prueba termina por falla o Ctrl+C. Para el mínimo y el máximo indica el intento y los filtros de origen y destino. En caso de empate exacto conserva el primer intento.

## Interrumpir con Ctrl+C

Con la sesión TCP abierta, pulsa **Ctrl+C una vez** durante el movimiento o la pausa. El programa cancela los siguientes cambios y envía `STOP` inmediatamente por la misma conexión. `STOP RECIBIDO` confirma la recepción. El programa consulta `EDOJ` hasta observar `paro_di8` o `esperando_home`, con un plazo de 6 segundos. Si hay falla o se pierde el enlace, el paro queda sin confirmar. Al terminar muestra el resumen y sale con código 130.

Para reanudar, espera `esperando_home`, ejecuta HOME y vuelve a iniciar la prueba. Durante las preguntas iniciales todavía no hay conexión para enviar el paro.

**Ctrl+C es un paro operativo por red.** Depende de la terminal, la conexión y el controlador. Ante peligro físico utiliza el paro de emergencia del equipo.
