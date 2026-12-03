#!/usr/bin/env python3
import os
import struct
import time

import monitor

RUTA = "/dev/shm/mont-fps-sis.bin"
MAGIA = 0x31534D46
CAMPOS = ("cpu_uso", "cpu_temp", "cpu_mhz_prom", "gpu_uso", "gpu_temp", "gpu_sclk", "gpu_w",
          "vram_usada", "vram_total", "ram_usada", "ram_total")


def empaquetar(d):
    vals = [-1.0 if d.get(c) is None else float(d[c]) for c in CAMPOS]
    return struct.pack("<IIQ%df" % len(CAMPOS), MAGIA, 1, time.monotonic_ns(), *vals)


def main():
    sis = monitor.Sistema()
    time.sleep(0.5)
    tmp = RUTA + ".tmp"
    while True:
        with open(tmp, "wb") as f:
            f.write(empaquetar(sis.leer()))
        os.replace(tmp, RUTA)
        time.sleep(0.5)


if __name__ == "__main__":
    main()
