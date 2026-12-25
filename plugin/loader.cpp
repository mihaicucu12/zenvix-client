// vorbisFile.dll: trimite totul la fisierul original (vorbisHooked.dll) si porneste zenvix.dll din dosarul de deasupra (nimic altceva nu sta langa joc)
// zenvix.dll nu se incarca din DllMain: acolo Windows tine incuiata incarcarea programelor, iar SA-MP si placa video se pot bloca reciproc cu noi.
// Il incarc cand jocul isi cere linia de comanda, adica exact cand incepe sa ruleze, pe firul lui.
#include <windows.h>
#include <string.h>
static HINSTANCE self; static LONG once; static LPSTR(WINAPI* oCmd)(); static void(WINAPI* oStart)(LPSTARTUPINFOA);
static void boot() { if (InterlockedExchange(&once, 1)) return; char p[MAX_PATH]; GetModuleFileNameA(self, p, MAX_PATH); char* a = strrchr(p, '\\'); if (!a) return; *a = 0; a = strrchr(p, '\\'); if (a && a - p < MAX_PATH - 12) { strcpy(a + 1, "zenvix.dll"); LoadLibraryA(p); } }
static LPSTR WINAPI hCmd() { boot(); return oCmd(); }
static void WINAPI hStart(LPSTARTUPINFOA s) { boot(); oStart(s); }
static bool swap(DWORD* f, DWORD to, DWORD* old) { DWORD k; if (!VirtualProtect(f, 4, PAGE_EXECUTE_READWRITE, &k)) return false; *old = *f; *f = to; VirtualProtect(f, 4, k, &k); return true; }
static bool hook() {
  BYTE* b = (BYTE*)GetModuleHandleA(0); IMAGE_NT_HEADERS* n = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); DWORD va = n->OptionalHeader.DataDirectory[1].VirtualAddress; bool ok = false; if (!va) return false;
  for (IMAGE_IMPORT_DESCRIPTOR* i = (IMAGE_IMPORT_DESCRIPTOR*)(b + va); i->Name; i++) { if (_stricmp((char*)(b + i->Name), "kernel32.dll") || !i->OriginalFirstThunk) continue;
    DWORD *o = (DWORD*)(b + i->OriginalFirstThunk), *f = (DWORD*)(b + i->FirstThunk); for (; *o; o++, f++) { if (*o & 0x80000000) continue; const char* s = (const char*)((IMAGE_IMPORT_BY_NAME*)(b + *o))->Name; if (!strcmp(s, "GetCommandLineA")) ok |= swap(f, (DWORD)hCmd, (DWORD*)&oCmd); else if (!strcmp(s, "GetStartupInfoA")) ok |= swap(f, (DWORD)hStart, (DWORD*)&oStart); } }
  return ok; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { self = h; DisableThreadLibraryCalls(h); if (!hook()) boot(); } return TRUE; }
