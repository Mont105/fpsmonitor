#!/usr/bin/env python3
import os
import socket
import struct
import threading
import time

import monitor

NOMBRE = "\0mont-fps-sis"
RUTA_FPS = "/dev/shm/mont-fps-fps.bin"
RUTA_OCULTO = "/dev/shm/mont-fps-oculto"
MAGIA_SIS = 0x31534D46
MAGIA_FPS = 0x3150464D
CAMPOS = ("cpu_uso", "cpu_temp", "cpu_mhz_prom", "gpu_uso", "gpu_temp", "gpu_sclk", "gpu_w",
          "vram_usada", "vram_total", "ram_usada", "ram_total")
FMT_STATS = "<IIIffff16s"

estado = {"paquete": b"", "oculto": 0}


def empaquetar(d, oculto):
    vals = [-1.0 if d.get(c) is None else float(d[c]) for c in CAMPOS]
    return struct.pack("<IIQ%dfI" % len(CAMPOS), MAGIA_SIS, 1, time.monotonic_ns(), *vals, oculto)


def guardar_fps(datos):
    magia, pid, vivo, fps, low1, low01, ms, comm = struct.unpack(FMT_STATS, datos)
    if magia != MAGIA_FPS:
        return
    tmp = RUTA_FPS + ".tmp"
    with open(tmp, "wb") as f:
        f.write(datos + struct.pack("<Q", time.monotonic_ns()))
    os.replace(tmp, RUTA_FPS)


def atender(conn):
    try:
        conn.settimeout(0.2)
        datos = b""
        n = struct.calcsize(FMT_STATS)
        while len(datos) < n:
            trozo = conn.recv(n - len(datos))
            if not trozo:
                break
            datos += trozo
        if len(datos) == n:
            guardar_fps(datos)
        conn.sendall(estado["paquete"])
    except OSError:
        pass
    finally:
        conn.close()


def servidor():
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(NOMBRE)
    srv.listen(8)
    while True:
        conn, _ = srv.accept()
        atender(conn)


def main():
    sis = monitor.Sistema()
    time.sleep(0.5)
    estado["paquete"] = empaquetar(sis.leer(), 0)
    threading.Thread(target=servidor, daemon=True).start()
    while True:
        oculto = 1 if os.path.exists(RUTA_OCULTO) else 0
        estado["paquete"] = empaquetar(sis.leer(), oculto)
        time.sleep(0.5)


if __name__ == "__main__":
    main()
