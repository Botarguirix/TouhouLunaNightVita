/* Apoyo en C del codigo del traductor directo (dasm.S + luna.S): registros globales y saltos indirectos. */
#include "x86rt.h"
#include "puente.h"

uint32_t g_esp, g_fs[16], g_fpucw = 0x27F, g_ftop, g_fsw, g_mxcsr = 0x1F80;
double g_fpr[8];
volatile int g_x86_lock;

void falta(const char *n);
void TRAP(uint32_t a) { static char t[48]; static const char h[] = "0123456789abcdef"; char *p = t; const char *s = "trampa en "; while (*s) *p++ = *s++; for (int i = 28; i >= 0; i -= 4) *p++ = h[a >> i & 15]; *p = 0; falta(t); }
void h_slow_mal(int q, uint32_t w, uint32_t a) { (void)q; (void)w; TRAP(a); }
void dispatch_miss(void) { TRAP(0); }
static uint64_t getref(uint32_t esp, uint32_t ecx, uint32_t edx) { (void)edx; uint32_t r = xl_getref(ecx, *(uint32_t *)(esp + 4)); g_esp = esp + 8; return r; }   /* thiscall: quita su argumento */
xfn dispatch(uint32_t t) {
    if (t == 0x03ff8000u) return getref;
    uint32_t a = t - g_delta, lo = 0, hi = DX_N;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (DX_ADDR[m] < a) lo = m + 1; else hi = m; }
    if (lo < DX_N && DX_ADDR[lo] == a) return DX_FN[lo];
    TRAP(t); return (xfn)dispatch_miss;
}
