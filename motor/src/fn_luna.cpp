// Luna Nights: capas y mapas de tiles de GameMaker Studio 2 (vsdata/capas.bin) y funciones que solo usa este juego.
#include "runtime.h"
#include "gfx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
namespace vs {
extern uint64_t gGeomEpoch;
static inline uint32_t col(const Value& v) { return (uint32_t)v.num() & 0xFFFFFF; }
struct TSet { int32_t tw, th, bx, by, cols; };
struct Capa { std::string name; int id = 0, type = 0, depth = 0; float x = 0, y = 0; bool vis = true; int ts = -1, w = 0, h = 0, bg = -1; float mx = 0, my = 0; std::vector<uint32_t> d; };
static std::vector<TSet> gTs; static std::vector<Capa> gCapas;
// capas.bin: "CAP1", tilesets (5 enteros), salas, posicion de cada sala; sala: capas {nombre, id, tipo, prof, x, y, visible, tileset, w, h, fondo, casillas}
void lunaCapas(const std::string& dir, int sala) {
    gCapas.clear(); FILE* f = std::fopen((dir + "/capas.bin").c_str(), "rb"); if (!f) return;
    auto u = [&] { uint32_t v = 0; if (std::fread(&v, 4, 1, f) != 1) v = 0; return v; };
    auto fl = [&] { uint32_t v = u(); float r; std::memcpy(&r, &v, 4); return r; };
    if (u() != 0x31504143u) { std::fclose(f); return; }
    gTs.resize(u()); if (!gTs.empty() && std::fread(gTs.data(), sizeof(TSet), gTs.size(), f) != gTs.size()) gTs.clear();
    uint32_t n = u(); if (sala < 0 || (uint32_t)sala >= n) { std::fclose(f); return; }
    std::fseek(f, 4 * sala, SEEK_CUR); uint32_t pos = u(); std::fseek(f, (long)pos, SEEK_SET);
    for (uint32_t k = u(); k > 0; k--) {
        Capa c; uint32_t l = u(); c.name.resize(l); if (l && std::fread(&c.name[0], 1, l, f) != l) break;
        c.id = (int)u(); c.type = (int)u(); c.depth = (int)u(); c.x = fl(); c.y = fl(); c.vis = u() != 0; c.ts = (int)u(); c.w = (int)u(); c.h = (int)u(); c.bg = (int)u();
        c.d.resize((size_t)c.w * c.h); if (!c.d.empty() && std::fread(c.d.data(), 4, c.d.size(), f) != c.d.size()) break;
        gCapas.push_back(std::move(c));
    }
    std::fclose(f); logf("[capas] sala %d: %d capas\n", sala, (int)gCapas.size());
}
int lunaCapasN() { return (int)gCapas.size(); }
bool lunaCapaTiles(int k, double& dep) { if (gCapas[k].type != 4) return false; dep = gCapas[k].depth; return true; }
void lunaCapaDibuja(Game& g, int k, bool cull, double cl, double ct, double cr, double cb) {
    Capa& c = gCapas[k]; if (!c.vis || c.ts < 0 || c.ts >= (int)gTs.size() || c.ts >= (int)g.backgrounds.size()) return;
    const TSet& t = gTs[c.ts]; const SFrame& f = g.backgrounds[c.ts].f; double ox = c.x + c.mx, oy = c.y + c.my; int x0 = 0, y0 = 0, x1 = c.w - 1, y1 = c.h - 1; int co = std::max(1, t.cols);
    if (cull) { x0 = std::max(x0, (int)std::floor((cl - ox) / t.tw)); x1 = std::min(x1, (int)std::floor((cr - ox) / t.tw)); y0 = std::max(y0, (int)std::floor((ct - oy) / t.th)); y1 = std::min(y1, (int)std::floor((cb - oy) / t.th)); }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        uint32_t v = c.d[(size_t)y * c.w + x], n = v & 0x7FFFF; if (!n) continue; bool mx = v & 0x10000000u, my = v & 0x20000000u;
        g.drawFramePart(f, n % co * (t.tw + 2 * t.bx) + t.bx, n / co * (t.th + 2 * t.by) + t.by, t.tw, t.th, ox + (x + mx) * t.tw, oy + (y + my) * t.th, mx ? -1 : 1, my ? -1 : 1, 0xFFFFFF, 1);
    }
}
static const int kEl = 500000;   // elemento (mapa o fondo) de la capa N: N + kEl
static Capa* capa(const Value& v) {
    if (v.isStr()) { std::string s = v.toString(); for (auto& c : gCapas) if (c.name == s) return &c; return nullptr; }
    int id = v.ival(); if (id >= kEl) id -= kEl; for (auto& c : gCapas) if (c.id == id) return &c; return nullptr;
}
bool lunaCapaProf(const Value& v, double& dep) { Capa* c = capa(v); if (!c) return false; dep = c->depth; return true; }
VS_FN(layer_get_id) { Capa* q = capa(a[0]); return Value(q ? (double)q->id : -1.0); }
VS_FN(layer_tilemap_get_id) { Capa* q = capa(a[0]); return Value(q && q->type == 4 ? (double)(q->id + kEl) : -1.0); }
VS_FN(layer_background_get_id) { Capa* q = capa(a[0]); return Value(q && q->type == 1 ? (double)(q->id + kEl) : -1.0); }
VS_FN(layer_set_visible) { if (Capa* q = capa(a[0])) { q->vis = a[1].truthy(); if (q->bg >= 0 && q->bg < 8) g.bgs[q->bg].visible = q->vis; } return Value(); }
VS_FN(layer_x) { if (Capa* q = capa(a[0])) { q->x = (float)a[1].num(); if (q->bg >= 0 && q->bg < 8) g.bgs[q->bg].x = q->x; } return Value(); }
VS_FN(layer_y) { if (Capa* q = capa(a[0])) { q->y = (float)a[1].num(); if (q->bg >= 0 && q->bg < 8) g.bgs[q->bg].y = q->y; } return Value(); }
VS_FN(layer_depth) { if (Capa* q = capa(a[0])) q->depth = a[1].ival(); return Value(); }
VS_FN(layer_background_change) { if (Capa* q = capa(a[0])) if (q->bg >= 0 && q->bg < 8) g.bgs[q->bg].index = (int)gTs.size() + a[1].ival(); return Value(); }
VS_FN(tilemap_tileset) { if (Capa* q = capa(a[0])) q->ts = a[1].ival(); return Value(); }
VS_FN(tilemap_x) { if (Capa* q = capa(a[0])) q->mx = (float)a[1].num(); return Value(); }
VS_FN(tilemap_y) { if (Capa* q = capa(a[0])) q->my = (float)a[1].num(); return Value(); }
VS_FN(tilemap_get_x) { Capa* q = capa(a[0]); return Value(q ? (double)q->mx : 0.0); }
VS_FN(tilemap_get_y) { Capa* q = capa(a[0]); return Value(q ? (double)q->my : 0.0); }
static uint32_t* casilla(const Value& el, double x, double y) {
    Capa* q = capa(el); if (!q || q->type != 4 || q->ts < 0 || q->ts >= (int)gTs.size()) return nullptr;
    int cx = (int)std::floor((x - q->x - q->mx) / gTs[q->ts].tw), cy = (int)std::floor((y - q->y - q->my) / gTs[q->ts].th);
    return cx < 0 || cy < 0 || cx >= q->w || cy >= q->h ? nullptr : &q->d[(size_t)cy * q->w + cx];
}
#ifndef __vita__
int gCasillaPrueba = -1;   // VS_SUELO=3: forma de casilla fingida
#endif
double lunaCasillaEn(const Value& el, double x, double y) {
#ifndef __vita__
    if (gCasillaPrueba >= 0) return gCasillaPrueba;
#endif
    uint32_t* p = casilla(el, x, y); return p ? (double)*p : -1.0; }
VS_FN(tilemap_get_at_pixel) { uint32_t* p = casilla(a[0], a[1].num(), a[2].num()); return Value(p ? (double)*p : -1.0); }
VS_FN(tilemap_set_at_pixel) { uint32_t* p = casilla(a[0], a[2].num(), a[3].num()); if (p) *p = (uint32_t)a[1].i64(); return Value(p ? 1.0 : 0.0); }

VS_FN(collision_point) {
    double px = a[0].num(), py = a[1].num(); bool nome = a[4].truthy(), prec = a[3].truthy(); int id = -4;
    g.eachTarget(a[2].num(), c, [&](Instance* i) { if (nome && i == c.self) return false;
        if (prec ? g.pointInInstance(i, px, py) : g.rectInInstance(i, px, py, px, py, false)) { id = i->id; return true; } return false; });
    return Value((double)id);
}
VS_FN(frac) { double x = a[0].num(); return Value(x - std::trunc(x)); }
VS_FN(arctan2) { return Value(std::atan2(a[0].num(), a[1].num())); }
VS_FN(string_replace_all) { std::string s = a[0].toString(), b = a[1].toString(), r = a[2].toString(); if (b.empty()) return Value::str(s); for (size_t p = 0; (p = s.find(b, p)) != std::string::npos; p += r.size()) s.replace(p, b.size(), r); return Value::str(s); }
VS_FN(ds_list_empty) { int i = a[0].ival(); return Value(i >= 0 && i < (int)g.dsLists.size() && g.dsLists[i] ? (g.dsLists[i]->empty() ? 1.0 : 0.0) : 1.0); }
VS_FN(ds_list_insert) { int i = a[0].ival(), k = a[1].ival(); if (i >= 0 && i < (int)g.dsLists.size() && g.dsLists[i]) { auto& l = *g.dsLists[i]; if (k >= 0 && k <= (int)l.size()) l.insert(l.begin() + k, a[2]); } return Value(); }
VS_FN(gpu_set_blendmode_ext) { gfx::setBlendExt(a[0].ival(), a[1].ival()); return Value(); }
VS_FN(game_set_speed) { double v = a[0].num(); g.roomSpeed = std::max(1, a[1].ival() == 1 ? (int)(1000000 / std::max(1.0, v)) : (int)v); return Value(); }
VS_FN(draw_line_width) { gfx::line((float)a[0].num(), (float)a[1].num(), (float)a[2].num(), (float)a[3].num(), g.drawColour, g.drawColour, (float)g.drawAlpha, (float)a[4].num()); return Value(); }
VS_FN(draw_sprite_pos) {   // sprite, imagen, 4 esquinas, alfa
    int s = a[0].ival(); if (s < 0 || s >= (int)g.sprites.size() || g.sprites[s].frames.empty()) return Value();
    int n2 = (int)g.sprites[s].frames.size(); const SFrame& f = g.sprites[s].frames[((int)std::floor(a[1].num()) % n2 + n2) % n2];
    float xy[8], uv[8] = {(float)f.sx, (float)f.sy, (float)(f.sx + f.sw), (float)f.sy, (float)(f.sx + f.sw), (float)(f.sy + f.sh), (float)f.sx, (float)(f.sy + f.sh)};
    for (int k = 0; k < 8; k++) xy[k] = (float)a[2 + k].num();
    uint32_t cc[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF}; gfx::quad(f.tex, xy, uv, cc, (float)a[10].num()); return Value();
}
static void fecha(double v, std::tm& t) { std::time_t s = std::time(nullptr); (void)v; t = *std::localtime(&s); }
VS_FN(date_get_year) { std::tm t; fecha(0, t); return Value(t.tm_year + 1900.0); }
VS_FN(date_get_month) { std::tm t; fecha(0, t); return Value(t.tm_mon + 1.0); }
VS_FN(date_get_day) { std::tm t; fecha(0, t); return Value((double)t.tm_mday); }
static const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
VS_FN(base64_encode) { std::string s = a[0].toString(), r; for (size_t i = 0; i < s.size(); i += 3) { uint32_t v = (uint8_t)s[i] << 16; if (i + 1 < s.size()) v |= (uint8_t)s[i + 1] << 8; if (i + 2 < s.size()) v |= (uint8_t)s[i + 2]; r += kB64[v >> 18]; r += kB64[v >> 12 & 63]; r += i + 1 < s.size() ? kB64[v >> 6 & 63] : '='; r += i + 2 < s.size() ? kB64[v & 63] : '='; } return Value::str(r); }
VS_FN(base64_decode) { std::string s = a[0].toString(), r; uint32_t v = 0; int b = 0; for (char ch : s) { const char* p = ch ? std::strchr(kB64, ch) : nullptr; if (!p) continue; v = v << 6 | (uint32_t)(p - kB64); b += 6; if (b >= 8) { b -= 8; r += (char)(v >> b & 255); } } return Value::str(r); }
#define NADA(f) VS_FN(f) { return Value(0.0); }
// pendiente de verdad: draw_surface_general (ini_section_exists y file_text_* estan en fn_core/fn_momo)
VS_FN(gpu_set_fog) { gfx::setSilueta(n > 1 && a[0].num() > 0.5, n > 1 ? (uint32_t)a[1].num() : 0); return Value(); }   // (activar, color, inicio, fin): el juego solo lo usa para siluetas
NADA(draw_surface_general)
NADA(window_get_x) NADA(window_get_y) NADA(window_set_position) NADA(switch_controller_vibrate_hd) NADA(switch_controller_is_at_rest) NADA(switch_accounts_select_account) NADA(steam_clear_achievement)
VS_FN(gamepad_button_count) { return Value(16.0); }
} // namespace vs
