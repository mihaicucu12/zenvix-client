// functiile din GTA SA 1.0 US pe care le foloseste pluginul (adresele sunt cele cunoscute din comunitate)
#pragma once
#include <cmath>
#include <map>
#include <string>
#include "clua.hpp"
struct V3 { float x, y, z; };
namespace G {
#ifdef TEST
  static bool ok() { return false; } static GState state() { GState g; g.ok = true; static DWORD t0 = GetTickCount(); g.x = 1481; g.y = -1771; g.z = 18.8f; return g; } static bool w2s(float x, float y, float z, float* o) { float dx = x - 1481, dy = y + 1775, dz = z - 19.8f; if (dy < .5f) return false; o[0] = 640 + dx / dy * 700; o[1] = 360 - dz / dy * 700; o[2] = dy; return true; }
  static void s2w(float, float, float, float* o) { o[0] = o[1] = o[2] = 0; } static void cam(float* o) { o[0] = 1481; o[1] = -1775; o[2] = 19.8f; o[3] = 1481; o[4] = -1771; o[5] = 19; } static void setcam(const float*) {} static void camback() {} static bool los(const float*, bool, bool, bool, bool, float*) { return false; } static float ground(float, float, float z) { return z - 1; }
  static void setpos(float, float, float) {} static void setrot(float) {} static void setvel(float, float, float) {} static void marker(int, int, float, float, float, float, int, int, int, int) {} static void sound(int) {} static void palette(int, int) {} static void handling(int, lua_State*, int) {} static void preview(int, const int*) {}
#else
  static BYTE* ped() { return *(BYTE**)0xB6F5F0; }
  static bool ok() { return ped() != 0; }
  static BYTE* veh() { BYTE* p = ped(); if (!p || *(int*)(p + 0x530) != 50) return 0; return *(BYTE**)(p + 0x58C); }
  static float* mat(BYTE* e) { return e ? *(float**)(e + 0x14) : 0; }                       // right, up(fata), at, pos
  static V3 pos(BYTE* e) { float* m = mat(e); if (m) return { m[12], m[13], m[14] }; float* s = (float*)(e + 4); return { s[0], s[1], s[2] }; }
  static float D(float r) { r = r * 57.2957795f; return r < 0 ? r + 360 : r; }
  static GState state() { GState g; g.menu = *(BYTE*)0xBA67A4 != 0; BYTE* p = ped(); if (!p) return g; g.ok = true; V3 a = pos(p); g.x = a.x; g.y = a.y; g.z = a.z; float* m = mat(p); g.rz = m ? D(atan2f(-m[4], m[5])) : 0;
    g.hp = *(float*)(p + 0x540); g.ar = *(float*)(p + 0x548); static float best; float o = *(float*)0xB7CDE0; if (o > best && o < 10000) best = o; g.ox = best > 1 ? o / best * 1000 : 1000; g.water = g.ox < 985; g.air = !(*(DWORD*)(p + 0x46C) & 1);
    BYTE s = *(BYTE*)(p + 0x718); if (s < 13) { BYTE* w = p + 0x5A0 + s * 0x1C; g.wp = *(int*)w; if (g.wp < 0 || g.wp > 46) g.wp = 0; g.slot = s; g.clip = *(int*)(w + 8); g.ammo = *(int*)(w + 12) - g.clip; if (g.ammo < 0) g.ammo = 0; }
    BYTE* v = veh(); BYTE* b = v ? v : p; float* q = (float*)(b + 0x44); g.sx = q[0]; g.sy = q[1]; g.sz = q[2];
    if (v) { g.veh = true; V3 c = pos(v); g.x = g.vx = c.x; g.y = g.vy = c.y; g.z = g.vz = c.z; g.vhp = *(float*)(v + 0x4C0); float* n = mat(v); if (n) { g.vrx = D(asinf(n[6] > 1 ? 1 : n[6] < -1 ? -1 : n[6])); g.vry = D(atan2f(-n[2], n[10])); g.vrz = D(atan2f(-n[4], n[5])); g.rz = g.vrz; } }
    return g; }
  static bool w2s(float x, float y, float z, float* o) { V3 in = { x, y, z }, out = { 0, 0, 0 }; float w, h; bool r = ((bool(__cdecl*)(V3*, V3*, float*, float*, bool, bool))0x70CE30)(&in, &out, &w, &h, false, true); if (!r || out.z < .3f) return false; o[0] = out.x; o[1] = out.y; o[2] = out.z; return true; }
  static float* camM() { return *(float**)(0xB6F028 + 0x14); }
  static void cam(float* o) { float* m = camM(); if (!m) { memset(o, 0, 24); return; } for (int i = 0; i < 3; i++) { o[i] = m[12 + i]; o[3 + i] = m[12 + i] + m[4 + i]; } }
  static void s2w(float sx, float sy, float d, float* o) { float* m = camM(); o[0] = o[1] = o[2] = 0; if (!m) return; float c[3], a[3], b[3]; auto P = [&](float r, float u, float* q) { return w2s(m[12] + m[4] * 10 + m[0] * r + m[8] * u, m[13] + m[5] * 10 + m[1] * r + m[9] * u, m[14] + m[6] * 10 + m[2] * r + m[10] * u, q); }; if (!P(0, 0, c) || !P(1, 0, a) || !P(0, 1, b)) return; float kx = a[0] - c[0], ky = b[1] - c[1]; if (fabsf(kx) < 1e-3f || fabsf(ky) < 1e-3f) return; float r = (sx - c[0]) / kx / 10, u = (sy - c[1]) / ky / 10; for (int i = 0; i < 3; i++) o[i] = m[12 + i] + (m[4 + i] + m[i] * r + m[8 + i] * u) * d; }
  static void* CAMERA = (void*)0xB6F028;
  static void setcam(const float* c) { V3 p = { c[0], c[1], c[2] }, t = { c[3], c[4], c[5] }, up = { 0, 0, 0 }; ((void(__thiscall*)(void*, V3*, V3*))0x50BEC0)(CAMERA, &p, &up); ((void(__thiscall*)(void*, V3*, int, int))0x50C8B0)(CAMERA, &t, 2, 1); }
  static void camback() { ((void(__thiscall*)(void*))0x50BD40)(CAMERA); ((void(__thiscall*)(void*))0x50BAB0)(CAMERA); }
  static bool los(const float* a, bool bl, bool car, bool pd, bool ob, float* o) { V3 s = { a[0], a[1], a[2] }, e = { a[3], a[4], a[5] }; float col[32] = { 0 }; void* ent = 0; bool r = ((bool(__cdecl*)(V3*, V3*, void*, void**, bool, bool, bool, bool, bool, bool, bool, bool))0x56BA00)(&s, &e, col, &ent, bl, car, pd, ob, true, false, false, false); if (r) { o[0] = col[0]; o[1] = col[1]; o[2] = col[2]; o[3] = col[4]; o[4] = col[5]; o[5] = col[6]; } return r; }
  static float ground(float x, float y, float z) { bool f = false; return ((float(__cdecl*)(float, float, float, bool*, void*))0x5696C0)(x, y, z, &f, 0); }
  static void setpos(float x, float y, float z) { BYTE* v = veh(); BYTE* e = v ? v : ped(); if (!e) return; float* m = mat(e); if (m) { m[12] = x; m[13] = y; m[14] = z; } }
  static void setrot(float r) { BYTE* p = ped(); if (p && !veh()) { *(float*)(p + 0x558) = *(float*)(p + 0x55C) = r / 57.2957795f; } }
  static void setvel(float x, float y, float z) { BYTE* v = veh(); BYTE* e = v ? v : ped(); if (e) { float* q = (float*)(e + 0x44); q[0] = x; q[1] = y; q[2] = z; } }
  static void marker(int id, int type, float x, float y, float z, float s, int r, int g, int b, int a) { V3 p = { x, y, z }; typedef void*(__cdecl * F)(DWORD, DWORD, V3*, float, DWORD, DWORD, DWORD, DWORD, DWORD, float, DWORD, float, float, float, DWORD); ((F)0x725120)((DWORD)id * 7 + 0x5A000000, (DWORD)type, &p, s, r, g, b, a, 1024, type == 0 ? .3f : .0f, type == 0 ? 3 : 0, 0, 0, 0, type == 0 ? 0 : 1); }
  static void sound(int n) { ((void(__thiscall*)(void*, int, float, float))0x506EA0)((void*)0xB6BC90, n, 0, 1); }
  static void palette(int i, int k) { if (i < 128 || i > 255) return; DWORD base = *(DWORD*)0x4C8390; if (base < 0x400000) return; BYTE* c = (BYTE*)(base + i * 4); DWORD o; if (!VirtualProtect(c, 4, PAGE_READWRITE, &o)) return; c[0] = k >> 16; c[1] = k >> 8; c[2] = k; c[3] = 255; }
  static double num(lua_State* L, int t, const char* k, bool& has) { lua_getfield(L, t, k); has = lua_isnumber(L, -1) != 0; double d = lua_tonumber(L, -1); lua_pop(L, 1); return d; }
  static void handling(int model, lua_State* L, int t) { // cum merge masina la volanul careia esti
    BYTE* v = veh(); if (!v || *(WORD*)(v + 0x22) != model) return; BYTE* h = *(BYTE**)(v + 0x384); if (!h || IsBadWritePtr(h, 224)) return;
    static std::map<BYTE*, std::string> org; auto k = org.find(h); if (!lua_istable(L, t)) { if (k != org.end()) { memcpy(h, k->second.data(), 224); *(float*)(v + 0x90) = *(float*)(h + 4); *(float*)(v + 0x94) = *(float*)(h + 12); } return; } if (k == org.end()) org[h] = std::string((char*)h, 224); // valorile jocului, inainte sa schimb ceva
 struct Q { const char* k; int o; } q[] = { { "mass", 4 }, { "turnMass", 12 }, { "dragCoeff", 16 }, { "tractionMultiplier", 40 }, { "engineAcceleration", 124 }, { "engineInertia", 128 }, { "maxVelocity", 132 }, { "brakeDeceleration", 148 }, { "brakeBias", 152 }, { "steeringLock", 160 }, { "tractionLoss", 164 }, { "tractionBias", 168 }, { "suspensionForceLevel", 172 }, { "suspensionDamping", 176 }, { "suspensionHighSpeedDamping", 180 }, { "suspensionUpperLimit", 184 }, { "suspensionLowerLimit", 188 }, { "suspensionFrontRearBias", 192 }, { "suspensionAntiDiveMultiplier", 196 }, { "collisionDamageMultiplier", 200 } };
    bool all = true, has; for (auto& e : q) { num(L, t, e.k, has); all &= has; } if (!all) return; static BYTE keep[224]; memcpy(keep, h, 224);
    for (auto& e : q) *(float*)(h + e.o) = (float)num(L, t, e.k, has);
    lua_getfield(L, t, "centerOfMass"); if (lua_istable(L, -1)) for (int i = 0; i < 3; i++) { lua_rawgeti(L, -1, i + 1); if (lua_isnumber(L, -1)) *(float*)(h + 20 + i * 4) = (float)lua_tonumber(L, -1); lua_pop(L, 1); } lua_pop(L, 1);
    lua_getfield(L, t, "driveType"); if (lua_isstring(L, -1)) { char c = lua_tostring(L, -1)[0]; h[116] = c == 'f' ? 'F' : c == 'a' ? '4' : 'R'; } lua_pop(L, 1); double gears = num(L, t, "numberOfGears", has); if (has) h[118] = (BYTE)gears;
    DWORD f = 0x6F5080, m = 0xC2B9C8; __asm__ __volatile__("movl %%esp,%%esi\n pushl %0\n movl %1,%%ecx\n call *%2\n movl %%esi,%%esp" : : "D"(h), "b"(m), "a"(f) : "esi", "ecx", "edx", "memory", "cc");
    float ms = *(float*)(h + 124); if (!(ms > -1 && ms < 1)) memcpy(h, keep, 224); // ceva nu e cum trebuie: pun la loc
    else { *(float*)(v + 0x90) = *(float*)(h + 4); *(float*)(v + 0x94) = *(float*)(h + 12); } }
  static void preview(int, const int* c) { BYTE* v = veh(); (void)v; (void)c; }
#endif
}
