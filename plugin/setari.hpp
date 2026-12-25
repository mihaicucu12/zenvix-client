// setarile din meniul Esc: rezolutie, luminozitate, distanta, mouse, sunet, efecte de imagine. Se tin in fisierul nostru, nu in gta_sa.set.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "shaders.hpp"
namespace Set {
  static std::map<std::string, std::string> v; static std::string file; static bool dirty, hasWinter; static void (*live)();
  static void load(const std::string& f) { file = f; FILE* o = fopen(f.c_str(), "r"); if (!o) return; char b[256]; while (fgets(b, 256, o)) { char* e = strchr(b, '='); if (!e) continue; *e = 0; std::string s = e + 1; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back(); v[b] = s; } fclose(o); }
  static void save() { if (!dirty || file.empty()) return; dirty = false; std::string t = file + ".nou"; FILE* o = fopen(t.c_str(), "w"); if (!o) return; for (auto& i : v) fprintf(o, "%s=%s\n", i.first.c_str(), i.second.c_str()); fclose(o); MoveFileExA(t.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING); }
  static float num(const char* k, float d) { auto i = v.find(k); return i == v.end() ? d : (float)atof(i->second.c_str()); }
  static bool on(const char* k, bool d) { auto i = v.find(k); return i == v.end() ? d : i->second == "true" || i->second == "1"; }
  static float c01(float f) { return f != f ? 0 : f < 0 ? 0 : f > 1 ? 1 : f; }
  static std::vector<std::pair<int, int>> modes() { std::set<std::pair<int, int>> s; DEVMODEA m; for (int i = 0; ; i++) { memset(&m, 0, sizeof m); m.dmSize = sizeof m; if (!EnumDisplaySettingsA(0, i, &m)) break; if (m.dmBitsPerPel == 32 && m.dmPelsWidth >= 800 && m.dmPelsHeight >= 600) s.insert({ (int)m.dmPelsWidth, (int)m.dmPelsHeight }); } return { s.begin(), s.end() }; }
  static void size(int& w, int& h) { // ce rezolutie vreau: cea aleasa, altfel cea a ecranului; doar daca placa o are
    w = h = 0; auto l = modes(); auto has = [&](int a, int b) { return std::find(l.begin(), l.end(), std::make_pair(a, b)) != l.end(); };
    auto i = v.find("res"); if (i != v.end() && sscanf(i->second.c_str(), "%dx%d", &w, &h) == 2 && has(w, h)) return;
    DEVMODEA m; memset(&m, 0, sizeof m); m.dmSize = sizeof m; if (EnumDisplaySettingsA(0, ENUM_REGISTRY_SETTINGS, &m) && has(m.dmPelsWidth, m.dmPelsHeight)) { w = m.dmPelsWidth; h = m.dmPelsHeight; return; } w = 800; h = 600; }
  static std::string mode() { auto i = v.find("winmode"); return i != v.end() && (i->second == "window" || i->second == "borderless") ? i->second : "full"; }
  static std::string json(int bw, int bh) { char b[1000]; std::string r, l; for (auto& m : modes()) { sprintf(b, "%s\"%dx%d\"", l.empty() ? "" : ",", m.first, m.second); l += b; } int w, h; size(w, h); if (!v.count("res")) { w = bw; h = bh; }
    std::string look = v.count("look") ? v["look"] : ""; for (char& c : look) if (!isalnum((BYTE)c)) c = '_'; auto B = [](bool x) { return x ? "true" : "false"; };
    sprintf(b, "{\"samp\":true,\"brightness\":%.3f,\"drawdist\":%.3f,\"fx\":%d,\"res\":\"%dx%d\",\"mouse\":%.3f,\"invert\":%s,\"steer\":%s,\"flymouse\":%s,\"master\":%.3f,\"sfx\":%.3f,\"radio\":%.3f,\"look\":\"%s\",\"winmode\":\"%s\",\"sky\":\"%d\"%s,\"resList\":[", c01(num("brightness", .67f)), c01(num("drawdist", 1)), (int)num("fx", 2), w, h, c01(num("mouse", .5f)), B(on("invert", false)), B(on("steer", false)), B(on("flymouse", false)), c01(num("master", 1)), c01(num("sfx", .8f)), c01(num("radio", .5f)), look.c_str(), mode().c_str(), on("sky", true) ? 1 : 0, !hasWinter ? "" : on("winterhd", false) ? ",\"winter\":true" : ",\"winter\":false");
    return std::string(b) + l + "]}"; }
#ifndef TEST
  static void poke(DWORD a, const void* d, int n) { DWORD o; if (!VirtualProtect((void*)a, n, PAGE_EXECUTE_READWRITE, &o)) return; memcpy((void*)a, d, n); VirtualProtect((void*)a, n, o, &o); FlushInstructionCache(GetCurrentProcess(), (void*)a, n); }
  // Rezolutia se calculeaza cand jocul isi alege ecranul (pe firul lui), nu la incarcarea DLL-ului, unde Windows poate ramane blocat.
  static int rw = 800, rh = 600; static void (*picked)(); static void choose() { size(rw, rh); if (mode() == "window") { // fereastra trebuie sa incapa pe ecran, cu tot cu bara ei
      RECT a = { 0, 0, 1920, 1040 }; SystemParametersInfoA(SPI_GETWORKAREA, 0, &a, 0); int W = a.right - a.left - 6, H = a.bottom - a.top - 32, bw = 0, bh = 0; if (rw > W || rh > H) { for (auto& m : modes()) if (m.first <= W && m.second <= H && std::abs(m.first * 9 - m.second * 16) < 40 && m.first >= bw) { bw = m.first; bh = m.second; } if (!bw) for (auto& m : modes()) if (m.first <= W && m.second <= H && m.first * m.second >= bw * bh) { bw = m.first; bh = m.second; } if (bw) { rw = bw; rh = bh; } } } }
  static void calc() { choose(); if (picked) picked(); } static void (*fcalc)() = calc;
  __attribute__((naked)) static void pick() { __asm__ __volatile__("pushal\n pushfl\n movl %%esp,%%ebp\n andl $-16,%%esp\n call *%2\n movl %%ebp,%%esp\n popfl\n popal\n movl %0,%%ebp\n movl %1,%%ebx\n ret" : : "m"(rw), "m"(rh), "m"(fcalc)); }
  static bool early() { static const BYTE a[] = { 0xBD, 0x20, 0x03, 0, 0, 0xBB, 0x58, 0x02, 0, 0 }, j[] = { 0x0F, 0x84, 0xA9, 0, 0, 0 }; if (memcmp((void*)0x746362, a, 10) || memcmp((void*)0x7462B3, j, 6) || *(BYTE*)0x7462AB != 0x0F) return false;
    BYTE c[10] = { 0xE8, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90 }; *(int*)(c + 1) = (int)((DWORD)pick - (0x746362 + 5)); poke(0x746362, c, 10); BYTE n[] = { 0x90, 0xE9, 0xA9, 0, 0, 0 }, q[] = { 0x90, 0xE9, 0xB1, 0, 0, 0 }; poke(0x7462B3, n, 6); poke(0x7462AB, q, 6); return true; }
  static void apply(const std::string& k) { bool all = k.empty(); auto is = [&](const char* n) { return all ? v.count(n) != 0 : k == n; };
    if (is("brightness")) { int d = (int)(c01(num("brightness", .67f)) * 384); *(int*)0xBA6784 = d; ((void(__thiscall*)(void*, float, int))0x747200)((void*)0xC92134, d / 512.f, 1); }
    if (is("drawdist")) { float d = c01(num("drawdist", 1)) * .875f + .925f; *(float*)0x8CD800 = d; *(float*)0xBA6788 = d; }
    if (is("fx")) { int q = (int)num("fx", 2); *(BYTE*)0xA9AE54 = (BYTE)(q < 0 ? 0 : q > 3 ? 3 : q); }
    if (is("mouse")) *(float*)0xB6EC1C = .000312f + c01(num("mouse", .5f)) * (.0025f * 2 - .000312f * 2);
    if (is("invert")) *(BYTE*)0xBA6745 = on("invert", false) ? 0 : 1; if (is("steer")) *(BYTE*)0xC1CC02 = on("steer", false); if (is("flymouse")) *(BYTE*)0xC1CC03 = on("flymouse", false);
    float m = c01(num("master", 1)); if (is("sfx") || is("master")) { BYTE x = (BYTE)(c01(num("sfx", .8f)) * m * 64); *(BYTE*)0xBA6797 = x; ((void(__thiscall*)(void*, int))0x506E10)((void*)0xB6BC90, x); }
    if (is("radio") || is("master")) { BYTE x = (BYTE)(c01(num("radio", .5f)) * m * 64); *(BYTE*)0xBA6798 = x; ((void(__thiscall*)(void*, int))0x506DE0)((void*)0xB6BC90, x); } }
#else
  static bool early() { return true; } static void apply(const std::string&) {}
#endif
  // ---- tastele jocului
  static const std::map<std::string, int> ACT = { {"fire",0},{"next_weapon",2},{"previous_weapon",3},{"forwards",4},{"backwards",5},{"left",6},{"right",7},{"enter_exit",10},{"change_camera",11},{"jump",12},{"sprint",13},{"look_behind",14},{"crouch",15},{"walk",17},{"vehicle_fire",18},{"vehicle_secondary_fire",19},{"vehicle_left",20},{"vehicle_right",21},{"accelerate",24},{"brake_reverse",25},{"radio_next",26},{"radio_previous",27},{"horn",29},{"handbrake",31},{"vehicle_look_left",34},{"vehicle_look_right",35},{"vehicle_look_behind",36},{"aim_weapon",45} };
  static const std::vector<std::pair<std::string, int>> KEY = { {"mouse1",1},{"mouse2",3},{"mouse3",2},{"mouse4",6},{"mouse5",7},{"mouse_wheel_up",4},{"mouse_wheel_down",5},{"backspace",1042},{"tab",1043},{"lshift",1046},{"rshift",1047},{"lctrl",1049},{"rctrl",1050},{"lalt",1051},{"ralt",1052},{"pause",1041},{"capslock",1044},{"enter",1045},{"space",32},{"pgup",1017},{"pgdn",1018},{"end",1016},{"home",1015},{"arrow_l",1021},{"arrow_u",1019},{"arrow_r",1022},{"arrow_d",1020},{"insert",1013},{"delete",1014},{"0",48},{"1",49},{"2",50},{"3",51},{"4",52},{"5",53},{"6",54},{"7",55},{"8",56},{"9",57},{"a",65},{"b",66},{"c",67},{"d",68},{"e",69},{"f",70},{"g",71},{"h",72},{"i",73},{"j",74},{"k",75},{"l",76},{"m",77},{"n",78},{"o",79},{"p",80},{"q",81},{"r",82},{"s",83},{"t",84},{"u",85},{"v",86},{"w",87},{"x",88},{"y",89},{"z",90},{"num_0",1038},{"num_1",1028},{"num_2",1029},{"num_3",1030},{"num_4",1031},{"num_5",1032},{"num_6",1034},{"num_7",1035},{"num_8",1036},{"num_9",1037},{"num_mul",1024},{"num_add",1025},{"num_sub",1026},{"num_dec",1027},{"num_div",1023},{"F1",1001},{"F2",1002},{"F3",1003},{"F4",1004},{"F5",1005},{"F6",1006},{"F7",1007},{"F8",1008},{"F9",1009},{"F10",1010},{"F11",1011},{"F12",1012},{"scroll",1040},{";",59},{"=",61},{",",44},{"-",45},{".",46},{"/",47},{"'",39},{"[",91},{"\\",92},{"]",93},{"#",35},{"num_enter",1039} };
#ifndef TEST
  static int kget(int a, int t) { return ((int(__thiscall*)(void*, int, int))0x52F4F0)((void*)0xB70198, a, t); } static void kclr(int a, int t) { ((void(__thiscall*)(void*, int, int))0x52FD70)((void*)0xB70198, a, t); } static void kset(int a, int k, int t) { ((void(__thiscall*)(void*, int, int, int))0x530490)((void*)0xB70198, a, k, t); }
#else
  static int kget(int a, int t) { return t ? 1056 : 87; } static void kclr(int, int) {} static void kset(int, int, int) {}
#endif
  static std::string keys(const std::string& c) { auto a = ACT.find(c); std::string r; if (a == ACT.end()) return r; for (int t = 0; t < 3; t++) { int k = kget(a->second, t); if (k == 1056 || k == 0) continue; for (auto& i : KEY) if (i.second == k && (t == 2) == (k > 0 && k < 8)) { r += (r.empty() ? "" : "|") + i.first; break; } } return r; }
  static bool setkey(const std::string& c, const std::string& n) { auto a = ACT.find(c); if (a == ACT.end()) return false; for (auto& i : KEY) if (i.first == n) { for (int t = 0; t < 3; t++) kclr(a->second, t); kset(a->second, i.second, i.second < 8 ? 2 : 0); return true; } return false; }
  static bool bind(const std::string& c, const std::string& n) { if (!setkey(c, n)) return false; v["key." + c] = n; dirty = true; return true; }
  static void allkeys() { for (auto& i : v) if (!i.first.compare(0, 4, "key.")) setkey(i.first.substr(4), i.second); }
  static int put(const std::string& k, const std::string& val) { static const char* K[] = { "brightness", "drawdist", "fx", "res", "mouse", "invert", "steer", "flymouse", "master", "sfx", "radio", "look", "winmode", "sky", "winter" }; bool ok = false; if (k == "winter") { v["winterhd"] = val; dirty = true; return 2; } for (auto x : K) ok |= k == x; if (!ok || val.size() > 32 || val.find_first_of("\r\n=") != std::string::npos) return 0; v[k] = val; dirty = true; apply(k); if (k == "res" || k == "winmode") { if (live) live(); } return 1; }

  // ---- fereastra / fara margini: schimb doar felul in care isi deschide jocul imaginea
  static HWND gw; static void (*say)(const char*, ...);
  static bool windowed() { return mode() != "full"; }
  static void fix(D3DPRESENT_PARAMETERS* p, HWND f) { if (!p) return; static bool mine; if (!windowed()) { if (mine) { mine = false; p->Windowed = FALSE; p->FullScreen_RefreshRateInHz = 0; } return; } mine = true; if (p->hDeviceWindow) gw = p->hDeviceWindow; else if (f) gw = f; p->Windowed = TRUE; p->FullScreen_RefreshRateInHz = 0; if (p->PresentationInterval != D3DPRESENT_INTERVAL_IMMEDIATE) p->PresentationInterval = D3DPRESENT_INTERVAL_DEFAULT; }
  static void place(int w, int h) { // marimea si locul ferestrei
    if (!windowed() || !gw || w < 1 || h < 1) return; bool b = mode() == "borderless"; LONG st = b ? WS_POPUP | WS_VISIBLE : WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE; SetWindowLongA(gw, GWL_STYLE, st); SetWindowLongA(gw, GWL_EXSTYLE, 0);
    MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoA(MonitorFromWindow(gw, MONITOR_DEFAULTTOPRIMARY), &m); RECT a = b ? m.rcMonitor : m.rcWork, r = { 0, 0, w, h }; if (b) { r.right = a.right - a.left; r.bottom = a.bottom - a.top; } else AdjustWindowRect(&r, st, FALSE); int W = r.right - r.left, H = r.bottom - r.top, x = a.left + (a.right - a.left - W) / 2, y = a.top + (a.bottom - a.top - H) / 2; if (y < a.top) y = a.top; if (x < a.left) x = a.left;
    SetWindowPos(gw, HWND_NOTOPMOST, x, y, W, H, SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE); }
  static void keepWindow(int w, int h) { static DWORD t; DWORD n = GetTickCount(); if (n - t < 1000 || !windowed() || !gw) return; t = n; LONG s = GetWindowLongA(gw, GWL_STYLE); RECT c; GetClientRect(gw, &c); if (IsIconic(gw)) return; if (mode() == "window" ? (s & WS_CAPTION) != WS_CAPTION || c.right != w || c.bottom != h : (s & WS_CAPTION) != 0) place(w, h); } // jocul si-a pus la loc stilul lui
  typedef HRESULT(STDMETHODCALLTYPE* CREATE)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**); static CREATE oCreate; typedef IDirect3D9*(WINAPI* D3D)(UINT); static D3D oD3D;
  static HRESULT STDMETHODCALLTYPE hCreate(IDirect3D9* t, UINT a, D3DDEVTYPE y, HWND f, DWORD fl, D3DPRESENT_PARAMETERS* p, IDirect3DDevice9** o) { static bool in; if (in || !p || !windowed()) return oCreate(t, a, y, f, fl, p, o); in = true; D3DPRESENT_PARAMETERS keep = *p; fix(p, f); HRESULT r = oCreate(t, a, y, f, fl, p, o); if (FAILED(r)) { if (say) say("fereastra: placa refuza (%lx), raman pe tot ecranul", r); *p = keep; v["winmode"] = "full"; r = oCreate(t, a, y, f, fl, p, o); } else { place(p->BackBufferWidth, p->BackBufferHeight); if (say) say("joc in fereastra (%s), %ux%u", mode().c_str(), p->BackBufferWidth, p->BackBufferHeight); } in = false; return r; }
  static bool own(IDirect3D9* d) { // copiez tot tabelul, nu doar cele 17 functii obisnuite: Windows si placa video cheama si functii Ex (17-21) si altele de dupa ele
    static void* mem[2 + 96]; void** mine = mem + 2; if (!d || IsBadReadPtr(d, 4)) return false; void** t = *(void***)d; if (t == mine) return true; if (IsBadReadPtr(t - 2, 24 * 4)) return false; int n = 22; MEMORY_BASIC_INFORMATION q; if (VirtualQuery(t, &q, sizeof q)) n = (int)std::min<SIZE_T>(96, ((BYTE*)q.BaseAddress + q.RegionSize - (BYTE*)t) / 4); if (n < 17) return false;
    memcpy(mem, t - 2, (n + 2) * 4); oCreate = (CREATE)t[16]; mine[16] = (void*)hCreate; DWORD k; if (!VirtualProtect(d, 4, PAGE_READWRITE, &k)) return false; *(void***)d = mine; return true; }
  static IDirect3D9* WINAPI hD3D(UINT x) { IDirect3D9* d = oD3D(x); own(d); return d; }
#ifndef TEST
  static bool hookD3D() { return own(*(IDirect3D9**)0xC97C20); } // Direct3D al jocului, deja deschis cand isi alege rezolutia
#else
  static bool hookD3D() { BYTE* b = (BYTE*)GetModuleHandleA(0); auto n = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); DWORD va = n->OptionalHeader.DataDirectory[1].VirtualAddress; if (!va) return false;
    for (auto i = (IMAGE_IMPORT_DESCRIPTOR*)(b + va); i->Name; i++) { if (_stricmp((char*)(b + i->Name), "d3d9.dll")) continue; auto o = (DWORD*)(b + (i->OriginalFirstThunk ? i->OriginalFirstThunk : i->FirstThunk)), f = (DWORD*)(b + i->FirstThunk); for (; *o; o++, f++) { if (*o & 0x80000000 || strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(b + *o))->Name, "Direct3DCreate9")) continue; DWORD k; if (!VirtualProtect(f, 4, PAGE_READWRITE, &k)) return false; oD3D = (D3D)*f; *f = (DWORD)hD3D; VirtualProtect(f, 4, k, &k); return true; } } return false; }
#endif

  // ---- efectele de imagine: stilul culorilor si stralucirea, peste cadrul gata facut
  static float P[9]; static bool pon; static IDirect3DTexture9 *src, *b1, *b2; static IDirect3DPixelShader9 *sp, *sb, *sl; static IDirect3DStateBlock9* st; static bool bad; static int cw, ch;
  static void drop() { for (auto t : { &src, &b1, &b2 }) if (*t) { (*t)->Release(); *t = 0; } if (st) { st->Release(); st = 0; } }
  static void post(IDirect3DDevice9* d) { if (!pon || bad) return; IDirect3DSurface9* bb = 0; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) return; D3DSURFACE_DESC q; bb->GetDesc(&q); int w = q.Width, h = q.Height, W = std::max(64, w / 4), H = std::max(64, h / 4); if (cw != w || ch != h) { drop(); cw = w; ch = h; }
    if (!sp && (FAILED(d->CreatePixelShader(ps_post, &sp)) || FAILED(d->CreatePixelShader(ps_bright, &sb)) || FAILED(d->CreatePixelShader(ps_blur, &sl)))) bad = true;
    if (!bad && !src && (FAILED(d->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, q.Format, D3DPOOL_DEFAULT, &src, 0)) || FAILED(d->CreateTexture(W, H, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &b1, 0)) || FAILED(d->CreateTexture(W, H, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &b2, 0)))) bad = true;
    if (!bad) { if (!st) { if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &st))) { st = 0; bad = true; } } else st->Capture(); }
    if (bad) { drop(); bb->Release(); return; }
    IDirect3DSurface9 *rt = 0, *ds = 0, *s0, *s1, *s2; d->GetRenderTarget(0, &rt); d->GetDepthStencilSurface(&ds); src->GetSurfaceLevel(0, &s0); b1->GetSurfaceLevel(0, &s1); b2->GetSurfaceLevel(0, &s2); d->SetDepthStencilSurface(0);
    if (SUCCEEDED(d->StretchRect(bb, 0, s0, 0, D3DTEXF_NONE))) { HRESULT bs = d->BeginScene();
      DWORD rs[][2] = { { D3DRS_ALPHABLENDENABLE, 0 }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_LIGHTING, 0 }, { D3DRS_FOGENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 } }; for (auto& s : rs) d->SetRenderState((D3DRENDERSTATETYPE)s[0], s[1]);
      for (int i = 0; i < 2; i++) { DWORD ss[][2] = { { D3DSAMP_MINFILTER, D3DTEXF_LINEAR }, { D3DSAMP_MAGFILTER, D3DTEXF_LINEAR }, { D3DSAMP_MIPFILTER, D3DTEXF_NONE }, { D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP }, { D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP }, { D3DSAMP_SRGBTEXTURE, 0 } }; for (auto& s : ss) d->SetSamplerState(i, (D3DSAMPLERSTATETYPE)s[0], s[1]); }
      d->SetVertexShader(0); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
      auto go = [&](IDirect3DSurface9* to, IDirect3DTexture9* a, IDirect3DTexture9* b, IDirect3DPixelShader9* p, float tw, float th, float x, float y, float z, float k) { d->SetRenderTarget(0, to); D3DVIEWPORT9 vp = { 0, 0, (DWORD)tw, (DWORD)th, 0, 1 }; d->SetViewport(&vp); d->SetTexture(0, a); d->SetTexture(1, b); d->SetPixelShader(p); float c[12] = { x, y, z, k, P[0], P[1], P[2], P[3], P[4], P[5], P[6], 0 }; d->SetPixelShaderConstantF(0, c, 3);
        struct { float x, y, z, r, u, v; } t[4] = { { -.5f, -.5f, 0, 1, 0, 0 }, { tw - .5f, -.5f, 0, 1, 1, 0 }, { -.5f, th - .5f, 0, 1, 0, 1 }, { tw - .5f, th - .5f, 0, 1, 1, 1 } }; d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, t, sizeof t[0]); d->SetTexture(0, 0); d->SetTexture(1, 0); };
      float fw = (float)w, fh = (float)h, gw = (float)W, gh = (float)H; if (P[8] > 0) { go(s1, src, 0, sb, gw, gh, 1 / fw, 1 / fh, 0, 0); for (int k = 1; k <= 2; k++) { go(s2, b1, 0, sl, gw, gh, k * k / gw, 0, 0, 0); go(s1, b2, 0, sl, gw, gh, 0, k * k / gh, 0, 0); } }
      go(bb, src, P[8] > 0 ? b1 : 0, sp, fw, fh, 1 / fw, 1 / fh, P[8], P[7]); if (SUCCEEDED(bs)) d->EndScene(); }
    if (rt) d->SetRenderTarget(0, rt); d->SetDepthStencilSurface(ds); st->Apply(); for (auto s : { s0, s1, s2, rt, ds, bb }) if (s) s->Release(); }
}
