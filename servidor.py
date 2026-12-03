#!/usr/bin/env python3
import json
import os
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import monitor

PUERTO = 8765
DIST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "gui", "dist")
TIPOS = {".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".svg": "image/svg+xml", ".json": "application/json"}

ultimo = {"json": b"{}"}
condicion = threading.Condition()


def productor():
    fr, sis = monitor.Frames(), monitor.Sistema()
    time.sleep(1.0)
    while True:
        d = {"t": time.time(), "fps": fr.medir(), "sis": sis.leer()}
        with condicion:
            ultimo["json"] = json.dumps(d).encode()
            condicion.notify_all()
        time.sleep(0.5)


class Manejador(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        ruta = self.path.split("?")[0]
        if ruta == "/eventos":
            return self.eventos()
        if ruta == "/api/datos":
            return self.responder(200, "application/json", ultimo["json"])
        rel = "index.html" if ruta == "/" else os.path.normpath(ruta.lstrip("/"))
        arch = os.path.realpath(os.path.join(DIST, rel))
        if not arch.startswith(DIST + os.sep) or not os.path.isfile(arch):
            return self.responder(404, "text/plain", b"no encontrado")
        with open(arch, "rb") as f:
            self.responder(200, TIPOS.get(os.path.splitext(arch)[1], "application/octet-stream"), f.read())

    def responder(self, codigo, tipo, cuerpo):
        self.send_response(codigo)
        self.send_header("Content-Type", tipo)
        self.send_header("Content-Length", str(len(cuerpo)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(cuerpo)

    def eventos(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        previo = None
        try:
            while True:
                with condicion:
                    condicion.wait_for(lambda: ultimo["json"] is not previo, timeout=5)
                    actual = ultimo["json"]
                if actual is previo:
                    self.wfile.write(b": ping\n\n")
                else:
                    previo = actual
                    self.wfile.write(b"data: " + actual + b"\n\n")
                self.wfile.flush()
        except (BrokenPipeError, ConnectionResetError):
            pass


if __name__ == "__main__":
    threading.Thread(target=productor, daemon=True).start()
    srv = ThreadingHTTPServer(("127.0.0.1", PUERTO), Manejador)
    print("http://127.0.0.1:%d" % PUERTO, flush=True)
    srv.serve_forever()
