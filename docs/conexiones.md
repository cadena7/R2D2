# Conexiones del banco R2D2

Haz el cableado con las fuentes desconectadas. Antes de manipular la alimentación del servo, espera la descarga de la IPC-5 según su [manual](https://teknic.com/files/downloads/IPC3-5_manual.pdf). Localiza cada puerto por el nombre impreso en la carcasa. En los esquemas, S identifica la señal del puerto y G corresponde al borne GND.

| Origen | Destino | Función |
|---|---|---|
| Red de CA, con cable `IPC35-CABLE110` de la cotización | Entrada de la IPC-5 | Alimentación de potencia |
| Salida de la IPC-5, con `CPM-CABLE-PWR-MS120` | Conector de potencia del ClearPath CPM-SDSK-3432P-ELS | Bus de 75 VDC exclusivo del motor |
| Fuente `PWR-IO-24VDC` | Entrada de alimentación del ClearCore CLCR-4-13, respetando + y retorno | 24 V para el controlador, el sensor y la salida del freno |
| M-0 del ClearCore, con `CPM-CABLE-CTRL-MU120` | Conector de control de ocho pines del ClearPath | Habilitación, paso, dirección y retorno HLFB |
| Pulsador HOME opcional, contacto seco NA | DI-7 y GND | Solicitar referencia desde el panel |
| Pulsador PARO, contacto seco NA | DI-8 y GND | Solicitar parada controlada y bloquear el movimiento |
| Sensor de proximidad | DI-6 | Marca física de cero de la rueda |
| Bobina del freno | I/O-5 | Liberación y sujeción del eje |

La IPC-5 entrega una tensión superior a la admisible por el ClearCore, el sensor y el freno. Conserva esos tres equipos en el circuito de 24 V. [Manual de ClearCore, alimentación y conector de motor](https://teknic.com/files/downloads/clearcore_user_manual.pdf) · [Diagrama general Teknic](https://teknic.com/files/downloads/clearcore_system_diagram.pdf)

## Alimentación del ClearCore en POWER

Con los rótulos del controlador derechos, localiza **POWER** en la esquina inferior derecha, junto a I/O-5. Con la fuente apagada, conecta la salida de corriente continua de la **PWR-IO-24VDC** a la bornera enchufable de tres posiciones como indica el dibujo.

![Vista superior del ClearCore y cableado de POWER. De izquierda a derecha, +V de la fuente al positivo, −V al retorno central y el borne de chasis al bastidor cuando el montaje no asegura la puesta a tierra.](img/clearcore-power-24v.png)

| Posición en POWER, en la orientación del dibujo | Conexión |
|---|---|
| Izquierda, `+` | Salida `+V` de la fuente de 24 VDC. |
| Centro, símbolo de retorno | Salida `−V` de la fuente (0 V). |
| Derecha, símbolo de chasis | Conecta al bastidor con continuidad a tierra de protección (PE) si el montaje del ClearCore no proporciona ya esa unión. |

Antes de insertar la bornera, Teknic recomienda comprobar la polaridad. Con la bornera fuera del controlador y la fuente encendida, mide entre el contacto izquierdo (punta roja) y el central (punta negra). Debes leer aproximadamente **+24 VDC**. Apaga la fuente antes de enchufar la bornera en POWER. [Manual ClearCore, pág. 6, vista superior](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=6) · [Págs. 8–9, fuente, cableado y conexión de chasis](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=8)

## Sensor LJ12A3-4-Z/BX en DI-6

Usa la variante **NPN normalmente abierta, de tres hilos, marcada 6–36 VDC**. Comprueba la etiqueta antes de aplicar 24 V. La variante con sufijo de 5 V requiere otra alimentación.

Con POWER abajo a la derecha, **DI-6 es el último conector de la fila superior**, a la derecha de DI-7. [Vista superior del fabricante, pág. 6](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=6)

![Vista superior del ClearCore con DI-6 resaltado. Cable negro a DI-6, azul a GND y café a +24 V.](img/clearcore-di6-vista-superior.png)

En el equipo los tres contactos se identifican como **DI-6, GND y +**. En el esquema del fabricante, **S** corresponde a la entrada **DI-6** y **G** a **GND**. Usa una segunda bornera de tres posiciones del mismo paquete para este sensor.

| Cable del sensor | Contacto físico del puerto DI-6 |
|---|---|
| Café, alimentación | `+` |
| Azul, retorno | `GND` (G en el esquema) |
| Negro, salida NPN | `DI-6` (S en el esquema) |

Al detectar metal, el sensor lleva DI-6 hacia GND y el ClearCore registra la entrada como activa. La entrada ya tiene polarización interna. Fija el sensor al bastidor y coloca una sola pestaña de acero en la rueda. El alcance nominal es de 4 mm. Como ajuste inicial, prueba unos 2 mm y comprueba a mano la holgura en toda la vuelta y una sola activación por revolución. [Ficha del LJ12A3-4-Z/BX](https://www.hadex.cz/spec/e897.pdf) · [clearcore_user_manual.pdf, pág. 13, diagrama Digital “NPN” Sensor](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=13)

## Pulsador HOME opcional en DI-7

Usa un pulsador momentáneo de contacto seco normalmente abierto (marcado **NA** o **NO**). Con las fuentes apagadas, localiza **DI-7**, el segundo conector desde la derecha en la fila superior. Conecta **COM a GND** y **NA a DI-7** en esa misma bornera. Si solo tiene dos terminales de contacto, conecta uno a cada borne en cualquier orden. Deja **+** libre. El ClearCore polariza la entrada internamente: al pulsar, el contacto la lleva a GND y el controlador la lee activa. El contacto funciona sin alimentación externa. [Manual de ClearCore, pág. 13, «Switch or Relay Contact»](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=13)

![Vista superior con DI-7 señalado. NA del pulsador a DI-7, COM a GND y borne + libre.](img/clearcore-di7-vista-superior.png)

**Habilitación.** En el [sketch](../codigo/RuedaR2D2/RuedaR2D2.ino), el pulsador instalado está habilitado por defecto (`PULSADOR_HOME = true`). Si el ClearCore conserva la versión con el pulsador deshabilitado, carga el sketch actualizado. Al aceptar una pulsación estable de 30 ms en reposo, el monitor serie USB muestra `HOME solicitado en DI-7.` una vez y el controlador ejecuta la misma referencia que `H`. Al completar la maniobra muestra `En posicion. Filtro 1`. DI-7 solicita el movimiento y el sensor en DI-6 indica dónde está el cero. Las pulsaciones durante una maniobra se descartan. Al encender y al terminar cada maniobra, el botón debe estar suelto al menos 30 ms para admitir una nueva pulsación. Una falla bloqueada también inhibe el botón.

**Prueba de banco.** Con el eje preparado y el pulsador habilitado, pulsa y suelta una vez. Vuelve a pulsarlo durante la búsqueda y mantenlo hasta que termine: debe quedar en el filtro 1 tras una sola búsqueda. Suelta el botón y vuelve a pulsarlo en reposo para iniciar otra. Sin instalar el pulsador puedes dejar la bandera en `false`.

## Pulsador PARO en DI-8

Con las fuentes apagadas y POWER abajo a la derecha, localiza **DI-8**, el tercer conector de la fila superior contando desde la derecha. Usa un pulsador momentáneo de contacto seco normalmente abierto igual al de HOME. Dentro de la bornera DI-8, **de izquierda a derecha**:

| Izquierda · DI-8 | Centro · GND | Derecha · + |
|---|---|---|
| Contacto NA del pulsador | Contacto COM del pulsador | Libre |

![Vista superior y conexión del contacto NA entre DI-8 y GND.](img/clearcore-di8-vista-superior.png)

Si el pulsador tiene solo dos terminales, conecta uno a DI-8 y el otro a GND. El [sketch de la rueda](../codigo/RuedaR2D2/RuedaR2D2.ino) vigila DI-8 desde el arranque, incluso cuando el HOME de DI-7 está desactivado. El paro se inicia al pulsar. Tras detenerse, el eje queda deshabilitado y, si se usa freno, el controlador ordena aplicarlo. Suelta DI-8 y espera el estado `Estado: esperando_home`. Un nuevo `H` o `HOME` por USB o red habilita el eje y busca de nuevo el filtro 1. Con `PULSADOR_HOME = true`, también puedes rearmar con una nueva pulsación de DI-7 después de que el contacto haya quedado libre y estable. [Cableado de un contacto seco, manual ClearCore pág. 13](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=13)

**Alcance del paro.** DI-8 solicita un paro operativo por software. El controlador pide desaceleración, espera hasta 3 s por la confirmación de parada, ordena aplicar el freno y deshabilita el eje. La IPC-5 puede seguir energizada. Un cable abierto en un contacto NA es indistinguible del botón suelto. Para protección de personas se requiere una función de emergencia independiente del sketch, con dispositivo de enclavamiento, circuito de seguridad y rearme deliberado, diseñada y validada para la máquina.

## Freno MPC034-24-003-T en I/O-5

**Pieza para sujetar los cables.** Usa una bornera enchufable de tres posiciones del paquete Teknic **CC-3TERM-PLUG-10PC**. La cotización incluye un paquete de diez. Si ves tres pines en el hueco I/O-5, toma una bornera de ese paquete. Si ya hay una enchufada, usa esa. Basta una bornera para los dos hilos del freno.

**Cómo encontrar los dos contactos.** Mira la cara superior con los rótulos derechos y la fila de alimentación hacia ti. En esa fila, **I/O-5 está inmediatamente a la izquierda de POWER**, debajo de M-3. Enchufa la bornera alineando sus tres posiciones dentro de I/O-5. Los bornes físicos están marcados **+, GND e IO-5**. Conecta un hilo del freno a **+** y el otro a **IO-5**. Deja **GND** libre. En el esquema de la pág. 16, S corresponde a IO-5 y G corresponde a GND. La bobina admite ambos órdenes de sus dos hilos. Los tres contactos utilizados como referencia pertenecen al mismo hueco I/O-5. [Manual ClearCore, pág. 6, vista superior](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=6) · [Pág. 11, inserción correcta de la bornera](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=11)

![Vista superior de I/O-5. De izquierda a derecha: + al primer hilo del freno, GND libre, IO-5 al segundo hilo.](img/clearcore-io5-vista-superior.png)

**Dónde lo especifica Teknic**

Para el cableado mostrado aplica la **pág. 7**: la bobina se conecta únicamente a la salida de potencia I/O-5 del **controlador ClearCore**. La nota bajo el esquema indica que esta salida admite el freno sin diodo externo. La **pág. 8**, opción 2, describe otro circuito: una señal de baja potencia del **servomotor ClearPath** conectada en paralelo con la bobina. En ese caso Teknic indica añadir un diodo para que el pico al desenergizar la bobina no alcance esa señal. En R2D2 el conector M-0 lleva las señales del servo por separado. [Salida de potencia, pág. 7](https://teknic.com/files/downloads/brake_manual.pdf#page=7) · [Protección de señales, pág. 8](https://teknic.com/files/downloads/brake_manual.pdf#page=8)

| Qué verificar | Archivo del proyecto y página |
|---|---|
| El freno comprado es el NEMA 34 MPC034-24-003-T, de 24 VDC y 0.41 A | [brake_manual.pdf, pág. 12, ficha del MPC034-24-003-T](https://teknic.com/files/downloads/brake_manual.pdf#page=12) |
| Los hilos de la bobina admiten cualquier polaridad; con 24 V se libera y con 0 V se aplica | [brake_manual.pdf, pág. 6, Electrical Installation y Brake Operation Table](https://teknic.com/files/downloads/brake_manual.pdf#page=6) |
| La conexión directa del freno es compatible con I/O-5 y prescinde de SSR y diodo externo | [brake_manual.pdf, pág. 7, Wiring the Brake to a 24VDC High-Power Digital Output](https://teknic.com/files/downloads/brake_manual.pdf#page=7). Bajo el dibujo aparece «ClearCore outputs I/O-4 or I/O-5» y la nota de doble asterisco explica la protección contra retorno inductivo. |
| El modo puente H de I/O-5 admite 1 A y la carga se conecta entre S y +, con G libre | [clearcore_user_manual.pdf, pág. 16, Output Equivalent Circuit y Typical Actuator Hookup Details](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=16). La pág. 7 del manual del freno identifica el puerto compatible; esta pág. 16 identifica los bornes y el modo que usa el sketch. |

| Parámetro | Valor para el banco |
|---|---|
| Bobina del freno | 24 VDC nominales, 0.41 A |
| Configuración del puerto | I/O-5 en modo `Connector::OUTPUT_H_BRIDGE`, capacidad 1 A |
| Salida digital convencional | 0.375 A máximos, insuficientes para esta bobina |
| Tensión entre IO-5 y + | 24 V libera el eje. 0 V aplica el freno por resorte |
| Tiempos máximos del freno | 20 ms para liberar, 10 ms para aplicar |

Usa el servo para desacelerar la rueda en operación normal. Aplica el freno una vez detenida. La actuación repetida con el eje girando reduce su vida útil. [Manual del freno, págs. 6, 7 y 12](https://teknic.com/files/downloads/brake_manual.pdf) · [Diagrama del puente H, pág. 16](https://teknic.com/files/downloads/clearcore_user_manual.pdf#page=16)
