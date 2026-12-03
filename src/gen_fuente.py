#!/usr/bin/env python3
import gzip
import struct
import sys

ruta = "/usr/share/kbd/consolefonts/Lat2-Terminus16.psfu.gz"
datos = gzip.open(ruta).read()
if struct.unpack_from("<I", datos, 0)[0] == 0x864AB572:
    _, _, hdr, flags, n, alto_glifo, alto, ancho = struct.unpack_from("<8I", datos, 0)
    glifos = datos[hdr:hdr + n * alto_glifo]
    paso = alto_glifo
else:
    modo = datos[2]
    n = 512 if modo & 1 else 256
    alto = datos[3]
    glifos = datos[4:4 + n * alto]
    paso = alto
    ancho = 8
assert ancho == 8 and alto == 16, (ancho, alto)

filas = []
for c in range(32, 127):
    filas.append(glifos[c * paso:c * paso + 16])

with open("fuente.h", "w") as f:
    f.write("static const unsigned char FUENTE[95][16] = {\n")
    for g in filas:
        f.write("    {" + ",".join("0x%02x" % b for b in g) + "},\n")
    f.write("};\n")
print("fuente.h generado", len(filas), "glifos")
