// Memoria comuna dintre plugin (in joc) si programul cu browserul
#pragma once
#include <windows.h>
enum { EV_MOVE = 1, EV_DOWN, EV_UP, EV_WHEEL, EV_KEYDOWN, EV_KEYUP, EV_CHAR };
struct ZxEv { LONG type, x, y, w, l, mods; };
struct ZxShm {
  DWORD magic; LONG w, h;
  volatile LONG frame, ready, visible;
  volatile LONG inW, inR; ZxEv in[512];           // joc -> browser: mouse si taste
  volatile LONG outW, outR; char out[32][16384];  // pagina -> joc: pagina|["eveniment", ...]
  volatile LONG jsW, jsR; char js[64][8192];      // joc -> pagina, pe bucati: M/E + "pagina\ncod"
  LONG dn; RECT dirty[8];                         // ce s-a schimbat in imagine (sub mutex)
  unsigned char px[4];                            // imaginea, BGRA
};
#define ZX_MAGIC 0x5A584C33
static inline void zxDirty(ZxShm* S, RECT r) { // aduna zonele schimbate; cand nu mai incap, le uneste
  for (LONG i = 0; i < S->dn; i++) { RECT& d = S->dirty[i]; RECT u = { d.left < r.left ? d.left : r.left, d.top < r.top ? d.top : r.top, d.right > r.right ? d.right : r.right, d.bottom > r.bottom ? d.bottom : r.bottom };
    long long au = (long long)(u.right - u.left) * (u.bottom - u.top), a = (long long)(d.right - d.left) * (d.bottom - d.top) + (long long)(r.right - r.left) * (r.bottom - r.top); if (au <= a * 5 / 4 || (S->dn >= 8 && i == 7)) { d = u; return; } }
  S->dirty[S->dn++] = r; }
