// zenvix.asi: arata paginile Zenvix peste joc. Nu modifica fisierele SA-MP.
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>
#include "../shm.h"
static HMODULE self; static char dir[MAX_PATH]; static ZxShm* S; static HANDLE mtx, ui; static HWND wnd; static WNDPROC oldProc; static bool shown;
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
static void push(LONG t, LONG x, LONG y, LONG w, LONG l) { if (!S || S->inW - S->inR >= 500) return; LONG m = 0; if (GetKeyState(VK_SHIFT) < 0) m |= 2; if (GetKeyState(VK_CONTROL) < 0) m |= 4; if (GetKeyState(VK_MENU) < 0) m |= 8; if (GetAsyncKeyState(VK_LBUTTON) < 0) m |= 16; ZxEv e = { t, x, y, w, l, m }; S->in[S->inW & 511] = e; InterlockedIncrement(&S->inW); }
static void js(const std::string& c) { if (!S || c.size() > 4000 || S->jsW - S->jsR >= 16) return; strcpy(S->js[S->jsW & 15], c.c_str()); InterlockedIncrement(&S->jsW); }
static int mx, my; static bool wmMouse, dn[2]; static int bw, bh;
static void click(int i, bool d) { static DWORD tc; static int cnt, cx, cy; if (d == dn[i]) return; dn[i] = d; if (d) { DWORD t = GetTickCount(); cnt = t - tc < 400 && abs(cx - mx) < 5 && abs(cy - my) < 5 ? cnt % 3 + 1 : 1; tc = t; cx = mx; cy = my; } push(d ? EV_DOWN : EV_UP, mx, my, i, cnt); }
static void moveTo(int x, int y) { RECT r; if (!GetClientRect(wnd, &r) || r.right < 1 || r.bottom < 1) return; x = x * bw / r.right; y = y * bh / r.bottom; x = x < 0 ? 0 : x >= bw ? bw - 1 : x; y = y < 0 ? 0 : y >= bh ? bh - 1 : y; if (x != mx || y != my) { mx = x; my = y; push(EV_MOVE, x, y, 0, 0); } }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (shown) switch (m) {
    case WM_KEYDOWN: push(EV_KEYDOWN, 0, 0, w, l); return 0; case WM_KEYUP: push(EV_KEYUP, 0, 0, w, l); return 0;
    case WM_CHAR: { wchar_t c = (wchar_t)w; if (!IsWindowUnicode(h)) { char a = (char)w; MultiByteToWideChar(CP_ACP, 0, &a, 1, &c, 1); } push(EV_CHAR, 0, 0, c, l); return 0; }
    case WM_MOUSEWHEEL: push(EV_WHEEL, mx, my, (short)HIWORD(w), 0); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP: wmMouse = true; moveTo((short)LOWORD(l), (short)HIWORD(l)); click(m == WM_RBUTTONDOWN || m == WM_RBUTTONUP, m != WM_LBUTTONUP && m != WM_RBUTTONUP); return 0;
    case WM_MOUSEMOVE: case WM_MBUTTONDOWN: case WM_MBUTTONUP: return 0;
    case WM_SETCURSOR: SetCursor(0); return TRUE; }
  return CallWindowProcA(oldProc, h, m, w, l);
}
static void show(bool on) { if (on == shown || !S) return; shown = on; InterlockedExchange(&S->visible, on); lockMouse(on); lg(on ? "pagina deschisa" : "pagina inchisa"); }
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
static std::string nick() { std::string c = GetCommandLineA(); size_t i = c.find("-n "); if (i == std::string::npos) return ""; std::string r; for (i += 3; i < c.size() && r.size() < 20; i++) { char k = c[i]; if (isalnum((unsigned char)k) || k == '_') r += k; else break; } return r; }
static DWORD tResult, tHide;
static void messages() {
  while (S->outR != S->outW) { std::string m = S->out[S->outR & 15]; InterlockedIncrement(&S->outR); size_t e = m.find('"', 2); std::string name = m.size() > 3 && e != std::string::npos ? m.substr(2, e - 2) : ""; lg("de la pagina: %s", name.c_str()); // parola nu se scrie nicaieri
    if (name == "zx:login" || name == "zx:register") tResult = GetTickCount() + 700; else if (name == "zx:quit") show(false); }
  DWORD t = GetTickCount(); if (tResult && t > tResult) { tResult = 0; tHide = t + 1300; js("zx.result(true,'Merge! (proba, inca fara server)')"); } if (tHide && t > tHide) { tHide = 0; show(false); }
}
struct Vx { float x, y, z, r; DWORD c; float u, v; }; struct Vc { float x, y, z, r; DWORD c; };
static IDirect3DTexture9* tex; static LONG last = -1; static int step; static DWORD tState;
static void input(int w, int h) {
  POINT p; bw = w; bh = h; if (GetForegroundWindow() != wnd) return; if (GetCursorPos(&p) && ScreenToClient(wnd, &p)) moveTo(p.x, p.y);
  if (!wmMouse) for (int i = 0; i < 2; i++) click(i, GetAsyncKeyState(i ? VK_RBUTTON : VK_LBUTTON) < 0); // daca jocul inghite mesajele de click
}
static void draw(IDirect3DDevice9* d) {
  if (!tex && FAILED(d->CreateTexture(S->w, S->h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, 0))) return;
  if (S->frame != last && WaitForSingleObject(mtx, 0) == WAIT_OBJECT_0) { D3DLOCKED_RECT r; if (SUCCEEDED(tex->LockRect(0, &r, 0, 0))) { last = S->frame; for (int y = 0; y < S->h; y++) memcpy((char*)r.pBits + y * r.Pitch, S->px + y * S->w * 4, S->w * 4); tex->UnlockRect(0); } ReleaseMutex(mtx); }
  if (last < 1) return; IDirect3DStateBlock9* sb = 0; IDirect3DSurface9 *bb = 0, *rt = 0; if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &sb))) return; D3DSURFACE_DESC q; d->GetRenderTarget(0, &rt); d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb); if (bb) { d->SetRenderTarget(0, bb); bb->GetDesc(&q); }
  if (bb && SUCCEEDED(d->BeginScene())) {
    D3DVIEWPORT9 v = { 0, 0, q.Width, q.Height, 0, 1 }; d->SetViewport(&v); d->SetPixelShader(0); d->SetVertexShader(0); d->SetStreamSource(0, 0, 0, 0);
    DWORD rs[][2] = { { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 }, { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_SRCBLEND, D3DBLEND_ONE }, { D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_LIGHTING, 0 }, { D3DRS_FOGENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_SHADEMODE, D3DSHADE_GOURAUD }, { D3DRS_COLORWRITEENABLE, 7 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_TEXTUREFACTOR, 0xFFFFFFFF } }; for (auto& s : rs) d->SetRenderState((D3DRENDERSTATETYPE)s[0], s[1]);
    d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE); d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE); d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0); d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, 0); d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE); d->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE); d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
    float W = q.Width - .5f, H = q.Height - .5f; Vx a[4] = { { -.5f, -.5f, 0, 1, ~0u, 0, 0 }, { W, -.5f, 0, 1, ~0u, 1, 0 }, { -.5f, H, 0, 1, ~0u, 0, 1 }, { W, H, 0, 1, ~0u, 1, 1 } }; d->SetTexture(0, tex); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1); d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, a, sizeof(Vx));
    d->SetTexture(0, 0); d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE); d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    for (int k = 0; k < 2; k++) { float o = k ? 0 : -1.5f, z = k ? 1 : 1.18f, X = mx + o, Y = my + o * 1.6f; DWORD c = k ? 0xFFFFFFFF : 0xFF00A0E0; Vc t[6] = { { X, Y, 0, 1, c }, { X + 13 * z, Y + 13.5f * z, 0, 1, c }, { X, Y + 19 * z, 0, 1, c }, { X + 4 * z, Y + 13 * z, 0, 1, c }, { X + 11 * z, Y + 21 * z, 0, 1, c }, { X + 7 * z, Y + 22.5f * z, 0, 1, c } }; d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, t, sizeof(Vc)); }
    d->EndScene(); }
  sb->Apply(); sb->Release(); if (rt) { d->SetRenderTarget(0, rt); rt->Release(); sb = 0; } if (bb) bb->Release();
}
static void frame(IDirect3DDevice9* d) {
  if (step == 0) { if (state() != 9 || !samp()) { tState = 0; return; } if (!tState) tState = GetTickCount(); if (GetTickCount() - tState < 1500) return;
    D3DDEVICE_CREATION_PARAMETERS c; IDirect3DSurface9* b = 0; D3DSURFACE_DESC q; if (FAILED(d->GetCreationParameters(&c)) || FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b))) return; b->GetDesc(&q); b->Release(); wnd = c.hFocusWindow; step = start(q.Width, q.Height) ? 1 : 9; if (step == 1) oldProc = (WNDPROC)SetWindowLongA(wnd, GWL_WNDPROC, (LONG)proc); return; }
  if (step == 9) return;
  if (WaitForSingleObject(ui, 0) == WAIT_OBJECT_0) { DWORD c = 0; GetExitCodeProcess(ui, &c); lg("browserul s-a inchis (cod %lu)", c); show(false); step = 9; return; }
  if (step == 1 && S->ready && S->frame > 0) { step = 2; js("zx.init({name:'" + nick() + "',serverName:'Zenvix.mp',players:0,timeout:300})"); show(true); }
  if (step == 2) { static bool k; bool n = GetForegroundWindow() == wnd && GetAsyncKeyState(VK_INSERT) < 0; if (n && !k) { if (shown) show(false); else { S->ready = 0; js("location.reload()"); step = 1; } } k = n; }
  if (shown) { input(S->w, S->h); messages(); if (shown) draw(d); }
}
typedef HRESULT(STDMETHODCALLTYPE* PRESENT)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*); typedef HRESULT(STDMETHODCALLTYPE* RESET)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*); static PRESENT oPresent; static RESET oReset; static void** hooked;
static HRESULT STDMETHODCALLTYPE hPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e) { static bool in; if (!in) { in = true; if (d->TestCooperativeLevel() == D3D_OK) frame(d); in = false; } return oPresent(d, a, b, c, e); }
static HRESULT STDMETHODCALLTYPE hReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) { if (tex) { tex->Release(); tex = 0; last = -1; } return oReset(d, p); }
static void swap(void** v, int i, void* f, void** o) { DWORD k; VirtualProtect(v + i, 4, PAGE_EXECUTE_READWRITE, &k); if (o) *o = v[i]; v[i] = f; VirtualProtect(v + i, 4, k, &k); }
static DWORD WINAPI wait(void*) {
  if (!gameOk()) { lg("jocul nu e GTA SA 1.0 US, pluginul sta oprit"); return 0; } lg("plugin pornit");
  for (;; Sleep(300)) { if (state() != 9) continue; Sleep(500); auto d = dev(); if (!d) continue; void** v = *(void***)d; if (v == hooked) return 0; hooked = v; swap(v, 16, (void*)hReset, (void**)&oReset); swap(v, 17, (void*)hPresent, (void**)&oPresent); lg("legat la joc"); return 0; }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { self = h; DisableThreadLibraryCalls(h); GetModuleFileNameA(h, dir, MAX_PATH); *strrchr(dir, '\\') = 0; CloseHandle(CreateThread(0, 0, wait, 0, 0, 0)); } return TRUE; }
