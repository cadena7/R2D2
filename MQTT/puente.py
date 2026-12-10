"""Puente MQTT ↔ ClearCore. Ejecutar con Python 3.10+ y paho-mqtt 1.6.1."""
import asyncio
import json
import logging
import os
import re
import signal
from datetime import datetime, timezone

import paho.mqtt.client as mqtt

BROKER = os.getenv("MQTT_HOST", "")          # Completar con la IP o DNS del broker.
CONTROLADOR = os.getenv("CLEARCORE_HOST", "")  # Completar con la IP o DNS de la rueda.
PUERTO_MQTT = int(os.getenv("MQTT_PORT", "1883"))
PUERTO_TCP = int(os.getenv("CLEARCORE_PORT", "8888"))
CMD = "oan/control/1.5m/r2d2/rueda/cmd"
ESTADO = "oan/control/1.5m/r2d2/rueda/estado"
SONDEO = 0.5  # Segundos de reposo después de completar la consulta anterior.
PLAZO_TCP = 8
PLAZO_HOME = 15  # Incluye margen para parada de respaldo y respuesta TCP.
PLAZO_FILTRO = 11
APAGADO = dict(reboot_permitido=False, reboot_motivo="Servicio desconectado", servicio="desconectado", controlador=None, estado="desconocido",
               filtro=None, objetivo=None, posicion_pulsos=None, destino_pulsos=None, di6_sensor=None, freno_orden=None, m0_habilitado=None, red=None, ip=None, perfil=None, detalle=None, rechazo=None, utc=None)


class Puente:
    def __init__(self, loop):
        self.loop = loop
        self.estado = dict(APAGADO, servicio="activo", controlador=False,
                           estado="sin_controlador", reboot_motivo="Sin enlace al ClearCore")
        self.espera_json = False
        self.espera_movimiento = False
        self.salida_tcp = None
        self.paro_pendiente = False
        self.paro_recibido = False
        self.orden = None
        self.despertar = asyncio.Event()
        self.mqtt = mqtt.Client("r2d2-puente", clean_session=True)
        self.mqtt.will_set(ESTADO, json.dumps(APAGADO), qos=1, retain=True)
        self.mqtt.reconnect_delay_set(1, 30)
        self.mqtt.max_queued_messages_set(8)
        self.mqtt.enable_logger()
        self.mqtt.on_connect = self.conectado
        self.mqtt.on_message = self.mensaje

    def conectado(self, client, userdata, flags, rc):
        if rc == 0:
            client.subscribe(CMD, qos=0)
            self.loop.call_soon_threadsafe(self.publicar)
        else:
            logging.warning("Broker rechazó conexión: %s", rc)

    def mensaje(self, client, userdata, msg):
        # Los callbacks de Paho usan otro hilo. Solo el lazo asyncio maneja el eje.
        if msg.retain or msg.dup or len(msg.payload) > 32:
            logging.warning("Comando retenido, duplicado o demasiado largo")
            return
        orden = msg.payload.strip().upper()
        self.loop.call_soon_threadsafe(self.recibir, orden)

    def publicar(self, **cambios):
        self.estado.update(cambios)
        self.estado["utc"] = datetime.now(timezone.utc).isoformat()
        if self.mqtt.is_connected():
            mensaje = self.estado.copy()
            if mensaje["reboot_permitido"] and (self.paro_pendiente or self.orden not in (None, "EDOJ")):
                mensaje.update(reboot_permitido=False, reboot_motivo="Puente ocupado")
            self.mqtt.publish(ESTADO, json.dumps(mensaje), qos=1, retain=True)

    def recibir(self, orden):
        if orden in (b"S", b"STOP"):
            if self.salida_tcp is None or not self.estado["controlador"]:
                self.publicar(rechazo="STOP sin enlace al ClearCore")
                return
            if not self.paro_pendiente:
                # Mismo loop y socket que mover(); un solo lector de respuestas.
                self.salida_tcp.write(b"STOP\n")
                self.paro_pendiente = True
                self.paro_recibido = False
                self.publicar(rechazo=None, detalle="STOP enviado; esperando confirmación")
                if self.orden is None or self.despertar.is_set():
                    self.orden = "EDOJ"  # Sustituir cualquier orden aún sin transmitir.
                    self.despertar.set()
            return
        if orden in (b"?", b"EDO", b"STATUS", b"EDOJ"):
            if self.espera_movimiento and not self.paro_pendiente:
                if not self.espera_json:
                    self.salida_tcp.write(b"EDOJ\n")
                    self.espera_json = True
                return
            if self.paro_pendiente or self.orden or not self.estado["controlador"]:
                self.publicar()
                return
            orden = "EDOJ"
        elif orden in (b"H", b"HOME"):
            orden = "H"
        elif orden in (b"PERFIL", b"L", b"F", b"REBOOT") or re.fullmatch(rb"[1-8]", orden):
            orden = orden.decode("ascii")
        elif re.fullmatch(rb"(VEL_INICIO|VEL|ACEL_INICIO|ACEL) [0-9]{1,10}", orden):
            if not 1 <= int(orden.split()[1]) <= 0xFFFFFFFF:
                self.publicar(rechazo="Valor fuera de rango (1..4294967295)")
                return
            orden = orden.decode("ascii")
        else:
            self.publicar(rechazo="Comando inválido")
            return
        fase = self.estado["estado"]
        if self.paro_pendiente or self.orden or not self.estado["controlador"]:
            self.publicar(rechazo="Equipo ocupado o no disponible")
            return
        if fase in ("moviendo", "buscando_inicio") and orden != "EDOJ":
            self.publicar(rechazo="Equipo ocupado")
            return
        if fase == "falla" and orden not in ("EDOJ", "PERFIL", "REBOOT"):
            self.publicar(rechazo="Falla bloqueada")
            return
        if fase in ("paro_di8", "esperando_home") and orden not in ("EDOJ", "PERFIL"):
            if fase != "esperando_home" or orden != "H":
                self.publicar(rechazo="Suelte DI-8 y envíe un nuevo HOME")
                return
        if fase == "sin_referencia" and orden.isdigit():
            self.publicar(rechazo="Primero envíe HOME")
            return
        self.orden = orden
        if orden != "EDOJ":
            self.publicar()
        self.despertar.set()

    async def enviar(self, salida, orden):
        salida.write((orden + "\n").encode("ascii"))
        await asyncio.wait_for(salida.drain(), PLAZO_TCP)

    async def leer_linea(self, entrada, plazo):
        limite = self.loop.time() + plazo
        while True:
            datos = await asyncio.wait_for(entrada.readline(), limite - self.loop.time())
            if datos.rstrip(b"\r\n") != b"STOP RECIBIDO":
                break
            self.paro_recibido = True
        if not datos.endswith(b"\n"):
            raise ConnectionError("Respuesta incompleta del ClearCore")
        return datos.decode("ascii").rstrip("\r\n")

    @staticmethod
    def estado_json(linea):
        datos = json.loads(linea)
        if isinstance(datos, dict) and "di6_sensor" not in datos and "di6" in datos:
            datos["di6_sensor"] = datos["di6"]  # Firmware anterior al cambio de nombre.
        campos = ("estado", "filtro", "objetivo", "di6_sensor", "perfil", "detalle")
        if not isinstance(datos, dict) or not all(campo in datos for campo in campos):
            raise ValueError("Respuesta EDOJ incompleta")
        lectura = {campo: datos[campo] for campo in campos}
        fase = lectura["estado"]
        activa = fase in ("moviendo", "buscando_inicio")
        if not activa and fase not in ("en_posicion", "sin_referencia", "falla", "paro_di8", "esperando_home"):
            raise ValueError("Fase EDOJ desconocida")
        for campo, requerido in (("filtro", fase == "en_posicion"), ("objetivo", activa)):
            valor = lectura[campo]
            if requerido and (type(valor) is not int or not 1 <= valor <= 8):
                raise ValueError("EDOJ sin " + campo + " válido")
            if not requerido and valor is not None:
                raise ValueError("EDOJ incompatible con " + campo)
        perfil = lectura["perfil"]
        if not isinstance(perfil, dict) or not all(type(perfil.get(k)) is int and perfil[k] > 0
                for k in ("vel_inicio", "vel", "acel", "acel_inicio")):
            raise ValueError("Perfil EDOJ inválido")
        if type(lectura["di6_sensor"]) is not bool or (
                "m0_habilitado" in datos and type(datos["m0_habilitado"]) is not bool):
            raise ValueError("Señal EDOJ inválida")
        freno = datos.get("freno_orden")
        if "freno_orden" in datos and freno not in ("aplicado", "liberado", "desconocido", "sin_freno"):
            raise ValueError("Orden de freno EDOJ inválida")
        lectura["red"] = datos.get("red")
        lectura["ip"] = datos.get("ip")
        for campo in ("posicion_pulsos", "destino_pulsos"):
            valor = datos.get(campo)
            if valor is not None and (type(valor) is not int or not -2147483648 <= valor <= 2147483647):
                raise ValueError("EDOJ inválido para " + campo)
            lectura[campo] = valor
        lectura["freno_orden"] = freno
        lectura["m0_habilitado"] = datos.get("m0_habilitado")
        permiso = datos.get("reboot_permitido", False)
        motivo = datos.get("reboot_motivo") if "reboot_permitido" in datos else "Firmware sin indicador REBOOT"
        if type(permiso) is not bool or (permiso and motivo is not None) or (
                not permiso and (not isinstance(motivo, str) or not motivo)):
            raise ValueError("Permiso REBOOT inválido")
        lectura.update(reboot_permitido=permiso, reboot_motivo=motivo)
        return lectura

    async def linea(self, entrada, plazo):
        # La instantánea inicial puede llegar antes o después del acuse de movimiento.
        limite = self.loop.time() + plazo
        linea = await self.leer_linea(entrada, plazo)
        while self.espera_json and linea.startswith("{"):
            lectura = self.estado_json(linea)
            self.espera_json = False
            if lectura["estado"] in ("moviendo", "buscando_inicio"):
                self.publicar(**lectura)
            linea = await self.leer_linea(entrada, limite - self.loop.time())
        return linea

    async def consultar(self, entrada, salida, objetivo=None, detalle=None):
        await self.enviar(salida, "EDOJ")
        lectura = self.estado_json(await self.linea(entrada, PLAZO_TCP))
        fase = lectura["estado"]
        if objetivo is not None and fase == "en_posicion" and lectura["filtro"] != objetivo:
            raise ValueError("El filtro consultado difiere del destino confirmado")
        if self.paro_recibido and fase in ("paro_di8", "esperando_home", "falla"):
            self.paro_pendiente = self.paro_recibido = False
            detalle = detalle or lectura["detalle"] or "STOP confirmado por ClearCore"
        if detalle is not None:
            lectura["detalle"] = detalle
        self.publicar(controlador=True, **lectura)

    async def mover(self, entrada, salida, orden):
        destino = 1 if orden == "H" else int(orden)
        logging.info("Enviando %s al ClearCore", orden)
        self.espera_json = True
        await self.enviar(salida, orden + "\nEDOJ")
        self.publicar(estado="orden_enviada", reboot_permitido=False, reboot_motivo="Orden en curso",
                      filtro=None, objetivo=destino, posicion_pulsos=None, destino_pulsos=None, di6_sensor=None, freno_orden=None, m0_habilitado=None, rechazo=None,
                      detalle="Orden enviada; esperando confirmación del servo")
        self.espera_movimiento = True
        try:
            respuesta = await self.linea(entrada, PLAZO_HOME if orden == "H" else PLAZO_FILTRO)
        finally:
            self.espera_movimiento = False
        logging.info("Respuesta del ClearCore: %s", respuesta)
        if respuesta in (f"En posicion. Filtro {destino}", "Filtro ya seleccionado."):
            await self.consultar(entrada, salida, destino, respuesta)
        elif respuesta in ("ERR maniobra en curso", "Primero envia H.", "Corrige la falla y reinicia.",
                           "PARO: envie un nuevo HOME al soltar DI-8."):
            await self.consultar(entrada, salida, detalle=respuesta)
        else:
            await self.leer_falla(entrada, salida, respuesta)

    async def leer_falla(self, entrada, salida, respuesta):
        # bloquear() emite el motivo, una advertencia opcional y el cierre.
        cierre = await self.linea(entrada, PLAZO_TCP)
        if cierre.startswith("Parada sin confirmar."):
            respuesta += " " + cierre
            cierre = await self.linea(entrada, PLAZO_TCP)
        if cierre not in ("PARO DI-8.", "Falla bloqueada. Corregir y reiniciar."):
            raise ValueError("Respuesta de movimiento inesperada: " + respuesta)
        await self.consultar(entrada, salida, detalle=respuesta)

    async def probar_freno(self, entrada, salida, orden):
        await self.enviar(salida, orden)
        respuesta = await self.linea(entrada, PLAZO_TCP)
        if respuesta == f"FRENO {orden} OK":
            self.estado["rechazo"] = None
            await self.consultar(entrada, salida, detalle=respuesta)
        elif respuesta.startswith(("ERR", "Ordenes:", "PARO:", "Corrige la falla")):
            self.publicar(rechazo=respuesta)
        else:
            await self.leer_falla(entrada, salida, respuesta)

    async def perfil(self, entrada, salida, orden):
        await self.enviar(salida, orden)
        respuesta = await self.linea(entrada, PLAZO_TCP)
        valores = re.fullmatch(r"PERFIL VEL_INICIO=(?P<vel_inicio>[0-9]+) ACEL_INICIO=(?P<acel_inicio>[0-9]+) "
                               r"VEL=(?P<vel>[0-9]+) ACEL=(?P<acel>[0-9]+)", respuesta)
        if not valores:
            # Los firmwares anteriores enviaban tres o cuatro campos sin etiqueta.
            valores = re.fullmatch(r"PERFIL (?P<vel_inicio>[0-9]+) (?P<vel>[0-9]+) (?P<acel>[0-9]+)"
                                   r"(?: (?P<acel_inicio>[0-9]+))?", respuesta)
        if valores:
            self.publicar(perfil={k: int(v) for k, v in valores.groupdict().items() if v is not None}, rechazo=None)
        else:
            self.publicar(perfil=None, rechazo=respuesta)

    async def rueda(self):
        demora = 1
        while True:
            salida = None
            try:
                entrada, salida = await asyncio.wait_for(
                    asyncio.open_connection(CONTROLADOR, PUERTO_TCP, limit=1024), PLAZO_TCP)
                await self.consultar(entrada, salida)
                self.salida_tcp = salida
                demora = 1
                logging.info("ClearCore sincronizado")
                while True:
                    try:
                        await asyncio.wait_for(self.despertar.wait(), SONDEO)
                    except asyncio.TimeoutError:
                        await self.consultar(entrada, salida)
                        continue
                    self.despertar.clear()
                    if self.orden == "EDOJ":
                        await self.consultar(entrada, salida)
                    elif self.orden == "PERFIL":
                        await self.perfil(entrada, salida, self.orden)
                    elif self.estado["estado"] == "falla" and self.orden != "REBOOT":
                        self.publicar(rechazo="Falla bloqueada")
                    elif self.orden == "REBOOT":
                        await self.enviar(salida, "REBOOT")
                        respuesta = await self.linea(entrada, PLAZO_TCP)
                        if respuesta == "REBOOT OK":
                            raise ConnectionError("REBOOT aceptado; esperando reconexión")
                        if respuesta.startswith("ERR "):
                            self.publicar(rechazo=respuesta)
                        else:
                            await self.leer_falla(entrada, salida, respuesta)
                    elif self.orden in ("L", "F"):
                        if self.estado["estado"] in ("paro_di8", "esperando_home"):
                            self.publicar(rechazo="Paro activo")
                        else:
                            await self.probar_freno(entrada, salida, self.orden)
                    elif " " in self.orden:
                        await self.perfil(entrada, salida, self.orden)
                    else:
                        await self.mover(entrada, salida, self.orden)
                    self.orden = None
            except (OSError, asyncio.TimeoutError, ValueError) as exc:
                motivo = str(exc) or type(exc).__name__
                logging.warning("ClearCore: %s; reintento en %ss", motivo, demora)
                self.publicar(estado="sin_controlador", controlador=False, reboot_permitido=False,
                              reboot_motivo="Sin enlace al ClearCore", filtro=None,
                              objetivo=None, posicion_pulsos=None, destino_pulsos=None, di6_sensor=None, freno_orden=None, m0_habilitado=None, red=None, ip=None, perfil=None, detalle=motivo)
            finally:
                self.salida_tcp = None
                self.paro_pendiente = self.paro_recibido = False
                self.orden = None
                self.espera_json = False
                self.despertar.clear()
                if salida:
                    salida.close()
            await asyncio.sleep(demora)
            demora = min(30, demora * 2)


async def main():
    loop = asyncio.get_running_loop()
    fin = asyncio.Event()
    for sig in (signal.SIGINT, signal.SIGTERM):
        loop.add_signal_handler(sig, fin.set)
    puente = Puente(loop)
    if BROKER:
        puente.mqtt.connect_async(BROKER, PUERTO_MQTT, keepalive=30)
        puente.mqtt.loop_start()
    else:
        logging.warning("MQTT_HOST pendiente de configurar")
    tarea = asyncio.create_task(puente.rueda()) if CONTROLADOR else None
    if tarea is None:
        logging.warning("CLEARCORE_HOST pendiente de configurar")
    try:
        if tarea:
            parada = asyncio.create_task(fin.wait())
            await asyncio.wait([parada, tarea], return_when=asyncio.FIRST_COMPLETED)
            if tarea.done():
                tarea.result()  # Un fallo inesperado sale a Supervisor.
        else:
            await fin.wait()
    finally:
        if tarea:
            tarea.cancel()
            await asyncio.gather(tarea, return_exceptions=True)
        if puente.mqtt.is_connected():
            aviso = puente.mqtt.publish(ESTADO, json.dumps(APAGADO), qos=1, retain=True)
            aviso.wait_for_publish(timeout=2)
        if BROKER:
            puente.mqtt.disconnect()
            puente.mqtt.loop_stop()


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    asyncio.run(main())
