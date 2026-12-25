// ZenvixUI.exe: browserul (CEF) care deseneaza paginile Zenvix pentru joc
#include <windows.h>
#include <string>
#include <algorithm>
#include <filesystem>
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_browser.h"
#include "include/cef_render_process_handler.h"
#include "../shm.h"
static ZxShm* S; static HANDLE mtx; static CefRefPtr<CefBrowser> B; static bool closed_, lost;
static const wchar_t* SHIM = L"window.mta={triggerEvent:function(){console.log('ZX|'+(window.name||'')+'|'+JSON.stringify([].slice.call(arguments)))}};";
struct App : CefApp, CefRenderProcessHandler {
  CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }
  void OnBeforeCommandLineProcessing(const CefString& t, CefRefPtr<CefCommandLine> c) override { if (t.empty()) { c->AppendSwitch("disable-gpu"); c->AppendSwitch("disable-gpu-compositing"); c->AppendSwitch("disable-extensions"); c->AppendSwitch("disable-spell-checking"); c->AppendSwitch("allow-file-access-from-files"); c->AppendSwitch("disable-background-timer-throttling"); c->AppendSwitchWithValue("disable-features", "IsolateOrigins,site-per-process,CalculateNativeWinOcclusion"); c->AppendSwitch("disable-site-isolation-trials"); c->AppendSwitchWithValue("autoplay-policy", "no-user-gesture-required"); } }
  void OnContextCreated(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> f, CefRefPtr<CefV8Context> x) override { CefRefPtr<CefV8Value> r; CefRefPtr<CefV8Exception> e; x->Eval(SHIM, "", 0, r, e); }
  IMPLEMENT_REFCOUNTING(App);
};
static void emit(const std::string& s) { if (s.size() >= 16384) return; for (int k = 0; k < 200 && S->outW - S->outR >= 32; k++) Sleep(2); LONG w = S->outW; if (w - S->outR < 32) { strcpy_s(S->out[w & 31], 16384, s.c_str()); InterlockedIncrement(&S->outW); } }
struct Client : CefClient, CefRenderHandler, CefLifeSpanHandler, CefLoadHandler, CefDisplayHandler, CefRequestHandler {
  CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; } CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; } CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; } CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; } CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  void GetViewRect(CefRefPtr<CefBrowser>, CefRect& r) override { r = CefRect(0, 0, S->w, S->h); }
  bool GetScreenInfo(CefRefPtr<CefBrowser>, CefScreenInfo& i) override { CefRect r(0, 0, S->w, S->h); i.Set(1.0f, 32, 8, false, r, r); return true; }
  bool GetScreenPoint(CefRefPtr<CefBrowser>, int x, int y, int& sx, int& sy) override { sx = x; sy = y; return true; }
  bool GetRootScreenRect(CefRefPtr<CefBrowser>, CefRect& r) override { r = CefRect(0, 0, S->w, S->h); return true; }
  void OnPaint(CefRefPtr<CefBrowser>, PaintElementType t, const RectList& rl, const void* b, int w, int h) override {
    if (t != PET_VIEW || w != S->w || h != S->h) return;
    if (WaitForSingleObject(mtx, 100) != WAIT_OBJECT_0) { lost = true; return; }
    static bool full = false; if (!full) { full = true; memcpy(S->px, b, (size_t)w * h * 4); zxDirty(S, { 0, 0, w, h }); }
    else for (auto& r : rl) { int x0 = std::max(0, r.x), y0 = std::max(0, r.y), x1 = std::min(w, r.x + r.width), y1 = std::min(h, r.y + r.height); if (x1 <= x0 || y1 <= y0) continue; for (int y = y0; y < y1; y++) memcpy(S->px + ((size_t)y * w + x0) * 4, (const char*)b + ((size_t)y * w + x0) * 4, (size_t)(x1 - x0) * 4); zxDirty(S, { x0, y0, x1, y1 }); }
    ReleaseMutex(mtx); InterlockedIncrement(&S->frame); }
  void OnAfterCreated(CefRefPtr<CefBrowser> b) override { B = b; } void OnBeforeClose(CefRefPtr<CefBrowser>) override { B = nullptr; closed_ = true; }
  bool OnBeforePopup(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, int, const CefString&, const CefString&, CefLifeSpanHandler::WindowOpenDisposition, bool, const CefPopupFeatures&, CefWindowInfo&, CefRefPtr<CefClient>&, CefBrowserSettings&, CefRefPtr<CefDictionaryValue>&, bool*) override { return true; }
  bool OnBeforeBrowse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest> r, bool, bool) override { return r->GetURL().ToString().rfind("file:///", 0) != 0; } // doar paginile noastre, de pe disc
  void OnLoadEnd(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> f, int) override { lost = true; if (f->IsMain()) InterlockedExchange(&S->ready, 1); else { std::string n = f->GetName(); emit(n + "|[\"__ready\"]"); } }
  bool OnConsoleMessage(CefRefPtr<CefBrowser>, cef_log_severity_t, const CefString& m, const CefString&, int) override {
    std::string s = m; if (s.rfind("ZX|", 0) == 0) emit(s.substr(3)); return true; }
  IMPLEMENT_REFCOUNTING(Client);
};
static std::wstring env(const wchar_t* n) { wchar_t b[1024]; DWORD k = GetEnvironmentVariableW(n, b, 1024); return k && k < 1024 ? std::wstring(b, k) : L""; }
static void input() {
  auto h = B->GetHost(); int n = 0;
  for (; S->inR != S->inW && n < 200; n++) { ZxEv e = S->in[S->inR & 511]; InterlockedIncrement(&S->inR);
    if (e.type <= EV_WHEEL) { CefMouseEvent m; m.x = e.x; m.y = e.y; m.modifiers = e.mods; auto b = e.w == 1 ? MBT_RIGHT : MBT_LEFT;
      if (e.type == EV_MOVE) h->SendMouseMoveEvent(m, false); else if (e.type == EV_WHEEL) h->SendMouseWheelEvent(m, 0, e.w); else { if (e.type == EV_DOWN) h->SetFocus(true); h->SendMouseClickEvent(m, b, e.type == EV_UP, e.l > 0 ? e.l : 1); } }
    else { CefKeyEvent k; k.windows_key_code = e.w; k.native_key_code = e.l; k.modifiers = e.mods; k.type = e.type == EV_KEYDOWN ? KEYEVENT_RAWKEYDOWN : e.type == EV_KEYUP ? KEYEVENT_KEYUP : KEYEVENT_CHAR; if (e.type == EV_CHAR) k.character = k.unmodified_character = (char16_t)e.w; h->SendKeyEvent(k); } }
  static std::string acc; for (int k = 0; S->jsR != S->jsW && k < 64; k++) { const char* c = S->js[S->jsR & 63]; bool end = c[0] == 'E'; acc += c + 1; InterlockedIncrement(&S->jsR); if (!end) continue; size_t e = acc.find('\n'); if (e != std::string::npos) { std::string id = acc.substr(0, e); CefRefPtr<CefFrame> f = id.empty() ? B->GetMainFrame() : B->GetFrameByName(id); if (f) f->ExecuteJavaScript(CefString(acc.c_str() + e + 1), "", 0); } acc.clear(); }
}
int APIENTRY wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR cl, int cs) {
  std::wstring cef = env(L"ZX_CEF"); if (cef.empty()) return 2; SetDllDirectoryW(cef.c_str());
  { int r = CefRunWinMainWithPreferredStackSize(wWinMain, inst, cl, cs); if (r >= 0) return r; } // 4 MB stiva, cerut de CEF pe 32 de biti
  CefMainArgs args(inst); CefRefPtr<App> app(new App); int code = CefExecuteProcess(args, app, nullptr); if (code >= 0) return code;
  std::wstring name = env(L"ZX_SHM"), page = env(L"ZX_PAGE"), data = env(L"LOCALAPPDATA") + L"\\Zenvix\\sampui"; DWORD pid = _wtoi(env(L"ZX_PID").c_str());
  HANDLE game = OpenProcess(SYNCHRONIZE, FALSE, pid), map = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, name.c_str()); if (!game || !map) return 3;
  S = (ZxShm*)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 0); if (!S || S->magic != ZX_MAGIC) return 4; mtx = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, (name + L"_m").c_str()); if (!mtx) return 5;
  { std::error_code ec; for (auto& e : std::filesystem::directory_iterator(data, ec)) { std::error_code x; std::filesystem::remove_all(e.path(), x); } data += L"\\" + std::to_wstring(pid); std::filesystem::create_directories(data, ec); } // resturi de la porniri vechi
  wchar_t self[MAX_PATH]; GetModuleFileNameW(0, self, MAX_PATH);
  CefSettings s; s.no_sandbox = true; s.windowless_rendering_enabled = true; { std::wstring lf = env(L"ZX_LOG"); if (lf.empty()) s.log_severity = LOGSEVERITY_DISABLE; else CefString(&s.log_file) = lf; } CefString(&s.browser_subprocess_path) = self; CefString(&s.resources_dir_path) = cef; CefString(&s.locales_dir_path) = cef + L"\\cef\\locales"; CefString(&s.root_cache_path) = data; CefString(&s.locale) = "en-US";
  if (!CefInitialize(args, s, app, nullptr)) return 6;
  { CefWindowInfo w; w.SetAsWindowless(CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, S->w, S->h, 0, 0, inst, 0)); CefBrowserSettings b; b.windowless_frame_rate = 40; b.background_color = 0; CefBrowserHost::CreateBrowser(w, new Client, page, b, nullptr, nullptr); }
  bool asked = false; DWORD t0 = 0; LONG vis = -1;
  while (!closed_) { CefDoMessageLoopWork(); if (B && !asked) { if (S->visible != vis) { vis = S->visible; B->GetHost()->WasHidden(!vis && S->ready); if (vis) { B->GetHost()->SetFocus(true); B->GetHost()->Invalidate(PET_VIEW); } } if (lost) { lost = false; B->GetHost()->Invalidate(PET_VIEW); } input(); }
    if (!asked && WaitForSingleObject(game, 0) == WAIT_OBJECT_0) { asked = true; t0 = GetTickCount(); if (B) B->GetHost()->CloseBrowser(true); else break; } if (asked && GetTickCount() - t0 > 4000) TerminateProcess(GetCurrentProcess(), 0); Sleep(4); }
  CefShutdown(); return 0;
}
