/* Runtime de xlat.py para la prueba de la ruta mixta: memoria del invitado = imagen de Mac (0..32 MiB). Copia de xlrt.h con otras constantes. */
#pragma once
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#include <stddef.h>

#ifdef VS_DIRECTO   /* traductor directo (tools/directo): la direccion del invitado es la real; g_delta = lo que se ha movido la imagen */
#ifdef __cplusplus
extern "C" uint32_t g_delta;
#else
extern uint32_t g_delta;
#endif
#define XL_D g_delta
#else
#define XL_D 0u
#endif
#define WBASE (0x00fbb000u + XL_D)
#define WEND (0x04000000u + XL_D)
#define WSIZE (0x04000000u - 0x00fbb000u)
#define WRITABLE (0x010ce000u + XL_D)
#define ARENA (0x01500000u + XL_D)
#define ARENA_SIZE 0x02a00000u
#define STACKTOP (0x03ff0000u + XL_D)
#define BUDGET_START 3000000

typedef union { uint64_t q[2]; uint32_t d[4]; } X;
typedef struct { double d; int64_t i; uint8_t isint, used; } F87;
typedef struct {
    uint32_t r[8];
    X x[8];
    F87 st[8];
    int top;          /* indice del registro fisico ST0, como TOP del x87 */
    uint16_t fcw;
    int budget;
} CPU;

#ifdef VS_DIRECTO
#define gmemb ((uint8_t *)0)
extern uint8_t *gmem;
#elif defined(XL_HOST)
extern uint8_t *gmem, *gmemb;
#else
/* En el codigo traducido gmem es constante (se fija una vez antes de ejecutar nada): asi el compilador no la recarga
   tras cada escritura en memoria del invitado (-15 % de instrucciones ARM medido en oForestProp_Step). */
extern uint8_t *const gmem;
/* gmemb = gmem - WBASE: la direccion del invitado sirve directamente de desplazamiento (sin cargar con movw/movt
   la constante "desplazamiento - WBASE" en cada acceso, que era casi la mitad de las instrucciones ARM). */
extern uint8_t *const gmemb;
#endif
extern jmp_buf gfault;
extern uint32_t gfault_addr;
#define FAULT(n) longjmp(gfault, (n))

static inline uint8_t *gr(uint32_t a, uint32_t n) {
    uint32_t o = a - WBASE;
#ifndef XL_NOCHECK   /* version de la Vita: sin comprobacion de limites en cada acceso */
    if (o > WSIZE - n) { gfault_addr = a; FAULT(11); }
#else
    (void)o; (void)n;
#endif
    return gmemb + a;
}
static inline uint8_t *gw(uint32_t a, uint32_t n) {
#ifndef XL_NOCHECK
    uint32_t o = a - WRITABLE;
    if (o > WEND - WRITABLE - n) { gfault_addr = a | 1u; FAULT(11); }
#else
    (void)n;
#endif
    return gmemb + a;
}
static inline uint32_t LD8(uint32_t a) { return *gr(a, 1); }
static inline uint32_t LD16(uint32_t a) { uint16_t v; memcpy(&v, gr(a, 2), 2); return v; }
static inline uint32_t LD32(uint32_t a) { uint32_t v; memcpy(&v, gr(a, 4), 4); return v; }
static inline uint64_t LD64(uint32_t a) { uint64_t v; memcpy(&v, gr(a, 8), 8); return v; }
static inline X LD128(uint32_t a) { X v; memcpy(&v, gr(a, 16), 16); return v; }
static inline X LD128A(uint32_t a) { if (a & 15) FAULT(11); return LD128(a); }
static inline void ST8(uint32_t a, uint32_t v) { *gw(a, 1) = (uint8_t)v; }
static inline void ST16(uint32_t a, uint32_t v) { uint16_t w = (uint16_t)v; memcpy(gw(a, 2), &w, 2); }
static inline void ST32(uint32_t a, uint32_t v) { memcpy(gw(a, 4), &v, 4); }
static inline void ST64(uint32_t a, uint64_t v) { memcpy(gw(a, 8), &v, 8); }
static inline void ST128(uint32_t a, X v) { memcpy(gw(a, 16), &v, 16); }
static inline void ST128A(uint32_t a, X v) { if (a & 15) FAULT(11); ST128(a, v); }

static inline double QD(uint64_t q) { double d; memcpy(&d, &q, 8); return d; }
static inline uint64_t DQ(double d) { uint64_t q; memcpy(&q, &d, 8); return q; }
static inline float BF(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static inline uint32_t FB(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

/* Reglas de NaN de SSE (ver prueba 1) */
__attribute__((noinline, cold)) static float x86nanf(float a, float b) {
    uint32_t ua = FB(a), ub = FB(b);
    if ((ua & 0x7fffffffu) > 0x7f800000u) return BF(ua | 0x00400000u);
    if ((ub & 0x7fffffffu) > 0x7f800000u) return BF(ub | 0x00400000u);
    return BF(0xffc00000u);
}
__attribute__((noinline, cold)) static double x86nand(double a, double b) {
    uint64_t ua = DQ(a), ub = DQ(b);
    if ((ua & 0x7fffffffffffffffull) > 0x7ff0000000000000ull) return QD(ua | 0x0008000000000000ull);
    if ((ub & 0x7fffffffffffffffull) > 0x7ff0000000000000ull) return QD(ub | 0x0008000000000000ull);
    return QD(0xfff8000000000000ull);
}
#define FOP(name, T, nanfn, op) \
    static inline T name(T a, T b) { T r = a op b; if (__builtin_expect(r != r, 0)) r = nanfn(a, b); return r; }
FOP(fadd, float, x86nanf, +) FOP(fsub, float, x86nanf, -) FOP(fmul, float, x86nanf, *) FOP(fdiv, float, x86nanf, /)
FOP(dadd, double, x86nand, +) FOP(dsub, double, x86nand, -) FOP(dmul, double, x86nand, *) FOP(ddiv, double, x86nand, /)

static inline float fsqrt86(float v) {
    if (v != v) return BF(FB(v) | 0x00400000u);
    if (v < 0) return BF(0xffc00000u);
    return __builtin_sqrtf(v);
}
static inline uint32_t cvtt_d(double v) { return (v > -2147483649.0 && v < 2147483648.0) ? (uint32_t)(int32_t)v : 0x80000000u; }
static inline uint32_t cvtt_f(float v) { return (v >= -2147483648.0f && v < 2147483648.0f) ? (uint32_t)(int32_t)v : 0x80000000u; }

/* x87: anillo de 8 registros; leer uno vacio da el "indefinido" (excepciones enmascaradas) */
#define INDEF 0xfff8000000000000ull
static inline F87 *STP(CPU *c, int i) { return &c->st[(c->top + i) & 7]; }
static inline F87 st_get(CPU *c, int i) {
    F87 *p = STP(c, i);
    if (!p->used) { F87 t = {QD(INDEF), 0, 0, 1}; return t; }
    return *p;
}
static inline void st_push(CPU *c, F87 t) {
    c->top = (c->top - 1) & 7;
    if (c->st[c->top].used) { t.d = QD(INDEF); t.isint = 0; }
    t.used = 1;
    c->st[c->top] = t;
}
static inline void st_pop(CPU *c) { c->st[c->top].used = 0; c->top = (c->top + 1) & 7; }
static inline double st_d(F87 t) { return t.isint ? (double)t.i : t.d; }
static inline int64_t x87round(CPU *c, F87 t, int bits) {
    int64_t lim = bits == 32 ? 0x80000000ll : 0;
    if (t.isint) {
        if (bits == 32 && (t.i < -lim || t.i >= lim)) return -lim;
        return t.i;
    }
    double v = t.d, r;
    switch ((c->fcw >> 10) & 3) {
    case 0: r = __builtin_rint(v); break;
    case 1: r = __builtin_floor(v); break;
    case 2: r = __builtin_ceil(v); break;
    default: r = __builtin_trunc(v); break;
    }
    if (bits == 32) return (r == r && r >= -2147483648.0 && r < 2147483648.0) ? (int64_t)r : -lim;
    return (r == r && r >= -9223372036854775808.0 && r < 9223372036854775808.0) ? (int64_t)r : INT64_MIN;
}
#define ST(c, i) (*STP(c, i))
#define FPUSH(t) st_push(c, t)
#define FPOP() st_pop(c)
#define FPUSHI(v) do { F87 t_ = {0, (int64_t)(v), 1, 1}; st_push(c, t_); } while (0)
#define F87LD32(a) do { F87 t_ = {(double)BF(LD32(a)), 0, 0, 1}; st_push(c, t_); } while (0)
#define F87LD64(a) do { uint64_t q_ = LD64(a); \
    if ((q_ & 0x7ff0000000000000ull) == 0x7ff0000000000000ull && (q_ & 0x000fffffffffffffull)) q_ |= 0x0008000000000000ull; \
    F87 t_ = {QD(q_), 0, 0, 1}; st_push(c, t_); } while (0)
#define F87ST32(a) do { F87 t_ = st_get(c, 0); ST32(a, FB(t_.isint ? (float)t_.i : (float)t_.d)); } while (0)
#define F87ST64(a) do { ST64(a, DQ(st_d(st_get(c, 0)))); } while (0)
#define F87IST32(a) ST32(a, (uint32_t)x87round(c, st_get(c, 0), 32))
#define F87IST64(a) ST64(a, (uint64_t)x87round(c, st_get(c, 0), 64))

/* Los registros SSE no se conservan entre llamadas ni pasan argumentos en el ABI i386 de Mac: no se copian en SAVE/LOAD
   (antes 128 bytes de ida y vuelta en cada llamada al motor). */
#define DECL() uint32_t eax, ecx, edx, ebx, esp, ebp, esi, edi; X x0 = {{0, 0}}, x1 = {{0, 0}}, x2 = {{0, 0}}, x3 = {{0, 0}}, x4 = {{0, 0}}, x5 = {{0, 0}}, x6 = {{0, 0}}, x7 = {{0, 0}}; \
    uint32_t zf = 0, cf = 0, sf = 0, of = 0, pf = 0; (void)zf; (void)cf; (void)sf; (void)of; (void)pf
#define LOAD() do { eax = c->r[0]; ecx = c->r[1]; edx = c->r[2]; ebx = c->r[3]; esp = c->r[4]; ebp = c->r[5]; \
    esi = c->r[6]; edi = c->r[7]; } while (0)
#define SAVE() do { c->r[0] = eax; c->r[1] = ecx; c->r[2] = edx; c->r[3] = ebx; c->r[4] = esp; c->r[5] = ebp; \
    c->r[6] = esi; c->r[7] = edi; } while (0)
/* Tras llamar a otra funcion: ebx, ebp, esi y edi vuelven intactos (convenio x86), asi que solo se recargan los demas
   y el compilador los mantiene en registros. La version de PC lo comprueba en cada llamada y avisa de lo contrario. */
void xl_abi(uint32_t sitio);
#ifdef XL_NOCHECK
#define LOADK(s) do { eax = c->r[0]; ecx = c->r[1]; edx = c->r[2]; esp = c->r[4]; } while (0)
#else
#define LOADK(s) do { if (c->r[3] != ebx || c->r[5] != ebp || c->r[6] != esi || c->r[7] != edi) xl_abi(s); LOAD(); } while (0)
#endif
/* Funciones del motor muy llamadas, resueltas aqui en el caso comun (sin pasar los registros a memoria):
   division entera; comparar dos RValue reales; RValue real a booleano. Lo demas va por el puente. */
#define XI_SLOW(n, s) do { esp -= 4; ST32(esp, s); SAVE(); IMP_##n(c); LOADK(s); } while (0)
void IMP_Ef81ba3(CPU *c); void IMP_Ed46ca0(CPU *c); void IMP_Ed35fa0(CPU *c); void IMP_Ed34d50(CPU *c);
extern uint8_t *xl_lkind; extern uint32_t xl_nlkind;   /* clase de cada funcion integrada (yyc.cpp): 1 = array_length_1d */
static inline const char *xl_cstr(uint32_t p) { uint32_t b = LD32(p); return b && LD32(b) ? (const char *)gr(LD32(b), 1) : ""; }
#define XI_Ef81ba3(s) do { int32_t a_ = (int32_t)LD32(esp), b_ = (int32_t)LD32(esp + 4);     if (b_ == 0 || (a_ == INT32_MIN && b_ == -1)) XI_SLOW(Ef81ba3, s); else { edx = (uint32_t)(a_ % b_); eax = (uint32_t)(a_ / b_); } } while (0)
#define XI_Ed46ca0(s) do { uint32_t a_ = LD32(esp), b_ = LD32(esp + 4);     if (((LD32(a_ + 12) | LD32(b_ + 12)) & 0xffffffu) == 0) { double d_ = QD(LD64(a_)) - QD(LD64(b_)), e_ = QD(LD64(esp + 8));         eax = __builtin_fabs(d_) <= e_ ? 0u : d_ < 0 ? 0xffffffffu : 1u; }     else if ((LD32(a_ + 12) & 0xffffffu) == 1 && (LD32(b_ + 12) & 0xffffffu) == 1) { int t_ = strcmp(xl_cstr(a_), xl_cstr(b_)); eax = t_ < 0 ? 0xffffffffu : t_ > 0; }     else XI_SLOW(Ed46ca0, s); } while (0)
/* llamada general a funcion integrada (self, other, resultado, n, id, RValue**): array_length_1d aqui mismo si el resultado no guarda texto ni array */
#define XI_Ed34d50(s) do { uint32_t id_ = LD32(esp + 16), r_ = LD32(esp + 8), rk_ = LD32(r_ + 12) & 0xffffffu;     if (id_ < xl_nlkind && xl_lkind[id_] == 1 && LD32(esp + 12) >= 1 && rk_ != 1 && rk_ != 2) { uint32_t v_ = LD32(LD32(esp + 20)), a_ = LD32(v_); double n_ = 0;         if ((LD32(v_ + 12) & 0xffffffu) == 2 && a_) n_ = LD32(a_ + 16) ? (double)LD32(LD32(a_ + 4)) : 0;         ST64(r_, DQ(n_)); ST32(r_ + 8, 0); ST32(r_ + 12, 0); eax = r_; } else XI_SLOW(Ed34d50, s); } while (0)
#define XI_Ed37310(s) do { uint32_t a_ = LD32(esp); if (xl_rapidas && (LD32(a_ + 12) & 0xffffffu) == 0) eax = cvtt_d(QD(LD64(a_))); else XI_SLOW(Ed37310, s); } while (0)   // real a entero
// lectura de variable: (objeto, id, indice, salida). Camino rapido si el objeto tiene tabla directa (16 bytes por casilla, 3100), sin indice
// y el valor no lleva cuenta de referencias (numero, entero, logico o sin definir): copia los 16 bytes como rcopy en yyc.cpp
#define XI_Ed1a3a0(s) do { uint32_t g_ = LD32(esp), sl_ = LD32(esp + 4) - 100000u, t_ = 0, k_ = 0, q_ = 0; if (xl_rapidas && g_ && (t_ = LD32(g_ + 4)) != 0 && sl_ < 3100u && LD32(esp + 8) == 0x80000000u && ((k_ = LD32((q_ = t_ + 16u * sl_) + 12) & 0xffffffu) == 0 || k_ == 5 || k_ == 7 || k_ == 10 || k_ == 13)) { uint32_t o_ = LD32(esp + 12); ST64(o_, LD64(q_)); ST64(o_ + 8, LD64(q_ + 8)); eax = 1; } else XI_SLOW(Ed1a3a0, s); } while (0)
// lectura por objetivo (objetivo, casilla, indice, salida): camino rapido solo para global (-5), con la misma condicion que XI_Ed1a3a0;
// el bloque global esta en [0x117d930] (PGLOBAL en yyc.cpp) y siempre tiene tabla directa
#define XI_Ed1afb0(s) do { uint32_t g_ = 0, sl_ = LD32(esp + 4), t_ = 0, k_ = 0, q_ = 0; if (xl_rapidas && LD32(esp) == 0xfffffffbu && (g_ = LD32(0x117d930u + XL_D)) != 0 && (t_ = LD32(g_ + 4)) != 0 && sl_ < 3100u && LD32(esp + 8) == 0x80000000u && ((k_ = LD32((q_ = t_ + 16u * sl_) + 12) & 0xffffffu) == 0 || k_ == 5 || k_ == 7 || k_ == 10 || k_ == 13)) { uint32_t o_ = LD32(esp + 12); ST64(o_, LD64(q_)); ST64(o_ + 8, LD64(q_ + 8)); eax = 1; } else XI_SLOW(Ed1afb0, s); } while (0)
// escritura de variable (objeto, id, indice, entrada): camino rapido con tabla directa, sin indice, y si ni el valor viejo ni el nuevo
// llevan cuenta de referencias (numero, entero, logico o sin definir): copia los 16 bytes como rcopy en yyc.cpp
#define XI_SIMPLE(k) ((k) == 0 || (k) == 5 || (k) == 7 || (k) == 10 || (k) == 13)
#define XI_Ed1af30(s) do { uint32_t g_ = LD32(esp), sl_ = LD32(esp + 4) - 100000u, t_ = 0, q_ = 0, n_ = 0; if (xl_rapidas && g_ && (t_ = LD32(g_ + 4)) != 0 && sl_ < 3100u && LD32(esp + 8) == 0x80000000u && XI_SIMPLE(LD32((q_ = t_ + 16u * sl_) + 12) & 0xffffffu) && XI_SIMPLE(LD32((n_ = LD32(esp + 12)) + 12) & 0xffffffu)) { if (n_ != q_) { ST64(q_, LD64(n_)); ST64(q_ + 8, LD64(n_ + 8)); } eax = 1; } else XI_SLOW(Ed1af30, s); } while (0)
// liberar un valor: si no es texto ni array solo queda sin definir (rfree + rfresh en yyc.cpp)
#define XI_E4048e0(s) do { uint32_t p_ = LD32(esp), k_ = LD32(p_ + 12) & 0xffffffu; if (xl_rapidas && k_ != 1 && k_ != 2) { ST64(p_, 0); ST32(p_ + 8, 0); ST32(p_ + 12, 5); eax = 0; } else XI_SLOW(E4048e0, s); } while (0)
#define XI_Ed35fa0(s) do { uint32_t a_ = LD32(esp);     if ((LD32(a_ + 12) & 0xffffffu) == 0) eax = QD(LD64(a_)) > 0.5; else XI_SLOW(Ed35fa0, s); } while (0)
/* elemento de array para escribir (arrLval de yyc.cpp), solo el caso comun: array propio (o sin compartir), fila 0, casilla que ya existe.
   El agua (water_ob, wall_water_ob) escribe ~730 por fotograma. Lo demas (crecer, copiar al escribir, indices raros) por el motor */
extern int xl_rapidas;
#define XI_Ed35c50(s) do { uint32_t v_ = LD32(esp), i_ = LD32(esp + 4), a_ = 0, f_ = 0, r_ = 0, k_ = 0; if (xl_rapidas && (LD32(v_ + 12) & 0xffffffu) == 2 && (a_ = LD32(v_)) != 0 && i_ < 0x7fffffffu && (LD32(a_ + 8) == v_ || LD32(a_) <= 1) && (r_ = i_ / 32000u) < LD32(a_ + 16) && (f_ = LD32(a_ + 4)) != 0 && (k_ = i_ - r_ * 32000u) < LD32(f_ + 8u * r_)) { ST32(a_ + 8, v_); eax = LD32(f_ + 8u * r_ + 4) + 16u * k_; } else XI_SLOW(Ed35c50, s); } while (0)   // tambien 2D (fila * 32000 + columna)
#ifdef XL_NOCHECK   /* Vita: sin presupuesto contra bucles infinitos (lo vigila la version de PC) */
#define BUDGET() do { } while (0)
#else
#define BUDGET() do { if (--c->budget < 0) FAULT(14); } while (0)
#endif

void CALLI(CPU *c, uint32_t target);
