sampler S : register(s0); sampler B : register(s1);
float4 A : register(c0);   // pixel.x, pixel.y, bloom, claritate
float4 G : register(c1);   // luminozitate, contrast, saturatie, vigneta
float4 T : register(c2);
float4 post(float2 uv : TEXCOORD0) : COLOR0 {
  float3 col = tex2D(S, uv).rgb;
  float3 q = tex2D(S, uv + float2(A.x, 0)).rgb + tex2D(S, uv - float2(A.x, 0)).rgb + tex2D(S, uv + float2(0, A.y)).rgb + tex2D(S, uv - float2(0, A.y)).rgb;
  col = saturate(col + (col - q * 0.25) * A.w);
  col = 1 - (1 - col) * (1 - saturate(tex2D(B, uv).rgb * A.z));
  col *= T.rgb * G.x;
  col = lerp(dot(col, float3(0.299, 0.587, 0.114)).xxx, col, G.z);
  col = (col - 0.5) * G.y + 0.5;
  float2 v = uv - 0.5;
  col *= 1 - dot(v, v) * G.w;
  return float4(saturate(col), 1); }
float4 bright(float2 uv : TEXCOORD0) : COLOR0 {
  float3 c = (tex2D(S, uv - A.xy).rgb + tex2D(S, uv + float2(A.x, -A.y)).rgb + tex2D(S, uv + float2(-A.x, A.y)).rgb + tex2D(S, uv + A.xy).rgb) * 0.25;
  float k = saturate((max(c.r, max(c.g, c.b)) - 0.72) / 0.28); return float4(c * k * k, 1); }
float4 blur(float2 uv : TEXCOORD0) : COLOR0 {
  float3 c = tex2D(S, uv).rgb * 0.196;
  c += (tex2D(S, uv + A.xy * 1.41).rgb + tex2D(S, uv - A.xy * 1.41).rgb) * 0.297;
  c += (tex2D(S, uv + A.xy * 3.29).rgb + tex2D(S, uv - A.xy * 3.29).rgb) * 0.095;
  c += (tex2D(S, uv + A.xy * 5.18).rgb + tex2D(S, uv - A.xy * 5.18).rgb) * 0.010; return float4(c, 1); }
