// R2D2, ejemplo de banco. Ver docs/programacion.md antes de energizar.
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
Print *salida = &Serial; // Respuestas dirigidas al operador que envió la orden.

constexpr bool PULSADOR_HOME = false; // true si se instala un contacto NA entre DI-7 y GND.
constexpr uint32_t ANTIRREBOTE_MS = 30;
bool pulsadorArmado = false;
bool muestraPulsada = true; // Exigir una liberación estable incluso al encender.
uint32_t cambioPulsador = 0;
constexpr bool AUTO_START = false; // true: buscar inicio una vez al arrancar.
constexpr int32_t PULSOS_MOTOR = 12800; // Igualar a Input Resolution en ClearPath MSP.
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
uint32_t VELOCIDAD_INICIO = 3200; // pulsos/s
uint32_t VELOCIDAD = 12800; // pulsos/s, valor inicial de banco
uint32_t ACELERACION = 12800; // pulsos/s²
constexpr uint32_t PLAZO_HOME_MS = 20000;
constexpr uint32_t PLAZO_FILTRO_MS = 10000;
uint32_t inicioManiobra;
uint32_t plazoManiobra;

uint32_t tiempoRestante() {
    uint32_t transcurrido = millis() - inicioManiobra;
    return transcurrido < plazoManiobra ? plazoManiobra - transcurrido : 0;
}

MotorDriver &eje = ConnectorM0;
bool referenciada = false;
bool falla = false;
int filtro = 0;

// Contacto NA entre DI-8 y GND. Conserva incluso una pulsación breve.
volatile bool paroDI8 = false;
volatile uint32_t pulsacionesParo = 0;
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

bool esperarPosicion(uint32_t plazo, bool vigilarPuente) {
    uint32_t inicio = millis();
    uint32_t desde = inicio;
    while (millis() - inicio < plazo) {
        if (!falla && paroSolicitado()) return false;
        if (eje.StatusReg().bit.AlertsPresent || (vigilarPuente && StatusMgr.StatusRT().bit.HBridgeOverloaded)) return false;
        if (!asentado()) desde = millis();
        else if (millis() - desde >= 30) return true;
        EthernetMgr.Refresh(); // Mantiene TCP activo durante la maniobra.
        delay(1);
    }
    return false;
}

void bloquear(const char *motivo) {
    bool porPulsador = paroSolicitado();
    bool vencido = plazoManiobra && !tiempoRestante();
    if (vencido) {
        motivo = plazoManiobra == PLAZO_HOME_MS ? "HOME excedio 20 s." : "Cambio de filtro excedio 10 s.";
    } else if (porPulsador) {
        motivo = "PARO solicitado en DI-8.";
    }
    plazoManiobra = 0; // La parada de respaldo tiene un plazo independiente.
    // La sujeción por resorte queda como respaldo si el servo pierde el par.
    referenciada = false;
    filtro = 0;
    falla = true;
    bool paroConfirmado = true;
    if (eje.EnableRequest()) {
        eje.MoveStopDecel(ACELERACION);
        paroConfirmado = esperarPosicion(3000, false);
    }
    bool frenoAceptado = ConnectorIO5.State(0);
    delay(20);
    eje.EnableRequest(false);
    salida->println(motivo);
    if (!paroConfirmado) salida->println("Parada sin confirmar. Revisar rueda y freno.");
    paroRecuperable = porPulsador && !vencido && paroConfirmado && frenoAceptado &&
                      !eje.StatusReg().bit.AlertsPresent && !StatusMgr.StatusRT().bit.HBridgeOverloaded;
    homePermitido = false;
    ultimaActividadParo = millis();
    salida->println(paroRecuperable ? "PARO DI-8." : "Falla bloqueada. Corregir y reiniciar.");
}

// Solo se consume la interrupción en estado detenido. Una nueva pulsación
// después de la liberación vuelve a inhibir HOME, incluso si fue breve.
void actualizarRearme() {
    if (!paroRecuperable) return;
    if (eje.StatusReg().bit.AlertsPresent || StatusMgr.StatusRT().bit.HBridgeOverloaded) {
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

bool prepararEje(uint32_t plazo) {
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
    if (paroSolicitado() || !ConnectorIO5.State(INT16_MAX)) {
        bloquear("I/O-5 rechazo la orden de liberar el freno.");
        return false;
    }
    uint32_t inicioLiberacion = millis();
    while (millis() - inicioLiberacion < 30) {
        if (paroSolicitado()) {
            bloquear("PARO durante liberacion.");
            return false;
        }
        delay(1);
    }
    if (StatusMgr.StatusRT().bit.HBridgeOverloaded) {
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
        if (paroSolicitado() || eje.StatusReg().bit.AlertsPresent || StatusMgr.StatusRT().bit.HBridgeOverloaded || eje.StepsComplete()) break;
        EthernetMgr.Refresh(); // Mantiene TCP activo durante la maniobra.
        delay(1);
    }
    detachInterrupt(digitalPinToInterrupt(DI6));
    if (paroSolicitado() || !enMarcha || !flancoCapturado || eje.StatusReg().bit.AlertsPresent || StatusMgr.StatusRT().bit.HBridgeOverloaded) return false;
    cuenta = cuentaFlanco;
    eje.MoveStopDecel(ACELERACION);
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
    if (!ConnectorIO5.State(0)) {
        bloquear("I/O-5 rechazo la orden de aplicar el freno.");
        return;
    }
    delay(20);
    if (paroSolicitado() || !tiempoRestante() || !asentado() || eje.StatusReg().bit.AlertsPresent ||
        StatusMgr.StatusRT().bit.HBridgeOverloaded) {
        bloquear("No se confirmo llegada al aplicar el freno.");
        return;
    }
    plazoManiobra = 0;
    filtro = numero;
    salida->print("En posicion. Filtro ");
    salida->println(numero);
}

void referenciar() {
    referenciada = false;
    filtro = 0;
    if (!prepararEje(PLAZO_HOME_MS)) return;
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
    ConnectorIO5.Mode(Connector::OUTPUT_H_BRIDGE);
    ConnectorIO5.State(0);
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
    if (paroSolicitado()) bloquear("PARO al arrancar.");
    else if (AUTO_START) referenciar();
}

// Ambos puertos pasan por las mismas validaciones y una sola maniobra a la vez.
void ejecutarOrden(char orden) {
    if (orden == '?') {
        salida->print("DI-6: ");
        salida->println(ConnectorDI6.State() ? "activa" : "libre");
        salida->print("Filtro (0 = desconocido): ");
        salida->println(filtro);
        if (paroRecuperable) salida->println(homePermitido ? "PARO: esperando HOME." : "PARO DI-8.");
        else salida->println(falla ? "Falla bloqueada." : "H = referencia, 1..8 = filtro.");
    } else if (paroRecuperable) {
        if ((orden == 'H' || orden == 'h') && homePermitido && !paroSolicitado() &&
            !eje.StatusReg().bit.AlertsPresent && !StatusMgr.StatusRT().bit.HBridgeOverloaded) {
            paroRecuperable = false;
            homePermitido = false;
            falla = false;
            referenciar();
        } else {
            salida->println("PARO: envie un nuevo HOME al soltar DI-8.");
        }
    } else if (falla) {
        salida->println("Corrige la falla y reinicia.");
    } else if (orden == 'H' || orden == 'h') {
        referenciar();
    } else if (orden >= '1' && orden <= '8') {
        int numero = orden - '0';
        if (!referenciada) salida->println("Primero envia H.");
        else if (numero == filtro) salida->println("Filtro ya seleccionado.");
        else if (prepararEje(PLAZO_FILTRO_MS)) {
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
    salida->print("PERFIL ");
    salida->print(VELOCIDAD_INICIO);
    salida->print(" ");
    salida->print(VELOCIDAD);
    salida->print(" ");
    salida->println(ACELERACION);
}

void ejecutarLinea(char *linea) {
    if (strlen(linea) == 1) return ejecutarOrden(linea[0]);
    if (!strcmp(linea, "HOME")) return ejecutarOrden('H');
    if (!strcmp(linea, "EDO") || !strcmp(linea, "STATUS")) return ejecutarOrden('?');
    if (!strcmp(linea, "PERFIL")) return imprimirPerfil();

    if (falla) {
        salida->println("Corrige la falla y reinicia.");
        return;
    }

    // Un valor decimal entero y acotado evita desbordamientos o conversiones parciales.
    char *valor = strchr(linea, ' ');
    if (valor) {
        *valor++ = 0;
        size_t digitos = strlen(valor);
        if (digitos && digitos <= 5 && strspn(valor, "0123456789") == digitos) {
            uint32_t n = strtoul(valor, nullptr, 10);
            if (n > 0 && n <= 12800) {
                if (!strcmp(linea, "VEL_INICIO")) VELOCIDAD_INICIO = n;
                else if (!strcmp(linea, "VEL")) {
                    VELOCIDAD = n;
                    eje.VelMax(n);
                } else if (!strcmp(linea, "ACEL")) {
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
void recibirCaracter(int c, char *linea, size_t &usados) {
    if (c < 0) return;
    if (c == '\r' || c == '\n') {
        if (usados > MAX_LINEA) salida->println("ERR linea invalida");
        else if (usados) {
            linea[usados] = 0;
            ejecutarLinea(linea);
        }
        usados = 0;
    } else if (c < 32 || c > 126 || usados >= MAX_LINEA) {
        usados = MAX_LINEA + 1; // Descartar hasta Enter.
    } else {
        linea[usados++] = toupper(c);
    }
}

void atenderUsb() {
    static char linea[MAX_LINEA + 1];
    static size_t usados = 0;
    static const char *sufijo = "";
    if (!Serial.available()) return;
    int c = toupper(Serial.read());
    if (*sufijo && c == *sufijo) {
        ++sufijo;
        return;
    }
    sufijo = "";
    // Conservar el protocolo USB inmediato solo al principio de una orden.
    if (!usados && (c == '?' || c == 'H' || (c >= '1' && c <= '8'))) {
        if (c == 'H') sufijo = "OME";
        ejecutarOrden(c);
    } else recibirCaracter(c, linea, usados);
}

void atenderTcp() {
    static char linea[MAX_LINEA + 1];
    static size_t usados = 0;
    static bool permiteHome = false;
    static uint32_t pulsacionesInicio = 0;
    if (!cliente.connected()) {
        if (cliente) cliente.stop();
        cliente = servidor.accept();
        usados = 0;
    }
    if (!cliente.available()) return;
    salida = &cliente;
    int c = cliente.read();
    if (!usados) {
        permiteHome = !falla || (paroRecuperable && homePermitido);
        pulsacionesInicio = pulsacionesParo;
    }
    if (paroRecuperable && !homePermitido) permiteHome = false;
    if (paroRecuperable && (!permiteHome || pulsacionesInicio != pulsacionesParo) && (c == '\r' || c == '\n') &&
        ((usados == 1 && linea[0] == 'H') || (usados == 4 && !memcmp(linea, "HOME", 4)))) {
        usados = 0;
        salida->println("PARO: envie un nuevo HOME al soltar DI-8.");
    } else recibirCaracter(c, linea, usados);
    salida = &Serial;
}

void atenderPulsador() {
    if (!PULSADOR_HOME || falla) return;
    bool pulsado = ConnectorDI7.State() != 0; // Activo lógico al cerrar a GND.
    uint32_t ahora = millis();
    if (pulsado != muestraPulsada) {
        muestraPulsada = pulsado;
        cambioPulsador = ahora;
    }
    if (ahora - cambioPulsador < ANTIRREBOTE_MS) return;
    if (!pulsado) pulsadorArmado = true;
    else if (pulsadorArmado) referenciar(); // prepararEje() consume la pulsación.
}

void loop() {
    if (!falla && paroSolicitado()) bloquear("PARO en reposo.");
    EthernetMgr.Refresh();
    if (referenciada && (eje.StatusReg().bit.AlertsPresent || !asentado())) {
        bloquear("Se perdio la confirmacion del servo en reposo.");
    }
    atenderPulsador();
    atenderUsb();
    atenderTcp();
    actualizarRearme();
}
