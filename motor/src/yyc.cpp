// Luna Nights: puente entre el motor y la logica YYC traducida del ejecutable de Windows (work/mixta/gen, tools/mixta/xlpe.py).
// Basado en el puente de Momodora. Formatos del invitado (GMS 2.0, x86):
//   RValue 16 bytes {valor, flags, tipo}; cadena {char*, refs, longitud}; array {refs, filas*, duenno RValue*, -, nfilas}, fila {len, datos*}
//   instancia {vtable, casillas* (0: usar vtable[1])}; vtable[1](ecx = instancia, casilla) -> RValue*
//   variables del juego: casilla fija puesta por el compilador (nombres en VARTAB); integradas y funciones: tablas {nombre, numero}
#include "runtime.h"
#include "yyc.h"
#include "gfx.h"
#include "reloj.h"
#include <set>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
extern "C" {
#define XL_HOST
#ifdef __vita__
#define XL_NOCHECK
#endif
#include "xlrt_pe.h"
extern const int XL_N; extern const uint32_t XL_ADDR[]; extern void (*const XL_FN[])(CPU*);
#ifdef VS_DIRECTO
extern "C" const char* XL_NAME[]; extern "C" const char* dx_carga(const char* exe, const char* cache);
#else
extern const char* const XL_NAME[];
#endif
uint8_t* gmem;
#ifndef VS_DIRECTO
uint8_t* gmemb;
#else
uint32_t g_delta;
extern "C" uint32_t dx_pila;
uint32_t dx_pila;   // tope de la pila del juego: en la Vita sp no puede salir de la pila del hilo (parada 0x10006); la reserva main
#endif
uint8_t* xl_lkind; uint32_t xl_nlkind; jmp_buf gfault; uint32_t gfault_addr;
void CALLI(CPU* c, uint32_t t); void falta(const char* n);
}
namespace vs {
std::string gYycExe; bool gYycPerf = false; double gYycLentoUs = 0; bool gYycSinAtajos = false, gYycSinGolpes = false;
int (*gPasoLote(int))(Instance*) { return nullptr; }
double momoNowUs() { return relojUs(); }
static Game* G = nullptr; static bool gOn = false;
#define IMG(a) ((a) + XL_D)   // direccion de la imagen del juego (movida con el traductor directo)
#define VARTAB IMG(0x10e6668u)
#define VAREND IMG(0x10ea490u)
#define FUNTAB IMG(0x10ec3a8u)
#define FUNEND IMG(0x10ec8a8u)
#define PGLOBAL IMG(0x117d930u)
static std::unordered_set<std::string> gWarned;
static void warn1(const std::string& k) { if (gWarned.insert(k).second) logf("[yyc] %s\n", k.c_str()); }
static inline char* P(uint32_t a) { return (char*)gmem + (a - WBASE); }

// ---- monton del invitado (potencias de dos; cabecera de 16 bytes con la clase)
static uint32_t gHeapTop; static std::vector<uint32_t> gFree[24];
static uint32_t galloc(uint32_t n) {
    uint32_t sz = 32; int k = 0; while (sz < n + 16) { sz <<= 1; k++; }
    uint32_t p;
    if (!gFree[k].empty()) { p = gFree[k].back(); gFree[k].pop_back(); }
    else { p = gHeapTop; gHeapTop += sz; if (gHeapTop > ARENA + ARENA_SIZE) { logf("[yyc] monton del invitado lleno\n"); FAULT(30); } }
    ST32(p, (uint32_t)k); ST32(p + 4, 0xA110C8EDu); memset(P(p + 16), 0, sz - 16); return p + 16;
}
static void gfree(uint32_t a) {
    if (a < ARENA + 16 || a >= ARENA + ARENA_SIZE) return;
    if (LD32(a - 12) != 0xA110C8EDu) { warn1("liberacion doble o invalida"); return; }
    ST32(a - 12, 0xF4EEF4EEu); gFree[LD32(a - 16)].push_back(a - 16);
}
static uint32_t gcap(uint32_t a) { return (32u << LD32(a - 16)) - 16; }
static std::string gstr(uint32_t a) { return a ? std::string(P(a)) : std::string(); }

// ---- RValue
enum { K_REAL = 0, K_STRING = 1, K_ARRAY = 2, K_PTR = 3, K_UNDEF = 5, K_OBJ = 6, K_INT32 = 7, K_INT64 = 10, K_BOOL = 13, K_UNSET = 0xffffff };
static inline uint32_t rkind(uint32_t p) { return LD32(p + 12) & 0xffffffu; }
static inline void rfresh(uint32_t p) { ST64(p, 0); ST32(p + 8, 0); ST32(p + 12, K_UNDEF); }
static void rfree(uint32_t p) {
    uint32_t k = rkind(p), b = LD32(p);
    if (k == K_STRING && b) { uint32_t r = LD32(b + 4) - 1; ST32(b + 4, r); if ((int)r <= 0) { gfree(LD32(b)); gfree(b); } }
    else if (k == K_ARRAY && b) {
        uint32_t r = LD32(b) - 1; ST32(b, r); if (LD32(b + 8) == p) ST32(b + 8, 0);
        if ((int)r <= 0) {
            uint32_t rows = LD32(b + 4), n = LD32(b + 16);
            for (uint32_t i = 0; i < n; i++) { uint32_t len = LD32(rows + 8 * i), dt = LD32(rows + 8 * i + 4); for (uint32_t j = 0; j < len; j++) rfree(dt + 16 * j); gfree(dt); }
            gfree(rows); gfree(b);
        }
    }
    rfresh(p);
}
static void rraw(uint32_t p, double d) { ST64(p, DQ(d)); ST32(p + 8, 0); ST32(p + 12, K_REAL); }
static void rrawStr(uint32_t p, const std::string& s) {
    uint32_t d = galloc((uint32_t)s.size() + 1); memcpy(P(d), s.c_str(), s.size() + 1);
    uint32_t b = galloc(12); ST32(b, d); ST32(b + 4, 1); ST32(b + 8, (uint32_t)s.size());
    ST32(p, b); ST32(p + 4, 0); ST32(p + 8, 0); ST32(p + 12, K_STRING);
}
static void rretain(uint32_t s) {
    uint32_t k = rkind(s), b = LD32(s); if (!b) return;
    if (k == K_STRING) ST32(b + 4, LD32(b + 4) + 1);
    else if (k == K_ARRAY) { ST32(b, LD32(b) + 1); if (!LD32(b + 8)) ST32(b + 8, s); }
}
static void rcopy(uint32_t d, uint32_t s, bool libre = true) { if (d == s) return; rretain(s); uint64_t a = LD64(s), b = LD64(s + 8); if (libre) rfree(d); ST64(d, a); ST64(d + 8, b); }
static double rreal(uint32_t p) {
    switch (rkind(p)) {
    case K_REAL: case K_BOOL: return QD(LD64(p));
    case K_INT32: return (int32_t)LD32(p);
    case K_INT64: return (double)(int64_t)LD64(p);
    case K_PTR: case K_OBJ: return LD32(p);
    case K_STRING: return LD32(p) ? atof(P(LD32(LD32(p)))) : 0;
    case K_UNDEF: case K_UNSET: warn1("valor sin definir usado como numero"); return 0;
    default: warn1("tipo " + std::to_string(rkind(p)) + " usado como numero"); return 0;
    }
}
static const char* cstr(uint32_t p) { uint32_t b = LD32(p); return b && LD32(b) ? P(LD32(b)) : ""; }   // texto de un RValue de tipo texto, sin copiarlo
static std::string rstr(uint32_t p) {
    uint32_t b = LD32(p), k = rkind(p);
    if (k == K_STRING) return b ? gstr(LD32(b)) : std::string();
    if (k == K_UNDEF || k == K_UNSET) return "undefined";
    return Value(rreal(p)).toString();
}
static Value toValue(uint32_t p) {
    switch (rkind(p)) {
    case K_STRING: return Value::str(rstr(p));
    case K_UNDEF: case K_UNSET: return Value::undef();
    case K_ARRAY: {
        Value v = Value::newArr(); uint32_t b = LD32(p); if (!b) return v;
        uint32_t n = LD32(b + 16), rows = LD32(b + 4); v.a->rows.resize(n);
        for (uint32_t i = 0; i < n; i++) { uint32_t len = LD32(rows + 8 * i), dt = LD32(rows + 8 * i + 4); for (uint32_t j = 0; j < len; j++) v.a->rows[i].push_back(toValue(dt + 16 * j)); }
        return v; }
    default: return Value(rreal(p));
    }
}
static uint32_t newArr(uint32_t owner) { uint32_t a = galloc(20); ST32(a, 1); ST32(a + 8, owner); return a; }
static uint32_t arrLval(uint32_t v, int idx) {
    if (idx < 0) { warn1("indice de array negativo"); idx = 0; }
    int row = idx / 32000, col = idx % 32000; uint32_t a = LD32(v);
    if (rkind(v) != K_ARRAY || !a) { rfree(v); a = newArr(v); ST32(v, a); ST32(v + 12, K_ARRAY); }
    else if (LD32(a + 8) != v && LD32(a) > 1) {   // copia al escribir
        uint32_t n = LD32(a + 16), rows = LD32(a + 4), b = newArr(v), nr = n ? galloc(8 * n) : 0; ST32(b + 4, nr); ST32(b + 16, n);
        for (uint32_t i = 0; i < n; i++) {
            uint32_t len = LD32(rows + 8 * i), dt = LD32(rows + 8 * i + 4), nd = len ? galloc(16 * len) : 0;
            for (uint32_t j = 0; j < len; j++) { rretain(dt + 16 * j); memcpy(P(nd + 16 * j), P(dt + 16 * j), 16); }
            ST32(nr + 8 * i, len); ST32(nr + 8 * i + 4, nd);
        }
        ST32(a, LD32(a) - 1); ST32(v, b); a = b;
    } else ST32(a + 8, v);
    uint32_t n = LD32(a + 16), rows = LD32(a + 4);
    if ((uint32_t)row >= n) {
        if (!rows || gcap(rows) < 8u * (row + 1)) { uint32_t nr = galloc(8 * (row + 1)); if (rows) { memcpy(P(nr), P(rows), 8 * n); gfree(rows); } rows = nr; ST32(a + 4, rows); }
        for (uint32_t i = n; i <= (uint32_t)row; i++) ST64(rows + 8 * i, 0);
        ST32(a + 16, row + 1);
    }
    uint32_t h = rows + 8 * row, len = LD32(h), dt = LD32(h + 4);
    if ((uint32_t)col >= len) {
        if (!dt || gcap(dt) < 16u * (col + 1)) {
            uint32_t nd = galloc(16 * (col + 1));
            if (dt) {
                memcpy(P(nd), P(dt), 16 * len);   // los arrays anidados apuntan a su casilla: corregirla
                for (uint32_t j = 0; j < len; j++) if (rkind(nd + 16 * j) == K_ARRAY) { uint32_t q = LD32(nd + 16 * j); if (q && LD32(q + 8) == dt + 16 * j) ST32(q + 8, nd + 16 * j); }
                gfree(dt);
            }
            dt = nd; ST32(h + 4, dt);
        }
        for (uint32_t j = len; j <= (uint32_t)col; j++) rraw(dt + 16 * j, 0);
        ST32(h, col + 1);
    }
    return dt + 16 * col;
}
static uint32_t gZero;
static std::string cadena();
static uint32_t arrGet(uint32_t v, int idx) {
    uint32_t a = LD32(v); if (rkind(v) != K_ARRAY || !a) { if (idx == 0) return v; warn1("lectura con indice de algo que no es un array en " + cadena()); return gZero; }
    int row = idx / 32000, col = idx % 32000; if (idx < 0 || (uint32_t)row >= LD32(a + 16)) { warn1("lectura fuera del array en " + cadena()); return gZero; }
    uint32_t h = LD32(a + 4) + 8 * row; if ((uint32_t)col >= LD32(h)) { warn1("lectura fuera del array en " + cadena()); return gZero; }
    return LD32(h + 4) + 16 * col;
}
static void fromValue(uint32_t p, const Value& v) {   // sin liberar lo anterior
    if (v.isStr()) rrawStr(p, v.toString());
    else if (v.isUndef()) rfresh(p);
    else if (v.isArr()) {
        rfresh(p); ST32(p, newArr(p)); ST32(p + 12, K_ARRAY); auto& r = v.a->rows;
        for (size_t i = 0; i < r.size(); i++) for (size_t j = 0; j < r[i].size(); j++) { uint32_t e = arrLval(p, (int)(i * 32000 + j)); fromValue(e, r[i][j]); }
    } else rraw(p, v.num());
}

// ---- instancias
#define MAGIC_GETREF 0x03ff8000u
static uint32_t gVtable, gGlobalBlk; static std::vector<uint32_t> gGlobalSlots, gOrphan;
struct Lay { std::vector<uint16_t> pos; uint32_t n = 0; };   // casilla -> posicion + 1, por objeto
static std::vector<Lay> gLay;
static std::vector<Instance*> gHost{nullptr}; static std::vector<uint32_t> gHostFree;
static inline Lay& layOf(const Instance* i) { size_t o = (size_t)(i->obj + 1); if (o >= gLay.size()) gLay.resize(o + 64); return gLay[o]; }
static Instance* hostOf(uint32_t g) { if (!g || g == gGlobalBlk) return nullptr; uint32_t k = LD32(g + 12); return k < gHost.size() ? gHost[k] : nullptr; }
// ---- tablas directas: el codigo del juego mira [objeto + 4]; si hay una tabla (16 bytes por casilla) lee y escribe la
// variable sin llamar al motor. La tienen siempre las globales y, desde los 30 fotogramas de vida, las instancias (montarla y
// limpiarla cuesta: a las fugaces no les compensa). Las apaga VS_DIRECTA=0 o save/sinrapidas.
bool gDirecta = true;
static const uint32_t NCAS = 3100, PASO = NCAS * 16 + 224;   // el paso no es multiplo de 4 KB: que las casillas iguales no choquen en la cache
static const int MAXTAB = 300;                               // ~15 MB del monton del invitado, que ya esta reservado
static std::vector<uint32_t> gTabLibre; static int gTabN = 0, gTabUso = 0, gTabMax = 0; static std::vector<uint8_t> gEdad;
static uint32_t tablaNueva() {
    if (!gTabLibre.empty()) { uint32_t t = gTabLibre.back(); gTabLibre.pop_back(); return t; }
    if (gTabN >= MAXTAB || gHeapTop + PASO + 0x800000u > ARENA + ARENA_SIZE) return 0;   // deja siempre 8 MB para lo demas
    uint32_t t = gHeapTop; gHeapTop += PASO; gTabN++; for (uint32_t s = 0; s < NCAS; s++) rfresh(t + 16 * s); return t;
}
static void tablaSuelta(uint32_t yy) {   // deja todas las casillas sin definir y la guarda para otra instancia
    uint32_t t = LD32(yy + 4); if (!t) return;
    for (uint32_t s = 0; s < NCAS; s++) { if (!(s & 3)) __builtin_prefetch(P(t + 16 * s + 256)); if (rkind(t + 16 * s) != K_UNDEF) rfree(t + 16 * s); }   // 50 KB: sin adelantar la lectura, cada linea espera a la RAM
    ST32(yy + 4, 0); gTabLibre.push_back(t); gTabUso--;
}
static void casillaMueve(uint32_t d, uint32_t o) {   // un array recuerda la casilla que lo posee
    uint64_t a = LD64(o), b = LD64(o + 8); ST64(d, a); ST64(d + 8, b);
    if (rkind(d) == K_ARRAY && LD32(d) && LD32(LD32(d) + 8) == o) ST32(LD32(d) + 8, d);
    gfree(o);
}
void yycTablas(Game& g) {   // al empezar cada paso, sin codigo del juego en marcha
    if (!gDirecta) return; int cupo = 6;
    for (auto& p : g.insts) {
        Instance* i = p.get(); if (!i || !i->alive || !i->yy || LD32(i->yy + 4)) continue;
        uint32_t k = LD32(i->yy + 12); if (k >= gEdad.size()) gEdad.resize(k + 64, 0);
        if (gEdad[k] < 30) { gEdad[k]++; continue; }
        if (!cupo) continue; uint32_t t = tablaNueva(); if (!t) return; cupo--;
        const Lay& L = layOf(i);
        for (uint32_t s = 0; s < L.pos.size() && s < NCAS; s++) { uint32_t q = L.pos[s]; if (q && q <= i->yyslots.size() && i->yyslots[q - 1]) { casillaMueve(t + 16 * s, i->yyslots[q - 1]); i->yyslots[q - 1] = 0; } }
        i->yyslots.clear(); ST32(i->yy + 4, t); gTabMax = std::max(gTabMax, ++gTabUso);
    }
}
void yycAttach(Game&, Instance* i) {
    if (i->yy) return;
    uint32_t b = galloc(112), k; ST32(b, gVtable);
    if (!gHostFree.empty()) { k = gHostFree.back(); gHostFree.pop_back(); gHost[k] = i; } else { k = (uint32_t)gHost.size(); gHost.push_back(i); }
    ST32(b + 12, k); i->yy = b; if (k < gEdad.size()) gEdad[k] = 0;
}
void yycDetach(Game&, Instance* i) {
    if (i->yy) tablaSuelta(i->yy);
    for (uint32_t a : i->yyslots) if (a) { rfree(a); gfree(a); }
    i->yyslots.clear();
    if (i->yy) { uint32_t k = LD32(i->yy + 12); gHost[k] = nullptr; gHostFree.push_back(k); gfree(i->yy); i->yy = 0; }
}
static uint32_t guestOf(Instance* i) { if (!i) return 0; if (!i->yy) yycAttach(*G, i); return i->yy; }
static std::vector<std::string> gVarName;
static uint32_t newSlot() { uint32_t q = galloc(16); ST32(q + 12, K_UNDEF); return q; }
static uint32_t varRef(uint32_t o, uint32_t slot) {
    if (slot > 60000) { warn1("casilla fuera de rango en " + cadena()); slot = 0; }
    if (o) if (uint32_t t = LD32(o + 4)) return t + 16 * std::min(slot, NCAS - 1);
    std::vector<uint32_t>* v;
    if (o == gGlobalBlk) v = &gGlobalSlots;
    else if (Instance* i = hostOf(o)) {
        Lay& L = layOf(i); if (slot >= L.pos.size()) L.pos.resize(slot + 64, 0);
        uint32_t p = L.pos[slot]; if (!p) p = L.pos[slot] = (uint16_t)++L.n;
        auto& s = i->yyslots; if (p > s.size()) s.resize(L.n, 0);
        if (!s[p - 1]) s[p - 1] = newSlot();
        return s[p - 1];
    } else { warn1("variable de una instancia inexistente en " + cadena()); v = &gOrphan; }
    if (slot >= v->size()) v->resize(slot + 64, 0);
    if (!(*v)[slot]) (*v)[slot] = newSlot();
    return (*v)[slot];
}
static uint32_t slotPeek(const Instance* i, uint32_t s) { if (i->yy) if (uint32_t t = LD32(i->yy + 4)) return s < NCAS && rkind(t + 16 * s) != K_UNDEF ? t + 16 * s : 0; const Lay& L = layOf(i); uint32_t p = s < L.pos.size() ? L.pos[s] : 0; return p && p <= i->yyslots.size() ? i->yyslots[p - 1] : 0; }

// ---- CPU y llamadas
#define ARG(i) LD32(c->r[4] + 4 + 4 * (i))
#define DARG(i) QD(LD64(c->r[4] + 4 + 4 * (i)))
static inline void ret32(CPU* c, uint32_t v) { c->r[0] = v; c->r[4] += 4; }
static inline void retD(CPU* c, double d) { F87 t = {d, 0, 0, 1}; st_push(c, t); c->r[4] += 4; }
#ifdef VS_DIRECTO
#define XL_PILA dx_pila
#else
#define XL_PILA STACKTOP
#endif
static CPU gCpu[48]; static int gDepth = 0; static std::vector<int> gFnStack; static const char* gImp = ""; static const char* gLast = "";
struct Cx { Instance *self, *other; }; static std::vector<Cx> gCtx;
static std::string cadena() { std::string s; for (int f : gFnStack) { if (!s.empty()) s += " > "; s += XL_NAME[f]; } return s; }
static uint32_t runFn(int fn, const uint32_t* a, int n) {
#ifndef __vita__
    { static const char* av = getenv("VS_AVISA_FN"); static long nAv = 0; static int desde = getenv("VS_AVISA_DESDE") ? atoi(getenv("VS_AVISA_DESDE")) : 0; if (av && G && G->frame >= desde && strstr(XL_NAME[fn], av) && nAv++ < 400) logf("[avisafn] f%d %s%c", G ? G->frame : -1, XL_NAME[fn], 10); }
#endif
    if (gDepth >= 48) { warn1("demasiadas llamadas anidadas"); return 0; }
    CPU& c = gCpu[gDepth]; memset(&c, 0, sizeof c); c.fcw = 0x27f; c.budget = 20000000;
    uint32_t esp = gDepth ? gCpu[gDepth - 1].r[4] - 256 : XL_PILA; esp = (esp - 4 * n) & ~15u;
    for (int k = 0; k < n; k++) ST32(esp + 4 * k, a[k]);
    esp -= 4; ST32(esp, 0xDEAD0000u); c.r[4] = esp; gFnStack.push_back(fn);
    if (!gDepth) {
        static size_t ev, cx; ev = G->evStack.size(); cx = gCtx.size(); int st = setjmp(gfault);
        if (st) {
            logf("[yyc] FALLO %d (direccion %08x) en %s; capa %s; ultima %s\n", st, gfault_addr, cadena().c_str(), gImp, gLast);
            gDepth = 0; gFnStack.clear(); G->evStack.resize(ev); gCtx.resize(cx); gImp = ""; return 0;
        }
    }
    gDepth++; XL_FN[fn](&c); gDepth--; gFnStack.pop_back(); return c.r[0];
}
#ifdef VS_DIRECTO   // tools/directo/puente.h
extern "C" uint32_t xl_getref(uint32_t obj, uint32_t arg) { return varRef(obj, arg); }
extern "C" void xl_marca(uint32_t esp) { if (gDepth) gCpu[gDepth - 1].r[4] = esp; }
#endif
extern "C" void CALLI(CPU* c, uint32_t t) {
    if (t == MAGIC_GETREF) { c->r[0] = varRef(c->r[1], LD32(c->r[4] + 4)); c->r[4] += 8; return; }   // thiscall: quita su argumento
    gfault_addr = t; warn1("llamada indirecta desconocida"); FAULT(12);
}
extern "C" void xl_abi(uint32_t s) { char b[64]; snprintf(b, sizeof b, "registro conservado cambiado tras la llamada de %x", s); warn1(b); }
extern "C" { int xl_rapidas = 1, xr_dentro = 0; unsigned xl_rap_n[2]; void xl_rap_mal(uint32_t f) { char b[64]; snprintf(b, sizeof b, "ATAJO DISTINTO en %x", f); warn1(b); } }   // xl_rapidas.h
extern "C" void falta(const char* n) { warn1(std::string("falta en la capa: ") + n); FAULT(20); }
#ifdef __vita__
#define CUENTA(n)
#else   // YYC_CUENTA=fotograma (PC): cuantas veces se llama a cada funcion del motor original en ese fotograma
static std::unordered_map<std::string, int> gCuenta; static int gCuentaF = getenv("YYC_CUENTA") ? atoi(getenv("YYC_CUENTA")) : -1;
#define CUENTA(n) if (gCuentaF >= 0 && G && G->frame == gCuentaF) gCuenta[std::string(#n) + " en " + (gFnStack.empty() ? "?" : XL_NAME[gFnStack.back()])]++;
#endif
#define IMPL(n) static void B_##n(CPU* c); extern "C" void IMP_##n(CPU* c) { CUENTA(n) const char* s = gImp; gImp = #n; B_##n(c); gImp = s; } static void B_##n(CPU* c)

// ---- valores
IMPL(E4048e0) { rfree(ARG(0)); ret32(c, 0); }
IMPL(Ed377b0) { retD(c, rreal(ARG(0))); }
IMPL(Ed35fa0) { uint32_t p = ARG(0); ret32(c, rkind(p) == K_UNDEF ? 0 : rreal(p) > 0.5); }
IMPL(Ed37310) { uint32_t p = ARG(0), k = rkind(p); ret32(c, k == K_INT32 || k == K_INT64 ? LD32(p) : cvtt_d(rreal(p))); }
IMPL(Ed37410) { uint32_t p = ARG(0); int64_t v = rkind(p) == K_INT64 ? (int64_t)LD64(p) : (int64_t)rreal(p); c->r[2] = (uint32_t)((uint64_t)v >> 32); ret32(c, (uint32_t)v); }
IMPL(Ed35480) { uint32_t p = ARG(0); rrawStr(p, gstr(ARG(1))); ret32(c, p); }
IMPL(Ed349f0) { uint32_t p = ARG(0); std::string s = gstr(ARG(1)); rfree(p); rrawStr(p, s); ret32(c, p); }
IMPL(Ed34cb0) { std::string s = gstr(ARG(0)) + gstr(ARG(1)); uint32_t d = galloc((uint32_t)s.size() + 1); memcpy(P(d), s.c_str(), s.size() + 1); ret32(c, d); }
IMPL(Ed38bf0) { gfree(ARG(0)); ret32(c, 0); }
IMPL(Ed388d0) { ret32(c, galloc(ARG(0))); }
IMPL(Ed4d880) { ret32(c, 0); }
IMPL(Ed2f5a0) { ret32(c, 0); }
IMPL(Ed35c50) { ret32(c, arrLval(ARG(0), (int)ARG(1))); }
IMPL(Ed46ca0) {
    uint32_t a = ARG(0), b = ARG(1), ka = rkind(a), kb = rkind(b); double eps = DARG(2); int r;
    if (ka == K_STRING && kb == K_STRING) { int s = strcmp(cstr(a), cstr(b)); r = s < 0 ? -1 : s > 0; }
    else if (ka == K_UNDEF && kb == K_UNDEF) r = 0;
    else if (ka == K_STRING || kb == K_STRING || ka == K_UNDEF || kb == K_UNDEF) r = -2;
    else { double d = rreal(a) - rreal(b); r = std::fabs(d) <= eps ? 0 : d < 0 ? -1 : 1; }
    ret32(c, (uint32_t)r);
}
IMPL(Ed38130) {   // valor -> texto: (char** actual, char** base, int* tamano, RValue*)
    uint32_t pc = ARG(0), pb = ARG(1), pn = ARG(2); std::string s = rstr(ARG(3)); uint32_t cur = LD32(pc), base = LD32(pb), used = cur - base, need = used + (uint32_t)s.size() + 1;
    if (need > LD32(pn)) { uint32_t nb = galloc(need * 2); memcpy(P(nb), P(base), used); gfree(base); ST32(pb, nb); ST32(pn, need * 2); cur = nb + used; }
    memcpy(P(cur), s.c_str(), s.size() + 1); ST32(pc, cur + (uint32_t)s.size()); ret32(c, 0);
}
IMPL(Ed388f0) { uint32_t p = ARG(0); int k = (int)rreal(p); std::string s = rstr(ARG(1)), r; while (k-- > 0) r += s; rfree(p); rrawStr(p, r); ret32(c, 0); }   // numero * texto
IMPL(Ed11330) { c->r[4] = c->r[4] + 4 - c->r[0]; }   // _chkstk: reserva eax bytes de pila
IMPL(Ed11280) { int64_t a = (int64_t)LD64(c->r[4] + 4), b = (int64_t)LD64(c->r[4] + 12); int64_t q = b ? a / b : 0; c->r[0] = (uint32_t)q; c->r[2] = (uint32_t)((uint64_t)q >> 32); c->r[4] += 20; }
IMPL(Ef81ba3) { int a = (int)ARG(0), b = (int)ARG(1); if (!b) b = 1; c->r[2] = (uint32_t)(a % b); ret32(c, (uint32_t)(a / b)); }
IMPL(Ef81cc0) { retD(c, std::fmod(DARG(0), DARG(2))); }
IMPL(Ef7e670) { memmove(P(ARG(0)), P(ARG(1)), ARG(2)); ret32(c, ARG(0)); }
IMPL(Ef81bc0) { strcat(P(ARG(0)), P(ARG(1))); ret32(c, ARG(0)); }
IMPL(Ed34c00) { warn1("error del juego: " + gstr(ARG(0)) + " en " + cadena()); ret32(c, 0); }
IMPL(Ed664f0) { logf("[juego] %s\n", rstr(ARG(0)).c_str()); ret32(c, 0); }

// ---- variables
int momoSurfNew(int w, int h);
int builtinVarByName(const std::string& n);
static std::vector<std::string> gBName; static std::vector<int> gBv;
#define SIN_IDX ((int)0x80000000)
static std::string nombreVar(int id) { if (id >= 100000) return id - 100000 < (int)gVarName.size() ? gVarName[id - 100000] : "?"; return id >= 0 && id < (int)gBName.size() ? gBName[id] : "?"; }
static void getVar(Instance* i, uint32_t gi, int id, int idx, uint32_t out) {   // out sin liberar
    if (id >= 10000) { uint32_t s = varRef(gi, (uint32_t)(id - 100000)); if (idx != SIN_IDX) s = arrGet(s, idx); rcopy(out, s, false); return; }
    int bv = id >= 0 && id < (int)gBv.size() ? gBv[id] : 0;
    if (gDirecta && i && idx == SIN_IDX && (bv == BV_X || bv == BV_Y)) { rraw(out, bv == BV_X ? i->x : i->y); return; }   // x, y: las mas leidas (enemigos)
    if (bv) { Value v; if (!G->getBuiltin(bv, i, idx == SIN_IDX ? -1 : idx, v)) v = Value(0.0); fromValue(out, v); return; }
    static int idCam = -2; if (idCam == -2) { idCam = -1; for (int k = 0; k < (int)gBName.size(); k++) if (gBName[k] == "view_camera") idCam = k; }
    if (id == idCam) { rraw(out, idx == SIN_IDX ? 0 : idx); return; }   // sin comparar textos (~230 por fotograma)
    std::string n = nombreVar(id); double r = 0;
    if (n == "view_camera") r = idx == SIN_IDX ? 0 : idx;
    else if (n == "view_surface_id") r = -1;
    else if (n == "os_type" || n == "display_aa") r = 0;
    else if (n == "sprite_xoffset" || n == "sprite_yoffset") { const RSprite* s = i && i->sprite >= 0 && i->sprite < (int)G->sprites.size() ? &G->sprites[i->sprite] : nullptr; r = !s ? 0 : n == "sprite_xoffset" ? s->ox * i->xscale : s->oy * i->yscale; }
    else warn1("variable integrada no soportada: " + n);
    rraw(out, r);
}
static void setVar(Instance* i, uint32_t gi, int id, int idx, uint32_t in) {
    if (id >= 10000) { uint32_t s = varRef(gi, (uint32_t)(id - 100000)); if (idx != SIN_IDX) s = arrLval(s, idx); rcopy(s, in); return; }
    int bv = id >= 0 && id < (int)gBv.size() ? gBv[id] : 0; if (!bv) { warn1("escritura no soportada: " + nombreVar(id)); return; }
    G->setBuiltin(bv, i, idx == SIN_IDX ? -1 : idx, toValue(in));
}
static void targets(int t, std::vector<Instance*>& o) {
    o.clear();
    if (t == -1) { if (!gCtx.empty() && gCtx.back().self) o.push_back(gCtx.back().self); }
    else if (t == -2) { if (!gCtx.empty() && gCtx.back().other) o.push_back(gCtx.back().other); }
    else if (t == -3) { for (auto& p : G->insts) if (p->alive) o.push_back(p.get()); }
    else if (t >= 100000) { if (Instance* i = G->findInstance(t)) o.push_back(i); }
    else if (t >= 0 && t < (int)G->d.objects.size()) for (Instance* p : G->instancesOf(t)) if (p->alive) o.push_back(p);
}
int puntoEnObjeto(Game& g, const Instance* self, int t, double px, double py, bool prec, bool notme);   // runtime.cpp
double lunaCasillaEn(const Value& el, double x, double y);   // fn_luna.cpp
int gPuntos = 1; static long gPuntosN = 0, gPuntosMal = 0;   // consultas directas (VS_PUNTOS=0 o save/sinrapidas: como antes; 2: comprobar)
bool gPuente = true;   // puente rapido: sin listas en memoria en cada llamada (VS_PUENTE=0 o save/sinrapidas: como antes)
static Instance* primero(int t) {   // la primera de targets(t)
    if (t == -1) return gCtx.empty() ? nullptr : gCtx.back().self;
    if (t == -2) return gCtx.empty() ? nullptr : gCtx.back().other;
    if (t == -3) { for (auto& p : G->insts) if (p->alive) return p.get(); return nullptr; }
    if (t >= 100000) return G->findInstance(t);
    if (t >= 0 && t < (int)G->d.objects.size()) for (Instance* p : G->instancesOf(t)) if (p->alive) return p;
    return nullptr;
}
static void getT(CPU* c, int off) {
    int t = (int)ARG(0), id = (int)ARG(1) + off, idx = (int)ARG(2); uint32_t out = ARG(3); rfresh(out);
#ifndef __vita__
    if (gCuentaF >= 0 && G && G->frame == gCuentaF) gCuenta["getT objetivo " + std::to_string(t < 0 || t >= 100000 ? t : -9) + (idx == SIN_IDX ? "" : " con indice")]++;
#endif
    if (t == -5) { getVar(nullptr, gGlobalBlk, id, idx, out); ret32(c, 1); return; }
    if (gPuente) if (Instance* i = primero(t)) {
        uint32_t g = guestOf(i), tb = g ? LD32(g + 4) : 0, sl = (uint32_t)(id - 100000);   // tabla directa: copia sin pasar por getVar (como XI_Ed1a3a0)
        if (tb && sl < NCAS && idx == SIN_IDX) { uint32_t q = tb + 16 * sl, k = rkind(q); if (k == K_REAL || k == K_UNDEF || k == K_INT32 || k == K_INT64 || k == K_BOOL) { ST64(out, LD64(q)); ST64(out + 8, LD64(q + 8)); ret32(c, 1); return; } }
        getVar(i, g, id, idx, out); ret32(c, 1); return; }
    std::vector<Instance*> v; targets(t, v);
    if (v.empty()) { warn1("lectura de " + nombreVar(id) + " sin instancia (" + (t >= 0 && t < (int)G->d.objects.size() ? G->d.objects[t].name : std::to_string(t)) + ") en " + cadena()); rraw(out, 0); ret32(c, 0); return; }
    getVar(v[0], guestOf(v[0]), id, idx, out); ret32(c, 1);
}
static void setT(CPU* c, int off) {
    int t = (int)ARG(0), id = (int)ARG(1) + off, idx = (int)ARG(2); uint32_t in = ARG(3);
    if (t == -5) { setVar(nullptr, gGlobalBlk, id, idx, in); ret32(c, 1); return; }
    if (gPuente && (t == -1 || t == -2 || t >= 100000)) { if (Instance* i = primero(t)) setVar(i, guestOf(i), id, idx, in); ret32(c, 1); return; }
    std::vector<Instance*> v; targets(t, v); for (Instance* i : v) setVar(i, guestOf(i), id, idx, in);
    ret32(c, 1);
}
IMPL(Ed1a3a0) { uint32_t g = ARG(0), out = ARG(3);
#ifndef __vita__
    if (gCuentaF >= 0 && G && G->frame == gCuentaF) { uint32_t sl = ARG(1) - 100000u, t = g ? LD32(g + 4) : 0; gCuenta[std::string("getVar lento: ") + (!g ? "sin objeto" : !t ? std::string("sin tabla ") + (hostOf(g) ? G->d.objects[hostOf(g)->obj].name : g == gGlobalBlk ? "global" : "?") : sl >= NCAS ? "integrada " + nombreVar((int)ARG(1)) : ARG(2) != 0x80000000u ? "con indice" : "tipo " + std::to_string(rkind(t + 16 * sl)))]++; }
#endif
    rfresh(out); getVar(hostOf(g), g, (int)ARG(1), (int)ARG(2), out); ret32(c, 1); }
IMPL(Ed1af30) { uint32_t g = ARG(0); setVar(hostOf(g), g, (int)ARG(1), (int)ARG(2), ARG(3)); ret32(c, 1); }
IMPL(Ed34fb0) { getT(c, 0); }
IMPL(Ed1acc0) { setT(c, 0); }
IMPL(Ed1afb0) { getT(c, 100000); }
IMPL(Ed1b1b0) { setT(c, 100000); }

// ---- with
IMPL(Ed35050) {
    uint32_t it = ARG(0), ps = ARG(1), po = ARG(2); int t = (int)ARG(3); uint32_t os = LD32(ps), oo = LD32(po);
    ST32(it, os); ST32(it + 4, oo); ST32(it + 8, 0); ST32(it + 12, 0); std::vector<Instance*> v;
#ifndef __vita__
    if (gCuentaF >= 0 && G && G->frame == gCuentaF) gCuenta["with " + (t >= 0 && t < (int)G->d.objects.size() ? G->d.objects[t].name : std::to_string(t)) + " en " + (gFnStack.empty() ? "?" : XL_NAME[gFnStack.back()])]++;
#endif
    if (t == -1) { Instance* s = hostOf(os); if (s && s->alive) v.push_back(s); }
    else if (t == -2) { Instance* o = hostOf(oo); if (o && o->alive) v.push_back(o); }
    else targets(t, v);
    if (v.empty()) { ret32(c, 0); return; }
    uint32_t n = (uint32_t)v.size(), l = galloc(4 * (n + 1)); ST32(l, 0); for (uint32_t k = 0; k < n; k++) ST32(l + 4 * (n - k), guestOf(v[k]));
    ST32(it + 8, l); ST32(it + 12, l + 4 * n); ST32(ps, LD32(l + 4 * n)); ST32(po, os); ret32(c, n);
}
IMPL(Ed35390) {
    uint32_t it = ARG(0), ps = ARG(1); if (!LD32(it + 8)) { ret32(c, 0); return; }
    for (;;) {
        uint32_t q = LD32(it + 12) - 4; ST32(it + 12, q); uint32_t g = LD32(q); if (!g) { ret32(c, 0); return; }
        Instance* h = hostOf(g); if (h && h->alive) { ST32(ps, g); ret32(c, 1); return; }
    }
}
IMPL(Ed34f80) { uint32_t it = ARG(0); if (LD32(it + 8)) { gfree(LD32(it + 8)); ST32(it + 8, 0); } ST32(ARG(1), LD32(it)); ST32(ARG(2), LD32(it + 4)); ret32(c, 0); }

// ---- funciones integradas
static BuiltinFn findBuiltin(const std::string& n) {
    auto& reg = builtinRegistry(); auto it = reg.find(n); if (it != reg.end()) return it->second;
    std::string a = n; size_t p; if ((p = a.find("colour")) != std::string::npos) a.replace(p, 6, "color"); else if ((p = a.find("color")) != std::string::npos) a.replace(p, 5, "colour");
    it = reg.find(a); return it != reg.end() ? it->second : nullptr;
}
static std::unordered_map<std::string, int> gFnByName, gSlotByName;
static std::vector<std::string> gLName; static std::vector<BuiltinFn> gLFn; static std::vector<int> gLKind;   // 1 length_1d, 2 height_2d, 3 NewGMLArray, 4 variables por nombre
static std::unordered_map<std::string, std::pair<double, int>> gBPerf;   // tiempo y llamadas de cada funcion integrada (gYycPerf)
static Value callB(const char* n, BuiltinFn f, Instance* s, Instance* o, std::vector<Value>& a) {
    gLast = n; if (!f) { warn1(std::string("falta la funcion integrada ") + n); return Value(0.0); }
    static const char* lf = getenv("YYC_LOGFN"); Ctx cx{s, o ? o : s}; gCtx.push_back({s, o});
    const bool medB = gYycPerf && (gYycLentoUs == 2 || gYycLentoUs >= 1000); const double t0 = medB ? momoNowUs() : 0; Value r = f(*G, cx, a.data(), (int)a.size()); gCtx.pop_back();
    if (medB) { auto& q = gBPerf[n]; q.first += momoNowUs() - t0; q.second++; }
    if (lf && strstr((std::string(",") + lf + ",").c_str(), (std::string(",") + n + ",").c_str())) { std::string t; for (auto& v : a) t += v.toString() + ", "; logf("[fn] f%d %s(%s) = %s  en %s\n", G->frame, n, t.c_str(), r.toString().c_str(), cadena().c_str()); }
    return r;
}
static Value porNombre(const std::string& n, const std::vector<Value>& a) {   // variable_instance_* y variable_global_*
    const bool gl = n.find("global") != std::string::npos, ex = n.find("exists") != std::string::npos; size_t k = gl ? 0 : 1; if (a.size() <= k) return Value(0.0);
    std::string nm = a[k].toString(); auto it = gSlotByName.find(nm); uint32_t o = gGlobalBlk; Instance* in = nullptr;
    if (!gl) { std::vector<Instance*> v; targets(a[0].ival(), v); if (v.empty()) return ex ? Value(0.0) : Value::undef(); in = v[0]; o = guestOf(in); }
    if (ex) {
        if (it == gSlotByName.end()) return Value(in && builtinVarByName(nm) ? 1.0 : 0.0);
        uint32_t s = gl ? ((size_t)it->second < gGlobalSlots.size() ? gGlobalSlots[it->second] : 0) : slotPeek(in, it->second); return Value(s && rkind(s) != K_UNDEF ? 1.0 : 0.0);
    }
    if (it == gSlotByName.end()) { if (in) if (int bv = builtinVarByName(nm)) { Value v; G->getBuiltin(bv, in, -1, v); return v; } warn1("variable por nombre desconocida: " + nm); return Value::undef(); }
    uint32_t s = varRef(o, it->second); if (n.find("_get") != std::string::npos) return toValue(s);
    rfree(s); fromValue(s, a[k + 1]); return Value(0.0);
}
static std::vector<Value> gPool[64]; static int gNivel = 0; struct Nivel { Nivel() { gNivel++; } ~Nivel() { gNivel--; } };
IMPL(Ed34d50) {   // (self, other, resultado, n, numero, RValue**)
    uint32_t res = ARG(2), args = ARG(5); int argc = (int)ARG(3), id = (int)ARG(4);
    if (id < 0 || id >= (int)gLName.size()) { warn1("funcion integrada desconocida"); ret32(c, res); return; }
    const int kd = gLKind[id];
#ifndef __vita__
    if (gCuentaF >= 0 && G->frame == gCuentaF) gCuenta["  " + gLName[id] + " en " + (gFnStack.empty() ? "?" : XL_NAME[gFnStack.back()])]++;
#endif
    if (kd == 1 || kd == 2) { uint32_t v = LD32(args), a = LD32(v); double n = 0; if (rkind(v) == K_ARRAY && a) { n = LD32(a + 16); if (kd == 1) n = n ? LD32(LD32(a + 4)) : 0; } rfree(res); rraw(res, n); ret32(c, res); return; }
    if (kd == 3) {
        uint32_t t = newSlot(); ST32(t, newArr(t)); ST32(t + 12, K_ARRAY); for (int k = 0; k < argc; k++) { uint32_t e = arrLval(t, k); rcopy(e, LD32(args + 4 * k)); }
        rfree(res); memcpy(P(res), P(t), 16); ST32(LD32(res) + 8, 0); gfree(t); ret32(c, res); return;
    }
    // string_length / string_char_at sobre la memoria del invitado: el cuadro de dialogo las llama ~3000 veces por
    // fotograma y por el camino general cada llamada copiaba el texto entero (mismo resultado: por bytes, como fn_core)
    static const bool sinRapido = getenv("YYC_SINRAPIDO"); if (!sinRapido && (kd == 5 || kd == 6) && argc >= 1 && rkind(LD32(args)) == K_STRING) {
        uint32_t sb = LD32(LD32(args)); const char* t = sb && LD32(sb) ? P(LD32(sb)) : "";
        if (kd == 5) { rfree(res); rraw(res, u8len(t)); ret32(c, res); return; }   // por caracteres UTF-8, como GameMaker 2
        if (argc >= 2) { int i = (int)rreal(LD32(args + 4)); const char* q = t; for (int k = 1; k < i && *q; k++) { q++; while (((uint8_t)*q & 0xC0) == 0x80) q++; }
            if (i >= 1 && (uint8_t)*q >= 0x80) { const char* e = q + 1; while (((uint8_t)*e & 0xC0) == 0x80) e++; rfree(res); rrawStr(res, std::string(q, e)); ret32(c, res); return; }
            uint8_t ch = i >= 1 ? (uint8_t)*q : 0; rfree(res);   // letras sueltas ya preparadas (no se liberan nunca)
            static uint32_t letra[256]; if (!letra[ch]) { uint32_t d = galloc(2); ST8(d, ch); uint32_t b = galloc(12); ST32(b, d); ST32(b + 4, 0x40000000u); ST32(b + 8, ch ? 1 : 0); letra[ch] = b; }
            ST32(letra[ch] + 4, LD32(letra[ch] + 4) + 1); ST32(res, letra[ch]); ST32(res + 4, 0); ST32(res + 8, 0); ST32(res + 12, K_STRING); ret32(c, res); return; }
    }
    // collision_point contra un objeto sin instancias: nadie (el jugador prueba ~20 objetos por punto, casi todos ausentes)
    if (kd == 7 && argc >= 3) { int t = (int)rreal(LD32(args + 8)); if (t >= 0 && t < (int)G->d.objects.size()) { bool hay = false; for (Instance* p : G->instancesOf(t)) if (p->alive) { hay = true; break; }
        if (!hay) { rfree(res); rraw(res, -4); ret32(c, res); return; } } }
    if ((kd == 8 || kd == 9) && argc >= 1) { const ViewState& v = G->views[std::clamp((int)rreal(LD32(args)), 0, 7)]; rfree(res); rraw(res, kd == 8 ? v.xview : v.yview); ret32(c, res); return; }
    // draw_line con numeros reales: directo a gfx::line, como VS_FN(draw_line) en fn_momo.cpp (el fondo de stage06 traza ~1080 por fotograma)
    if (gPuente && kd == 13 && argc >= 4) { uint32_t q[4]; bool ok = true; for (int k = 0; k < 4; k++) { q[k] = LD32(args + 4 * k); ok &= rkind(q[k]) == K_REAL; }
        if (ok) { gfx::line((float)rreal(q[0]), (float)rreal(q[1]), (float)rreal(q[2]), (float)rreal(q[3]), G->drawColour, G->drawColour, (float)G->drawAlpha, 1); rfree(res); rfresh(res); ret32(c, res); return; } }
    // collision_circle contra una instancia concreta (id), con numeros reales: los mismos pasos que VS_FN(collision_circle) sin preparar
    // los 6 argumentos. Los cuchillos (gml_Script_collision_c) la llaman con with(all) contra cada instancia de la sala: ~100 por cuchillo
    if (gPuntos && kd == 14 && argc == 6) { uint32_t q[6]; bool ok = true; for (int k = 0; k < 6; k++) { q[k] = LD32(args + 4 * k); ok &= rkind(q[k]) == K_REAL; }
        const double tt = ok ? rreal(q[3]) : 0; if (ok && tt >= 100000) {
            const double x = rreal(q[0]), y = rreal(q[1]), r = rreal(q[2]); const bool prec = rreal(q[4]) > 0.5, notme = rreal(q[5]) > 0.5; Instance* self = hostOf(ARG(0)); double found = -4;
            if (Instance* i = G->findInstance((int)tt)) if (!(notme && i == self) && G->maskOf(i) >= 0) { double l, t, rr, b; G->bbox(i, l, t, rr, b);
                const double dx = std::max({l - x, x - rr, 0.0}), dy = std::max({t - y, y - b, 0.0});
                if (dx * dx + dy * dy <= r * r && (!prec || G->rectInInstance(i, x - r, y - r, x + r, y + r, true))) found = i->id; }
            rfree(res); rraw(res, found); ret32(c, res); return; } }
    // consultas directas: misma respuesta que la funcion integrada, sin preparar argumentos ni recorrer instancia a instancia
    if (gPuntos) {
        if (kd == 7 && argc >= 5) { const int t = Value(rreal(LD32(args + 8))).ival(); if (t == -3 || (t >= 0 && t < (int)G->d.objects.size())) {
            const double px = rreal(LD32(args)), py = rreal(LD32(args + 4)); const bool prec = toValue(LD32(args + 12)).truthy(), nome = toValue(LD32(args + 16)).truthy(); const Instance* yo = hostOf(ARG(0));
            const int id2 = puntoEnObjeto(*G, yo, t, px, py, prec, nome);
            if (gPuntos == 2) {   // comprobacion contra el recorrido de siempre
                int de = -4; std::vector<Instance*> todas; if (t == -3) for (auto& p : G->insts) todas.push_back(p.get()); else todas = G->instancesOf(t);
                for (Instance* i : todas) if (i->alive && !(nome && i == yo) && (prec ? G->pointInInstance(i, px, py) : G->rectInInstance(i, px, py, px, py, false))) { de = i->id; break; }
                gPuntosN++; if (de != id2) { gPuntosMal++; warn1("PUNTO DISTINTO contra " + (t < 0 ? std::string("all") : G->d.objects[t].name) + " en " + cadena()); }
            }
            rfree(res); rraw(res, id2); ret32(c, res); return; } }
        if (kd == 10 && argc >= 1 && rkind(LD32(args)) == K_REAL) { const double v = std::floor(rreal(LD32(args))); rfree(res); rraw(res, v); ret32(c, res); return; }
        if (kd == 11 && argc >= 1 && rkind(LD32(args)) == K_REAL) { const int t = Value(rreal(LD32(args))).ival(); if (t >= 0) { const double v = t >= 100000 ? (G->findInstance(t) ? 1 : 0) : (G->firstOf(t) ? 1 : 0); rfree(res); rraw(res, v); ret32(c, res); return; } }
        if (kd == 12 && argc >= 3) { const double v = lunaCasillaEn(toValue(LD32(args)), rreal(LD32(args + 4)), rreal(LD32(args + 8))); rfree(res); rraw(res, v); ret32(c, res); return; }
    }
    // argumentos en vectores reutilizados (uno por nivel de anidamiento): antes un vector nuevo en cada llamada
    Instance *s = hostOf(ARG(0)), *o = hostOf(ARG(1));
    std::vector<Value>& av = gPool[gNivel & 63]; av.clear();
    for (int k = 0; k < argc; k++) av.push_back(toValue(LD32(args + 4 * k)));
    Nivel nivel_;
    Value r;
    if (kd == 4) { gCtx.push_back({s, o}); r = porNombre(gLName[id], av); gCtx.pop_back(); } else r = callB(gLName[id].c_str(), gLFn[id], s, o, av);
    rfree(res); fromValue(res, r); ret32(c, res);
}
// gml_Script_TestCollision recorre ~20 tipos de objeto por punto, casi todos sin nada ahi: una vuelta que no toca solo suma 1 al
// indice. Se avanza hasta el primero que toca (o el final) y esa vuelta la hace el codigo original. Lo engancha tools/mixta/rapidas.py
// al principio de cada vuelta (i, lista, x, y: RValue de sus variables). VS_SALTO=0 o save/sinrapidas: como antes; 2: comprobar.
int gSalto = 1; static long gSaltoN = 0, gSaltoMal = 0;
extern "C" void xl_colsalta(uint32_t vi, uint32_t va, uint32_t vx, uint32_t vy, uint32_t yo) {
    if (!gSalto || !gPuntos || rkind(vi) != K_REAL || rkind(vx) != K_REAL || rkind(vy) != K_REAL || rkind(va) != K_ARRAY) return;
    const uint32_t a = LD32(va); if (!a || !LD32(a + 16)) return;
    const uint32_t h = LD32(a + 4), n = LD32(h), e = LD32(h + 4); const double i0 = rreal(vi), x = rreal(vx), y = rreal(vy); const int no = (int)G->d.objects.size();
    if (!(i0 >= 0) || i0 != std::floor(i0) || i0 >= n) return;
    const Instance* s = hostOf(yo); uint32_t i = (uint32_t)i0;
    for (; i < n; i++) {
        const uint32_t q = e + 16 * i; if (rkind(q) != K_REAL) break;
        const int t = Value(rreal(q)).ival(); if (t < 0 || t >= no || puntoEnObjeto(*G, s, t, x, y, true, true) != -4) break;   // como el juego: precision exacta y sin contarse a si mismo
        if (gSalto == 2) { gSaltoN++; for (Instance* p : G->instancesOf(t)) if (p->alive && p != s && G->pointInInstance(p, x, y)) { gSaltoMal++; warn1("SALTO DISTINTO contra " + G->d.objects[t].name); break; } }
    }
    if (i != (uint32_t)i0) ST64(vi, DQ((double)i));
}
static void yyg(CPU* c, const char* gn, const char* sig, char rt, BuiltinFn& fn, bool& tr) {
    if (!tr) { fn = findBuiltin(gn); tr = true; }
    uint32_t off = c->r[4] + 4, res = 0; Instance *s = gCtx.empty() ? nullptr : gCtx.back().self, *o = gCtx.empty() ? nullptr : gCtx.back().other; std::vector<Value> propio; std::vector<Value>& av = gPuente ? gPool[gNivel & 63] : propio; av.clear(); Nivel nivel_; int argc = 0;
    for (const char* p = sig; *p; p++) switch (*p) {
        case 'S': s = hostOf(LD32(off)); off += 4; break;
        case 'O': o = hostOf(LD32(off)); off += 4; break;
        case 'i': av.push_back(Value((double)(int32_t)LD32(off))); off += 4; break;
        case 'L': av.push_back(Value((double)(int64_t)LD64(off))); off += 8; break;
        case 'b': av.push_back(Value((LD32(off) & 255) ? 1.0 : 0.0)); off += 4; break;
        case 'f': av.push_back(Value((double)BF(LD32(off)))); off += 4; break;
        case 'd': av.push_back(Value(QD(LD64(off)))); off += 8; break;
        case 's': av.push_back(Value::str(gstr(LD32(off)))); off += 4; break;
        case 'R': res = LD32(off); off += 4; break;
        case 'n': argc = (int)LD32(off); off += 4; break;
        case 'a': { uint32_t a = LD32(off); off += 4; for (int k = 0; k < argc; k++) av.push_back(toValue(LD32(a + 4 * k))); break; }
    }
    Value r = callB(gn, fn, s, o, av);
    if (rt == 'x') retD(c, r.num()); else if (rt == 'q') { fromValue(res, r); ret32(c, res); } else ret32(c, rt == 'i' ? (uint32_t)(int64_t)r.num() : 0);
}
#define YYGS(X) X(Ed19cc0, "instance_destroy", "SOna", 'v') X(Ed19d10, "instance_exists", "SOi", 'i') X(Ed19d70, "instance_number", "SOi", 'i') X(Ed66490, "event_inherited", "SO", 'v') \
    X(Ed60f50, "draw_sprite_ext", "Siifffffif", 'v') X(Ed60ee0, "draw_sprite", "Siiff", 'v') X(Ed61000, "draw_sprite_part", "Siiffffff", 'v') X(Ed60e10, "draw_self", "S", 'v') \
    X(Ed70460, "draw_set_alpha", "f", 'v') X(Ed704a0, "draw_set_colour", "i", 'v') X(Ed610c0, "make_colour_rgb", "iii", 'i') X(Ed56930, "point_direction", "ffff", 'x') X(Ed56a00, "random_range", "dd", 'x') \
    X(Ed56230, "abs", "d", 'x') X(Ed56250, "cos", "d", 'x') X(Ed562b0, "max", "Rna", 'q') X(Ed565f0, "min", "Rna", 'q') X(Ed701b0, "draw_rectangle", "ffffb", 'v') \
    X(Ed71e00, "shader_set", "i", 'v') X(Ed71dc0, "shader_reset", "", 'v') X(Ed6b840, "ini_write_real", "ssd", 'v') X(Ed6b7e0, "ini_read_real", "ssd", 'x') X(Ed6b680, "ini_open", "s", 'v') \
    X(Ed60ec0, "draw_set_font", "i", 'v') X(Ed60ed0, "draw_set_halign", "i", 'v') X(Ed6e370, "keyboard_check", "i", 'i') X(Ed72d50, "surface_reset_target", "", 'v') X(Ed610e0, "surface_set_target", "i", 'v') \
    X(Ed610f0, "draw_clear", "i", 'v') X(Ed19db0, "room_goto_next", "", 'v') X(Ed19b00, "game_end", "", 'v') X(Ed60e00, "colour_get_red", "L", 'i') X(Ed60de0, "colour_get_green", "L", 'i') X(Ed60dc0, "colour_get_blue", "L", 'i')
// las mas llamadas, sin pasar por Value (mismo resultado que en fn_momo.cpp)
static inline __attribute__((always_inline)) bool puenteYa(CPU* c, const char* n) {
    if (!strcmp(n, "abs")) { retD(c, std::fabs(DARG(0))); return true; }
    if (!strcmp(n, "cos")) { retD(c, std::cos(DARG(0))); return true; }
    if (!strcmp(n, "draw_set_alpha")) { G->drawAlpha = (double)BF(ARG(0)); ret32(c, 0); return true; }
    if (!strcmp(n, "draw_sprite_ext")) {   // como VS_FN(draw_sprite_ext) en fn_draw.cpp, con los mismos pasos de numero: NSenemy_0_45 dibuja ~37 por enemigo
        Instance* s = hostOf(ARG(0)); const int spr = (int)(double)(int32_t)ARG(1); double sub = (double)(int32_t)ARG(2); if (sub < 0 && s) sub = s->image_index;
        G->drawSpriteFrame(spr, sub, (double)BF(ARG(3)), (double)BF(ARG(4)), (double)BF(ARG(5)), (double)BF(ARG(6)), (double)BF(ARG(7)), (uint32_t)(double)(int32_t)ARG(8) & 0xFFFFFF, (double)BF(ARG(9)));
        ret32(c, 0); return true; }
    if (!strcmp(n, "draw_rectangle")) {   // como VS_FN(draw_rectangle) en fn_momo.cpp: el agua de stage02 dibuja ~130 por fotograma
        const float x1 = BF(ARG(0)), y1 = BF(ARG(1)), x2 = BF(ARG(2)), y2 = BF(ARG(3)); const uint32_t cc = G->drawColour; const float al = (float)G->drawAlpha;
        if (ARG(4) & 255) { gfx::line(x1, y1, x2, y1, cc, cc, al, 1); gfx::line(x2, y1, x2, y2, cc, cc, al, 1); gfx::line(x2, y2, x1, y2, cc, cc, al, 1); gfx::line(x1, y2, x1, y1, cc, cc, al, 1); }
        else { float xy[8] = {x1, y1, x2 + 1, y1, x2 + 1, y2 + 1, x1, y2 + 1}, uv[8] = {0}; uint32_t c4[4] = {cc, cc, cc, cc}; gfx::quad(-1, xy, uv, c4, al); }
        ret32(c, 0); return true; }
    if (!strcmp(n, "draw_set_colour")) { if ((int32_t)ARG(0) < 0) return false; G->drawColour = ARG(0) & 0xFFFFFF; ret32(c, 0); return true; }
    return false;
}
#define YYG(sym, n, sig, rt) IMPL(sym) { if (gPuente && puenteYa(c, n)) return; static BuiltinFn f; static bool t; yyg(c, n, sig, rt, f, t); }
YYGS(YYG)

// ---- atajo del script collision_c (los cuchillos; 4059e0): list = ds_list_create(); with (arg3) { if (arg5 && id == other.id)
// continue; c = collision_circle(arg0, arg1, arg2, id, arg4, CONST); if (c != noone) ds_list_add(list, c) } if (ds_list_empty(list))
// { ds_list_destroy(list); list = noone } return list. Cada cuchillo lo llama con with(all): ~180 vueltas traducidas por llamada.
// Aqui se hace lo mismo en C++ (mismo orden, mismas pruebas). gColC: 0 apagado (save/sincolc, VS_COLC=0), 1 encendido, 2 (PC)
// hace los dos y compara las listas.
int gColC = 1; static long gColCN = 0, gColCMal = 0;
// Los cuatro scripts tienen la misma forma (with (objeto) { prueba contra id; si choca, a la lista }): solo cambia la prueba.
// collision_c (x, y, r, obj, prec, notme), collision_l y collision_r (x1, y1, x2, y2, obj, prec, notme), collision_p (x, y, obj, prec, notme)
struct ColS { uint32_t addr; int argc; uint32_t fnSlot; const char* fn; uint32_t cst; int nCoord; };
static const ColS kColS[4] = {{0x4059e0, 6, 0x10ec3f4u, "collision_circle", 0x117b268u, 3}, {0x406360, 7, 0x10ec40cu, "collision_line", 0x117b278u, 4},
                              {0x406d60, 7, 0x10ec414u, "collision_rectangle", 0x117b288u, 4}, {0x407760, 5, 0x10ec3acu, "collision_point", 0x117b298u, 2}};
extern "C" void F_4059e0(CPU* c); extern "C" void F_406360(CPU* c); extern "C" void F_406d60(CPU* c); extern "C" void F_407760(CPU* c);
// Los cuchillos (player_bullet_Step_0) recorren la lista entera comparando object_get_name(...) con "NSenemy_" y no hacen nada
// con lo demas; con las chispas del impacto (~80) cada cuchillo daba ~14 vueltas inutiles (12-16 ms por fotograma en la Vita).
// Aqui solo se prueban y se apuntan los enemigos. La lista y el contador no se usan fuera de ese bucle, y la lista se destruye
// justo despues (comprobado en el codigo traducido). gFiltroC = false (VS_FILTROC=0, save/sinfiltroc): lista completa.
bool gFiltroC = true; static long gFiltroQuitados = 0;
static bool esEnemigo(int obj) {
    static std::vector<signed char> t; if (t.empty()) { t.resize(G->d.objects.size()); for (size_t k = 0; k < t.size(); k++) t[k] = !G->d.objects[k].name.compare(0, 8, "NSenemy_"); }
    return obj >= 0 && obj < (int)t.size() && t[obj];
}
static bool soloEnemigos(CPU* c, int k) { return gFiltroC && k == 0 && LD32(c->r[4]) == 0x53522cu; }   // vuelta dentro de player_bullet_Step_0
static bool colIds(CPU* c, int k, std::vector<int>& out) {   // false: caso raro, que lo haga el original
    const ColS& S = kColS[k]; const uint32_t sp = c->r[4]; auto A = [&](int n) { return LD32(sp + 4u * n); };
    if ((int)A(4) != S.argc) return false;
    const uint32_t av = A(5); uint32_t q[7]; for (int m = 0; m < S.argc; m++) { q[m] = LD32(av + 4 * m); if (!q[m] || rkind(q[m]) != K_REAL) return false; }
    static int ok = -1;
    if (ok < 0) {   // comprobar una vez que las tablas del juego son las esperadas
        auto fn = [](uint32_t a) { int id = (int)LD32(a); return id >= 0 && id < (int)gLName.size() ? gLName[id] : std::string("?"); };
        ok = fn(IMG(0x10ec3ecu)) == "ds_list_create" && fn(IMG(0x10ec3fcu)) == "ds_list_add" && fn(IMG(0x10ec404u)) == "ds_list_empty" && fn(IMG(0x10ec3d4u)) == "ds_list_destroy" && nombreVar((int)LD32(IMG(0x10ea344u))) == "id";
        for (const ColS& o : kColS) ok = ok && fn(IMG(o.fnSlot)) == o.fn && rkind(IMG(o.cst)) == K_REAL;
        logf("[atajos] collision_c/l/r/p nativos: %s%c", ok ? "listos" : "tablas distintas, se queda el original", 10);
    }
    if (!ok) return false;
    const int nc = S.nCoord + (k == 0 ? 0 : 0); const int iObj = k == 0 ? 3 : S.nCoord, iPrec = iObj + 1, iNot = iObj + 2;
    const double t = rreal(q[iObj]); if (t != std::floor(t)) return false;
    const int ti = (int)t; if (ti == -1 || ti == -2) return false;
    Instance* self = hostOf(A(1)); if (!self) return false;
    const bool notme = rreal(q[iNot]) > 0.5; static std::vector<Instance*> v; targets(ti, v); out.clear();
    if (k == 0) {   // circulo: los mismos pasos que la consulta directa de collision_circle contra un id
        const double x = rreal(q[0]), y = rreal(q[1]), r = rreal(q[2]); const bool prec = rreal(q[4]) > 0.5, nm2 = rreal(IMG(S.cst)) > 0.5;
        const bool enem = soloEnemigos(c, k);
        for (Instance* i : v) {
            if (enem && !esEnemigo(i->obj)) continue;
            if ((notme && i == self) || nm2 || G->maskOf(i) < 0) continue;
            double l, tp, rr, b; G->bbox(i, l, tp, rr, b);
            const double dx = std::max({l - x, x - rr, 0.0}), dy = std::max({tp - y, y - b, 0.0});
            if (dx * dx + dy * dy <= r * r && (!prec || G->rectInInstance(i, x - r, y - r, x + r, y + r, true))) out.push_back(i->id);
        }
        return true;
    }
    static auto& reg = builtinRegistry(); static BuiltinFn fns[4] = {nullptr, reg["collision_line"], reg["collision_rectangle"], reg["collision_point"]};
    if (!fns[k]) return false;
    Value a[7]; for (int m = 0; m < nc; m++) a[m] = Value(rreal(q[m]));
    a[nc + 1] = Value(rreal(q[iPrec])); a[nc + 2] = Value(rreal(IMG(S.cst)));
    for (Instance* i : v) {
        if (notme && i == self) continue;
        a[nc] = Value((double)i->id); Ctx cx{i, self};   // dentro del with: self es la instancia, other el que llama
        const int r = fns[k](*G, cx, a, nc + 3).ival(); if (r != -4) out.push_back(r);
    }
    return true;
}
static int colAtajo(CPU* c, int k) {
    static bool dentro = false; if (!gColC || dentro || !G) return 0;
    static std::vector<int> ids; if (!colIds(c, k, ids)) return 0;
    const uint32_t sp = c->r[4], res = LD32(sp + 12); Ctx cx{hostOf(LD32(sp + 4)), hostOf(LD32(sp + 8))};
    static auto& reg = builtinRegistry(); static BuiltinFn fCrea = reg["ds_list_create"], fAdd = reg["ds_list_add"], fDes = reg["ds_list_destroy"], fSize = reg["ds_list_size"], fVal = reg["ds_list_find_value"];
    if (gColC == 2) {   // comprobar: el original y comparar
        static void (*const orig[4])(CPU*) = {F_4059e0, F_406360, F_406d60, F_407760};
        const bool enem = soloEnemigos(c, k);   // antes: el original mueve la pila
        dentro = true; orig[k](c); dentro = false; gColCN++;
        std::vector<int> de; const double l = rreal(res);
        if (l != -4) { Value a[2] = {Value(l), Value(0.0)}; const int n = fSize(*G, cx, a, 1).ival(); for (int m = 0; m < n; m++) { a[1] = Value((double)m); de.push_back(fVal(*G, cx, a, 2).ival()); } }
        if (enem) { std::vector<int> f; for (int id : de) { Instance* i = G->findInstance(id); if (i && esEnemigo(i->obj)) f.push_back(id); } gFiltroQuitados += (long)(de.size() - f.size()); de.swap(f); }
        if (de != ids) { gColCMal++; warn1(std::string("COLLISION DISTINTO en ") + kColS[k].fn); }
        return 1;
    }
    Value nada; double lst = fCrea(*G, cx, &nada, 0).num();   // como el original: la lista se crea siempre (mismos numeros de lista despues)
    for (int id : ids) { Value a[2] = {Value(lst), Value((double)id)}; fAdd(*G, cx, a, 2); }
    if (ids.empty()) { Value a[1] = {Value(lst)}; fDes(*G, cx, a, 1); lst = -4; }
    rfree(res); rraw(res, lst);
    c->r[0] = res; c->r[4] += 4; return 1;
}
extern "C" int xl_colc(CPU* c) { return colAtajo(c, 0); }
extern "C" int xl_coll(CPU* c) { return colAtajo(c, 1); }
extern "C" int xl_colr(CPU* c) { return colAtajo(c, 2); }
extern "C" int xl_colp(CPU* c) { return colAtajo(c, 3); }
// ---- ejecutar eventos y scripts
static std::vector<double> gPerfUs; static std::vector<int> gPerfN; static int gPerfFrames = 0;   // gYycPerf: tiempo de cada evento o script llamado desde el motor
#ifndef __vita__
// YYC_DRAWPURO=1 (PC): que eventos Draw cambian el estado del juego (variables de todas las instancias con textos y arrays,
// globales, campos del motor, numero aleatorio). Los que nunca lo cambian se pueden saltar en los fotogramas sin dibujo.
static uint64_t hval(uint64_t h, uint32_t a, int prof) {
    const uint32_t k = rkind(a); h = h * 1099511628211ull ^ k;
    if (k == K_REAL || k == K_INT64 || k == K_INT32 || k == K_BOOL || k == K_PTR) h = h * 1099511628211ull ^ LD64(a);
    else if (k == K_STRING) { for (const char* t = cstr(a); *t; t++) h = h * 1099511628211ull ^ (uint8_t)*t; }
    else if (k == K_ARRAY && LD32(a)) { const uint32_t b = LD32(a), nr = LD32(b + 16), rows = LD32(b + 4); h = h * 1099511628211ull ^ nr;
        if (prof < 3) for (uint32_t r = 0; r < nr; r++) { const uint32_t n = LD32(rows + 8 * r), e = LD32(rows + 8 * r + 4); h = h * 1099511628211ull ^ n; for (uint32_t j = 0; j < n; j++) h = hval(h, e + 16 * j, prof + 1); } }
    return h;
}
static uint64_t hashTodo() {
    uint64_t h = G->stateHash();
    for (auto& p : G->insts) if (p->alive) for (uint32_t s = 0; s < NCAS; s++) if (uint32_t a = slotPeek(p.get(), s)) h = hval(h * 31 + s, a, 0);
    for (size_t s = 0; s < gGlobalSlots.size(); s++) if (gGlobalSlots[s]) h = hval(h * 31 + s, gGlobalSlots[s], 0);
    if (G->rng) { std::mt19937 r2 = *G->rng; h = h * 1099511628211ull ^ r2(); }
    return h * 1099511628211ull ^ G->insts.size();
}
static std::map<std::string, std::pair<int, int>> gDrawPuro;   // nombre -> (llamadas, cambios)
#endif
// Destellos del roce (mp_get_ob) y chispas de los cuchillos (player_bullet_effect) en C++: en una pelea hay ~16 y ~85 a la vez y su
// codigo traducido costaba hasta 8 ms por fotograma en la Vita. Mismos pasos y mismo orden de cuentas que el original. Lo que no es
// el caso corriente (reanudar tras la pausa, destello que toca al jugador, tipos raros) devuelve false ANTES de escribir nada y
// lo hace el original. gNativos = false (VS_NATIVOS=0, save/sinnativos): todo por el original.
bool gNativos = true; static const int kNat = 13; static long gNatN[kNat] = {0}, gNatOrig[kNat] = {0};
static inline int ncmp(double a, double b) { const double d = a - b; return std::fabs(d) <= 1e-5 ? 0 : d < 0 ? -1 : 1; }   // como XI_Ed46ca0
static inline bool nnum(uint32_t p, double& v) { if (!p || rkind(p) != K_REAL) return false; v = QD(LD64(p)); return true; }
static inline void npon(uint32_t p, double v) { const uint32_t k = rkind(p); if (k == K_STRING || k == K_ARRAY) rfree(p); rraw(p, v); }
static int nPausa(Instance* s) {   // pause_code(): 1 = en pausa (hecho aqui, el evento acaba), 0 = sigue, -1 = que lo haga el original (al reanudar)
    Instance* t = primero(2); double on, p, r; if (!t || !nnum(slotPeek(t, 0x4af), on) || !nnum(slotPeek(t, 0x4a7), p) || !nnum(slotPeek(t, 0x4fe), r)) return -1;
    if (p > 0.5) { if (ncmp(on, 1) == 0) npon(varRef(guestOf(s), 0x2af), s->image_speed); s->image_speed = 0; return 1; }
    return ncmp(on, 1) == 0 || ncmp(r, 1) == 0 ? -1 : 0;
}
static double dir360(double a) {
    if (ncmp(a, 0) >= 0 && ncmp(a, 360) <= 0) return a;
    for (double k = 0; ncmp(k, std::nearbyint(std::fabs(a) / 360.0) + 1) < 0; k += 1) { if (ncmp(a, 360) > 0) a -= 360; if (ncmp(a, 0) < 0) a += 360; }
    return a;
}
static double homing360(double a, double t, double n) {   // gira "a" hacia "t" como mucho n grados, de uno en uno
    const double p = ncmp(n, 1) < 0 ? n : 1; a = dir360(a); t = dir360(t);
    for (double k = 0; ncmp(k, n) < 0; k += 1) {
        if (ncmp(a, 0) < 0) a += 360; if (ncmp(a, 360) > 0) a -= 360;
        if (ncmp(t, 0) < 0) t += 360; if (ncmp(t, 360) > 0) t -= 360;
        double c = a - t; const double b = t - a; if (ncmp(b, 0) > 0 && ncmp(b, 360) <= 0) c = 360 - b;
        if (ncmp(c, 180) < 0 && ncmp(c, 0) > 0) { a -= p; c = 0; }
        if (ncmp(c, 180) >= 0) { a += p; c = 0; }
        if (ncmp(t, a - 0.5) >= 0 && ncmp(t, a + 0.5) <= 0) break;
    }
    return a;
}
static uint32_t nfila(uint32_t p, uint32_t& n) {   // datos de la primera fila; 0 si no es un array corriente de numeros
    n = 0; if (!p) return 0; const uint32_t a = LD32(p); if (rkind(p) != K_ARRAY || !a || LD32(a + 16) != 1) return 0;
    const uint32_t f = LD32(a + 4), d = LD32(f + 4); n = LD32(f); if (!n || !d) return 0;
    for (uint32_t k = 0; k < n; k++) if (rkind(d + 16 * k) != K_REAL) return 0;
    return d;
}
static void desplaza(uint32_t p, double v) {   // array_shift(p, 0, 5); p[0] = v
    uint32_t n; nfila(p, n); for (int k = (int)std::min(n, 5u); k > 0; k--) { const uint32_t d = arrLval(p, k), o = arrLval(p, k - 1); rraw(d, QD(LD64(o))); }
    rraw(arrLval(p, 0), v);
}
static bool pasoDestello(Instance* s) {   // gml_Object_mp_get_ob_Step_0
    if (const int q = nPausa(s)) return q > 0;
    static BuiltinFn choque = builtinRegistry()["collision_circle"]; static const int fFuera = gFnByName.count("gml_Script_frameout") ? gFnByName["gml_Script_frameout"] : -1;
    Instance* j = primero(7); double fuera, golpe, vel, acel, dir, hom, cero, tx, ty, giro = 0; uint32_t n;
    if (!j || !choque || fFuera < 0 || !nnum(slotPeek(s, 0x47d), fuera) || !nnum(slotPeek(j, 0x34e), golpe) || !nnum(IMG(0x117cba8u), cero) || cero != 0) return false;
    if (!nnum(slotPeek(s, 0x40e), vel) || !nnum(slotPeek(s, 0x47c), acel) || !nnum(slotPeek(s, 0x178), dir) || !nnum(slotPeek(s, 0x277), hom)) return false;
    if (!nfila(slotPeek(s, 0x748), n) || !nfila(slotPeek(s, 0x773), n)) return false;
    const double rad = QD(0x3f91df46a2529d3aull); const bool huye = fuera > 0.5, sale = huye || golpe > 0.5;   // al recibir un golpe los destellos se van de la pantalla
    if (huye) {
        Instance* m = primero(218); double cx, cy; if (!m || !nnum(slotPeek(m, 0x772), cx) || !nnum(slotPeek(m, 0x795), cy) || !nnum(slotPeek(s, 0x479), giro)) return false;
        acel += 0.2; tx = cx + 320 + std::sin(rad * giro) * 1280; ty = cy + 180 + std::cos(rad * giro) * 1280;
    } else { tx = j->x; ty = j->y; }
    dir = homing360(dir, std::atan2(tx - s->x, ty - s->y) * QD(0x404ca99461d4e4d2ull), hom);
    const double px = (float)(std::sin(rad * dir) * (vel + acel) + s->x), py = (float)(std::cos(rad * dir) * (vel + acel) + s->y);   // x, y son float en el motor
    if (!sale) {
        Ctx cx{s, s}; Value a[6] = {Value(px), Value(py), Value(16.0), Value(7.0), Value(cero), Value(1.0)};
        if (choque(*G, cx, a, 6).num() > 0.5) return false;   // lo recoge el jugador: puntos, sonido y borrado por el original
    }
    auto W = [&](uint32_t c) { return varRef(guestOf(s), c); };
    if (huye) { rraw(W(0x47c), acel); rraw(W(0x479), giro + 3); } else if (sale) rraw(W(0x47d), 1);
    npon(W(0x184), tx); npon(W(0x185), ty); rraw(W(0x178), dir); if (ncmp(hom, 30) < 0) rraw(W(0x277), hom + 1);
    G->setBuiltin(BV_X, s, -1, Value(px)); G->setBuiltin(BV_Y, s, -1, Value(py));
    desplaza(W(0x748), px); desplaza(W(0x773), py);
    if (sale) {   // if (frameout(...)) instance_destroy(): los dos argumentos son constantes del ejecutable
        gCtx.push_back({s, s}); const uint32_t res = newSlot(), g = guestOf(s), a[5] = {g, g, res, 2, IMG(0xfd7ea8u)}; runFn(fFuera, a, 5); const bool f = rreal(res) > 0.5; rfree(res); gfree(res); gCtx.pop_back();
        if (f) G->destroyInstance(s);
    }
    return true;
}
static inline uint32_t rgbi(int r, int g, int b) { return (uint32_t)(r & 255) | (uint32_t)(g & 255) << 8 | (uint32_t)(b & 255) << 16; }
static bool dibujaDestello(Instance* s) {   // gml_Object_mp_get_ob_Draw_0
    Instance* const t = s; double col, china; uint32_t nx, ny; if (!LD32(gGlobalBlk + 4) || !nnum(slotPeek(t, 0x556), col) || !nnum(LD32(gGlobalBlk + 4) + 16 * 0x613, china)) return false;
    const uint32_t x = nfila(slotPeek(t, 0x748), nx), y = nfila(slotPeek(t, 0x773), ny); if (!x || !y || ny < nx) return false;
    const bool azul = ncmp(col, 0) != 0; const float al = (float)G->drawAlpha; auto V = [](uint32_t d, int k) { return QD(LD64(d + 16 * k)); };
    for (int k = 0; k + 1 < (int)nx; k++) {
        if (ncmp(V(x, k + 1), 0) == 0 || ncmp(V(y, k + 1), 0) == 0) continue;
        const int q = 20 * k; const uint32_t c1 = azul ? rgbi(0xa8 - q, 0xb2 - q, 0xff - q) : rgbi(0xff - q, 0xa8 - q, 0xdf - q), c2 = azul ? rgbi(0x94 - q, 0x9e - q, 0xeb - q) : rgbi(0xeb - q, 0x94 - q, 0xcb - q);
        gfx::line((float)V(x, k), (float)V(y, k), (float)V(x, k + 1), (float)V(y, k + 1), c1, c2, al, 4);
    }
    double sub = (double)(int32_t)cvtt_d(col); if (sub < 0) sub = s->image_index;
    G->drawSpriteFrame(china > 0.5 ? 0xd0 : 0xcf, sub, (double)(float)s->x, (double)(float)s->y, 1, 1, 0, 0xFFFFFF, G->drawAlpha); return true;
}
static bool pasoChispa(Instance* s) {   // gml_Object_player_bullet_effect_Step_0
    Instance* const t = s; const uint32_t g = LD32(gGlobalBlk + 4); double salto, vel, dir, lento; if (const int q = nPausa(s)) return q > 0; if (!g || !nnum(g + 16 * 0x5c9, lento) || !nnum(slotPeek(t, 0x544), salto) || !nnum(slotPeek(t, 0x40e), vel) || !nnum(slotPeek(t, 0x178), dir)) return false;
    const double v2 = vel * QD(0x3fee666666666666ull);
    if (salto > 0.5) G->setBuiltin(BV_Y, s, -1, Value(vel * lento + s->y));
    else {
        const double r = (dir + 90) * QD(0x3f91df46a1fae711ull); G->setBuiltin(BV_X, s, -1, Value(std::sin(r) * vel * lento + s->x));
        G->setBuiltin(BV_Y, s, -1, Value(std::cos(r) * vel * lento + s->y));
    }
    rraw(varRef(guestOf(s), 0x40e), v2); if (ncmp(v2, 2.5) < 0 && ncmp(v2, -0.1) > 0) G->destroyInstance(s); return true;
}
static bool dibujaChispa(Instance* s) {   // gml_Object_player_bullet_effect_Draw_0: draw_sprite_ext(..., make_colour_rgb(128, 128, 255), (move_speed - 2.5) * 0.1333)
    Instance* const t = s; double vel; if (!nnum(slotPeek(t, 0x40e), vel)) return false;
    double sub = (double)(int32_t)cvtt_d(s->image_index); if (sub < 0) sub = s->image_index;
    G->drawSpriteFrame(s->sprite, sub, (double)(float)s->x, (double)(float)s->y, (double)(float)s->xscale, (double)(float)s->yscale, (double)(float)s->angle, 0xFF8080, (double)(float)((vel - 2.5) * QD(0x3fc1110e453d20f3ull)));
    return true;
}
// Casillas de variables por nombre para la lluvia, las gemas y TestCollision (nombres del propio juego)
struct Cas { int pauseon, pause, resume, slow, mapx, mapy, xx, yy, desAnim, des, anim, moveOn, imgsp2, agua, tiles, temp, kabe, count, bound, angle, num, suction, suction2, grav, velx, inWater, top, randEnd, flash, flashN, vel, audio, lento, dir, vel2, rot, tx, ty, amo, velAmo, izq, abDer, abIzq, alfa, img, rojo, imgsp, espera, barre, mp, sq, roce, noCol, primera, dirM, giro, golpe, flashD, tempDes, jel, ax, ay, asi[5], abajo, listo, supA, supM, xs, ys, onda, salpica, salpOn, nivel, velo, animA, tex1, tex2, izqA, derA; bool ok; };
static const Cas& cas() {
    static Cas c; static bool listo = false; if (listo) return c; listo = c.ok = true;
    auto b = [&](const char* n) { for (size_t k = 0; k < gVarName.size() && k < NCAS; k++) if (gVarName[k] == n) return (int)k; c.ok = false; logf("[atajos] falta la variable %s%c", n, 10); return 0; };
    c.pauseon = b("pauseon"); c.pause = b("pause"); c.resume = b("resume"); c.slow = b("slow"); c.mapx = b("map_point_x"); c.mapy = b("map_point_y"); c.xx = b("xx"); c.yy = b("yy"); c.desAnim = b("des_anim"); c.des = b("des"); c.anim = b("anim");
    c.moveOn = b("move_on"); c.imgsp2 = b("imgsp2"); c.agua = b("suimen_power"); c.tiles = b("collision_Tiles"); c.temp = b("collision_temp"); c.kabe = b("kabe_out"); c.count = b("count"); c.bound = b("bound"); c.angle = b("angle"); c.num = b("juel_number");
    c.suction = b("suction"); c.suction2 = b("suction2"); c.grav = b("gravity_C"); c.velx = b("velocity_X"); c.inWater = b("in_water"); c.top = b("top"); c.randEnd = b("random_end"); c.flash = b("flash"); c.flashN = b("flash_count"); c.vel = b("move_speed");
    c.audio = b("loop_audio_1004"); c.lento = b("slow_speed");
    c.dir = b("set_dir"); c.vel2 = b("set_speed"); c.rot = b("speed_rot"); c.tx = b("temp_x"); c.ty = b("temp_y"); c.amo = b("master_ob"); c.velAmo = b("master_speed"); c.izq = b("ob_left"); c.abDer = b("ob_right_bottom"); c.abIzq = b("ob_left_bottom");
    c.alfa = b("alpha"); c.img = b("image"); c.rojo = b("red_count");
    c.imgsp = b("imgsp"); c.espera = b("pause_ivent_count"); c.barre = b("mp_sweep"); c.mp = b("enemy_mp"); c.sq = b("mp_sq"); c.roce = b("graze_on"); c.noCol = b("not_collision"); c.primera = b("first_on"); c.dirM = b("move_dir");
    c.giro = b("huwahuwa_rot"); c.golpe = b("dmage_shockwave"); c.flashD = b("damage_flash");
    c.tempDes = b("temp_des"); c.jel = b("jel_rot"); c.ax = b("afterarray_x"); c.ay = b("afterarray_y"); for (int k = 0; k < 5; k++) c.asi[k] = b(("asi" + std::to_string(k)).c_str());
    c.abajo = b("down"); c.listo = b("firston"); c.supA = b("water_surf"); c.supM = b("wall_water_surf"); c.xs = b("xscale"); c.ys = b("yscale"); c.onda = b("wave_scale"); c.salpica = b("shibuki_array"); c.salpOn = b("shibuki_on");
    c.nivel = b("suimen_array"); c.velo = b("suimen_velo"); c.animA = b("anim"); c.tex1 = b("tex1"); c.tex2 = b("tex2"); c.izqA = b("array_left"); c.derA = b("array_right"); return c;
}
// gml_Script_TestCollision(x, y): hay suelo en el punto? Si no lo toca ningun objeto de la lista de choques, decide la casilla del
// mapa (32 x 32: vacia, llena, 13 rampas y 15 techos o medias). Si toca un objeto, -1: que lo haga el original (mira collision_on).
int gSuelo = 1; static long gSueloN = 0, gSueloOrig = 0, gSueloMal = 0, gAguaN = 0;   // VS_SUELO=0 o save/sinrapidas: como antes; 2: comprobar
static int sueloEn(Instance* s, double x, double y) {
    const Cas& C = cas(); double til; if (!C.ok || !s || !nnum(slotPeek(s, C.tiles), til)) return -1;
    if (puntoEnObjeto(*G, s, -3, x, y, false, true) != -4) {
        Instance* m = primero(227); uint32_t n; const uint32_t d = m ? nfila(slotPeek(m, C.temp), n) : 0; if (!d) return -1;
        const int no = (int)G->d.objects.size();
        for (uint32_t k = 0; k < n; k++) { const int t = Value(QD(LD64(d + 16 * k))).ival(); if (t < 0 || t >= no || puntoEnObjeto(*G, s, t, x, y, true, true) != -4) return -1; }
    }
    const double c = lunaCasillaEn(Value(til), x, y); if (ncmp(c, 0) == 0) return 0; if (ncmp(c, 1) == 0) return 1;
    if (!(c > 0 && c <= 30)) return 0;
    const double h = x - std::floor(x / 32) * 32, v = y - std::floor(y / 32) * 32;
    auto mas = [&](double q) { return ncmp(v, q) >= 0; }; auto menos = [&](double q) { return ncmp(v, q) <= 0; };
    switch ((int)c) {
        case 2: return mas(h * 0.5); case 3: return mas(16 + h * 0.5); case 4: return mas(32 - h * 0.5); case 5: return mas(16 - h * 0.5); case 6: return mas(h); case 7: return mas(32 - h);
        case 8: return mas(h * 0.25); case 9: return mas(8 + h * 0.25); case 10: return mas(16 + h * 0.25); case 11: return mas(24 + h * 0.25);
        case 12: return mas(32 - h * 0.25); case 13: return mas(24 - h * 0.25); case 14: return mas(16 - h * 0.25); case 15: return mas(8 - h * 0.25);
        case 16: return mas(16); case 17: return mas(8); case 18: return menos(16); case 19: return menos(32 - h); case 20: return menos(h);
        case 21: return mas(h) && !mas(h + 16); case 22: return mas(32 - h) && !mas(32 - h + 16); case 23: return menos(h - 16); case 24: return menos(32 - h - 16);
        case 25: return ncmp(h, 16) >= 0; case 26: return ncmp(h, 16) <= 0; case 27: return mas(48 - h); case 28: return mas(h + 16); case 29: return mas(16 - h); case 30: return mas(h - 16);
    }
    return -1;
}
extern "C" void F_401000(CPU*);
#ifndef __vita__
extern int gCasillaPrueba;   // fn_luna.cpp
#endif
extern "C" int xl_suelo(CPU* c) {   // principio de F_401000 (tools/mixta/rapidas.py); 1 = hecho
    static bool dentro = false; if (!gSuelo || dentro || !G) return 0;
    const uint32_t sp = c->r[4], res = LD32(sp + 12), q = LD32(sp + 20); double x, y; if ((int)LD32(sp + 16) < 2 || !nnum(LD32(q), x) || !nnum(LD32(q + 4), y)) return 0;
    const int v = sueloEn(hostOf(LD32(sp + 4)), x, y); if (v < 0) { gSueloOrig++; return 0; } gSueloN++;
#ifndef __vita__
    if (gSuelo == 3) {   // PC: las 31 formas de casilla en este mismo punto, comparadas con el script original
        const CPU antes = *c; const uint32_t r2 = LD32(antes.r[4]); dentro = true;
        for (int k = 0; k <= 31; k++) { gCasillaPrueba = k; const int n = sueloEn(hostOf(LD32(sp + 4)), x, y); F_401000(c); gSueloN++; if (n >= 0 && (rreal(res) > 0.5) != (n == 1)) { gSueloMal++; warn1("SUELO DISTINTO en la forma " + std::to_string(k)); } *c = antes; ST32(sp, r2); }
        gCasillaPrueba = -1; dentro = false;
    }
#endif
    if (gSuelo == 2) { dentro = true; F_401000(c); dentro = false; if ((rreal(res) > 0.5) != (v == 1) || rkind(res) != K_REAL) { gSueloMal++; warn1("SUELO DISTINTO en " + cadena()); } return 1; }
    rfree(res); rraw(res, v); c->r[0] = res; c->r[4] += 4; return 1;
}
static bool suelo(Instance* s, double x, double y) {   // lo mismo desde un evento en C++, con el script original de reserva
    const int v = gSuelo ? sueloEn(s, x, y) : -1; if (v >= 0) { gSueloN++; return v == 1; }
    static const int f = gFnByName["gml_Script_TestCollision"]; const uint32_t p = galloc(8), ax = newSlot(), ay = newSlot(), res = newSlot(), g = guestOf(s);
    rraw(ax, x); rraw(ay, y); ST32(p, ax); ST32(p + 4, ay); gCtx.push_back({s, s}); const uint32_t a[5] = {g, g, res, 2, p}; runFn(f, a, 5); gCtx.pop_back();
    const bool r = rreal(res) > 0.5; rfree(res); gfree(res); gfree(ax); gfree(ay); gfree(p); return r;
}
static bool verdad(double v) { return v > 0.5; }
static bool pasoLluvia(Instance* s) {   // gml_Object_rain_ob_Step_0
    if (const int q = nPausa(s)) return q > 0;
    const Cas& C = cas(); Instance *m = primero(227), *j = primero(7), *k = primero(218); double mx, my, par, len, on, sig, cx, cy, cae, des, an, a1, til; if (!m || !j || !k || s->obj == 7) return false;
    if (!nnum(slotPeek(m, C.mapx), mx) || !nnum(slotPeek(m, C.mapy), my) || !nnum(slotPeek(j, C.pause), par) || !nnum(slotPeek(j, C.slow), len) || !nnum(slotPeek(j, C.pauseon), on) || !nnum(slotPeek(j, C.resume), sig)) return false;
    if (!nnum(slotPeek(k, C.xx), cx) || !nnum(slotPeek(k, C.yy), cy) || !nnum(slotPeek(s, C.desAnim), cae) || !nnum(slotPeek(s, C.des), des) || !nnum(slotPeek(s, C.anim), an) || !nnum(slotPeek(s, C.tiles), til) || !nnum(IMG(0x117cce8u), a1)) return false;
    if (!verdad(par) && ncmp(sig, 1) == 0) return false;   // el tiempo se reanuda: lo hace el original
    auto W = [&](int c) { return varRef(guestOf(s), c); }; auto B = [&](int v, double x) { G->setBuiltin(v, s, -1, Value(x)); };
    auto agua = [&](double x, double y) { return puntoEnObjeto(*G, s, 398, x, y, verdad(a1), verdad(a1)); };
    const bool fondo = !((ncmp(mx, 5) <= 0 || ncmp(mx, 13) >= 0) && ncmp(my, 13) == 0); const double f = fondo ? 0.5 : 1;   // zonas sin lluvia por delante
    B(BV_DEPTH, fondo ? 730 : 110);
    if (!verdad(cae)) {
        double al = 0.75;
        if (verdad(par)) B(BV_IMAGE_INDEX, an + 1);
        else if (verdad(len)) { B(BV_Y, (double)s->y + 1); B(BV_IMAGE_INDEX, an + 1); }
        else { B(BV_Y, (double)s->y + 10); B(BV_IMAGE_INDEX, 0); al = 0.25; }
        B(BV_ALPHA, al * f);
        if (ncmp(s->x, cx) < 0) B(BV_X, (double)s->x + 640);
        if (ncmp(s->x, cx + 640) > 0) B(BV_X, (double)s->x - 640);
        if (ncmp(s->y, cy + 360) > 0) G->destroyInstance(s);
        if (!fondo) {
            const double x = s->x, y = s->y;
            if (lunaCasillaEn(Value(til), x, y + 16) > 0.5 && suelo(s, x, y + 15)) npon(W(C.desAnim), 1);
            const int w = agua(x, y + 15);
            if (verdad(w)) { gAguaN++;   // cae en el agua: la mueve
                npon(W(C.desAnim), 1); Instance* o = G->findInstance(w); double d = (x - o->x) / 2; if (ncmp(d, 0) < 0) d = 0; const double t = (double)o->xscale * 32; if (ncmp(d, t) > 0) d = t;
                npon(arrLval(varRef(guestOf(o), C.agua), (int)cvtt_d(d)), 1);
            }
        }
    } else {
        npon(W(C.moveOn), 0);
        if (verdad(des)) {
            if (verdad(par)) { B(BV_ALPHA, 1 * f); B(BV_IMAGE_SPEED, 0); B(BV_SPRITE_INDEX, 864); }
            else { const bool l = verdad(len); B(BV_ALPHA, (l ? 1 : 0.5) * f); B(BV_IMAGE_SPEED, 1); B(BV_SPRITE_INDEX, l ? 864 : 863); if (ncmp(s->image_index, l ? 11.5 : 2.5) >= 0) G->destroyInstance(s); }
        } else for (int n = 0; n < 10; n++) {
            if (suelo(s, s->x, (double)s->y + 15) || verdad(agua(s->x, (double)s->y + 15))) { B(BV_Y, (double)s->y - 1); continue; }
            npon(W(C.des), 1); B(BV_SPRITE_INDEX, verdad(len) ? 864 : 863); B(BV_IMAGE_INDEX, 0); B(BV_IMAGE_SPEED, 1); break;
        }
    }
    if (ncmp(on, 1) == 0) npon(W(C.imgsp2), s->image_speed);   // theworld()
    if (verdad(par)) { s->image_speed = 0; return true; }
    an += 0.25; if (ncmp(an, 10) > 0) an -= 10; npon(W(C.anim), an); return true;
}
static bool pasoGema(Instance* s) {   // gml_Object_juel_Step_0
    if (const int q = nPausa(s)) return q > 0;
    static BuiltinFn choque = builtinRegistry()["collision_circle"];
    const Cas& C = cas(); Instance *j = primero(7), *k = primero(218); const uint32_t g = LD32(gGlobalBlk + 4); if (!j || !k || !g || !choque || primero(259)) return false;
    double par, on, sig, cx, cy, lento, kabe, cnt, ang, num, suc, suc2, gr, vx, inw, top, fin, fl, fln, ve, nm;
    if (!nnum(slotPeek(j, C.pause), par) || !nnum(slotPeek(j, C.pauseon), on) || !nnum(slotPeek(j, C.resume), sig) || !nnum(slotPeek(k, C.xx), cx) || !nnum(slotPeek(k, C.yy), cy) || !nnum(g + 16 * C.lento, lento) || !nnum(IMG(0x117cb78u), nm)) return false;
    if (!nnum(slotPeek(s, C.kabe), kabe) || !nnum(slotPeek(s, C.count), cnt) || !nnum(slotPeek(s, C.angle), ang) || !nnum(slotPeek(s, C.num), num) || !nnum(slotPeek(s, C.suction), suc) || !nnum(slotPeek(s, C.suction2), suc2)) return false;
    if (!nnum(slotPeek(s, C.grav), gr) || !nnum(slotPeek(s, C.velx), vx) || !nnum(slotPeek(s, C.inWater), inw) || !nnum(slotPeek(s, C.top), top) || !nnum(slotPeek(s, C.randEnd), fin) || !nnum(slotPeek(s, C.flash), fl) || !nnum(slotPeek(s, C.flashN), fln) || !nnum(slotPeek(s, C.vel), ve)) return false;
    if (!verdad(par) && ncmp(sig, 1) == 0) return false;
    auto S = [&](double dx, double dy) { return suelo(s, (double)s->x + dx, (double)s->y + dy); };
    auto cerca = [&](double r) { Ctx c{s, s}; Value a[6] = {Value((double)s->x), Value((double)s->y), Value(r), Value(7.0), Value(1.0), Value(1.0)}; return choque(*G, c, a, 6).num() > 0.5; };
    if (!verdad(kabe) && (S(-5, -5) || S(5, -5) || S(-5, 5) || S(5, 5))) return false;   // sale metida en una pared: la saca el original
    if (cerca(4)) return false;   // la recoge el jugador: cuenta, sonido y borrado por el original
    auto W = [&](int c) { return varRef(guestOf(s), c); }; auto B = [&](int v, double x) { G->setBuiltin(v, s, -1, Value(x)); };
    B(BV_DEPTH, 400);
    if (ncmp(on, 1) == 0) npon(W(C.imgsp2), s->image_speed);   // theworld()
    if (verdad(par)) { s->image_speed = 0; return true; }
    auto suena = [&]() {   // solo si se ve entera en pantalla
        double l, t, r, b; G->bbox(s, l, t, r, b); if (ncmp(l, cx) <= 0 || ncmp(r, cx + 640) >= 0 || ncmp(t, cy) <= 0 || ncmp(b, cy + 360) >= 0) return;
        std::vector<Instance*> v; targets(5, v); for (Instance* i : v) npon(varRef(guestOf(i), C.audio), 1);
    };
    double bound = 0; cnt += 1 * lento; npon(W(C.count), cnt); B(BV_ANGLE, ang); B(BV_IMAGE_INDEX, num);
    if (!verdad(suc)) {
        gr += QD(0x3fb3333333333333ull) * lento; if (ncmp(gr, 6) > 0) gr = 6;
        B(BV_X, (double)s->x + vx * lento);
        const double d = ncmp(vx, 0) < 0 ? -5 : 5; if (S(d, 1) || S(d, -1) || S(d, 0)) { vx = 0 - vx; suena(); }
        B(BV_Y, (double)s->y + gr * lento);
        if (ncmp(gr, 0) <= 0 && (S(0, -5) || S(1, -5) || S(-1, -5))) { gr = 0 - gr; suena(); }
        if (ncmp(gr, 0) > 0 && (S(0, 5) || S(1, 5) || S(-1, 5))) {
            for (int n = 0; n < 12; n++) if (S(0, 5) || S(1, 5) || S(-1, 5)) B(BV_Y, (double)s->y - 1);
            gr = (0 - gr) * 0.8; if (ncmp(gr, -1.2) > 0) gr = -1.2; if (ncmp(gr, -3) < 0) gr = -3; suena();
            bound = 1; vx *= 0.8; double a = 0, b = 0;
            for (int n = 0; n < 10; n++) { if (!S(5, n) && !S(6, n)) a += 1; if (!S(-5, n) && !S(-6, n)) b += 1; }   // rueda hacia el lado con menos suelo
            vx += (a - b) * 0.2;
        }
        if (ncmp(vx, 1.75) > 0) vx = 1.75; if (ncmp(vx, -1.75) < 0) vx = -1.75;
        if (ncmp(vx, 0.3) < 0 && ncmp(vx, 0) >= 0) vx = 0.3; if (ncmp(vx, -0.3) > 0 && ncmp(vx, 0) < 0) vx = -0.3;
        const double giro = verdad(inw) ? 0.5 : 2; if (ncmp(vx, 0) < 0) ang -= giro; if (ncmp(vx, 0) >= 0) ang += giro; npon(W(C.angle), ang);
        if (ncmp(gr, 0) < 0) top = 1; if (ncmp(gr, 0) > 0 && verdad(top)) { top = 0; bound = 1; } npon(W(C.top), top);
        if (ncmp(cnt, 200 + fin) > 0) npon(W(C.flash), fl = 1); if (verdad(fl)) npon(W(C.flashN), fln + 1);
        if (ncmp(cnt, 300 + fin) > 0) G->destroyInstance(s);
    }
    npon(W(C.bound), bound);
    if (!verdad(suc2)) {
        if (!verdad(suc) && ncmp(cnt, 20) > 0 && cerca(96)) npon(W(C.suction), suc = 1);
        if (verdad(suc)) {   // va hacia el jugador
            const double rad = QD(0x3f91df46a2529d3aull), a = std::atan2((double)s->x - j->x, (double)s->y - ((double)j->y - 32)) * QD(0x404ca99461d4e4d2ull);
            if (ncmp(ve, 10) < 0) npon(W(C.vel), ve += 0.5);
            B(BV_X, (double)s->x + std::sin((a + 180) * rad) * ve * lento); B(BV_Y, (double)s->y + std::cos((a + 180) * rad) * ve * lento);
        }
    }
    inw = 0;
    for (int o : {398, 404}) if (primero(o) && verdad(puntoEnObjeto(*G, s, o, s->x, s->y, true, verdad(nm)))) { vx *= 0.9; if (ncmp(gr, 1) > 0) gr = 1; inw = 1; gAguaN++; }
    npon(W(C.inWater), inw); npon(W(C.velx), vx); npon(W(C.grav), gr); return true;
}
// Guiones pequenos que usa casi todo el juego (balas, enemigos, efectos). Se enganchan al principio de su funcion traducida
// (tools/mixta/rapidas.py), como el suelo. VS_GUIONES=0 o gNativos = false: los originales; 2: comparar los que solo calculan.
enum { GU_SIN, GU_COS, GU_PAUSA, GU_MUNDO, GU_LENTO, GU_FUERA, GU_DIR, GU_HOMING, GU_BARRE, GU_N };
int gGuiones = 1; static long gGuiN[GU_N] = {0}, gGuiOrig[GU_N] = {0}, gGuiMal = 0;
static const double kRad = QD(0x3f91df46a2529d3aull);
static int pausaDe(Instance* s, int obj, int casilla) {   // pause_code() (obj 2) y theworld() (obj 7): 1 parado, 0 sigue, -1 el original
    const Cas& C = cas(); Instance* t = primero(obj); double on, p, r, v = 0; if (!s || !t || !nnum(slotPeek(t, C.pauseon), on) || !nnum(slotPeek(t, C.pause), p) || !nnum(slotPeek(t, C.resume), r)) return -1;
    const bool guarda = ncmp(on, 1) == 0, para = verdad(p), sigue = !para && ncmp(r, 1) == 0; if (sigue && !guarda && !nnum(slotPeek(s, casilla), v)) return -1;
    if (guarda) { v = s->image_speed; npon(varRef(guestOf(s), casilla), v); }
    if (para) s->image_speed = 0; else if (sigue) s->image_speed = v;
    return para;
}
static bool fueraDeCamara(Instance* s, double mx, double my) {   // frameout(mx, my): la caja de choque, con margen, no toca la pantalla
    double l, t, r, b; G->bbox(s, l, t, r, b); const double cx = G->views[0].xview, cy = G->views[0].yview;
    return ncmp(t - my, cy + 360) > 0 || ncmp(b + my, cy) < 0 || ncmp(l - mx, cx + 640) > 0 || ncmp(r + mx, cx) < 0;
}
static bool barreMp(Instance* s, double radio) {   // mp_sweeper(radio) cuando Sakuya no roza al enemigo; false: el original (sin haber tocado nada)
    static BuiltinFn choque = builtinRegistry()["collision_circle"]; const Cas& C = cas(); Instance* j = primero(7); double esp, bar, par, mp, sq, roce;
    if (!s || !j || !choque || !nnum(slotPeek(s, C.mp), mp) || !nnum(slotPeek(s, C.sq), sq) || !nnum(slotPeek(s, C.roce), roce)) return false;
    if (!nnum(slotPeek(j, C.espera), esp) || !nnum(slotPeek(j, C.barre), bar) || !nnum(slotPeek(j, C.pause), par) || (ncmp(esp, 40) >= 0 && verdad(bar))) return false;
    if (verdad(par)) return true;
    Ctx cx{s, s}; Value a[6] = {Value((double)s->x), Value((double)s->y), Value(radio * 2), Value(7.0), Value(0.0), Value(1.0)};
    if (choque(*G, cx, a, 6).num() > 0.5) { a[2] = Value(radio); return !(choque(*G, cx, a, 6).num() > 0.5); }   // cerca pero sin rozar: no cambia nada
    npon(varRef(guestOf(s), C.roce), 0); return true;
}
extern "C" void F_412b60(CPU*); extern "C" void F_412d10(CPU*); extern "C" void F_418e40(CPU*); extern "C" void F_414510(CPU*); extern "C" void F_412f80(CPU*);
extern "C" int xl_guion(CPU* c, int k) {   // 1 = hecho
    static bool dentro = false; if (!gNativos || !gGuiones || dentro || !G || !cas().ok) return 0;
    const Cas& C = cas(); const uint32_t sp = c->r[4], res = LD32(sp + 12), q = LD32(sp + 20); const int n = (int)LD32(sp + 16); double a = 0, b = 0, d = 0, v = 0; Instance* s = hostOf(LD32(sp + 4));
    static const int kArgs[GU_N] = {1, 1, 0, 0, 0, 2, 1, 3, 1}; const int m = kArgs[k]; bool ok = n >= m && (m < 1 || nnum(LD32(q), a)) && (m < 2 || nnum(LD32(q + 4), b)) && (m < 3 || nnum(LD32(q + 8), d));
    if (ok) switch (k) {
        case GU_SIN: v = std::sin(a * kRad); break;
        case GU_COS: v = std::cos(a * kRad); break;
        case GU_PAUSA: case GU_MUNDO: { const int e = pausaDe(s, k == GU_PAUSA ? 2 : 7, k == GU_PAUSA ? C.imgsp : C.imgsp2); ok = e >= 0; v = e; break; }
        case GU_LENTO: { Instance* j = primero(7); double l, w; const uint32_t g = LD32(gGlobalBlk + 4); ok = s && j && g && nnum(slotPeek(j, C.slow), l) && nnum(g + 16 * C.lento, w); if (ok) s->image_speed = w; break; }
        case GU_FUERA: ok = s != nullptr; if (ok) v = fueraDeCamara(s, a, b); break;
        case GU_DIR: v = dir360(a); break;
        case GU_HOMING: v = homing360(a, b, d); break;
        case GU_BARRE: ok = barreMp(s, a); break;
    }
    if (!ok) { gGuiOrig[k]++; return 0; } gGuiN[k]++;
    static void (*const orig[GU_N])(CPU*) = {F_412b60, F_412d10, nullptr, nullptr, nullptr, F_418e40, F_414510, F_412f80, nullptr};
    if (gGuiones == 2 && orig[k]) { dentro = true; orig[k](c); dentro = false; if (rkind(res) != K_REAL || rreal(res) != v) { gGuiMal++; warn1("GUION DISTINTO " + std::to_string(k)); } return 1; }
    rfree(res); rraw(res, v); c->r[0] = res; c->r[4] += 4; return 1;
}
static bool pasoHumo(Instance* s) {   // gml_Object_tracing_smoke_Step_0: humo que sigue el contorno del suelo
    const Cas& C = cas(); Instance* j = primero(7); const uint32_t g = LD32(gGlobalBlk + 4); double kabe, md, ms, lado, noCol, prim, len, l;
    if (!j || !g || !gSuelo || !nnum(slotPeek(j, C.slow), l) || !nnum(g + 16 * C.lento, len) || !nnum(slotPeek(s, C.kabe), kabe) || !nnum(slotPeek(s, C.dirM), md) || !nnum(slotPeek(s, C.vel), ms) || !nnum(slotPeek(s, C.dir), lado) || !nnum(slotPeek(s, C.noCol), noCol) || !nnum(slotPeek(s, C.primera), prim)) return false;
    static double s4[25], c4[25]; static bool listo = false; if (!listo) { listo = true; for (int k = 0; k < 25; k++) { s4[k] = std::sin(k * 90.0 * kRad); c4[k] = std::cos(k * 90.0 * kRad); } }
    auto F = [](double v) { return (double)(float)v; };   // x, y son float en el motor
    double x = s->x, y = s->y; bool raro = false;
    auto toca = [&] { for (int k = 0; k < 4; k++) { const int v = sueloEn(s, x + s4[k] * 5, y + c4[k] * 5); if (v < 0) { raro = true; return false; } if (v) return true; } return false; };
    if (!verdad(kabe)) {
        bool h = toca(); if (raro) return false;
        if (!h) kabe = 1;
        else { const double x0 = x, y0 = y; for (int k = 0; k < 25; k++) { x = F(x0 + s4[k] * (5 + k * 4)); y = F(y0 + c4[k] * (5 + k * 4)); h = toca(); if (raro) return false; if (!h) { kabe = 1; break; } } }
    }
    const double sm = std::sin(md * kRad), cm = std::cos(md * kRad); x = F(x + sm * ms * len); y = F(y + cm * ms * len);
    const double x0 = x, y0 = y; int fin = 0; const bool izq = ncmp(lado, 0) == 0, der = ncmp(lado, 1) == 0; const double am = (izq ? md - 90 : md + 90) * kRad, sa = std::sin(am), ca = std::cos(am);
    for (int k = 0; k < 11; k++) {
        if (izq || der) { x = F(x0 + sa * (5 - k)); y = F(y0 + ca * (5 - k)); }
        const bool h = toca(); if (raro) return false; if (h) prim = 1;
        if (k == 1 && !h) { noCol += 1; x = x0; y = y0; fin = -1; break; }
        if (k > 1) { noCol = 0; if (!h) break; }
        if (k == 10) { x = x0; y = y0; fin = 1; }
    }
    if (ncmp(noCol, 4) <= 0) {
        if (fin == 1) { x = F(x - sm * ms * len); y = F(y - cm * ms * len); if (izq) md += 90; if (der) md -= 90; }
        if (fin == -1) { x = F(x - sm * ms); y = F(y - cm * ms); if (izq && ncmp(dir360(md), 0) != 0) md -= 90; if (der) md += 90; }
    }
    auto W = [&](int c, double v) { npon(varRef(guestOf(s), c), v); }; auto B = [&](int v, double q) { G->setBuiltin(v, s, -1, Value(q)); };
    W(C.kabe, kabe); W(C.primera, prim); W(C.noCol, noCol); W(C.dirM, md); s->image_speed = len; B(BV_X, x); B(BV_Y, y); B(BV_XSCALE, 0.5); B(BV_YSCALE, 0.5);
    if (ncmp(s->image_index, G->imageNumber(s) - 0.5) >= 0) G->destroyInstance(s);
    return true;
}
static void barre(Instance* s, double radio) {   // mp_sweeper(radio), con el original si hace falta
    if (barreMp(s, radio)) return;
    static const int f = gFnByName["gml_Script_mp_sweeper"]; const uint32_t p = galloc(4), ar = newSlot(), res = newSlot(), g = guestOf(s);
    rraw(ar, radio); ST32(p, ar); gCtx.push_back({s, s}); const uint32_t a[5] = {g, g, res, 1, p}; runFn(f, a, 5); gCtx.pop_back(); rfree(res); gfree(res); gfree(ar); gfree(p);
}
static bool dibujaBloque(Instance* s) {   // gml_Object_NSenemy_0_1b_Draw_0: los bloques de la segunda fase de Reimu
    const Cas& C = cas(); double giro, golpe, flash; if (!nnum(slotPeek(s, C.giro), giro) || !nnum(slotPeek(s, C.golpe), golpe) || !nnum(slotPeek(s, C.flashD), flash) || verdad(flash)) return false;
    if (fueraDeCamara(s, 128, 128)) return true;
    const double dx = std::sin(giro * 1.2 * kRad) * (2.5 * std::cos(giro * QD(0x3ff6666666666666ull) * kRad)), dy = std::cos(giro * 1.6 * kRad) * (2.5 * std::sin(giro * kRad));
    double sub = (double)(int32_t)cvtt_d(s->image_index); if (sub < 0) sub = s->image_index;
    G->drawSpriteFrame(s->sprite, sub, (double)(float)((double)s->x + golpe + dx), (double)(float)((double)s->y + dy), (double)(float)s->xscale, (double)(float)s->yscale, (double)(float)s->angle, 0xFFFFFF, 1);
    barre(s, 48); return true;
}
// Array corriente de numeros: fila r con al menos n columnas; 0 si no
static uint32_t filaDe(uint32_t p, uint32_t r, uint32_t n) {
    if (!p || rkind(p) != K_ARRAY) return 0; const uint32_t a = LD32(p); if (!a || r >= LD32(a + 16)) return 0;
    const uint32_t h = LD32(a + 4) + 8 * r, d = LD32(h + 4); if (!d || LD32(h) < n) return 0;
    for (uint32_t k = 0; k < n; k++) if (rkind(d + 16 * k) != K_REAL) return 0;
    return d;
}
static uint32_t filas(uint32_t p) { return p && rkind(p) == K_ARRAY && LD32(p) ? LD32(LD32(p) + 16) : 0; }
static inline double celda(uint32_t d, int k) { return QD(LD64(d + 16 * k)); }
static void rectN(float x1, float y1, float x2, float y2) {   // draw_rectangle(x1, y1, x2, y2, false) con el color y la transparencia puestos
    float xy[8] = {x1, y1, x2 + 1, y1, x2 + 1, y2 + 1, x1, y2 + 1}, uv[8] = {0}; const uint32_t cc = G->drawColour; uint32_t c4[4] = {cc, cc, cc, cc}; gfx::quad(-1, xy, uv, c4, (float)G->drawAlpha);
}
static void lineaN(double x1, double y1, double x2, double y2, double w) { gfx::line((float)x1, (float)y1, (float)x2, (float)y2, G->drawColour, G->drawColour, (float)G->drawAlpha, (float)w); }
static bool dibujaMedusa(Instance* s) {   // gml_Object_NSenemy_0_81_Draw_0: cinco tentaculos de 14 rayas
    const Cas& C = cas(); double des, golpe, flash, jel, asi[5]; if (!nnum(slotPeek(s, C.tempDes), des) || !nnum(slotPeek(s, C.golpe), golpe) || !nnum(slotPeek(s, C.flashD), flash) || !nnum(slotPeek(s, C.jel), jel) || verdad(des) || verdad(flash)) return false;
    for (int k = 0; k < 5; k++) if (!nnum(slotPeek(s, C.asi[k]), asi[k])) return false;
    uint32_t n; if (!nfila(slotPeek(s, C.ax), n)) return false; const uint32_t ax = filaDe(slotPeek(s, C.ax), 0, std::min(n, 28u)), ay = filaDe(slotPeek(s, C.ay), 0, std::min(n, 28u)); if (!ax || !ay) return false;
    if (fueraDeCamara(s, 128, 128)) return true;
    const double x = s->x, y = s->y; double sub = (double)(int32_t)cvtt_d(s->image_index); if (sub < 0) sub = s->image_index;
    G->drawSpriteFrame(s->sprite, sub, (double)(float)(x + golpe), y, (double)(float)s->xscale, (double)(float)s->yscale, 0, 0xFFFFFF, 1);
    if (n > 30) {
        G->drawColour = rgbi(168, 239, 242); double sy = 0, sx = 0; const double base = 10 + std::cos(jel * kRad) * 2, giro = jel * 0.2;
        double alto[5]; for (int j = 0; j < 5; j++) alto[j] = std::cos((j - 2) * 22.5 * kRad) * 2;
        for (int i = 0; i < 14; i++) {
            sy += (celda(ay, 2 * i + 1) - 1 - celda(ay, 2 * i)) * 0.15; sx += (celda(ax, 2 * i + 1) - celda(ax, 2 * i)) * 0.5;
            const double q = sy * 0.25, v = (q + 1) * i, yb = y + base + v;
            for (int j = 0; j < 5; j++) { const double k = j - 2, px = x - k * 2 + sy * k + sx + std::sin((asi[j] + giro + 5 * i) * kRad) * (i * 0.5); lineaN(px, yb + alto[j], px, yb + (q + 2) + alto[j], 1); }
        }
    }
    G->drawColour = 0xFFFFFF; barre(s, 32); return true;
}
static bool superficie(double id) { static BuiltinFn f = builtinRegistry()["surface_exists"]; Ctx cx{nullptr, nullptr}; Value a[1] = {Value(id)}; return f && f(*G, cx, a, 1).num() > 0.5; }
static void llama(const char* n, std::initializer_list<double> l) { Value a[8]; int k = 0; for (double v : l) a[k++] = Value(v); Ctx cx{nullptr, nullptr}; builtinRegistry()[n](*G, cx, a, k); }
static bool dibujaAgua(Instance* s) {   // gml_Object_water_ob_Draw_0
    const Cas& C = cas(); Instance* j = primero(7); double xs, ys, listo, sup, onda, on, par, normal; const uint32_t sl = slotPeek(s, C.salpica);
    if (!j || !nnum(slotPeek(s, C.xs), xs) || !nnum(slotPeek(s, C.ys), ys) || !nnum(slotPeek(s, C.listo), listo) || !nnum(slotPeek(s, C.onda), onda) || !nnum(slotPeek(s, C.salpOn), on) || !nnum(slotPeek(j, C.pause), par) || !nnum(IMG(0x117ccc8u), normal)) return false;
    const double cx = G->views[0].xview, cy = G->views[0].yview, x = s->x, y = s->y;
    const bool fuera = ncmp(x + 64 * xs, cx) < 0 || ncmp(y + 64 * ys, cy) < 0 || ncmp(x, cx + 640) > 0 || ncmp(y, cy + 360) > 0;
    if (fuera || !verdad(listo)) { npon(varRef(guestOf(s), C.abajo), 0); return true; }
    if (!nnum(slotPeek(s, C.supA), sup) || !superficie(sup) || !(onda > 0)) return false;
    const double tope = 64 / onda * xs; int n = 0; while (ncmp(n, tope) < 0) if (++n > 4000) return false;
    const uint32_t ni = filaDe(slotPeek(s, C.nivel), 0, n + 1), ve = filaDe(slotPeek(s, C.velo), 0, n); if (n && (!ni || !ve)) return false;
    const bool espuma = filas(sl) >= 4; uint32_t es[10]; if (espuma) for (int k = 0; k < 10; k++) if (!(es[k] = filaDe(sl, k, 3))) return false;
    npon(varRef(guestOf(s), C.abajo), 0); llama("surface_set_target", {sup}); G->drawColour = 0; rectN(0, 0, 1024, 512);
    if (espuma) for (int k = 0; k < 10; k++) { double sub = (double)(int32_t)cvtt_d(celda(es[k], 0)); if (sub < 0) sub = s->image_index; G->drawSpriteFrame(868, sub, (double)(float)(0 + on * 2 + celda(es[k], 1)), (double)(float)(128 + celda(es[k], 2)), 1, 1, 0, 0xFFFFFF, G->drawAlpha); }
    const float base = (float)(128 + ys * 64); const uint32_t azul = verdad(par) ? 0x808080 : 0xFFFF00;
    for (int k = 0; k < n; k++) {
        const double w = k * onda, h = celda(ni, k); const float x1 = (float)w, x2 = (float)(onda - 1 + w);
        if (espuma) { G->drawColour = 0; rectN(x1, (float)(128 + h + 2), x2, base); }
        G->drawAlpha = (double)0.1f; G->drawColour = azul; rectN(x1, (float)(128 + h + 1), x2, base); G->drawColour = 0xFFFFFF;
        double g = (std::fabs(h) + std::fabs(celda(ve, k))) * 0.5; if (ncmp(g, 1) >= 0) g = 1;
        G->drawAlpha = 0.75; lineaN(w, 128 + h, onda + w, 128 + celda(ni, k + 1), 1 + g); G->drawAlpha = 1;
    }
    llama("surface_reset_target", {}); llama("gpu_set_blendmode", {1}); llama("draw_surface", {sup, x, y - 128}); llama("gpu_set_blendmode", {normal}); return true;
}
static bool dibujaCascada(Instance* s) {   // gml_Object_wall_water_ob_Draw_0
    const Cas& C = cas(); Instance* j = primero(7); double ys, sup, anim, t1, t2, lento, par, cero; const uint32_t li = slotPeek(s, C.izqA), ld = slotPeek(s, C.derA);
    if (!j || !nnum(slotPeek(s, C.ys), ys) || !nnum(slotPeek(s, C.supM), sup) || !nnum(slotPeek(s, C.animA), anim) || !nnum(slotPeek(s, C.tex1), t1) || !nnum(slotPeek(s, C.tex2), t2) || !nnum(slotPeek(j, C.slow), lento) || !nnum(slotPeek(j, C.pause), par) || !nnum(IMG(0x117cd18u), cero) || cero != 0 || !superficie(sup)) return false;
    const double tope = ys * 8; int n = 0; const bool bordes = ncmp(filas(li), tope) >= 0; if (bordes) while (ncmp(n, tope) < 0) if (++n > 400) return false;
    static std::vector<uint32_t> L, R; L.resize(n + 1); R.resize(n + 1); if (n) for (int k = 0; k <= n; k++) if (!(L[k] = filaDe(li, k, 3)) || !(R[k] = filaDe(ld, k, 3))) return false;
    const double x = s->x, y = s->y, a = anim * 12 * kRad;
    G->drawSpriteFrame(871, 0, x, y, (double)(float)(1 + std::sin(a) * 0.1), (double)(float)(1 + std::cos(a) * 0.2), 0, 0xFFFFFF, 0.5);
    llama("surface_set_target", {sup}); G->drawColour = 0; rectN(0, 0, 128, 128); G->drawColour = 0xFFFFFF;
    auto T = [&](int spr, double v) { G->drawSpriteFrame(spr, 0, 64, (double)(float)v, 1, 1, 0, 0xFFFFFF, G->drawAlpha); }; const bool mas4 = ncmp(ys, 4) > 0, mas8 = ncmp(ys, 8) > 0; const int spr = verdad(lento) || verdad(par) ? 867 : 865;
    T(spr, -128 + t1); T(spr, t1); if (mas4) T(spr, 128 + t1); if (mas8) T(spr, 256 + t1);
    T(866, -128 + t2); T(866, t2); if (mas4) T(866, 128 + t1); if (mas8) T(866, 256 + t1);
    G->drawColour = 0;
    for (int k = 0; k < n; k++) {
        double p = 64 + celda(L[k], 0) - 8, q = 64 + celda(L[k + 1], 0) - 8; rectN(0, (float)(4 * k), (float)((ncmp(p, q) < 0 ? p : q) + celda(L[k], 2)), (float)(4 * (k + 1)));
        p = 64 + celda(R[k], 0) + 8; q = 64 + celda(R[k + 1], 0) + 8; rectN((float)((ncmp(p, q) <= 0 ? q : p) + 1 + celda(R[k], 2)), (float)(4 * k), 128, (float)(4 * (k + 1)));
    }
    G->drawColour = 0xFFFFFF; llama("surface_reset_target", {}); llama("gpu_set_blendmode", {1}); llama("draw_surface_part", {sup, 0, 0, 128, ys * 32, x - 64, y}); llama("gpu_set_blendmode", {0}); G->drawAlpha = (double)0.3f;
    for (int k = 0; k < n; k++) {
        const double y1 = y + 4 * k, y2 = y + 4 * (k + 1); lineaN(x + celda(L[k], 0) - 8 + celda(L[k], 2), y1, x + celda(L[k + 1], 0) - 8 + celda(L[k + 1], 2), y2, 1);
        lineaN(x + celda(R[k], 0) + 8 + celda(R[k], 2), y1, x + celda(R[k + 1], 0) + 8 + celda(R[k + 1], 2), y2, 1);
    }
    G->drawAlpha = 1; return true;
}
// Niebla de la arena de Nitori y Flandre: unos 230 puntos que giran hacia fuera; cada uno dibuja el trozo hasta sus tres vecinos
static inline Instance* nInst(uint32_t p, bool& raro) {   // instancia de una variable; raro: no es un identificador corriente
    double v; if (!nnum(p, v) || (v != -1 && v < 100000)) { raro = true; return nullptr; } return v < 0 ? nullptr : G->findInstance((int)v);
}
static bool pasoNiebla(Instance* s) {   // gml_Object_boss_cloud_point_Step_0
    if (const int q = nPausa(s)) return q > 0;
    const Cas& C = cas(); Instance* j = primero(7); const uint32_t g = LD32(gGlobalBlk + 4); bool raro = false; double on, par, sig, tx, ty, dir, vel, rot, va, len;
    Instance* a = nInst(slotPeek(s, C.amo), raro); if (!a || !j || !g || !nnum(slotPeek(j, C.pauseon), on) || !nnum(slotPeek(j, C.pause), par) || !nnum(slotPeek(j, C.resume), sig)) return false;
    if (!nnum(slotPeek(s, C.tx), tx) || !nnum(slotPeek(s, C.ty), ty) || !nnum(slotPeek(s, C.dir), dir) || !nnum(slotPeek(s, C.vel2), vel) || !nnum(slotPeek(s, C.rot), rot) || !nnum(slotPeek(a, C.velAmo), va) || !nnum(g + 16 * C.lento, len)) return false;
    if (!verdad(par) && ncmp(sig, 1) == 0) return false;   // el tiempo se reanuda: lo hace el original
    auto W = [&](int c) { return varRef(guestOf(s), c); };
    if (ncmp(on, 1) == 0) npon(W(C.imgsp2), s->image_speed);   // theworld()
    if (verdad(par)) s->image_speed = 0;
    else {
        const double rad = QD(0x3f91df46a2529d3aull); tx += std::sin(dir * rad) * vel * len; ty += std::cos(dir * rad) * vel * len; rraw(W(C.tx), tx); rraw(W(C.ty), ty);
        if (ncmp(rot, 90) < 0) { rot += 0.1 * va * len; rraw(W(C.rot), rot); }
        const double d = 1 - std::cos(rot * rad); rraw(W(C.vel2), vel + d * d);
        if (ncmp(s->x, (double)a->x + 1100) >= 0 || ncmp(s->x, (double)a->x - 1100) <= 0 || ncmp(s->y, (double)a->y + 1100) >= 0 || ncmp(s->y, (double)a->y - 1100) <= 0) G->destroyInstance(s);
    }
    G->setBuiltin(BV_X, s, -1, Value((double)a->x + tx)); G->setBuiltin(BV_Y, s, -1, Value((double)a->y + ty)); return true;
}
static long gNieblaFuera = 0;
static bool dibujaNiebla(Instance* s) {   // gml_Object_boss_cloud_point_Draw_0
    const Cas& C = cas(); Instance *m = primero(227), *j = primero(7), *n = primero(281); bool raro = false; double mx, my, mueve, par, rojo, al, img;
    if (!m || !j || !n || !nnum(slotPeek(m, C.mapx), mx) || !nnum(slotPeek(m, C.mapy), my) || !nnum(slotPeek(j, C.pause), par) || !nnum(slotPeek(n, C.rojo), rojo) || !nnum(slotPeek(s, C.img), img)) return false;
    Instance *a = nInst(slotPeek(s, C.amo), raro), *v[3] = {nInst(slotPeek(s, C.izq), raro), nInst(slotPeek(s, C.abDer), raro), nInst(slotPeek(s, C.abIzq), raro)}; if (raro) return false;
    if (ncmp(mx, 21) > 0 || ncmp(my, 1) > 0 || !a) return true;
    if (!nnum(slotPeek(a, C.moveOn), mueve) || !nnum(slotPeek(a, C.alfa), al)) return false;
    if (!verdad(mueve) || !v[0] || !v[1] || !v[2]) return true;
    const float xy[8] = {s->x, s->y, v[0]->x, v[0]->y, v[2]->x, v[2]->y, v[1]->x, v[1]->y};
    const ViewState& w = G->views[0]; const auto X = std::minmax({xy[0], xy[2], xy[4], xy[6]}), Y = std::minmax({xy[1], xy[3], xy[5], xy[7]});   // la mayoria cae fuera de la pantalla
    if (w.visible && w.angle == 0 && w.wview > 0 && (X.second < w.xview - 16 || X.first > w.xview + w.wview + 16 || Y.second < w.yview - 16 || Y.first > w.yview + w.hview + 16)) { gNieblaFuera++; return true; }
    auto D = [&](int sp, double alfa) {
        if (sp >= (int)G->sprites.size() || G->sprites[sp].frames.empty()) return; const int k = (int)G->sprites[sp].frames.size(); const SFrame& f = G->sprites[sp].frames[((int)std::floor(img) % k + k) % k];
        const float uv[8] = {(float)f.sx, (float)f.sy, (float)(f.sx + f.sw), (float)f.sy, (float)(f.sx + f.sw), (float)(f.sy + f.sh), (float)f.sx, (float)(f.sy + f.sh)}; const uint32_t cc[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF};
        gfx::quad(f.tex, xy, uv, cc, (float)alfa);
    };
    if (verdad(par)) { D(802, al); return true; }
    if (ncmp(rojo, 0) > 0) D(803, al * rojo);
    if (ncmp(rojo, 1) < 0) D(793, al);
    return true;
}
static bool nativo(int fn, Instance* s) {
    static std::vector<signed char> cual;
    if (cual.empty()) {
        static const char* n[kNat] = {"gml_Object_mp_get_ob_Step_0", "gml_Object_mp_get_ob_Draw_0", "gml_Object_player_bullet_effect_Step_0", "gml_Object_player_bullet_effect_Draw_0", "gml_Object_rain_ob_Step_0", "gml_Object_juel_Step_0", "gml_Object_boss_cloud_point_Step_0", "gml_Object_boss_cloud_point_Draw_0", "gml_Object_tracing_smoke_Step_0", "gml_Object_NSenemy_0_1b_Draw_0", "gml_Object_NSenemy_0_81_Draw_0", "gml_Object_water_ob_Draw_0", "gml_Object_wall_water_ob_Draw_0"};
        static const std::pair<int, const char*> casillas[] = {{0x4af, "pauseon"}, {0x4a7, "pause"}, {0x4fe, "resume"}, {0x2af, "imgsp"}, {0x544, "second_jump_mode"}, {0x40e, "move_speed"}, {0x178, "dir"}, {0x5c9, "slow_speed"}, {0x47d, "outframe"},
            {0x47c, "outacceleration"}, {0x184, "dis_x"}, {0x185, "dis_y"}, {0x34e, "knock_back"}, {0x277, "homing"}, {0x748, "x_array"}, {0x773, "y_array"}, {0x556, "set_index"}, {0x613, "steam_china"}, {0x479, "out_dir"}};
        bool ok = true; for (auto& q : casillas) ok = ok && gVarName[q.first] == q.second;   // las tablas del juego son las esperadas
        cual.assign(XL_N, -1); if (ok) for (int k = 0; k < XL_N; k++) for (int m = 0; m < (cas().ok ? kNat : 4); m++) if (!strcmp(XL_NAME[k], n[m])) cual[k] = (signed char)m;
        logf("[atajos] destellos, chispas, lluvia, gemas y niebla nativos: %s%c", ok ? "listos" : "tablas distintas, se queda el original", 10);
    }
    const int m = cual[fn]; if (m < 0 || !s) return false;
    const bool r = m == 0 ? pasoDestello(s) : m == 1 ? dibujaDestello(s) : m == 2 ? pasoChispa(s) : m == 3 ? dibujaChispa(s) : m == 4 ? pasoLluvia(s) : m == 5 ? pasoGema(s) : m == 6 ? pasoNiebla(s) : m == 7 ? dibujaNiebla(s) : m == 8 ? pasoHumo(s) : m == 9 ? dibujaBloque(s) : m == 10 ? dibujaMedusa(s) : m == 11 ? dibujaAgua(s) : dibujaCascada(s);
    (r ? gNatN : gNatOrig)[m]++; return r;
}
static double gPeorUs = 0; static int gPeorFn = -1;
std::string yycPeorEvento(bool limpia) {
    if (gPeorFn < 0) return ""; char b[160]; std::snprintf(b, sizeof b, " | peor evento %s %.1f ms", XL_NAME[gPeorFn] + 4, gPeorUs / 1000); if (limpia) { gPeorUs = 0; gPeorFn = -1; } return b;
}
// Recorte (regla: se pueden recortar efectos, con interruptor): el fondo de stage06 dibuja 30 haces de ~36 lineas; se dibuja
// uno de cada dos (Draw no cambia el estado: comprobado en PC). VS_RECORTE=0 o save/sinrapidas: completo.
int gRecorte = 1;
// Pantalla inicial (objeto on_game): en el port solo se eligen volumen general e idioma. La resolucion y el vsync son fijos, asi
// que no se ensenan. Arriba/abajo elige la fila; izquierda/derecha la cambia; cualquier boton empieza. La logica sigue siendo la
// del juego: solo se le esconde la cruceta. VS_INICIAL=0 o save/sininicial: la original.
bool gInicial = true; std::string gSteamVer;
bool yycInstSetN(Instance* i, const std::string& n, double v); bool yycInstGetN(Instance* i, const std::string& n, double& v);
static int gIniFila = 0;   // 0 volumen, 1 idioma
static Instance* iniMando() { for (auto& p : G->insts) if (p && p->alive && p->obj == 2) return p.get(); return nullptr; }   // obj2: input_task
static double iniVar(Instance* i, const char* n) { double v = 0; yycInstGetN(i, n, v); return v; }
static void iniPaso(int fn, Instance* s) {
    static int izq = 0, der = 0; static const char* n[4] = {"button_up_count", "button_down_count", "button_left", "button_right"}; double v[4] = {0, 0, 0, 0};
    Instance* m = iniMando(); const bool quieto = iniVar(s, "goto") != 0; double idioma = 0;
    if (iniVar(s, "count") >= 1) yycInstSetN(s, "select_v", 3);   // pantalla completa, tambien en config.ini
    if (m) {
        for (int k = 0; k < 4; k++) v[k] = iniVar(m, n[k]);
        if (!quieto && (v[0] == 1 || v[1] == 1)) gIniFila ^= 1;
        izq = v[2] ? izq + 1 : 0; der = v[3] ? der + 1 : 0;
        if (!quieto && gIniFila == 1 && yycGlobalGetN("language", idioma)) {
            auto toca = [](int c) { return c == 1 || (c >= 30 && c % 12 == 0); };
            const int d = (toca(der) ? 1 : 0) - (toca(izq) ? 1 : 0); if (d) yycGlobalSetN("language", ((int)idioma + d + 6) % 6);
        }
        for (int k = 0; k < (gIniFila == 1 ? 4 : 2); k++) yycInstSetN(m, n[k], 0);
    }
    uint32_t a[2] = {guestOf(s), guestOf(s)}; gCtx.push_back({s, s}); runFn(fn, a, 2); gCtx.pop_back();
    if (m && m->alive) for (int k = 0; k < (gIniFila == 1 ? 4 : 2); k++) yycInstSetN(m, n[k], v[k]);
}
static bool iniDibuja(Instance* s) {
    Game& g = *G; double fuente = 0, vol = 0, idi = 0, china = 0; yycGlobalGetN("steam_china", china);
    if (china || !yycGlobalGetN("font7", fuente) || !yycGlobalGetN("sound", vol) || !yycGlobalGetN("language", idi)) return false;
    static const char* kIdioma[6] = {"JAPANESE", "ENGLISH", "CHINESE", "KOREAN", "FRENCH", "GERMAN"};
    const uint32_t N = 0, B = 0xFFFFFF; const int f0 = g.fontCur, h0 = g.drawHalign; if (fuente < 1000) return false; g.fontCur = (int)fuente - 1000;
    auto caja = [](float x1, float y1, float x2, float y2, uint32_t c) { float xy[8] = {x1, y1, x2, y1, x2, y2, x1, y2}, uv[8] = {0}; uint32_t c4[4] = {c, c, c, c}; gfx::quad(-1, xy, uv, c4, 1); };
    auto pon = [&](double x, double y, const std::string& t, int al, uint32_t c) { g.drawHalign = al; g.drawText(x, y, t, 1, 1, 0, c, c, c, c, 1, -1, -1); };
    g.drawSpriteFrame(681, 0, 0, 0, 1, 1, 0, B, 1);
    const int v = (int)std::max(0.0, std::min(100.0, vol));
    const char* nom[2] = {"SOUND VOLUME", "LANGUAGE"}; const std::string val[2] = {"[ " + std::to_string(v) + " ]", std::string("[ ") + kIdioma[((int)idi % 6 + 6) % 6] + " ]"};
    const float y[2] = {120, 172};
    for (int k = 0; k < 2; k++) {
        const bool sel = gIniFila == k; if (sel) caja(180, y[k] - 3, 460, y[k] + 11, N);
        pon(186, y[k], nom[k], 0, sel ? B : N); pon(410, y[k], val[k], 1, sel ? B : N);
    }
    caja(180, 137, 460, 147, N); caja(182, 139, 458, 145, B); caja(182, 139, 182 + 276 * v / 100.f, 145, N);
    pon(320, 206, "[UP][DOWN] SELECT   [LEFT][RIGHT] CHANGE", 1, N);
    if (!gSteamVer.empty()) pon(40, 296, "STEAM VER " + gSteamVer.substr(0, gSteamVer.find(' ')), 0, N);
    const bool luz = iniVar(s, "anim_count") >= 20; caja(440, 291, 601, 305, N); if (!luz) caja(441, 292, 600, 304, B);
    pon(520, 295, "PRESS ANY BUTTON", 1, luz ? B : N);
    g.fontCur = f0; g.drawHalign = h0; return true;
}
static bool inicial(int fn, Instance* s) {
    static int fp = -2, fd = -2;
    if (fp == -2) { fp = fd = -1; if (const char* e = getenv("VS_INICIAL")) gInicial = atoi(e) != 0;
        for (int k = 0; k < XL_N; k++) { if (!strcmp(XL_NAME[k], "gml_Object_on_game_Step_0")) fp = k; if (!strcmp(XL_NAME[k], "gml_Object_on_game_Draw_0")) fd = k; } }
    if (!gInicial || !s || (fn != fp && fn != fd)) return false;
    if (fn == fd) return iniDibuja(s);
    iniPaso(fn, s); return true;
}
Value yycCall(Game&, int fn, Ctx& x, Value* args, int argc) {
    if (fn < 0 || fn >= XL_N) return Value();
    if (!gDepth && inicial(fn, x.self)) return Value();
    { static int fl = -2; if (fl == -2) { fl = -1; for (int k = 0; k < XL_N; k++) if (!strcmp(XL_NAME[k], "gml_Object_stage06_back_line2_Draw_0")) fl = k; }
      static unsigned turno = 0; if (gRecorte && fn == fl && !gDepth && (turno++ & 1)) return Value(); }   // 30 por fotograma: siempre los mismos
#ifndef __vita__
    static const bool puro = getenv("YYC_DRAWPURO"); struct Puro { int fn = -1; uint64_t h0 = 0; ~Puro() { if (fn >= 0) { auto& e = gDrawPuro[XL_NAME[fn]]; e.first++; e.second += hashTodo() != h0; } } } puro_;
    if (puro && !gDepth && strstr(XL_NAME[fn], "_Draw_")) { puro_.fn = fn; puro_.h0 = hashTodo(); }
#endif
    const bool med = gYycPerf && !gDepth; const double t0 = med ? momoNowUs() : 0;
    struct Med { bool on; int fn; double t0; ~Med() { if (!on) return; if (gPerfUs.empty()) { gPerfUs.assign(XL_N, 0); gPerfN.assign(XL_N, 0); } const double dt = momoNowUs() - t0; gPerfUs[fn] += dt; gPerfN[fn]++; if (dt > gPeorUs) { gPeorUs = dt; gPeorFn = fn; } } } med_{med, fn, t0};
    if (gNativos && !gDepth && nativo(fn, x.self)) return Value();
    gCtx.push_back({x.self, x.other}); Value r;
    uint32_t gs = guestOf(x.self), go = guestOf(x.other ? x.other : x.self);
    if (!strncmp(XL_NAME[fn], "gml_Script_", 11)) {
        uint32_t res = newSlot(), arr = galloc(4 * (argc + 1));
        for (int k = 0; k < argc; k++) { uint32_t a = galloc(16); fromValue(a, args[k]); ST32(arr + 4 * k, a); }
        uint32_t a[5] = {gs, go, res, (uint32_t)argc, arr}; runFn(fn, a, 5); r = toValue(res);
        for (int k = 0; k < argc; k++) { uint32_t p = LD32(arr + 4 * k); rfree(p); gfree(p); }
        gfree(arr); rfree(res); gfree(res);
    } else { uint32_t a[2] = {gs, go}; runFn(fn, a, 2); }
    gCtx.pop_back(); return r;
}
static bool loadImage(std::string& err) {
    FILE* f = fopen(gYycExe.c_str(), "rb"); if (!f) { err = "no se puede abrir " + gYycExe; return false; }
    std::vector<uint8_t> h(4096); size_t n = fread(h.data(), 1, h.size(), f);
    auto u32 = [&](uint32_t o) { uint32_t v = 0; if (o + 4 <= n) memcpy(&v, &h[o], 4); return v; };
    uint32_t pe = u32(60);
    if (u32(pe) != 0x4550 || (u32(pe + 4) & 0xffff) != 0x14c || u32(pe + 52) != 0x400000) { err = "no es el ejecutable de Windows esperado"; fclose(f); return false; }
    gmem = (uint8_t*)calloc(1, WSIZE); if (!gmem) { err = "sin memoria para el invitado"; fclose(f); return false; }
#ifdef VS_DIRECTO
    g_delta = (uint32_t)(uintptr_t)gmem - 0x00fbb000u;
    if (const char* e = dx_carga(gYycExe.c_str(), "ux0:data/lunanights/codigo.bin")) { err = e; fclose(f); return false; }
#else
    gmemb = (uint8_t*)((uintptr_t)gmem - WBASE);
#endif
    gHeapTop = ARENA;
    uint32_t ns = u32(pe + 4) >> 16, so = pe + 24 + (u32(pe + 20) & 0xffff);
    for (uint32_t k = 0; k < ns; k++) {
        uint32_t vs = u32(so + 40 * k + 8), va = 0x400000 + u32(so + 40 * k + 12), rs = u32(so + 40 * k + 16), ro = u32(so + 40 * k + 20), m = std::min(vs, rs);
        if (va < 0x00fbb000u || va + m > 0x13d8000) continue;
        fseek(f, ro, SEEK_SET); if (fread(P(va + XL_D), 1, m, f) != m) { err = "lectura incompleta"; fclose(f); return false; }
    }
#ifdef VS_DIRECTO   // reubicar los datos con la tabla .reloc del ejecutable (el codigo ya va traducido)
    {
        uint32_t ova = u32(pe + 24 + 96 + 40), osz = u32(pe + 24 + 96 + 44), off = 0;
        for (uint32_t k = 0; k < ns; k++) { uint32_t va = u32(so + 40 * k + 12), rs = u32(so + 40 * k + 16), ro = u32(so + 40 * k + 20); if (ova >= va && ova < va + rs) off = ro + ova - va; }
        std::vector<uint8_t> r(osz); if (!off || fseek(f, off, SEEK_SET) || fread(r.data(), 1, osz, f) != osz) { err = "sin tabla de reubicacion"; fclose(f); return false; }
        for (uint32_t p = 0; p + 8 <= osz;) {
            uint32_t page, bs; memcpy(&page, &r[p], 4); memcpy(&bs, &r[p + 4], 4); if (bs < 8) break;
            for (uint32_t k = 8; k + 2 <= bs; k += 2) { uint16_t e; memcpy(&e, &r[p + k], 2); uint32_t a = 0x400000 + page + (e & 4095); if ((e >> 12) == 3 && a >= 0x00fbb000u && a + 4 <= 0x13d8000) ST32(a + XL_D, LD32(a + XL_D) + XL_D); }
            p += bs;
        }
    }
#endif
    fclose(f);
    if (gstr(LD32(VARTAB)) != "absorber" || gstr(LD32(FUNTAB)) != "collision_point") { err = "version del juego distinta de la esperada"; return false; }
    return true;
}
bool yycOn() { return gOn; }
extern bool gMomoDraw;
bool yycInit(Game& g, std::string& err) {
    G = &g; if (!loadImage(err)) return false;
    if (const char* r = getenv("VS_RAPIDAS")) xl_rapidas = atoi(r);
    if (const char* r = getenv("VS_PUENTE")) gPuente = atoi(r) != 0;
    if (const char* r = getenv("VS_SALTO")) gSalto = atoi(r);
    if (const char* r = getenv("VS_RECORTE")) gRecorte = atoi(r);
    if (const char* r = getenv("VS_PUNTOS")) gPuntos = atoi(r);
    if (const char* r = getenv("VS_COLC")) gColC = atoi(r);
    if (const char* r = getenv("VS_FILTROC")) gFiltroC = atoi(r) != 0;
    if (const char* r = getenv("VS_NATIVOS")) gNativos = atoi(r) != 0;
    if (const char* r = getenv("VS_SUELO")) gSuelo = atoi(r);
    if (const char* r = getenv("VS_GUIONES")) gGuiones = atoi(r);
    if (const char* r = getenv("VS_SILUETAS")) gfx::gSiluetas = atoi(r) != 0;
    if (const char* r = getenv("VS_DIRECTA")) gDirecta = atoi(r) != 0;
    if (getenv("YYC_PERF")) { gYycPerf = true; gYycLentoUs = atof(getenv("YYC_PERF")); }   // YYC_PERF=2 (o save/yycperfil con un 2): tambien cada funcion integrada (cuesta mucho en la Vita)
    gVtable = galloc(64); for (int k = 0; k < 8; k++) ST32(gVtable + 4 * k, 0x03ff8100u + 4 * k);
    ST32(gVtable + 4, MAGIC_GETREF);
    gGlobalBlk = galloc(112); ST32(gGlobalBlk, gVtable); ST32(PGLOBAL, gGlobalBlk); gZero = galloc(16);
    for (int i = 0; i < XL_N; i++) gFnByName[XL_NAME[i]] = i;
    static const char* extra[] = {"view_camera", "view_surface_id", "os_type", "display_aa", "sprite_xoffset", "sprite_yoffset"};
    static const char* juego[] = {"col_ar", "array", "volume", "decode_array", "arr", "pnx", "skill_a", "list", "default"};   // del juego, sin casilla fija
    auto en = [](const char* const* l, size_t m, const std::string& n) { for (size_t k = 0; k < m; k++) if (n == l[k]) return true; return false; };
    int k = 0; gVarName.resize(3100);
    for (uint32_t p = VARTAB; p < VAREND; p += 8, k++) {
        std::string n = gstr(LD32(p)); uint32_t id = LD32(p + 4);
        if (id == 0xffffffffu && en(juego, 9, n)) { static int s = 3000; id = s++; gVarName[id] = n; gSlotByName[n] = (int)id; ST32(p + 4, 100000 + id); continue; }
        if (id != 0xffffffffu) { if (id < gVarName.size()) gVarName[id] = n; gSlotByName[n] = (int)id; continue; }
        int bv = builtinVarByName(n); if (!bv && !en(extra, 6, n)) logf("[yyc] variable integrada sin soporte: %s\n", n.c_str());
        ST32(p + 4, (uint32_t)gBName.size()); gBName.push_back(n); gBv.push_back(bv);
    }
    for (auto& q : gSlotByName) if (q.second >= (int)NCAS && gDirecta) { gDirecta = false; logf("[yyc] casilla %d fuera de las tablas: tablas apagadas\n", q.second); }
    if (gDirecta) if (uint32_t t = tablaNueva()) { ST32(gGlobalBlk + 4, t); gTabUso++; gGlobalSlots.resize(NCAS); for (uint32_t s = 0; s < NCAS; s++) gGlobalSlots[s] = t + 16 * s; }
    int nf = 0, ok = 0;
    for (uint32_t p = FUNTAB; p < FUNEND; p += 8, nf++) {
        std::string n = gstr(LD32(p)); ST32(p + 4, (uint32_t)nf); gLName.push_back(n); gLFn.push_back(findBuiltin(n));
        int kd = n == "array_length_1d" ? 1 : n == "array_height_2d" ? 2 : n == "@@NewGMLArray@@" ? 3 : n.rfind("variable_", 0) == 0 ? 4 : n == "string_length" ? 5 : n == "string_char_at" ? 6 : n == "collision_point" ? 7 : n == "camera_get_view_x" ? 8 : n == "camera_get_view_y" ? 9 : n == "floor" ? 10 : n == "instance_exists" ? 11 : n == "tilemap_get_at_pixel" ? 12 : n == "draw_line" ? 13 : n == "collision_circle" ? 14 : 0; gLKind.push_back(kd);
        if (kd || gLFn.back()) ok++; else logf("[yyc] falta la funcion integrada %s\n", n.c_str());
    }
    { static std::vector<uint8_t> t; t.assign(gLKind.begin(), gLKind.end()); xl_lkind = t.data(); xl_nlkind = (uint32_t)t.size(); }
#define CHK(sym, n, sig, rt) if (!findBuiltin(n)) logf("[yyc] falta la funcion integrada (directa) %s\n", n);
    YYGS(CHK)
    gOn = true; gMomoDraw = true;
    static const char* kEv[] = {"Create", "Destroy", "Alarm", "Step", "Collision", "Keyboard", "Mouse", "Other", "Draw", "KeyPress", "KeyRelease", "Trigger", "CleanUp", "Gesture", "PreCreate"};
    int ne = 0, nm = 0, nr = 0, nx = 0; uint32_t mx = 100000;
    for (auto& o : g.d.objects) for (auto& e : o.events) {
        std::string n = "gml_Object_" + o.name + "_" + (e.type >= 0 && e.type < 15 ? kEv[e.type] : "?") + "_" + std::to_string(e.sub); auto it = gFnByName.find(n);
        if (it != gFnByName.end()) { e.code = YYC_CODE_BASE + it->second; ne++; } else if (nm++ < 10) logf("[yyc] evento sin funcion: %s\n", n.c_str());
    }
    for (auto& s : g.d.scripts) { auto it = gFnByName.find(s.name.rfind("gml_Script_", 0) == 0 ? s.name : "gml_Script_" + s.name); if (it != gFnByName.end()) s.code = YYC_CODE_BASE + it->second; }
    for (auto& r : g.d.rooms) {
        r.code = -1; int c0 = 1 << 30; for (auto& i : r.insts) if (i.code >= 0) c0 = std::min(c0, i.code);   // el numero del nombre cuenta desde el primero de la sala
        for (auto& i : r.insts) {
            mx = std::max(mx, i.id); if (i.code < 0) continue;
            auto it = gFnByName.find("gml_RoomCC_" + r.name + "_" + std::to_string(i.code - c0) + "_Create");
            if (it != gFnByName.end()) { i.code = YYC_CODE_BASE + it->second; nr++; } else { if (nx++ < 5) logf("[yyc] instancia con codigo sin funcion: %s %d\n", r.name.c_str(), i.code); i.code = -1; }
        }
    }
    if ((int)mx >= g.nextId) g.nextId = (int)mx + 1;
    logf("[yyc] funciones %d; integradas %d; legacy %d/%d; eventos %d (sin funcion %d); instancias con codigo %d (sin funcion %d)\n", XL_N, (int)gBName.size(), ok, nf, ne, nm, nr, nx);
    return true;
}
void yycDumpState(int frame) {   // VS_DUMPYY=cuadro [VS_DUMPOBJ=objeto: con sus variables]
    void yycGlobalList(const char*); if (const char* q = getenv("VS_GLOBALES")) yycGlobalList(q); void yycCasillas(const char*); if (const char* q = getenv("VS_CASILLA")) yycCasillas(q); void yycArrIdx(); yycArrIdx();   // y globales que contengan q
    if (const char* sl = getenv("VS_SLOT")) { unsigned s = strtoul(sl, nullptr, 16); logf("[slot] %x = %s\n", s, s < gVarName.size() ? gVarName[s].c_str() : "?"); }
    const char* q = getenv("VS_DUMPOBJ");
    for (auto& p : G->insts) {
        Instance* i = p.get(); if (!i->alive || (q && G->d.objects[i->obj].name != q)) continue;
        logf("[estado] %d %s x %.3f y %.3f spr %d img %.2f vis %d prof %.0f\n", frame, G->d.objects[i->obj].name.c_str(), (double)i->x, (double)i->y, i->sprite, (double)i->image_index, (int)i->visible, (double)i->depth);
        if (q) for (uint32_t s = 0; s < NCAS; s++) if (uint32_t a = slotPeek(i, s)) logf("   [%x] %s = %s\n", s, s < gVarName.size() ? gVarName[s].c_str() : "?", rkind(a) == K_ARRAY ? "[array]" : rstr(a).c_str());
    }
}
void yycHangReport(char* out, size_t cap) {   // lo llama el vigilante desde otro hilo cuando el bucle principal se para: sin cerrojos ni memoria nueva
    size_t o = 0; out[0] = 0;
    size_t n = gFnStack.size(); if (n > 64) n = 64;
    const int* st = gFnStack.data();
    for (size_t i = 0; i < n && o + 4 < cap; i++) { int f = st[i]; if (f < 0 || f >= XL_N) break; int w = std::snprintf(out + o, cap - o, "%s%s", o ? " > " : "", XL_NAME[f]); if (w < 0) break; o += (size_t)w; }
    if (o >= cap) o = cap - 1;
    std::snprintf(out + o, cap - o, "%s | importacion %s | ultima integrada %s | profundidad %d", n ? "" : "(fuera del GML)", gImp ? gImp : "?", gLast ? gLast : "?", gDepth);
}
void yycReport() {
#ifndef __vita__
    for (auto& [n, e] : gDrawPuro) logf("[drawpuro] %-40s llamadas %6d cambian el estado %6d\n", n.c_str(), e.first, e.second);
    { std::vector<std::pair<int, std::string>> v; for (auto& [k, n] : gCuenta) v.push_back({n, k}); std::sort(v.rbegin(), v.rend()); for (size_t k = 0; k < v.size() && k < 2000; k++) logf("[cuenta] %6d %s\n", v[k].first, v[k].second.c_str()); }
#endif
    if (gNativos) logf("[atajos] nativos (originales): destello paso %ld (%ld) dibujo %ld (%ld), chispa paso %ld (%ld) dibujo %ld (%ld), lluvia %ld (%ld), gema %ld (%ld), niebla paso %ld (%ld) dibujo %ld (%ld, %ld fuera de la pantalla)\n", gNatN[0], gNatOrig[0], gNatN[1], gNatOrig[1], gNatN[2], gNatOrig[2], gNatN[3], gNatOrig[3], gNatN[4], gNatOrig[4], gNatN[5], gNatOrig[5], gNatN[6], gNatOrig[6], gNatN[7], gNatOrig[7], gNieblaFuera);
    if (gNativos) { logf("[atajos] humo %ld (%ld), bloques de Reimu %ld (%ld), medusa %ld (%ld), agua %ld (%ld), cascada %ld (%ld)\n", gNatN[8], gNatOrig[8], gNatN[9], gNatOrig[9], gNatN[10], gNatOrig[10], gNatN[11], gNatOrig[11], gNatN[12], gNatOrig[12]);
        static const char* const n[GU_N] = {"sin360", "cos360", "pause_code", "theworld", "slow_motion", "frameout", "dir360", "homing360", "mp_sweeper"}; std::string t; for (int k = 0; k < GU_N; k++) t += std::string(k ? ", " : "") + n[k] + " " + std::to_string(gGuiN[k]) + " (" + std::to_string(gGuiOrig[k]) + ")";
        logf("[atajos] guiones (originales): %s; %ld distintos\n", t.c_str(), gGuiMal); }
    logf("[atajos] suelo: %ld en C++, %ld por el original, %ld distintas; %ld gotas o gemas en el agua\n", gSueloN, gSueloOrig, gSueloMal, gAguaN);
    if (xl_rapidas == 2) logf("[atajos] %u llamadas comprobadas, %u por el atajo\n", xl_rap_n[0], xl_rap_n[1]);
    if (gColC == 2) logf("[atajos] collision_c/l/r/p: %ld comprobadas, %ld distintas; %ld vueltas quitadas a los cuchillos\n", gColCN, gColCMal, gFiltroQuitados);
    if (gSalto == 2) logf("[salto] %ld vueltas saltadas y comprobadas, %ld distintas\n", gSaltoN, gSaltoMal);
    if (gPuntos == 2) logf("[puntos] %ld consultas comprobadas, %ld distintas\n", gPuntosN, gPuntosMal);
    logf("[tablas] %s: %d creadas, %d en uso, maximo %d\n", gDirecta ? "directas" : "apagadas", gTabN, gTabUso, gTabMax);
    logf("[yyc] avisos distintos: %d; monton %u KiB\n", (int)gWarned.size(), (gHeapTop - ARENA) / 1024); }
uint64_t yycHashSlots(uint64_t h, const Instance* i) {
    for (uint32_t s = 0; s < NCAS; s++) if (uint32_t a = slotPeek(i, s)) { uint32_t k = rkind(a); if (k == K_UNDEF) continue; h = h * 1099511628211ull ^ (s * 31 + k); if (k == K_REAL || k == K_INT64) h = h * 1099511628211ull ^ LD64(a);
#ifndef __vita__
        else h = hval(h, a, 0);   // textos y arrays, con su contenido
#endif
    }
    return h;
}
uint64_t yycHashGlobales(uint64_t h) {
#ifndef __vita__
    for (uint32_t s = 0; s < gGlobalSlots.size(); s++) if (gGlobalSlots[s] && rkind(gGlobalSlots[s]) != K_UNDEF) h = hval(h * 31 + s, gGlobalSlots[s], 0);
#endif
    return h;
}
void yycPerfFrame(int frame) {   // cada 300 fotogramas: los 10 que mas tiempo llevan, en ms por fotograma
#ifndef __vita__
    static const bool todo = getenv("VS_HASHTODO"); if (todo && frame >= 0) logf("[todo] %d %016llx\n", frame, (unsigned long long)hashTodo());   // huella de todas las variables, para comparar pasadas
#endif
    if (!gYycPerf || gPerfUs.empty()) return; ++gPerfFrames; static const int cada = getenv("YYC_PERF_CADA") ? atoi(getenv("YYC_PERF_CADA")) : gYycLentoUs >= 1000 ? (int)gYycLentoUs - 1000 : gYycLentoUs >= 10 ? (int)gYycLentoUs : 300; if (frame < 0 ? gPerfFrames < 30 : gPerfFrames < cada) return;   // YYC_PERF_CADA=20 (PC): ventanas cortas para ver picos   // frame < 0: cerrar ya (fin de un punto del recorrido)
    std::vector<int> o; for (int k = 0; k < XL_N; k++) if (gPerfN[k]) o.push_back(k);
    std::sort(o.begin(), o.end(), [](int a, int b) { return gPerfUs[a] > gPerfUs[b]; });
    double tot = 0; for (int k : o) tot += gPerfUs[k];
    std::string s; char b[160]; for (size_t k = 0; k < o.size() && k < 14; k++) { std::snprintf(b, sizeof b, " | %s %.2f ms (%d)", XL_NAME[o[k]] + 4, gPerfUs[o[k]] / 1000 / gPerfFrames, gPerfN[o[k]] / gPerfFrames); s += b; }
    logf("[yycperf] f%d %s total %.2f ms/fotograma%s\n", frame, G->d.rooms[G->room].name.c_str(), tot / 1000 / gPerfFrames, s.c_str());
    if (!gBPerf.empty()) { std::vector<std::pair<double, std::string>> v; for (auto& [k, q] : gBPerf) v.push_back({q.first, k}); std::sort(v.rbegin(), v.rend()); s.clear();
      for (size_t k = 0; k < v.size() && k < 8; k++) { std::snprintf(b, sizeof b, " | %s %.2f ms (%d)", v[k].second.c_str(), v[k].first / 1000 / gPerfFrames, gBPerf[v[k].second].second / gPerfFrames); s += b; }
      logf("[yycperf]   integradas%s\n", s.c_str()); gBPerf.clear(); }
    {   // reparto del fotograma por fases del motor, y cuanto de cada mitad son eventos del juego
        extern double gFasePunto[24]; double ev[2] = {0, 0}; int nev[2] = {0, 0};
        for (int k = 0; k < XL_N; k++) if (gPerfN[k]) { int d = strstr(XL_NAME[k], "_Draw_") != nullptr; ev[d] += gPerfUs[k]; nev[d] += gPerfN[k]; }
        double c0 = momoNowUs(); for (int k = 0; k < 200; k++) { volatile double x = momoNowUs(); (void)x; } double reloj = (momoNowUs() - c0) / 201;
        static const char* nom[24] = {"begin", "alarmas", "teclado", "step", "movim", "fuera", "choques", "endstep", "-", "part+vistas+audio", "purga", "-", "pre", "fondos", "ev.draw", "defecto", "tiles", "part", "end", "superf+post", "gui", "envio", "orden", "otros"};
        s.clear(); for (int k = 0; k < 24; k++) { if (gFasePunto[k] / 1000 / gPerfFrames >= 0.02) { std::snprintf(b, sizeof b, "%s %s %.2f", k == 12 ? " ||" : "", nom[k], gFasePunto[k] / 1000 / gPerfFrames); s += b; } gFasePunto[k] = 0; }
        logf("[fases] eventos logica %.2f ms (%d) dibujo %.2f ms (%d) | reloj %.2f us |%s\n", ev[0] / 1000 / gPerfFrames, nev[0] / gPerfFrames, ev[1] / 1000 / gPerfFrames, nev[1] / gPerfFrames, reloj, s.c_str());
    }
    std::fill(gPerfUs.begin(), gPerfUs.end(), 0); std::fill(gPerfN.begin(), gPerfN.end(), 0); gPerfFrames = 0;
}
bool yycGlobalGet(int, double&) { return false; }
bool yycGlobalSet(int, double) { return false; }
// Luna Nights (pruebas): variable global por nombre (global.hp ...). Devuelve false si no existe o no es un numero.
static uint32_t globalSlot(const std::string& n) { auto it = gSlotByName.find(n); if (it == gSlotByName.end() || (size_t)it->second >= gGlobalSlots.size()) return 0; uint32_t s = gGlobalSlots[it->second]; return s && rkind(s) != K_UNDEF ? s : 0; }
bool yycGlobalGetN(const std::string& n, double& v) { uint32_t s = globalSlot(n); if (!s || rkind(s) == K_STRING || rkind(s) == K_ARRAY) return false; v = rreal(s); return true; }
bool yycGlobalSetN(const std::string& n, double v) { uint32_t s = globalSlot(n); if (!s || rkind(s) == K_STRING || rkind(s) == K_ARRAY) return false; rfree(s); rraw(s, v); return true; }
bool yycInstSetN(Instance* i, const std::string& n, double v) {   // pruebas: solo si ya tiene un real
    auto it = gSlotByName.find(n); if (it == gSlotByName.end()) return false; uint32_t a = slotPeek(i, (uint32_t)it->second);
    if (!a || rkind(a) == K_STRING || rkind(a) == K_ARRAY) return false; rfree(a); rraw(a, v); return true;
}
void yycInstCambios(Instance* i, const char* et, int frame) {   // pruebas: anota las variables reales de la instancia que cambian
    static std::map<Instance*, std::vector<double>> prev; auto& pv = prev[i]; if (pv.empty()) pv.assign(NCAS, NAN);
    static long n = 0;
    for (uint32_t s = 0; s < NCAS; s++) { uint32_t a = slotPeek(i, s); double v = NAN; if (a && rkind(a) != K_STRING && rkind(a) != K_ARRAY) v = rreal(a);
        bool igual = (std::isnan(v) && std::isnan(pv[s])) || v == pv[s];
        if (!igual && !std::isnan(pv[s]) && n++ < 4000) logf("[cambio] f%d %s.%s %g -> %g%c", frame, et, s < gVarName.size() ? gVarName[s].c_str() : "?", pv[s], v, 10);
        pv[s] = v; }
}
void yycGlobCambios(int frame) {   // pruebas: anota las globales reales que cambian
    static std::vector<double> pv; static long n = 0; if (pv.size() < gGlobalSlots.size()) pv.resize(gGlobalSlots.size(), NAN);
    static std::vector<std::string> nom; if (nom.empty()) { nom.resize(gGlobalSlots.size()); for (auto& [k, i] : gSlotByName) if ((size_t)i < nom.size()) nom[i] = k; }
    for (size_t s = 0; s < gGlobalSlots.size(); s++) { uint32_t a = gGlobalSlots[s]; double v = NAN; if (a && rkind(a) != K_STRING && rkind(a) != K_ARRAY && rkind(a) != K_UNDEF) v = rreal(a);
        bool igual = (std::isnan(v) && std::isnan(pv[s])) || v == pv[s];
        if (!igual && !std::isnan(pv[s]) && n++ < 4000) logf("[cambio] f%d global.%s %g -> %g%c", frame, s < nom.size() ? nom[s].c_str() : "?", pv[s], v, 10);
        pv[s] = v;
        if (a && rkind(a) == K_ARRAY && LD32(a)) { static std::map<std::pair<size_t,int>, double> av; uint32_t ar = LD32(a); if (!LD32(ar + 16)) continue;
            uint32_t h = LD32(ar + 4); uint32_t nc = LD32(h); for (uint32_t k = 0; k < nc && k < 4000; k++) { uint32_t e = LD32(h + 4) + 16 * k; double w = NAN;
                if (rkind(e) != K_STRING && rkind(e) != K_ARRAY && rkind(e) != K_UNDEF) w = rreal(e);
                auto key = std::make_pair(s, (int)k); auto it = av.find(key);
                if (it != av.end() && !((std::isnan(w) && std::isnan(it->second)) || w == it->second) && n++ < 4000) logf("[cambio] f%d global.%s[%u] %g -> %g%c", frame, s < nom.size() ? nom[s].c_str() : "?", k, it->second, w, 10);
                av[key] = w; } } }
}
void yycCasillas(const char* q) { std::string t = q; size_t p0 = 0;   // pruebas: numero de casilla de cada nombre "a,b"
    for (;;) { size_t c = t.find(',', p0); std::string n = t.substr(p0, c - p0); auto it = gSlotByName.find(n); logf("[casilla] %s = %d (0x%x)%c", n.c_str(), it == gSlotByName.end() ? -1 : it->second, it == gSlotByName.end() ? 0 : it->second, 10); if (c == std::string::npos) break; p0 = c + 1; } }
bool yycInstGetN(Instance* i, const std::string& n, double& v) {   // pruebas: variable propia de una instancia (solo reales)
    if (n.size() && n[0] == '#') { uint32_t k = (uint32_t)atoi(n.c_str() + 1); static bool dicho = false; if (!dicho) { dicho = true; logf("[vigila] casilla %u = %s%c", k, k < gVarName.size() ? gVarName[k].c_str() : "?", 10); }
        uint32_t a = slotPeek(i, k); if (!a || rkind(a) == K_STRING || rkind(a) == K_ARRAY) return false; v = rreal(a); return true; }
    auto it = gSlotByName.find(n); if (it == gSlotByName.end()) return false;
    uint32_t a = slotPeek(i, (uint32_t)it->second); if (!a || rkind(a) == K_STRING || rkind(a) == K_ARRAY) return false; v = rreal(a); return true;
}
void yycArrIdx() {   // pruebas: VS_ARRIDX="a,b": esos elementos de cada array global
    const char* q = getenv("VS_ARRIDX"); if (!q) return; std::vector<int> ix; for (const char* p = q; *p; ) { ix.push_back(atoi(p)); while (*p && *p != ',') p++; if (*p) p++; }
    for (auto& [n, i] : gSlotByName) { if ((size_t)i >= gGlobalSlots.size() || !gGlobalSlots[i]) continue; uint32_t a = gGlobalSlots[i]; if (rkind(a) != K_ARRAY || !LD32(a)) continue;
        uint32_t ar = LD32(a); if (!LD32(ar + 16)) continue; uint32_t h = LD32(ar + 4); uint32_t nc = LD32(h); std::string o;
        for (int k : ix) { if ((uint32_t)k >= nc) { o += " -"; continue; } uint32_t e = LD32(h + 4) + 16 * k; o += " [" + std::to_string(k) + "]=" + (rkind(e) == K_STRING ? "\"" + rstr(e) + "\"" : rkind(e) == K_UNDEF ? "undef" : rstr(e)); }
        logf("[arr] %s (%u)%s%c", n.c_str(), nc, o.c_str(), 10); }
}
void yycGlobalList(const char* filtro) { for (auto& [n, i] : gSlotByName) if ((size_t)i < gGlobalSlots.size() && gGlobalSlots[i] && rkind(gGlobalSlots[i]) != K_UNDEF && n.find(filtro) != std::string::npos) logf("[global] %s (%d) = %s%c", n.c_str(), i, rkind(gGlobalSlots[i]) == K_ARRAY ? "[array]" : rstr(gGlobalSlots[i]).c_str(), 10); }
} // namespace vs
// pruebas (PC, TEMPORAL): etiquetas de una funcion traducida instrumentada a mano; VS_TRAZA_F="a,b" las anota en esos fotogramas
extern "C" void xl_traza(unsigned a) {
    static const char* e = getenv("VS_TRAZA_F"); if (!e || !vs::gGame) return;
    static int lastF = -1; static std::set<unsigned> vistos; int f = vs::gGame->frame;
    if (("," + std::string(e) + ",").find("," + std::to_string(f) + ",") == std::string::npos) return;
    if (f != lastF) { lastF = f; vistos.clear(); }
    if (vistos.insert(a).second) vs::logf("[traza] f%d %x%c", f, a, 10);
    { static double ant = -99; double v1 = -9; auto& g = *vs::gGame;
        for (auto& p : g.insts) { vs::Instance* i = p.get(); if (i->alive && g.d.objects[i->obj].name == "player") vs::yycInstGetN(i, "#1173", v1); }
        if (v1 != ant) { vs::logf("[traza] f%d %x p_button02_count=%g%c", f, a, v1, 10); ant = v1; } }
}
