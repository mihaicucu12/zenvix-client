// vorbisFile.dll: trimite totul la fisierul original (vorbisHooked.dll) si porneste zenvix.asi
#include <windows.h>
#include <string.h>
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(h); char p[MAX_PATH]; GetModuleFileNameA(h, p, MAX_PATH); strcpy(strrchr(p, '\\') + 1, "zenvix.asi"); LoadLibraryA(p); } return TRUE; }
