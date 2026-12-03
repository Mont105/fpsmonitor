#!/bin/bash
set -e
cd "$(dirname "$0")"
gcc -O2 -fPIC -shared -nostdlib -ffreestanding -fno-builtin -fno-stack-protector -fno-tree-loop-distribute-patterns -fvisibility=hidden -Wall -Wextra -o libmontfps.so src/capa.c
gcc -O2 -fPIC -shared -Wall -Wextra -Wno-unused-function -o libmontfps_gl.so src/gl_hook.c -ldl
if pkg-config --exists gtk4; then
  gcc -O2 -Wall -Wextra -o mont-fps-panel src/gui.c $(pkg-config --cflags --libs gtk4) -lm
else
  echo "GTK 4 no está instalado: se omite mont-fps-panel (el panel dentro del juego funciona igual)"
fi
