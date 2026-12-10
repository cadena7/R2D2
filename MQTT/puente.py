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
APAGADO = dict(servicio="desconectado", controlador=None, estado="desconocido",
               filtro=None, objetivo=None, di6=None, perfil=None, detalle=None, rechazo=None, utc=None)


class Puente:
    def __init__(self, loop):
        self.loop = loop
        self.estado = dict(APAGADO, servicio="activo", controlador=False,
                           estado="sin_controlador")
        self.estado_en_vivo = False
        self.espera_json = False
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
            self.mqtt.publish(ESTADO, json.dumps(self.estado), qos=1, retain=True)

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
                    self.orden = "?"  # Sustituir cualquier orden aún sin transmitir.
                    self.despertar.set()
            return
        if orden in (b"?", b"EDO", b"STATUS", b"EDOJ"):
            if self.paro_pendiente or self.orden or not self.estado["controlador"]:
                self.publicar()
                return
            orden = "?"
        elif orden in (b"H", b"HOME"):
            orden = "H"
        elif orden in (b"PERFIL", b"L", b"F") or re.fullmatch(rb"[1-8]", orden):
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
        if fase in ("moviendo", "buscando_inicio") and orden != "?":
            self.publicar(rechazo="Equipo ocupado")
            return
        if fase == "falla" and orden not in ("?", "PERFIL"):
            self.publicar(rechazo="Falla bloqueada")
            return
        if fase in ("paro_di8", "esperando_home") and orden not in ("?", "PERFIL"):
            if fase != "esperando_home" or orden != "H":
                self.publicar(rechazo="Suelte DI-8 y envíe un nuevo HOME")
                return
        if fase == "sin_referencia" and orden.isdigit():
            self.publicar(rechazo="Primero envíe HOME")
            return
        self.orden = orden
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

    async def linea(self, entrada, plazo):
        # EDOJ comparte la conexión con la orden. Una maniobra corta puede
        # terminar antes de que el controlador alcance a leer la consulta.
        limite = self.loop.time() + plazo
        linea = await self.leer_linea(entrada, plazo)
        if self.espera_json and linea.startswith("{"):
            datos = json.loads(linea)
            if not isinstance(datos, dict) or not isinstance(datos.get("estado"), str):
                raise ValueError("Respuesta EDOJ incompleta")
            self.espera_json = False
            if datos["estado"] in ("moviendo", "buscando_inicio"):
                if (type(datos.get("objetivo")) is not int or not 1 <= datos["objetivo"] <= 8
                        or type(datos.get("di6")) is not bool):
                    raise ValueError("EDOJ sin destino o lectura DI-6 válidos")
                self.publicar(estado=datos["estado"], objetivo=datos["objetivo"],
                              filtro=None, di6=datos["di6"], detalle="Maniobra activa en ClearCore")
            linea = await self.leer_linea(entrada, limite - self.loop.time())
        return linea

    async def consultar(self, entrada, salida, objetivo=None, detalle=None):
        await self.enviar(salida, "?")
        sensor = await self.linea(entrada, PLAZO_TCP)
        posicion = await self.linea(entrada, PLAZO_TCP)
        estado = await self.linea(entrada, PLAZO_TCP)
        numero = re.fullmatch(r"Filtro \(0 = desconocido\): ([0-8])", posicion)
        lectura = re.fullmatch(r"DI-6: (activa|libre)(?: \| Freno \(orden\): (aplicado|liberado|desconocido|sin_freno))?", sensor)
        if not lectura or not numero:
            raise ValueError("Respuesta inesperada a ?: " + repr((sensor, posicion, estado)))
        filtro = int(numero[1]) or None
        destino = None
        fase_actual = re.fullmatch(r"Estado: (moviendo|buscando_inicio) objetivo=([1-8])", estado)
        self.estado_en_vivo = estado.startswith("Estado: ")
        if fase_actual:
            fase, destino = fase_actual[1], int(fase_actual[2])
        elif self.estado_en_vivo:
            fase = estado.removeprefix("Estado: ")
            if fase not in ("en_posicion", "sin_referencia", "falla", "paro_di8", "esperando_home"):
                raise ValueError("Estado desconocido: " + estado)
        else:
            # Formato de tres líneas del firmware anterior.
            anteriores = {"Falla bloqueada.": "falla", "PARO DI-8.": "paro_di8",
                          "PARO: esperando HOME.": "esperando_home",
                          "H = referencia, 1..8 = filtro.": "en_posicion" if filtro else "sin_referencia"}
            if estado not in anteriores:
                raise ValueError("Estado desconocido: " + estado)
            fase = anteriores[estado]
        if (fase == "en_posicion") != (filtro is not None):
            raise ValueError("Estado incompatible con el filtro confirmado")
        if fase == "falla" and detalle is None:
            detalle = self.estado["detalle"] if self.estado["estado"] == "falla" else estado
        if objetivo is not None and fase == "en_posicion" and filtro != objetivo:
            raise ValueError("El filtro consultado difiere del destino confirmado")
        if self.paro_recibido and fase in ("paro_di8", "esperando_home", "falla"):
            self.paro_pendiente = self.paro_recibido = False
            if detalle is None:
                detalle = "STOP confirmado por ClearCore"
        self.publicar(controlador=True, estado=fase, filtro=filtro, objetivo=destino,
                      di6=lectura[1] == "activa", detalle=detalle)

    async def mover(self, entrada, salida, orden):
        destino = 1 if orden == "H" else int(orden)
        logging.info("Enviando %s al ClearCore", orden)
        self.espera_json = self.estado_en_vivo
        await self.enviar(salida, orden + "\nEDOJ" if self.espera_json else orden)
        self.publicar(estado="orden_enviada",
                      filtro=None, objetivo=destino, di6=None, rechazo=None,
                      detalle="Orden enviada; esperando confirmación del servo")
        respuesta = await self.linea(entrada, PLAZO_HOME if orden == "H" else PLAZO_FILTRO)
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
        valores = re.fullmatch(r"PERFIL ([0-9]+) ([0-9]+) ([0-9]+)(?: ([0-9]+))?", respuesta)
        if valores:
            campos = ("vel_inicio", "vel", "acel", "acel_inicio")
            self.publicar(perfil=dict(zip(campos, (int(v) for v in valores.groups() if v is not None))), rechazo=None)
        else:
            self.publicar(perfil=None, rechazo=respuesta)

    async def rueda(self):
        demora = 1
        while True:
            salida = None
            try:
                entrada, salida = await asyncio.wait_for(
                    asyncio.open_connection(CONTROLADOR, PUERTO_TCP, limit=512), PLAZO_TCP)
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
                    if self.orden == "?":
                        await self.consultar(entrada, salida)
                    elif self.orden == "PERFIL":
                        await self.perfil(entrada, salida, self.orden)
                    elif self.estado["estado"] == "falla":
                        self.publicar(rechazo="Falla bloqueada")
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
                self.publicar(estado="sin_controlador", controlador=False, filtro=None,
                              objetivo=None, di6=None, perfil=None, detalle=motivo)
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
