# fpsmonitor

fpsmonitor liguero para linux

Overlay de FPS y sensores que se dibuja dentro del propio juego, en Vulkan y en OpenGL. Hace en Linux lo que MSI Afterburner con RTSS hace en Windows: un panel pequeño en la esquina con los FPS, los 1% y 0,1% low, el tiempo del último fotograma y un gráfico de los últimos 280. Debajo van el uso, la temperatura y la frecuencia de CPU y GPU, el consumo de la GPU, la VRAM y la RAM.

![panel de fpsmonitor sobre un juego](docs/panel.png)

## Cómo funciona

La capa de Vulkan se carga siempre, en cualquier juego, y no necesita variable de entorno. Mientras `datos.py` no corre, no dibuja nada. Cuando lo enciendes, el panel aparece en los juegos que ya estaban abiertos, sin reiniciarlos.

Cada 250 ms la capa le pide los sensores a `datos.py` por un socket de Unix abstracto, sin bloquear el juego: la consulta sale en un fotograma y la respuesta se recoge en uno posterior. En la misma conexión le entrega los FPS medidos. `datos.py` decide si el proceso es un juego (por la variable `MONT_FPS=1`, por sus procesos padre, como Steam, Heroic, Wine o Proton, o por la lista `~/.config/mont-fps/juegos.txt`). Si no lo es, le responde que no dibuje, así que el navegador o el escritorio no muestran el panel.

El canal no usa archivos, por lo que funciona dentro de Flatpak y de pressure-vessel, que tienen un `/dev/shm` privado.

El gancho de OpenGL sí necesita `LD_PRELOAD` (lo pone `mont-fps`), así que un juego de OpenGL abierto sin él no se puede enganchar después. Tampoco una capa de Vulkan se puede agregar a un juego que ya creó su instancia: ese caso exige reiniciar el juego una vez con la capa instalada.

El panel dentro del juego ocupa unos 6 MB. `datos.py` usa unos 17 MB.

## Requisitos

- Linux x86-64 con glibc. Las librerías solo usan símbolos de hasta la versión 2.4.
- `gcc` y las cabeceras de Vulkan (`libvulkan-dev` en Debian y Ubuntu, `vulkan-headers` en Arch).
- Python 3 con `psutil`.
- Opcional, para la ventana: GTK 4 con sus cabeceras (`libgtk-4-dev` en Debian y Ubuntu, `gtk4` en Arch).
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

Con la capa instalada no hace falta lanzador. Para OpenGL, en Steam, en las opciones de lanzamiento del juego:

```
mont-fps %command%
```

Desde una terminal:

```
mont-fps ./mi-juego
```

El lanzador marca el proceso como juego con `MONT_FPS=1`, precarga el gancho de OpenGL y arranca `datos.py` si no está corriendo.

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

## Ventana de monitoreo

`mont-fps-gui` abre una ventana nativa en GTK 4 con gráficos de FPS, CPU, GPU, VRAM y RAM, y arranca `datos.py` si hace falta. Dibuja con cairo, consulta una vez por segundo y se pausa al minimizar. Usa unos 65 MB, frente a los cientos de un navegador.

`monitor.py` incluye además un overlay de escritorio con PyQt6 (`python3 monitor.py`) y un modo de texto (`python3 monitor.py --texto`).

## Compatibilidad

Las pruebas corren en máquinas virtuales QEMU con KVM, con render por software (Mesa llvmpipe y lavapipe) sobre Xvfb. Cada distro se probó con las librerías compiladas dentro de ella y con las compiladas en Arch, y las dos cargaron. El canal con `datos.py` se probó además dentro de un contenedor `bwrap` con `/dev/shm` privado: los sensores aparecieron en el panel y ocultarlo desde fuera funcionó.

| Distro | glibc | Mesa | OpenGL compat | OpenGL core | Vulkan |
|---|---|---|---|---|---|
| Debian 12 | 2.36 | 22.3.6 | sí | sí | sí |
| Ubuntu 24.04 | 2.39 | 25.2.8 | sí | sí | sí |
| Ubuntu 20.04 | 2.31 | 21.2.6 | no, el contexto es 3.1 | sí | sí |

En Arch (glibc 2.44, RX 570) funciona con vkcube, con WorldBox (Unity, OpenGL) y con GTA V en Heroic, dentro de Flatpak, con Proton, DXVK y Vulkan:

![GTA V con fpsmonitor, de noche sobre la ciudad](docs/gta5-1.png)
![GTA V con fpsmonitor, en la calle](docs/gta5-2.png)

Sin probar: EGL y OpenGL ES, juegos de 32 bits (necesitarían compilar las librerías para i386), musl y Wayland nativo. Algunos anticheats bloquean `LD_PRELOAD`, así que en juegos en línea con anticheat puede no cargar.

## Licencia

MIT, ver [LICENSE](LICENSE). La tipografía del panel es Terminus, bajo SIL Open Font License 1.1, extraída de la fuente de consola `Lat2-Terminus16` y guardada en `src/fuente.h`.
