#pragma once
#include <stdint.h>
typedef uint64_t (*dxfn)(uint32_t, uint32_t, uint32_t);
extern const uint32_t DX_N, DX_ADDR[]; extern dxfn DX_FN[];   /* todos los destinos posibles, por direccion (genpuente.py) */
uint32_t xl_getref(uint32_t obj, uint32_t arg);   /* yyc.cpp */
void xl_marca(uint32_t esp);                      /* yyc.cpp: por donde va la pila del juego, para las llamadas anidadas */
/* lo que traduce.c necesita de puente.c */
extern const uint32_t DX_NFN, DX_NNAT, DX_LO[], DX_HI[], DX_NAT[]; extern const char DX_CLAVE[17]; extern const char *XL_NAME[];
void dx_enlaza(uint8_t *base, const uint32_t *off);
/* traduce el .exe (o usa la copia guardada en cache) y deja el codigo en memoria ejecutable; NULL si va bien, o el motivo */
const char *dx_carga(const char *exe, const char *cache);
