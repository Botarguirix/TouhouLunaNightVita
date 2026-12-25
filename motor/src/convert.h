// Conversion de los archivos ORIGINALES de Steam a los datos del runner, ejecutable en la propia consola.
// Equivale a tools/build_vsdata.py (+ tools/export_vsdata.csx): data.win -> game.vsd + snd/*.wav + tex/*.vdx,
// y las imagenes data_*/ *.png -> *.png.vdx. Asi no hace falta un PC para preparar los datos.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>
#include <string>

namespace vs {

// progreso: texto de la fase y fraccion global 0..1
using ConvertProgress = std::function<void(const char* what, float frac)>;

// dataWin: ruta de data.win. srcGameDir: carpeta con data_*, *.ogg del juego original.
// outDir: se crea outDir/vsdata y outDir/game. Devuelve false y rellena err si falla.
bool convertGame(const std::string& dataWin, const std::string& srcGameDir, const std::string& outDir,
                 const ConvertProgress& progress, std::string& err);

// SHA-256 de un archivo en hexadecimal ("" si no se puede leer), por trozos
std::string sha256File(const std::string& path, const std::function<void(uint64_t)>& leidos);
// Versiones de Steam admitidas: para admitir otra, anadir una fila en convert.cpp
struct VersionSteam { const char *version, *build; uint64_t tamDatos; const char* shaDatos; uint64_t tamExe; const char* shaExe; };
// Version de la copia que hay en gameDir: "1.2.4.6 (build 6049421)", solo el numero si no es de las admitidas, "" si no hay juego
std::string steamVersion(const std::string& gameDir);
// progreso de 0 a 1. Comprueba que en gameDir estan los originales de Steam y que son los de la version admitida
bool checkOriginals(const std::string& gameDir, const ConvertProgress& progress, std::string& err);
// Solo la parte de data.win -> game.vsd + audio (sin texturas), util para pruebas
bool convertVsd(const std::string& dataWin, const std::string& vsdataDir, const ConvertProgress& progress, float f0, float f1, std::string& err);

// PNG (en memoria) -> .vdx DXT1/DXT5 con RLE. pot: ajustar a potencia de dos (imagenes dinamicas).
bool pngToVdx(const unsigned char* png, size_t pngLen, const std::string& outPath, bool pot, std::string& err);

// VDX4 (bloques DXT + LZ4). hdr: cabecera de 8 palabras (se rellenan magia y tamanos).
bool writeVdx4(const std::string& outPath, uint32_t hdr[8], const std::vector<uint8_t>& blocks, std::string& err);
// Datos convertidos con versiones anteriores (VDX2/VDX3): se recomprimen a VDX4 una vez (marca vsdata/vdx4.ok).
bool vdx4Ready(const std::string& vsdataDir);
bool upgradeVdx(const std::string& vsdataDir, const std::string& gameDir, const ConvertProgress& progress, std::string& err);

} // namespace vs
