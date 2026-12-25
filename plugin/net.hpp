// legatura pluginului cu serverul: linii de text pe TCP, pe un fir separat
#pragma once
#include <winsock2.h>
#include <windows.h>
#include <wincrypt.h>
#include <string>
#include <vector>
struct Net {
  CRITICAL_SECTION cs; std::vector<std::string> in, out; std::string host, hello; int port = 7778; volatile LONG up = 0, lost = 0;
  void start(const std::string& h, int p, const std::string& first) { InitializeCriticalSection(&cs); host = h; port = p; hello = first; WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); CloseHandle(CreateThread(0, 0, th, this, 0, 0)); }
  void send(const std::string& l) { EnterCriticalSection(&cs); out.push_back(l + "\n"); LeaveCriticalSection(&cs); }
  std::vector<std::string> take() { std::vector<std::string> r; EnterCriticalSection(&cs); r.swap(in); LeaveCriticalSection(&cs); return r; }
  static DWORD WINAPI th(void* v) { ((Net*)v)->loop(); return 0; }
  void loop() {
    SOCKET s = INVALID_SOCKET; for (int k = 0; k < 20; k++) { s = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = inet_addr(host.c_str()); if (a.sin_addr.s_addr == INADDR_NONE) { hostent* e = gethostbyname(host.c_str()); if (e) a.sin_addr = *(in_addr*)e->h_addr; } if (!connect(s, (sockaddr*)&a, sizeof a)) break; closesocket(s); s = INVALID_SOCKET; Sleep(500); }
    if (s == INVALID_SOCKET) { lost = 1; return; } u_long nb = 1; ioctlsocket(s, FIONBIO, &nb); int one = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char*)&one, sizeof one); up = 1; std::string rx, tx = hello;
    for (;; Sleep(10)) { EnterCriticalSection(&cs); for (auto& l : out) tx += l; out.clear(); LeaveCriticalSection(&cs); if (!tx.empty()) { int n = ::send(s, tx.data(), tx.size(), 0); if (n > 0) { SecureZeroMemory(&tx[0], n); tx.erase(0, n); } }
      char b[4096]; int n = recv(s, b, sizeof b, 0); if (n == 0 || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) break; if (n > 0) rx.append(b, n); size_t e; while ((e = rx.find('\n')) != std::string::npos) { EnterCriticalSection(&cs); in.push_back(rx.substr(0, e)); LeaveCriticalSection(&cs); rx.erase(0, e + 1); } if (rx.size() > 65536) break; }
    closesocket(s); up = 0; lost = 1; }
};
// cheia "tine-ma minte": criptata de Windows, merge doar pe contul de Windows al jucatorului
static std::string keyFile() { char b[MAX_PATH]; GetEnvironmentVariableA("LOCALAPPDATA", b, MAX_PATH); std::string d = std::string(b) + "\\Zenvix"; CreateDirectoryA(d.c_str(), 0); return d + "\\samp-login.dat"; }
static void saveKey(const std::string& t) { if (t.empty()) { DeleteFileA(keyFile().c_str()); return; } DATA_BLOB i = { (DWORD)t.size(), (BYTE*)t.data() }, o; if (!CryptProtectData(&i, 0, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &o)) return; FILE* f = fopen(keyFile().c_str(), "wb"); if (f) { fwrite(o.pbData, 1, o.cbData, f); fclose(f); } LocalFree(o.pbData); }
static std::string loadKey() { FILE* f = fopen(keyFile().c_str(), "rb"); if (!f) return ""; static BYTE b[4096]; DWORD n = fread(b, 1, sizeof b, f); fclose(f); DATA_BLOB i = { n, b }, o; if (!n || !CryptUnprotectData(&i, 0, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &o)) return ""; std::string r((char*)o.pbData, o.cbData); LocalFree(o.pbData); return r; }
