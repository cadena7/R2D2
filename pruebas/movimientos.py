"""Prueba TCP de cambios de filtro R2D2. Solo usa la biblioteca estándar."""
import ipaddress
import json
import math
import random
import select
import socket
import sys
import time


def pedir(mensaje, convertir, valido):
    while True:
        try:
            valor = convertir(input(mensaje).strip())
            if valido(valor):
                return valor
        except ValueError:
            pass
        print("Valor inválido. Intenta de nuevo.")


def leer_linea(conexion, entrada, limite):
    # Esperas cortas para que Python atienda Ctrl+C también en Windows.
    while b"\n" not in entrada:
        restante = limite - time.monotonic()
        if restante <= 0:
            raise TimeoutError("Tiempo de respuesta agotado")
        if not select.select([conexion], [], [], min(0.05, restante))[0]:
            continue
        bloque = conexion.recv(2048)
        if not bloque:
            raise ConnectionError("El ClearCore cerró la conexión")
        entrada.extend(bloque)
        if entrada.find(b"\n") >= 2048 or (len(entrada) >= 2048 and b"\n" not in entrada):
            raise ValueError("Respuesta demasiado larga")
    fin = entrada.index(b"\n") + 1
    linea = entrada[:fin]
    del entrada[:fin]
    return linea.decode("ascii").strip()


def consultar(conexion, entrada, orden):
    conexion.sendall((orden + "\n").encode("ascii"))
    return leer_linea(conexion, entrada, time.monotonic() + 11)


def solicitar_paro(conexion, entrada):
    try:
        conexion.settimeout(1)
        conexion.sendall(b"STOP\n")
        print("\nSTOP enviado. Esperando confirmación del ClearCore.", flush=True)
        limite = time.monotonic() + 6
        # Puede quedar una respuesta de movimiento o de EDOJ antes del acuse.
        while leer_linea(conexion, entrada, limite) != "STOP RECIBIDO":
            pass
        print("STOP recibido por el controlador.", flush=True)
        while time.monotonic() < limite:
            conexion.sendall(b"EDOJ\n")
            linea = leer_linea(conexion, entrada, limite)
            while not linea.startswith("{"):
                linea = leer_linea(conexion, entrada, limite)
            datos = json.loads(linea)
            estado = datos.get("estado")
            if estado in ("paro_di8", "esperando_home") and datos.get("filtro") is None:
                print(f"Paro operativo confirmado ({estado}). Se requiere un nuevo HOME.")
                return
            if estado == "falla":
                print("Falla del controlador:", datos.get("detalle"))
                break
            time.sleep(0.1)
    except (OSError, ValueError, KeyboardInterrupt) as error:
        print("Verificación de STOP interrumpida.", error)
    print("PARO SIN CONFIRMAR. Comprueba el equipo físicamente.")


def filtro_confirmado(conexion, entrada):
    datos = json.loads(consultar(conexion, entrada, "EDOJ"))
    if not isinstance(datos, dict):
        raise ValueError("EDOJ inválido")
    filtro = datos.get("filtro")
    if (datos.get("estado") != "en_posicion" or datos.get("controlador") is not True
            or datos.get("objetivo") is not None or type(filtro) is not int or not 1 <= filtro <= 8):
        raise ValueError(f"Sin posición confirmada. Estado {datos.get('estado')}, "
                         f"filtro {filtro}, detalle {datos.get('detalle')}")
    return filtro


def main():
    intentos = exitos = 0
    minimo = maximo = None
    acumulado = 0.0
    try:
        ip = pedir("IP del ClearCore: ", ipaddress.IPv4Address, lambda ip: not ip.is_unspecified)
        puerto = pedir("Puerto TCP (Enter = 8888): ", lambda s: int(s or "8888"), lambda n: 1 <= n <= 65535)
        total = pedir("Cantidad de cambios: ", int, lambda n: n > 0)
        pausa = pedir("Pausa tras cada llegada (s): ", lambda s: float(s.replace(",", ".")),
                      lambda n: math.isfinite(n) and n >= 0)
        modo = pedir("Modo: [S]ecuencial o [A]leatorio (Enter = S): ", str.lower,
                     lambda s: s in ("", "s", "secuencial", "a", "aleatorio", "aleatoria"))
        aleatorio = modo.startswith("a")
        # 6 s de maniobra, 3 s de parada de respaldo y margen de comunicación.
        with socket.create_connection((str(ip), puerto), timeout=11) as conexion:
            entrada = bytearray()
            try:
                actual = filtro_confirmado(conexion, entrada)
                print(f"Inicio en filtro {actual}.")
                for numero in range(1, total + 1):
                    if aleatorio:
                        destino = random.choice([n for n in range(1, 9) if n != actual])
                    else:
                        destino = actual % 8 + 1
                    print(f"[{numero}/{total}] Filtro {actual} -> {destino}", flush=True)
                    origen = actual
                    intentos += 1
                    inicio = time.perf_counter()
                    respuesta = consultar(conexion, entrada, str(destino))
                    if respuesta != f"En posicion. Filtro {destino}":
                        raise ValueError(f"Cambio sin confirmar. Respuesta: {respuesta}")
                    actual = filtro_confirmado(conexion, entrada)
                    if actual != destino:
                        raise ValueError(f"Se esperaba el filtro {destino} y EDOJ indicó {actual}")
                    duracion = time.perf_counter() - inicio
                    registro = (duracion, numero, origen, destino)
                    if minimo is None or duracion < minimo[0]:
                        minimo = registro
                    if maximo is None or duracion > maximo[0]:
                        maximo = registro
                    acumulado += duracion
                    exitos += 1
                    print(f"OK. Filtro {actual} confirmado en {duracion:.3f} s.", flush=True)
                    if numero < total:
                        time.sleep(pausa)
            except KeyboardInterrupt:
                solicitar_paro(conexion, entrada)
                return 130
        return 0
    except (KeyboardInterrupt, EOFError):
        print("\nPrueba cancelada sin sesión TCP activa. STOP no enviado.")
        return 130
    except (OSError, ValueError, OverflowError) as error:
        if intentos > exitos:
            contexto = f"en intento {intentos}/{total} (filtro {origen} -> {destino})"
        elif not intentos:
            contexto = "antes del primer movimiento"
        else:
            contexto = f"después del intento {intentos}/{total} confirmado"
        tipo = "FALLA DE COMUNICACIÓN" if isinstance(error, OSError) else "FALLA"
        print(f"{tipo} {contexto}. {error}", flush=True)
        print("Prueba detenida. No se enviarán más cambios.")
        if intentos > exitos and isinstance(error, OSError):
            print("Posición sin confirmar. El eje podría seguir en movimiento.")
        return 1
    finally:
        print(f"Intentos: {intentos} | Exitosos: {exitos} | Fallidos o sin confirmar: {intentos - exitos}")
        if exitos:
            for etiqueta, registro in (("Mínimo", minimo), ("Máximo", maximo)):
                segundos, intento, desde, hasta = registro
                print(f"{etiqueta}: {segundos:.3f} s | Intento {intento} | Filtro {desde} -> {hasta}")
            print(f"Promedio: {acumulado / exitos:.3f} s")
        else:
            print("Sin cambios confirmados para calcular tiempos.")


if __name__ == "__main__":
    sys.exit(main())
