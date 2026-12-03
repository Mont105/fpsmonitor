#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

#include "overlay_cpu.h"

__asm__(".symver dlvsym,dlvsym@GLIBC_2.2.5");

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_BLEND 0x0BE2
#define GL_DEPTH_TEST 0x0B71
#define GL_CULL_FACE 0x0B44
#define GL_SCISSOR_TEST 0x0C11
#define GL_STENCIL_TEST 0x0B90
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_VERTEX_ARRAY_BINDING 0x85B5
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_VIEWPORT 0x0BA2
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_BLEND_SRC_RGB 0x80C9
#define GL_BLEND_DST_RGB 0x80C8
#define GL_BLEND_SRC_ALPHA 0x80CB
#define GL_BLEND_DST_ALPHA 0x80CA
#define GL_BLEND_EQUATION_RGB 0x8009
#define GL_BLEND_EQUATION_ALPHA 0x883D
#define GL_COLOR_WRITEMASK 0x0C23
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_ONE 1
#define GL_ZERO 0
#define GL_FUNC_ADD 0x8006
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_UNPACK_SKIP_PIXELS 0x0CF4
#define GL_UNPACK_SKIP_ROWS 0x0CF3
#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#define GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_NEAREST 0x2600
#define GL_R8UI 0x8232
#define GL_RED_INTEGER 0x8D94
#define GL_UNSIGNED_BYTE 0x1401
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_TRIANGLE_STRIP 0x0005
#define GL_VERSION 0x1F02
#define GL_SAMPLER_BINDING 0x8919

#define EGL_WIDTH 0x3057
#define EGL_HEIGHT 0x3056
#define GLX_WIDTH 0x801D
#define GLX_HEIGHT 0x801E

#define MAX_CTX 8
#define EXPORTAR __attribute__((visibility("default")))

typedef unsigned int GLuint;
typedef int GLint;
typedef unsigned int GLenum;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef char GLchar;
typedef void *(*fn_proc_t)(const char *);

#define GLFN(X) \
    X(void, glGenTextures, (GLsizei, GLuint *)) \
    X(void, glDeleteTextures, (GLsizei, const GLuint *)) \
    X(void, glBindTexture, (GLenum, GLuint)) \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, glTexParameteri, (GLenum, GLenum, GLint)) \
    X(GLuint, glCreateShader, (GLenum)) \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, glCompileShader, (GLuint)) \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint *)) \
    X(void, glDeleteShader, (GLuint)) \
    X(GLuint, glCreateProgram, (void)) \
    X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glLinkProgram, (GLuint)) \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, glDeleteProgram, (GLuint)) \
    X(void, glUseProgram, (GLuint)) \
    X(void, glGenVertexArrays, (GLsizei, GLuint *)) \
    X(void, glDeleteVertexArrays, (GLsizei, const GLuint *)) \
    X(void, glBindVertexArray, (GLuint)) \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei)) \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar *)) \
    X(void, glUniform1i, (GLint, GLint)) \
    X(void, glUniform1f, (GLint, float)) \
    X(void, glUniform2f, (GLint, float, float)) \
    X(void, glUniform4f, (GLint, float, float, float, float)) \
    X(void, glEnable, (GLenum)) \
    X(void, glDisable, (GLenum)) \
    X(GLboolean, glIsEnabled, (GLenum)) \
    X(void, glBlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) \
    X(void, glBlendEquationSeparate, (GLenum, GLenum)) \
    X(void, glGetIntegerv, (GLenum, GLint *)) \
    X(void, glGetBooleanv, (GLenum, GLboolean *)) \
    X(const unsigned char *, glGetString, (GLenum)) \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glActiveTexture, (GLenum)) \
    X(void, glPixelStorei, (GLenum, GLint)) \
    X(void, glColorMask, (GLboolean, GLboolean, GLboolean, GLboolean)) \
    X(void, glBindFramebuffer, (GLenum, GLuint)) \
    X(void, glBindBuffer, (GLenum, GLuint)) \
    X(void, glBindSampler, (GLuint, GLuint))

#define DECL(r, n, a) r (*n) a;
typedef struct { GLFN(DECL) } gl_t;

typedef struct {
    void *ctx;
    int listo;
    int fallo;
    int es;
    GLuint prog, vao, tex;
    GLint u_fb, u_orig, u_esc, u_tex;
    unsigned int version;
} ctx_t;

typedef void *(*dlsym_t)(void *, const char *);
typedef void *(*dlopen_t)(const char *, int);

static dlsym_t real_dlsym_p;
static dlopen_t real_dlopen_p;
static void *h_gl, *h_egl;
static gl_t gl;
static int gl_cargado;
static ctx_t ctxs[MAX_CTX];

static void (*real_glXSwapBuffers)(void *, unsigned long);
static void *(*real_glXGetProcAddress)(const char *);
static void *(*real_glXGetProcAddressARB)(const char *);
static void *(*real_glXGetCurrentContext)(void);
static int (*real_glXQueryDrawable)(void *, unsigned long, int, unsigned int *);
static unsigned int (*real_eglSwapBuffers)(void *, void *);
static void *(*real_eglGetProcAddress)(const char *);
static void *(*real_eglGetCurrentContext)(void);
static unsigned int (*real_eglQuerySurface)(void *, void *, int, int *);

static const char *VS_330 =
    "#version 330 core\n"
    "uniform vec2 u_fb; uniform vec4 u_orig; uniform float u_esc;\n"
    "void main(){ vec2 c = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));\n"
    "vec2 px = u_orig.xy + c * u_orig.zw * u_esc;\n"
    "gl_Position = vec4(px.x / u_fb.x * 2.0 - 1.0, 1.0 - px.y / u_fb.y * 2.0, 0.0, 1.0); }\n";

static const char *FS_330 =
    "#version 330 core\n"
    "uniform vec2 u_fb; uniform vec4 u_orig; uniform float u_esc; uniform usampler2D u_tex;\n"
    "out vec4 o;\n"
    "const vec3 PAL[8] = vec3[8](vec3(0.92,0.92,0.92), vec3(0.55,0.91,0.63), vec3(1.0,0.72,0.42), vec3(1.0,0.33,0.33),\n"
    "vec3(0.53,0.53,0.58), vec3(0.55,0.80,0.98), vec3(0.80,0.65,1.0), vec3(1.0));\n"
    "void main(){ vec2 q = (vec2(gl_FragCoord.x, u_fb.y - gl_FragCoord.y) - u_orig.xy) / u_esc;\n"
    "ivec2 t = clamp(ivec2(q), ivec2(0), ivec2(u_orig.zw) - 1);\n"
    "uint v = texelFetch(u_tex, t, 0).r;\n"
    "if (v == 0u) discard;\n"
    "o = (v == 1u) ? vec4(0.03,0.03,0.05,0.62) : vec4(PAL[(v - 2u) & 7u], 1.0); }\n";

static const char *VS_ES =
    "#version 300 es\nprecision highp float;\n"
    "uniform vec2 u_fb; uniform vec4 u_orig; uniform float u_esc;\n"
    "void main(){ vec2 c = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));\n"
    "vec2 px = u_orig.xy + c * u_orig.zw * u_esc;\n"
    "gl_Position = vec4(px.x / u_fb.x * 2.0 - 1.0, 1.0 - px.y / u_fb.y * 2.0, 0.0, 1.0); }\n";

static const char *FS_ES =
    "#version 300 es\nprecision highp float; precision highp int; precision highp usampler2D;\n"
    "uniform vec2 u_fb; uniform vec4 u_orig; uniform float u_esc; uniform usampler2D u_tex;\n"
    "out vec4 o;\n"
    "const vec3 PAL[8] = vec3[8](vec3(0.92,0.92,0.92), vec3(0.55,0.91,0.63), vec3(1.0,0.72,0.42), vec3(1.0,0.33,0.33),\n"
    "vec3(0.53,0.53,0.58), vec3(0.55,0.80,0.98), vec3(0.80,0.65,1.0), vec3(1.0));\n"
    "void main(){ vec2 q = (vec2(gl_FragCoord.x, u_fb.y - gl_FragCoord.y) - u_orig.xy) / u_esc;\n"
    "ivec2 t = clamp(ivec2(q), ivec2(0), ivec2(u_orig.zw) - 1);\n"
    "uint v = texelFetch(u_tex, t, 0).r;\n"
    "if (v == 0u) discard;\n"
    "o = (v == 1u) ? vec4(0.03,0.03,0.05,0.62) : vec4(PAL[(v - 2u) & 7u], 1.0); }\n";

static void iniciar_reales(void)
{
    if (real_dlsym_p) return;
    real_dlsym_p = (dlsym_t)dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.2.5");
    if (!real_dlsym_p) real_dlsym_p = (dlsym_t)dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.34");
    real_dlopen_p = (dlopen_t)dlvsym(RTLD_NEXT, "dlopen", "GLIBC_2.2.5");
    if (!real_dlopen_p) real_dlopen_p = (dlopen_t)dlvsym(RTLD_NEXT, "dlopen", "GLIBC_2.34");
}

static void *buscar(const char *n)
{
    iniciar_reales();
    void *p = 0;
    if (h_gl) p = real_dlsym_p(h_gl, n);
    if (!p && h_egl) p = real_dlsym_p(h_egl, n);
    if (!p) p = real_dlsym_p(RTLD_NEXT, n);
    if (!p) p = real_dlsym_p(RTLD_DEFAULT, n);
    return p;
}

#define RESOLVER(var, nombre) do { if (!var) var = buscar(nombre); } while (0)

static void *proc_gl(const char *n)
{
    void *p = 0;
    if (real_glXGetProcAddressARB) p = real_glXGetProcAddressARB(n);
    if (!p && real_glXGetProcAddress) p = real_glXGetProcAddress(n);
    if (!p && real_eglGetProcAddress) p = real_eglGetProcAddress(n);
    if (!p) p = buscar(n);
    return p;
}

static int cargar_gl(void)
{
    if (gl_cargado) return gl_cargado > 0;
    RESOLVER(real_glXGetProcAddressARB, "glXGetProcAddressARB");
    RESOLVER(real_glXGetProcAddress, "glXGetProcAddress");
    RESOLVER(real_eglGetProcAddress, "eglGetProcAddress");
    int ok = 1;
#define CARGAR(r, n, a) if (!(gl.n = (r (*) a)proc_gl(#n))) ok = 0;
    GLFN(CARGAR)
#undef CARGAR
    gl_cargado = ok ? 1 : -1;
    return ok;
}

static GLuint compilar(GLenum tipo, const char *src)
{
    GLuint s = gl.glCreateShader(tipo);
    gl.glShaderSource(s, 1, &src, 0);
    gl.glCompileShader(s);
    GLint ok = 0;
    gl.glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { gl.glDeleteShader(s); return 0; }
    return s;
}

static ctx_t *buscar_ctx(void *ctx)
{
    for (int i = 0; i < MAX_CTX; i++) if (ctxs[i].ctx == ctx) return &ctxs[i];
    for (int i = 0; i < MAX_CTX; i++) {
        if (!ctxs[i].ctx) {
            memset(&ctxs[i], 0, sizeof ctxs[i]);
            ctxs[i].ctx = ctx;
            return &ctxs[i];
        }
    }
    return 0;
}

static int preparar_ctx(ctx_t *c)
{
    const char *ver = (const char *)gl.glGetString(GL_VERSION);
    if (!ver) return 0;
    c->es = ver[0] == 'O' && ver[1] == 'p' && strstr(ver, "OpenGL ES") != 0;
    const char *p = c->es ? ver + 10 : ver;
    int mayor = p[0] - '0', menor = p[2] - '0';
    if (mayor < 3 || (!c->es && mayor == 3 && menor < 3)) return 0;
    GLuint vs = compilar(GL_VERTEX_SHADER, c->es ? VS_ES : VS_330);
    GLuint fs = compilar(GL_FRAGMENT_SHADER, c->es ? FS_ES : FS_330);
    if (!vs || !fs) return 0;
    c->prog = gl.glCreateProgram();
    gl.glAttachShader(c->prog, vs);
    gl.glAttachShader(c->prog, fs);
    gl.glLinkProgram(c->prog);
    gl.glDeleteShader(vs);
    gl.glDeleteShader(fs);
    GLint ok = 0;
    gl.glGetProgramiv(c->prog, GL_LINK_STATUS, &ok);
    if (!ok) return 0;
    c->u_fb = gl.glGetUniformLocation(c->prog, "u_fb");
    c->u_orig = gl.glGetUniformLocation(c->prog, "u_orig");
    c->u_esc = gl.glGetUniformLocation(c->prog, "u_esc");
    c->u_tex = gl.glGetUniformLocation(c->prog, "u_tex");
    gl.glGenVertexArrays(1, &c->vao);
    gl.glGenTextures(1, &c->tex);
    c->listo = 1;
    return 1;
}

static void dibujar_gl(void *ctx, int ancho, int alto)
{
    if (oculto || !ctx || ancho <= 0 || alto <= 0) return;
    if (!cargar_gl()) return;
    ctx_t *c = buscar_ctx(ctx);
    if (!c || c->fallo) return;

    GLint prog, vao, activa, tex0, vp[4], fbo, bsrc, bdst, bsa, bda, beqr, beqa, ub, ua, ur, usp, usr, samp;
    GLboolean mask[4];
    GLboolean blend, depth, cull, scis, sten, srgb = 0;
    gl.glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    gl.glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    gl.glGetIntegerv(GL_ACTIVE_TEXTURE, &activa);
    gl.glActiveTexture(GL_TEXTURE0);
    gl.glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    gl.glGetIntegerv(GL_SAMPLER_BINDING, &samp);
    gl.glGetIntegerv(GL_VIEWPORT, vp);
    gl.glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    gl.glGetIntegerv(GL_BLEND_SRC_RGB, &bsrc);
    gl.glGetIntegerv(GL_BLEND_DST_RGB, &bdst);
    gl.glGetIntegerv(GL_BLEND_SRC_ALPHA, &bsa);
    gl.glGetIntegerv(GL_BLEND_DST_ALPHA, &bda);
    gl.glGetIntegerv(GL_BLEND_EQUATION_RGB, &beqr);
    gl.glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &beqa);
    gl.glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &ub);
    gl.glGetIntegerv(GL_UNPACK_ALIGNMENT, &ua);
    gl.glGetIntegerv(GL_UNPACK_ROW_LENGTH, &ur);
    gl.glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &usp);
    gl.glGetIntegerv(GL_UNPACK_SKIP_ROWS, &usr);
    gl.glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    blend = gl.glIsEnabled(GL_BLEND);
    depth = gl.glIsEnabled(GL_DEPTH_TEST);
    cull = gl.glIsEnabled(GL_CULL_FACE);
    scis = gl.glIsEnabled(GL_SCISSOR_TEST);
    sten = gl.glIsEnabled(GL_STENCIL_TEST);

    if (!c->listo) {
        if (!preparar_ctx(c)) {
            c->fallo = 1;
            gl.glUseProgram((GLuint)prog);
            gl.glActiveTexture((GLenum)activa);
            return;
        }
    }
    if (!c->es) srgb = gl.glIsEnabled(GL_FRAMEBUFFER_SRGB);

    if (samp) gl.glBindSampler(0, 0);
    gl.glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    gl.glBindTexture(GL_TEXTURE_2D, c->tex);
    if (c->version == 0) {
        gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    if (c->version != ov_version) {
        gl.glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        gl.glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        gl.glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        gl.glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        if (c->version == 0) gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, OW, OH, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, ov);
        else gl.glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, OW, OH, GL_RED_INTEGER, GL_UNSIGNED_BYTE, ov);
        c->version = ov_version;
    }

    gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    gl.glViewport(0, 0, ancho, alto);
    gl.glDisable(GL_DEPTH_TEST);
    gl.glDisable(GL_CULL_FACE);
    gl.glDisable(GL_SCISSOR_TEST);
    gl.glDisable(GL_STENCIL_TEST);
    if (!c->es) gl.glDisable(GL_FRAMEBUFFER_SRGB);
    gl.glEnable(GL_BLEND);
    gl.glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO);
    gl.glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    gl.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);

    float esc = (float)((alto + 539) / 1080);
    if (esc < 1) esc = 1;
    gl.glUseProgram(c->prog);
    gl.glUniform2f(c->u_fb, (float)ancho, (float)alto);
    gl.glUniform4f(c->u_orig, 8.0f * esc, 8.0f * esc, (float)OW, (float)OH);
    gl.glUniform1f(c->u_esc, esc);
    gl.glUniform1i(c->u_tex, 0);
    gl.glBindVertexArray(c->vao);
    gl.glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    gl.glBindVertexArray((GLuint)vao);
    gl.glUseProgram((GLuint)prog);
    gl.glColorMask(mask[0], mask[1], mask[2], mask[3]);
    gl.glBlendEquationSeparate((GLenum)beqr, (GLenum)beqa);
    gl.glBlendFuncSeparate((GLenum)bsrc, (GLenum)bdst, (GLenum)bsa, (GLenum)bda);
    if (blend) gl.glEnable(GL_BLEND); else gl.glDisable(GL_BLEND);
    if (depth) gl.glEnable(GL_DEPTH_TEST);
    if (cull) gl.glEnable(GL_CULL_FACE);
    if (scis) gl.glEnable(GL_SCISSOR_TEST);
    if (sten) gl.glEnable(GL_STENCIL_TEST);
    if (!c->es && srgb) gl.glEnable(GL_FRAMEBUFFER_SRGB);
    gl.glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)fbo);
    gl.glViewport(vp[0], vp[1], vp[2], vp[3]);
    gl.glPixelStorei(GL_UNPACK_ALIGNMENT, ua);
    gl.glPixelStorei(GL_UNPACK_ROW_LENGTH, ur);
    gl.glPixelStorei(GL_UNPACK_SKIP_PIXELS, usp);
    gl.glPixelStorei(GL_UNPACK_SKIP_ROWS, usr);
    gl.glBindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)ub);
    gl.glBindTexture(GL_TEXTURE_2D, (GLuint)tex0);
    if (samp) gl.glBindSampler(0, (GLuint)samp);
    gl.glActiveTexture((GLenum)activa);
}

static void tic(void)
{
    abrir_shm();
    marcar_frame();
    refrescar();
}

EXPORTAR void glXSwapBuffers(void *dpy, unsigned long drw)
{
    RESOLVER(real_glXSwapBuffers, "glXSwapBuffers");
    RESOLVER(real_glXGetCurrentContext, "glXGetCurrentContext");
    RESOLVER(real_glXQueryDrawable, "glXQueryDrawable");
    tic();
    if (real_glXGetCurrentContext && real_glXQueryDrawable) {
        unsigned int w = 0, h = 0;
        void *ctx = real_glXGetCurrentContext();
        real_glXQueryDrawable(dpy, drw, GLX_WIDTH, &w);
        real_glXQueryDrawable(dpy, drw, GLX_HEIGHT, &h);
        dibujar_gl(ctx, (int)w, (int)h);
    }
    real_glXSwapBuffers(dpy, drw);
}

EXPORTAR unsigned int eglSwapBuffers(void *dpy, void *surf)
{
    RESOLVER(real_eglSwapBuffers, "eglSwapBuffers");
    RESOLVER(real_eglGetCurrentContext, "eglGetCurrentContext");
    RESOLVER(real_eglQuerySurface, "eglQuerySurface");
    tic();
    if (real_eglGetCurrentContext && real_eglQuerySurface) {
        int w = 0, h = 0;
        void *ctx = real_eglGetCurrentContext();
        real_eglQuerySurface(dpy, surf, EGL_WIDTH, &w);
        real_eglQuerySurface(dpy, surf, EGL_HEIGHT, &h);
        dibujar_gl(ctx, w, h);
    }
    return real_eglSwapBuffers(dpy, surf);
}

EXPORTAR void *glXGetProcAddressARB(const char *n)
{
    RESOLVER(real_glXGetProcAddressARB, "glXGetProcAddressARB");
    if (!strcmp(n, "glXSwapBuffers")) return (void *)glXSwapBuffers;
    return real_glXGetProcAddressARB ? real_glXGetProcAddressARB(n) : 0;
}

EXPORTAR void *glXGetProcAddress(const char *n)
{
    RESOLVER(real_glXGetProcAddress, "glXGetProcAddress");
    if (!strcmp(n, "glXSwapBuffers")) return (void *)glXSwapBuffers;
    return real_glXGetProcAddress ? real_glXGetProcAddress(n) : 0;
}

EXPORTAR void *eglGetProcAddress(const char *n)
{
    RESOLVER(real_eglGetProcAddress, "eglGetProcAddress");
    if (!strcmp(n, "eglSwapBuffers")) return (void *)eglSwapBuffers;
    return real_eglGetProcAddress ? real_eglGetProcAddress(n) : 0;
}

EXPORTAR void *dlopen(const char *nombre, int flags)
{
    iniciar_reales();
    void *h = real_dlopen_p(nombre, flags);
    if (h && nombre) {
        if (strstr(nombre, "libGL.so")) h_gl = h;
        else if (strstr(nombre, "libEGL.so")) h_egl = h;
    }
    return h;
}

EXPORTAR void *dlsym(void *h, const char *nombre)
{
    iniciar_reales();
    void *p = real_dlsym_p(h, nombre);
    if (nombre[0] != 'g' && nombre[0] != 'e' && nombre[0] != 'd') return p;
    if (!strcmp(nombre, "dlsym")) return (void *)dlsym;
    if (!strcmp(nombre, "dlopen")) return (void *)dlopen;
    if (!strcmp(nombre, "glXGetProcAddressARB")) { if (!real_glXGetProcAddressARB) real_glXGetProcAddressARB = (void *(*)(const char *))p; return (void *)glXGetProcAddressARB; }
    if (!strcmp(nombre, "glXGetProcAddress")) { if (!real_glXGetProcAddress) real_glXGetProcAddress = (void *(*)(const char *))p; return (void *)glXGetProcAddress; }
    if (!strcmp(nombre, "eglGetProcAddress")) { if (!real_eglGetProcAddress) real_eglGetProcAddress = (void *(*)(const char *))p; return (void *)eglGetProcAddress; }
    if (!strcmp(nombre, "glXSwapBuffers")) { if (!real_glXSwapBuffers) real_glXSwapBuffers = (void (*)(void *, unsigned long))p; return (void *)glXSwapBuffers; }
    if (!strcmp(nombre, "eglSwapBuffers")) { if (!real_eglSwapBuffers) real_eglSwapBuffers = (unsigned int (*)(void *, void *))p; return (void *)eglSwapBuffers; }
    return p;
}
