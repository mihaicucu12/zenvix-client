// Cerul Zenvix: nori si stele desenate de un shader, in spatele lumii, exact cand jocul isi deseneaza norii.
// Ideea locului din joc: Real Skybox de Junior_Djjr (MIT). Codul, norii si culorile sunt ale noastre.
#pragma once
#include <vector>
#include <cmath>
namespace Sky {
  struct Look { float sun[3] = { 0, .5f, .8f }, day = 1, cover = .2f, rain = 0, stars = 0, power = 1; float top[3] = { .2f, .4f, .8f }, bot[3] = { .6f, .75f, .9f }; float t = 0; };
  static IDirect3DTexture9* noise; static IDirect3DPixelShader9* ps; static IDirect3DStateBlock9* st; static bool bad;
  static void drop() { if (st) { st->Release(); st = 0; } }
  static bool ready(IDirect3DDevice9* d) {
    if (bad) return false; if (!ps && FAILED(d->CreatePixelShader(ps_sky, &ps))) { ps = 0; bad = true; return false; } if (noise) return true;
    const int n = 512; D3DLOCKED_RECT r; if (FAILED(d->CreateTexture(n, n, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &noise, 0))) { noise = 0; bad = true; return false; }
    unsigned s = 77; auto rnd = [&] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / 16777216.f; };
    std::vector<float> c[4]; for (auto& i : c) i.assign(n * n, 0);
    for (int k = 0; k < 3; k++) { float amp = 1; for (int f = 5 << k, o = 0; o < 6 - k; o++, f *= 2, amp *= .52f) { if (f > n) break;  std::vector<float> g(f * f); for (auto& i : g) i = rnd();
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { float X = x * (float)f / n, Y = y * (float)f / n; int a = (int)X, b = (int)Y; float u = X - a, v = Y - b; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); int a1 = (a + 1) % f, b1 = (b + 1) % f; c[k][y * n + x] += amp * ((g[b * f + a] * (1 - u) + g[b * f + a1] * u) * (1 - v) + (g[b1 * f + a] * (1 - u) + g[b1 * f + a1] * u) * v); } }
      float lo = 1e9f, hi = -1e9f; for (float i : c[k]) { lo = std::min(lo, i); hi = std::max(hi, i); } for (float& i : c[k]) i = (i - lo) / (hi - lo);
      if (!k) { std::vector<int> o(n * n); for (int i = 0; i < n * n; i++) o[i] = i; std::sort(o.begin(), o.end(), [&](int a, int b) { return c[0][a] < c[0][b]; }); for (int i = 0; i < n * n; i++) { float q = i / (float)(n * n); c[0][o[i]] = q * .85f + c[0][o[i]] * .15f; } } } // cat e acoperit = exact cat cer
    for (int i = 0; i < 520; i++) { int x = (int)(rnd() * n) % n, y = (int)(rnd() * n) % n; float b = .45f + .55f * rnd() * rnd(); c[3][y * n + x] = b; if (b > .8f) for (int q = 0; q < 4; q++) { int X = (x + (q == 0) - (q == 1) + n) % n, Y = (y + (q == 2) - (q == 3) + n) % n; c[3][Y * n + X] = std::max(c[3][Y * n + X], b * .5f); } }
    std::vector<BYTE> m(n * n * 4); for (int i = 0; i < n * n; i++) { m[i * 4 + 2] = (BYTE)(c[0][i] * 255); m[i * 4 + 1] = (BYTE)(c[1][i] * 255); m[i * 4] = (BYTE)(c[2][i] * 255); m[i * 4 + 3] = (BYTE)(c[3][i] * 255); }
    int w = n; for (DWORD l = 0; l < noise->GetLevelCount(); l++) { if (SUCCEEDED(noise->LockRect(l, &r, 0, 0))) { for (int y = 0; y < w; y++) memcpy((BYTE*)r.pBits + y * r.Pitch, &m[y * w * 4], w * 4); noise->UnlockRect(l); } if (w == 1) break; int h = w / 2; std::vector<BYTE> z(h * h * 4); for (int y = 0; y < h; y++) for (int x = 0; x < h; x++) for (int q = 0; q < 4; q++) z[(y * h + x) * 4 + q] = (BYTE)((m[(y * 2 * w + x * 2) * 4 + q] + m[(y * 2 * w + x * 2 + 1) * 4 + q] + m[((y * 2 + 1) * w + x * 2) * 4 + q] + m[((y * 2 + 1) * w + x * 2 + 1) * 4 + q]) / 4); m = z; w = h; }
    return true; }
  static bool draw(IDirect3DDevice9* d, const Look& k) {
    if (!ready(d)) return false; D3DMATRIX V, P; D3DVIEWPORT9 vp; if (FAILED(d->GetTransform(D3DTS_VIEW, &V)) || FAILED(d->GetTransform(D3DTS_PROJECTION, &P)) || FAILED(d->GetViewport(&vp)) || !P._11 || !P._22) return false;
    if (!st) { if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &st))) { st = 0; bad = true; return false; } } else st->Capture(); // CreateStateBlock retine si starea de acum
    DWORD rs[][2] = { { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_SRCBLEND, D3DBLEND_SRCALPHA }, { D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA }, { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_LIGHTING, 0 }, { D3DRS_FOGENABLE, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_COLORWRITEENABLE, 7 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 } }; for (auto& s : rs) d->SetRenderState((D3DRENDERSTATETYPE)s[0], s[1]);
    DWORD ss[][2] = { { D3DSAMP_MINFILTER, D3DTEXF_LINEAR }, { D3DSAMP_MAGFILTER, D3DTEXF_LINEAR }, { D3DSAMP_MIPFILTER, D3DTEXF_LINEAR }, { D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP }, { D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP }, { D3DSAMP_SRGBTEXTURE, 0 }, { D3DSAMP_MIPMAPLODBIAS, 0 } }; for (auto& s : ss) d->SetSamplerState(0, (D3DSAMPLERSTATETYPE)s[0], s[1]);
    d->SetTexture(0, noise); d->SetVertexShader(0); d->SetPixelShader(ps); d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0));
    float c[16] = { k.sun[0], k.sun[1], k.sun[2], k.day, fmodf(k.t * .00042f, 1), fmodf(k.t * .00023f, 1), k.cover, k.stars, k.top[0], k.top[1], k.top[2], k.rain, k.bot[0], k.bot[1], k.bot[2], k.power }; d->SetPixelShaderConstantF(0, c, 4);
    struct { float x, y, z, r, a, b, c; } q[4]; for (int i = 0; i < 4; i++) { float sx = i & 1 ? 1.f : -1.f, sy = i & 2 ? -1.f : 1.f; float vz = P._34 < 0 ? -1.f : 1.f, vx = (sx - P._31 * vz) / P._11, vy = (sy - P._32 * vz) / P._22; if (P._34) { vx = (sx * P._34 * vz - P._31 * vz) / P._11; vy = (sy * P._34 * vz - P._32 * vz) / P._22; }
      q[i] = { vp.X + (i & 1 ? vp.Width : 0) - .5f, vp.Y + (i & 2 ? vp.Height : 0) - .5f, 1, 1, vx * V._11 + vy * V._12 + vz * V._13, vx * V._21 + vy * V._22 + vz * V._23, vx * V._31 + vy * V._32 + vz * V._33 }; }
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]); st->Apply(); return true; }
}
