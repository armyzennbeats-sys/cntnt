// CNTNT layer and post shaders: BODY (chrome dancers / media), FX, composite.
#pragma once

namespace cntnt::glsl
{
// ------------------------------------------------------------------ BODY: chrome dancers
// Capsules (limbs) and spheres (heads) come from the CPU pose solver, so the tags can follow them.
static const char* dancers = R"(
uniform vec4 uCapA[24];   // xyz = start, w = radius
uniform vec4 uCapB[24];   // xyz = end
uniform int  uCaps;
uniform vec4 uHeads[4];   // xyz centre, w radius
uniform int  uHeadCount;
uniform sampler2D uRoom;  // the room behind, reflected in the chrome
uniform float uFloor;     // 1 = mirror floor at y = -1
float smin (float a, float b, float k) { float h = clamp (0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix (b, a, h) - k * h * (1.0 - h); }
float capsule (vec3 p, vec3 a, vec3 b, float r) { vec3 pa = p - a, ba = b - a; float h = clamp (dot (pa, ba) / dot (ba, ba), 0.0, 1.0); return length (pa - ba * h) - r; }
float map (vec3 p) {
  float d = 1e9;
  for (int i = 0; i < 24; ++i) { if (i >= uCaps) break; d = smin (d, capsule (p, uCapA[i].xyz, uCapB[i].xyz, uCapA[i].w), 0.13); }
  for (int i = 0; i < 4; ++i) { if (i >= uHeadCount) break; d = smin (d, length (p - uHeads[i].xyz) - uHeads[i].w, 0.02); }
  return d;
}
vec3 normalAt (vec3 q) { vec2 e = vec2 (0.0015, 0.0);
  return normalize (vec3 (map (q + e.xyy) - map (q - e.xyy), map (q + e.yxy) - map (q - e.yxy), map (q + e.yyx) - map (q - e.yyx))); }
vec3 env (vec3 r, vec3 n) {
  // polished chrome: a bright studio sky above, a dark floor below, and the actual room tinting the sides
  vec2 uv = clamp (vec2 (0.5) + r.xy * vec2 (0.42, 0.45), 0.0, 1.0);
  vec3 roomC = texture (uRoom, uv).rgb;
  float up = r.y;
  vec3 sky = mix (vec3 (0.55, 0.57, 0.62), vec3 (1.0), smoothstep (0.0, 0.7, up));
  vec3 c = mix (sky, roomC * 1.6 + vec3 (0.05), 0.45 * (1.0 - smoothstep (0.2, 0.9, up)));
  c = mix (c, vec3 (0.02, 0.02, 0.04), smoothstep (-0.05, -0.5, up));              // the dark floor
  c += vec3 (1.0) * pow (max (dot (r, normalize (vec3 (-0.4, 0.8, -0.45))), 0.0), 60.0) * 5.0;
  c += vec3 (0.9, 0.93, 1.0) * pow (max (dot (r, normalize (vec3 (0.6, 0.3, -0.7))), 0.0), 16.0) * 1.2;
  c += uColC * 0.6 * smoothstep (0.2, 0.9, abs (r.x)) * (1.0 - abs (up));            // blue rim from the walls
  return c;
}
bool march (vec3 ro, vec3 rd, out float t) {
  t = 0.0;
  for (int i = 0; i < 90; ++i) { float d = map (ro + rd * t); if (d < 0.0015) return true; t += d * 0.9; if (t > 9.0) break; }
  return false;
}
vec4 scene (vec2 p) {
  vec3 ro = vec3 (sin (uTime * 0.11) * 0.35, 0.25 + 0.05 * sin (uTime * 0.23), -3.0);
  vec3 rd = normalize (vec3 (p * 0.62 * camZoom(), 1.4)); rd.yz *= rot (-0.04);
  float t;
  if (march (ro, rd, t)) {
    vec3 q = ro + rd * t, n = normalAt (q), r = reflect (rd, n);
    float fres = pow (1.0 - max (dot (-rd, n), 0.0), 2.5);
    vec3 c = env (r, n) * (0.7 + 0.3 * fres);
    return vec4 (c, 1.0);
  }
  if (uFloor > 0.5 && rd.y < 0.0) {
    float tf = (-1.0 - ro.y) / rd.y; vec3 hp = ro + rd * tf;
    vec3 rr = reflect (rd, vec3 (0, 1, 0)); float t2;
    if (march (hp + rr * 0.01, rr, t2)) {
      vec3 q = hp + rr * t2, n = normalAt (q);
      vec3 c = env (reflect (rr, n), n);
      float fade = exp (-t2 * 1.6) * 0.55;
      return vec4 (c * fade, fade);
    }
  }
  return vec4 (0.0);
}
)";

// ------------------------------------------------------------------ BODY: camera / video / image
static const char* media = R"(
uniform sampler2D uMedia;
uniform vec2  uMediaSize;
uniform vec2  uCentre;     // -1..1 in frame space
uniform float uScale;      // 1 = fit the frame's height
uniform int   uKey;        // 0 none, 1 dark, 2 blue, 3 green, 4 light
uniform float uKeyAmt;
uniform float uPulse, uShake;
uniform int   uFit;        // 0 fit, 1 fill (crop)
uniform int   uMirror;
vec4 scene (vec2 p) {
  float s = uScale * (1.0 + uPulse);
  vec2 c = uCentre * vec2 (uRes.x / uRes.y, 1.0) + vec2 (uShake * (hash1 (floor (uTime * 30.0)) - 0.5), 0.0) * 0.06;
  float ar = uMediaSize.x / max (1.0, uMediaSize.y), frameAr = uRes.x / uRes.y;
  float h = (uFit == 1) ? max (1.0, frameAr / ar) : min (1.0, frameAr * 0.92 / ar);   // fit: a wide logo fits the width
  vec2 q = (p - c) / (vec2 (ar, 1.0) * h * s) * 0.5 + 0.5;
  if (uMirror == 1) q.x = 1.0 - q.x;
  if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) return vec4 (0.0);
  vec4 m = texture (uMedia, q);
  float a = m.a;
  float l = dot (m.rgb, vec3 (0.299, 0.587, 0.114));
  if (uKey == 1) a *= smoothstep (uKeyAmt * 0.5, uKeyAmt * 0.5 + 0.12, l);
  if (uKey == 4) a *= 1.0 - smoothstep (1.0 - uKeyAmt * 0.5 - 0.12, 1.0 - uKeyAmt * 0.5, l);
  if (uKey == 2 || uKey == 3) {
    float dom = (uKey == 2) ? m.b - max (m.r, m.g) : m.g - max (m.r, m.b);
    a *= 1.0 - smoothstep (0.05 + (1.0 - uKeyAmt) * 0.25, 0.2 + (1.0 - uKeyAmt) * 0.25, dom);
    if (uKey == 2) m.b = min (m.b, max (m.r, m.g) + 0.05); else m.g = min (m.g, max (m.r, m.b) + 0.05);   // despill
  }
  return vec4 (m.rgb * a, a);
}
)";

// ------------------------------------------------------------------ composite: room + body (premultiplied)
static const char* composite = R"(
uniform sampler2D uRoom, uBody;
uniform float uBodyOn;
vec4 scene (vec2 p) {
  vec3 r = texture (uRoom, vUv).rgb;
  vec4 b = texture (uBody, vUv) * uBodyOn;
  return vec4 (r * (1.0 - b.a) + b.rgb, 1.0);
}
)";

// ------------------------------------------------------------------ FX (post)
static const char* fx = R"(
uniform sampler2D uSrc;
uniform sampler2D uGlyphs;
uniform float uTexAmt;   uniform int uTexStyle;    // noise, grain, CRT, thresh
uniform float uDithAmt;  uniform int uDithStyle;   // symbol, star, flower, hex
uniform float uGlassAmt; uniform int uGlassStyle;  // ball, 2x2, full, flower, cross, burst
uniform float uChroma, uStrobe, uInvert;
float sdStar (vec2 p, float r) { float a = atan (p.y, p.x); float k = 0.5 + 0.5 * cos (a * 5.0); return length (p) - r * (0.45 + 0.55 * k); }
float sdFlower (vec2 p, float r) { float a = atan (p.y, p.x); return length (p) - r * (0.6 + 0.4 * abs (cos (a * 3.0))); }
float sdHex (vec2 p, float r) { p = abs (p); return max (p.x * 0.866 + p.y * 0.5, p.y) - r; }
vec2 glass (vec2 uv) {
  vec2 p = uv * 2.0 - 1.0; p.x *= uRes.x / uRes.y;
  vec2 o = vec2 (0.0); float m = 0.0;
  float spin = uTime * 0.3;
  if (uGlassStyle == 0) { float r = length (p); m = smoothstep (0.75, 0.7, r); o = -p * (1.0 - r) * 0.35 * m; }
  else if (uGlassStyle == 1) { vec2 c = fract (uv * 2.0) * 2.0 - 1.0; float r = length (c); m = smoothstep (0.95, 0.9, r); o = -c * (1.0 - r) * 0.18 * m; }
  else if (uGlassStyle == 2) { o = -p * 0.12 * (1.0 - dot (p, p) * 0.3); m = 1.0; }
  else if (uGlassStyle == 3) { vec2 q = p * rot (spin); float d = sdFlower (q, 0.8); m = smoothstep (0.02, -0.02, d); o = -q * 0.25 * m * (0.8 - length (q)); }
  else if (uGlassStyle == 4) { vec2 q = p * rot (spin); float d = min (abs (q.x), abs (q.y)); m = smoothstep (0.35, 0.3, d); o = vec2 (sign (q.x) * step (abs (q.x), 0.35), sign (q.y) * step (abs (q.y), 0.35)) * 0.06 * m; }
  else { float a = atan (p.y, p.x) + spin; float seg = floor (a / (PI / 6.0)); vec2 dir = vec2 (cos (seg * PI / 6.0), sin (seg * PI / 6.0)); m = 1.0; o = dir * 0.04 * length (p); }
  return o * uGlassAmt;
}
vec4 scene (vec2 p) {
  vec2 uv = vUv;
  if (uGlassAmt > 0.0) uv += glass (uv);
  // CRT curvature
  if (uTexStyle == 2 && uTexAmt > 0.0) { vec2 c = uv - 0.5; uv = 0.5 + c * (1.0 + dot (c, c) * 0.25 * uTexAmt); }
  vec3 col;
  if (uChroma > 0.0) {
    vec2 d = (uv - 0.5) * uChroma * 0.025;
    col = vec3 (texture (uSrc, uv + d).r, texture (uSrc, uv).g, texture (uSrc, uv - d).b);
  } else col = texture (uSrc, uv).rgb;
  if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) col = vec3 (0.0);
  // dither: rebuild the picture from small shapes whose size follows brightness
  if (uDithAmt > 0.0) {
    float cell = mix (28.0, 10.0, uDithAmt) * uRes.y / 1080.0;
    vec2 g = gl_FragCoord.xy / cell; vec2 id = floor (g), f = fract (g) - 0.5;
    vec3 cc = texture (uSrc, (id + 0.5) * cell / uRes).rgb;
    float l = dot (cc, vec3 (0.299, 0.587, 0.114));
    float shape;
    if (uDithStyle == 0) { float gi = floor (clamp (l, 0.0, 0.999) * 16.0) + 16.0 * floor (mod (id.x + id.y * 3.0, 4.0));
      vec2 at = vec2 (mod (gi, 16.0), floor (gi / 16.0)); shape = texture (uGlyphs, (at + vec2 (f.x + 0.5, 0.5 - f.y)) / vec2 (16.0, 4.0)).r * step (0.06, l); }
    else if (uDithStyle == 1) shape = smoothstep (0.02, -0.02, sdStar (f, 0.5 * sqrt (l)));
    else if (uDithStyle == 2) shape = smoothstep (0.02, -0.02, sdFlower (f, 0.5 * sqrt (l)));
    else shape = smoothstep (0.02, -0.02, sdHex (f, 0.45 * sqrt (l)));
    vec3 d = cc / max (l, 0.05) * shape * min (1.0, 0.35 + l * 1.6);
    col = mix (col, d, uDithAmt);
  }
  // texture
  if (uTexAmt > 0.0) {
    float n = hash (gl_FragCoord.xy + fract (uTime * 13.7) * 100.0);
    if (uTexStyle == 0) col += (n - 0.5) * 0.35 * uTexAmt;
    else if (uTexStyle == 1) col *= 1.0 + (n - 0.5) * 0.5 * uTexAmt;
    else if (uTexStyle == 2) { float line = 0.65 + 0.35 * sin (gl_FragCoord.y * PI * 0.5); vec3 mask = vec3 (mod (gl_FragCoord.x, 3.0) < 1.0, mod (gl_FragCoord.x + 1.0, 3.0) < 1.0, mod (gl_FragCoord.x + 2.0, 3.0) < 1.0);
      col = mix (col, col * line * (0.6 + 0.8 * mask), uTexAmt); vec2 c = vUv - 0.5; col *= 1.0 - dot (c, c) * uTexAmt; }
    else { float l = dot (col, vec3 (0.333)); float th = step (0.5 - uTexAmt * 0.2, l); col = mix (col, mix (uColA, vec3 (1.0), th), uTexAmt); }
  }
  col = mix (col, vec3 (1.0) - col, uInvert);
  col = mix (col, vec3 (1.0), uStrobe);
  return vec4 (clamp (col, 0.0, 1.0), 1.0);
}
)";

// ------------------------------------------------------------------ blit (preview / readback, optional vertical flip)
static const char* blit = R"(
uniform sampler2D uSrc;
uniform float uFlip;
vec4 scene (vec2 p) { vec2 uv = vUv; if (uFlip > 0.5) uv.y = 1.0 - uv.y; return vec4 (texture (uSrc, uv).rgb, 1.0); }
)";
} // namespace cntnt::glsl
