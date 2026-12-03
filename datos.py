#!/usr/bin/env python3
import os
import re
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

estado = {"datos": None, "oculto": 0}
CACHE = {}
RUTA_JUEGOS = os.path.expanduser("~/.config/mont-fps/juegos.txt")
PATRON_JUEGO = re.compile(r"steam|heroic|lutris|wine|proton|gamescope|bottles|umu-run|pressure-vessel|\.exe", re.I)
NO_JUEGO = {"chromium", "chrome", "firefox", "quickshell", "dms", "Hyprland", "Xwayland", "mpv", "code", "electron"}


def leer_proc(pid, nombre):
    try:
        with open("/proc/%d/%s" % (pid, nombre), "rb") as f:
            return f.read(4096).replace(b"\0", b" ").decode(errors="replace")
    except OSError:
        return ""


def es_juego(pid):
    ahora = time.monotonic()
    previo = CACHE.get(pid)
    if previo and ahora - previo[0] < 10:
        return previo[1]
    resultado = False
    comm = leer_proc(pid, "comm").strip()
    explicitos = set()
    try:
        with open(RUTA_JUEGOS) as f:
            explicitos = {l.strip() for l in f if l.strip() and not l.startswith("#")}
    except OSError:
        pass
    try:
        with open("/proc/%d/environ" % pid, "rb") as f:
            forzado = b"MONT_FPS=1\0" in f.read(1 << 20) + b"\0"
    except OSError:
        forzado = False
    if comm in explicitos or forzado:
        resultado = True
    elif comm not in NO_JUEGO:
        actual = pid
        for _ in range(14):
            if PATRON_JUEGO.search(leer_proc(actual, "cmdline")):
                resultado = True
                break
            estat = leer_proc(actual, "stat")
            try:
                actual = int(estat.rsplit(")", 1)[1].split()[1])
            except (IndexError, ValueError):
                break
            if actual <= 1:
                break
    if len(CACHE) > 256:
        CACHE.clear()
    CACHE[pid] = (ahora, resultado)
    return resultado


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
        cred = conn.getsockopt(socket.SOL_SOCKET, socket.SO_PEERCRED, struct.calcsize("3i"))
        pid = struct.unpack("3i", cred)[0]
        juego = es_juego(pid)
        if len(datos) == n and juego:
            guardar_fps(datos)
        oculto = 1 if estado["oculto"] or not juego else 0
        conn.sendall(empaquetar(estado["datos"], oculto))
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
    estado["datos"] = sis.leer()
    threading.Thread(target=servidor, daemon=True).start()
    while True:
        estado["oculto"] = 1 if os.path.exists(RUTA_OCULTO) else 0
        estado["datos"] = sis.leer()
        time.sleep(0.5)


if __name__ == "__main__":
    main()
