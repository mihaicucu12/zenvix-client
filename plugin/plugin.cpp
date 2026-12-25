// zenvix.asi: tot RPG-ul Zenvix peste joc (pagini, desen, taste, scripturi). Nu modifica fisierele SA-MP.
#include <winsock2.h>
#include <windows.h>
#include <tlhelp32.h>
#include <d3d9.h>
#include <gdiplus.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <deque>
#include <exception>
#include <map>
#include <string>
#include "../shm.h"
#include "net.hpp"
#include "game.hpp"
#include "setari.hpp"
#include "cer.hpp"
static Net net; static HMODULE self; static char dir[MAX_PATH]; static ZxShm* S; static HANDLE mtx, ui; static HWND wnd; static WNDPROC oldProc; static bool shown, typing; static CLua* lua; static bool quiet;
static void lg(const char* f, ...) { static bool first = true; static int n; if (++n > 5000) return; FILE* o = fopen((std::string(dir) + "\\logs\\zenvix.log").c_str(), first ? "w" : "a"); first = false; if (!o) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(o, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond); va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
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
static void lockMouse(bool on, bool again = false) {
#ifndef TEST
  // SA-MP schimba si el aceleasi locuri (la selectia clasei, in chat) si le pune la loc cand vrea, deci ma iau dupa ce e acum in memorie
  bool did = false; for (auto& p : P) { bool orig = !memcmp((void*)p.at, p.old, p.n), ours = !memcmp((void*)p.at, p.neu, p.n); if (on ? !orig : !(p.on && ours)) { if (!on) p.on = false; else if (!ours) { static int said; if (said++ < 4) lg("mouse: codul de la %lX e altul (%02X %02X), il las asa", p.at, *(BYTE*)p.at, *(BYTE*)(p.at + 1)); } continue; }
    DWORD o; VirtualProtect((void*)p.at, p.n, PAGE_EXECUTE_READWRITE, &o); memcpy((void*)p.at, on ? p.neu : p.old, p.n); VirtualProtect((void*)p.at, p.n, o, &o); FlushInstructionCache(GetCurrentProcess(), (void*)p.at, p.n); p.on = on; did = true; }
  if (again && !did) return; if (again) lg("mouse: blocat din nou pentru pagina");
  memset((void*)0xB73418, 0, 20); // nu lasa butoane apasate
  ((void(__cdecl*)())0x541BD0)(); // CPad::ClearMouseHistory
#endif
}
static void nopCall(DWORD at, int n, bool on, BYTE* old, bool& off) { // scoate / pune la loc un apel de desen din HUD-ul GTA
#ifndef TEST
  BYTE* c = (BYTE*)at; if (on != off) return; DWORD k; if (!on) { if (c[0] != 0xE8) { static int said; if (said++ < 3) lg("HUD-ul GTA: cod schimbat la %lX (%02X)", at, c[0]); return; } memcpy(old, c, n); } VirtualProtect(c, n, PAGE_EXECUTE_READWRITE, &k); if (on) memcpy(c, old, n); else memset(c, 0x90, n); VirtualProtect(c, n, k, &k); FlushInstructionCache(GetCurrentProcess(), c, n); off = !on;
#endif
}
static void gtaHud(bool on) { static BYTE o[10]; static bool off; nopCall(0x58FBD6, 10, on, o, off); } // viata, bani, ceas, arma, stele
static void gtaRadar(bool on) { static BYTE o[5]; static bool off; nopCall(0x58FC53, 5, on, o, off); }
static void gtaName(bool on) { static BYTE o[5]; static bool off; nopCall(0x58FBE9, 5, on, o, off); }

// Direct3D pune procesorul pe calcule cu precizie mica, iar scripturile (Lua) au nevoie de cea mare: o schimb doar cat ruleaza ele
struct Fpu { unsigned short o; Fpu() { __asm__ __volatile__("fnstcw %0" : "=m"(o)); unsigned short n = 0x027F; __asm__ __volatile__("fldcw %0" : : "m"(n)); } ~Fpu() { __asm__ __volatile__("fldcw %0" : : "m"(o)); } };
// ---- mouse si taste catre pagini
static void push(LONG t, LONG x, LONG y, LONG w, LONG l) { if (!S || S->inW - S->inR >= 500) return; LONG m = 0; if (GetKeyState(VK_SHIFT) < 0) m |= 2; if (GetKeyState(VK_CONTROL) < 0) m |= 4; if (GetKeyState(VK_MENU) < 0) m |= 8; if (GetAsyncKeyState(VK_LBUTTON) < 0) m |= 16; if (l & 0x40000000 && t == EV_KEYDOWN) m |= 1 << 13; ZxEv e = { t, x, y, w, l, m }; S->in[S->inW & 511] = e; InterlockedIncrement(&S->inW); }
static std::deque<std::string> jsq; static void pump() { while (S && !jsq.empty() && S->jsW - S->jsR < 64) { strcpy(S->js[S->jsW & 63], jsq.front().c_str()); InterlockedIncrement(&S->jsW); jsq.pop_front(); } }
static void js(const std::string& id, const std::string& code) { if (!S || jsq.size() > 4000) return; std::string m = id + "\n" + code; for (size_t i = 0; i < m.size() || !i; i += 8000) jsq.push_back((i + 8000 >= m.size() ? "E" : "M") + m.substr(i, 8000)); pump(); }
static int mx, my; static bool wmMouse, dn[2]; static int bw, bh;
static void click(int i, bool d) { static DWORD tc; static int cnt, cx, cy; if (d == dn[i]) return; dn[i] = d; if (d) { DWORD t = GetTickCount(); cnt = t - tc < 400 && abs(cx - mx) < 5 && abs(cy - my) < 5 ? cnt % 3 + 1 : 1; tc = t; cx = mx; cy = my; } push(d ? EV_DOWN : EV_UP, mx, my, i, cnt); if (lua) { lua->key(i ? "mouse2" : "mouse1", d, false); lua->click(i ? "right" : "left", d, mx, my); } }
static void moveTo(int x, int y) { RECT r; if (!GetClientRect(wnd, &r) || r.right < 1 || r.bottom < 1) return; x = x * bw / r.right; y = y * bh / r.bottom; x = x < 0 ? 0 : x >= bw ? bw - 1 : x; y = y < 0 ? 0 : y >= bh ? bh - 1 : y; if (x != mx || y != my) { mx = x; my = y; push(EV_MOVE, x, y, 0, 0); if (lua) lua->move(x, y); } }
struct KN { int vk; const char* n; }; static const KN KEYS[] = { { VK_ESCAPE, "escape" }, { VK_RETURN, "enter" }, { VK_SPACE, "space" }, { VK_TAB, "tab" }, { VK_BACK, "backspace" }, { VK_LSHIFT, "lshift" }, { VK_RSHIFT, "rshift" }, { VK_LCONTROL, "lctrl" }, { VK_RCONTROL, "rctrl" }, { VK_LMENU, "lalt" }, { VK_RMENU, "ralt" }, { VK_UP, "arrow_u" }, { VK_DOWN, "arrow_d" }, { VK_LEFT, "arrow_l" }, { VK_RIGHT, "arrow_r" }, { VK_PRIOR, "pgup" }, { VK_NEXT, "pgdn" }, { VK_HOME, "home" }, { VK_END, "end" }, { VK_INSERT, "insert" }, { VK_DELETE, "delete" }, { VK_CAPITAL, "capslock" }, { VK_PAUSE, "pause" }, { VK_ADD, "num_add" }, { VK_SUBTRACT, "num_sub" }, { VK_MULTIPLY, "num_mul" }, { VK_DIVIDE, "num_div" }, { VK_DECIMAL, "num_dec" }, { VK_OEM_3, "`" }, { VK_OEM_MINUS, "-" }, { VK_OEM_PLUS, "=" }, { VK_OEM_4, "[" }, { VK_OEM_6, "]" }, { VK_OEM_5, "\\" }, { VK_OEM_1, ";" }, { VK_OEM_7, "'" }, { VK_OEM_COMMA, "," }, { VK_OEM_PERIOD, "." }, { VK_OEM_2, "/" }, { VK_LBUTTON, "mouse1" }, { VK_RBUTTON, "mouse2" }, { VK_MBUTTON, "mouse3" } };
static std::string keyName(int vk, LPARAM l) { bool ext = (l >> 24) & 1; if (vk == VK_SHIFT) vk = ((l >> 16) & 255) == 0x36 ? VK_RSHIFT : VK_LSHIFT; if (vk == VK_CONTROL) vk = ext ? VK_RCONTROL : VK_LCONTROL; if (vk == VK_MENU) vk = ext ? VK_RMENU : VK_LMENU; if (vk == VK_RETURN && ext) return "num_enter"; if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, (char)tolower(vk)); if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "num_" + std::to_string(vk - VK_NUMPAD0); if (vk >= VK_F1 && vk <= VK_F12) return "f" + std::to_string(vk - VK_F1 + 1); for (auto& k : KEYS) if (k.vk == vk) return k.n; return ""; }
static int keyVk(const std::string& n) { if (n.size() == 1 && ((n[0] >= 'a' && n[0] <= 'z') || (n[0] >= '0' && n[0] <= '9'))) return toupper(n[0]); if (n.size() == 5 && n.rfind("num_", 0) == 0 && isdigit(n[4])) return VK_NUMPAD0 + n[4] - '0'; if (n[0] == 'f' && n.size() < 4 && n.size() > 1) return VK_F1 + atoi(n.c_str() + 1) - 1; for (auto& k : KEYS) if (n == k.n) return k.vk; return 0; }
static bool joined; // scripturile au pornit: tastele chatului si tabelului SA-MP sunt ale noastre
static bool ours(WPARAM w) { return joined && (w == 'T' || w == VK_OEM_3 || w == VK_F6 || w == VK_TAB || w == VK_F7 || w == VK_F5 || w == VK_F10); }
static void liveVideo(); static const UINT WM_VIDEO = WM_APP + 0x5A;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_VIDEO) { liveVideo(); return 0; }
  Fpu fpu; static bool eat[256]; static bool eatChar;
  if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN || m == WM_KEYUP || m == WM_SYSKEYUP) { bool d = m == WM_KEYDOWN || m == WM_SYSKEYDOWN; bool rep = d && (l & 0x40000000); bool was = shown; eatChar = false; bool stop = false;
    if (lua && w < 256) { std::string k = keyName((int)w, l); if (!k.empty() && !rep) stop = lua->key(k.c_str(), d, false); if (d && !rep) eat[w] = stop || ours(w); if (!d && eat[w]) { eat[w] = false; stop = true; } if (d && rep && eat[w]) stop = true; }
    if (d && (stop || (shown && !was))) eatChar = true; // litera care a deschis pagina nu se scrie in ea
    if (was || shown) { if (!stop) push(d ? EV_KEYDOWN : EV_KEYUP, 0, 0, w, l); if (d) { if (m == WM_SYSKEYDOWN && w == VK_F4) return CallWindowProcA(oldProc, h, m, w, l); return 0; } return ours(w) || w == VK_ESCAPE ? 0 : CallWindowProcA(oldProc, h, m, w, l); }
    if (stop || ours(w)) return 0; }
  if (m == WM_CHAR) { if (eatChar) { eatChar = false; return 0; } if (!shown && joined && (w == 't' || w == 'T' || w == '`' || w == '~' || w == '\t')) return 0; }
  if (m == WM_MOUSEWHEEL && lua) lua->key((short)HIWORD(w) > 0 ? "mouse_wheel_up" : "mouse_wheel_down", true, false);
  if (shown) switch (m) {
    case WM_CHAR: { wchar_t c = (wchar_t)w; if (!IsWindowUnicode(h)) { char a = (char)w; MultiByteToWideChar(CP_ACP, 0, &a, 1, &c, 1); } push(EV_CHAR, 0, 0, c, l); return 0; }
    case WM_MOUSEWHEEL: push(EV_WHEEL, mx, my, (short)HIWORD(w), 0); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP: wmMouse = true; moveTo((short)LOWORD(l), (short)HIWORD(l)); click(m == WM_RBUTTONDOWN || m == WM_RBUTTONUP, m != WM_LBUTTONUP && m != WM_RBUTTONUP); return 0;
    case WM_MOUSEMOVE: case WM_MBUTTONDOWN: case WM_MBUTTONUP: return 0;
    case WM_SETCURSOR: SetCursor(0); return TRUE; }
  else if (lua) switch (m) { case WM_LBUTTONDOWN: lua->key("mouse1", true, false); break; case WM_LBUTTONUP: lua->key("mouse1", false, false); break; case WM_RBUTTONDOWN: lua->key("mouse2", true, false); break; case WM_RBUTTONUP: lua->key("mouse2", false, false); break; }
  return CallWindowProcA(oldProc, h, m, w, l);
}
static void show(bool on) { if (on == shown || !S) return; shown = on; lockMouse(on); dn[0] = dn[1] = false; }
static bool start(int w, int h) {
  char n[64], b[MAX_PATH * 2]; sprintf(n, "ZenvixUI_%lu", GetCurrentProcessId()); DWORD size = sizeof(ZxShm) + w * h * 4;
  HANDLE map = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, size, n); S = map ? (ZxShm*)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 0) : 0; if (!S) { lg("nu pot face memoria comuna (%lu)", GetLastError()); return false; }
  S->w = w; S->h = h; S->magic = ZX_MAGIC; S->visible = 1; mtx = CreateMutexA(0, 0, (std::string(n) + "_m").c_str());
  char cef[MAX_PATH]; sprintf(cef, "%s\\cef", dir);
#ifndef TEST
  if (GetFileAttributesA((std::string(cef) + "\\libcef.dll").c_str()) == INVALID_FILE_ATTRIBUTES) { lg("nu gasesc browserul in %s", cef); return false; }
#endif
  std::string d = dir, page = "file:///" + d + "/ui/host.html"; for (char& c : page) if (c == '\\') c = '/';
  SetEnvironmentVariableA("ZX_CEF", cef); SetEnvironmentVariableA("ZX_SHM", n); SetEnvironmentVariableA("ZX_PAGE", page.c_str()); sprintf(b, "%lu", GetCurrentProcessId()); SetEnvironmentVariableA("ZX_PID", b); SetEnvironmentVariableA("ZX_LOG", (d + "\\logs\\cef.log").c_str());
  STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi; std::string exe = d + "\\ZenvixUI.exe"; std::string cmd = "\"" + exe + "\"";
  if (!CreateProcessA(exe.c_str(), &cmd[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, d.c_str(), &si, &pi)) { lg("nu porneste %s (%lu)", exe.c_str(), GetLastError()); return false; }
  CloseHandle(pi.hThread); ui = pi.hProcess; lg("browser pornit, %dx%d", w, h); return true;
}
static std::string arg(const char* k) { std::string c = GetCommandLineA(); size_t i = c.find(std::string(" -") + k + " "); if (i == std::string::npos) return ""; std::string r; for (i += 4; i < c.size() && r.size() < 64 && c[i] != ' '; i++) if (c[i] != '"') r += c[i]; return r; }

// ===================== desenul (texte, imagini, forme) =====================
static int BW = 1280, BH = 720, AW, AH; // BW x BH = cat crede interfata ca e ecranul; AW x AH = cat e acum
static float KX = 1, KY = 1; template <class T> static void fit(T* v, int n) { if (KX != 1 || KY != 1) for (int i = 0; i < n; i++) { v[i].x = (v[i].x + .5f) * KX - .5f; v[i].y = (v[i].y + .5f) * KY - .5f; } }
struct Vx { float x, y, z, r; DWORD c; float u, v; }; struct Vc { float x, y, z, r; DWORD c; };
static IDirect3DTexture9 *tex, *clean; static IDirect3DSurface9* cleanS; static LONG last = -1; static IDirect3DStateBlock9* keep; static IDirect3DDevice9* DV;
static std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), s.size(), 0, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), s.size(), &w[0], n); return w; }
struct Font { std::wstring face; float size; bool bold; std::map<int, HFONT> h; }; static std::vector<Font> fonts(1); static HDC dc; static std::map<std::string, std::wstring> ttf;
static std::string respath(const std::string& f) { return f.find("..") != std::string::npos ? "" : std::string(dir) + "\\assets\\" + f; }
static bool readFile(const std::string& f, std::string& o) { FILE* i = fopen(f.c_str(), "rb"); if (!i) return false; char b[65536]; size_t n; o.clear(); while ((n = fread(b, 1, sizeof b, i)) > 0) o.append(b, n); fclose(i); return true; }
static std::wstring ttfName(const std::string& p) { // numele fontului, din tabelul "name"
  auto i = ttf.find(p); if (i != ttf.end()) return i->second; std::string d; std::wstring r; if (readFile(p, d) && d.size() > 12) { auto u16 = [&](size_t o) { return o + 1 < d.size() ? (BYTE)d[o] << 8 | (BYTE)d[o + 1] : 0; }; auto u32 = [&](size_t o) { return (size_t)u16(o) << 16 | u16(o + 2); }; int nt = u16(4); for (int k = 0; k < nt; k++) { size_t t = 12 + k * 16; if (d.compare(t, 4, "name")) continue; size_t o = u32(t + 8); int c = u16(o + 2); size_t so = o + u16(o + 4); for (int q = 0; q < c; q++) { size_t e = o + 6 + q * 12; if (u16(e) == 3 && u16(e + 6) == 1) { r.clear(); int len = u16(e + 8); size_t a = so + u16(e + 10); for (int z = 0; z < len; z += 2) r += (wchar_t)u16(a + z); if (u16(e + 4) == 0x409) break; } } } AddFontResourceExA(p.c_str(), FR_PRIVATE, 0); } return ttf[p] = r; }
static HFONT fontAt(int f, float scale, int& px) { if (f < 1 || f >= (int)fonts.size()) f = 1; Font& F = fonts[f]; px = (int)(F.size * scale + .5f); if (px < 6) px = 6; if (px > 300) px = 300; HFONT& h = F.h[px]; if (!h) h = CreateFontW(px, 0, 0, 0, F.bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, F.face.c_str()); return h; }
struct TT { IDirect3DTexture9* t = 0; int w = 0, h = 0, tw = 0, th = 0; DWORD used = 0; }; static std::map<std::string, TT> texts; static std::map<std::string, TT> images; static ULONG_PTR gdi;
static int p2(int v) { int r = 1; while (r < v) r *= 2; return r; }
static TT* text(IDirect3DDevice9* d, const DCmd& c) { // un text = o textura, tinuta cat e folosita
  bool wrap = c.b1; int bwid = wrap ? (int)(c.a[2] - c.a[0]) : 0; if (bwid < 8) { bwid = 0; wrap = false; } char k[64]; sprintf(k, "%d|%d|%d|%d|", c.i, (int)(c.a[4] * 100), bwid, (int)c.a[5]); std::string key = k + c.s; TT& q = texts[key]; q.used = GetTickCount(); if (q.t || q.w < 0) return q.w < 0 ? 0 : &q;
  if (!dc) dc = CreateCompatibleDC(0); int px; HFONT f = fontAt(c.i, c.a[4], px); HGDIOBJ of = SelectObject(dc, f); std::wstring w = wide(c.s); UINT fl = DT_NOPREFIX | DT_NOCLIP | (wrap ? DT_WORDBREAK : 0) | (c.a[5] == 1 ? DT_CENTER : c.a[5] == 2 ? DT_RIGHT : 0); RECT r = { 0, 0, wrap ? bwid : 4000, 4000 }; DrawTextW(dc, w.c_str(), w.size(), &r, (fl & ~(DT_CENTER | DT_RIGHT)) | DT_CALCRECT); int W = (wrap ? bwid : r.right) + 4, H = r.bottom + 4; if (W > 2048) W = 2048; if (H > 2048) H = 2048; if (r.right < 1 || r.bottom < 1) { q.w = -1; SelectObject(dc, of); return 0; }
  BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB }; DWORD* bits = 0; HBITMAP bm = CreateDIBSection(dc, &bi, 0, (void**)&bits, 0, 0); if (!bm) { SelectObject(dc, of); return 0; } HGDIOBJ ob = SelectObject(dc, bm); memset(bits, 0, W * H * 4); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, 0xFFFFFF); RECT z = { 2, 2, W - 2, H - 2 }; DrawTextW(dc, w.c_str(), w.size(), &z, fl); GdiFlush();
  int tw = p2(W), th = p2(H); if (SUCCEEDED(d->CreateTexture(tw, th, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &q.t, 0))) { D3DLOCKED_RECT lr; if (SUCCEEDED(q.t->LockRect(0, &lr, 0, 0))) { for (int y = 0; y < th; y++) { DWORD* o = (DWORD*)((char*)lr.pBits + y * lr.Pitch); for (int x = 0; x < tw; x++) o[x] = y < H && x < W ? ((bits[y * W + x] >> 8 & 255) << 24) | 0xFFFFFF : 0xFFFFFF; } q.t->UnlockRect(0); } q.w = W; q.h = H; q.tw = tw; q.th = th; } else q.t = 0;
  SelectObject(dc, ob); SelectObject(dc, of); DeleteObject(bm); return q.t ? &q : 0; }
static void textSize(const std::string& s, float scale, int f, float& w, float& h) { if (!dc) dc = CreateCompatibleDC(0); int px; HGDIOBJ of = SelectObject(dc, fontAt(f, scale, px)); std::wstring u = wide(s); RECT r = { 0, 0, 4000, 4000 }; DrawTextW(dc, u.c_str(), u.size(), &r, DT_NOPREFIX | DT_CALCRECT); SelectObject(dc, of); w = (float)r.right; h = (float)r.bottom; }
static TT* image(IDirect3DDevice9* d, const std::string& path) {
  TT& q = images[path]; if (q.t || q.w < 0) return q.w < 0 ? 0 : &q; q.w = -1; if (!d) return 0; if (!gdi) { Gdiplus::GdiplusStartupInput in; Gdiplus::GdiplusStartup(&gdi, &in, 0); } Gdiplus::Bitmap b(wide(path).c_str()); if (b.GetLastStatus() != Gdiplus::Ok) { lg("imagine lipsa: %s", path.c_str()); return 0; }
  int W = b.GetWidth(), H = b.GetHeight(); Gdiplus::Rect r(0, 0, W, H); Gdiplus::BitmapData bd; if (b.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok) return 0; if (SUCCEEDED(d->CreateTexture(W, H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &q.t, 0))) { D3DLOCKED_RECT lr; if (SUCCEEDED(q.t->LockRect(0, &lr, 0, 0))) { for (int y = 0; y < H; y++) memcpy((char*)lr.pBits + y * lr.Pitch, (char*)bd.Scan0 + y * bd.Stride, W * 4); q.t->UnlockRect(0); } q.w = q.tw = W; q.h = q.th = H; } else q.t = 0; b.UnlockBits(&bd); return q.t ? &q : 0; }
struct RT { IDirect3DTexture9* t; int w, h; }; static std::map<int, RT> rts; static int rtn;
static void quad(IDirect3DDevice9* d, IDirect3DBaseTexture9* t, float x, float y, float w, float h, DWORD c, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, float rot = 0, float ox = 0, float oy = 0) { x -= .5f; y -= .5f; Vx a[4] = { { x, y, 0, 1, c, u0, v0 }, { x + w, y, 0, 1, c, u1, v0 }, { x, y + h, 0, 1, c, u0, v1 }, { x + w, y + h, 0, 1, c, u1, v1 } }; if (rot) { float r = rot / 57.2957795f, s = sinf(r), k = cosf(r), cx = x + w / 2 + ox, cy = y + h / 2 + oy; for (auto& p : a) { float dx = p.x - cx, dy = p.y - cy; p.x = cx + dx * k - dy * s; p.y = cy + dx * s + dy * k; } }
  d->SetTexture(0, t); d->SetTextureStageState(0, D3DTSS_COLOROP, t ? D3DTOP_MODULATE : D3DTOP_SELECTARG2); d->SetTextureStageState(0, D3DTSS_ALPHAOP, t ? D3DTOP_MODULATE : D3DTOP_SELECTARG2); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1); fit(a, 4); d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, a, sizeof(Vx)); }
static void plain(IDirect3DDevice9* d) { d->SetTexture(0, 0); d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2); d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE); }
static void list(IDirect3DDevice9* d, const std::vector<DCmd>& L, IDirect3DSurface9* bb, int W, int H) { // ce au cerut scripturile
  auto target = [&](IDirect3DSurface9* s, int w, int h) { KX = s == bb ? (float)W / BW : 1; KY = s == bb ? (float)H / BH : 1; d->SetRenderTarget(0, s); D3DVIEWPORT9 v = { 0, 0, (DWORD)w, (DWORD)h, 0, 1 }; d->SetViewport(&v); };
  target(bb, W, H);
  for (auto& c : L) switch (c.t) {
    case 'r': quad(d, 0, c.a[0], c.a[1], c.a[2], c.a[3], c.c); break;
    case 'l': { float dx = c.a[2] - c.a[0], dy = c.a[3] - c.a[1], n = sqrtf(dx * dx + dy * dy); if (n < .01f) break; float k = (c.a[4] < 1 ? 1 : c.a[4]) / 2 / n, px = -dy * k, py = dx * k; Vc v[4] = { { c.a[0] + px, c.a[1] + py, 0, 1, c.c }, { c.a[0] - px, c.a[1] - py, 0, 1, c.c }, { c.a[2] + px, c.a[3] + py, 0, 1, c.c }, { c.a[2] - px, c.a[3] - py, 0, 1, c.c } }; plain(d); fit(v, 4); d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(Vc)); break; }
    case 'o': { int n = c.i > 128 ? 128 : c.i; std::vector<Vc> v; v.push_back({ c.a[0], c.a[1], 0, 1, c.c2 }); for (int i = 0; i <= n; i++) { float a = (c.a[3] + (c.a[4] - c.a[3]) * i / n) / 57.2957795f; v.push_back({ c.a[0] + cosf(a) * c.a[2], c.a[1] + sinf(a) * c.a[2], 0, 1, c.c }); } plain(d); fit(&v[0], (int)v.size()); d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, n, &v[0], sizeof(Vc)); break; }
    case 'p': { std::vector<Vc> v; for (size_t i = 0; i + 2 < c.v.size(); i += 3) { DWORD k; memcpy(&k, &c.v[i + 2], 4); v.push_back({ c.v[i], c.v[i + 1], 0, 1, k }); } int n = v.size(); int pr = c.i == 4 ? n / 3 : c.i == 5 || c.i == 6 ? n - 2 : c.i == 2 ? n / 2 : n - 1; if (pr > 0) { plain(d); fit(&v[0], n); d->DrawPrimitiveUP((D3DPRIMITIVETYPE)c.i, pr, &v[0], sizeof(Vc)); } break; }
    case 'i': { IDirect3DBaseTexture9* t = 0; int w = 1, h = 1; if (c.s[0] == '@') { auto i = rts.find(atoi(c.s.c_str() + 1)); if (i == rts.end()) break; float cx = c.a[0] + c.a[2] / 2, cy = c.a[1] + c.a[3] / 2, rx = c.a[2] / 2 - 1, ry = c.a[3] / 2 - 1; std::vector<Vx> f; f.push_back({ cx, cy, 0, 1, c.c, .5f, .5f }); for (int k = 0; k <= 96; k++) { float a = k / 96.f * 6.2831853f; f.push_back({ cx + cosf(a) * rx, cy + sinf(a) * ry, 0, 1, c.c, .5f + cosf(a) * .495f, .5f + sinf(a) * .495f }); } d->SetTexture(0, i->second.t); d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE); d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1); fit(&f[0], (int)f.size()); d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 96, &f[0], sizeof(Vx)); break; } if (c.s[0] == '#') { auto i = rts.find(atoi(c.s.c_str() + 1)); if (i == rts.end()) break; t = i->second.t; w = i->second.w; h = i->second.h; } else { TT* q = image(d, respath(c.s)); if (!q) break; t = q->t; w = q->w; h = q->h; } d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR); if (c.b1) quad(d, t, c.a[0], c.a[1], c.a[2], c.a[3], c.c, c.a[7] / w, c.a[8] / h, (c.a[7] + c.a[9]) / w, (c.a[8] + c.a[10]) / h, c.a[4], c.a[5], c.a[6]); else quad(d, t, c.a[0], c.a[1], c.a[2], c.a[3], c.c, 0, 0, 1, 1, c.a[4], c.a[5], c.a[6]); d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT); break; }
    case 'x': { TT* q = text(d, c); if (!q) break; float x = c.a[0], y = c.a[1], w = c.a[2] - c.a[0], h = c.a[3] - c.a[1]; int tw = q->w - 4, th = q->h - 4; if (!(c.b1 && w >= 8)) x += c.a[5] == 1 ? (w - tw) / 2 : c.a[5] == 2 ? w - tw : 0; y += c.a[6] == 1 ? (h - th) / 2 : c.a[6] == 2 ? h - th : 0; if (KX != 1 || KY != 1) { d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR); } quad(d, q->t, floorf(x) - 2, floorf(y) - 2, (float)q->w, (float)q->h, c.c, 0, 0, (float)q->w / q->tw, (float)q->h / q->th); break; }
    case 't': { if (!c.i) { target(bb, W, H); break; } auto i = rts.find(c.i); if (i == rts.end()) break; IDirect3DSurface9* s = 0; if (SUCCEEDED(i->second.t->GetSurfaceLevel(0, &s))) { target(s, i->second.w, i->second.h); if (c.b1) d->Clear(0, 0, D3DCLEAR_TARGET, 0, 1, 0); s->Release(); } break; } }
  target(bb, W, H); KX = KY = 1;
  static DWORD sweep; DWORD n = GetTickCount(); if (n - sweep > 2000) { sweep = n; for (auto i = texts.begin(); i != texts.end();) if (n - i->second.used > 3000) { if (i->second.t) i->second.t->Release(); i = texts.erase(i); } else ++i; } }

// Functiile jocului sunt incercate cu grija: inainte de prima folosire las un semn pe disc si il sterg dupa cateva secunde.
// Daca jocul a picat intre timp, la urmatoarea pornire functia aceea ramane oprita, iar restul merge.
static volatile bool crashed;
struct Probe { const char* n; int st = 0; DWORD t = 0; Probe(const char* a); std::string f() { return std::string(dir) + "\\logs\\incerc-" + n + ".txt"; }
  bool go() { if (st == 2) return true; if (st == 3) return false; if (!st) { if (GetFileAttributesA(f().c_str()) != INVALID_FILE_ATTRIBUTES) { st = 3; lg("functia '%s' ramane oprita (sterge incerc-%s.txt ca sa o mai incerc)", n, n); return false; } FILE* o = fopen(f().c_str(), "w"); if (o) { fputs("daca jocul a picat, functia asta e oprita la urmatoarea pornire. Sterge fisierul ca sa o mai incerci.", o); fclose(o); } t = GetTickCount(); st = 1; lg("prima folosire: %s", n); } return true; }
  void end() { if (st == 1) { DeleteFileA(f().c_str()); st = 2; } } };
static std::vector<Probe*>& probes() { static std::vector<Probe*> v; return v; }
Probe::Probe(const char* a) : n(a) { probes().push_back(this); }
static DWORD inGame; static void probeTick() { if (state() != 9) inGame = 0; else if (!inGame) inGame = GetTickCount(); for (auto p : probes()) if (p->st == 1 && GetTickCount() - p->t > 2500 && (strcmp(p->n, "iarna") || (inGame && GetTickCount() - inGame > 15000))) p->end(); }
static Probe pW2s("ecran"), pCam("camera"), pLos("raze"), pGround("pamant"), pPos("pozitie"), pMark("semne"), pSound("sunet"), pPal("culori"), pHand("condus"), pEarly("incarcare"), pSet("setari"), pPost("efecte"), pRes("rezolutie"), pWin("fereastra"), pKeys("taste"), pSky("cer"), pWinter("iarna");
// ===================== platforma pentru scripturi =====================
static std::string privDir() { static std::string d; if (d.empty()) { char b[MAX_PATH]; GetEnvironmentVariableA("LOCALAPPDATA", b, MAX_PATH); d = std::string(b) + "\\Zenvix"; CreateDirectoryA(d.c_str(), 0); d += "\\samp"; CreateDirectoryA(d.c_str(), 0); } return d; }
static std::string privFile(std::string f) { for (char& c : f) if (!isalnum((BYTE)c) && c != '.' && c != '-' && c != '_') c = '~'; return privDir() + "\\" + f; }

static DWORD WINAPI bye(void*) { Sleep(3000); for (auto p : probes()) p->end(); TerminateProcess(GetCurrentProcess(), 0); return 0; }
struct Game : Plat {
  double now() override { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return floor((double)t.QuadPart * 1000 / f.QuadPart); }
  void log(const std::string& s, int l) override { lg("%s%s", l == 1 ? "EROARE " : "", s.c_str()); } void screen(int& w, int& h) override { w = BW; h = BH; }
  bool readRes(const std::string& f, std::string& o) override { return readFile(respath(f), o); }
  // setarile si cheia de login: criptate de Windows, merg doar pe contul de Windows al jucatorului
  bool readPriv(const std::string& f, std::string& o) override { std::string r; if (!readFile(privFile(f), r) || r.empty()) return false; DATA_BLOB i = { (DWORD)r.size(), (BYTE*)r.data() }, q; if (!CryptUnprotectData(&i, 0, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &q)) return false; o.assign((char*)q.pbData, q.cbData); LocalFree(q.pbData); return true; }
  bool writePriv(const std::string& f, const std::string& d) override { DATA_BLOB i = { (DWORD)d.size(), (BYTE*)d.data() }, q; if (!CryptProtectData(&i, 0, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &q)) return false; FILE* o = fopen(privFile(f).c_str(), "wb"); if (o) { fwrite(q.pbData, 1, q.cbData, o); fclose(o); } LocalFree(q.pbData); return o != 0; }
  bool delPriv(const std::string& f) override { return DeleteFileA(privFile(f).c_str()) != 0; }
  void send(const std::string& l) override { net.send(l); } void js(const std::string& b, const std::string& c) override { ::js(b, c); }
  void browser(const std::string& b, const std::string& op, const std::vector<std::string>& a) override { std::string c = "zx.b('" + b + "','" + op + "'"; for (auto& x : a) { c += ",'"; for (char k : x) if (k != '\'' && k != '\\') c += k; c += "'"; } ::js("", c + ")"); }
  void modal(bool on, bool in) override { typing = in; show(on); } void cursor(int& x, int& y) override { x = mx; y = my; } bool key(const std::string& n) override { int v = keyVk(n); return v && GetForegroundWindow() == wnd && GetAsyncKeyState(v) < 0; }
  GState state() override { return G::state(); } bool w2s(float x, float y, float z, float* o) override { if (!pW2s.go() || !G::w2s(x, y, z, o)) return false; if (AW > 0 && AH > 0) { o[0] = o[0] * BW / AW; o[1] = o[1] * BH / AH; } return true; } void s2w(float x, float y, float d, float* o) override { o[0] = o[1] = o[2] = 0; if (pW2s.go()) G::s2w(AW > 0 ? x * AW / BW : x, AH > 0 ? y * AH / BH : y, d, o); } void cam(float* o) override { G::cam(o); } void setcam(const float* c) override { if (pCam.go()) G::setcam(c); } void camback() override { if (pCam.go()) G::camback(); }
  bool los(const float* a, bool b, bool c, bool p, bool o, float* r) override { return pLos.go() && G::los(a, b, c, p, o, r); } float ground(float x, float y, float z) override { return pGround.go() ? G::ground(x, y, z) : z; } void setpos(float x, float y, float z) override { if (pPos.go()) G::setpos(x, y, z); } void setrot(float r) override { if (pPos.go()) G::setrot(r); } void setvel(float x, float y, float z) override { if (pPos.go()) G::setvel(x, y, z); }
  void marker(int id, int t, float x, float y, float z, float s, int r, int g, int b, int a) override { static int off = -1; if (off < 0) off = GetFileAttributesA((std::string(dir) + "\\logs\\fara-semne.txt").c_str()) != INVALID_FILE_ATTRIBUTES; if (!off && pMark.go()) G::marker(id, t, x, y, z, s, r, g, b, a); }
  std::string setget() override { return Set::json(BW, BH); } int setput(const std::string& k, const std::string& v) override { if (k == "winter" && v == "true" && !Set::on("winterhd", false)) DeleteFileA(pWinter.f().c_str()); return pSet.go() ? Set::put(k, v) : 0; } void setsave() override { Set::save(); }
  void post(const float* a) override { Set::pon = a != 0; if (a) memcpy(Set::P, a, sizeof Set::P); }
  std::string keys(const std::string& c) override { return pKeys.go() ? Set::keys(c) : ""; } bool bind(const std::string& c, const std::string& k) override { return pKeys.go() && Set::bind(c, k); }
  void quit() override { static bool once; if (once) return; once = true; Set::save(); lg("iesire din meniu"); PostMessageA(wnd, WM_CLOSE, 0, 0); CloseHandle(CreateThread(0, 0, bye, 0, 0, 0)); }
  void sound(int n) override { if (pSound.go()) G::sound(n); } void palette(int i, int k) override { if (pPal.go()) G::palette(i, k); } void handling(int m, lua_State* L, int t) override { if (pHand.go()) G::handling(m, L, t); } void preview(int v, const int* c) override { G::preview(v, c); }
  int font(const std::string& f, float s, bool b, bool file) override { Font n; n.size = s; n.bold = b; if (file) { n.face = ttfName(respath(f)); if (n.face.empty()) n.face = L"Arial"; } else n.face = wide(f); fonts.push_back(n); return fonts.size() - 1; } void textsize(const std::string& t, float s, int f, float& w, float& h) override { textSize(t, s, f, w, h); }
  void imgsize(const std::string& f, int& w, int& h) override { TT* q = image(DV, respath(f)); if (q) { w = q->w; h = q->h; } }
  int rtnew(int w, int h, bool) override { if (!DV || w < 1 || h < 1 || w > 4096 || h > 4096) return 0; RT r = { 0, w, h }; if (FAILED(DV->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &r.t, 0))) return 0; rts[++rtn] = r; return rtn; } void rtdel(int i) override { auto k = rts.find(i); if (k != rts.end()) { k->second.t->Release(); rts.erase(k); } }
  void hud(bool radar, bool rest, bool name) override { gtaRadar(radar); gtaHud(rest); gtaName(name); } void spawned() override { gtaHud(false); }
} static plat;

// ===================== mersul programului =====================
static int step; static DWORD tState, tNet, tJoin; static bool loadDone, haveClean; static std::string host_; static int port_;
static void input(int w, int h) { POINT p; bw = w; bh = h; if (GetForegroundWindow() != wnd) return; if (GetCursorPos(&p) && ScreenToClient(wnd, &p)) moveTo(p.x, p.y); if (!wmMouse) for (int i = 0; i < 2; i++) click(i, GetAsyncKeyState(i ? VK_RBUTTON : VK_LBUTTON) < 0); }
static void messages() { // pagina -> scripturi
  pump(); int n = 0; while (S->outR != S->outW && n++ < 64) { std::string m = S->out[S->outR & 31]; SecureZeroMemory(S->out[S->outR & 31], 16384); InterlockedIncrement(&S->outR); size_t k = m.find('|'); if (k == std::string::npos) continue; std::string b = m.substr(0, k); if (!loadDone && b == "b1" && m.find("__ready") != std::string::npos) { loadDone = true; js("", "zx.done()"); lg("login pe ecran"); } if (lua) lua->page(b, m.substr(k + 1)); } }
static void connect(double dt) { // legatura cu serverul; daca pica, o reia
  static bool on; if (state() != 9 || !samp()) { tState = 0; return; } if (!tState) tState = GetTickCount(); if (GetTickCount() - tState < 700) return;
  if (!on) { on = true; tJoin = GetTickCount(); joined = false; host_ = arg("h"); port_ = atoi(arg("p").c_str()); if (host_.empty()) host_ = "127.0.0.1"; if (!port_) port_ = 7777; if (pSet.go()) Set::apply(""); if (pKeys.go()) Set::allkeys(); lua = new CLua; lg("pornesc scripturile"); if (!lua->start(&plat)) { lg("scripturile nu pornesc"); } net.start(host_, port_ + 1, "HELLO " + arg("n") + "\n"); lg("server %s:%d, nume %s", host_.c_str(), port_, arg("n").c_str()); js("", "zx.load(60,'Te conectez la server\\u2026')"); }
  for (auto& l : net.take()) { if (l[0] == 'G') { joined = true; lg("intrat pe server"); } if (lua) lua->net(l); }
  if (net.lost && GetTickCount() - tNet > 1500) { tNet = GetTickCount(); net.lost = 0; if (joined) { lg("legatura cu serverul s-a pierdut"); joined = false; show(false); CLua* o = lua; lua = 0; if (o) { lua_close(o->L); delete o; } js("", "location.reload()"); loadDone = false; on = false; return; } net.start(host_, port_ + 1, "HELLO " + arg("n") + "\n"); if (GetTickCount() - tJoin > 40000) js("", "zx.load(60,'Serverul nu r\\u0103spunde. Mai \\u00eencerc\\u2026')"); } }
static void frame(IDirect3DDevice9* d) {
  Fpu fpu;   DV = d; if (step == 0 && state() >= 7 && samp()) { D3DDEVICE_CREATION_PARAMETERS c; IDirect3DSurface9* b = 0; D3DSURFACE_DESC q; if (FAILED(d->GetCreationParameters(&c)) || FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b))) return; b->GetDesc(&q); b->Release(); wnd = c.hFocusWindow; BW = q.Width; BH = q.Height;
#ifdef TEST
    if (getenv("ZXSCALE")) { BW = 960; BH = 540; }
#endif
    step = start(BW, BH) ? 1 : 9; return; }
  if (getenv("ZXD")) { static DWORD q; if (GetTickCount() - q > 1500) { q = GetTickCount(); lg("dbg step %d state %d ready %ld samp %d jsq %d jsW %ld jsR %ld", step, state(), S ? S->ready : -1, samp(), (int)jsq.size(), S ? S->jsW : 0, S ? S->jsR : 0); } }
  if (step == 9 || step == 0) return; if (WaitForSingleObject(ui, 0) == WAIT_OBJECT_0) { DWORD c = 0; GetExitCodeProcess(ui, &c); lg("browserul s-a inchis (cod %lu)", c); show(false); gtaHud(true); gtaRadar(true); step = 9; return; }
  if (!oldProc && state() == 9 && samp() && tState && GetTickCount() - tState > 600) oldProc = (WNDPROC)SetWindowLongA(wnd, GWL_WNDPROC, (LONG)proc);
  static double lastT; double now = plat.now(), dt = now - lastT; lastT = now; if (S->ready) { connect(dt); messages(); } else if (state() == 9 && samp() && !tState) tState = GetTickCount(); if (shown) { lockMouse(true, true); input(S->w, S->h); } if (lua) lua->frame(now, dt > 200 ? 200 : dt); }
static bool menuOpen() {
#ifdef TEST
  return false;
#else
  return *(BYTE*)0xBA67A4 != 0;
#endif
}
static bool vis() { static int inGame = -1; if (step == 0) { if (inGame < 0) inGame = !arg("h").empty(); return inGame && (state() < 7 || samp()); } return step == 1 && !(joined && loadDone && menuOpen()); }
static void grab(IDirect3DDevice9* d) { // imaginea jocului, inainte sa deseneze SA-MP interfata lui (cat e ecranul de incarcare sau login-ul)
  haveClean = false; if (!S || !shown) return; IDirect3DSurface9* b = 0; if (FAILED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b))) return; D3DSURFACE_DESC q; b->GetDesc(&q);
  if (!clean && SUCCEEDED(d->CreateTexture(q.Width, q.Height, 1, D3DUSAGE_RENDERTARGET, q.Format, D3DPOOL_DEFAULT, &clean, 0))) clean->GetSurfaceLevel(0, &cleanS); if (cleanS) haveClean = SUCCEEDED(d->StretchRect(b, 0, cleanS, 0, D3DTEXF_NONE)); b->Release(); }
static void draw(IDirect3DDevice9* d) {
  static bool said, bad; if (S) { if (!tex && FAILED(d->CreateTexture(S->w, S->h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, 0))) return;
  if (S->frame != last && WaitForSingleObject(mtx, 0) == WAIT_OBJECT_0) { RECT all = { 0, 0, S->w, S->h }; bool full = last < 0; LONG n = full ? 1 : S->dn; if (n > 8) n = 8; bool ok = true;
    for (LONG i = 0; i < n; i++) { RECT c = full ? all : S->dirty[i]; if (c.left < 0 || c.top < 0 || c.right > S->w || c.bottom > S->h || c.left >= c.right || c.top >= c.bottom) continue; D3DLOCKED_RECT r; if (FAILED(tex->LockRect(0, &r, &c, 0))) { ok = false; break; } for (LONG y = c.top; y < c.bottom; y++) memcpy((char*)r.pBits + (y - c.top) * r.Pitch, S->px + (y * S->w + c.left) * 4, (c.right - c.left) * 4); tex->UnlockRect(0); }
    if (ok) { last = S->frame; S->dn = 0; } ReleaseMutex(mtx); } }
  IDirect3DSurface9 *bb = 0, *rt = 0, *ds = 0; if (!keep) { if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &keep))) { keep = 0; return; } } else keep->Capture(); D3DSURFACE_DESC q; d->GetRenderTarget(0, &rt); d->GetDepthStencilSurface(&ds); d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb); if (bb) { d->SetRenderTarget(0, bb); d->SetDepthStencilSurface(0); bb->GetDesc(&q); AW = q.Width; AH = q.Height; }
  HRESULT bs = bb ? d->BeginScene() : E_FAIL; if (FAILED(bs) && !bad) { bad = true; lg("BeginScene %lx, desenez in scena deschisa", bs); } if (bb) { if (!said) { said = true; lg("prima desenare, %ux%u", q.Width, q.Height); }
    D3DVIEWPORT9 v = { 0, 0, q.Width, q.Height, 0, 1 }; d->SetViewport(&v); d->SetPixelShader(0); d->SetVertexShader(0); d->SetStreamSource(0, 0, 0, 0);
    DWORD rs[][2] = { { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 }, { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_SRCBLEND, D3DBLEND_SRCALPHA }, { D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_LIGHTING, 0 }, { D3DRS_FOGENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_SHADEMODE, D3DSHADE_GOURAUD }, { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 } }; for (auto& s : rs) d->SetRenderState((D3DRENDERSTATETYPE)s[0], s[1]);
    d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE); d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE); d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE); d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE); d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0); d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, 0); d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE); d->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT); d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE); d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP); d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
    float W = (float)q.Width, H = (float)q.Height;
    if (last < 1 && !loadDone) { TT* i = image(d, std::string(dir) + "\\ui\\incarcare.jpg"); if (i) { d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR); quad(d, i->t, 0, 0, W, H, ~0u); d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); } else quad(d, 0, 0, 0, W, H, 0xFF050914); }
    else { if (haveClean && shown) { d->SetRenderState(D3DRS_ALPHABLENDENABLE, 0); quad(d, clean, 0, 0, W, H, ~0u); d->SetRenderState(D3DRS_ALPHABLENDENABLE, 1); }
      if (lua && loadDone) list(d, lua->draw, bb, q.Width, q.Height); if (last > 0) { DWORD fl = (int)W == S->w && (int)H == S->h ? D3DTEXF_POINT : D3DTEXF_LINEAR; d->SetSamplerState(0, D3DSAMP_MINFILTER, fl); d->SetSamplerState(0, D3DSAMP_MAGFILTER, fl); d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE); quad(d, tex, 0, 0, W, H, ~0u); d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA); }
      if (shown) { plain(d); for (int k = 0; k < 2; k++) { float o = k ? 0 : -1.5f, z = k ? 1 : 1.18f, X = mx * W / S->w + o, Y = my * H / S->h + o * 1.6f; DWORD c = k ? 0xFFFFFFFF : 0xFF00A0E0; Vc t[6] = { { X, Y, 0, 1, c }, { X + 13 * z, Y + 13.5f * z, 0, 1, c }, { X, Y + 19 * z, 0, 1, c }, { X + 4 * z, Y + 13 * z, 0, 1, c }, { X + 11 * z, Y + 21 * z, 0, 1, c }, { X + 7 * z, Y + 22.5f * z, 0, 1, c } }; d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, t, sizeof(Vc)); } } }
    if (SUCCEEDED(bs)) d->EndScene(); }
  if (rt) d->SetRenderTarget(0, rt); d->SetDepthStencilSurface(ds); keep->Apply(); if (rt) rt->Release(); if (ds) ds->Release(); if (bb) bb->Release(); }
typedef HRESULT(STDMETHODCALLTYPE* PRESENT)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*); typedef HRESULT(STDMETHODCALLTYPE* RESET)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
// SA-MP si open.mp isi pun si ele carlige aici, oricand. Tin minte originalul pentru fiecare tabel, iar daca cineva ne scoate, ne punem la loc.
struct Slot { void* o[6]; int n, d; void* next() { int i = n - 1 - d; return o[i < 0 ? 0 : i]; } };
struct Hook { void** v; Slot pr, re; }; static Hook hs[8]; static int hn; static void** realV; static volatile DWORD alive; static int depth; static bool drawn;
static Hook* find(void* d) { void** v = *(void***)d; for (int i = 0; i < hn; i++) if (hs[i].v == v) return &hs[i]; return &hs[0]; }
static void put(void** v, int i, void* f, Slot& s) { if (v[i] == f || s.n >= 6) return; s.o[s.n] = v[i]; s.n++; DWORD k; VirtualProtect(v + i, 4, PAGE_EXECUTE_READWRITE, &k); v[i] = f; VirtualProtect(v + i, 4, k, &k); }
static void skyTick(); static void winterTick(); static void markFrame();
static HRESULT STDMETHODCALLTYPE hPresent(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*); static HRESULT STDMETHODCALLTYPE hReset(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
static void install(void** v) { Hook* h = 0; for (int i = 0; i < hn; i++) if (hs[i].v == v) h = &hs[i]; if (!h) { if (hn >= 8) return; h = &hs[hn]; h->v = v; } put(v, 16, (void*)hReset, h->re); put(v, 17, (void*)hPresent, h->pr); if (h == &hs[hn]) hn++; }
// ---- legat chiar de functia Present din Direct3D: prinde imaginea dupa ce SA-MP si-a desenat interfata, oricum ar fi chemata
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
    if (depth == 0) { markFrame(); skyTick(); winterTick(); if (pWin.st == 1 || pWin.st == 2) { if (AW > 0) Set::keepWindow(AW, AH); } if (!alive) { lg("primul cadru"); FILE* o = fopen((std::string(dir) + "\\logs\\pornit.txt").c_str(), "w"); if (o) { fprintf(o, "%lu", GetCurrentProcessId()); fclose(o); } } alive = GetTickCount() | 1; drawn = false; if (ok) { probeTick();
#ifdef TEST
      if (getenv("ZXPOST")) { float a[9] = { 1, 1.1f, .1f, 1.6f, .98f, 1, 1.04f, .45f, .55f }; Set::pon = true; memcpy(Set::P, a, sizeof a); }
#endif
      if (joined && loadDone && !menuOpen() && Set::pon && pPost.go()) { Set::post(d); if (Set::bad) { static bool said; if (!said) { said = true; lg("efectele de imagine nu merg pe placa asta"); } } } frame(d);
      if (!realV) { IDirect3DTexture9* t = 0; IDirect3DDevice9* r = 0; if (SUCCEEDED(d->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, 0))) { if (SUCCEEDED(t->GetDevice(&r))) { realV = *(void***)r; lg(realV == h->v ? "strat direct" : "strat peste SA-MP"); detour(realV == h->v ? h->pr.o[0] : realV[17]); r->Release(); } t->Release(); } }
      if (vis() && !below) { if (hits) misses = 0; else if (++misses > 20) { below = true; lg("stratul de sus nu raspunde, desenez sub chat"); } } hits = 0;
      if (below) { haveClean = false; if (vis()) { drawn = true; draw(d); } } else grab(d); } }
    in = false; }
  PRESENT o = (PRESENT)h->pr.next(); h->pr.d++; depth++; HRESULT r = o(d, a, b, c, e); depth--; h->pr.d--; return r; }
static HRESULT STDMETHODCALLTYPE hReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) { bool had = !rts.empty(); for (auto& i : rts) if (i.second.t) { i.second.t->Release(); i.second.t = 0; } Set::drop(); Sky::drop(); if (keep) { keep->Release(); keep = 0; } if (tex) { tex->Release(); tex = 0; last = -1; } if (cleanS) { cleanS->Release(); cleanS = 0; } if (clean) { clean->Release(); clean = 0; } haveClean = false; Hook* h = find(d); RESET o = (RESET)h->re.next(); h->re.d++; if (pWin.st == 1 || pWin.st == 2) Set::fix(p, wnd); HRESULT r = o(d, p); h->re.d--; if (SUCCEEDED(r) && p && (pWin.st == 1 || pWin.st == 2)) Set::place(p->BackBufferWidth, p->BackBufferHeight);
  if (SUCCEEDED(r)) for (auto i = rts.begin(); i != rts.end();) if (FAILED(d->CreateTexture(i->second.w, i->second.h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &i->second.t, 0))) i = rts.erase(i); else ++i; Fpu fpu; if (had && lua && lua->fn("_resize")) { lua_pushnumber(lua->L, BW); lua_pushnumber(lua->L, BH); lua->pcall(2, 0); } return r; }
static LONG CALLBACK veh(EXCEPTION_POINTERS* e) { // daca pica ceva, scriu in jurnal unde
  static int n; DWORD c = e->ExceptionRecord->ExceptionCode; if ((c == 0xC0000005 || c == 0xC000001D || c == 0xC0000094 || c == 0xC00000FD) && n < 6) { n++; crashed = true; char m[MAX_PATH] = "?"; HMODULE h = 0; void* a = e->ExceptionRecord->ExceptionAddress; if (GetModuleHandleExA(6, (LPCSTR)a, &h)) GetModuleFileNameA(h, m, MAX_PATH); const char* b = strrchr(m, '\\'); DWORD* sp = (DWORD*)e->ContextRecord->Esp; char st[256] = ""; int k = 0; for (int i = 0; i < 400 && k < 9 && !IsBadReadPtr(sp + i, 4); i++) { DWORD v = sp[i]; if (v > (DWORD)self && v < (DWORD)self + 0x200000) { sprintf(st + strlen(st), " %lX", v - (DWORD)self); k++; } } lg("CADERE %lX la %s+%lX (%p) stiva:%s", c, b ? b + 1 : m, (DWORD)a - (DWORD)h, a, st); } return EXCEPTION_CONTINUE_SEARCH; }
static void term() { const char* w = "?"; try { throw; } catch (const std::exception& e) { w = e.what(); } catch (...) {} lg("CADERE: exceptie C++ %s", w); ExitProcess(3); }
// daca jocul nu ajunge la prima imagine, scriu in ce loc sta firul principal
static DWORD mainTid, frameTid; static const char* modAt(DWORD a, DWORD& off) { static char m[MAX_PATH]; HMODULE h = 0; strcpy(m, "?"); off = a; if (a > 0x10000 && GetModuleHandleExA(6, (LPCSTR)a, &h) && h) { GetModuleFileNameA(h, m, MAX_PATH); off = a - (DWORD)h; } const char* b = strrchr(m, '\\'); return b ? b + 1 : m; }
static void lgb(const char* s) { lg("%s", s); FILE* o = fopen((std::string(dir) + "\\logs\\blocat.log").c_str(), "a"); if (o) { SYSTEMTIME t; GetLocalTime(&t); fprintf(o, "[%02d:%02d:%02d] %s\n", t.wHour, t.wMinute, t.wSecond, s); fclose(o); } }
static DWORD WINAPI watch(void*) { // toate firele jocului: unde stau
  for (int k = 0; k < 3; k++) { Sleep(k ? 1500 : 7000); if (alive) return 0; char b[400]; sprintf(b, "blocat la pornire: stare %d, samp %d, ecran %p, fereastra %p", state(), samp(), (void*)dev(), (void*)FindWindowA(0, "GTA: San Andreas")); lgb(b);
    HANDLE sn = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 e; e.dwSize = sizeof e; int shownT = 0; if (sn != INVALID_HANDLE_VALUE) { for (BOOL ok = Thread32First(sn, &e); ok && shownT < 12; ok = Thread32Next(sn, &e)) { if (e.th32OwnerProcessID != GetCurrentProcessId() || e.th32ThreadID == GetCurrentThreadId()) continue; HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, e.th32ThreadID); if (!t) continue; shownT++;
        CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_CONTROL; static DWORD st[700]; SIZE_T got = 0; if (SuspendThread(t) == (DWORD)-1) { CloseHandle(t); continue; } BOOL g = GetThreadContext(t, &c); if (g) { MEMORY_BASIC_INFORMATION i; if (VirtualQuery((void*)c.Esp, &i, sizeof i) && i.State == MEM_COMMIT) { got = (DWORD)i.BaseAddress + i.RegionSize - c.Esp; if (got > sizeof st) got = sizeof st; memcpy(st, (void*)c.Esp, got); } } ResumeThread(t); CloseHandle(t); if (!g) continue;
        DWORD off; std::string l = "  fir " + std::to_string(e.th32ThreadID) + ": " + modAt(c.Eip, off); sprintf(b, "+%lX", off); l += b; int n = 0; for (SIZE_T i = 0; i < got / 4 && n < 12; i++) { DWORD v = st[i]; MEMORY_BASIC_INFORMATION q; if (v < 0x401000 || !VirtualQuery((void*)v, &q, sizeof q) || q.State != MEM_COMMIT || !(q.Protect & 0xF0)) continue; std::string mm = modAt(v, off); sprintf(b, "+%lX", off); l += " < " + mm + b; n++; } lgb(l.c_str()); } CloseHandle(sn); } }
  return 0; }
static volatile DWORD lastFrame; // jocul a inghetat dupa ce a mers: scriu unde sta firul principal si cum sta cu texturile
static DWORD WINAPI froze(void*) { int said = 0; for (;; Sleep(500)) { DWORD l = lastFrame; if (!l || GetTickCount() - l < 5000 || said >= 8 || said * 4000 + 5000 > (int)(GetTickCount() - l)) { if (l && GetTickCount() - l < 1000) said = 0; continue; } said++; if (IsIconic(FindWindowA(0, "GTA: San Andreas"))) continue;
    char b[400]; sprintf(b, "inghetat de %lu s: stare %d, texturi %lu din %lu MB, cereri %lu, canale %d %d", (GetTickCount() - l) / 1000, state(), *(DWORD*)0x8E4CB4 >> 20, *(DWORD*)0x8A5A80 >> 20, *(DWORD*)0x8E4CB8, *(int*)(0x8E4A60 + 0x94), *(int*)(0x8E4A60 + 0x98 + 0x94)); lgb(b);
    HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, frameTid); if (!t) continue; CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER; static DWORD st[1500]; SIZE_T got = 0; if (SuspendThread(t) == (DWORD)-1) { CloseHandle(t); continue; } BOOL g = GetThreadContext(t, &c); if (g) { MEMORY_BASIC_INFORMATION i; if (VirtualQuery((void*)c.Esp, &i, sizeof i) && i.State == MEM_COMMIT) { got = (DWORD)i.BaseAddress + i.RegionSize - c.Esp; if (got > sizeof st) got = sizeof st; memcpy(st, (void*)c.Esp, got); } } ResumeThread(t); CloseHandle(t); if (!g) continue;
    DWORD off; std::string s = "  " + std::string(modAt(c.Eip, off)); sprintf(b, "+%lX esi %lX edi %lX ebx %lX", off, c.Esi, c.Edi, c.Ebx); s += b; int n = 0; for (SIZE_T i = 0; i < got / 4 && n < 24; i++) { DWORD v = st[i]; if (v < 0x401000) continue; MEMORY_BASIC_INFORMATION q; if (!VirtualQuery((void*)v, &q, sizeof q) || q.State != MEM_COMMIT || !(q.Protect & 0xF0) || IsBadReadPtr((void*)(v - 5), 5)) continue; BYTE* p = (BYTE*)v; if (p[-5] != 0xE8 && p[-2] != 0xFF && p[-3] != 0xFF && p[-6] != 0xFF) continue; std::string mm = modAt(v, off); sprintf(b, "+%lX", off); s += " < " + mm + b; n++; } lgb(s.c_str()); } }
// ---- cerul nostru si iarna HD
static bool winterOn; static DWORD tSky0;
#ifndef TEST
static bool callAt(DWORD at, DWORD want, void* fn, DWORD& old) { BYTE* c = (BYTE*)at; if (c[0] != 0xE8) return false; old = at + 5 + *(int*)(c + 1); if (want && old != want) lg("%lX: altcineva a schimbat apelul (%lX)", at, old); int r = (int)((DWORD)fn - (at + 5)); Set::poke(at + 1, &r, 4); return true; }
static float cover(int w) { static const float C[] = { .16f, .34f, .20f, .36f, .92f, .34f, .14f, .90f, 1, .85f, .30f, .12f, .90f, .16f, .32f, .92f, 1, .10f, .26f, .80f }; return w >= 0 && w < 20 ? C[w] : .3f; }
static float ramp(float a, float b, float x) { x = (x - a) / (b - a); return x < 0 ? 0 : x > 1 ? 1 : x * x * (3 - 2 * x); }
static DWORD oClouds; static void lowClouds(bool on) { static bool off; static BYTE a[5], b[5]; if (on != off) return; if (!on) { memcpy(a, (void*)0x53E1B4, 5); memcpy(b, (void*)0x714145, 5); if (a[0] != 0xE8) return; BYTE n[5] = { 0x90, 0x90, 0x90, 0x90, 0x90 }, j[5] = { 0xE9 }; *(int*)(j + 1) = 0x71422A - 0x71414A; Set::poke(0x53E1B4, n, 5); Set::poke(0x714145, j, 5); } else { Set::poke(0x53E1B4, a, 5); Set::poke(0x714145, b, 5); } off = !on; } // norii vechi ai jocului
static void __cdecl hClouds() {
  ((void(__cdecl*)())oClouds)(); auto d = dev(); if (!d || !Set::on("sky", true) || *(int*)0xB72914 || *(int*)0xB7C484) return; Sky::Look k; float f = *(float*)0xC8130C; f = f < 0 ? 0 : f > 1 ? 1 : f; k.cover = cover(*(short*)0xC81320) * (1 - f) + cover(*(short*)0xC8131C) * f;
  WORD* c = (WORD*)0xB7C4C4; for (int i = 0; i < 3; i++) { k.top[i] = c[i] / 255.f; k.bot[i] = c[3 + i] / 255.f; } int s = *(int*)0xB79FD0; if (s < 0 || s > 15) s = 0; memcpy(k.sun, (float*)0xB7CA50 + s * 3, 12); float l = sqrtf(k.sun[0] * k.sun[0] + k.sun[1] * k.sun[1] + k.sun[2] * k.sun[2]); if (l > .01f && l < 100) for (float& i : k.sun) i /= l;
  float h = *(BYTE*)0xB70153 + *(BYTE*)0xB70152 / 60.f; k.day = ramp(5, 7, h) * (1 - ramp(19.5f, 21.5f, h)); k.rain = std::min(1.f, std::max(0.f, *(float*)0xC81324)); k.stars = (1 - k.day) * (1 - k.cover * .8f); k.power = .96f; k.t = (GetTickCount() - tSky0) / 1000.f; Sky::draw(d, k); }
static void skyTick() { static int st; if (st == 2 || state() != 9) return; if (!st) { if (!Set::on("sky", true)) return; if (!pSky.go() || !callAt(0x53DFA0, 0x713950, (void*)hClouds, oClouds)) { st = 2; return; } st = 1; tSky0 = GetTickCount(); lg("cerul nostru e legat"); } lowClouds(!Set::on("sky", true)); if (Sky::bad) { lg("cer: placa video nu il poate desena"); lowClouds(true); st = 2; } }
typedef void(__cdecl* VIDEO)(int); struct VMode { int w, h, depth, flags, hz, fmt; };
static int modeIndex(int w, int h) { int n = ((int(__cdecl*)())0x7F2CC0)(), best = -1; for (int i = 0; i < n; i++) { int m[10] = { 0 }; ((void*(__cdecl*)(void*, int))0x7F2CF0)(m, i); if (m[0] == w && m[1] == h && m[2] == 32 && (m[3] & 1)) best = i; } return best; }
static void setMenu(int k) { *(int*)(0xBA6748 + 0xD4) = k; *(int*)(0xBA6748 + 0xD8) = k; }
static DWORD oVid; static void __cdecl hVid(int k) { int m = modeIndex(Set::rw, Set::rh); if (m >= 0) { setMenu(m); k = m; } ((VIDEO)oVid)(k); } // jocul isi pune la loc rezolutia din gta_sa.set: o vreau pe cea aleasa
static void liveVideo() { auto d = dev(); if (!d || state() != 9) return; Set::choose(); int k = modeIndex(Set::rw, Set::rh); if (k < 0) { lg("video: placa nu are %dx%d", Set::rw, Set::rh); return; } if (!pWin.go()) { lg("video: schimbarea din mers e oprita"); return; } pWin.t = GetTickCount();
  lg("video: trec la %dx%d, %s", Set::rw, Set::rh, Set::mode().c_str()); Set::gw = wnd; if (!Set::windowed()) { SetWindowLongA(wnd, GWL_STYLE, WS_POPUP | WS_VISIBLE); SetWindowPos(wnd, HWND_TOP, 0, 0, Set::rw, Set::rh, SWP_FRAMECHANGED | SWP_SHOWWINDOW); }
  if (*(int*)0xC97C18 == k) *(int*)0xC97C18 = -1; ((VIDEO)0x745C70)(k); setMenu(k); ((void(__cdecl*)())0x7046D0)(); D3DSURFACE_DESC q; IDirect3DSurface9* b = 0; if (SUCCEEDED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b))) { b->GetDesc(&q); b->Release(); lg("video: acum %ux%u, stare %lx", q.Width, q.Height, d->TestCooperativeLevel()); } }
static DWORD WINAPI winterMem(void*) { for (;; Sleep(20)) if (*(DWORD*)0x8A5A80 < 256u << 20) *(DWORD*)0x8A5A80 = 256u << 20; }
// arhiva de iarna intra inaintea lui GTA3.IMG: jocul pastreaza prima varianta a fiecarui fisier, deci nu schimb nimic pe disc
static const char* WIMG = "..\\winter\\iarna.img"; static DWORD oDir; static void __cdecl hDir(const char* n, int i) { auto dirOf = (void(__cdecl*)(const char*, int))oDir;
  if (!i && Set::hasWinter && pWinter.go()) { // jocul are 8 locuri, iar SA-MP pune si el arhive: nu iau un loc nou, ci pe al filmuletelor (in multiplayer nu se folosesc)
    int k = -1, freeN = 0; std::string all; for (int q = 0; q < 8; q++) { char* f = (char*)(0x8E48D8 + q * 48); if (!*f) { freeN++; continue; } std::string u; for (int z = 0; z < 40 && f[z]; z++) u += (char)toupper(f[z]); all += " " + std::to_string(q) + ":" + u; if (q && f[40] && (u.find("CUTSCENE") != std::string::npos || (k < 0 && u.find("CARREC") != std::string::npos))) k = q; } lg("iarna: arhive%s, libere %d", all.c_str(), freeN);
    if (k < 0) lg("iarna: nu gasesc un loc bun"); else { int h = ((int(__cdecl*)(const char*, bool))0x4067B0)(WIMG, false); if (!h) lg("iarna: arhiva nu se deschide"); else { char* f = (char*)(0x8E48D8 + k * 48); strcpy(f, WIMG); *(int*)(f + 44) = h; dirOf(WIMG, k); winterOn = true; lg("iarna: pusa pe locul %d (%X)", k, h); } } }
  dirOf(n, i); }
static void winterTick() { if (winterOn && *(DWORD*)0x8A5A80 < 256u << 20) *(DWORD*)0x8A5A80 = 256u << 20; }
static bool winterFile() { return GetFileAttributesA((std::string(dir) + "\\winter\\iarna.img").c_str()) != INVALID_FILE_ATTRIBUTES; }
static void winterHook() { SYSTEMTIME t; GetLocalTime(&t); Set::hasWinter = winterFile(); if (!Set::hasWinter || !Set::on("winterhd", false) || (t.wMonth > 2 && t.wMonth < 12)) return; if (!callAt(0x5B8310, 0x5B6170, (void*)hDir, oDir)) lg("iarna: codul e altul"); }
#else
static void skyTick() {} static void winterTick() {} static void liveVideo() {}
#endif
static void markFrame() { frameTid = GetCurrentThreadId(); bool f = !lastFrame; lastFrame = GetTickCount() | 1; if (f) CloseHandle(CreateThread(0, 0, froze, 0, 0, 0)); }
static DWORD WINAPI wait(void*) {
  if (!gameOk()) { lg("jocul nu e GTA SA 1.0 US, pluginul sta oprit"); return 0; } lg("plugin pornit"); int tries = 0; DWORD since = 0;
  for (;; Sleep(200)) { if (state() < 7 || !samp()) { if (state() < 5 || !dev() || !pEarly.go()) { since = 0; continue; } } if (!since) { since = GetTickCount(); continue; } auto d = dev(); if (!d) continue; void** v = *(void***)d; if (IsBadReadPtr(v, 80)) continue; bool known = false; for (int i = 0; i < hn; i++) known |= hs[i].v == v;
    DWORD quietFor = GetTickCount() - (alive ? alive : since); if (known && (quietFor < 1500 || v[17] == (void*)hPresent)) continue; if (++tries > 40) return 0; install(v); lg(known ? "carligul fusese scos, il pun la loc" : "legat la joc (stare %d)", state()); }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { self = h; DisableThreadLibraryCalls(h); GetModuleFileNameA(h, dir, MAX_PATH); AddVectoredExceptionHandler(0, veh); std::set_terminate(term); *strrchr(dir, '\\') = 0; if (gameOk() && GetCommandLineA() && strstr(GetCommandLineA(), " -h ")) { Set::load(privDir() + "\\setari.txt"); if (pRes.go()) if (!Set::early()) lg("rezolutia: codul e altul"); Set::say = lg; 
#ifdef TEST
    if (Set::windowed() && pWin.go() && !Set::hookD3D()) lg("fereastra: nu gasesc Direct3D");
#else
    Set::picked = [] { lg("rezolutie aleasa: %dx%d", Set::rw, Set::rh); winterHook(); if (!callAt(0x574509, 0x745C70, (void*)hVid, oVid)) lg("video: codul e altul"); Set::live = [] { PostMessageA(wnd, WM_VIDEO, 0, 0); }; if (Set::windowed() && pWin.go() && !Set::hookD3D()) lg("fereastra: nu gasesc Direct3D"); };
#endif
    } mainTid = GetCurrentThreadId(); CloseHandle(CreateThread(0, 0, wait, 0, 0, 0)); CloseHandle(CreateThread(0, 0, watch, 0, 0, 0)); } if (r == DLL_PROCESS_DETACH && !crashed) for (auto p : probes()) p->end(); return TRUE; }
