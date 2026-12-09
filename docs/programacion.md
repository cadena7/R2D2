# Programar y probar la rueda R2D2 desde Windows

Para operar por USB o por Ethernet consulta la [guía de comandos y ejemplos de conexión](comandos.md).

## Cargar el ejemplo completo de la rueda

El sketch [RuedaR2D2.ino](../codigo/RuedaR2D2/RuedaR2D2.ino) integra el servo en M-0, el freno en I/O-5 y la referencia NPN en DI-6. En un banco nuevo, realiza primero las pruebas individuales de los apartados 1 a 3. Para el ejemplo integrado, sigue esta secuencia:

1. **Motor, una vez por configuración.** Conecta el USB Micro-B del ClearPath a la PC, abre **ClearPath MSP** y aplica los ajustes del apartado 2. Desactiva la búsqueda automática del motor al habilitar. Guarda la configuración. Anota los pulsos de entrada por vuelta y verifica **ASG-Position w/Measured Torque, 482 Hz**.
2. **Controlador.** Alimenta el ClearCore a 24 V. Conecta su USB tipo B a la PC. Instala **ClearCore Arduino 2 Wrapper Installer** siguiendo el apartado 1. Abre **Arduino IDE 2 → Archivo → Abrir** y selecciona `codigo/RuedaR2D2/RuedaR2D2.ino`. Conserva el nombre de la carpeta y el del archivo. Selecciona **Herramientas → Placa → ClearCore → Teknic ClearCore** y el **puerto COM del ClearCore**.
3. **Banco con motor solo.** Configura en MSP 12800 pulsos de entrada por vuelta o copia el valor efectivo a `PULSOS_MOTOR`. Marca el eje para contar vueltas y coloca una pestaña que active DI-6 una vez por revolución. La tabla `POSICION_FILTRO` asigna de cero a siete vueltas desde inicio. Al cargar el sketch, consulta `PERFIL` y verifica la respuesta `PERFIL 3200 12800 12800`. El movimiento de banco 1 ↔ 8 se calcula en 8 s de trayectoria frente al plazo de 10 s. [Tiempos previstos y comprobación en banco](comandos.md#alias-y-ajustes-en-ram-por-usb-y-tcp). Mantén `CICLO_POSICIONES = 0` para ensayar las posiciones absolutas y `AUTO_START = false` durante el diagnóstico inicial.
4. **Carga.** Pulsa **Verificar** y después **Subir** (flecha derecha). Abre **Herramientas → Monitor serie**, selecciona **115200** y envía **?**. Verás el estado de DI-6 y filtro 0 (posición desconocida). Comprueba la entrada con la pestaña antes de habilitar movimiento.
5. **Referencia.** Con el servo alimentado, ajustado, sin alarmas y con espacio para girar, envía **H**. Habilita el motor, comprueba HLFB, libera el freno y busca la marca. Si la entrada ya está activa, primero retrocede para salir de ella. Captura el flanco, compensa la desaceleración, regresa a la cuenta del flanco y sujeta el eje. Espera el mensaje de llegada antes de enviar otra orden.
6. **Selección.** Envía **2** para probar el filtro vecino. Verifica centro y sentido. Luego prueba **1** y el resto de los filtros. En banco, 1 → 8 avanza siete vueltas y 8 → 1 las deshace. Tras cada llegada confirmada por HLFB aplica el freno y mantiene el servo habilitado. Con `AUTO_START = true` la misma secuencia de referencia se ejecuta una vez al arrancar.

Las órdenes se atienden una por una. El monitor serie no sirve como paro de emergencia. Ante una falla el ejemplo invalida el cero, pide parada al servo y aplica el freno de respaldo si no consigue confirmar la parada. Revisa el mensaje, el mecanismo y las alertas de MSP antes de reiniciar. Si el filtro se mueve físicamente respecto al eje del motor, vuelve a referenciar.

### Prueba de banco del pulsador PARO (DI-8)

Usa el sketch **RuedaR2D2** y conserva `AUTO_START = false` durante la prueba y el rearme manual. Los sketches aislados de diagnóstico y el control directo desde MSP requieren sus propios medios de paro. [Diagrama DI-8](conexiones.md#pulsador-paro-en-di-8)

1. Con el eje en reposo, mantén PARO pulsado. Consulta `?`: debe indicar filtro 0 y `PARO DI-8.`. Envía HOME y comprueba que el eje permanece deshabilitado. Suelta el botón y comprueba que esa orden previa no se ejecuta.
2. Tras soltar DI-8 durante al menos 30 ms, consulta `?` y verifica `PARO: esperando HOME.`. Prueba seleccionar un filtro: debe rechazarse. Envía ahora un HOME nuevo por USB o TCP, o por MQTT cuando el puente publique `esperando_home`. Debe referenciar, confirmar el filtro 1 y aceptar filtros nuevamente, sin reiniciar el controlador. Repite con DI-8 sostenido al encender.
3. Con el banco despejado, repite la prueba primero durante la búsqueda HOME y luego durante un traslado a baja velocidad. Comprueba la desaceleración, la sujeción del eje y el bloqueo también desde TCP o MQTT. Verifica que soltar PARO no reanuda la orden interrumpida. Si aparece «Parada sin confirmar» o una falla técnica, HOME permanece bloqueado. Comprueba físicamente la rueda, corrige la causa y reinicia el controlador.

## 1. Preparar la PC y probar el USB del ClearCore

1. Descarga de Teknic **ClearCore Arduino 2 Wrapper Installer**. Instala el paquete en Windows. Incluye Arduino IDE, el soporte de la placa y los ejemplos. Instala también **ClearPath MSP** para motores **MC/SD de alimentación DC**. Son aplicaciones distintas. [Instalación oficial para Arduino IDE](https://teknic-inc.github.io/ClearCore-library/_arduino_i_d_e_install.html) · [Descargas de Teknic](https://teknic.com/downloads/)
2. Para el diagnóstico inicial deja la **IPC-5 apagada**, asegura la rueda y alimenta el ClearCore con 24 V. Conecta la PC al **USB tipo B del ClearCore**.
3. En Arduino IDE selecciona **Herramientas → Placa → ClearCore → Teknic ClearCore** y el puerto COM que aparece al conectar el controlador. Abre un sketch nuevo y pega el programa siguiente.
4. Pulsa **Verificar** y luego **Subir**. Abre el monitor serie a **115200**. El sketch se ejecuta después de la carga y en cada arranque. Solo lee DI-6 y mantiene el freno aplicado.

```cpp
#include "ClearCore.h"

void setup() {
    ConnectorIO5.Mode(Connector::OUTPUT_H_BRIDGE);
    ConnectorIO5.State(0);
    ConnectorDI6.Mode(Connector::INPUT_DIGITAL);
    Serial.begin(115200);
}

void loop() {
    bool marcaDetectada = ConnectorDI6.State() != 0;
    Serial.println(marcaDetectada ? "DI-6: marca detectada" : "DI-6: libre");
    delay(250);
}
```

Acerca y retira una pieza de acero con la rueda inmóvil. Debes ver ambos mensajes en el monitor. El intervalo de 250 ms facilita leer esta prueba de banco. En la rutina de referencia conviene detectar el flanco con una lectura rápida o una interrupción y medir la repetibilidad a la velocidad elegida. [API Arduino de ClearCore](https://teknic-inc.github.io/ClearCore-library/ArduinoRef.html)

## 2. Configurar el motor por su propio USB

Para ajustar el servo al montaje y respaldar su configuración, sigue la [guía de entonación del motor](entonacion.md).

1. Con la alimentación desconectada, comprueba el montaje, el cable de potencia y el cable de control según [Conexiones](conexiones.md). Deja el eje sujeto si puede moverse al liberar el freno. Energiza la electrónica y la IPC-5, conecta el **Micro-B trasero del motor** a la PC y abre **ClearPath MSP**. Comprueba el modelo detectado y guarda una copia de los parámetros iniciales.
2. Selecciona **Step and Direction**, con formato de entrada **Step + Direction**. Anota el valor efectivo de **Input Resolution**, en pulsos de mando por vuelta del motor. Para esta puesta en marcha, la búsqueda del cero la coordina el ClearCore mediante DI-6. Revisa que el servo no tenga programada una búsqueda automática incompatible al habilitarse.
3. En **Advanced → High Level Feedback**, selecciona **ASG-Position w/Measured Torque** y portadora de **482 Hz**. Usa los mismos ajustes en el ClearCore. HLFB permite comprobar que el eje se asentó dentro de la tolerancia programada.
4. Antes de un jog o del **Auto-Tune**, asegura el espacio de giro y prepara un mando que mantenga el freno liberado durante la prueba. El sketch de diagnóstico anterior mantiene la bobina apagada. Para liberar el eje desde el ClearCore usa el mando del apartado 3. Durante el ajuste, deja que MSP dirija el movimiento y suspende las órdenes de paso del ClearCore. Sigue el asistente con la carga mecánica prevista y un recorrido compatible con la rueda. Si el eje sigue frenado, interrumpe la prueba.
5. Guarda los ajustes en el motor, exporta una copia a la PC y verifica los valores al reconectar MSP. Para operar desde ClearCore basta el cable de control M-0 entre los dos equipos. El USB del motor puede retirarse al terminar la configuración.

El encoder interno tiene **12 800 cuentas/vuelta** y la resolución de posicionamiento del modelo Enhanced es **6 400 cuentas/vuelta**. En Step and Direction, el número de pulsos de mando por vuelta lo determina **Input Resolution** en MSP. El sketch de banco usa la opción **12 800 pulsos/vuelta**. [Ajuste de resolución en MSP](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=197) [Manual ClearPath MC/SD](https://teknic.com/files/downloads/clearpath_user_manual.pdf) · [Configuración usada por el ejemplo de posición de Teknic](https://teknic-inc.github.io/ClearCore-library/_clear_path_mode_examples_2_clear_path-_s_d__series_2_move_position_relative_2_move_position_relative_8cpp-example.html)

## 3. Comprobar el freno y hacer el primer movimiento

El MPC034-24-003-T lleva dos hilos de bobina y carece de contacto de posición. El sketch verifica que I/O-5 acepte la orden, espera 30 ms y comprueba la indicación de sobrecarga del puente H antes de mover. HLFB informa del servo. Una bobina desconectada o un freno atascado pueden pasar inadvertidos en esa comprobación. Tras confirmar la llegada, se quita tensión y se esperan 20 ms para la sujeción. [Manual del freno, pág. 6](https://teknic.com/files/downloads/brake_manual.pdf#page=6) · [Tiempos del MPC034-24-003-T](https://teknic.com/products/spring-applied-power-off-brakes/NEMA-34-brake/)

Con la rueda asegurada, verifica primero el freno sin ordenar movimiento. Configura I/O-5 una vez y, desde tu programa de banco, usa las siguientes instrucciones en los momentos indicados. Si mides con multímetro, mide **entre los bornes IO-5 y + del mismo conector**.

| Acción | Instrucción C++ | Resultado esperado |
|---|---|---|
| Inicializar al arranque | `ConnectorIO5.Mode(Connector::OUTPUT_H_BRIDGE);` y luego `ConnectorIO5.State(0);` | Aproximadamente 0 V, freno aplicado |
| Liberar antes del movimiento | `ConnectorIO5.State(INT16_MAX);` y luego `delay(20);` | Aproximadamente 24 V en valor absoluto, eje liberado |
| Sujetar después de detenerse | `ConnectorIO5.State(0);` y luego `delay(10);` | Freno aplicado antes de retirar el par del servo |

Para probar la liberación durante el ajuste con MSP, puedes cargar una copia del sketch de diagnóstico que acepte órdenes por el monitor serie. Añade este bloque al inicio de `loop()`. Envía **L** para liberar o **F** para sujetar. Envía F solo con el eje detenido. Esta variante de banco conserva el último estado aunque cierres el monitor serie. Antes de abandonar la prueba, comprueba que el freno volvió a sujetar.

```cpp
if (Serial.available() > 0) {
    char orden = Serial.read();
    if (orden == 'L') {
        ConnectorIO5.State(INT16_MAX);
    } else if (orden == 'F') {
        ConnectorIO5.State(0);
    }
}
```

Para el primer movimiento desde el controlador, abre **Archivo → Ejemplos** y localiza **MovePositionRelative** en los ejemplos ClearCore para ClearPath-SD. Guarda una copia. El original ejecuta una secuencia repetitiva sin gestionar el freno de esta rueda. Antes de subirlo, adapta la secuencia:

1. Conserva la configuración de M-0 para paso/dirección y la lectura de HLFB para ASG con PWM bipolar a 482 Hz. Inicializa I/O-5 con el freno aplicado. Mantén las alarmas visibles y exige un nuevo mando después de una falla.
2. Con la rueda en reposo, habilita M-0 con `ConnectorM0.EnableRequest(true)` y verifica que el servo esté listo y sin alertas. Limita el tiempo de espera y señaliza falla si no está listo.
3. Sustituye los movimientos repetidos por **un desplazamiento corto solicitado por el operador**. Elige velocidad y aceleración bajas para la carga real. Libera el freno, espera al menos 20 ms y llama a `ConnectorM0.Move(pulsos)`. Para un ensayo de 1/100 de vuelta **del motor**, calcula los pulsos como la resolución de entrada dividida entre 100 y redondeada.
4. Para declarar llegada, comprueba que terminó la emisión de pulsos con `StepsComplete()` y que el motor confirma posición con `HlfbState() == MotorDriver::HLFB_ASSERTED`. Supervisa alertas y usa un plazo acorde con el recorrido. Si vence, cancela el movimiento, solicita una parada controlada si sigue disponible e informa una falla. La expiración del plazo por sí sola no demuestra que la rueda se detuvo.
5. Con el eje detenido, aplica el freno. Espera al menos 10 ms si vas a deshabilitar el servo. Comprueba el sentido físico del movimiento y regístralo antes de probar la búsqueda del cero.

[Ejemplo de puente H](https://teknic-inc.github.io/ClearCore-library/_digital_i_o_examples_2_write_h_bridge_output_2_write_h_bridge_output_8cpp-example.html) · [Ejemplo de posición relativa](https://teknic-inc.github.io/ClearCore-library/_clear_path_mode_examples_2_clear_path-_s_d__series_2_move_position_relative_2_move_position_relative_8cpp-example.html)

## 4. Referenciar la rueda y seleccionar un filtro

Al encender, inicia con **posición desconocida**. El ClearCore conoce los pulsos que ordenó y recibe HLFB. El encoder del servo es incremental y sus cuentas internas no se transmiten por M-0. La pestaña en la rueda establece el origen físico.

1. Habilita el eje y libera el freno. Si DI-6 ya está activa, retrocede lentamente hasta que quede libre y deja margen para la aproximación. Define un límite de recorrido también para esta maniobra.
2. Aproxima a baja velocidad, siempre en el mismo sentido. En la transición de **libre a detectada**, registra el contador de posición comandada y ordena una parada controlada. Conserva el contador del flanco para compensar el recorrido durante la desaceleración. Si la marca no aparece en 1,1 periodos de marca, detén la búsqueda, registra falla y conserva el estado de posición desconocida.
3. Alinea el flanco de activación con el centro óptico del filtro 1. Repite la referencia desde distintas posiciones y comprueba la repetibilidad.
4. Verifica los ocho centros de la tabla con la escala real de la transmisión. Las órdenes de posición ignoran DI-6, incluso al cruzar el cero. Prueba 8 → 1, 1 → 8 y 1 → 5 (cuatro vueltas en banco).
5. Verifica físicamente los filtros 1 a 8 y el regreso al 1. Reinicia con la marca libre y luego con la marca activa. En ambos casos la rutina debe identificar el mismo filtro 1. Tras perder alimentación, mover la rueda manualmente o detectar pérdida de referencia, vuelve a buscar el cero antes de aceptar otro filtro.

## Si una prueba no responde

| Síntoma | Comprobación inicial |
|---|---|
| Arduino IDE no muestra puerto COM | Cable de datos **tipo B al ClearCore**, alimentación de 24 V, placa seleccionada y controlador USB del instalador Teknic |
| MSP no detecta el servo | Cable **Micro-B al motor**, alimentación desde la IPC-5 y versión de MSP para ClearPath MC/SD |
| DI-6 siempre da el mismo valor | Verifica el cambio con una pestaña de acero a corta distancia, la etiqueta de tensión y los tres bornes del sensor |
| El freno no libera | Verifica puente H, orden a escala completa y tensión entre IO-5 y + con la bobina conectada. El mínimo especificado en la bobina es 20 VDC |
| El eje gira pero nunca se confirma llegada | Revisa en MSP las alertas, el modo HLFB, la portadora de 482 Hz, el cable M-0 y el criterio de posición alcanzada |
| Los ocho filtros acumulan error angular | Comprueba la relación de transmisión y los pulsos de entrada por vuelta configurados en MSP. Verifica si existe deslizamiento mecánico |
