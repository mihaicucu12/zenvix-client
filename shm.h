// Memoria comuna dintre plugin (in joc) si programul cu browserul
#pragma once
#include <windows.h>
enum { EV_MOVE = 1, EV_DOWN, EV_UP, EV_WHEEL, EV_KEYDOWN, EV_KEYUP, EV_CHAR };
struct ZxEv { LONG type, x, y, w, l, mods; };
struct ZxShm {
  DWORD magic; LONG w, h;
  volatile LONG frame, ready, visible;
  volatile LONG inW, inR; ZxEv in[512];           // joc -> browser: mouse si taste
  volatile LONG outW, outR; char out[16][4096];   // pagina -> joc: ["eveniment", ...]
  volatile LONG jsW, jsR; char js[16][4096];      // joc -> pagina: javascript
  unsigned char px[4];                            // imaginea, BGRA
};
#define ZX_MAGIC 0x5A584C31
