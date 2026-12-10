# Programar y probar la rueda R2D2 desde Windows

## Antes de cargar el sketch

Completa el [cableado](conexiones.md) y configura el motor en MSP según el montaje: [prueba de banco con el motor solo](entonacion.md#prueba-de-banco-sin-rueda) o [Auto-Tune con la rueda instalada](entonacion.md#auto-tune-con-la-rueda-montada). Si necesitas accionar el freno desde I/O-5 durante el ajuste, utiliza el [diagnóstico temporal del sensor y del freno](#diagnóstico-temporal-del-sensor-y-del-freno). Termina el ajuste con el eje detenido, el freno aplicado y el respaldo `.mtr` guardado.

## Cargar el ejemplo completo de la rueda

El [sketch definitivo RuedaR2D2.ino](../codigo/RuedaR2D2/RuedaR2D2.ino) controla el movimiento y el freno y atiende el sensor de referencia y los pulsadores.

1. **Controlador.** Alimenta el ClearCore a 24 V. Conecta su USB tipo B a la PC. Instala **ClearCore Arduino 2 Wrapper Installer** desde la [página de instalación de Teknic](https://teknic-inc.github.io/ClearCore-library/_arduino_i_d_e_install.html). Abre **Arduino IDE 2 → Archivo → Abrir** y selecciona `codigo/RuedaR2D2/RuedaR2D2.ino`. Conserva el nombre de la carpeta y el del archivo. Selecciona **Herramientas → Placa → ClearCore → Teknic ClearCore** y el **puerto COM del ClearCore**.
2. **Banco con motor solo.** Comprueba que la resolución guardada en MSP coincide con `PULSOS_MOTOR`. Marca el eje para contar vueltas y coloca una pestaña que active DI-6 una vez por revolución. La tabla `POSICION_FILTRO` asigna de cero a siete vueltas desde inicio. El movimiento de banco 1 ↔ 8 se calcula en 4,00 s de trayectoria frente al plazo de 6 s con el perfil inicial. [Tiempos previstos y comprobación en banco](comandos.md#alias-y-ajustes-en-ram-por-usb-y-tcp). Mantén `CICLO_POSICIONES = 0` para ensayar las posiciones absolutas y `AUTO_START = false` durante el diagnóstico inicial.
3. **Carga.** Pulsa **Verificar** y después **Subir** (flecha derecha). Abre **Herramientas → Monitor serie**, selecciona **115200** y envía **?**. Consulta también `PERFIL` y verifica la respuesta de banco `PERFIL VEL_INICIO=1600 ACEL_INICIO=6400 VEL=21333 ACEL=25600`. Con `?` verás el estado de DI-6 y filtro 0 (posición desconocida). Comprueba la entrada con la pestaña antes de habilitar movimiento.
4. **Referencia.** Con el servo alimentado, ajustado, sin alarmas y con espacio para girar, envía **H**. Habilita el motor, comprueba HLFB, libera el freno y busca la marca. Si la entrada ya está activa, primero retrocede para salir de ella. Captura el flanco, compensa la desaceleración, regresa a la cuenta del flanco y sujeta el eje. Espera el mensaje de llegada antes de enviar otra orden.
5. **Selección.** Envía **2** para probar el filtro vecino. Verifica centro y sentido. Luego prueba **1** y el resto de los filtros. En banco, 1 → 8 avanza siete vueltas y 8 → 1 las deshace. Tras cada llegada confirmada por HLFB aplica el freno y mantiene el servo habilitado. Con `AUTO_START = true` la misma secuencia de referencia se ejecuta una vez al arrancar.

Las órdenes se atienden una por una. El monitor serie no sirve como paro de emergencia. Ante una falla el ejemplo invalida el cero, pide parada al servo y aplica el freno de respaldo si no consigue confirmar la parada. Revisa el mensaje, el mecanismo y las alertas de MSP antes de reiniciar. Si el filtro se mueve físicamente respecto al eje del motor, vuelve a referenciar.

## Recuperar el ClearCore si desaparece el puerto COM

Si la PC se reinicia durante la carga y Arduino IDE deja de reconocer el ClearCore, puedes volver a subir el sketch mediante el cargador de arranque (*bootloader*). Teknic protege esa zona de memoria durante la programación normal. [Cargador de arranque del ClearCore](https://teknic-inc.github.io/ClearCore-library/BootloaderMain.html)

1. **Prepara la conexión.** Con la rueda detenida y asegurada, mantén el ClearCore alimentado a 24 V y conecta su **USB tipo B** directamente a la PC con un cable de datos. Cierra el monitor serie. Si Windows muestra **Teknic ClearPath System**, ese puerto corresponde al motor y sirve para MSP.
2. **Pulsa RESET dos veces seguidas** en el ClearCore, como un doble clic. Con la conexión USB reconocida, los LED recorren **I/O-5 → I/O-0** y la luz inferior sube y baja de intensidad. En el Explorador de archivos de Windows debe aparecer la unidad **`CLEAR_BOOT`**. [Indicadores del cargador](https://teknic-inc.github.io/ClearCore-library/BootloaderBlinks.html)
3. **Vuelve a cargar el sketch.** En Arduino IDE selecciona **Herramientas → Placa → ClearCore → Teknic ClearCore**. En **Herramientas → Puerto**, elige el COM que apareció tras el doble RESET. Windows puede asignarle otro número. Abre el sketch de la rueda y pulsa **Subir**. [Sketch RuedaR2D2](../codigo/RuedaR2D2/RuedaR2D2.ino) · [Configuración de Arduino IDE para ClearCore](https://teknic-inc.github.io/ClearCore-library/_arduino_i_d_e_install.html)
4. **Comprueba la recuperación.** Al terminar la carga, vuelve a seleccionar el puerto si cambió. Abre el monitor serie a **115200 baudios**, selecciona **Nueva línea** y envía `EDOJ`. Recibir una línea JSON con `"controlador":true` confirma que el sketch responde sin tener que ordenar un movimiento.

| Qué observas después del doble RESET | Qué comprobar |
|---|---|
| Los LED recorren **I/O-0 → I/O-5** y la luz inferior está apagada. | El cargador está activo y aún espera la conexión USB. Prueba otro cable de datos y otro puerto USB de la PC. |
| Aparece **`CLEAR_BOOT`**, pero Arduino IDE sigue sin mostrar el COM. | Windows ya reconoció el cargador. Abre **Administrador de dispositivos → Puertos (COM y LPT)**, identifica el puerto que aparece al conectar el ClearCore y vuelve a abrir **Herramientas → Puerto** en el IDE. |

## Referenciar la rueda y seleccionar un filtro

Al encender, inicia con **posición desconocida**. El ClearCore conoce los pulsos que ordenó y recibe HLFB. El encoder del servo es incremental y sus cuentas internas no se transmiten por M-0. La pestaña en la rueda establece el origen físico.

1. Habilita el eje y libera el freno. Si DI-6 ya está activa, retrocede lentamente hasta que quede libre y deja margen para la aproximación. Define un límite de recorrido también para esta maniobra.
2. Aproxima a baja velocidad, siempre en el mismo sentido. En la transición de **libre a detectada**, registra el contador de posición comandada y ordena una parada controlada. Conserva el contador del flanco para compensar el recorrido durante la desaceleración. Si la marca no aparece en 1,1 periodos de marca, detén la búsqueda, registra falla y conserva el estado de posición desconocida.
3. Alinea el flanco de activación con el centro óptico del filtro 1. Repite la referencia desde distintas posiciones y comprueba la repetibilidad.
4. Verifica los ocho centros de la tabla con la escala real de la transmisión. Las órdenes de posición ignoran DI-6, incluso al cruzar el cero. Prueba 8 → 1, 1 → 8 y 1 → 5 (cuatro vueltas en banco).
5. Verifica físicamente los filtros 1 a 8 y el regreso al 1. Reinicia con la marca libre y luego con la marca activa. En ambos casos la rutina debe identificar el mismo filtro 1. Tras perder alimentación, mover la rueda manualmente o detectar pérdida de referencia, vuelve a buscar el cero antes de aceptar otro filtro.

### Prueba de banco del pulsador PARO (DI-8)

Usa el sketch **RuedaR2D2** y conserva `AUTO_START = false` durante la prueba y el rearme manual. Los sketches aislados de diagnóstico y el control directo desde MSP requieren sus propios medios de paro. [Diagrama DI-8](conexiones.md#pulsador-paro-en-di-8)

1. Con el eje en reposo, mantén PARO pulsado. Consulta `?`: debe indicar filtro 0 y `Estado: paro_di8`. Envía HOME y comprueba que el eje permanece deshabilitado. Suelta el botón y comprueba que esa orden previa no se ejecuta.
2. Tras soltar DI-8 durante al menos 30 ms, consulta `?` y verifica `Estado: esperando_home`. Prueba seleccionar un filtro: debe rechazarse. Envía ahora un HOME nuevo por USB o TCP, o por MQTT cuando el puente publique `esperando_home`. Debe referenciar, confirmar el filtro 1 y aceptar filtros nuevamente, sin reiniciar el controlador. Con el pulsador DI-7 habilitado en el sketch, repite la prueba con `STOP`. Espera `esperando_home`, deja DI-7 libre al menos 30 ms y púlsalo durante al menos 30 ms. Debe confirmar el filtro 1. Ya en reposo, suelta y vuelve a pulsar DI-7 para comprobar que también repite HOME con la rueda inicializada. Comprueba también el arranque con DI-8 sostenido.
3. Con el banco despejado, repite la prueba primero durante la búsqueda HOME y luego durante un traslado a baja velocidad. Comprueba la desaceleración, la sujeción del eje y el bloqueo también desde TCP o MQTT. Verifica que soltar PARO no reanuda la orden interrumpida. Si aparece «Parada sin confirmar» o una falla técnica, HOME permanece bloqueado. Comprueba físicamente la rueda, corrige la causa y reinicia el controlador.

## Si una prueba no responde

| Síntoma | Comprobación inicial |
|---|---|
| Arduino IDE no muestra puerto COM | Cable de datos **tipo B al ClearCore**, alimentación de 24 V, placa seleccionada y controlador USB del instalador Teknic |
| MSP no detecta el servo | Cable **Micro-B al motor**, alimentación desde la IPC-5 y versión de MSP para ClearPath MC/SD |
| DI-6 siempre da el mismo valor | Verifica el cambio con una pestaña de acero a corta distancia, la etiqueta de tensión y los tres bornes del sensor |
| El freno no libera | Verifica puente H, orden a escala completa y tensión entre IO-5 y + con la bobina conectada. El mínimo especificado en la bobina es 20 VDC |
| El eje gira pero nunca se confirma llegada | Revisa en MSP las alertas, el modo HLFB, la portadora de 482 Hz, el cable M-0 y el criterio de posición alcanzada |
| Los ocho filtros acumulan error angular | Comprueba la relación de transmisión y los pulsos de entrada por vuelta configurados en MSP. Verifica si existe deslizamiento mecánico |

## Diagnóstico temporal del sensor y del freno

1. Descarga de Teknic **ClearCore Arduino 2 Wrapper Installer**. Instala el paquete en Windows. Incluye Arduino IDE, el soporte de la placa y los ejemplos. Instala también **ClearPath MSP** para motores **MC/SD de alimentación DC**. Son aplicaciones distintas. [Instalación oficial para Arduino IDE](https://teknic-inc.github.io/ClearCore-library/_arduino_i_d_e_install.html) · [Descargas de Teknic](https://teknic.com/downloads/)
2. Para el diagnóstico inicial deja la **IPC-5 apagada**, asegura la rueda y alimenta el ClearCore con 24 V. Conecta la PC al **USB tipo B del ClearCore**.
3. En Arduino IDE selecciona **Herramientas → Placa → ClearCore → Teknic ClearCore** y el puerto COM que aparece al conectar el controlador. Abre un sketch nuevo y pega el programa siguiente.
4. Pulsa **Verificar** y luego **Subir**. Abre el monitor serie a **115200**. El sketch se ejecuta después de la carga y en cada arranque. Arranca con el freno aplicado. El mismo programa muestra los cambios de DI-6 y recibe las órdenes del freno.

```cpp
#include "ClearCore.h"

void setup() {
    ConnectorIO5.Mode(Connector::OUTPUT_H_BRIDGE);
    ConnectorIO5.State(0);
    ConnectorDI6.Mode(Connector::INPUT_DIGITAL);
    Serial.begin(115200);
}

void loop() {
    static int anterior = -1;
    int marca = ConnectorDI6.State() != 0;
    if (marca != anterior) {
        Serial.println(marca ? "DI-6: marca detectada" : "DI-6: libre");
        anterior = marca;
    }
    if (Serial.available()) {
        char c = Serial.read();
        if (c == 'L' || c == 'F') {
            bool ok = ConnectorIO5.State(c == 'L' ? INT16_MAX : 0);
            if (!ok) Serial.println("I/O-5 rechazo la orden.");
            else Serial.println(c == 'L' ? "Orden de liberar" : "Orden de aplicar");
        }
    }
    delay(1);
}
```

**Prueba de HOME.** Con la rueda inmóvil, acerca la pieza de acero a la **cara sensible del sensor de proximidad LJ12A3 conectado a DI-6**. Comprueba que aparece «marca detectada». Retírala de esa misma cara hasta que aparezca «libre».

**Prueba del freno.** Con el eje asegurado y detenido, envía `L` para energizar la bobina y liberar el freno. Envía `F` para aplicar el freno al terminar. Un clic puede corresponder al mecanismo del freno. Comprueba la actuación en el banco y la tensión entre los bornes indicados abajo. La salida conserva su orden al cerrar el monitor.

El MPC034-24-003-T lleva dos hilos de bobina y carece de contacto de posición. El sketch verifica que I/O-5 acepte la orden, espera 30 ms y comprueba la indicación de sobrecarga del puente H antes de mover. HLFB informa del servo. Una bobina desconectada o un freno atascado pueden pasar inadvertidos en esa comprobación. Tras confirmar la llegada, se quita tensión y se esperan 20 ms para la sujeción. [Manual del freno, pág. 6](https://teknic.com/files/downloads/brake_manual.pdf#page=6) · [Tiempos del MPC034-24-003-T](https://teknic.com/products/spring-applied-power-off-brakes/NEMA-34-brake/)

Con la rueda asegurada, verifica primero el freno sin ordenar movimiento. Configura I/O-5 una vez y, desde tu programa de banco, usa las siguientes instrucciones en los momentos indicados. Si mides con multímetro, mide **entre los bornes IO-5 y + del mismo conector**.

| Acción | Instrucción C++ | Resultado esperado |
|---|---|---|
| Inicializar al arranque | `ConnectorIO5.Mode(Connector::OUTPUT_H_BRIDGE);` y luego `ConnectorIO5.State(0);` | Aproximadamente 0 V, freno aplicado |
| Liberar antes del movimiento | `ConnectorIO5.State(INT16_MAX);` y luego `delay(20);` | Aproximadamente 24 V en valor absoluto, eje liberado |
| Sujetar después de detenerse | `ConnectorIO5.State(0);` y luego `delay(10);` | Freno aplicado antes de retirar el par del servo |

### Ejemplo opcional de movimiento relativo

Si usas este ejemplo de Teknic como ensayo independiente, hazlo después de entonar el motor y antes de subir el sketch definitivo.

Para el primer movimiento desde el controlador, abre **Archivo → Ejemplos** y localiza **MovePositionRelative** en los ejemplos ClearCore para ClearPath-SD. Guarda una copia. El original ejecuta una secuencia repetitiva sin gestionar el freno de esta rueda. Antes de subirlo, adapta la secuencia:

1. Conserva la configuración de M-0 para paso/dirección y la lectura de HLFB para ASG con PWM bipolar a 482 Hz. Inicializa I/O-5 con el freno aplicado. Mantén las alarmas visibles y exige un nuevo mando después de una falla.
2. Con la rueda en reposo, habilita M-0 con `ConnectorM0.EnableRequest(true)` y verifica que el servo esté listo y sin alertas. Limita el tiempo de espera y señaliza falla si no está listo.
3. Sustituye los movimientos repetidos por **un desplazamiento corto solicitado por el operador**. Elige velocidad y aceleración bajas para la carga real. Libera el freno, espera al menos 20 ms y llama a `ConnectorM0.Move(pulsos)`. Para un ensayo de 1/100 de vuelta **del motor**, calcula los pulsos como la resolución de entrada dividida entre 100 y redondeada.
4. Para declarar llegada, comprueba que terminó la emisión de pulsos con `StepsComplete()` y que el motor confirma posición con `HlfbState() == MotorDriver::HLFB_ASSERTED`. Supervisa alertas y usa un plazo acorde con el recorrido. Si vence, cancela el movimiento, solicita una parada controlada si sigue disponible e informa una falla. La expiración del plazo por sí sola no demuestra que la rueda se detuvo.
5. Con el eje detenido, aplica el freno. Espera al menos 10 ms si vas a deshabilitar el servo. Comprueba el sentido físico del movimiento y regístralo antes de probar la búsqueda del cero.

[Ejemplo de puente H](https://teknic-inc.github.io/ClearCore-library/_digital_i_o_examples_2_write_h_bridge_output_2_write_h_bridge_output_8cpp-example.html) · [Ejemplo de posición relativa](https://teknic-inc.github.io/ClearCore-library/_clear_path_mode_examples_2_clear_path-_s_d__series_2_move_position_relative_2_move_position_relative_8cpp-example.html)
