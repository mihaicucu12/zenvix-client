// zenvix.asi: arata paginile Zenvix peste joc. Nu modifica fisierele SA-MP.
#include <winsock2.h>
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <deque>
#include <cmath>
#include <string>
#include "../shm.h"
#include "net.hpp"
static Net net;
static HMODULE self; static char dir[MAX_PATH]; static ZxShm* S; static HANDLE mtx, ui; static HWND wnd; static WNDPROC oldProc; static bool shown, hudOn, phoneUi, holdP;
static void lg(const char* f, ...) { static bool first = true; FILE* o = fopen((std::string(dir) + "\\zenvix.log").c_str(), first ? "w" : "a"); first = false; if (!o) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(o, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond); va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
#ifdef TEST
extern "C" { __declspec(dllexport) IDirect3DDevice9* testDev; __declspec(dllexport) int testState; }
static bool gameOk() { return true; } static IDirect3DDevice9* dev() { return testDev; } static int state() { return testState; } static bool samp() { return true; }
#else
static bool gameOk() { return *(DWORD*)0x82457C == 0x94BF; }                       // GTA SA 1.0 US
static IDirect3DDevice9* dev() { return *(IDirect3DDevice9**)0xC97C28; } static int state() { return *(int*)0xC8D4C0; } static bool samp() { return GetModuleHandleA("samp.dll") != 0; }
#endif
// ---- mouse-ul: cat timp pagina e deschisa, jocul nu-l mai citeste (verific codul inainte sa schimb ceva)
struct Patch { DWORD at; unsigned char old[5], neu[5]; int n; bool on; };
static Patch P[] = { { 0x53F417, { 0xE8, 0xB4, 0x7A, 0x20, 0x00 }, { 0x90, 0x90, 0x90, 0x90, 0x90 }, 5 }, { 0x53F41F, { 0x85, 0xC0, 0x0F, 0x8C }, { 0x33, 0xC0, 0x0F, 0x84 }, 4 }, { 0x541DF5, { 0xE8, 0x46, 0xF3, 0xFE, 0xFF }, { 0x90, 0x90, 0x90, 0x90, 0x90 }, 5 }, { 0x6194A0, { 0xE9 }, { 0xC3 }, 1 } };
static void lockMouse(bool on) {
#ifndef TEST
  if (on) for (auto& p : P) if (!p.on && memcmp((void*)p.at, p.old, p.n)) { lg("mouse: codul de la %X e altul (%02X %02X), il las asa", p.at, *(BYTE*)p.at, *(BYTE*)(p.at + 1)); if (p.at == 0x53F417 || p.at == 0x53F41F) return; }
  for (auto& p : P) { if (on == p.on || (on && memcmp((void*)p.at, p.old, p.n))) continue; DWORD o; VirtualProtect((void*)p.at, p.n, PAGE_EXECUTE_READWRITE, &o); memcpy((void*)p.at, on ? p.neu : p.old, p.n); VirtualProtect((void*)p.at, p.n, o, &o); FlushInstructionCache(GetCurrentProcess(), (void*)p.at, p.n); p.on = on; }
  memset((void*)0xB73418, 0, 20); // nu lasa butoane apasate
  ((void(__cdecl*)())0x541BD0)(); // CPad::ClearMouseHistory
#endif
}
// ---- datele jocului, citite din memorie doar pentru afisare (banii vin de la server)
struct Loc { bool ok, menu; int hp, ar, ox, h, m, wp, clip, ammo, car, sp, vh; };
static Loc loc() { Loc r = {};
#ifdef TEST
  DWORD t = GetTickCount(); r = { true, false, 87, 40, -1, 21, 45, 24, 7, 63, 1, (int)(t / 50 % 200), 90 };
#else
  BYTE* p = *(BYTE**)0xB6F5F0; r.menu = *(BYTE*)0xBA67A4 != 0; if (!p) return r; r.ok = true;
  auto up = [](float v) { int k = (int)v; return v > k ? k + 1 : k < 0 ? 0 : k; };
  r.hp = up(*(float*)(p + 0x540)); r.ar = up(*(float*)(p + 0x548)); if (r.hp > 100) r.hp = 100; if (r.ar > 100) r.ar = 100; r.h = *(BYTE*)0xB70153; r.m = *(BYTE*)0xB70152;
  static float best; float o = *(float*)0xB7CDE0; if (o > best && o < 10000) best = o; r.ox = best > 1 && o < best * .985f ? (int)(o * 100 / best) : -1;
  BYTE s = *(BYTE*)(p + 0x718); if (s < 13) { BYTE* w = p + 0x5A0 + s * 0x1C; r.wp = *(int*)w; bool gun = s >= 2 && s <= 9; r.clip = gun ? *(int*)(w + 8) : -1; r.ammo = gun ? *(int*)(w + 12) - r.clip : 0; if (r.ammo < 0) r.ammo = 0; if (r.wp < 0 || r.wp > 46) r.wp = 0; }
  BYTE* v = *(BYTE**)(p + 0x58C); if (v && *(int*)(p + 0x530) == 50 && *(BYTE**)(v + 0x460) == p) { r.car = 1; float* m = (float*)(v + 0x44); r.sp = (int)(sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]) * 180); float h = (*(float*)(v + 0x4C0) - 250) / 7.5f; r.vh = h < 0 ? 0 : h > 100 ? 100 : (int)h; }
#endif
  return r; }
static void gtaHud(bool on) { // viata, banii, ceasul, arma si stelele din GTA: le inlocuieste HUD-ul nostru (harta ramane)
#ifndef TEST
  static BYTE old[10]; static bool off; BYTE* c = (BYTE*)0x58FBD6; if (on != off) return; DWORD k;
  if (!on) { if (c[0] != 0xE8 || c[5] != 0xE8) { static bool said; if (!said) lg("HUD-ul GTA: cod schimbat (%02X %02X), il las", c[0], c[5]); said = true; return; } memcpy(old, c, 10); }
  VirtualProtect(c, 10, PAGE_EXECUTE_READWRITE, &k); if (on) memcpy(c, old, 10); else memset(c, 0x90, 10); VirtualProtect(c, 10, k, &k); FlushInstructionCache(GetCurrentProcess(), c, 10); off = !on;
#endif
}
static void push(LONG t, LONG x, LONG y, LONG w, LONG l) { if (!S || S->inW - S->inR >= 500) return; LONG m = 0; if (GetKeyState(VK_SHIFT) < 0) m |= 2; if (GetKeyState(VK_CONTROL) < 0) m |= 4; if (GetKeyState(VK_MENU) < 0) m |= 8; if (GetAsyncKeyState(VK_LBUTTON) < 0) m |= 16; ZxEv e = { t, x, y, w, l, m }; S->in[S->inW & 511] = e; InterlockedIncrement(&S->inW); }
#ifndef JSMAX
#define JSMAX 4000
#endif
static std::deque<std::string> jsq; static void pump() { while (S && !jsq.empty() && S->jsW - S->jsR < 16) { strcpy(S->js[S->jsW & 15], jsq.front().c_str()); InterlockedIncrement(&S->jsW); jsq.pop_front(); } }
static void js(const std::string& c) { if (!S || jsq.size() > 400) return; if (c.size() < JSMAX) jsq.push_back(c); // comenzile lungi (telefonul) merg pe bucati si se lipesc in pagina
  else { jsq.push_back("window.__b=''"); for (size_t i = 0; i < c.size();) { size_t n = c.size() - i < JSMAX / 2 - 100 ? c.size() - i : JSMAX / 2 - 100; while (n > 1 && i + n < c.size() && (c[i + n] & 0xC0) == 0x80) n--; std::string e = "__b+='"; for (size_t k = i; k < i + n; k++) { if (c[k] == '\\' || c[k] == '\'') e += '\\'; e += c[k]; } jsq.push_back(e + "'"); i += n; } jsq.push_back("(0,eval)(__b);__b=''"); } pump(); }
static int mx, my; static bool wmMouse, dn[2]; static int bw, bh;
static void click(int i, bool d) { static DWORD tc; static int cnt, cx, cy; if (d == dn[i]) return; dn[i] = d; if (d) { DWORD t = GetTickCount(); cnt = t - tc < 400 && abs(cx - mx) < 5 && abs(cy - my) < 5 ? cnt % 3 + 1 : 1; tc = t; cx = mx; cy = my; } push(d ? EV_DOWN : EV_UP, mx, my, i, cnt); }
static void moveTo(int x, int y) { RECT r; if (!GetClientRect(wnd, &r) || r.right < 1 || r.bottom < 1) return; x = x * bw / r.right; y = y * bh / r.bottom; x = x < 0 ? 0 : x >= bw ? bw - 1 : x; y = y < 0 ? 0 : y >= bh ? bh - 1 : y; if (x != mx || y != my) { mx = x; my = y; push(EV_MOVE, x, y, 0, 0); } }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_KEYUP && w == 'P') holdP = false;
  if (shown) switch (m) {
    case WM_KEYDOWN: if (w == 'P' && holdP) return 0; push(EV_KEYDOWN, 0, 0, w, l); return 0; case WM_KEYUP: push(EV_KEYUP, 0, 0, w, l); break; // jocul afla si el ca ai ridicat tasta
    case WM_CHAR: if (holdP && (w == 'p' || w == 'P')) return 0; { wchar_t c = (wchar_t)w; if (!IsWindowUnicode(h)) { char a = (char)w; MultiByteToWideChar(CP_ACP, 0, &a, 1, &c, 1); } push(EV_CHAR, 0, 0, c, l); return 0; }
    case WM_MOUSEWHEEL: push(EV_WHEEL, mx, my, (short)HIWORD(w), 0); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP: wmMouse = true; moveTo((short)LOWORD(l), (short)HIWORD(l)); click(m == WM_RBUTTONDOWN || m == WM_RBUTTONUP, m != WM_LBUTTONUP && m != WM_RBUTTONUP); return 0;
    case WM_MOUSEMOVE: case WM_MBUTTONDOWN: case WM_MBUTTONUP: return 0;
    case WM_SETCURSOR: SetCursor(0); return TRUE; }
  else if (hudOn && m == WM_KEYDOWN && !(l & 0x40000000)) { // tastele Zenvix; cat scrii in chat nu fac nimic
    static bool chat; if (chat) { if (w == VK_RETURN || w == VK_ESCAPE || w == VK_F6) chat = false; } else { Loc q = loc(); if (q.ok && !q.menu) { if (w == 'T' || w == VK_OEM_3 || w == VK_F6) chat = true; else if (w == 'P' && !(GetKeyState(VK_MENU) < 0)) { holdP = true; net.send("B P"); } else if (w == '2' || w == 'L' || w == 'K') net.send(std::string("B ") + (char)w); } } }
  return CallWindowProcA(oldProc, h, m, w, l);
}
static void show(bool on) { if (on == shown || !S) return; shown = on; if (on) InterlockedExchange(&S->visible, 1); lockMouse(on); lg(on ? "pagina deschisa" : "pagina inchisa"); }
static bool start(int w, int h) {
  char n[64], b[MAX_PATH * 2]; sprintf(n, "ZenvixUI_%lu", GetCurrentProcessId()); DWORD size = sizeof(ZxShm) + w * h * 4;
  HANDLE map = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, size, n); S = map ? (ZxShm*)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 0) : 0; if (!S) { lg("nu pot face memoria comuna (%lu)", GetLastError()); return false; }
  S->w = w; S->h = h; S->magic = ZX_MAGIC; mtx = CreateMutexA(0, 0, (std::string(n) + "_m").c_str());
  char cef[MAX_PATH]; GetEnvironmentVariableA("LOCALAPPDATA", cef, MAX_PATH); strcat(cef, "\\Zenvix\\client\\MTA");
#ifndef TEST
  if (GetFileAttributesA((std::string(cef) + "\\libcef.dll").c_str()) == INVALID_FILE_ATTRIBUTES) { lg("nu gasesc browserul in %s", cef); return false; }
#endif
  std::string d = std::string(dir) + "\\ZenvixUI", page = "file:///" + d + "/login.html"; for (char& c : page) if (c == '\\') c = '/';
  SetEnvironmentVariableA("ZX_CEF", cef); SetEnvironmentVariableA("ZX_SHM", n); SetEnvironmentVariableA("ZX_PAGE", page.c_str()); sprintf(b, "%lu", GetCurrentProcessId()); SetEnvironmentVariableA("ZX_PID", b);
  SetEnvironmentVariableA("ZX_LOG", (d + "\\cef.log").c_str());
  STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi; std::string exe = d + "\\ZenvixUI.exe"; std::string cmd = "\"" + exe + "\"";
  if (!CreateProcessA(exe.c_str(), &cmd[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, d.c_str(), &si, &pi)) { lg("nu porneste %s (%lu)", exe.c_str(), GetLastError()); return false; }
  CloseHandle(pi.hThread); ui = pi.hProcess; lg("browser pornit, %dx%d", w, h); return true;
}
static std::string arg(const char* k) { std::string c = GetCommandLineA(); size_t i = c.find(std::string(" -") + k + " "); if (i == std::string::npos) return ""; std::string r; for (i += 4; i < c.size() && r.size() < 64 && c[i] != ' '; i++) if (c[i] != '"') r += c[i]; return r; }
static DWORD tHide, tWait; static std::vector<std::string> later;
static std::string srv; static bool pageGame;
static void hud() { // dupa login: pagina de joc, cu HUD-ul
  static DWORD t; if (!pageGame) return; DWORD n = GetTickCount(); Loc q = loc(); if (!hudOn) { hudOn = true; lg("HUD pornit"); } gtaHud(false);
  if (n - t < (q.car ? 100u : 200u) || !q.ok || !jsq.empty() || S->jsW - S->jsR > 6) return; t = n; static char last[256]; char b[256];
  sprintf(b, "g.loc({hp:%d,ar:%d,ox:%d,h:%d,m:%d,wp:%d,clip:%d,ammo:%d,car:%d,sp:%d,vh:%d})", q.hp, q.ar, q.ox, q.h, q.m, q.wp, q.clip, q.ammo, q.car, q.sp, q.vh); if (strcmp(b, last)) { strcpy(last, b); js(b); } }
static void messages() {
  pump();
  while (S->outR != S->outW) { std::string m = S->out[S->outR & 15]; SecureZeroMemory(S->out[S->outR & 15], 4096); InterlockedIncrement(&S->outR); if (m.rfind("[\"zx:game\"", 0) == 0) { pageGame = true; if (!srv.empty()) js("g.srv(" + srv + ")"); } else if (m.rfind("[\"zx:phoneClose\"", 0) == 0) { if (phoneUi) { js("g.phone('close')"); show(false); phoneUi = false; } } else { if (phoneUi && (m.rfind("[\"zx:phoneGps", 0) == 0)) { js("g.phone('close')"); show(false); phoneUi = false; } net.send("P " + m); } } // pagina -> server (parola nu se scrie in jurnal)
  for (auto& l : net.take()) later.push_back(l);
  if (net.lost && pageGame) net.lost = 0;
  if (net.lost && later.empty() && !tHide) { net.lost = 0; if (net.up == 0 && !shown) { js("zx.init({name:'',timeout:0})"); show(true); } js("zx.result(false,'Serverul nu r\\u0103spunde.')"); lg("legatura cu serverul s-a pierdut"); tHide = GetTickCount() + 4000; }
  size_t i = 0; for (; i < later.size() && jsq.size() < 40; i++) { std::string& l = later[i]; char k = l.empty() ? 0 : l[0]; std::string v = l.size() > 2 ? l.substr(2) : "";
    if (k == 'J') js(v); else if (k == 'S') { lg("serverul cere pagina de login"); show(true); tHide = 0; } else if (k == 'H') { tHide = GetTickCount() + atoi(v.c_str()); lg("login reusit"); } else if (k == 'D') { srv = v; if (pageGame) js("g.srv(" + v + ")"); } else if (k == 'O') { if (pageGame && !shown) { phoneUi = true; show(true); } } else if (k == 'T') saveKey(v); else if (k == 'F') saveKey(""); }
  later.erase(later.begin(), later.begin() + i);
  if (tHide && GetTickCount() > tHide) { tHide = 0; show(false); if (net.up) js("location.href='game.html'"); else InterlockedExchange(&S->visible, 0); }
}
struct Vx { float x, y, z, r; DWORD c; float u, v; }; struct Vc { float x, y, z, r; DWORD c; };
static IDirect3DTexture9 *tex, *clean; static IDirect3DSurface9* cleanS; static LONG last = -1; static IDirect3DStateBlock9* keep; static int step; static DWORD tState;
static void input(int w, int h) {
  POINT p; bw = w; bh = h; if (GetForegroundWindow() != wnd) return; if (GetCursorPos(&p) && ScreenToClient(wnd, &p)) moveTo(p.x, p.y);
  if (!wmMouse) for (int i = 0; i < 2; i++) click(i, GetAsyncKeyState(i ? VK_RBUTTON : VK_LBUTTON) < 0); // daca jocul inghite mesajele de click
}
static bool haveClean;
static void grab(IDirect3DDevice9* d) { // imaginea jocului, inainte sa deseneze SA-MP chatul si butoanele
  haveClean = false; if (!shown || !S || phoneUi) return; IDirect3DSurface9* b = 0; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b))) return; D3DSURFACE_DESC q; b->GetDesc(&q);
  if (!clean && SUCCEEDED(d->CreateTexture(q.Width, q.Height, 1, D3DUSAGE_RENDERTARGET, q.Format, D3DPOOL_DEFAULT, &clean, 0))) clean->GetSurfaceLevel(0, &cleanS);
  if (cleanS) haveClean = SUCCEEDED(d->StretchRect(b, 0, cleanS, 0, D3DTEXF_NONE)); b->Release(); }
static void draw(IDirect3DDevice9* d) {
  static bool said, bad;
  if (!tex && FAILED(d->CreateTexture(S->w, S->h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, 0))) return;
  if (S->frame != last && WaitForSingleObject(mtx, 0) == WAIT_OBJECT_0) { RECT all = { 0, 0, S->w, S->h }; bool full = last < 0; LONG n = full ? 1 : S->dn; if (n > 8) n = 8; bool ok = true;
    for (LONG i = 0; i < n; i++) { RECT c = full ? all : S->dirty[i]; if (c.left < 0 || c.top < 0 || c.right > S->w || c.bottom > S->h || c.left >= c.right || c.top >= c.bottom) continue; D3DLOCKED_RECT r; if (FAILED(tex->LockRect(0, &r, &c, 0))) { ok = false; break; } for (LONG y = c.top; y < c.bottom; y++) memcpy((char*)r.pBits + (y - c.top) * r.Pitch, S->px + (y * S->w + c.left) * 4, (c.right - c.left) * 4); tex->UnlockRect(0); }
    if (ok) { last = S->frame; S->dn = 0; } ReleaseMutex(mtx); }
  if (last < 1) return; IDirect3DSurface9 *bb = 0, *rt = 0; if (!keep) { if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &keep))) { keep = 0; return; } } else keep->Capture(); D3DSURFACE_DESC q; d->GetRenderTarget(0, &rt); d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb); if (bb) { d->SetRenderTarget(0, bb); bb->GetDesc(&q); }
  HRESULT bs = bb ? d->BeginScene() : E_FAIL; if (FAILED(bs) && !bad) { bad = true; lg("BeginScene %lx, desenez in scena deschisa", bs); } if (bb) { if (!said) { said = true; lg("prima desenare, %ux%u, strat curat: %d", q.Width, q.Height, haveClean); }
    D3DVIEWPORT9 v = { 0, 0, q.Width, q.Height, 0, 1 }; d->SetViewport(&v); d->SetPixelShader(0); d->SetVertexShader(0); d->SetStreamSource(0, 0, 0, 0);
    DWORD rs[][2] = { { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 }, { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_SRCBLEND, D3DBLEND_ONE }, { D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_LIGHTING, 0 }, { D3DRS_FOGENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_SHADEMODE, D3DSHADE_GOURAUD }, { D3DRS_COLORWRITEENABLE, 7 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_TEXTUREFACTOR, 0xFFFFFFFF } }; for (auto& s : rs) d->SetRenderState((D3DRENDERSTATETYPE)s[0], s[1]);
    d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE); d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE); d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0); d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, 0); d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE); d->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE); d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
    float W = q.Width - .5f, H = q.Height - .5f; Vx a[4] = { { -.5f, -.5f, 0, 1, ~0u, 0, 0 }, { W, -.5f, 0, 1, ~0u, 1, 0 }, { -.5f, H, 0, 1, ~0u, 0, 1 }, { W, H, 0, 1, ~0u, 1, 1 } }; if (haveClean) { d->SetRenderState(D3DRS_ALPHABLENDENABLE, 0); d->SetTexture(0, clean); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1); d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, a, sizeof(Vx)); d->SetRenderState(D3DRS_ALPHABLENDENABLE, 1); }
    d->SetTexture(0, tex); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1); d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, a, sizeof(Vx));
    d->SetTexture(0, 0); d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE); d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    if (shown) for (int k = 0; k < 2; k++) { float o = k ? 0 : -1.5f, z = k ? 1 : 1.18f, X = mx + o, Y = my + o * 1.6f; DWORD c = k ? 0xFFFFFFFF : 0xFF00A0E0; Vc t[6] = { { X, Y, 0, 1, c }, { X + 13 * z, Y + 13.5f * z, 0, 1, c }, { X, Y + 19 * z, 0, 1, c }, { X + 4 * z, Y + 13 * z, 0, 1, c }, { X + 11 * z, Y + 21 * z, 0, 1, c }, { X + 7 * z, Y + 22.5f * z, 0, 1, c } }; d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, t, sizeof(Vc)); }
    if (SUCCEEDED(bs)) d->EndScene(); }
  if (rt) d->SetRenderTarget(0, rt); keep->Apply(); if (rt) rt->Release(); if (bb) bb->Release();
}
static void frame(IDirect3DDevice9* d) {
  if (step == 0) { if (state() != 9 || !samp()) { tState = 0; return; } if (!tState) tState = GetTickCount(); if (GetTickCount() - tState < 1500) return;
    D3DDEVICE_CREATION_PARAMETERS c; IDirect3DSurface9* b = 0; D3DSURFACE_DESC q; if (FAILED(d->GetCreationParameters(&c)) || FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b))) return; b->GetDesc(&q); b->Release(); wnd = c.hFocusWindow; step = start(q.Width, q.Height) ? 1 : 9; if (step == 1) oldProc = (WNDPROC)SetWindowLongA(wnd, GWL_WNDPROC, (LONG)proc); return; }
  if (step == 9) return;
  if (WaitForSingleObject(ui, 0) == WAIT_OBJECT_0) { DWORD c = 0; GetExitCodeProcess(ui, &c); lg("browserul s-a inchis (cod %lu)", c); show(false); hudOn = false; gtaHud(true); step = 9; return; }
  if (step == 1 && S->ready && S->frame > 0) { step = 2; std::string h = arg("h"), n = arg("n"), k = loadKey(); int p = atoi(arg("p").c_str()); if (h.empty()) h = "127.0.0.1"; if (!p) p = 7777; lg("server %s:%d, nume %s, cheie salvata: %s", h.c_str(), p, n.c_str(), k.empty() ? "nu" : "da"); net.start(h, p + 1, "HELLO " + n + "\n" + (k.empty() ? "" : "K " + k + "\n")); }
  if (step == 2) { if (shown) input(S->w, S->h); messages(); hud(); }
}
typedef HRESULT(STDMETHODCALLTYPE* PRESENT)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*); typedef HRESULT(STDMETHODCALLTYPE* RESET)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
// SA-MP si open.mp isi pun si ele carlige aici, oricand. Tin minte originalul pentru fiecare tabel, iar daca cineva ne scoate, ne punem la loc.
struct Slot { void* o[6]; int n, d; void* next() { int i = n - 1 - d; return o[i < 0 ? 0 : i]; } };
struct Hook { void** v; Slot pr, re; }; static Hook hs[8]; static int hn; static void** realV; static volatile DWORD alive; static int depth; static bool drawn;
static Hook* find(void* d) { void** v = *(void***)d; for (int i = 0; i < hn; i++) if (hs[i].v == v) return &hs[i]; return &hs[0]; }
static void put(void** v, int i, void* f, Slot& s) { if (v[i] == f || s.n >= 6) return; s.o[s.n] = v[i]; s.n++; DWORD k; VirtualProtect(v + i, 4, PAGE_EXECUTE_READWRITE, &k); v[i] = f; VirtualProtect(v + i, 4, k, &k); }
static HRESULT STDMETHODCALLTYPE hPresent(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*); static HRESULT STDMETHODCALLTYPE hReset(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
static void install(void** v) { Hook* h = 0; for (int i = 0; i < hn; i++) if (hs[i].v == v) h = &hs[i]; if (!h) { if (hn >= 8) return; h = &hs[hn]; h->v = v; } put(v, 16, (void*)hReset, h->re); put(v, 17, (void*)hPresent, h->pr); if (h == &hs[hn]) hn++; }
// ---- legat chiar de functia Present din Direct3D: prinde imaginea dupa ce SA-MP si-a desenat interfata, oricum ar fi chemata
static bool vis() { return shown || (hudOn && !loc().menu); }
static PRESENT tramp; static volatile LONG hits; static int misses; static bool below;
static int len(const BYTE* p) { int n = 0; while (n < 5) { const BYTE* c = p + n; if (c[0] == 0xE9 && n == 0) return 5; if (c[0] == 0x8B && (c[1] == 0xFF || c[1] == 0xEC)) n += 2; else if (c[0] == 0x89 && c[1] == 0xE5) n += 2; else if (c[0] >= 0x50 && c[0] <= 0x57) n += 1; else if (c[0] == 0x6A) n += 2; else if (c[0] == 0xB8 || c[0] == 0xA1 || c[0] == 0x68) n += 5; else if (c[0] == 0x83 && (c[1] == 0xEC || c[1] == 0xE4)) n += 3; else if (c[0] == 0x81 && c[1] == 0xEC) n += 6; else if (c[0] == 0x8B && (c[1] & 0xC7) == 0x45) n += 3; else return 0; } return n; }
static HRESULT STDMETHODCALLTYPE dPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e) { static bool in; InterlockedIncrement(&hits); if (!in && !drawn && vis()) { in = true; if (d->TestCooperativeLevel() == D3D_OK) { drawn = true; draw(d); } in = false; } return tramp(d, a, b, c, e); }
static void detour(void* f) {
  BYTE* p = (BYTE*)f; int n = len(p); lg("Present: %02X %02X %02X %02X %02X %02X %02X %02X, %d octeti", p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], n); if (!n) return;
  BYTE* t = (BYTE*)VirtualAlloc(0, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!t) return;
  if (p[0] == 0xE9) { t[0] = 0xE9; *(DWORD*)(t + 1) = *(DWORD*)(p + 1) + (DWORD)(p + 5) - (DWORD)(t + 5); } else { memcpy(t, p, n); t[n] = 0xE9; *(DWORD*)(t + n + 1) = (DWORD)(p + n) - (DWORD)(t + n + 5); }
  tramp = (PRESENT)t; DWORD k; if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &k)) return; BYTE j[5] = { 0xE9 }; *(DWORD*)(j + 1) = (DWORD)dPresent - (DWORD)(p + 5); memcpy(p, j, 5); VirtualProtect(p, 5, k, &k); FlushInstructionCache(GetCurrentProcess(), p, 5); }
static HRESULT STDMETHODCALLTYPE hPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e) {
  Hook* h = find(d); static bool in; if (!in) { in = true; bool ok = d->TestCooperativeLevel() == D3D_OK;
    if (depth == 0) { if (!alive) lg("primul cadru"); alive = GetTickCount() | 1; drawn = false; if (ok) { frame(d);
      if (!realV && step >= 1) { IDirect3DTexture9* t = 0; IDirect3DDevice9* r = 0; if (SUCCEEDED(d->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, 0))) { if (SUCCEEDED(t->GetDevice(&r))) { realV = *(void***)r; lg(realV == h->v ? "strat direct" : "strat peste SA-MP"); detour(realV == h->v ? h->pr.o[0] : realV[17]); r->Release(); } t->Release(); } }
      if (vis() && !below) { if (hits) misses = 0; else if (++misses > 20) { below = true; lg("stratul de sus nu raspunde, desenez sub chat"); } } hits = 0;
      if (below) { haveClean = false; if (vis()) { drawn = true; draw(d); } } else grab(d); } }
    in = false; }
  PRESENT o = (PRESENT)h->pr.next(); h->pr.d++; depth++; HRESULT r = o(d, a, b, c, e); depth--; h->pr.d--; return r; }
static HRESULT STDMETHODCALLTYPE hReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) { if (keep) { keep->Release(); keep = 0; } if (tex) { tex->Release(); tex = 0; last = -1; } if (cleanS) { cleanS->Release(); cleanS = 0; } if (clean) { clean->Release(); clean = 0; } haveClean = false; Hook* h = find(d); RESET o = (RESET)h->re.next(); h->re.d++; HRESULT r = o(d, p); h->re.d--; return r; }
static DWORD WINAPI wait(void*) {
  if (!gameOk()) { lg("jocul nu e GTA SA 1.0 US, pluginul sta oprit"); return 0; } lg("plugin pornit"); int tries = 0; DWORD since = 0;
  for (;; Sleep(300)) { if (state() != 9) { since = 0; continue; } if (!since) { since = GetTickCount(); continue; } auto d = dev(); if (!d || GetTickCount() - since < 500) continue; void** v = *(void***)d; bool known = false; for (int i = 0; i < hn; i++) known |= hs[i].v == v;
    DWORD quiet = GetTickCount() - (alive ? alive : since); if (known && (quiet < 1500 || v[17] == (void*)hPresent)) continue; if (++tries > 12) return 0; install(v); lg(known ? "carligul fusese scos, il pun la loc" : "legat la joc"); }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { self = h; DisableThreadLibraryCalls(h); GetModuleFileNameA(h, dir, MAX_PATH); *strrchr(dir, '\\') = 0; CloseHandle(CreateThread(0, 0, wait, 0, 0, 0)); } return TRUE; }
