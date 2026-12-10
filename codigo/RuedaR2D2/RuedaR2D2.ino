/*
 * R2D2 · Rueda rápida de ocho filtros, firmware ClearCore
 * Desarrollado y programado por Edgar Omar Cadena Zepeda.
 * Ver docs/programacion.md antes de energizar.
 *
 * Comandos por USB serie (115200 baudios) o Ethernet TCP (puerto 8888 por defecto).
 * Se aceptan minúsculas. Envía una orden por línea y pulsa Enter.
 *   ? / EDO / STATUS   Consulta HOME (DI-6), mando del freno, filtro y fase.
 *   EDOJ               Consulta el estado y el perfil activo en JSON.
 *   S / STOP           Paro operativo como DI-8. Escribir S o STOP y pulsar Enter.
 *   H / HOME           Busca la marca de inicio y establece el cero en el filtro 1.
 *   1 a 8              Selecciona el filtro después de HOME.
 *   L / F              Prueba en reposo: L libera el freno e invalida la referencia;
 *                      F aplica el freno. Requieren USAR_FRENO.
 *   REBOOT             Reinicia el ClearCore en reposo (reinicio normal de Teknic).
 *   PERFIL             Muestra VEL_INICIO y ACEL_INICIO (HOME), luego VEL y ACEL (filtros).
 *   VEL_INICIO n       Velocidad máxima de HOME (pulsos/s).
 *   VEL n              Velocidad máxima entre filtros (pulsos/s).
 *   ACEL_INICIO n      Aceleración y frenado de HOME (pulsos/s²).
 *   ACEL n             Aceleración y frenado entre filtros (pulsos/s²).
 * Los ajustes por comando se escriben en RAM y se restablecen al reiniciar.
 *
 * Consulta desde otra computadora con netcat (Linux/macOS). Con la sesión TCP
 * libre, sustituye IP_DEL_CLEARCORE por la IP real y ejecuta en la terminal:
 *     nc IP_DEL_CLEARCORE 8888
 * Ya conectado, escribe estas consultas, una por línea, y espera cada respuesta:
 *     ?
 *     EDOJ
 *     PERFIL
 * Cierra netcat con Ctrl+C para liberar la sesión TCP.
 */
#include "ClearCore.h"
#include <Ethernet.h>
#include <lwip/dhcp.h>
#include <lwip/netif.h>
#include <ctype.h>

// false: obtener dirección por DHCP. true: usar los cuatro octetos asignados.
constexpr bool IP_ESTATICA = false;
constexpr uint8_t IP_RUEDA[4] = {}; // Escribir {a, b, c, d} con los octetos reales.
constexpr uint8_t MASCARA[4] = {};  // Máscara asignada por instrumentación.
const IPAddress PUERTA_ENLACE(0, 0, 0, 0); // Opcional para acceso desde otra subred.
const IPAddress DNS_RED(0, 0, 0, 0);      // Opcional.
static_assert(!IP_ESTATICA || (IP_RUEDA[0] && MASCARA[0]),
              "Completa IP_RUEDA y MASCARA antes de habilitar IP_ESTATICA");
constexpr uint16_t PUERTO_TCP = 8888;
EthernetServer servidor(PUERTO_TCP);
EthernetClient cliente;
struct EstadoRed {
    bool enlace = Ethernet.linkStatus() == LinkON;
    IPAddress ip = IPAddress(0, 0, 0, 0);

    EstadoRed() {
        if (enlace && netif_default && (IP_ESTATICA || dhcp_supplied_address(netif_default))) {
            ip = Ethernet.localIP();
        }
    }
    const char *estado() const {
        if (!enlace) return "sin_enlace";
        if (uint32_t(ip)) return "con_ip";
        return IP_ESTATICA ? "sin_ip" : "esperando_dhcp";
    }
    void imprimir(Print &puerto) const {
        if (!enlace) puerto.println("Red: sin enlace Ethernet.");
        else if (uint32_t(ip)) {
            puerto.print("Red: IP ");
            puerto.println(ip);
        } else puerto.println(IP_ESTATICA ? "Red: enlace Ethernet sin IP." : "Red: esperando IP por DHCP.");
    }
};
// USB puede dejar de leer. Drenar únicamente lo que cabe evita detener la
// vigilancia del servo o de DI-8 al responder una consulta durante el giro.
class SalidaUsb : public Print {
public:
    size_t write(uint8_t c) override {
        if (pendientes == sizeof(datos)) return 0;
        datos[(inicio + pendientes) % sizeof(datos)] = c;
        ++pendientes;
        return 1;
    }
    void enviarPendientes() {
        // El monitor serie activa DTR al abrir el puerto CDC.
        if (!Serial) {
            terminalAbierta = false;
            pendientes = 0;
            return;
        }
        if (!terminalAbierta) {
            terminalAbierta = true;
            println("R2D2 · Rueda rápida de ocho filtros, firmware ClearCore");
            println("Desarrollado y programado por Edgar Omar Cadena Zepeda.");
            informarRed(true);
        } else if (millis() - ultimaConsultaRed >= 250 && admiteRespuesta()) {
            informarRed(false);
        }
        int espacio = Serial.availableForWrite();
        while (pendientes && espacio-- > 0) {
            Serial.write(datos[inicio]);
            inicio = (inicio + 1) % sizeof(datos);
            --pendientes;
        }
    }
    bool admiteRespuesta() const { return sizeof(datos) - pendientes >= 640; }
private:
    void informarRed(bool saludo) {
        ultimaConsultaRed = millis();
        EstadoRed red;
        if (!saludo && red.enlace == enlaceAnterior && uint32_t(red.ip) == ipAnterior) return;
        enlaceAnterior = red.enlace;
        ipAnterior = uint32_t(red.ip);
        red.imprimir(*this);
    }
    uint32_t ultimaConsultaRed = 0, ipAnterior = 0;
    bool enlaceAnterior = false;
    bool terminalAbierta = false;
    uint8_t datos[1024];
    size_t inicio = 0, pendientes = 0;
};
SalidaUsb usb;
Print *salida = &usb; // Respuestas dirigidas al operador que envió la orden.

constexpr bool PULSADOR_HOME = true; // Pulsador HOME instalado entre DI-7 y GND (contacto NA).
constexpr uint32_t ANTIRREBOTE_MS = 30;
bool pulsadorArmado = false;
bool muestraPulsada = true; // Exigir una liberación estable incluso al encender.
uint32_t cambioPulsador = 0;
constexpr bool AUTO_START = false; // true: buscar inicio una vez al arrancar.
constexpr int32_t PULSOS_MOTOR = 6400; // Igualar a Input Resolution en ClearPath MSP.
// Límites del CPM-SDSK-3432P-ELS a 75 V y de CLOCK_RATE_NORMAL.
constexpr uint64_t FRECUENCIA_MOTOR = uint64_t(PULSOS_MOTOR) * 2380 / 60;
constexpr uint32_t MAX_VELOCIDAD = FRECUENCIA_MOTOR < 500000 ? FRECUENCIA_MOTOR : 500000;
// En banco, una pestaña en el eje da una marca por vuelta del motor.
// Con la rueda instalada, usar sus pulsos por vuelta para la marca y el ciclo.
constexpr int32_t PERIODO_MARCA = PULSOS_MOTOR;
constexpr int32_t CICLO_POSICIONES = 0; // 0: destinos absolutos. Positivo: camino circular corto.
constexpr int32_t POSICION_FILTRO[] = { // Pulsos desde inicio. Editables por filtro.
    0,                // Filtro 1
    1 * PULSOS_MOTOR, // Filtro 2
    2 * PULSOS_MOTOR, // Filtro 3
    3 * PULSOS_MOTOR, // Filtro 4
    4 * PULSOS_MOTOR, // Filtro 5
    5 * PULSOS_MOTOR, // Filtro 6
    6 * PULSOS_MOTOR, // Filtro 7
    7 * PULSOS_MOTOR  // Filtro 8
};
constexpr int SENTIDO_FILTROS = 1; // Cambiar a -1 si el montaje invierte la numeración.
// A 6400 pulsos/vuelta: pulsos/s = rpm * 6400 / 60.
// rpm:           15      30      60      90     120
// pulsos/s:    1600    3200    6400    9600   12800
// rpm:          200     250     300     600     900
// pulsos/s:   21333   26666   32000   64000   96000
// rpm:         1200    1500    1800    2100    2380
// pulsos/s:  128000  160000  192000  224000  253866
// 2380 rpm: máximo de catálogo del eje; MAX_VELOCIDAD redondea hacia abajo.
uint32_t VELOCIDAD_INICIO = 1600; // pulsos/s (15 rpm en HOME)
uint32_t VELOCIDAD = 64000; // pulsos/s (600 rpm entre filtros)
uint32_t ACELERACION_INICIO = 6400; // pulsos/s² (60 rpm/s durante HOME)
uint32_t ACELERACION = 128000; // pulsos/s² (1200 rpm/s)
constexpr uint32_t PLAZO_HOME_MS = 10000;
constexpr uint32_t PLAZO_FILTRO_MS = 6000;
constexpr uint32_t PLAZO_PARADA_MS = 3000; // Espera de respaldo al bloquear.
bool buscandoInicio = false;
uint32_t inicioManiobra;
uint32_t plazoManiobra;

uint32_t tiempoRestante() {
    uint32_t transcurrido = millis() - inicioManiobra;
    return transcurrido < plazoManiobra ? plazoManiobra - transcurrido : 0;
}

MotorDriver &eje = ConnectorM0;
constexpr bool USAR_FRENO = true; // false: montaje sin freno mecánico en I/O-5.
const char *mandoFreno = USAR_FRENO ? "desconocido" : "sin_freno";
bool ordenarFreno(bool liberar) {
    if (!USAR_FRENO) return true; // Ninguna salida que accionar.
    bool aceptada = ConnectorIO5.State(liberar ? INT16_MAX : 0);
    mandoFreno = aceptada ? (liberar ? "liberado" : "aplicado") : "desconocido";
    return aceptada;
}

bool sobrecargaFreno() {
    return USAR_FRENO && StatusMgr.StatusRT().bit.HBridgeOverloaded;
}

bool liberacionManual = false;
bool referenciada = false;
bool falla = false;
bool paradaDeFallaVerificada = false;
const char *motivoBloqueo = nullptr; // Mensaje con almacenamiento permanente.
int filtro = 0;
int objetivo = 0; // Destino de la maniobra en curso; cero en reposo.

// Contacto NA entre DI-8 y GND. Conserva incluso una pulsación breve.
volatile bool paroDI8 = false;
volatile uint32_t pulsacionesParo = 0;
bool paroPorComando = false;
bool paroRecuperable = false;
bool homePermitido = false;
uint32_t ultimaActividadParo = 0;
void capturarParo() {
    ++pulsacionesParo;
    paroDI8 = true;
}

bool paroSolicitado() {
    if (ConnectorDI8.State()) paroDI8 = true;
    return paroDI8;
}

// Con la rueda montada, el empate de media vuelta favorece el sentido 1→2.
int32_t recorridoFiltro(int32_t origen, int32_t destino, int32_t ciclo) {
    if (ciclo == 0) return destino - origen;
    int32_t avance = (destino - origen + ciclo) % ciclo;
    return avance > ciclo / 2 ? avance - ciclo : avance;
}

// La llegada requiere pulsos terminados y confirmación del servo (HLFB).
bool asentado() {
    return eje.StepsComplete() && eje.HlfbState() == MotorDriver::HLFB_ASSERTED;
}

// Un carácter por puerto en cada iteración mantiene las comprobaciones de paro activas.
void atenderConsultas() {
    EthernetMgr.Refresh();
    Print *origen = salida;
    salida = &usb;
    atenderUsb();
    salida = origen;
    atenderTcp();
    salida = origen;
}

bool esperarPosicion(uint32_t plazo, bool vigilarPuente) {
    uint32_t inicio = millis();
    uint32_t desde = inicio;
    while (millis() - inicio < plazo) {
        if (!falla && paroSolicitado()) return false;
        if (eje.StatusReg().bit.AlertsPresent || (vigilarPuente && sobrecargaFreno())) return false;
        if (!asentado()) desde = millis();
        else if (millis() - desde >= 30) return true;
        if (objetivo && !falla) atenderConsultas();
        else EthernetMgr.Refresh();
        delay(1);
    }
    return false;
}

void bloquear(const char *motivo) {
    bool porPulsador = paroSolicitado();
    bool vencido = plazoManiobra && !tiempoRestante();
    if (vencido) {
        static char avisoPlazo[64];
        snprintf(avisoPlazo, sizeof(avisoPlazo), "%s excedio %lu ms.",
                 buscandoInicio ? "HOME" : "Cambio de filtro", (unsigned long)plazoManiobra);
        motivo = avisoPlazo;
    } else if (porPulsador) {
        motivo = paroPorComando ? "PARO solicitado por comando." : "PARO solicitado en DI-8.";
    }
    plazoManiobra = 0; // La parada de respaldo tiene un plazo independiente.
    // La sujeción por resorte queda como respaldo si el servo pierde el par.
    referenciada = false;
    filtro = 0;
    falla = true;
    bool paroConfirmado = true;
    if (eje.EnableRequest()) {
        eje.MoveStopDecel(objetivo && buscandoInicio ? ACELERACION_INICIO : ACELERACION);
        paroConfirmado = esperarPosicion(PLAZO_PARADA_MS, false);
    }
    liberacionManual = false;
    bool frenoAceptado = ordenarFreno(false);
    if (USAR_FRENO) delay(20);
    eje.EnableRequest(false);
    paradaDeFallaVerificada = paroConfirmado; // El mando del freno se evalúa aparte.
    objetivo = 0;
    motivoBloqueo = motivo;
    salida->println(motivo);
    if (!paroConfirmado) salida->println("Parada sin confirmar. Revisar rueda y freno.");
    paroRecuperable = porPulsador && !vencido && paroConfirmado && frenoAceptado &&
                      !eje.StatusReg().bit.AlertsPresent && !sobrecargaFreno();
    homePermitido = false;
    ultimaActividadParo = millis();
    salida->println(paroRecuperable ? "PARO DI-8." : "Falla bloqueada. Corregir y reiniciar.");
}

// Solo se consume la interrupción en estado detenido. Una nueva pulsación
// después de la liberación vuelve a inhibir HOME, incluso si fue breve.
void actualizarRearme() {
    if (!paroRecuperable) return;
    if (eje.StatusReg().bit.AlertsPresent || sobrecargaFreno()) {
        paroRecuperable = false; // La falla técnica permanece bloqueada.
        homePermitido = false;
        return;
    }
    noInterrupts();
    bool pulso = paroDI8;
    paroDI8 = false;
    interrupts();
    if (pulso || ConnectorDI8.State()) {
        ultimaActividadParo = millis();
        homePermitido = false;
    } else if (millis() - ultimaActividadParo >= ANTIRREBOTE_MS &&
               !Serial.available() && !cliente.available()) {
        homePermitido = true;
    }
}

bool prepararEje(uint32_t plazo, int destino, bool esHome) {
    buscandoInicio = esHome;
    eje.AccelMax(esHome ? ACELERACION_INICIO : ACELERACION);
    objetivo = destino;
    liberacionManual = false;
    inicioManiobra = millis();
    plazoManiobra = plazo;
    // La maniobra es bloqueante. Al regresar al reposo se exige una nueva
    // liberación estable, incluso si el botón se pulsó durante el movimiento.
    pulsadorArmado = false;
    muestraPulsada = true;
    if (paroSolicitado()) {
        bloquear("PARO antes de habilitar.");
        return false;
    }
    eje.EnableRequest(true);
    if (!esperarPosicion(5000, true)) {
        bloquear("M-0 sin confirmacion HLFB al habilitar.");
        return false;
    }
    if (paroSolicitado() || !ordenarFreno(true)) {
        bloquear("I/O-5 rechazo la orden de liberar el freno.");
        return false;
    }
    uint32_t inicioLiberacion = millis();
    while (USAR_FRENO && millis() - inicioLiberacion < 30) {
        atenderConsultas();
        if (paroSolicitado()) {
            bloquear("PARO durante liberacion.");
            return false;
        }
        delay(1);
    }
    if (sobrecargaFreno()) {
        bloquear("Sobrecarga de puente H al liberar el freno.");
        return false;
    }
    if (!tiempoRestante()) {
        bloquear("Plazo agotado al preparar el eje.");
        return false;
    }
    return true;
}

volatile bool flancoCapturado = false;
volatile int32_t cuentaFlanco = 0;

// La interrupción guarda la primera cuenta. La desaceleración se hace fuera de ella.
void capturarFlanco() {
    if (!flancoCapturado) {
        cuentaFlanco = eje.PositionRefCommanded();
        flancoCapturado = true;
    }
}

// Solo la búsqueda de inicio instala esta interrupción. RISING significa activación lógica
// en ClearCore: la salida física del sensor NPN cae a GND.
bool buscarTransicion(bool activo, int32_t recorrido, int32_t &cuenta) {
    if (paroSolicitado() || !tiempoRestante()) return false;
    if ((ConnectorDI6.State() != 0) == activo) return false;
    flancoCapturado = false;
    attachInterrupt(digitalPinToInterrupt(DI6), capturarFlanco, activo ? RISING : FALLING);
    bool enMarcha = eje.Move(recorrido);
    while (enMarcha && !flancoCapturado && tiempoRestante()) {
        if (paroSolicitado() || eje.StatusReg().bit.AlertsPresent || sobrecargaFreno() || eje.StepsComplete()) break;
        if (objetivo && !falla) atenderConsultas();
        else EthernetMgr.Refresh();
        delay(1);
    }
    detachInterrupt(digitalPinToInterrupt(DI6));
    if (paroSolicitado() || !enMarcha || !flancoCapturado || eje.StatusReg().bit.AlertsPresent || sobrecargaFreno()) return false;
    cuenta = cuentaFlanco;
    eje.MoveStopDecel(ACELERACION_INICIO);
    uint32_t restante = tiempoRestante();
    return esperarPosicion(restante < 3000 ? restante : 3000, true);
}

bool irACuenta(int32_t destino) {
    if (paroSolicitado() || !tiempoRestante()) return false;
    int32_t distancia = destino - eje.PositionRefCommanded();
    if (distancia != 0 && !eje.Move(distancia)) return false;
    return esperarPosicion(tiempoRestante(), true);
}

void sujetarEnFiltro(int numero) {
    if (!ordenarFreno(false)) {
        bloquear("I/O-5 rechazo la orden de aplicar el freno.");
        return;
    }
    if (USAR_FRENO) delay(20);
    if (paroSolicitado() || !tiempoRestante() || !asentado() || eje.StatusReg().bit.AlertsPresent ||
        sobrecargaFreno()) {
        bloquear(USAR_FRENO ? "No se confirmo llegada al aplicar el freno." : "No se confirmo llegada al filtro.");
        return;
    }
    plazoManiobra = 0;
    objetivo = 0;
    filtro = numero;
    salida->print("En posicion. Filtro ");
    salida->println(numero);
}

void referenciar() {
    referenciada = false;
    filtro = 0;
    if (!prepararEje(PLAZO_HOME_MS, 1, true)) return;
    eje.VelMax(VELOCIDAD_INICIO);
    eje.PositionRefSet(0);
    int32_t flanco = 0;
    if (ConnectorDI6.State() != 0) {
        if (!buscarTransicion(false, -SENTIDO_FILTROS * (PERIODO_MARCA / 4), flanco) ||
            !irACuenta(flanco - SENTIDO_FILTROS * (PERIODO_MARCA / 100))) {
            bloquear("No se pudo liberar la marca en DI-6.");
            return;
        }
    }
    if (ConnectorDI6.State() != 0 ||
        !buscarTransicion(true, SENTIDO_FILTROS * (PERIODO_MARCA + PERIODO_MARCA / 10), flanco)) {
        bloquear("No se encontro el flanco de referencia.");
        return;
    }
    // Regresa a la cuenta capturada para descontar el avance durante el frenado.
    if (!irACuenta(flanco)) {
        bloquear("No se confirmo la posicion de referencia.");
        return;
    }
    eje.PositionRefSet(0); // Cero de trabajo en el centro calibrado del filtro 1.
    eje.VelMax(VELOCIDAD);
    referenciada = true;
    sujetarEnFiltro(1);
}

void setup() {
    if (USAR_FRENO) {
        ConnectorIO5.Mode(Connector::OUTPUT_H_BRIDGE);
        ordenarFreno(false);
    }
    ConnectorDI8.Mode(Connector::INPUT_DIGITAL);
    attachInterrupt(digitalPinToInterrupt(DI8), capturarParo, RISING);
    paroSolicitado();
    ConnectorDI6.Mode(Connector::INPUT_DIGITAL);
    if (PULSADOR_HOME) ConnectorDI7.Mode(Connector::INPUT_DIGITAL);
    MotorMgr.MotorInputClocking(MotorManager::CLOCK_RATE_NORMAL);
    MotorMgr.MotorModeSet(MotorManager::MOTOR_ALL, Connector::CPM_MODE_STEP_AND_DIR);
    eje.EnableRequest(false);
    eje.HlfbMode(MotorDriver::HLFB_MODE_HAS_BIPOLAR_PWM);
    eje.HlfbCarrier(MotorDriver::HLFB_CARRIER_482_HZ);
    eje.VelMax(VELOCIDAD);
    eje.AccelMax(ACELERACION);
    Serial.begin(115200);
    if (IP_ESTATICA) {
        Ethernet.begin(nullptr, IPAddress(IP_RUEDA), DNS_RED, PUERTA_ENLACE, IPAddress(MASCARA));
        servidor.begin();
    } else {
        EthernetMgr.Setup();
        // Escuchar en cualquier IP antes de obtener la concesión. Refresh()
        // atiende DHCP y sus renovaciones sin bloquear USB ni la referencia.
        servidor.begin();
        dhcp_start(netif_default);
    }
    usb.enviarPendientes();
    if (paroSolicitado()) bloquear("PARO al arrancar.");
    else if (AUTO_START) referenciar();
}

// Prueba del actuador con el eje inmóvil. No habilita el motor ni genera pasos.
void probarFreno(bool liberar) {
    if (!USAR_FRENO) {
        salida->println("ERR freno deshabilitado");
        return;
    }
    if (paroSolicitado() || eje.StatusReg().bit.AlertsPresent ||
        sobrecargaFreno()) {
        bloquear("Proteccion activa al probar el freno.");
        return;
    }
    if (!eje.StepsComplete() || (eje.EnableRequest() && !asentado())) {
        salida->println("ERR eje sin reposo confirmado");
        return;
    }
    if (!ordenarFreno(liberar)) {
        bloquear("I/O-5 rechazo la orden de freno.");
        return;
    }
    liberacionManual = liberar;
    if (liberar) {
        // El eje puede desplazarse al liberar el freno con el servo deshabilitado.
        referenciada = false;
        filtro = 0;
    }
    delay(liberar ? 30 : 20);
    if (paroSolicitado() || sobrecargaFreno() ||
        eje.StatusReg().bit.AlertsPresent || (eje.EnableRequest() && !asentado())) {
        bloquear("Proteccion activa durante la prueba de freno.");
        return;
    }
    salida->println(liberar ? "FRENO L OK" : "FRENO F OK");
}

int filtroConfirmado() {
    return referenciada && !objetivo && !falla && !paroRecuperable ? filtro : 0;
}

const char *estadoRueda() {
    if (paroRecuperable) return homePermitido ? "esperando_home" : "paro_di8";
    if (falla) return "falla";
    if (objetivo) return buscandoInicio ? "buscando_inicio" : "moviendo";
    return filtroConfirmado() ? "en_posicion" : "sin_referencia";
}

// Ambas salidas usan la referencia comandada de M-0 y el destino calibrado del filtro.
void pulsosEstado(char *actual, char *destino, const char *ausente) {
    if (referenciada) snprintf(actual, 16, "%ld", (long)eje.PositionRefCommanded());
    else strcpy(actual, ausente);
    int numero = objetivo ? objetivo : filtroConfirmado();
    if (numero && !falla) snprintf(destino, 16, "%ld", (long)(SENTIDO_FILTROS * POSICION_FILTRO[numero - 1]));
    else strcpy(destino, ausente);
}

// nullptr indica que REBOOT está permitido. Los motivos son literales aptos para JSON.
const char *impedimentoReboot() {
    if (objetivo) return "maniobra en curso";
    if (paroRecuperable) return "paro operativo: requiere HOME";
    if (paroSolicitado()) return "paro pendiente o DI-8 activo";
    if (falla && AUTO_START) return "AUTO_START activo en falla";
    if (falla && !paradaDeFallaVerificada) return "parada del eje sin confirmar";
    if (falla && eje.EnableRequest()) return "M-0 habilitado en falla";
    if (liberacionManual) return "freno liberado manualmente";
    if (!falla && sobrecargaFreno()) return "sobrecarga del freno";
    if (!falla && eje.StatusReg().bit.AlertsPresent) return "alerta en M-0";
    if (!eje.StepsComplete()) return "pulsos pendientes";
    if (eje.EnableRequest() && !asentado()) return "reposo sin confirmar por HLFB";
    return nullptr;
}

// Ambos puertos pasan por las mismas validaciones y una sola maniobra a la vez.
void ejecutarOrden(char orden) {
    if (orden == '?') {
        char destino[16] = "";
        if (objetivo) snprintf(destino, sizeof(destino), " objetivo=%d", objetivo);
        const char *motivo = impedimentoReboot();
        char respuesta[256];
        snprintf(respuesta, sizeof(respuesta), "### ESTADO R2D2 ###\r\nDI-6 (sensor de HOME): %s | Freno (orden): %s | M-0 (Enable): %s\r\nFiltro (0 = desconocido): %d\r\nEstado: %s%s | REBOOT_POSIBLE: %s%s\r\n",
                 ConnectorDI6.State() ? "activa" : "libre", mandoFreno,
                 eje.EnableRequest() ? "habilitado" : "deshabilitado", filtroConfirmado(), estadoRueda(), destino,
                 motivo ? "no - " : "si", motivo ? motivo : "");
        salida->print(respuesta);
        char actual[16], meta[16];
        pulsosEstado(actual, meta, "sin referencia");
        salida->print("Pulsos desde HOME: ");
        salida->print(actual);
        salida->print(" | Pulsos destino: ");
        salida->println(meta);
        EstadoRed().imprimir(*salida);
        salida->println("### FIN ESTADO ###");
    } else if (objetivo) {
        salida->println("ERR maniobra en curso");
    } else if (paroRecuperable) {
        if ((orden == 'H' || orden == 'h') && homePermitido && !paroSolicitado() &&
            !eje.StatusReg().bit.AlertsPresent && !sobrecargaFreno()) {
            paroPorComando = false;
            paroRecuperable = false;
            homePermitido = false;
            falla = false;
            referenciar();
        } else {
            salida->println("PARO: envie un nuevo HOME al soltar DI-8.");
        }
    } else if (falla) {
        salida->println("Corrige la falla y reinicia.");
    } else if (orden == 'L' || orden == 'F') {
        probarFreno(orden == 'L');
    } else if (orden == 'H' || orden == 'h') {
        referenciar();
    } else if (orden >= '1' && orden <= '8') {
        int numero = orden - '0';
        if (!referenciada) salida->println("Primero envia H.");
        else if (numero == filtro) salida->println("Filtro ya seleccionado.");
        else if (prepararEje(PLAZO_FILTRO_MS, numero, false)) {
            int32_t recorrido = recorridoFiltro(POSICION_FILTRO[filtro - 1],
                                               POSICION_FILTRO[numero - 1], CICLO_POSICIONES);
            if (!paroSolicitado() && eje.Move(SENTIDO_FILTROS * recorrido) && esperarPosicion(tiempoRestante(), true)) {
                // Mantiene el contador acotado, incluso tras muchas vueltas.
                eje.PositionRefSet(SENTIDO_FILTROS * POSICION_FILTRO[numero - 1]);
                sujetarEnFiltro(numero);
            } else {
                bloquear("No se confirmo el destino.");
            }
        }
    } else {
        salida->println("Ordenes: ?, H, 1..8.");
    }
}

void imprimirPerfil() {
    salida->print("PERFIL VEL_INICIO=");
    salida->print(VELOCIDAD_INICIO);
    salida->print(" ACEL_INICIO=");
    salida->print(ACELERACION_INICIO);
    salida->print(" VEL=");
    salida->print(VELOCIDAD);
    salida->print(" ACEL=");
    salida->println(ACELERACION);
}

// Misma estructura que el estado MQTT. El ClearCore solo informa lo que observa localmente.
void imprimirEstadoJson() {
    // Los filtros son 1..8. En JSON los ausentes se representan con null.
    char posicion[] = "null", destino[] = "null";
    const int confirmado = filtroConfirmado();
    if (confirmado) snprintf(posicion, sizeof(posicion), "%d", confirmado);
    if (objetivo) snprintf(destino, sizeof(destino), "%d", objetivo);
    bool conMotivo = falla && motivoBloqueo;
    // Los motivos de bloqueo son literales ASCII sin caracteres de escape.
    const char *motivo = impedimentoReboot();
    EstadoRed red;
    char ipJson[18] = "null";
    if (uint32_t(red.ip)) snprintf(ipJson, sizeof(ipJson), "\"%u.%u.%u.%u\"",
                                  red.ip[0], red.ip[1], red.ip[2], red.ip[3]);
    char actual[16], meta[16];
    pulsosEstado(actual, meta, "null");
    char respuesta[704];
    snprintf(respuesta, sizeof(respuesta),
             "{\"servicio\":null,\"controlador\":true,\"estado\":\"%s\",\"filtro\":%s,\"posicion_pulsos\":%s,\"destino_pulsos\":%s,"
             "\"objetivo\":%s,\"di6_sensor\":%s,\"freno_orden\":\"%s\",\"m0_habilitado\":%s,\"perfil\":{\"vel_inicio\":%lu,\"vel\":%lu,\"acel\":%lu,\"acel_inicio\":%lu},"
             "\"red\":\"%s\",\"ip\":%s,\"reboot_permitido\":%s,\"reboot_motivo\":%s%s%s,\"detalle\":%s%s%s,\"rechazo\":null,\"utc\":null}\r\n",
             estadoRueda(), posicion, actual, meta, destino, ConnectorDI6.State() ? "true" : "false", mandoFreno,
             eje.EnableRequest() ? "true" : "false",
             (unsigned long)VELOCIDAD_INICIO, (unsigned long)VELOCIDAD, (unsigned long)ACELERACION, (unsigned long)ACELERACION_INICIO,
             red.estado(), ipJson, motivo ? "false" : "true", motivo ? "\"" : "", motivo ? motivo : "null", motivo ? "\"" : "",
             conMotivo ? "\"" : "", conMotivo ? motivoBloqueo : "null", conMotivo ? "\"" : "");
    salida->print(respuesta);
}

void ejecutarLinea(char *linea, bool recibidaOcupado) {
    if (!strcmp(linea, "S") || !strcmp(linea, "STOP")) {
        noInterrupts();
        capturarParo();
        interrupts();
        paroPorComando = true;
        homePermitido = false;
        salida->println("STOP RECIBIDO");
        return;
    }
    if (!strcmp(linea, "EDOJ")) return imprimirEstadoJson();
    if (!strcmp(linea, "?") || !strcmp(linea, "EDO") || !strcmp(linea, "STATUS")) return ejecutarOrden('?');
    if (objetivo || recibidaOcupado) {
        salida->println("ERR maniobra en curso");
        return;
    }
    if (strlen(linea) == 1) return ejecutarOrden(linea[0]);
    if (!strcmp(linea, "HOME")) return ejecutarOrden('H');
    if (!strcmp(linea, "PERFIL")) return imprimirPerfil();

    if (!strcmp(linea, "REBOOT")) {
        const char *motivo = impedimentoReboot();
        if (motivo) {
            salida->print("ERR ");
            salida->println(motivo);
            return;
        }
        // En falla, M-0 ya está deshabilitado y el rechazo de I/O-5 permite
        // un intento de recuperación. En reposo normal se exige aceptación.
        bool frenoAceptado = ordenarFreno(false);
        if (!frenoAceptado && !falla) {
            bloquear("I/O-5 rechazo la orden de aplicar el freno.");
            return;
        }
        if (USAR_FRENO) delay(20);
        if (paroSolicitado()) {
            bloquear("PARO antes del reinicio.");
            return;
        }
        eje.EnableRequest(false);
        salida->println("REBOOT OK");
        // Dar tiempo al acuse antes de perder USB y la sesión TCP.
        uint32_t inicio = millis();
        while (millis() - inicio < 50) {
            usb.enviarPendientes();
            EthernetMgr.Refresh();
            if (paroSolicitado()) {
                bloquear("PARO antes del reinicio.");
                return;
            }
        }
        SysMgr.ResetBoard(SysManager::RESET_NORMAL);
        return;
    }

    if (falla) {
        salida->println("Corrige la falla y reinicia.");
        return;
    }

    // Un valor decimal entero y acotado evita desbordamientos o conversiones parciales.
    char *valor = strchr(linea, ' ');
    if (valor) {
        *valor++ = 0;
        size_t digitos = strlen(valor);
        if (digitos && digitos <= 10 && strspn(valor, "0123456789") == digitos) {
            uint64_t solicitado = strtoull(valor, nullptr, 10);
            bool acelInicio = !strcmp(linea, "ACEL_INICIO");
            bool aceleracion = acelInicio || !strcmp(linea, "ACEL");
            uint32_t limite = aceleracion ? UINT32_MAX : MAX_VELOCIDAD;
            if (solicitado > 0 && solicitado <= limite) {
                uint32_t n = static_cast<uint32_t>(solicitado);
                if (!strcmp(linea, "VEL_INICIO")) VELOCIDAD_INICIO = n;
                else if (!strcmp(linea, "VEL")) {
                    VELOCIDAD = n;
                    eje.VelMax(n);
                } else if (acelInicio) {
                    ACELERACION_INICIO = n;
                } else if (aceleracion) {
                    ACELERACION = n;
                    eje.AccelMax(n);
                } else {
                    salida->println("ERR parametro desconocido");
                    return;
                }
                return imprimirPerfil();
            }
        }
    }
    salida->println("ERR comando o valor invalido");
}

constexpr size_t MAX_LINEA = 32;
void recibirCaracter(int c, char *linea, size_t &usados, bool &ocupado) {
    if (c < 0) return;
    if (!usados) ocupado = objetivo != 0;
    if (c == '\r' || c == '\n') {
        if (usados > MAX_LINEA) salida->println("ERR linea invalida");
        else if (usados) {
            linea[usados] = 0;
            // El movimiento puede volver a leer este puerto mientras espera HLFB.
            char orden[MAX_LINEA + 1];
            memcpy(orden, linea, usados + 1);
            usados = 0;
            ejecutarLinea(orden, ocupado);
            return;
        }
        usados = 0;
    } else if (c < 32 || c > 126 || usados >= MAX_LINEA) {
        usados = MAX_LINEA + 1; // Descartar hasta Enter.
    } else {
        linea[usados++] = toupper(c);
    }
}

void recibirDelPuerto(int c, char *linea, size_t &usados, bool &ocupado, bool &permiteHome, uint32_t &pulsacionesInicio) {
    if (!usados) {
        permiteHome = !falla || (paroRecuperable && homePermitido);
        pulsacionesInicio = pulsacionesParo;
    }
    if (paroRecuperable && !homePermitido) permiteHome = false;
    if (paroRecuperable && (!permiteHome || pulsacionesInicio != pulsacionesParo) && (c == '\r' || c == '\n') &&
        ((usados == 1 && linea[0] == 'H') || (usados == 4 && !memcmp(linea, "HOME", 4)))) {
        usados = 0;
        salida->println("PARO: envie un nuevo HOME al soltar DI-8.");
    } else recibirCaracter(c, linea, usados, ocupado);
}

void atenderUsb() {
    static char linea[MAX_LINEA + 1];
    static size_t usados = 0;
    static bool ocupado = false;
    static bool permiteHome = false;
    static uint32_t pulsacionesInicio = 0;
    usb.enviarPendientes();
    if (!Serial.available()) return;
    if (!usb.admiteRespuesta() && !(usados ? linea[0] == 'S' : toupper(Serial.peek()) == 'S')) return;
    recibirDelPuerto(Serial.read(), linea, usados, ocupado, permiteHome, pulsacionesInicio);
}

void atenderTcp() {
    static char linea[MAX_LINEA + 1];
    static size_t usados = 0;
    static bool ocupado = false;
    static bool permiteHome = false;
    static uint32_t pulsacionesInicio = 0;
    if (!cliente.connected()) {
        // La respuesta final pertenece a la conexión que inició el movimiento.
        if (objetivo && salida == &cliente) return;
        if (cliente) cliente.stop();
        cliente = servidor.accept();
        usados = 0;
    }
    salida = &cliente;
    if (!cliente.available()) {
        salida = &usb;
        return;
    }
    int c = cliente.read();
    recibirDelPuerto(c, linea, usados, ocupado, permiteHome, pulsacionesInicio);
    salida = &usb;
}

void atenderPulsador() {
    if (!PULSADOR_HOME) return;
    if (falla && !(paroRecuperable && homePermitido)) {
        pulsadorArmado = false;
        muestraPulsada = true; // Exigir contacto libre estable antes de una pulsación nueva.
        cambioPulsador = millis();
        return;
    }
    bool pulsado = ConnectorDI7.State() != 0; // Activo lógico al cerrar a GND.
    uint32_t ahora = millis();
    if (pulsado != muestraPulsada) {
        muestraPulsada = pulsado;
        cambioPulsador = ahora;
    }
    if (ahora - cambioPulsador < ANTIRREBOTE_MS) return;
    if (!pulsado) pulsadorArmado = true;
    else if (pulsadorArmado) {
        pulsadorArmado = false;
        usb.println("HOME solicitado en DI-7.");
        ejecutarOrden('H');
    }
}

void loop() {
    if (!falla && paroSolicitado()) bloquear("PARO en reposo.");
    EthernetMgr.Refresh();
    if (referenciada && (eje.StatusReg().bit.AlertsPresent || !asentado())) {
        bloquear("Se perdio la confirmacion del servo en reposo.");
    }
    if (liberacionManual && (sobrecargaFreno() ||
        eje.StatusReg().bit.AlertsPresent || (eje.EnableRequest() && !asentado()))) {
        bloquear("Proteccion activa con freno liberado.");
    }
    atenderPulsador();
    atenderUsb();
    atenderTcp();
    actualizarRearme();
}
