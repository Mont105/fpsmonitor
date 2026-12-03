#include <gtk/gtk.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define N 120
#define RUTA_FPS "/dev/shm/mont-fps-fps.bin"

typedef struct __attribute__((packed)) {
    uint32_t magia, version;
    uint64_t ts;
    float v[11];
    uint32_t oculto;
} sis_t;

typedef struct __attribute__((packed)) {
    uint32_t magia, pid, vivo;
    float fps, low1, low01, ms;
    char comm[16];
    uint64_t ts;
} fps_t;

enum { H_FPS, H_CPU, H_GPU, H_VRAM, H_RAM, H_N };

static float hist[H_N][N];
static int hist_n;
static sis_t sis;
static int hay_sis;
static fps_t fp;
static int hay_fps;
static GtkWidget *area, *ventana;

static int consultar(sis_t *out)
{
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return 0;
    struct timeval tv = { 0, 150000 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    const char *nombre = "mont-fps-sis";
    memcpy(a.sun_path + 1, nombre, strlen(nombre));
    socklen_t len = offsetof(struct sockaddr_un, sun_path) + 1 + strlen(nombre);
    int ok = 0;
    if (connect(fd, (struct sockaddr *)&a, len) == 0) {
        char vacio[44] = { 0 };
        if (write(fd, vacio, sizeof vacio) == (ssize_t)sizeof vacio) {
            size_t got = 0;
            while (got < sizeof *out) {
                ssize_t n = read(fd, (char *)out + got, sizeof *out - got);
                if (n <= 0) break;
                got += (size_t)n;
            }
            ok = got == sizeof *out && out->magia == 0x31534D46u;
        }
    }
    close(fd);
    return ok;
}

static int leer_fps(fps_t *out)
{
    memset(out, 0, sizeof *out);
    FILE *f = fopen(RUTA_FPS, "rb");
    if (!f) return 0;
    size_t n = fread(out, 1, sizeof *out, f);
    fclose(f);
    if (n != sizeof *out || out->magia != 0x3150464du) return 0;
    for (int i = 0; i < 16; i++) if ((unsigned char)out->comm[i] < 32) out->comm[i] = 0;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    uint64_t ahora = (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
    return out->vivo && ahora - out->ts < 2500000000ull;
}

static void empujar(int i, float v)
{
    memmove(hist[i], hist[i] + 1, (N - 1) * sizeof(float));
    hist[i][N - 1] = v;
}

static gboolean tic(gpointer u)
{
    (void)u;
    if (!gtk_widget_get_mapped(ventana)) return G_SOURCE_CONTINUE;
    hay_sis = consultar(&sis);
    hay_fps = leer_fps(&fp);
    float pct_vram = hay_sis && sis.v[8] > 0 && sis.v[7] >= 0 ? sis.v[7] / sis.v[8] * 100.f : 0;
    float pct_ram = hay_sis && sis.v[10] > 0 && sis.v[9] >= 0 ? sis.v[9] / sis.v[10] * 100.f : 0;
    empujar(H_FPS, hay_fps ? fp.fps : 0);
    empujar(H_CPU, hay_sis && sis.v[0] >= 0 ? sis.v[0] : 0);
    empujar(H_GPU, hay_sis && sis.v[3] >= 0 ? sis.v[3] : 0);
    empujar(H_VRAM, pct_vram);
    empujar(H_RAM, pct_ram);
    if (hist_n < N) hist_n++;
    gtk_widget_queue_draw(area);
    return G_SOURCE_CONTINUE;
}

static void color(cairo_t *cr, double r, double g, double b, double a)
{
    cairo_set_source_rgba(cr, r, g, b, a);
}

static void texto(cairo_t *cr, double x, double y, double tam, int negrita, const char *s)
{
    cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL, negrita ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, tam);
    cairo_move_to(cr, x, y);
    cairo_show_text(cr, s);
}

static void nivel(cairo_t *cr, double v, double aviso, double peligro)
{
    if (v >= peligro) color(cr, 1, 0.36, 0.36, 1);
    else if (v >= aviso) color(cr, 1, 0.65, 0.25, 1);
    else color(cr, 0.45, 0.9, 0.55, 1);
}

static void tarjeta(cairo_t *cr, double x, double y, double w, double h, const char *titulo, const char *valor,
                    const char *detalle, int serie, double maximo, double aviso, double peligro, double actual)
{
    color(cr, 0.09, 0.12, 0.18, 1);
    cairo_rectangle(cr, x, y, w, h);
    cairo_fill(cr);
    color(cr, 0.49, 0.54, 0.64, 1);
    texto(cr, x + 14, y + 24, 13, 0, titulo);
    nivel(cr, actual, aviso, peligro);
    texto(cr, x + 14, y + 58, 28, 1, valor);
    color(cr, 0.49, 0.54, 0.64, 1);
    texto(cr, x + 14, y + 80, 12, 0, detalle);

    double gx = x + 14, gy = y + 92, gw = w - 28, gh = h - 106;
    if (gh < 20) return;
    double m = maximo;
    if (m <= 0) {
        m = 10;
        for (int i = 0; i < N; i++) if (hist[serie][i] > m) m = hist[serie][i];
        m *= 1.15;
    }
    color(cr, 1, 1, 1, 0.07);
    cairo_set_line_width(cr, 1);
    cairo_rectangle(cr, gx + 0.5, gy + 0.5, gw - 1, gh - 1);
    cairo_stroke(cr);
    int desde = N - hist_n;
    if (hist_n < 2) return;
    nivel(cr, actual, aviso, peligro);
    cairo_set_line_width(cr, 1.6);
    for (int i = desde; i < N; i++) {
        double px = gx + gw * (double)i / (N - 1);
        double v = hist[serie][i] / m;
        if (v > 1) v = 1;
        double py = gy + gh - v * gh;
        if (i == desde) cairo_move_to(cr, px, py); else cairo_line_to(cr, px, py);
    }
    cairo_stroke_preserve(cr);
    cairo_line_to(cr, gx + gw, gy + gh);
    cairo_line_to(cr, gx + gw * (double)desde / (N - 1), gy + gh);
    cairo_close_path(cr);
    nivel(cr, actual, aviso, peligro);
    cairo_pattern_t *p = cairo_pattern_create_linear(0, gy, 0, gy + gh);
    cairo_pattern_add_color_stop_rgba(p, 0, 0.45, 0.8, 0.6, 0.25);
    cairo_pattern_add_color_stop_rgba(p, 1, 0.45, 0.8, 0.6, 0.0);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
}

static void dibujar(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer u)
{
    (void)a; (void)u;
    color(cr, 0.055, 0.075, 0.115, 1);
    cairo_paint(cr);

    char cab[160];
    if (!hay_sis) snprintf(cab, sizeof cab, "Monitor apagado: datos.py no responde");
    else if (hay_fps) snprintf(cab, sizeof cab, "Juego: %.15s", fp.comm);
    else snprintf(cab, sizeof cab, "Sin juego midiéndose");
    color(cr, hay_sis ? 0.84 : 1, hay_sis ? 0.87 : 0.65, hay_sis ? 0.91 : 0.25, 1);
    texto(cr, 18, 28, 15, 1, cab);

    double mx = 14, top = 44, sep = 12;
    double cw = (w - 2 * mx - 2 * sep) / 3.0, ch = (h - top - mx - sep) / 2.0;
    char val[48], det[96];

    if (hay_fps) {
        snprintf(val, sizeof val, "%.0f FPS", fp.fps);
        char l1[16], l2[16];
        snprintf(l1, sizeof l1, fp.low1 >= 0 ? "%.0f" : "--", fp.low1);
        snprintf(l2, sizeof l2, fp.low01 >= 0 ? "%.0f" : "--", fp.low01);
        snprintf(det, sizeof det, "1%% %s  .1%% %s  %.1f ms", l1, l2, fp.ms);
    } else {
        snprintf(val, sizeof val, "--");
        snprintf(det, sizeof det, "sin datos");
    }
    tarjeta(cr, mx, top, cw, ch, "FPS", val, det, H_FPS, 0, 1e9, 1e9, 0);

    snprintf(val, sizeof val, hay_sis && sis.v[0] >= 0 ? "%.0f %%" : "--", sis.v[0]);
    char tmp[24];
    snprintf(tmp, sizeof tmp, hay_sis && sis.v[1] >= 0 ? "%.0f °C" : "-- °C", sis.v[1]);
    snprintf(det, sizeof det, "%s   %.0f MHz", tmp, hay_sis && sis.v[2] >= 0 ? sis.v[2] : 0);
    tarjeta(cr, mx + (cw + sep), top, cw, ch, "CPU", val, det, H_CPU, 100, 75, 90, hay_sis ? sis.v[0] : 0);

    snprintf(val, sizeof val, hay_sis && sis.v[3] >= 0 ? "%.0f %%" : "--", sis.v[3]);
    snprintf(det, sizeof det, "%.0f °C   %.0f MHz   %.0f W", hay_sis && sis.v[4] >= 0 ? sis.v[4] : 0,
             hay_sis && sis.v[5] >= 0 ? sis.v[5] : 0, hay_sis && sis.v[6] >= 0 ? sis.v[6] : 0);
    tarjeta(cr, mx + 2 * (cw + sep), top, cw, ch, "GPU", val, det, H_GPU, 100, 80, 95, hay_sis ? sis.v[3] : 0);

    double pv = hay_sis && sis.v[8] > 0 && sis.v[7] >= 0 ? sis.v[7] / sis.v[8] * 100 : 0;
    snprintf(val, sizeof val, hay_sis && sis.v[7] >= 0 ? "%.1f GB" : "--", sis.v[7]);
    snprintf(det, sizeof det, "de %.1f GB (%.0f %%)", hay_sis && sis.v[8] >= 0 ? sis.v[8] : 0, pv);
    tarjeta(cr, mx, top + ch + sep, cw, ch, "VRAM", val, det, H_VRAM, 100, 80, 95, pv);

    double pr = hay_sis && sis.v[10] > 0 && sis.v[9] >= 0 ? sis.v[9] / sis.v[10] * 100 : 0;
    snprintf(val, sizeof val, hay_sis && sis.v[9] >= 0 ? "%.1f GB" : "--", sis.v[9]);
    snprintf(det, sizeof det, "de %.1f GB (%.0f %%)", hay_sis && sis.v[10] >= 0 ? sis.v[10] : 0, pr);
    tarjeta(cr, mx + (cw + sep), top + ch + sep, cw, ch, "RAM", val, det, H_RAM, 100, 80, 92, pr);

    double x = mx + 2 * (cw + sep), y = top + ch + sep;
    color(cr, 0.09, 0.12, 0.18, 1);
    cairo_rectangle(cr, x, y, cw, ch);
    cairo_fill(cr);
    color(cr, 0.49, 0.54, 0.64, 1);
    texto(cr, x + 14, y + 24, 13, 0, "Estado");
    color(cr, 0.84, 0.87, 0.91, 1);
    texto(cr, x + 14, y + 52, 13, 0, hay_sis ? "Monitor encendido" : "Monitor apagado");
    texto(cr, x + 14, y + 74, 13, 0, hay_fps ? "Midiendo un juego" : "Esperando un juego");
    color(cr, 0.49, 0.54, 0.64, 1);
    texto(cr, x + 14, y + 104, 11, 0, "Se actualiza cada segundo");
    texto(cr, x + 14, y + 122, 11, 0, "y se pausa al minimizar.");
}

static void activar(GtkApplication *app, gpointer u)
{
    (void)u;
    ventana = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(ventana), "fpsmonitor");
    gtk_window_set_default_size(GTK_WINDOW(ventana), 900, 520);
    area = gtk_drawing_area_new();
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), dibujar, NULL, NULL);
    gtk_window_set_child(GTK_WINDOW(ventana), area);
    gtk_window_present(GTK_WINDOW(ventana));
    g_timeout_add(1000, tic, NULL);
    tic(NULL);
}

int main(int argc, char **argv)
{
    setenv("GSK_RENDERER", "cairo", 0);
    GtkApplication *app = gtk_application_new("cl.mont.fpsmonitor", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activar), NULL);
    int r = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return r;
}
