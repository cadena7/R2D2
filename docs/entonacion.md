# Entonación del motor ClearPath CPM-SDSK-3432P-ELS

La entonación ajusta la respuesta del servo a la inercia y a la mecánica que mueve. Se hace desde **ClearPath MSP en Windows**, con un cable USB de datos al **Micro-B trasero del motor**. El motor conserva el ajuste al apagarlo. Para uso diario, el ClearCore recibe las órdenes de la rueda por USB o TCP y envía paso y dirección por M-0. El protocolo de la rueda admite consulta, referencia y selección de filtro. [Manual ClearPath MC/SD, pág. 32](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=32) · [Comandos de la rueda](comandos.md)

## Preparar el montaje

1. Para las primeras pruebas, fija el motor al banco y deja libre el giro del eje. Si pruebas el motor solo, selecciona la opción de funcionamiento sin carga cuando MSP pregunte por la mecánica. Cuando instales la rueda, haz la entonación con la transmisión y la carga representativas del uso final. [Asistente de primera conexión, pág. 19](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=19)
2. Comprueba el cableado con las fuentes apagadas. Si el freno ya está montado, prepara en el ClearCore la **variante de diagnóstico del freno** descrita en la guía. Esa variante permite liberar y sujetar con las órdenes de banco `L` y `F`, y deja a MSP el control del movimiento. [Cableado](conexiones.md) · [Variante de diagnóstico y prueba del freno](programacion.md#diagnóstico-temporal-del-sensor-y-del-freno)
3. Alimenta el motor desde la IPC-5 y el ClearCore desde su fuente de 24 V. Conecta la PC al USB del motor y abre MSP. Confirma el modelo y guarda una copia inicial con **File → Save Configuration…**. Si controlas el freno con la variante de diagnóstico, usa además el USB tipo B del ClearCore para su monitor serie.

## Ejecutar Auto-Tune y guardar

El encoder interno tiene 12 800 cuentas por vuelta y el modelo Enhanced ofrece 6400 posiciones por vuelta. Para programar las distancias en ClearCore, utiliza los **pulsos de mando por vuelta** seleccionados en **Input Resolution** de MSP. [Manual ClearPath, resolución de entrada](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=197)

1. En MSP, comprueba los ajustes que espera el sketch de banco: modo **Step and Direction** y formato **Step + Direction**, **Input Resolution** de **12 800 pulsos/vuelta** y HLFB **ASG-Position w/Measured Torque** a **482 Hz**. Desactiva la búsqueda automática del servo al habilitarlo. La rutina HOME del ClearCore lee DI-6. Configura HLFB desde **Advanced → High Level Feedback**.
2. Con el conjunto sujeto y espacio para el recorrido, libera el freno si está instalado. En la variante de diagnóstico, envía `L` al ClearCore y verifica la liberación antes de iniciar el giro. Mantén el freno liberado durante todo el ajuste.
3. En MSP, abre **Setup → Tuning → Auto-tune…**. Sigue el asistente y selecciona un recorrido compatible con la mecánica. El motor hará movimientos de prueba. Espera el resultado y completa el asistente. Con el eje detenido, vuelve a aplicar el freno con `F` si usaste la variante de diagnóstico. [Auto-Tune en el manual, pág. 24](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=24)
4. El ajuste completado queda en el motor para los siguientes encendidos. Usa **File → Save Configuration…** para guardar también un respaldo **.mtr** en la PC. Identifica el montaje en el nombre, por ejemplo `R2D2_motor_solo.mtr` o `R2D2_rueda_montada.mtr`. [Archivos de configuración, pág. 70](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=70)

## Entonación manual en MSP

Después de ejecutar Auto-Tune con la carga montada, puedes afinar la respuesta en **Setup → Tuning → Fine Tuning…**. MSP ofrece un deslizador para equilibrar el ruido audible y la rigidez dinámica del eje. La captura corresponde al manual de Teknic, revisión 3.30. [Manual ClearPath MC/SD, pág. 72](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=72)

![Ventana Fine Tuning de MSP con la casilla Apply Fine Tuning y el deslizador entre Quietness y Stiffness.](img/msp-fine-tuning.png)

1. Guarda el resultado del Auto-Tune en un archivo `.mtr` para conservar una referencia.
2. Marca **Apply Fine Tuning**. Mueve el deslizador un poco hacia **Quietness** (izquierda) para reducir el ruido audible, o hacia **Stiffness** (derecha) para que el servo se oponga con mayor firmeza a las perturbaciones de la carga.
3. Repite el mismo movimiento de prueba con la misma carga y el freno liberado durante el giro. Compara el ruido, la vibración y cómo se asienta el eje al llegar. Puedes desmarcar **Apply Fine Tuning** para comparar con el ajuste de base. Guarda la configuración elegida en otro archivo `.mtr`.

## Pasar de MSP al ClearCore

Una vez terminado el ajuste automático y, si lo utilizaste, el ajuste fino, verifica el respaldo `.mtr`. Deja el eje detenido y el freno aplicado. Retira el USB del motor y sigue la [carga del sketch definitivo por el USB tipo B del ClearCore](programacion.md#cargar-el-ejemplo-completo-de-la-rueda). Repite la entonación cuando cambie apreciablemente la carga o la transmisión.

## Velocidad y aceleración de la rueda

En modo **Step and Direction** y formato **Step + Direction**, el ClearCore define el perfil del movimiento mediante la frecuencia de los pulsos y la rapidez con que la cambia. Los comandos `VEL_INICIO`, `VEL` y `ACEL` permiten probar cambios en RAM por USB, TCP o mediante el puente MQTT. Usa `PERFIL` para leer los valores activos. Para cambiar los valores de arranque, edita el sketch. [Sketch](../codigo/RuedaR2D2/RuedaR2D2.ino) · [Comandos disponibles](comandos.md)

| Constante | Función | Ajuste de banco | Equivalente en el eje del motor a 12 800 pulsos/vuelta |
|---|---|---:|---:|
| `VELOCIDAD_INICIO` | Velocidad máxima al buscar la marca | 3200 pulsos/s | 15 rpm |
| `VELOCIDAD` | Velocidad máxima entre filtros | 12 800 pulsos/s | 60 rpm |
| `ACELERACION` | Rampa de velocidad y desaceleración de la parada controlada | 12 800 pulsos/s² | 60 rpm/s |

## Ganancias del lazo interno (Kp, Ki y Kd)

Para el CPM-SDSK-3432P-ELS, el manual público de MSP documenta Auto-Tune y el ajuste manual de rigidez y ruido mediante Fine Tuning. No encontré una interfaz documentada para que el usuario escriba Kp, Ki y Kd por separado en este modelo. Los comandos de perfil del ClearCore cambian el tren de pulsos que recibe el servo. El lazo que sigue esa consigna reside dentro del ClearPath. [Menú de entonación de MSP, pág. 72](https://teknic.com/files/downloads/clearpath_user_manual.pdf#page=72)
