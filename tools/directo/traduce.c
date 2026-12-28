/* Traduce el .exe en la propia consola (la colocacion es la de directo.c, en memoria) y carga el resultado en un bloque
   ejecutable (dominio VM). El resultado se guarda en la tarjeta: solo se traduce la primera vez o si cambia DX_CLAVE. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include "emit.h"
#include "puente.h"

const void *g_direct; uint32_t g_direct_n;  /* los usa h_icall (dasm.S) */
void h_entry(void);

static gctx G;
static struct { uint32_t va, n, off; } SEC[16]; static uint32_t nsec;
static uint32_t U32(uint32_t o) { uint32_t v; memcpy(&v, G.file + o, 4); return v; }
static uint32_t U16(uint32_t o) { return U32(o) & 0xffff; }
static int func_at(uint32_t a) { uint32_t lo = 0, hi = DX_NFN; while (lo < hi) { uint32_t m = (lo + hi) / 2; if (DX_LO[m] < a) lo = m + 1; else hi = m; } return lo < DX_NFN && DX_LO[lo] == a ? (int)lo : -1; }
static int nat_at(uint32_t a, int call) { (void)call; for (uint32_t k = 0; k < DX_NNAT; k++) if (DX_NAT[k] == a) return (int)k; return -1; }  /* todas 'fn' y 't' */
static int rd32(uint32_t va, uint32_t *v) { for (uint32_t k = 0; k < nsec; k++) if (va >= SEC[k].va && va + 4 <= SEC[k].va + SEC[k].n) { *v = U32(SEC[k].off + va - SEC[k].va); return 0; } return 1; }
static uint32_t thunk(uint32_t a) {
    if (a < G.text_lo || a + 5 > G.text_hi) return 0;
    const uint8_t *p = G.file + G.text_off + a - G.text_lo; int32_t k;
    if (p[0] == 0xE9) { memcpy(&k, p + 1, 4); return a + 5 + (uint32_t)k; }
    if (p[0] == 0xEB) return a + 2 + (uint32_t)(int32_t)(int8_t)p[1];
    return 0;
}

/* nombres gml_* desde la tabla del ejecutable (como tools/petable.py) */
static const char *nombre_en(uint32_t va) { for (uint32_t k = 0; k < nsec; k++) if (va >= SEC[k].va && va < SEC[k].va + SEC[k].n) { uint32_t o = SEC[k].off + va - SEC[k].va; if (o + 8 < G.size && !memcmp(G.file + o, "gml_", 4)) return (const char *)G.file + o; return 0; } return 0; }
static void nombres(void) {
    for (uint32_t s = 0; s < nsec; s++) { if (SEC[s].va == G.text_lo) continue;
        for (uint32_t i = 0; i + 8 <= SEC[s].n; i += 4) { const char *n = nombre_en(U32(SEC[s].off + i)); if (!n) continue;
            static const int D[3] = {4, -4, 8};
            for (int j = 0; j < 3; j++) { int64_t q = (int64_t)i + D[j]; if (q < 0 || q + 4 > SEC[s].n) continue; uint32_t w = U32(SEC[s].off + (uint32_t)q); if (w < G.text_lo || w >= G.text_hi) continue;
                int f = func_at(w); if (f >= 0 && !XL_NAME[f]) XL_NAME[f] = strdup(n); break; } } }
    for (uint32_t k = 0; k < DX_NFN; k++) if (!XL_NAME[k]) { char b[16]; snprintf(b, sizeof b, "fn_%x", (unsigned)DX_LO[k]); XL_NAME[k] = strdup(b); }
}

static const char *abre(void) {  /* cabeceras PE y reubicaciones */
    if (G.size < 0x1000 || U16(0) != 0x5A4D) return "touhou_luna_nights.exe no vale";
    uint32_t pe = U32(0x3C), ns = U16(pe + 6), opt = pe + 24, st = opt + U16(pe + 20), rr = U32(opt + 96 + 40), rs = U32(opt + 96 + 44), ro = 0; G.base = U32(opt + 28); nsec = 0;
    for (uint32_t k = 0; k < ns && nsec < 16; k++) { uint32_t s = st + 40 * k, va = U32(s + 12), n = U32(s + 16), o = U32(s + 20); SEC[nsec].va = G.base + va; SEC[nsec].n = n; SEC[nsec++].off = o;
        if (!memcmp(G.file + s, ".text", 6)) { G.text_lo = G.base + va; G.text_hi = G.text_lo + U32(s + 8); G.text_off = o; } if (rr >= va && rr < va + n) ro = o + rr - va; }
    uint32_t tn = G.text_hi - G.text_lo; uint8_t *rel = calloc(tn / 8 + 8, 1); if (!rel || !ro) return "sin memoria o sin reubicaciones";
    for (uint32_t p = 0; p + 8 <= rs;) { uint32_t pg = U32(ro + p), bs = U32(ro + p + 4); if (bs < 8) break; for (uint32_t k = 8; k < bs; k += 2) { uint32_t e = U16(ro + p + k); if (e >> 12 == 3) { uint32_t a = G.base + pg + (e & 4095) - G.text_lo; if (a < tn) rel[a >> 3] |= (uint8_t)(1 << (a & 7)); } } p += bs; }
    G.relbits = rel; G.func_at = func_at; G.nat_at = nat_at; G.thunk = thunk; G.rd32 = rd32; return 0;
}

typedef struct { uint32_t off, len, nfx; uint8_t *code; fixup *fx; } fn;
typedef struct { char magia[8], clave[16]; uint32_t exe_n, tot, nfn, nisl; } cab;  /* despues: off[nfn], isl[nisl], codigo[tot] */
#define MAXR 16
#define P16(o, v) do { uint32_t v_ = (v); B[o] = (uint8_t)v_; B[(o) + 1] = (uint8_t)(v_ >> 8); } while (0)
#define BR(o, t, link) do { int32_t d_ = (int32_t)((t) - ((o) + 4)); uint32_t s_ = d_ < 0, u_ = (uint32_t)d_ >> 1, j1 = !((u_ >> 22 & 1) ^ s_), j2 = !((u_ >> 21 & 1) ^ s_); if (d_ >= 16777216 || d_ < -16777216) return "salto demasiado lejos"; \
    P16(o, 0xF000 | s_ << 10 | (u_ >> 11 & 0x3ff)); P16((o) + 2, ((link) ? 0xD000 : 0x9000) | j1 << 13 | j2 << 11 | (u_ & 0x7ff)); } while (0)
#define MV(o, h, im) do { uint32_t i_ = (im); P16(o, (h) | (i_ >> 11 & 1) << 10 | i_ >> 12); P16((o) + 2, (i_ >> 8 & 7) << 12 | 0xC00 | (i_ & 255)); } while (0)
#define RAN(x) (((x) >> 31) * 0x8000 + ((X_KIND(x) >> 28) == 1 ? 0 : (X_KIND(x) >> 28) == 2 ? 0x10000 : 0x11000) + X_IDX(x))
#define NRAN 0x12000

/* traduce todo y coloca: devuelve el codigo y donde quedaron las funciones (off) y las palabras con h_entry (isl) */
static const char *traduce(uint8_t **out, uint32_t *tot_, uint32_t *off, uint32_t *isl, uint32_t *nisl) {
    static char err[64]; tresult r; const uint32_t nf = DX_NFN, REG = 12u << 20;
    fn *F = calloc(nf, sizeof *F); int32_t *rg = calloc(nf, 4); uint32_t *slot = malloc(4 * NRAN); if (!F || !rg || !slot) return "sin memoria para traducir";
    for (uint32_t k = 0; k < nf; k++) {
        int e = translate(&G, DX_LO[k], DX_HI[k], 1, &r); if (e) { snprintf(err, sizeof err, "error %d al traducir %x", e, (unsigned)DX_LO[k]); return err; }
        fn *f = &F[k]; f->len = r.len; f->nfx = r.nfx; f->code = malloc(r.len); f->fx = malloc(r.nfx * sizeof(fixup) + 1); if (!f->code || !f->fx) return "sin memoria para traducir";
        memcpy(f->code, r.code, r.len); memcpy(f->fx, r.fx, r.nfx * sizeof(fixup));
    }
    struct { uint32_t f0, f1, off, isl, n, *e; } R[MAXR]; uint32_t nr = 0;
    for (uint32_t k = 0, sz = 0; k < nf; k++) { uint32_t z = 8 + ((F[k].len + 3) & ~3u); if (!nr || sz + z > REG) { if (nr == MAXR) return "demasiadas regiones"; R[nr].f0 = k; nr++; sz = 0; } sz += z; rg[k] = (int32_t)nr - 1; R[nr - 1].f1 = k + 1; }
    uint32_t p = 0;
    for (uint32_t q = 0; q < nr; q++) {
        R[q].off = p; for (uint32_t k = R[q].f0; k < R[q].f1; k++) { F[k].off = p + 8; p += 8 + ((F[k].len + 3) & ~3u); }
        R[q].isl = p; R[q].n = 0; R[q].e = malloc(4 * 40000); if (!R[q].e) return "sin memoria para traducir"; memset(slot, 0, 4 * NRAN);
        for (uint32_t k = R[q].f0; k < R[q].f1; k++) for (uint32_t j = 0; j < F[k].nfx; j++) { uint32_t x = F[k].fx[j].ext; if (X_KIND(x) == X_FUNC && rg[X_IDX(x)] == (int32_t)q) continue; if (!slot[RAN(x)]) { if (R[q].n == 40000) return "demasiados puentes"; slot[RAN(x)] = 1; R[q].e[R[q].n++] = x; } }
        p += 12 + 16 * R[q].n;
    }
    uint32_t tot = p; uint8_t *B = calloc(tot + 16, 1); if (!B) return "sin memoria para el codigo";
    for (uint32_t q = 0; q < nr; q++) {
        memset(slot, 0, 4 * NRAN); for (uint32_t k = 0; k < R[q].n; k++) slot[RAN(R[q].e[k])] = R[q].isl + 12 + 16 * k;
        for (uint32_t k = R[q].f0; k < R[q].f1; k++) { fn *f = &F[k];
            P16(f->off - 8, 0xF20F); P16(f->off - 6, 0x0C04); BR(f->off - 4, R[q].isl, 0);
            memcpy(B + f->off, f->code, f->len);
            for (uint32_t j = 0; j < f->nfx; j++) { uint32_t x = f->fx[j].ext, o = f->off + f->fx[j].off, link = (B[o + 3] & 0x40) != 0, t;
                if (X_KIND(x) == X_FUNC && rg[X_IDX(x)] == (int32_t)q) t = F[X_IDX(x)].off + (x & X_SKIP ? 2 : 0); else t = slot[RAN(x)];
                BR(o, t, link); }
            off[k] = f->off; free(f->code); free(f->fx);
        }
        uint32_t o = R[q].isl; P16(o, 0xF8DF); P16(o + 2, 0x3004); P16(o + 4, 0x4718); P16(o + 6, 0xBF00); isl[q] = o + 8;
        for (uint32_t k = 0; k < R[q].n; k++) { uint32_t x = R[q].e[k]; o = R[q].isl + 12 + 16 * k;
            if (X_KIND(x) == X_FUNC) { uint32_t v = F[X_IDX(x)].off + (x & X_SKIP ? 2 : 0) + 1 - (o + 12); MV(o, 0xF240, v & 0xffff); MV(o + 4, 0xF2C0, v >> 16); P16(o + 8, 0x44FC); P16(o + 10, 0x4760); P16(o + 12, 0xBF00); P16(o + 14, 0xBF00); }
            else { int isn = X_KIND(x) == X_NAT; uint32_t h = isn ? H_NAT : X_IDX(x);
                P16(o, 0xF8DA); P16(o + 2, 0x9038);
                if (isn) { uint32_t w = 4 * (H_N + X_IDX(x)); if (w >= 4096) return "demasiadas nativas"; P16(o + 4, 0xF8D9); P16(o + 6, 0xC000 | w); o += 4; }
                P16(o + 4, 0xF8D9); P16(o + 6, 0xF000 | 4 * h); } }
        free(R[q].e);
    }
    free(F); free(rg); free(slot); *out = B; *tot_ = tot; *nisl = nr; return 0;
}

const char *dx_carga(const char *exe, const char *cache) {
    uint64_t t0 = sceKernelGetProcessTimeWide();
    FILE *f = fopen(exe, "rb"); if (!f) return "falta touhou_luna_nights.exe";
    fseek(f, 0, SEEK_END); G.size = (uint32_t)ftell(f); rewind(f); uint8_t *d = malloc(G.size); if (!d || fread(d, 1, G.size, f) != G.size) { fclose(f); return "no se puede leer el .exe"; } fclose(f); G.file = d;
    const char *e = abre(); if (e) return e; nombres();
    cab h; uint8_t *B = 0; uint32_t *off = malloc(4 * DX_NFN), isl[MAXR]; if (!off) return "sin memoria";
    f = fopen(cache, "rb");
    if (f) {
        if (fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.magia, "LUNADX1", 8) && !memcmp(h.clave, DX_CLAVE, 16) && h.exe_n == G.size && h.nfn == DX_NFN && h.nisl <= MAXR && h.tot < (32u << 20)) {
            B = malloc(h.tot);
            if (B && (fread(off, 4, h.nfn, f) != h.nfn || fread(isl, 4, h.nisl, f) != h.nisl || fread(B, 1, h.tot, f) != h.tot)) { free(B); B = 0; }
        }
        fclose(f);
    }
    int guardado = B != 0;
    if (!B) {
        memcpy(h.magia, "LUNADX1", 8); memcpy(h.clave, DX_CLAVE, 16); h.exe_n = G.size; h.nfn = DX_NFN;
        e = traduce(&B, &h.tot, off, isl, &h.nisl); if (e) return e;
        char tmp[256]; snprintf(tmp, sizeof tmp, "%s.tmp", cache);
        f = fopen(tmp, "wb");
        if (f) { int ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(off, 4, h.nfn, f) == h.nfn && fwrite(isl, 4, h.nisl, f) == h.nisl && fwrite(B, 1, h.tot, f) == h.tot; ok &= !fclose(f); if (ok) { remove(cache); rename(tmp, cache); } else remove(tmp); }
    }
    free((void *)G.relbits); free(d); G.file = 0;
    SceUID m = sceKernelAllocMemBlockForVM("luna_codigo", (h.tot + 0xfffffu) & ~0xfffffu); void *base = 0;
    if (m < 0 || sceKernelGetMemBlockBase(m, &base) < 0) { static char err[64]; snprintf(err, sizeof err, "sin memoria ejecutable (0x%08x)", (unsigned)m); return err; }
    int r = sceKernelOpenVMDomain(); if (r < 0) return "no se puede abrir la memoria ejecutable";
    memcpy(base, B, h.tot); for (uint32_t q = 0; q < h.nisl; q++) { uint32_t a = (uint32_t)(uintptr_t)h_entry; memcpy((uint8_t *)base + isl[q], &a, 4); }
    sceKernelCloseVMDomain(); sceKernelSyncVMDomain(m, base, h.tot);
    g_direct = base; g_direct_n = h.tot; dx_enlaza(base, off); free(off); free(B);
    sceClibPrintf("[directo] codigo %u KiB en %p, %s en %u ms\n", (unsigned)(h.tot >> 10), base, guardado ? "de la tarjeta" : "traducido", (unsigned)((sceKernelGetProcessTimeWide() - t0) / 1000));
    return 0;
}
