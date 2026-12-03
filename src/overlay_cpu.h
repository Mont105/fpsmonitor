#pragma once

#include "fuente.h"

#define ANILLO 65536
#define RUTA_OCULTO "/dev/shm/mont-fps-oculto"

#define OW 288
#define OH 120
#define OBYTES (OW * OH)
#define GW 280
#define GH 44
#define REFRESCO_NS 250000000ULL
#define ESPERA_NS 1000000000ULL

#define C_BLANCO 2
#define C_VERDE 3
#define C_NARANJA 4
#define C_ROJO 5
#define C_GRIS 6
#define C_CIAN 7

typedef struct {
    unsigned int magia;
    unsigned int version;
    unsigned long long ts;
    float v[11];
    unsigned int oculto;
} sensores_t;

typedef struct {
    unsigned int magia;
    unsigned int pid;
    unsigned int vivo;
    float fps;
    float low1;
    float low01;
    float ms;
    char comm[16];
} stats_t;

static struct {
    unsigned long long cuenta;
    unsigned long long ts[ANILLO];
} rg;
static char comm_proc[16];
static int comm_leido;
static unsigned int st_vivo, st_tiene_low;
static float st_fps, st_low1, st_low01, st_ms;
static unsigned char ov[OBYTES] __attribute__((aligned(16)));
static unsigned int ov_version = 1;
static unsigned long long ov_ultimo;
static float graf[GW];
static int graf_n;
static int oculto;

static long sc(long n, long a, long b, long c, long d, long e, long f)
{
    long r;
    register long r10 __asm__("r10") = d;
    register long r8 __asm__("r8") = e;
    register long r9 __asm__("r9") = f;
    __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8), "r"(r9) : "rcx", "r11", "memory");
    return r;
}

static unsigned long long ahora(void)
{
    long ts[2];
    sc(228, 1, (long)ts, 0, 0, 0, 0);
    return (unsigned long long)ts[0] * 1000000000ULL + (unsigned long long)ts[1];
}

static long pend_fd = -1;
static int pend_got;
static unsigned long long pend_t, ult_t;
static sensores_t buf_s, ult_s;

static void iniciar_consulta(void)
{
    long fd = sc(41, 1, 0x80801, 0, 0, 0, 0);
    if (fd < 0) return;
    unsigned char dir[16];
    for (int i = 0; i < 16; i++) dir[i] = 0;
    dir[0] = 1;
    const char *nombre = "mont-fps-sis";
    for (int i = 0; nombre[i]; i++) dir[3 + i] = (unsigned char)nombre[i];
    if (sc(42, fd, (long)dir, 15, 0, 0, 0) < 0) {
        sc(3, fd, 0, 0, 0, 0, 0);
        return;
    }
    stats_t st;
    st.magia = 0x3150464du;
    st.pid = (unsigned int)sc(39, 0, 0, 0, 0, 0, 0);
    st.vivo = st_vivo;
    st.fps = st_fps;
    st.low1 = st_tiene_low ? st_low1 : -1.0f;
    st.low01 = st_tiene_low ? st_low01 : -1.0f;
    st.ms = st_ms;
    for (int i = 0; i < 16; i++) st.comm[i] = comm_proc[i];
    sc(1, fd, (long)&st, sizeof st, 0, 0, 0);
    pend_fd = fd;
    pend_got = 0;
    pend_t = ahora();
}

static int consultar_daemon(sensores_t *out)
{
    unsigned long long t = ahora();
    if (pend_fd >= 0) {
        while (pend_got < (int)sizeof buf_s) {
            long n = sc(45, pend_fd, (long)((char *)&buf_s + pend_got), (long)sizeof buf_s - pend_got, 0x40, 0, 0);
            if (n > 0) { pend_got += (int)n; continue; }
            if (n != -11) pend_got = -1;
            break;
        }
        if (pend_got >= (int)sizeof buf_s || pend_got < 0 || t - pend_t > 200000000ULL) {
            if (pend_got >= (int)sizeof buf_s && buf_s.magia == 0x31534D46u) {
                ult_s = buf_s;
                ult_t = t;
            }
            sc(3, pend_fd, 0, 0, 0, 0, 0);
            pend_fd = -1;
        }
    }
    if (pend_fd < 0) iniciar_consulta();
    *out = ult_s;
    return ult_t && t - ult_t < 3000000000ULL;
}

static void pixel_texto(int x, int y, const char *t, unsigned char col)
{
    for (; *t; t++, x += 8) {
        unsigned char c = (unsigned char)*t;
        if (c < 32 || c > 126) c = '?';
        const unsigned char *g = FUENTE[c - 32];
        for (int r = 0; r < 16; r++) {
            if (y + r < 0 || y + r >= OH) continue;
            for (int b = 0; b < 8; b++) {
                if (!(g[r] & (0x80 >> b))) continue;
                if (x + b < 0 || x + b >= OW) continue;
                ov[(y + r) * OW + x + b] = col;
            }
        }
    }
}

static int fmt_ent(char *o, int v, int ancho)
{
    char t[16];
    int n = 0, neg = v < 0;
    unsigned int u = neg ? (unsigned int)(-v) : (unsigned int)v;
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (neg) t[n++] = '-';
    int pad = ancho > n ? ancho - n : 0;
    int k = 0;
    while (pad--) o[k++] = ' ';
    while (n) o[k++] = t[--n];
    o[k] = 0;
    return k;
}

static int fmt_dec(char *o, float v, int ancho)
{
    int d = (int)(v * 10.0f + 0.5f);
    char t[16];
    int n = 0;
    t[n++] = (char)('0' + d % 10);
    t[n++] = '.';
    d /= 10;
    do { t[n++] = (char)('0' + d % 10); d /= 10; } while (d);
    int pad = ancho > n ? ancho - n : 0;
    int k = 0;
    while (pad--) o[k++] = ' ';
    while (n) o[k++] = t[--n];
    o[k] = 0;
    return k;
}

static unsigned char col_temp(float v, float aviso, float peligro)
{
    return v >= peligro ? C_ROJO : v >= aviso ? C_NARANJA : C_VERDE;
}

static void celda(int *x, int y, const char *s, unsigned char col)
{
    pixel_texto(*x, y, s, col);
    int n = 0;
    while (s[n]) n++;
    *x += 8 * n;
}

static void celda_ent(int *x, int y, int v, int ancho, unsigned char col)
{
    char b[16];
    fmt_ent(b, v, ancho);
    celda(x, y, b, col);
}

static void celda_dec(int *x, int y, float v, int ancho, unsigned char col)
{
    char b[16];
    fmt_dec(b, v, ancho);
    celda(x, y, b, col);
}

static void calcular_stats(unsigned long long t)
{
    static unsigned int hist[1001];
    float fps = 0, low1 = 0, low01 = 0, ms = 0;
    int vivo = 0, tiene_low = 0;
    unsigned long long cuenta = rg.cuenta;
    if (cuenta >= 2) {
        unsigned long long n = cuenta < ANILLO ? cuenta : ANILLO;
        unsigned long long ult = rg.ts[(cuenta - 1) % ANILLO];
        vivo = t - ult < 2000000000ULL;
        for (int i = 0; i <= 1000; i++) hist[i] = 0;
        unsigned int tot = 0;
        unsigned long long ult1 = 0;
        int k1 = 0;
        unsigned long long primero1 = 0;
        graf_n = 0;
        float tmp[GW];
        for (unsigned long long i = 0; i + 1 < n; i++) {
            unsigned long long a = rg.ts[(cuenta - 1 - i) % ANILLO];
            unsigned long long b = rg.ts[(cuenta - 2 - i) % ANILLO];
            if (t - a > 30000000000ULL) break;
            if (a < b) break;
            float dt = (float)(a - b) / 1e6f;
            if (i == 0) ms = dt;
            if (graf_n < GW) tmp[graf_n++] = dt;
            int bin = (int)(dt * 10.0f);
            if (bin > 1000) bin = 1000;
            hist[bin]++;
            tot++;
            if (t - a <= 1000000000ULL) {
                if (!k1) ult1 = a;
                k1++;
                primero1 = b;
            }
        }
        for (int i = 0; i < graf_n; i++) graf[i] = tmp[graf_n - 1 - i];
        if (k1 >= 1 && ult1 > primero1) fps = (float)k1 / ((float)(ult1 - primero1) / 1e9f);
        if (tot >= 20) {
            unsigned int k = (tot + 99) / 100, k2 = (tot + 999) / 1000;
            for (int pasada = 0; pasada < 2; pasada++) {
                unsigned int kk = pasada ? k2 : k, resta = kk;
                double suma = 0;
                for (int bin = 1000; bin >= 0 && resta; bin--) {
                    unsigned int tom = hist[bin] < resta ? hist[bin] : resta;
                    suma += (double)tom * ((double)bin * 0.1 + 0.05);
                    resta -= tom;
                }
                float media = (float)(suma / (double)kk);
                if (media > 0) {
                    if (pasada) low01 = 1000.0f / media; else low1 = 1000.0f / media;
                }
            }
            tiene_low = 1;
        }
    }
    st_vivo = (unsigned int)vivo;
    st_tiene_low = (unsigned int)tiene_low;
    st_fps = fps;
    st_low1 = low1;
    st_low01 = low01;
    st_ms = ms;
}

static void pintar(const sensores_t *sp, int hay, unsigned long long t)
{
    sensores_t s = *sp;
    float fps = st_fps, low1 = st_low1, low01 = st_low01, ms = st_ms;
    int vivo = (int)st_vivo, tiene_low = (int)st_tiene_low;

    for (int i = 0; i < OBYTES; i++) ov[i] = 1;

    int x = 4, y = 4;
    celda(&x, y, "FPS ", C_GRIS);
    if (vivo) {
        celda_ent(&x, y, (int)(fps + 0.5f), 4, fps < 30 ? C_ROJO : fps < 55 ? C_NARANJA : C_VERDE);
        celda(&x, y, " 1% ", C_GRIS);
        if (tiene_low) celda_ent(&x, y, (int)(low1 + 0.5f), 3, C_BLANCO); else celda(&x, y, " --", C_BLANCO);
        celda(&x, y, " .1% ", C_GRIS);
        if (tiene_low) celda_ent(&x, y, (int)(low01 + 0.5f), 3, C_BLANCO); else celda(&x, y, " --", C_BLANCO);
        celda(&x, y, " ", C_GRIS);
        celda_dec(&x, y, ms, 5, C_BLANCO);
        celda(&x, y, "ms", C_GRIS);
    } else {
        celda(&x, y, "  --", C_GRIS);
    }

    y += 16;
    x = 4;
    celda(&x, y, "CPU ", C_GRIS);
    if (hay && s.v[0] >= 0) celda_ent(&x, y, (int)(s.v[0] + 0.5f), 3, C_BLANCO); else celda(&x, y, " --", C_BLANCO);
    celda(&x, y, "%  ", C_GRIS);
    if (hay && s.v[1] >= 0) {
        celda_ent(&x, y, (int)(s.v[1] + 0.5f), 3, col_temp(s.v[1], 70, 85));
        celda(&x, y, "C  ", C_GRIS);
    } else celda(&x, y, " --C  ", C_GRIS);
    if (hay && s.v[2] >= 0) celda_ent(&x, y, (int)(s.v[2] + 0.5f), 4, C_BLANCO); else celda(&x, y, "  --", C_BLANCO);
    celda(&x, y, "MHz", C_GRIS);

    y += 16;
    x = 4;
    celda(&x, y, "GPU ", C_GRIS);
    if (hay && s.v[3] >= 0) celda_ent(&x, y, (int)(s.v[3] + 0.5f), 3, C_BLANCO); else celda(&x, y, " --", C_BLANCO);
    celda(&x, y, "%  ", C_GRIS);
    if (hay && s.v[4] >= 0) {
        celda_ent(&x, y, (int)(s.v[4] + 0.5f), 3, col_temp(s.v[4], 75, 90));
        celda(&x, y, "C  ", C_GRIS);
    } else celda(&x, y, " --C  ", C_GRIS);
    if (hay && s.v[5] >= 0) celda_ent(&x, y, (int)(s.v[5] + 0.5f), 4, C_BLANCO); else celda(&x, y, "  --", C_BLANCO);
    celda(&x, y, "MHz  ", C_GRIS);
    if (hay && s.v[6] >= 0) celda_ent(&x, y, (int)(s.v[6] + 0.5f), 3, C_BLANCO); else celda(&x, y, " --", C_BLANCO);
    celda(&x, y, "W", C_GRIS);

    y += 16;
    x = 4;
    celda(&x, y, "VRAM ", C_GRIS);
    if (hay && s.v[7] >= 0) celda_dec(&x, y, s.v[7], 3, C_BLANCO); else celda(&x, y, " --", C_BLANCO);
    celda(&x, y, "/", C_GRIS);
    if (hay && s.v[8] >= 0) celda_dec(&x, y, s.v[8], 3, C_BLANCO); else celda(&x, y, " --", C_BLANCO);
    celda(&x, y, "G  RAM ", C_GRIS);
    if (hay && s.v[9] >= 0) celda_dec(&x, y, s.v[9], 4, C_BLANCO); else celda(&x, y, "  --", C_BLANCO);
    celda(&x, y, "/", C_GRIS);
    if (hay && s.v[10] >= 0) celda_dec(&x, y, s.v[10], 4, C_BLANCO); else celda(&x, y, "  --", C_BLANCO);
    celda(&x, y, "G", C_GRIS);

    int base = OH - 4;
    int ref60 = base - (int)(GH * 16.7f / 40.0f);
    for (int px = 4; px < OW - 4; px += 3) ov[ref60 * OW + px] = C_GRIS;
    int off = GW - graf_n;
    for (int i = 0; i < graf_n; i++) {
        float dt = graf[i];
        int h = (int)(dt * GH / 40.0f + 0.5f);
        if (h > GH) h = GH;
        if (h < 1) h = 1;
        unsigned char c = dt <= 18.0f ? C_VERDE : dt <= 34.0f ? C_NARANJA : C_ROJO;
        for (int r = 0; r < h; r++) ov[(base - r) * OW + 4 + off + i] = c;
    }

    ov_version++;
    ov_ultimo = t;
}


static void marcar_frame(void)
{
    if (!comm_leido) {
        comm_leido = 1;
        long cf = sc(2, (long)"/proc/self/comm", 0, 0, 0, 0, 0);
        if (cf >= 0) {
            sc(0, cf, (long)comm_proc, 15, 0, 0, 0);
            sc(3, cf, 0, 0, 0, 0, 0);
        }
    }
    unsigned long long c = rg.cuenta;
    rg.ts[c % ANILLO] = ahora();
    rg.cuenta = c + 1;
}

static void refrescar(void)
{
    unsigned long long t = ahora();
    if (t - ov_ultimo <= REFRESCO_NS) return;
    ov_ultimo = t;
    calcular_stats(t);
    sensores_t s;
    int hay = consultar_daemon(&s);
    oculto = sc(21, (long)RUTA_OCULTO, 0, 0, 0, 0, 0) == 0 || (hay && s.oculto);
    if (!oculto) pintar(&s, hay, t);
}
