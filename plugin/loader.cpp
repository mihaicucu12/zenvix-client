// vorbisFile.dll: trimite totul la fisierul original (vorbisHooked.dll) si porneste zenvix.dll din dosarul de deasupra (nimic altceva nu sta langa joc)
#include <windows.h>
#include <string.h>
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(h); char p[MAX_PATH]; GetModuleFileNameA(h, p, MAX_PATH); char* a = strrchr(p, '\\'); if (a) { *a = 0; a = strrchr(p, '\\'); if (a && a - p < MAX_PATH - 12) { strcpy(a + 1, "zenvix.dll"); LoadLibraryA(p); } } } return TRUE; }
