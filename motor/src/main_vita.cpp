// Plataforma PS Vita: vitaGL, SceCtrl (como mando XInput para el juego), SceAudioOut, datos en ux0:data/lunanights.
//
//   ux0:data/lunanights/game/     tu carpeta de Steam: data.win, touhou_luna_nights.exe y data/
//   ux0:data/lunanights/vsdata/   datos preparados desde game/ en el primer arranque (o en el PC con vsconv)
//   ux0:data/lunanights/save/     partidas y vsrunner.log
//
// Controles (mando del juego): Cruz=face1 Circulo=face2 Cuadrado=face3 Triangulo=face4, L/R fisicos = L2/R2
// (gatillos), panel trasero izquierda/derecha = L1/R1 (hombros), Select/Start, cruceta y stick izquierdo.
extern "C" int xl_rapidas; namespace gfx { extern bool gCopiaHilo; } namespace vs { extern bool gPuente, gDirecta; extern int gPuntos, gSalto, gSuelo, gRecorte, gColC; extern bool gFiltroC, gNativos; }   // yyc.cpp: atajos de RValue
#include <psp2/appmgr.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <psp2/pvf.h>
#include <vitaGL.h>
#include <vitashark.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <malloc.h>
#include <cstring>
#include <functional>
#include "sysmutex.h"
#include <pthread.h>
#include "convert.h"
#include "carga.h"
#include "runtime.h"
namespace vs { void guionMando(Game& g, const std::string& dir); }   // fn_gms1.cpp
#include "bgio.h"
#include "gfx.h"
#include "debugtour.h"
#include "audio.h"
#include "yyc.h"

// 120 MB: con el codigo nativo (AOT, ~36 MB de ejecutable) 150 MB dejaban el proceso sin memoria antes de main
// Momodora: + 32 MiB de memoria del invitado (logica YYC traducida) + lectura del ejecutable de Mac (22 MB, temporal)
int _newlib_heap_size_user = 130 * 1024 * 1024;   // 170 MB: la Vita no arrancaba el proceso (caida antes de main)   // pico medido 88 MB (recorrido de Vladyn); lo demas va a vitaGL (texturas)
#ifdef VS_DIRECTO   // la pila del juego (1 MB) es un bloque de la pila del hilo principal
extern "C" uint32_t dx_pila;
unsigned int sceUserMainThreadStackSize = 5 * 1024 * 1024;
#else
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024; // scripts GML anidados (script_execute en cascada)
#endif

namespace vs { extern int gWinW, gWinH; extern std::vector<std::string> gLangDirs; extern double (*gVsdClock)(); extern double gVsdReadMs, gVsdParseMs; extern std::string gFontCachePath; }
namespace vs { void geomTouchObj(int obj); extern uint64_t gGeomEpoch; }
using namespace vs;

// Momodora (ruta mixta): datos preparados en el PC (vsdata), musica en game/music, ejecutable de Mac para la logica
static constexpr const char* kRoot = "ux0:data/lunanights";
static volatile bool gAudioRun = false;

static int audioThread(SceSize, void*) {
    const int grain = 1024;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, grain, audio::kRate, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) return 0;
    int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
    sceAudioOutSetVolume(port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
    static int16_t buf[2][grain * 2];
    int which = 0;
    while (gAudioRun) { audio::mix(buf[which], grain); sceAudioOutOutput(port, buf[which]); which ^= 1; }
    sceAudioOutOutput(port, nullptr);
    sceAudioOutReleasePort(port);
    return 0;
}

static void showError(const std::string& msg) {
    SceMsgDialogUserMessageParam user{};
    user.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK;
    user.msg = (const SceChar8*)msg.c_str();
    SceMsgDialogParam param; sceMsgDialogParamInit(&param);
    param.mode = SCE_MSG_DIALOG_MODE_USER_MSG; param.userMsgParam = &user;
    if (sceMsgDialogInit(&param) < 0) return;
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE);
    }
    sceMsgDialogTerm();
}

// Primer arranque: convierte los archivos originales de Steam (data.win, imagenes) a los datos del runner.
// Corre en un hilo; el principal ensena la pantalla de carga.
struct ConvJob {
    vs::SysMutex mx; std::string what = "Iniciando..."; float frac = 0; bool done = false, ok = false;
    std::string err;
    std::function<bool(const vs::ConvertProgress&, std::string&)> work;
};
static void* convThread(void* p) {
    ConvJob* j = (ConvJob*)p;
    std::string err;
    bool ok = j->work([j](const char* w, float f) { vs::SysLock lk(j->mx); j->what = w; j->frac = f; }, err);
    vs::SysLock lk(j->mx);
    j->ok = ok; j->err = err; j->done = true;
    return nullptr;
}

static void bootMark(const char* s);
// Pantalla de carga (carga.cpp): una textura a pantalla completa. Se usa antes de gfx::init, asi que lleva su propio GL.
static struct { GLuint tex = 0; std::vector<uint8_t> px; carga::Estado e; } gCarga;
static void cargaAbre(const std::string& version) {
    carga::abrir("app0:carga.png", "app0:fuentes/Jersey_15.ttf");
    gCarga.e = carga::Estado(); if (!version.empty()) gCarga.e.version = "Steam " + version;
    glGenTextures(1, &gCarga.tex);
}
static void cargaPinta() {   // compone y ensena
    carga::pinta(gCarga.e, gCarga.px); if (gCarga.px.empty()) return;
    glBindTexture(GL_TEXTURE_2D, gCarga.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, carga::W, carga::H, 0, GL_RGBA, GL_UNSIGNED_BYTE, gCarga.px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}
static void cargaMuestra(GLboolean dialogo = GL_FALSE) {
    static const float v[8] = {-1, 1, 1, 1, -1, -1, 1, -1}, t[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    glViewport(0, 0, carga::W, carga::H); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT);
    if (!gCarga.px.empty()) {
        glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, gCarga.tex); glColor4f(1, 1, 1, 1);
        glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glVertexPointer(2, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, t); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisable(GL_TEXTURE_2D);
    }
    vglSwapBuffers(dialogo);
}
static void cargaCierra() { glFinish(); if (gCarga.tex) glDeleteTextures(1, &gCarga.tex); gCarga.tex = 0; std::vector<uint8_t>().swap(gCarga.px); carga::cerrar(); }

// trabajo largo en un hilo; el principal ensena la pantalla de carga con el avance
static bool runJob(const char* kTitle, const char* aviso, std::function<bool(const vs::ConvertProgress&, std::string&)> work, std::string& err) {
    static ConvJob job;
    { vs::SysLock lk(job.mx); job.what = ""; job.frac = 0; job.done = job.ok = false; job.err.clear(); }
    job.work = std::move(work);
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1024 * 1024);
    pthread_t th;
    if (pthread_create(&th, &at, convThread, &job) != 0) { err = "no se pudo crear el hilo de conversion"; return false; }
    gCarga.e.titulo = kTitle; gCarga.e.aviso = aviso; int lastPct = -1;
    for (;;) {
        std::string what; float frac; bool done;
        { vs::SysLock lk(job.mx); what = job.what; frac = job.frac; done = job.done; }
        if (done) break;
        const int pct = (int)(frac * 100.f);
        if (pct != lastPct || what != gCarga.e.paso) { lastPct = pct; gCarga.e.paso = what; gCarga.e.fraccion = frac; cargaPinta();
            static std::string ant; const std::string fase = what.substr(0, what.find(' ')); if (fase != ant) { ant = fase; bootMark(what.c_str()); } }
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);
        cargaMuestra();
    }
    pthread_join(th, nullptr);
    gCarga.e.paso.clear(); gCarga.e.fraccion = -1;
    err = job.err;
    return job.ok;
}

static std::string gConversionMsg;   // se anota cuando el registro ya esta abierto
// Si no hay datos convertidos (o la conversion se corto), los prepara desde la copia de Steam que haya en game/.
static bool prepararDatos(const std::string& salida, const std::string& gameDir, std::string& err) {
    const std::string vsd = salida + "/vsdata"; SceIoStat st;
    const bool hay = sceIoGetstat((vsd + "/game.vsd").c_str(), &st) >= 0, cortada = sceIoGetstat((vsd + "/convirtiendo").c_str(), &st) >= 0;
    if (hay && !cortada) return true;
    uint64_t tot = 0, libre = 0; const uint64_t pide = 80ull << 20;   // los datos ocupan ~40 MB
    if (sceAppMgrGetDevInfo("ux0:", &tot, &libre) >= 0 && libre < pide) { err = "Hacen falta 80 MB libres en ux0: y quedan " + std::to_string(libre >> 20) + "."; return false; }
    const uint64_t t0 = sceKernelGetProcessTimeWide(); uint64_t t1 = t0;
    bool ok = runJob("Preparando los datos del juego", "Solo la primera vez. No cierres la aplicación.",
        [&](const vs::ConvertProgress& p, std::string& e) {
            const float c = 0.15f;   // parte de la barra para la comprobacion
            if (!vs::checkOriginals(gameDir, [&](const char* w, float f) { p(w, c * f); }, e)) return false;
            t1 = sceKernelGetProcessTimeWide();
            return vs::convertGame(gameDir + "/data.win", gameDir, salida, [&](const char* w, float f) { p(w, c + (1 - c) * f); }, e); }, err);
    if (ok) gConversionMsg = "[datos] preparados en la Vita: comprobar " + std::to_string((t1 - t0) / 1000) + " ms, convertir " + std::to_string((sceKernelGetProcessTimeWide() - t1) / 1000) + " ms";
    return ok;
}

namespace vs { extern bool gProfPhaseOnly; extern bool gProfLight; }
// Relojes del juego. Al volver del reposo el sistema los deja en los de por defecto (CPU 333 MHz): el bucle principal
// los comprueba una vez por segundo y los vuelve a poner (F5, suspender/reanudar).
static int gArmMHz = 0, gPideMHz = 500;   // save/reloj444: pedir 444 (medidas comparables en una consola con los relojes subidos)
static void aplicarRelojes() {
    gArmMHz = scePowerSetArmClockFrequency(gPideMHz) >= 0 ? gPideMHz : (scePowerSetArmClockFrequency(444), 444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    gArmMHz = scePowerGetArmClockFrequency();   // lo que de verdad queda (sin PSVshell, 444 aunque 500 no falle)
}
// Copia de las partidas al arrancar (F5): save/respaldo/1 es la mas reciente, hasta 3. Solo slot*.sav y *.ini del juego, y
// solo si algo cambio respecto a la ultima copia (arrancar varias veces sin jugar no tira las copias buenas).
static bool leerArchivo(const std::string& p, std::string& out) {
    FILE* f = std::fopen(p.c_str(), "rb"); if (!f) return false;
    char b[8192]; size_t n; out.clear(); while ((n = std::fread(b, 1, sizeof b, f)) > 0) out.append(b, n); std::fclose(f); return true;
}
static std::string gRespaldoMsg;   // se anota cuando el registro ya esta abierto
static void respaldarPartidas(const std::string& saveDir) {
    std::vector<std::string> nom;
    SceUID d = sceIoDopen(saveDir.c_str());
    if (d < 0) return;
    SceIoDirent e;
    while (sceIoDread(d, &e) > 0) {
        std::string n = e.d_name; size_t L = n.size();
        if (SCE_S_ISDIR(e.d_stat.st_mode)) continue;
        bool sav = L > 8 && n.compare(0, 4, "slot") == 0 && n.compare(L - 4, 4, ".sav") == 0;
        bool ini = L > 4 && n.compare(L - 4, 4, ".ini") == 0;
        if (sav || ini) nom.push_back(n);
    }
    sceIoDclose(d);
    if (nom.empty()) return;
    std::string R = saveDir + "/respaldo", u = R + "/1";
    bool igual = true;
    for (auto& n : nom) { std::string a, b; if (!leerArchivo(saveDir + "/" + n, a) || !leerArchivo(u + "/" + n, b) || a != b) { igual = false; break; } }
    if (igual) { gRespaldoMsg = "[respaldo] partidas sin cambios desde la ultima copia (" + std::to_string(nom.size()) + " archivos)"; return; }
    sceIoMkdir(R.c_str(), 0777);
    {   // rotar: 3 se borra, 2 -> 3, 1 -> 2
        std::string d3 = R + "/3";
        SceUID dd = sceIoDopen(d3.c_str());
        if (dd >= 0) { SceIoDirent f; std::vector<std::string> v; while (sceIoDread(dd, &f) > 0) v.push_back(f.d_name); sceIoDclose(dd);
                       for (auto& x : v) sceIoRemove((d3 + "/" + x).c_str()); sceIoRmdir(d3.c_str()); }
        sceIoRename((R + "/2").c_str(), d3.c_str());
        sceIoRename(u.c_str(), (R + "/2").c_str());
    }
    sceIoMkdir(u.c_str(), 0777);
    int ok = 0;
    for (auto& n : nom) {
        std::string a; if (!leerArchivo(saveDir + "/" + n, a)) continue;
        if (FILE* f = std::fopen((u + "/" + n).c_str(), "wb")) { if (std::fwrite(a.data(), 1, a.size(), f) == a.size()) ok++; std::fclose(f); }
    }
    gRespaldoMsg = "[respaldo] copia de las partidas en save/respaldo/1: " + std::to_string(ok) + " de " + std::to_string(nom.size()) + " archivos";
}
extern "C" int sceAppMgrGrowMemory(unsigned int size, int killMiniApps); // SceAppMgr (lo habilita el plugin DMR)

// marcas de arranque escritas directamente (sin newlib/bgio): dicen hasta donde llego el programa si se cuelga
// Cada marca lleva los ms desde la primera marca (1.3: medir el tiempo del logo de vitaGL y de cada fase).
static uint64_t gBootT0 = 0;
static void bootMark(const char* s) {
    if (!gBootT0) gBootT0 = sceKernelGetProcessTimeWide();
    char b[96]; int n = std::snprintf(b, sizeof b, "%s %u ms\n", s, (unsigned)((sceKernelGetProcessTimeWide() - gBootT0) / 1000));
    SceUID f = sceIoOpen("ux0:data/lunanights/save/boot.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
    if (f >= 0) { sceIoWrite(f, b, n); sceIoClose(f); }
}

// ---- muestreador de perfiles (save/sampler): un hilo en otro nucleo mira ~2000 veces por segundo que script
// (Game::curCode) y que funcion integrada (gSampFn) esta ejecutando el hilo principal y en que fase del frame.
// No cronometra nada en el hilo principal: los porcentajes son fieles al coste real en la Vita.
namespace vs { extern volatile int gSampFn; }
static volatile int gSampPhase = 0;            // 0 esperando (vsync/entrada), 1 logica, 2 dibujo
static vs::Game* gSampGame = nullptr;
static volatile bool gSampOn = false;
static std::vector<uint32_t> gSampCode, gSampFnH;   // tamano fijo antes de arrancar el hilo
static uint32_t gSampPh[3] = {0, 0, 0}, gSampGml[3] = {0, 0, 0};
static vs::Game* volatile gVigGame = nullptr; static SceUID gMainThread = -1; static char gVigPath[256];
static void vigiaWrite(const char* m) { SceUID fd = sceIoOpen(gVigPath, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666); if (fd >= 0) { sceIoWrite(fd, m, std::strlen(m)); sceIoClose(fd); } }
static int vigiaThread(SceSize, void*) {   // si el bucle principal no avanza en 5 s, anota donde esta atascado (cada 10 s mientras dure); sin malloc ni cerrojos: va directo a vigia.log
    static char m[1400], r[1024];
    int last = -1, quieto = 0, latido = 0;
    vigiaWrite("[vigia] activo\n");
    for (;;) {
        sceKernelDelayThread(1000000);
        vs::Game* g = gVigGame; if (!g) continue;
        int f = g->frame;
        if (++latido % 30 == 0) { std::snprintf(m, sizeof m, "[vigia] latido %d s: fotograma %d, fase %d%c", latido, f, (int)gSampPhase, 10); vigiaWrite(m); }
        if (f != last) { last = f; quieto = 0; continue; }
        if (++quieto == 5 || (quieto > 5 && quieto % 10 == 5)) {
            vs::yycHangReport(r, sizeof r);
            SceKernelThreadInfo ti; std::memset(&ti, 0, sizeof ti); ti.size = sizeof ti;
            int e = sceKernelGetThreadInfo(gMainThread, &ti);
            std::snprintf(m, sizeof m, "[vigia] bucle principal parado %d s en el fotograma %d, sala %d, fase %d | hilo: info %x estado %x espera tipo %x id %x | %s\n",
                quieto, f, g->room, (int)gSampPhase, e, (unsigned)ti.status, (unsigned)ti.waitType, (unsigned)ti.waitId, r);
            vigiaWrite(m);
        }
    }
    return 0;
}
static int samplerThread(SceSize, void*) {
    for (;;) {
        sceKernelDelayThread(500);
        if (!gSampOn) continue;
        int ph = gSampPhase; if (ph < 0 || ph > 2) ph = 0;
        gSampPh[ph]++;
        if (ph == 0) continue;
        int c = gSampGame->curCode, f = vs::gSampFn;
        if (c >= 0 && c < (int)gSampCode.size()) gSampCode[c]++;
        if (f >= 0 && f < (int)gSampFnH.size()) gSampFnH[f]++; else gSampGml[ph]++;
    }
    return 0;
}
static void samplerDump(vs::Game& g) {
    uint32_t tot = gSampPh[0] + gSampPh[1] + gSampPh[2];
    if (!tot) return;
    vs::logf("[muestreo] %u muestras (sala %s, %d instancias): espera %.1f%%, logica %.1f%%, dibujo %.1f%% | codigo GML propio %.1f%%\n",
             tot, g.d.rooms[g.room].name.c_str(), (int)g.insts.size(), 100.0 * gSampPh[0] / tot, 100.0 * gSampPh[1] / tot,
             100.0 * gSampPh[2] / tot, 100.0 * (gSampGml[1] + gSampGml[2]) / tot);
    std::vector<std::pair<uint32_t, int>> v;
    for (size_t k = 0; k < gSampCode.size(); k++) if (gSampCode[k]) v.push_back({gSampCode[k], (int)k});
    std::sort(v.rbegin(), v.rend());
    for (size_t k = 0; k < v.size() && k < 30; k++)
        vs::logf("[muestreo] script %5.1f%%  %s\n", 100.0 * v[k].first / tot, g.d.codes[v[k].second].name.c_str());
    v.clear();
    for (size_t k = 0; k < gSampFnH.size(); k++) if (gSampFnH[k]) v.push_back({gSampFnH[k], (int)k});
    std::sort(v.rbegin(), v.rend());
    for (size_t k = 0; k < v.size() && k < 20; k++)
        vs::logf("[muestreo] funcion %5.1f%%  %s\n", 100.0 * v[k].first / tot, g.d.functions[v[k].second].c_str());
    std::fill(gSampCode.begin(), gSampCode.end(), 0); std::fill(gSampFnH.begin(), gSampFnH.end(), 0);
    for (int k = 0; k < 3; k++) { gSampPh[k] = 0; gSampGml[k] = 0; }
}

static bool gDrawSkip = true;
namespace vs { extern bool gMomoDraw; void probarShaders(Game& g); }
namespace vs { extern long gDiscardFrames; } using vs::gDiscardFrames;   // frames sin dibujar (se informan en [perf])

// Fuente alternativa del menu de MODS: la fuente latina del sistema de la Vita (scePvf), en negrita. Se lee de la
// propia consola: el VPK no lleva ningun archivo de fuente.
namespace vs {
extern bool (*gFontOpen)(float px, float& ascent, float& lineH);
extern bool (*gFontGlyph)(uint32_t cp, std::vector<uint8_t>& alpha, int& w, int& h, int& xoff, int& yoff, float& adv);
}
static ScePvfLibId gPvfLib = nullptr; static ScePvfFontId gPvfFont = nullptr;
static ScePvfPointer pvfAlloc(ScePvfPointer, ScePvfU32 n) { return std::malloc(n); }
static ScePvfPointer pvfRealloc(ScePvfPointer, ScePvfPointer p, ScePvfU32 n) { return std::realloc(p, n); }
static void pvfFree(ScePvfPointer, ScePvfPointer p) { std::free(p); }
namespace vs { extern int gAltStyle; }
static bool vitaFontOpen(float px, float& ascent, float& lineH) {
    if (gPvfFont) { scePvfClose(gPvfFont); gPvfFont = nullptr; }   // cambio de estilo en MODS (9.9)
    if (gPvfLib) { scePvfDoneLib(gPvfLib); gPvfLib = nullptr; }
    ScePvfInitRec init{}; init.maxNumFonts = 4; init.allocFunc = pvfAlloc; init.reallocFunc = pvfRealloc; init.freeFunc = pvfFree;
    ScePvfError err = 0;
    gPvfLib = scePvfNewLib(&init, &err);
    if (!gPvfLib) { vs::logf("[fuente] scePvfNewLib fallo 0x%08X\n", (unsigned)err); return false; }
    scePvfSetResolution(gPvfLib, 72.f, 72.f);   // 72 ppp: un punto = un pixel
    // 9.9: 1 negrita, 2 normal, 3 estrecha, 4 con remates (si la consola no la tiene, scePvf da la mas parecida)
    ScePvfFontStyleInfo st{}; st.languageCode = SCE_PVF_LANGUAGE_LATIN;
    switch (vs::gAltStyle) {
        case 2: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_REGULAR; break;
        case 3: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_NARROW; break;
        case 4: st.familyCode = SCE_PVF_FAMILY_SERIF; st.style = SCE_PVF_STYLE_REGULAR; break;
        default: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_BOLD; break;
    }
    ScePvfFontIndex idx = scePvfFindOptimumFont(gPvfLib, &st, &err);
    if (idx >= 0) gPvfFont = scePvfOpen(gPvfLib, idx, SCE_PVF_FILEBASEDSTREAM, &err);
    if (!gPvfFont) gPvfFont = scePvfOpenDefaultLatinFontOnSharedMemory(gPvfLib, &err);
    if (!gPvfFont) { vs::logf("[fuente] no se pudo abrir la fuente del sistema 0x%08X\n", (unsigned)err); return false; }
    scePvfSetCharSize(gPvfFont, px, px);
    // En la Vita, scePvfGetFontInfo y los campos bitmap* de ScePvfCharInfo salen vacios o invalidos; las metricas del
    // glifo (glyphMetrics, en 1/64 de pixel) si son correctas. Ascenso con la 'H' y descenso con la 'g'.
    auto bearingY = [](uint16_t c, float& top, float& height) {
        ScePvfCharInfo ci{};
        if (scePvfGetCharInfo(gPvfFont, c, &ci) < 0) return false;
        top = ci.glyphMetrics.horizontalBearingY64 / 64.f; height = ci.glyphMetrics.height64 / 64.f;
        return std::isfinite(top) && std::isfinite(height) && height > 0;
    };
    float hTop = 0, hH = 0, gTop = 0, gH = 0;
    float asc = bearingY('H', hTop, hH) ? hTop * 1.15f : px * 0.8f;
    float desc = bearingY('g', gTop, gH) ? std::max(0.f, gH - gTop) : px * 0.2f;
    ascent = asc; lineH = asc + desc;
    if (!std::isfinite(lineH) || lineH <= 0) { ascent = px * 0.8f; lineH = px; }
    vs::logf("[fuente] sistema (estilo %d): indice %d, ascenso %.1f, descenso %.1f\n", vs::gAltStyle, (int)idx, (double)asc, (double)desc);
    return true;
}
static bool vitaFontGlyph(uint32_t cp, std::vector<uint8_t>& alpha, int& w, int& h, int& xoff, int& yoff, float& adv) {
    if (!gPvfFont || cp > 0xFFFF) return false;
    if (cp != 32 && !scePvfIsElement(gPvfFont, (ScePvfCharCode)cp)) return false;
    ScePvfCharInfo ci{};
    if (scePvfGetCharInfo(gPvfFont, (ScePvfCharCode)cp, &ci) < 0) return false;
    const ScePvfIGlyphMetricsInfo& m = ci.glyphMetrics;
    adv = m.horizontalAdvance64 / 64.f;
    // caja del glifo a partir de las metricas, con 1 pixel de margen por cada lado
    int left = (int)std::floor(m.horizontalBearingX64 / 64.f) - 1, top = (int)std::ceil(m.horizontalBearingY64 / 64.f) + 1;
    w = (int)std::ceil(m.width64 / 64.f) + 3; h = (int)std::ceil(m.height64 / 64.f) + 3;
    if (cp == 32 || m.width64 == 0 || m.height64 == 0) { w = h = 0; }
    if (w > 256 || h > 256) return false;
    xoff = left; yoff = -top;
    alpha.assign((size_t)std::max(0, w) * std::max(0, h), 0);
    int ink = 0;
    if (w > 0 && h > 0) {
        ScePvfUserImageBufferRec ib{}; ib.pixelFormat = SCE_PVF_USERIMAGE_DIRECT8;
        ib.xPos64 = -left * 64; ib.yPos64 = top * 64;   // origen (linea base) dentro del bitmap
        ib.rect.width = (ScePvfU16)w; ib.rect.height = (ScePvfU16)h; ib.bytesPerLine = (ScePvfU16)w; ib.buffer = alpha.data();
        if (scePvfGetCharGlyphImage(gPvfFont, (ScePvfCharCode)cp, &ib) < 0) return false;
        for (uint8_t v : alpha) ink += v > 0;
    }
    if (cp == 'A') vs::logf("[fuente] 'A': %dx%d izq %d arriba %d avance %.1f, %d pixeles con tinta\n", w, h, left, top, (double)adv, ink);
    return true;
}

// vitaGL compila shaders en el hilo principal la primera vez que hace falta una combinacion: se anota cuanto tarda y cuando
extern "C" SceGxmProgram* __real_shark_compile_shader_extended(const char*, uint32_t*, shark_type, shark_opt, int32_t, int32_t, int32_t);
extern "C" SceGxmProgram* __wrap_shark_compile_shader_extended(const char* src, uint32_t* size, shark_type type, shark_opt opt, int32_t fm, int32_t fp, int32_t fi) {
    const uint32_t n = *size; uint32_t h = 2166136261u; for (uint32_t k = 0; k < n; k++) h = (h ^ (unsigned char)src[k]) * 16777619u;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    SceGxmProgram* p = __real_shark_compile_shader_extended(src, size, type, opt, fm, fp, fi);
    if (vs::gGame) vs::logf("[shader] frame %d: compilado en %.1f ms (%s, %u letras, huella %08x)\n", vs::gGame->frame, (sceKernelGetProcessTimeWide() - t0) / 1000.0, type == SHARK_VERTEX_SHADER ? "vertices" : "pixeles", (unsigned)n, (unsigned)h);
    return p;
}
// Saltar un dibujo solo si el juego va de verdad atrasado (save/sinrapidas: como antes, siempre que la CPU pasa de 15,5 ms)
static bool gSaltaSiTarde = true;
static void guardarCaptura(const std::string& path, int w, int h) {
    std::vector<uint8_t> px((size_t)w * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    const int stride = (w * 3 + 3) & ~3;
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return;
    uint8_t hd[54] = {'B', 'M'};
    auto put = [&](int o, uint32_t v) { hd[o] = v; hd[o + 1] = v >> 8; hd[o + 2] = v >> 16; hd[o + 3] = v >> 24; };
    put(2, 54 + stride * h); put(10, 54); put(14, 40); put(18, w); put(22, h); hd[26] = 1; hd[28] = 24; put(34, stride * h);
    std::fwrite(hd, 1, 54, f);
    std::vector<uint8_t> row(stride, 0);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) { const uint8_t* p = &px[((size_t)y * w + x) * 4]; row[x * 3] = p[2]; row[x * 3 + 1] = p[1]; row[x * 3 + 2] = p[0]; }
        std::fwrite(row.data(), 1, stride, f);
    }
    std::fclose(f);
}

int main(int, char**) {
#ifdef VS_DIRECTO
    static_assert(sizeof(void*) == 4, "solo ARM de 32 bits");
    alignas(16) char pilaJuego[1024 * 1024]; dx_pila = (uint32_t)(uintptr_t)(pilaJuego + sizeof pilaJuego - 4096); __asm__ volatile("" :: "r"(pilaJuego) : "memory");
#endif
    sceIoMkdir("ux0:data/lunanights", 0777); sceIoMkdir("ux0:data/lunanights/save", 0777);
    // La Vita arranca con FPSCR = FZ + DN: la logica traducida necesita IEEE completo (denormales y NaN como en x86)
    { uint32_t f; __asm__ volatile("vmrs %0, fpscr" : "=r"(f)); f &= ~((1u << 24) | (1u << 25)); __asm__ volatile("vmsr fpscr, %0" :: "r"(f)); }
    { SceUID f = sceIoOpen("ux0:data/lunanights/save/boot.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777); if (f >= 0) sceIoClose(f); }
    bootMark("main");
    // Relojes: 500 MHz CPU / 222 MHz GPU. Sin overclock (PSVshell) el sistema se queda en 444 como maximo.
    aplicarRelojes();
    { SceIoStat pst; vs::gPruebas = sceIoGetstat("app0:pruebas.txt", &pst) >= 0; }   // solo lo lleva el VPK de pruebas (vspruebas.vpk)
    // DMR: ampliar el presupuesto de memoria MAIN (hasta 381 MiB) ANTES de iniciar vitaGL, que toma la RAM libre
    // para texturas. Sin el plugin la llamada falla y se sigue con la memoria normal.
    int grownMB = 0;
    for (int mb = 128; mb >= 16; mb /= 2) if (sceAppMgrGrowMemory((unsigned)mb << 20, 1) >= 0) { grownMB = mb; break; }
    // hilo principal (logica GML + dibujo) fijo en el nucleo 0
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
    bootMark(grownMB ? "dmr ok" : "dmr no");
    // 03-12: escenas por frame de los render targets de superficies (vitaGL: 1 por defecto). Momodora vuelve a dibujar en
    // application_surface despues de copiarla al reflejo de oWater (Post Draw de oMain): con 1, la segunda escena del mismo
    // frame esperaba a la GPU (~10 ms; 18-20 % de frames perdidos en rmCity01/02, rmCity10B, rmGarden02). Prueba:
    // save/escenasfbo con un numero (1..8) lo cambia.
    int fboScenes = 4;
    if (FILE* ef = vs::gPruebas ? std::fopen((std::string(kRoot) + "/save/escenasfbo").c_str(), "r") : nullptr) { int v = 0; if (std::fscanf(ef, "%d", &v) == 1 && v >= 1 && v <= 8) fboScenes = v; std::fclose(ef); }
    vglSetupRenderTargetScenesNum(1, (uint8_t)fboScenes);
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    bootMark("vgl ok");
    vglWaitVblankStart(GL_TRUE);   // tope fijo de 60 fps (vsync)
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);

    std::string root = kRoot, dataDir = root + "/vsdata", gameDir = root + "/game", saveDir = root + "/save";
    sceIoMkdir(root.c_str(), 0777); sceIoMkdir(saveDir.c_str(), 0777);
    respaldarPartidas(saveDir);

    static Game game;
    std::string err;
    {
        // game.vsd se carga una sola vez, directamente en el juego (antes se leia aqui en una copia temporal solo para
        // los tamanos de textura y luego Game::init lo volvia a leer: ~8 s de mas en el arranque)
        GameData& tmp = game.d;
        vs::gVsdClock = []() { return sceKernelGetProcessTimeWide() / 1000.0; };
        cargaAbre(vs::steamVersion(gameDir)); bootMark("imagen de carga leida");
        gCarga.e.titulo = "Cargando..."; cargaPinta(); bootMark("compuesta"); cargaMuestra(); bootMark("en pantalla");
        std::string salida = root;
        if (vs::testFileExists(saveDir, "convprueba")) { salida = root + "/conv_prueba"; dataDir = salida + "/vsdata"; }   // prueba: convierte y juega desde una carpeta aparte
        if (!prepararDatos(salida, gameDir, err)) {
            showError(err + "\n\nCopia el contenido de\nSteam/steamapps/common/Touhou Luna Nights\na ux0:data/lunanights/game/");
            sceKernelExitProcess(0); return 0;
        }
        gCarga.e.titulo = "Cargando..."; gCarga.e.aviso.clear(); cargaPinta(); cargaMuestra();
        if (salida != root) if (FILE* f = std::fopen((saveDir + "/conv_sumas.txt").c_str(), "wb")) {   // prueba: huella de cada archivo, para compararlo con el PC
            for (const char* sub : {"", "tex/", "snd/"}) {
                std::vector<std::string> n; SceUID d = sceIoDopen((dataDir + "/" + sub).c_str()); SceIoDirent e{};
                while (d >= 0 && sceIoDread(d, &e) > 0) if (!SCE_S_ISDIR(e.d_stat.st_mode)) n.push_back(e.d_name);
                if (d >= 0) sceIoDclose(d);
                std::sort(n.begin(), n.end());
                for (auto& x : n) std::fprintf(f, "%s  %s%s\n", vs::sha256File(dataDir + "/" + sub + x, nullptr).c_str(), sub, x.c_str());
            }
            std::fclose(f);
        }
        bootMark("leyendo game.vsd");
        if (!tmp.load(dataDir + "/game.vsd", err)) {
            showError("Los datos preparados no se pueden leer.\n\nBorra la carpeta ux0:data/lunanights/vsdata\ny abre el juego para prepararlos otra vez.\n\n(" + err + ")");
            sceKernelExitProcess(0); return 0;
        }
        cargaCierra();
        // texturas DXT (.vdx): ~190 MB todas; el resto de la memoria de vitaGL queda para buffers
        gfx::init(dataDir + "/tex", (size_t)96 * 1024 * 1024);   // Luna Nights: con 156 MB (los de Valdis) no se expulsaba nada y al pasar de stage01 a stage02 se acababa la memoria de vitaGL y el juego se colgaba; stage02 sola usa ~93 MB
        for (size_t i = 0; i < tmp.textures.size(); i++) gfx::setPageSize((int)i, tmp.textures[i].w, tmp.textures[i].h);
        gWinW = 960; gWinH = 540;
    }
    SceIoStat st;
    vs::gLangDirs = {root + "/lang", "app0:lang"};   // traduccion: ux0:data/valdis/lang (para probar) o la del VPK
    { SceIoStat sst; if (vs::gPruebas && sceIoGetstat((saveDir + "/sinatajos").c_str(), &sst) >= 0) vs::gYycSinAtajos = true; }   // atajos nativos desactivados (comparar)
    if (vs::testFileExists(saveDir, "sincachefog")) setenv("VS_SINCACHEFOG", "1", 1);   // comparar: barreras de jefe sin repetir los quads grabados
    game.in.gpConnected = true;   // antes de crear la primera sala: el juego mira si hay mando solo al arrancar
    vs::gSteamVer = vs::steamVersion(gameDir); if (vs::testFileExists(saveDir, "sininicial")) vs::gInicial = false;
    vs::gYycExe = gameDir + "/touhou_luna_nights.exe";   // solo se leen sus datos (.rdata y .data)
    if (vs::testFileExists(saveDir, "sinrapidas")) audio::gListaSonidos = false;   // antes de audioInit
    if (vs::testFileExists(saveDir, "sinfiltroc")) { vs::gFiltroC = false; logf("[prueba] cuchillos con la lista de choques completa\n"); }
    if (vs::testFileExists(saveDir, "reloj444")) { gPideMHz = 444; aplicarRelojes(); }
    if (vs::testFileExists(saveDir, "precargavieja")) { gfx::gPrecargaSaca = false; logf("[prueba] precarga de texturas como antes\n"); }
    if (vs::testFileExists(saveDir, "sinsiluetas")) { gfx::gSiluetas = false; logf("[prueba] sin siluetas (gpu_set_fog)\n"); }
    if (vs::testFileExists(saveDir, "sinnativos")) { vs::gNativos = false; vs::gSuelo = 0; logf("[prueba] destellos, chispas, lluvia, gemas y suelo por el codigo original\n"); }
    if (vs::testFileExists(saveDir, "sincolc")) { vs::gColC = 0; logf("[prueba] collision_c (cuchillos) por el codigo original\n"); }
    if (vs::testFileExists(saveDir, "det")) { game.det = true; game.detSeed = 7; }   // pruebas: azar del juego fijo (como --det 7 en PC) para comparar medidas
    if (!game.init(dataDir, gameDir, saveDir, err)) { showError("Error al iniciar: " + err); bgio::flush(); sceKernelExitProcess(0); return 0; }
    vs::logf("[version] VPK de %s\n", vs::gPruebas ? "pruebas" : "jugar: sin recorridos, botones ni archivos de prueba");
    if (!gConversionMsg.empty()) vs::logf("%s%c", gConversionMsg.c_str(), 10);
    if (!gRespaldoMsg.empty()) vs::logf("%s%c", gRespaldoMsg.c_str(), 10);
    if (gPideMHz == 444) logf("[prueba] se piden 444 MHz: CPU a %d MHz\n", gArmMHz);
    logf("[sistema] CPU %d MHz, GPU %d MHz | DMR: %s | 4.o nucleo: %s | memoria vitaGL libre: VRAM %u MB, RAM %u MB, phycont %u MB, total %u MB\n",
         scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(),
         grownMB ? (std::to_string(grownMB) + " MB extra").c_str() : "no (sin plugin, memoria normal)",
         vs::coreAvailable(SCE_KERNEL_CPU_MASK_SYSTEM) ? "si (CapUnlocker)" : "no",
         (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 20), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 20),
         (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 20), (unsigned)(vglMemFree(VGL_MEM_ALL) >> 20));

    bootMark("init ok"); vs::probarShaders(game);
    logf("[arranque] game.vsd: lectura %.0f ms, analisis %.0f ms\n", vs::gVsdReadMs, vs::gVsdParseMs);
    if (vs::testFileExists(saveDir, "sinrapidas")) { xl_rapidas = 0; vs::gPuente = vs::gDirecta = false; vs::gPuntos = vs::gSalto = vs::gSuelo = vs::gRecorte = vs::gColC = 0; vs::gFiltroC = vs::gNativos = false; gfx::gCopiaHilo = false; gSaltaSiTarde = false; logf("[prueba] atajos de RValue, puente rapido y tablas apagados\n"); }
    if (vs::testFileExists(saveDir, "yycperfil")) {   // Momodora: perfilador de la logica traducida; un numero dentro = umbral de "evento lento" en us
        vs::gYycPerf = true;
        if (FILE* f = std::fopen(vs::testFilePath(saveDir, "yycperfil").c_str(), "r")) { double v = 0; if (std::fscanf(f, "%lf", &v) == 1 && v > 0) vs::gYycLentoUs = v; std::fclose(f); }   // Luna Nights: 2 = tambien cada funcion integrada
    }
    if (vs::testFileExists(saveDir, "prof")) game.prof = true; // perfilador: crea el archivo save/prof
    if (vs::testFileExists(saveDir, "profphase")) { game.prof = true; vs::gProfPhaseOnly = true; } // fases + scripts con AOT
    if (vs::testFileExists(saveDir, "proffases")) { game.prof = true; vs::gProfPhaseOnly = true; vs::gProfLight = true; } // solo fases
    if (vs::testFileExists(saveDir, "perfverbose")) game.perfVerbose = true; // una linea [perf] por segundo
    { if (vs::testFileExists(saveDir, "profdibujo")) vs::gDrawProf = true; }
    gAudioRun = true;
    // audio en el nucleo 1 (la mezcla no debe competir con la logica del nucleo 0)
    SceUID th = sceKernelCreateThread("vs_audio", audioThread, 0x10000100, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    if (th >= 0) sceKernelStartThread(th, 0, nullptr);

    vs::logf("[gfx] escenas por frame de las superficies: %d%c", fboScenes, 10);
    // Depuracion: save/warp.txt con lineas "SALA FRAMES DESTINO" = room_goto(DESTINO) tras FRAMES frames en SALA
    // (como --warp en PC; sirve para medir entradas a salas con vita-agent sin jugar hasta ellas)
    // Opcional "SALA FRAMES DESTINO X Y": 30 frames despues de llegar a DESTINO pone al jugador en (X, Y) (23-11: subir al tren)
    struct Warp { std::string from; int delay; std::string to; double x = -1, y = -1; int posAt = -1; };
    std::vector<Warp> warps;
    if (FILE* wf = vs::gPruebas ? std::fopen((saveDir + "/warp.txt").c_str(), "r") : nullptr) {
        char line[512];
        while (std::fgets(line, sizeof line, wf)) {
            char a[128], c[128]; int dl; double x, y;
            int n = std::sscanf(line, "%127s %d %127s %lf %lf", a, &dl, c, &x, &y);
            if (n >= 3) { Warp w{a, dl, c}; if (n == 5) { w.x = x; w.y = y; } warps.push_back(w); }
        }
        std::fclose(wf);
        vs::logf("[warp] %d saltos de depuracion cargados de save/warp.txt\n", (int)warps.size());
    }
    int roomEnterFrame = 0, lastRoom = -1;
    vs::gFontOpen = vitaFontOpen; vs::gFontGlyph = vitaFontGlyph;
    vs::gFontCachePath = dataDir + "/fuente_sistema.cache";   // atlas de la fuente del sistema, generado en esta consola
    vs::debugTourInit(game, saveDir);   // save/tour.txt, stress.txt, godmode (pruebas de rendimiento)
    {   // save/nodrawskip: desactiva el dibujo a 30 fps (para medir el coste real de cada frame)
        gDrawSkip = !vs::testFileExists(saveDir, "nodrawskip");
        vs::logf("[sistema] dibujo a 30 fps cuando la logica no llega: %s\n", gDrawSkip ? "activo" : "desactivado (save/nodrawskip)");
    }
    {   // 9.1: si la sesion anterior termino en un fallo, la Vita dejo un volcado nuevo en ux0:data: se anota aqui
        std::string seenPath = saveDir + "/volcados_vistos.txt", seen, list;
        if (FILE* f = std::fopen(seenPath.c_str(), "rb")) { char b[4096]; size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) seen.append(b, n); std::fclose(f); }
        SceUID d = sceIoDopen("ux0:data");
        int nuevos = 0;
        if (d >= 0) {
            SceIoDirent e;
            while (sceIoDread(d, &e) > 0) {
                std::string n = e.d_name;
                // eboot.bin: fallo del programa; GPUCRASH: fallo de la GPU (9.13: la consola se apaga; puede venir de otra app)
                bool gpu = n.find("GPUCRASH") != std::string::npos;
                if (n.compare(0, 9, "psp2core-") != 0 || (n.find("eboot.bin") == std::string::npos && !gpu)) continue;
                list += n + "\n";
                if (seen.find(n) == std::string::npos) {
                    nuevos++;
                    vs::logf("[cuelgue] la Vita guardo un volcado de %s: ux0:data/%s (%04d-%02d-%02d %02d:%02d). Envialo para revisarlo\n",
                             gpu ? "un fallo de la GPU (puede ser de otra app)" : "un fallo del juego",
                             n.c_str(), e.d_stat.st_mtime.year, e.d_stat.st_mtime.month, e.d_stat.st_mtime.day, e.d_stat.st_mtime.hour, e.d_stat.st_mtime.minute);
                }
            }
            sceIoDclose(d);
        }
        if (nuevos || seen.empty()) if (FILE* f = std::fopen(seenPath.c_str(), "wb")) { std::fwrite(list.data(), 1, list.size(), f); std::fclose(f); }
        if (!nuevos) vs::logf("[cuelgue] sin fallos nuevos desde la ultima sesion\n");
    }
    bool discardNext = false;
    uint64_t sampDumpAt = 0;
    {
        SceIoStat sst;
        if (vs::gPruebas && sceIoGetstat((saveDir + "/sampler").c_str(), &sst) >= 0) {
            gSampGame = &game; gSampCode.assign(game.d.codes.size(), 0); gSampFnH.assign(game.d.functions.size(), 0);
            SceUID st = sceKernelCreateThread("vs_sampler", samplerThread, 0x10000100, 0x4000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
            if (st >= 0 && sceKernelStartThread(st, 0, nullptr) >= 0) { gSampOn = true; sampDumpAt = sceKernelGetProcessTimeWide() + 10000000; vs::logf("[muestreo] activo (nucleo 2, cada 0,5 ms, informe cada 10 s)\n"); }
        }
    }
    gMainThread = sceKernelGetThreadId(); std::snprintf(gVigPath, sizeof gVigPath, "%s/vigia.log", saveDir.c_str());
    gVigGame = &game;
    { SceUID vt = sceKernelCreateThread("vs_vigia", vigiaThread, 0x10000100, 0x4000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr); if (vt >= 0) sceKernelStartThread(vt, 0, nullptr); }
    uint64_t prevFrameT = sceKernelGetProcessTimeWide();

    // Prueba sin agente de entrada ni capturas: save/botones_XX.txt. "ITER MASCARA DUR" = botones (bits de SceCtrl, en hex)
    // pulsados DUR vueltas del bucle desde la vuelta ITER (tambien con un menu abierto); "cap ITER" = guarda la pantalla en
    // save/cap_ITER.bmp
    struct Boton { int at, dur; unsigned mask; }; std::vector<Boton> botones; std::vector<int> capturas; int vuelta = 0, capPend = -1;
    {
        std::string bp = vs::testFilePath(saveDir, "botones.txt");
        if (!bp.empty()) if (FILE* bf = std::fopen(bp.c_str(), "r")) {
            char line[128];
            while (std::fgets(line, sizeof line, bf)) {
                Boton k; int c;
                if (std::sscanf(line, "cap %d", &c) == 1) capturas.push_back(c);
                else if (std::sscanf(line, "%d %x %d", &k.at, &k.mask, &k.dur) == 3) botones.push_back(k);
            }
            std::fclose(bf);
            vs::logf("[botones] %d pulsaciones y %d capturas programadas\n", (int)botones.size(), (int)capturas.size());
        }
    }
    game.in.gpConnected = true;
    uint64_t fpsT = sceKernelGetProcessTimeWide(); int fpsFrames = 0;
    while (!game.endRequested) {
        if (!warps.empty()) {
            if (game.room != lastRoom) { lastRoom = game.room; roomEnterFrame = game.frame; }
            for (auto& w : warps)
                if (w.delay >= 0 && game.d.rooms[game.room].name == w.from && game.frame - roomEnterFrame == w.delay) {
                    for (size_t r = 0; r < game.d.rooms.size(); r++) if (game.d.rooms[r].name == w.to) game.pendingRoom = (int)r;
                    w.delay = -1; if (w.x >= 0) w.posAt = 0;
                }
            for (auto& w : warps)
                if (w.posAt >= 0 && game.d.rooms[game.room].name == w.to && game.frame - roomEnterFrame == 30) {
                    for (size_t o = 0; o < game.d.objects.size(); o++) if (game.d.objects[o].name == "obj_player")
                        for (auto* in : game.instancesOf((int)o)) { in->x = w.x; in->y = w.y; vs::geomTouchObj(in->obj); vs::gGeomEpoch++; }
                    vs::logf("[warp] jugador en %.0f, %.0f (%s)\n", w.x, w.y, w.to.c_str());
                    w.posAt = -1;
                }
        }
        SceCtrlData pad{}; sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t b = pad.buttons;
        {   // lectura extendida (L1/R1/L3/R3): el agente de pruebas inyecta L y R ahi (24-11: no llegaban por la normal)
            SceCtrlData pad2{};
            if (sceCtrlPeekBufferPositiveExt2(0, &pad2, 1) >= 0) b |= pad2.buttons;
        }
        // L1/R1 cuentan como L/R: el agente de pruebas (vita-agent) envia L y R con esos bits; el L/R fisico de la Vita es
        // LTRIGGER/RTRIGGER. Sin esto, L y R del agente no cambiaban de pestaña en la pausa.
        if (b & SCE_CTRL_L1) b |= SCE_CTRL_LTRIGGER;
        if (b & SCE_CTRL_R1) b |= SCE_CTRL_RTRIGGER;
        {   // pruebas: save/padlog anota cada cambio de botones (bits crudos) en vsrunner.log
            static int padlog = -1; static uint32_t lastRaw = 0;
            if (padlog < 0) padlog = vs::testFileExists(saveDir, "padlog") ? 1 : 0;
            if (padlog && b != lastRaw) { lastRaw = b; vs::logf("[mando] botones 0x%08X (normal 0x%08X)\n", (unsigned)b, (unsigned)pad.buttons); }
        }
        ++vuelta;
        for (auto& k : botones) if (vuelta >= k.at && vuelta < k.at + k.dur) b |= k.mask;
        for (int c : capturas) if (c == vuelta) capPend = c;
        bool* g = game.in.gpBtn;
        g[0] = b & SCE_CTRL_CROSS; g[1] = b & SCE_CTRL_CIRCLE; g[2] = b & SCE_CTRL_SQUARE; g[3] = b & SCE_CTRL_TRIANGLE;
        g[4] = false; g[5] = false; g[6] = b & SCE_CTRL_LTRIGGER; g[7] = b & SCE_CTRL_RTRIGGER;
        g[8] = b & SCE_CTRL_SELECT; g[9] = b & SCE_CTRL_START; g[10] = false; g[11] = false;
        g[12] = b & SCE_CTRL_UP; g[13] = b & SCE_CTRL_DOWN; g[14] = b & SCE_CTRL_LEFT; g[15] = b & SCE_CTRL_RIGHT;
        SceTouchData touch{};
        if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &touch, 1) > 0)
            for (int t = 0; t < (int)touch.reportNum; t++) {   // zonas del panel trasero: menu de MODS (por defecto solo arriba)
                int z = vs::rearTouchZone(touch.report[t].x, touch.report[t].y);
                if (z == 1) g[4] = true; else if (z == 2) g[5] = true;
            }
        auto axis = [](uint8_t v) { float f = (v - 128) / 127.f; return std::fabs(f) < 0.15f ? 0.f : std::max(-1.f, std::min(1.f, f)); };
        game.in.gpAxis[0] = axis(pad.lx); game.in.gpAxis[1] = axis(pad.ly);
        game.in.gpAxis[2] = axis(pad.rx); game.in.gpAxis[3] = axis(pad.ry);

        // Dibujo a 30 fps cuando la logica no llega (regla del proyecto: minimo 30 fps en las salas exigentes): si el
        // frame anterior se paso del presupuesto, este ejecuta logica y eventos Draw pero no dibuja ni espera a la
        // pantalla. Nunca dos seguidos. Asi el juego sigue a 60 pasos por segundo en vez de ir a camara lenta.
        bool discard = gDrawSkip && discardNext;
        gfx::setDiscard(discard);
        uint32_t cb = 0;   // menus: SELECT abre MODS, SELECT + L + R abre TRUCOS
        if (b & SCE_CTRL_UP) cb |= 1; if (b & SCE_CTRL_DOWN) cb |= 2; if (b & SCE_CTRL_LEFT) cb |= 4; if (b & SCE_CTRL_RIGHT) cb |= 8;
        if (b & SCE_CTRL_CROSS) cb |= 16; if (b & SCE_CTRL_CIRCLE) cb |= 32; if (b & SCE_CTRL_SELECT) cb |= 64;
        if (b & SCE_CTRL_LTRIGGER) cb |= 128; if (b & SCE_CTRL_RTRIGGER) cb |= 256;
        const bool cheatPause = vs::cheatsInput(game, cb);   // SELECT: menu MODS (logros, idioma, letra...); SELECT + L + R: TRUCOS. Abierto, el juego se pausa
        uint64_t t0 = sceKernelGetProcessTimeWide();
        if (!cheatPause) {
            vs::keysApplyPad(game); vs::guionMando(game, saveDir);
            game.inputBeginFrame();
            vs::debugTourBeforeStep(game);
            gSampPhase = 1;
            game.step();
        }
        uint64_t t1 = sceKernelGetProcessTimeWide();
        gfx::setScreen(960, 540, gWinW, gWinH, 2);
        gSampPhase = 2;
        // draw_enable_drawevent(false) (opcion "GFX : Low" del juego: lo alterna un frame si y otro no): en GMS1 ese
        // frame no se dibuja nada ni se refresca la pantalla, se queda la imagen anterior. Antes se dibujaba la sala
        // con los sprites por defecto en lugar de los eventos Draw -> parpadeos y graficos rotos.
        bool noDraw = !game.drawEventsEnabled || game.stepAborted;   // paso cortado por cambio de sala: no se dibuja (GMS1)
        if (!noDraw) game.draw();
        gSampPhase = 0;
        uint64_t t2 = sceKernelGetProcessTimeWide();
        if (sampDumpAt && t2 >= sampDumpAt) { samplerDump(game); sampDumpAt = t2 + 10000000; }
        {   // memoria cada 15 s y en cada cambio de sala (9.13: buscar el error de GPU; antes cada minuto)
            static uint64_t memAt = 0, bootT = 0; static int memRoom = -2;
            if (!bootT) bootT = t2;
            if (!memAt) memAt = t2 + 15000000;
            if (t2 >= memAt || game.room != memRoom) {
                if (t2 >= memAt) memAt = t2 + 15000000;
                memRoom = game.room;
                struct mallinfo mi = mallinfo();
                int pages = 0; size_t tbytes = 0; gfx::stats(pages, tbytes);
                vs::logf("[memoria] %us | heap usado %u KB (reservado %u KB) | vitaGL libre: VRAM %u KB, RAM %u KB, phycont %u KB | texturas %d (%u KB) | instancias %d | sala %s\n",
                         (unsigned)((t2 - bootT) / 1000000), (unsigned)(mi.uordblks >> 10), (unsigned)(mi.arena >> 10), (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10),
                         (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 10), pages, (unsigned)(tbytes >> 10),
                         (int)game.insts.size(), game.d.rooms[game.room].name.c_str());
            }
        }
        // 9.8 (GFX : Low): plazo acumulado de 16,667 ms por paso. Antes, un frame sin dibujo dormia hasta 16,6 ms desde
        // su propio inicio aunque el anterior (con dibujo) se hubiera pasado: el retraso nunca se recuperaba y con GFX Low
        // el juego iba por debajo de 60 pasos por segundo. Ahora solo duerme si va adelantado respecto al plazo; los
        // frames con dibujo los marca el vsync, y si llegan tarde (menos de 50 ms) el siguiente sin dibujo lo recupera.
        static uint64_t deadline = 0;
        uint64_t due = (deadline && t0 < deadline + 50000 && t0 + 50000 > deadline ? deadline : t0) + 16667;
        // Un frame descartado (salto de dibujo) tambien espera a su plazo: antes corria en el acto y, encadenado con frames de
        // dibujo largos, el juego iba a ~90 pasos/s (1,5 veces rapido) en rmForest01B/10D/18 (Momodora, 01-12-2026)
        const uint64_t tSw = sceKernelGetProcessTimeWide();
        if (noDraw || discard) {
            if (discard) gDiscardFrames++;
            uint64_t tn = sceKernelGetProcessTimeWide();
            if (tn < due) sceKernelDelayThread((SceUInt)(due - tn));
        } else {
            if (capPend >= 0) { guardarCaptura(saveDir + "/cap_" + std::to_string(capPend) + ".bmp", gWinW, gWinH); vs::logf("[botones] captura %d (frame %d, sala %s)\n", capPend, game.frame, game.d.rooms[game.room].name.c_str()); capPend = -1; }
            vglSwapBuffers(GL_FALSE);
        }
        bool vaTarde = true;
        {
            uint64_t te = sceKernelGetProcessTimeWide();
            // Con imagenes ya en cola, un fotograma largo no llega tarde: saltar el dibujo siguiente solo alargaba la espera hasta su plazo
            // (medido en la Vita: 17 a 36 ms parado, fotogramas de 30 a 50 ms en stage02)
            if (gSaltaSiTarde) vaTarde = te > due;
            // El mismo reloj para todos los frames. Medido en la Vita (24-11): con un frame de cada dos sin dibujo, el
            // cambio de buffer no espera al vsync (hay sitio en la cola) y sincronizarse con su final daba ~79 pasos por
            // segundo con GFX Low. Solo si se va mas de 50 ms tarde se renuncia a recuperar y se toma el tiempo real.
            deadline = te > due + 50000 ? te : due;
        }
        discardNext = !noDraw && !discard && (t2 - t0) > 15500 && vaTarde;
        gfx::perf().swapMs += (sceKernelGetProcessTimeWide() - t2) / 1000.0;   // espera a la GPU / vsync
        {   // desglose de los fotogramas de mas de 30 ms (como mucho 80 lineas por partida)
            static uint64_t finAnt = 0; static double cpuAnt = 0; static bool descAnt = false; static int nL = 0;
            const uint64_t tf = sceKernelGetProcessTimeWide(); const double cpu = (t2 - t0) / 1000.0, total = finAnt ? (tf - finAnt) / 1000.0 : 0;
            if (total > 30 && game.frame > 60 && nL < 80) { nL++;
                vs::logf("[largo] frame %d %s: %.1f ms | antes del paso %.1f | logica %.1f | dibujo %.1f | registro %.1f | %s %.1f | cargas %.1f ms | anterior: cpu %.1f%s\n", game.frame, game.d.rooms[game.room].name.c_str(), total,
                         (t0 - finAnt) / 1000.0, (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, (tSw - t2) / 1000.0, discard || noDraw ? "sin dibujar, espera" : "espera a la pantalla", (tf - tSw) / 1000.0, gfx::perf().uploadMs, cpuAnt, descAnt ? ", sin dibujar" : ""); }
            finAnt = tf; cpuAnt = cpu; descAnt = discard || noDraw;
        }
        game.perfFrame((t1 - t0) / 1000.0, (t2 - t1) / 1000.0);
        { uint64_t tf = sceKernelGetProcessTimeWide(); vs::debugTourAfterFrame(game, (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, (tf - prevFrameT) / 1000.0); prevFrameT = tf; }
        if (game.prof) { game.profPhase[11] += (double)(t2 - t1); if (game.profFrames >= 600) game.profDump(); }

        {   // primeros frames presentados: cuanto tarda en verse el juego tras el logo
            static int shown = 0;
            if (shown < 3 && !noDraw && !discard) { shown++; char m[32]; std::snprintf(m, sizeof m, "frame %d (%d)", shown, game.frame); bootMark(m); }
        }
        fpsFrames++;
        {   // prueba (save/relojprueba): baja los relojes a los de por defecto en el frame 600, como al volver del reposo
            static const bool rp = vs::testFileExists(saveDir, "relojprueba");
            if (rp && game.frame == 600) { scePowerSetArmClockFrequency(333); scePowerSetGpuClockFrequency(111); vs::logf("[energia] prueba: relojes bajados a %d/%d MHz%c", scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(), 10); }
        }
        uint64_t now = sceKernelGetProcessTimeWide();
        if (now - fpsT >= 1000000) {
            game.fps = fpsFrames; fpsFrames = 0; fpsT = now;
            int arm = scePowerGetArmClockFrequency();
            if (arm != gArmMHz || scePowerGetGpuClockFrequency() != 222) {   // vuelta del reposo: relojes por defecto
                int gpu = scePowerGetGpuClockFrequency(); aplicarRelojes();
                vs::logf("[energia] relojes restaurados (CPU %d -> %d MHz, GPU %d -> %d MHz)%c", arm, scePowerGetArmClockFrequency(), gpu, scePowerGetGpuClockFrequency(), 10);
            }
        }
    }
    gAudioRun = false;
    sceKernelWaitThreadEnd(th, nullptr, nullptr);
    bgio::flush();
    sceKernelExitProcess(0);
    return 0;
}
