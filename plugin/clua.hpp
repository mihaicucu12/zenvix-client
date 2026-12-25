// Lua in joc: leaga client.lua de joc printr-o "platforma" (pluginul sau programul de proba)
#pragma once
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "luaser.hpp"
struct DCmd { char t; float a[12]; uint32_t c, c2; int i, j; bool b1, b2; std::string s; std::vector<float> v; };
struct GState { bool ok = false, menu = false, veh = false, air = false, water = false; float x = 0, y = 0, z = 0, rz = 0, hp = 100, ar = 0, ox = 1000, vx = 0, vy = 0, vz = 0, vrx = 0, vry = 0, vrz = 0, vhp = 1000, sx = 0, sy = 0, sz = 0; int wp = 0, slot = 0, clip = 0, ammo = 0; };
struct Plat {
  virtual ~Plat() {}
  virtual double now() = 0; virtual void log(const std::string&, int) = 0; virtual void screen(int& w, int& h) = 0;
  virtual bool readRes(const std::string&, std::string&) = 0; virtual bool readPriv(const std::string&, std::string&) = 0; virtual bool writePriv(const std::string&, const std::string&) = 0; virtual bool delPriv(const std::string&) = 0;
  virtual void send(const std::string&) = 0; virtual void js(const std::string& bid, const std::string& code) = 0; virtual void browser(const std::string& bid, const std::string& op, const std::vector<std::string>& a) = 0;
  virtual void modal(bool on, bool input) = 0; virtual void cursor(int& x, int& y) = 0; virtual bool key(const std::string&) = 0;
  virtual GState state() = 0; virtual bool w2s(float, float, float, float*) = 0; virtual void s2w(float, float, float, float*) = 0; virtual void cam(float*) = 0; virtual void setcam(const float*) = 0; virtual void camback() = 0;
  virtual bool los(const float*, bool, bool, bool, bool, float*) = 0; virtual float ground(float, float, float) = 0; virtual void setpos(float, float, float) {} virtual void setrot(float) {} virtual void setvel(float, float, float) {}
  virtual void marker(int id, int type, float x, float y, float z, float s, int r, int g, int b, int a) {} virtual void sound(int) {} virtual std::string setget() { return ""; } virtual int setput(const std::string&, const std::string&) { return 0; } virtual void setsave() {} virtual void post(const float*) {} virtual void quit() {} virtual std::string keys(const std::string&) { return ""; } virtual bool bind(const std::string&, const std::string&) { return false; } virtual void palette(int, int) {} virtual void handling(int, lua_State*, int) {} virtual void spawned() {}
  virtual int objnew(int, float, float, float, float) { return 0; } virtual void objpos(int, float, float, float, float) {} virtual void objdel(int) {} virtual void preview(int, const int*) {}
  virtual int font(const std::string&, float, bool, bool) = 0; virtual void textsize(const std::string&, float, int, float&, float&) = 0; virtual void imgsize(const std::string&, int& w, int& h) = 0; virtual int rtnew(int, int, bool) { return 0; } virtual void rtdel(int) {} virtual void hud(bool radar, bool rest, bool name) {}
};
struct CLua {
  lua_State* L = nullptr; Plat* P = nullptr; std::vector<DCmd> draw; bool dead = false; static CLua*& me() { static CLua* m; return m; }
  static float N(lua_State* L, int i) { return (float)luaL_checknumber(L, i); } static std::string S(lua_State* L, int i) { size_t n; const char* s = luaL_checklstring(L, i, &n); return std::string(s, n); } static uint32_t C(lua_State* L, int i) { double d = luaL_checknumber(L, i); return d < 0 ? (uint32_t)(int64_t)d : (uint32_t)d; }
  static void reg(lua_State* L, const char* n, lua_CFunction f) { lua_pushcfunction(L, f); lua_setfield(L, -2, n); }
  static DCmd& cmd(char t) { me()->draw.push_back({ t }); return me()->draw.back(); }
  static int trace(lua_State* L) { std::string m = lua_tostring(L, 1) ? lua_tostring(L, 1) : "?"; lua_Debug d; for (int i = 1; i < 7 && lua_getstack(L, i, &d); ++i) { lua_getinfo(L, "Sl", &d); if (d.currentline > 0) m += std::string(" < ") + d.short_src + ":" + std::to_string(d.currentline); } lua_pushstring(L, m.c_str()); return 1; }
  bool pcall(int na, int nr) { int at = lua_gettop(L) - na; lua_pushcfunction(L, trace); lua_insert(L, at); if (lua_pcall(L, na, nr, at)) { P->log(std::string("[Lua] ") + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "?"), 1); lua_settop(L, at - 1); return false; } lua_remove(L, at); return true; }
  bool fn(const char* n) { if (!L || dead) return false; lua_getglobal(L, n); if (lua_isfunction(L, -1)) return true; lua_pop(L, 1); return false; }
  void net(const std::string& l) { if (fn("_net")) { lua_pushlstring(L, l.data(), l.size()); pcall(1, 0); } }
  void page(const std::string& b, const std::string& j) { if (fn("_page")) { lua_pushlstring(L, b.data(), b.size()); lua_pushlstring(L, j.data(), j.size()); pcall(2, 0); } }
  bool key(const char* k, bool down, bool rep) { if (!fn("_key")) return false; lua_pushstring(L, k); lua_pushboolean(L, down); lua_pushboolean(L, rep); if (!pcall(3, 1)) return false; bool r = lua_toboolean(L, -1); lua_pop(L, 1); return r; }
  void click(const char* b, bool down, int x, int y) { if (fn("_click")) { lua_pushstring(L, b); lua_pushboolean(L, down); lua_pushnumber(L, x); lua_pushnumber(L, y); pcall(4, 0); } }
  void move(int x, int y) { if (fn("_move")) { lua_pushnumber(L, x); lua_pushnumber(L, y); pcall(2, 0); } }
  void frame(double now, double dt) { draw.clear(); if (fn("_frame")) { lua_pushnumber(L, now); lua_pushnumber(L, dt); pcall(2, 0); } }
  bool start(Plat* p) {
    me() = this; P = p; L = luaL_newstate(nullptr); luaL_openlibs(L); lua_newtable(L);
#define PP CLua::me()->P
    reg(L, "now", [](lua_State* L) -> int { lua_pushnumber(L, PP->now()); return 1; });
    reg(L, "log", [](lua_State* L) -> int { PP->log(S(L, 1), (int)luaL_optnumber(L, 2, 3)); return 0; });
    reg(L, "screen", [](lua_State* L) -> int { int w, h; PP->screen(w, h); lua_pushnumber(L, w); lua_pushnumber(L, h); return 2; });
    reg(L, "res", [](lua_State* L) -> int { std::string o; if (!PP->readRes(S(L, 1), o)) return 0; lua_pushlstring(L, o.data(), o.size()); return 1; });
    reg(L, "has", [](lua_State* L) -> int { std::string o; lua_pushboolean(L, PP->readRes(S(L, 1), o)); return 1; });
    reg(L, "pread", [](lua_State* L) -> int { std::string o; if (!PP->readPriv(S(L, 1), o)) return 0; lua_pushlstring(L, o.data(), o.size()); return 1; });
    reg(L, "phas", [](lua_State* L) -> int { std::string o; lua_pushboolean(L, PP->readPriv(S(L, 1), o)); return 1; });
    reg(L, "pwrite", [](lua_State* L) -> int { lua_pushboolean(L, PP->writePriv(S(L, 1), S(L, 2))); return 1; });
    reg(L, "pdel", [](lua_State* L) -> int { lua_pushboolean(L, PP->delPriv(S(L, 1))); return 1; });
    reg(L, "send", [](lua_State* L) -> int { PP->send(S(L, 1)); return 0; });
    reg(L, "js", [](lua_State* L) -> int { PP->js(S(L, 1), S(L, 2)); return 0; });
    reg(L, "b", [](lua_State* L) -> int { std::vector<std::string> a; for (int i = 3; i <= lua_gettop(L); i++) a.push_back(S(L, i)); PP->browser(S(L, 1), S(L, 2), a); return 0; });
    reg(L, "modal", [](lua_State* L) -> int { PP->modal(lua_toboolean(L, 1), lua_toboolean(L, 2)); return 0; });
    reg(L, "cursor", [](lua_State* L) -> int { int x, y; PP->cursor(x, y); lua_pushnumber(L, x); lua_pushnumber(L, y); return 2; });
    reg(L, "key", [](lua_State* L) -> int { lua_pushboolean(L, PP->key(S(L, 1))); return 1; });
    reg(L, "state", [](lua_State* L) -> int { GState g = PP->state(); lua_settop(L, 1);
#define Q(k, v) lua_pushnumber(L, v); lua_setfield(L, 1, k);
#define B(k, v) lua_pushboolean(L, v); lua_setfield(L, 1, k);
      B("menu", g.menu) B("veh", g.veh) B("air", g.air) B("water", g.water) if (g.ok) { Q("x", g.x) Q("y", g.y) Q("z", g.z) Q("rz", g.rz) Q("hp", g.hp) Q("ar", g.ar) Q("ox", g.ox) Q("vx", g.vx) Q("vy", g.vy) Q("vz", g.vz) Q("vrx", g.vrx) Q("vry", g.vry) Q("vrz", g.vrz) Q("vhp", g.vhp) Q("sx", g.sx) Q("sy", g.sy) Q("sz", g.sz) Q("wp", g.wp) Q("slot", g.slot) Q("clip", g.clip) Q("ammo", g.ammo) } return 0; });
    reg(L, "w2s", [](lua_State* L) -> int { float o[3]; if (!PP->w2s(N(L, 1), N(L, 2), N(L, 3), o)) return 0; for (int i = 0; i < 3; i++) lua_pushnumber(L, o[i]); return 3; });
    reg(L, "s2w", [](lua_State* L) -> int { float o[3]; PP->s2w(N(L, 1), N(L, 2), N(L, 3), o); for (int i = 0; i < 3; i++) lua_pushnumber(L, o[i]); return 3; });
    reg(L, "cam", [](lua_State* L) -> int { float o[6]; PP->cam(o); for (int i = 0; i < 6; i++) lua_pushnumber(L, o[i]); return 6; });
    reg(L, "setcam", [](lua_State* L) -> int { float o[6]; for (int i = 0; i < 6; i++) o[i] = N(L, i + 1); PP->setcam(o); return 0; });
    reg(L, "camback", [](lua_State* L) -> int { PP->camback(); return 0; });
    reg(L, "los", [](lua_State* L) -> int { float a[6], o[6] = { 0, 0, 0, 0, 0, 1 }; for (int i = 0; i < 6; i++) a[i] = N(L, i + 1); if (!PP->los(a, lua_toboolean(L, 7), lua_toboolean(L, 8), lua_toboolean(L, 9), lua_toboolean(L, 10), o)) return 0; lua_pushboolean(L, 1); for (int i = 0; i < 6; i++) lua_pushnumber(L, o[i]); return 7; });
    reg(L, "ground", [](lua_State* L) -> int { lua_pushnumber(L, PP->ground(N(L, 1), N(L, 2), N(L, 3))); return 1; });
    reg(L, "setpos", [](lua_State* L) -> int { PP->setpos(N(L, 1), N(L, 2), N(L, 3)); return 0; });
    reg(L, "setrot", [](lua_State* L) -> int { PP->setrot(N(L, 1)); return 0; });
    reg(L, "setvel", [](lua_State* L) -> int { PP->setvel(N(L, 1), N(L, 2), N(L, 3)); return 0; });
    reg(L, "marker", [](lua_State* L) -> int { int k[4]; for (int i = 0; i < 4; i++) k[i] = (int)luaL_optnumber(L, 7 + i, 255); PP->marker((int)N(L, 1), (int)N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), k[0], k[1], k[2], k[3]); return 0; });
    reg(L, "setget", [](lua_State* L) -> int { lua_pushstring(L, PP->setget().c_str()); return 1; });
    reg(L, "setput", [](lua_State* L) -> int { const char* a = lua_tostring(L, 1); const char* b = lua_tostring(L, 2); lua_pushnumber(L, a && b ? PP->setput(a, b) : 0); return 1; });
    reg(L, "setsave", [](lua_State* L) -> int { PP->setsave(); return 0; });
    reg(L, "post", [](lua_State* L) -> int { float a[9]; for (int i = 0; i < 9; i++) a[i] = (float)lua_tonumber(L, i + 1); PP->post(lua_gettop(L) >= 9 ? a : 0); return 0; });
    reg(L, "keys", [](lua_State* L) -> int { const char* a = lua_tostring(L, 1); lua_pushstring(L, a ? PP->keys(a).c_str() : ""); return 1; });
    reg(L, "bind", [](lua_State* L) -> int { const char* a = lua_tostring(L, 1); const char* b = lua_tostring(L, 2); lua_pushboolean(L, a && b && PP->bind(a, b)); return 1; });
    reg(L, "quit", [](lua_State* L) -> int { PP->quit(); return 0; });
    reg(L, "sound", [](lua_State* L) -> int { PP->sound((int)N(L, 1)); return 0; });
    reg(L, "palette", [](lua_State* L) -> int { PP->palette((int)N(L, 1), (int)N(L, 2)); return 0; });
    reg(L, "handling", [](lua_State* L) -> int { PP->handling((int)N(L, 1), L, 2); return 0; });
    reg(L, "spawned", [](lua_State* L) -> int { PP->spawned(); return 0; });
    reg(L, "objnew", [](lua_State* L) -> int { lua_pushnumber(L, PP->objnew((int)N(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5))); return 1; });
    reg(L, "objpos", [](lua_State* L) -> int { PP->objpos((int)N(L, 1), N(L, 2), N(L, 3), N(L, 4), (float)luaL_optnumber(L, 5, 0)); return 0; });
    reg(L, "objdel", [](lua_State* L) -> int { PP->objdel((int)N(L, 1)); return 0; });
    reg(L, "preview", [](lua_State* L) -> int { int c[6]; for (int i = 0; i < 6; i++) c[i] = (int)N(L, i + 2); PP->preview((int)N(L, 1), c); return 0; });
    reg(L, "font", [](lua_State* L) -> int { int f = PP->font(S(L, 1), N(L, 2), lua_toboolean(L, 3), lua_toboolean(L, 4)); if (!f) return 0; lua_pushnumber(L, f); return 1; });
    reg(L, "textsize", [](lua_State* L) -> int { float w, h; PP->textsize(S(L, 1), N(L, 2), (int)N(L, 3), w, h); lua_pushnumber(L, w); lua_pushnumber(L, h); return 2; });
    reg(L, "imgsize", [](lua_State* L) -> int { int w = 0, h = 0; PP->imgsize(S(L, 1), w, h); lua_pushnumber(L, w); lua_pushnumber(L, h); return 2; });
    reg(L, "rtnew", [](lua_State* L) -> int { int i = PP->rtnew((int)N(L, 1), (int)N(L, 2), lua_toboolean(L, 3)); if (!i) return 0; lua_pushnumber(L, i); return 1; });
    reg(L, "hud", [](lua_State* L) -> int { PP->hud(lua_toboolean(L, 1), lua_toboolean(L, 2), lua_toboolean(L, 3)); return 0; });
    reg(L, "rtdel", [](lua_State* L) -> int { PP->rtdel((int)N(L, 1)); return 0; });
    reg(L, "rtset", [](lua_State* L) -> int { auto& d = cmd('t'); d.i = (int)N(L, 1); d.b1 = lua_toboolean(L, 2); return 0; });
    reg(L, "rect", [](lua_State* L) -> int { auto& d = cmd('r'); for (int i = 0; i < 4; i++) d.a[i] = N(L, i + 1); d.c = C(L, 5); return 0; });
    reg(L, "line", [](lua_State* L) -> int { auto& d = cmd('l'); for (int i = 0; i < 4; i++) d.a[i] = N(L, i + 1); d.c = C(L, 5); d.a[4] = N(L, 6); return 0; });
    reg(L, "circle", [](lua_State* L) -> int { auto& d = cmd('o'); for (int i = 0; i < 5; i++) d.a[i] = N(L, i + 1); d.c = C(L, 6); d.c2 = C(L, 7); d.i = (int)N(L, 8); return 0; });
    reg(L, "prim", [](lua_State* L) -> int { auto& d = cmd('p'); d.i = (int)N(L, 1); int n = (int)lua_objlen(L, 2); for (int i = 1; i <= n; i++) { lua_rawgeti(L, 2, i); double v = lua_tonumber(L, -1); lua_pop(L, 1); if (i % 3 == 0) { uint32_t c = v < 0 ? (uint32_t)(int64_t)v : (uint32_t)v; float f; memcpy(&f, &c, 4); d.v.push_back(f); } else d.v.push_back((float)v); } return 0; });
    reg(L, "img", [](lua_State* L) -> int { auto& d = cmd('i'); d.s = S(L, 1); for (int i = 0; i < 7; i++) d.a[i] = N(L, i + 2); d.c = C(L, 9); d.b1 = lua_isnumber(L, 10); if (d.b1) for (int i = 0; i < 4; i++) d.a[7 + i] = N(L, 10 + i); return 0; });
    reg(L, "text", [](lua_State* L) -> int { auto& d = cmd('x'); d.s = S(L, 1); for (int i = 0; i < 4; i++) d.a[i] = N(L, i + 2); d.c = C(L, 6); d.a[4] = N(L, 7); d.i = (int)N(L, 8); d.a[5] = N(L, 9); d.a[6] = N(L, 10); d.b1 = lua_toboolean(L, 11); d.b2 = lua_toboolean(L, 12); return 0; });
    reg(L, "md5", [](lua_State* L) -> int { lua_pushstring(L, "0"); return 1; });
    reg(L, "sha256", [](lua_State* L) -> int { lua_pushstring(L, "0"); return 1; });
#undef Q
#undef B
    lua_pushcfunction(L, LuaSer::lser); lua_setfield(L, -2, "ser"); lua_pushcfunction(L, LuaSer::lunser); lua_setfield(L, -2, "unser"); lua_pushcfunction(L, LuaSer::ltables); lua_setfield(L, -2, "tables");
    lua_setglobal(L, "Z"); std::string src; if (!P->readRes("client.lua", src) || luaL_loadbuffer(L, src.data(), src.size(), "@client.lua")) { P->log("nu pot porni client.lua", 1); dead = true; return false; }
    if (!pcall(0, 0)) dead = true; return !dead;
  }
};
