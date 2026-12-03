#!/usr/bin/env python3
import glob
import math
import mmap
import os
import struct
import sys
import time

import psutil

RUTA_FRAMES = "/dev/shm/mont-fps-frames.bin"
ANILLO = 65536
OFF_CUENTA = 32
OFF_TS = 40
VENTANA_LOW = 30.0
MAGIA = 0x3150464D


def leer(ruta, por_defecto=None):
    try:
        with open(ruta) as f:
            return f.read().strip()
    except OSError:
        return por_defecto


def num(ruta, escala=1.0):
    v = leer(ruta)
    try:
        return float(v) / escala
    except (TypeError, ValueError):
        return None


def hwmon_por_nombre(nombre):
    for d in glob.glob("/sys/class/hwmon/hwmon*"):
        if leer(d + "/name") == nombre:
            return d
    return None


class Frames:
    def __init__(self):
        self.mm = None
        self.inodo = None

    def _abrir(self):
        try:
            st = os.stat(RUTA_FRAMES)
        except OSError:
            self.mm = None
            return
        if self.mm is not None and self.inodo == (st.st_ino, st.st_mtime_ns // 10**12):
            return
        try:
            f = open(RUTA_FRAMES, "rb")
            self.mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
            f.close()
            self.inodo = (st.st_ino, st.st_mtime_ns // 10**12)
        except (OSError, ValueError):
            self.mm = None

    def medir(self):
        self._abrir()
        if self.mm is None or len(self.mm) < OFF_TS + 8 * ANILLO:
            return None
        if struct.unpack_from("<I", self.mm, 0)[0] != MAGIA:
            return None
        comm = self.mm[16:32].split(b"\0")[0].decode(errors="replace").strip()
        cuenta = struct.unpack_from("<Q", self.mm, OFF_CUENTA)[0]
        if cuenta < 2:
            return None
        n = min(cuenta, ANILLO)
        ts = struct.unpack_from("<%dQ" % ANILLO, self.mm, OFF_TS)
        orden = [ts[(cuenta - n + i) % ANILLO] for i in range(n)]
        ahora = time.monotonic_ns()
        if ahora - orden[-1] > 2_000_000_000:
            return {"vivo": False, "proceso": comm}
        ult1 = [t for t in orden if ahora - t <= 1_000_000_000]
        if len(ult1) >= 2:
            fps = (len(ult1) - 1) / ((ult1[-1] - ult1[0]) / 1e9)
        else:
            fps = 0.0
        ventana = [t for t in orden if ahora - t <= VENTANA_LOW * 1e9]
        dts = [(ventana[i + 1] - ventana[i]) / 1e6 for i in range(len(ventana) - 1)]
        low1 = None
        low01 = None
        if len(dts) >= 20:
            dts.sort(reverse=True)
            k = max(1, math.ceil(len(dts) * 0.01))
            low1 = 1000.0 / (sum(dts[:k]) / k)
            k2 = max(1, math.ceil(len(dts) * 0.001))
            low01 = 1000.0 / (sum(dts[:k2]) / k2)
        ms = (ult1[-1] - ult1[-2]) / 1e6 if len(ult1) >= 2 else 0.0
        return {"vivo": True, "proceso": comm, "fps": fps, "low1": low1, "low01": low01, "ms": ms}


class Sistema:
    def __init__(self):
        self.k10 = hwmon_por_nombre("k10temp")
        self.gpu_hw = hwmon_por_nombre("amdgpu")
        self.gpu_dev = None
        if self.gpu_hw:
            self.gpu_dev = os.path.realpath(self.gpu_hw + "/device")
        psutil.cpu_percent(None)

    def leer(self):
        d = {}
        d["cpu_uso"] = psutil.cpu_percent(None)
        por_nucleo = psutil.cpu_percent(None, percpu=True)
        d["cpu_nucleo_max"] = max(por_nucleo) if por_nucleo else None
        d["cpu_temp"] = num(self.k10 + "/temp1_input", 1000) if self.k10 else None
        try:
            fr = [x.current for x in psutil.cpu_freq(percpu=True)]
            d["cpu_mhz_prom"] = sum(fr) / len(fr)
            d["cpu_mhz_max"] = max(fr)
        except (TypeError, ZeroDivisionError, OSError):
            d["cpu_mhz_prom"] = d["cpu_mhz_max"] = None
        vm = psutil.virtual_memory()
        d["ram_usada"] = (vm.total - vm.available) / 2**30
        d["ram_libre"] = vm.available / 2**30
        d["ram_total"] = vm.total / 2**30
        if self.gpu_hw:
            d["gpu_temp"] = num(self.gpu_hw + "/temp1_input", 1000)
            d["gpu_sclk"] = num(self.gpu_hw + "/freq1_input", 1e6)
            d["gpu_mclk"] = num(self.gpu_hw + "/freq2_input", 1e6)
            d["gpu_w"] = num(self.gpu_hw + "/power1_input", 1e6)
            d["gpu_uso"] = num(self.gpu_dev + "/gpu_busy_percent")
            vu = num(self.gpu_dev + "/mem_info_vram_used")
            vt = num(self.gpu_dev + "/mem_info_vram_total")
            d["vram_usada"] = vu / 2**30 if vu is not None else None
            d["vram_total"] = vt / 2**30 if vt is not None else None
        return d


def f(v, fmt, defecto="--"):
    return fmt % v if v is not None else defecto


def lineas_texto(fr, s):
    L = []
    if fr is None or not fr.get("vivo"):
        L.append("FPS: sin juego activo")
    else:
        L.append("FPS: %s   1%% low: %s   0.1%% low: %s   frame: %s ms"
                 % (f(fr["fps"], "%.0f"), f(fr["low1"], "%.0f"), f(fr["low01"], "%.0f"), f(fr["ms"], "%.1f")))
    L.append("CPU: %s%% (nucleo max %s%%)   %s C   %s MHz prom / %s MHz max"
             % (f(s["cpu_uso"], "%.0f"), f(s["cpu_nucleo_max"], "%.0f"), f(s["cpu_temp"], "%.0f"),
                f(s["cpu_mhz_prom"], "%.0f"), f(s["cpu_mhz_max"], "%.0f")))
    if "gpu_temp" in s:
        L.append("GPU: %s%%   %s C   nucleo %s MHz   memoria %s MHz   %s W   VRAM %s/%s GB"
                 % (f(s["gpu_uso"], "%.0f"), f(s["gpu_temp"], "%.0f"), f(s["gpu_sclk"], "%.0f"),
                    f(s["gpu_mclk"], "%.0f"), f(s["gpu_w"], "%.0f"), f(s["vram_usada"], "%.1f"),
                    f(s["vram_total"], "%.1f")))
    L.append("RAM: %.1f GB usada / %.1f GB libre (de %.1f GB)" % (s["ram_usada"], s["ram_libre"], s["ram_total"]))
    return L


def modo_texto():
    fr, sis = Frames(), Sistema()
    time.sleep(1.0)
    while True:
        for l in lineas_texto(fr.medir(), sis.leer()):
            print(l)
        print()
        sys.stdout.flush()
        time.sleep(1.0)


def color_temp(v, aviso, peligro):
    if v is None:
        return "#cccccc"
    if v >= peligro:
        return "#ff5555"
    if v >= aviso:
        return "#ffb86c"
    return "#8be9a0"


def color_fps(v):
    if v is None:
        return "#cccccc"
    if v < 30:
        return "#ff5555"
    if v < 55:
        return "#ffb86c"
    return "#8be9a0"


def modo_overlay():
    from PyQt6.QtCore import Qt, QTimer
    from PyQt6.QtGui import QFont
    from PyQt6.QtWidgets import QApplication, QLabel, QVBoxLayout, QWidget

    app = QApplication(sys.argv)
    app.setApplicationName("mont-fps")
    app.setDesktopFileName("mont-fps")

    ventana = QWidget()
    ventana.setWindowTitle("mont-fps")
    ventana.setWindowFlags(
        Qt.WindowType.FramelessWindowHint
        | Qt.WindowType.WindowStaysOnTopHint
        | Qt.WindowType.WindowTransparentForInput
        | Qt.WindowType.WindowDoesNotAcceptFocus
        | Qt.WindowType.Tool
    )
    ventana.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground)
    ventana.setAttribute(Qt.WidgetAttribute.WA_ShowWithoutActivating)
    ventana.setStyleSheet("QWidget#caja { background-color: rgba(10,10,14,170); border-radius: 6px; }")
    caja = QWidget(ventana)
    caja.setObjectName("caja")
    lay = QVBoxLayout(ventana)
    lay.setContentsMargins(0, 0, 0, 0)
    lay.addWidget(caja)
    lay2 = QVBoxLayout(caja)
    lay2.setContentsMargins(10, 6, 10, 6)
    etiqueta = QLabel()
    etiqueta.setTextFormat(Qt.TextFormat.RichText)
    fuente = QFont("JetBrainsMono Nerd Font")
    fuente.setStyleHint(QFont.StyleHint.Monospace)
    fuente.setPixelSize(14)
    etiqueta.setFont(fuente)
    etiqueta.setStyleSheet("color: #e8e8e8; background: transparent;")
    lay2.addWidget(etiqueta)

    fr, sis = Frames(), Sistema()

    def tick():
        m = fr.medir()
        s = sis.leer()
        h = []
        if m and m.get("vivo"):
            h.append('<b style="color:%s;font-size:20px">%s</b> FPS &nbsp; 1%%: <b>%s</b> &nbsp; 0.1%%: <b>%s</b> &nbsp; %s ms'
                     % (color_fps(m["fps"]), f(m["fps"], "%.0f"), f(m["low1"], "%.0f"), f(m["low01"], "%.0f"), f(m["ms"], "%.1f")))
        else:
            h.append('<span style="color:#888">FPS: sin juego activo</span>')
        h.append('CPU <b>%s%%</b> &nbsp; <b style="color:%s">%s&deg;C</b> &nbsp; %s/%s MHz'
                 % (f(s["cpu_uso"], "%.0f"), color_temp(s["cpu_temp"], 70, 85), f(s["cpu_temp"], "%.0f"),
                    f(s["cpu_mhz_prom"], "%.0f"), f(s["cpu_mhz_max"], "%.0f")))
        if "gpu_temp" in s:
            h.append('GPU <b>%s%%</b> &nbsp; <b style="color:%s">%s&deg;C</b> &nbsp; %s/%s MHz &nbsp; %sW'
                     % (f(s["gpu_uso"], "%.0f"), color_temp(s["gpu_temp"], 75, 90), f(s["gpu_temp"], "%.0f"),
                        f(s["gpu_sclk"], "%.0f"), f(s["gpu_mclk"], "%.0f"), f(s["gpu_w"], "%.0f")))
            h.append('VRAM <b>%s</b>/%s GB' % (f(s["vram_usada"], "%.1f"), f(s["vram_total"], "%.1f")))
        h.append('RAM <b>%.1f</b> GB usada &nbsp; <b>%.1f</b> GB libre' % (s["ram_usada"], s["ram_libre"]))
        etiqueta.setText("<br>".join(h))
        ventana.adjustSize()

    tick()
    ventana.show()
    t = QTimer()
    t.timeout.connect(tick)
    t.start(500)
    sys.exit(app.exec())


if __name__ == "__main__":
    if "--texto" in sys.argv:
        modo_texto()
    else:
        modo_overlay()
