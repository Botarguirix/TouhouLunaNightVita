// Reloj para cronometrar, en microsegundos. En la Vita std::chrono::steady_clock cuesta ~7 us por lectura (medido, 21-12-2026):
// con cientos de lecturas por fotograma el perfilador falseaba la medida en ~3 ms.
#pragma once
#ifdef __vita__
extern "C" unsigned long long sceKernelGetProcessTimeWide(void);
static inline double relojUs() { return (double)sceKernelGetProcessTimeWide(); }
#else
#include <chrono>
static inline double relojUs() { return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#endif
