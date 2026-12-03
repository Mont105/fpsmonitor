# fpsmonitor

fpsmonitor liguero para linux

Overlay de FPS y sensores que se dibuja dentro del propio juego, en Vulkan y en OpenGL. Hace en Linux lo que MSI Afterburner con RTSS hace en Windows: un panel pequeño en la esquina con los FPS, los 1% y 0,1% low, el tiempo del último fotograma y un gráfico de los últimos 280. Debajo van el uso, la temperatura y la frecuencia de CPU y GPU, el consumo de la GPU, la VRAM y la RAM.

![panel de fpsmonitor sobre un juego](docs/panel.png)

## Cómo funciona

Una capa de Vulkan y un gancho de OpenGL cuentan cada presentación de fotograma y dibujan el panel justo antes de enviarla a pantalla. Los sensores los lee `datos.py` cada medio segundo desde `/sys` y `/proc`, y la capa se los pide por un socket de Unix abstracto, sin bloquear nunca al juego: la consulta se envía en un fotograma y la respuesta se recoge en uno posterior. Por el mismo canal la capa le entrega a `datos.py` los FPS medidos, que es lo que leen la interfaz web y `monitor.py`.

Como el canal no usa archivos, funciona igual dentro de Flatpak (Heroic, por ejemplo) y de los contenedores de pressure-vessel, que tienen un `/dev/shm` privado. Nada se escribe a disco mientras juegas.

El monitor ocupa unos 22 MB, de los cuales unos 6 viven dentro del juego y unos 16 en el proceso de `datos.py`.

## Requisitos

- Linux x86-64 con glibc. Las librerías solo usan símbolos de hasta la versión 2.4.
- `gcc` y las cabeceras de Vulkan (`libvulkan-dev` en Debian y Ubuntu, `vulkan-headers` en Arch).
- Python 3 con `psutil`.
- Para temperaturas y consumo hace falta una GPU AMD (hwmon `amdgpu`) y una CPU AMD (`k10temp`). Con otro hardware esos campos salen como `--` y los FPS funcionan igual.
- OpenGL 3.3 o superior, u OpenGL ES 3.0 o superior. En contextos más viejos el juego corre normal y el panel no se dibuja.

## Instalación

```
git clone https://github.com/Mont105/fpsmonitor
cd fpsmonitor
./instalar.sh
```

`instalar.sh` compila las dos librerías, registra la capa de Vulkan en `~/.local/share/vulkan/implicit_layer.d` y enlaza los lanzadores en `~/.local/bin`.

## Uso

En Steam, en las opciones de lanzamiento del juego:

```
mont-fps %command%
```

Desde una terminal:

```
mont-fps ./mi-juego
```

El lanzador activa la capa de Vulkan con `MONT_FPS=1`, precarga el gancho de OpenGL y arranca `datos.py` si no está corriendo.

## Ocultar el panel

`mont-fps-ocultar` lo oculta y lo vuelve a mostrar. Como cualquier comando, se puede asignar a una tecla en tu compositor. Un ejemplo para Hyprland:

```
hl.bind("SUPER + F10", hl.dsp.exec_cmd("mont-fps-ocultar"))
```

y otro para sway:

```
bindsym $mod+F10 exec mont-fps-ocultar
```

En GNOME o KDE basta con crear un atajo personalizado que ejecute el mismo comando. El cambio tarda hasta 250 ms en notarse.

## Interfaz web opcional

`servidor.py` publica los mismos datos en `http://127.0.0.1:8765` y `gui/` es un panel en React y TypeScript con gráficos por métrica. Es una ventana normal, no se superpone a un juego a pantalla completa.

```
cd gui && npm install && npm run build && cd ..
mont-fps-gui
```

`mont-fps-gui` abre la interfaz con Chromium en modo aplicación. Puedes cambiar el navegador con la variable `NAVEGADOR`.

`monitor.py` incluye además un overlay de escritorio con PyQt6 (`python3 monitor.py`) y un modo de texto (`python3 monitor.py --texto`).

## Compatibilidad

Las pruebas corren en máquinas virtuales QEMU con KVM, con render por software (Mesa llvmpipe y lavapipe) sobre Xvfb. Cada distro se probó con las librerías compiladas dentro de ella y con las compiladas en Arch, y las dos cargaron. El canal con `datos.py` se probó además dentro de un contenedor `bwrap` con `/dev/shm` privado: los sensores aparecieron en el panel y ocultarlo desde fuera funcionó.

| Distro | glibc | Mesa | OpenGL compat | OpenGL core | Vulkan |
|---|---|---|---|---|---|
| Debian 12 | 2.36 | 22.3.6 | sí | sí | sí |
| Ubuntu 24.04 | 2.39 | 25.2.8 | sí | sí | sí |
| Ubuntu 20.04 | 2.31 | 21.2.6 | no, el contexto es 3.1 | sí | sí |

En Arch (glibc 2.44, RX 570) funciona con vkcube y con WorldBox, un juego de Unity que usa OpenGL.

Sin probar: EGL y OpenGL ES, juegos de 32 bits (necesitarían compilar las librerías para i386), musl y Wayland nativo. Algunos anticheats bloquean `LD_PRELOAD`, así que en juegos en línea con anticheat puede no cargar.

## Licencia

MIT, ver [LICENSE](LICENSE). La tipografía del panel es Terminus, bajo SIL Open Font License 1.1, extraída de la fuente de consola `Lat2-Terminus16` y guardada en `src/fuente.h`.
