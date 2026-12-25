// Momodora (ruta mixta): puente entre el runner y la logica YYC traducida desde el ejecutable de Mac (docs/RUTA_MIXTA.md).
#pragma once
#include <string>

namespace vs {
class Game; struct Instance; struct Ctx; struct Value;

// Codigos >= YYC_CODE_BASE en EvRef/Room/Script no son bytecode: son funciones traducidas (indice en la tabla generada).
constexpr int YYC_CODE_BASE = 0x40000000;

extern bool gInicial; extern std::string gSteamVer;   // pantalla inicial solo con volumen e idioma; version del juego original
extern std::string gYycExe;          // ruta del ejecutable de Mac (vacia = puente desactivado)
bool yycOn();
bool yycInit(Game& g, std::string& err);   // carga la imagen, resuelve nombres y asigna eventos/scripts/salas
Value yycCall(Game& g, int fn, Ctx& ctx, Value* args, int argc);
void yycAttach(Game& g, Instance* i);       // bloque YYC de una instancia nueva
void yycDetach(Game& g, Instance* i);       // libera sus variables al purgarla
void yycReport();
void yycHangReport(char* out, size_t cap);
void yycDumpState(int frame);   // depuracion (VS_DUMPYY)
uint64_t yycHashSlots(uint64_t h, const Instance* i);   // huella de estado: casillas de usuario de la instancia
std::string yycPeorEvento(bool limpia);      // el evento mas lento desde la ultima vez (solo con el perfilador)
void yycTablas(Game& g);                    // tablas directas de variables: al empezar cada paso
uint64_t yycHashGlobales(uint64_t h);
extern bool gDirecta;
void yycPerfFrame(int frame);               // perfilador: informe cada 300 frames
extern bool gYycPerf;
extern double gYycLentoUs;   // umbral de "evento lento" (us), 0 = el de siempre
extern bool gYycSinAtajos;
extern bool gYycSinGolpes;   // modo pruebas: playerHit/playerHurt no hacen nada (lo activa el modo dios)
bool yycGlobalGetN(const std::string& n, double& v); bool yycGlobalSetN(const std::string& n, double v); void yycGlobalList(const char* filtro);
bool yycGlobalGet(int slot, double& v);   // global del juego por casilla (solo reales)
bool yycGlobalSet(int slot, double v);   // desactiva los atajos nativos (VS_SINATAJOS / save/sinatajos)                           // resumen de lo que falta (al salir)
} // namespace vs
