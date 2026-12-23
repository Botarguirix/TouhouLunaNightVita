/* Atajos escritos a mano para las funciones auxiliares de RValue mas llamadas de la logica traducida (xl_000.c).
   Solo el caso comun (numeros reales, texto al copiar, indice de array valido): devuelven 1 si lo han resuelto y 0 para
   seguir por el codigo original, sin haber tocado nada. tools/mixta/rapidas.py las engancha al principio de cada funcion.
   xl_rapidas: 0 = apagadas, 1 = encendidas, 2 = comprobar (PC: hace las dos y compara). */
#pragma once
#include "xlrt_pe.h"
#include <math.h>
extern int xl_rapidas;
int xl_colc(CPU *c); int xl_coll(CPU *c); int xl_colr(CPU *c); int xl_colp(CPU *c);   /* yyc.cpp: scripts collision_c/l/r/p en C++ (1 = hecho) */
void xl_colsalta(uint32_t vi, uint32_t va, uint32_t vx, uint32_t vy, uint32_t yo);   /* yyc.cpp: salta las vueltas vacias de TestCollision */
#define A_(n) LD32(c->r[4] + 4u * (n))          /* argumento n (1..): en la entrada, esp apunta a la direccion de vuelta */
#define KM 0xffffffu
static inline int xr_sal(CPU *c, uint32_t eax, uint32_t n) { c->r[0] = eax; c->r[4] += n; return 1; }
static inline void xr_pon(uint32_t o, double v, uint32_t fl) { ST64(o, DQ(v)); ST32(o + 8, fl); ST32(o + 12, 0); }
/* copiar a memoria sin iniciar: this = ecx */
static inline int R_4058d0(CPU *c) {
    uint32_t d = c->r[1], s = A_(1), k = LD32(s + 12);
    if (k == 0) { uint64_t v = LD64(s); uint32_t fl = LD32(s + 8); ST64(d, v); ST32(d + 8, fl); ST32(d + 12, 0); return xr_sal(c, 0, 8); }
    if (k == 1) { uint32_t p = LD32(s), fl = LD32(s + 8); if (p) ST32(p + 4, LD32(p + 4) + 1); ST32(d, p); ST32(d + 8, fl); ST32(d + 12, 1); return xr_sal(c, p, 8); }
    return 0;
}
/* asignar: this = ecx; solo si el destino no guarda nada que liberar */
static inline int R_404790(CPU *c) {
    uint32_t d = c->r[1], s = A_(1), k;
    if (d == s) return xr_sal(c, d, 8);
    if (((LD32(d + 12) - 1u) & 0xfffffcu) == 0) return 0;
    k = LD32(s + 12);
    if (k == 0) { uint64_t v = LD64(s); uint32_t fl = LD32(s + 8); ST64(d, v); ST32(d + 8, fl); ST32(d + 12, 0); return xr_sal(c, d, 8); }
    if (k == 1) { uint32_t p = LD32(s), fl = LD32(s + 8); if (p) ST32(p + 4, LD32(p + 4) + 1); ST32(d, p); ST32(d + 8, fl); ST32(d + 12, 1); return xr_sal(c, d, 8); }
    return 0;
}
/* elemento de array: this = ecx, indice = fila * 32000 + columna */
static inline int R_404a40(CPU *c) {
    uint32_t t = c->r[1], a, i, f, col, fila;
    if ((LD32(t + 12) & KM) != 2 || (a = LD32(t)) == 0) return 0;
    i = A_(1); if ((int32_t)i < 0) return 0;
    if (i < 32000) { f = 0; col = i; } else { f = i / 32000; col = i % 32000; }
    if ((int32_t)f >= (int32_t)LD32(a + 16)) return 0;
    fila = LD32(a + 4) + f * 8;
    if ((int32_t)col >= (int32_t)LD32(fila)) return 0;
    if (LD32(a + 8) == 0) ST32(a + 8, t);
    return xr_sal(c, LD32(fila + 4) + col * 16, 8);
}
/* this op= RValue */
#define XR_OPEQ(nom, expr) static inline int R_##nom(CPU *c) { uint32_t t = c->r[1], s = A_(1); double x, y; \
    if (LD32(t + 12) | LD32(s + 12)) return 0; x = QD(LD64(t)); y = QD(LD64(s)); ST64(t, DQ(expr)); return xr_sal(c, t, 8); }
XR_OPEQ(4053d0, dadd(y, x)) XR_OPEQ(404fa0, dsub(x, y)) XR_OPEQ(405520, dmul(y, x)) XR_OPEQ(4056d0, ddiv(x, y))
static inline int R_405310(CPU *c) { uint32_t t = c->r[1]; if (LD32(t + 12)) return 0;   /* this += entero */
    ST64(t, DQ(dadd((double)(int32_t)A_(1), QD(LD64(t))))); return xr_sal(c, t, 8); }
/* fuera = a op b, con a RValue */
#define XR_BIN(nom, prep, expr) static inline int R_##nom(CPU *c) { uint32_t o = A_(1), a = A_(2); double x, y; \
    if (LD32(a + 12)) return 0; prep; x = QD(LD64(a)); xr_pon(o, expr, LD32(a + 8)); return xr_sal(c, o, 4); }
XR_BIN(404e90, y = (double)(int32_t)A_(3), dadd(y, x))
XR_BIN(404f00, y = (double)(int32_t)A_(3), dsub(x, y))
XR_BIN(404ba0, y = (double)(int32_t)A_(3), dmul(y, x))
XR_BIN(404cb0, y = QD(LD64(c->r[4] + 12)), dmul(y, x))
XR_BIN(404b00, y = QD(LD64(c->r[4] + 12)), ddiv(x, y))
XR_BIN(404c40, uint32_t b = A_(3); if (LD32(b + 12)) return 0; y = QD(LD64(b)), dsub(x, y))
XR_BIN(40b930, uint32_t b = A_(3); if (LD32(b + 12)) return 0; y = QD(LD64(b)), dadd(y, x))
XR_BIN(424ec0, uint32_t b = A_(3); if (LD32(b + 12)) return 0; y = QD(LD64(b)), dmul(y, x))
XR_BIN(40b9a0, uint32_t b = A_(3); if (LD32(b + 12)) return 0; y = QD(LD64(b)), ddiv(x, y))
XR_BIN(413ed0, y = QD(LD64(c->r[4] + 12)), dsub(x, y))
XR_BIN(40d660, y = QD(LD64(c->r[4] + 12)), dadd(y, x))
/* fuera = doble op RValue (doble en los argumentos 2 y 3) */
#define XR_IZD(nom, expr) static inline int R_##nom(CPU *c) { uint32_t o = A_(1), b = A_(4); double x, y; \
    if (LD32(b + 12)) return 0; x = QD(LD64(c->r[4] + 8)); y = QD(LD64(b)); xr_pon(o, expr, 0); return xr_sal(c, o, 4); }
XR_IZD(788b40, ddiv(x, y)) XR_IZD(482610, dmul(y, x)) XR_IZD(491ab0, dadd(y, x))
/* scripts sin360 y cos360 (self, other, resultado, n, RValue**): el angulo en grados */
#define XR_TRIG(nom, fun) static inline int R_##nom(CPU *c) { uint32_t o = A_(3), a = LD32(A_(5)); \
    if (LD32(a + 12) || ((LD32(o + 12) - 1u) & 0xfffffcu) == 0) return 0; \
    xr_pon(o, fun(dmul(QD(0x3f91df46a2529d3aull), QD(LD64(a)))), 0); return xr_sal(c, o, 4); }
XR_TRIG(412b60, sin) XR_TRIG(412d10, cos)
/* fuera = entero op RValue */
#define XR_IZQ(nom, expr) static inline int R_##nom(CPU *c) { uint32_t o = A_(1), b = A_(3); double x, y; \
    if (LD32(b + 12)) return 0; x = (double)(int32_t)A_(2); y = QD(LD64(b)); xr_pon(o, expr, 0); return xr_sal(c, o, 4); }
XR_IZQ(404df0, dsub(x, y)) XR_IZQ(404d50, dadd(y, x)) XR_IZQ(41a8e0, dmul(y, x))
#ifdef XL_NOCHECK
#define XL_RAPIDA(nom, sinfl) if (__builtin_expect(xl_rapidas, 1) && R_##nom(c)) return
#else
extern void xl_rap_mal(uint32_t f); extern unsigned xl_rap_n[2]; extern int xr_dentro;   /* compartida entre archivos */
/* modo 2: atajo, guardar resultado, deshacer, original, comparar (sinfl: el original deja sin iniciar el campo +8) */
static inline int xr_prueba(CPU *c, int (*r)(CPU *), void (*f)(CPU *), uint32_t nom, int esThis, int sinfl) {
    CPU c0 = *c, c1; uint32_t d = esThis ? c->r[1] : A_(nom == 0x412b60 || nom == 0x412d10 ? 3 : 1), p = 0, s = A_(1), e0 = 0, e1 = 0; X a, b, z; int esIdx = nom == 0x404a40;
    if (esIdx) { if ((LD32(d + 12) & KM) == 2 && LD32(d)) p = LD32(d) + 8; }
    else if (esThis && nom != 0x405310 && LD32(s + 12) == 1 && LD32(s)) p = LD32(s) + 4;
    a = LD128(d); if (p) e0 = LD32(p);
    xl_rap_n[0]++; if (!r(c)) return 0;
    xl_rap_n[1]++; b = LD128(d); if (p) e1 = LD32(p); c1 = *c;
    *c = c0; ST128(d, a); if (p) ST32(p, e0);
    xr_dentro = 1; f(c); xr_dentro = 0;
    z = LD128(d); if (sinfl) z.d[2] = b.d[2];
    if (memcmp(&z, &b, 16) || (p && LD32(p) != e1) || c->r[4] != c1.r[4] || (nom != 0x4058d0 && c->r[0] != c1.r[0])
        || c->r[3] != c1.r[3] || c->r[5] != c1.r[5] || c->r[6] != c1.r[6] || c->r[7] != c1.r[7]) xl_rap_mal(nom);
    return 1;
}
#define XL_RAPIDA(nom, sinfl) do { if (xl_rapidas == 2) { if (!xr_dentro && xr_prueba(c, R_##nom, F_##nom, 0x##nom, \
    0x##nom == 0x4058d0 || 0x##nom == 0x404790 || 0x##nom == 0x404a40 || (0x##nom >= 0x4053d0 && 0x##nom <= 0x4056d0) || 0x##nom == 0x404fa0 || 0x##nom == 0x405310, sinfl)) return; } \
    else if (xl_rapidas && R_##nom(c)) return; } while (0)
#endif
