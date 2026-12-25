sampler N : register(s0);              // r,g,b,a = nori la patru marimi, se repeta
float4 sun : register(c0);             // directia soarelui (lume), w = cat e de zi
float4 mv : register(c1);              // deplasarea norilor x,y ; z = cat e acoperit ; w = stele
float4 top : register(c2);             // culoarea cerului sus ; w = ploaie
float4 bot : register(c3);             // culoarea cerului jos ; w = taria
float dens(float2 p) { float4 a = tex2D(N, p + mv.xy); float4 b = tex2D(N, p * 3.1 + mv.xy * 1.7); return a.r * 0.70 + b.g * 0.20 + b.b * 0.10; }
float4 sky(float3 v : TEXCOORD0) : COLOR0 {
  float3 d = normalize(v);
  float h = saturate(d.z);
  float2 p = d.xy / (d.z + 0.14) * 0.22;
  float n = dens(p);
  float lo = lerp(0.74, 0.14, mv.z);
  float c = smoothstep(lo, lo + 0.20, n);
  float thick = saturate((n - lo) * 2.2);
  float lit = saturate(0.55 + (n - dens(p + sun.xy * 0.016)) * 3.0);
  float s = saturate(dot(d, sun.xyz));
  float3 day = lerp(bot.rgb * 0.50 + 0.14, float3(1.0, 0.985, 0.96), lit) * lerp(1.0, 0.62, thick * (0.12 + mv.z * 0.88));
  float low = saturate(1 - abs(sun.z) * 3.4);
  day *= lerp(float3(1, 1, 1), float3(1.12, 0.80, 0.60), low * (0.35 + 0.65 * s));
  float3 night = (top.rgb + bot.rgb) * 0.7 + 0.05 + 0.04 * lit;
  float3 col = lerp(night, day, sun.w);
  col += pow(s, 24) * (1 - thick) * 0.45 * sun.w * float3(1, 0.9, 0.75);
  col = lerp(col, bot.rgb * 0.75 + 0.05, top.w * 0.6);
  float a = c * smoothstep(0.015, 0.17, d.z) * bot.w * (0.90 + 0.10 * lit);
  float2 q = d.xy / (1 + d.z) * 2.4;
  float st = tex2D(N, q).a; st = saturate(st * 1.35 - 0.12) * mv.w * (1 - a) * smoothstep(0.02, 0.3, d.z);
  float o = saturate(a + st);
  return float4(saturate((col * a + float3(0.92, 0.96, 1) * st) / max(o, 0.001)), o);
}
