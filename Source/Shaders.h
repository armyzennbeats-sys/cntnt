// CNTNT shaders (GLSL 1.50 core: macOS needs a 3.2 core profile, Windows takes the same code).
// Every ROOM (visual mode) is one fragment shader with 8 styles chosen by uVariant.
#pragma once

namespace cntnt::glsl
{
// ------------------------------------------------------------------ shared
static const char* vertex = R"(#version 150
in vec2 aPos;
out vec2 vUv;
void main() { vUv = aPos * 0.5 + 0.5; gl_Position = vec4 (aPos, 0.0, 1.0); }
)";

static const char* common = R"(#version 150
in vec2 vUv;
out vec4 fragColor;
uniform vec2  uRes;          // target size in pixels
uniform float uTime;         // seconds
uniform float uBeat, uBeatPhase, uBar, uKick, uBass, uSnare, uHats, uVox, uLevel, uOnset;
uniform float uIntensity;    // 0..1 how hard it reacts
uniform float uParam;        // the mode's own knob (glow, speed, density...)
uniform int   uVariant;      // style 0..7
uniform vec3  uColA, uColB, uColC;
uniform sampler2D uBands;    // 32 x 1, red = band level
uniform sampler2D uWave;     // 1024 x 1, red = left, green = right (-1..1 mapped to 0..1)
uniform sampler2D uImage;    // the user's picture / logo
uniform float uHasImage;
uniform vec2  uImageSize;
uniform float uSeed;

const float PI = 3.14159265;
float hash (vec2 p) { p = fract (p * vec2 (123.34, 456.21)); p += dot (p, p + 45.32); return fract (p.x * p.y); }
float hash1 (float n) { return fract (sin (n * 91.345) * 47453.5453); }
float noise (vec2 p) { vec2 i = floor (p), f = fract (p); f = f * f * (3.0 - 2.0 * f);
  return mix (mix (hash (i), hash (i + vec2 (1, 0)), f.x), mix (hash (i + vec2 (0, 1)), hash (i + vec2 (1, 1)), f.x), f.y); }
float fbm (vec2 p) { float v = 0.0, a = 0.5; for (int i = 0; i < 5; ++i) { v += a * noise (p); p *= 2.03; a *= 0.5; } return v; }
float band (float x) { return texture (uBands, vec2 (clamp (x, 0.0, 1.0), 0.5)).r; }
vec2  wave (float x) { return texture (uWave, vec2 (clamp (x, 0.0, 1.0), 0.5)).rg * 2.0 - 1.0; }
float react (float v) { return v * mix (0.25, 1.6, uIntensity); }
vec2  aspectUv() { vec2 p = vUv * 2.0 - 1.0; p.x *= uRes.x / uRes.y; return p; }   // centred, height = 2
vec4  image (vec2 uv) { return texture (uImage, uv); }
// fit the user's image into a box centred at c with half-height h (keeps its aspect)
vec4  imageAt (vec2 p, vec2 c, float h) {
  float ar = uImageSize.x / max (1.0, uImageSize.y);
  h = min (h, 0.92 * (uRes.x / uRes.y) / ar);   // a wide logo still fits across the frame
  vec2 q = (p - c) / vec2 (h * ar, h) * 0.5 + 0.5;
  if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0 || uHasImage < 0.5) return vec4 (0.0);
  return image (q); }
// tall frames pull the camera back so the room and the dancers still fit across
float camZoom() { return max (1.0, 0.72 / (uRes.x / uRes.y)); }
mat2 rot (float a) { float c = cos (a), s = sin (a); return mat2 (c, -s, s, c); }
vec3 tonemap (vec3 c) { return c / (1.0 + c * 0.15); }
)";

// ------------------------------------------------------------------ ROOM 0: Blue Room (tiled room, mirror floor)
static const char* room = R"(
// perspective box room; the floor reflects the walls (the body layer adds its own reflection)
vec3 roomColor (vec3 ro, vec3 rd, out float floorMask) {
  floorMask = 0.0;
  float tiles = (uVariant == 1) ? 6.0 : (uVariant == 2) ? 2.0 : 3.6;
  // back wall z = 4, floor y = -1, side walls x = +-3.2, ceiling y = 3
  vec3 col = vec3 (0.0); float tBest = 1e9; vec3 n = vec3 (0.0); vec3 hp = vec3 (0.0);
  float tb = (4.0 - ro.z) / rd.z; if (tb > 0.0 && tb < tBest) { tBest = tb; n = vec3 (0, 0, -1); }
  float tf = (-1.0 - ro.y) / rd.y; if (rd.y < 0.0 && tf > 0.0 && tf < tBest) { tBest = tf; n = vec3 (0, 1, 0); }
  float tc = (3.0 - ro.y) / rd.y; if (rd.y > 0.0 && tc < tBest) { tBest = tc; n = vec3 (0, -1, 0); }
  float ts = ((rd.x > 0.0 ? 3.2 : -3.2) - ro.x) / rd.x; if (ts > 0.0 && ts < tBest) { tBest = ts; n = vec3 (rd.x > 0.0 ? -1.0 : 1.0, 0, 0); }
  hp = ro + rd * tBest;
  vec2 st = n.z != 0.0 ? hp.xy : (n.y != 0.0 ? hp.xz : hp.zy);
  vec2 g = fract (st * tiles / 3.2);
  float grout = smoothstep (0.0, 0.035, g.x) * smoothstep (0.0, 0.035, g.y) * smoothstep (1.0, 0.965, g.x) * smoothstep (1.0, 0.965, g.y);
  vec3 base = uColA;
  // light: a soft key from the top, pulses on the kick, a sweep on the bar
  float light = 0.55 + 0.45 * smoothstep (-1.0, 3.0, hp.y);
  float pulse = react (uKick) * 0.55;
  if (uVariant == 3) pulse += react (uSnare) * 0.6 * step (0.5, hash (floor (st * tiles / 3.2) + floor (uTime * 4.0)));
  if (uVariant == 4) { float sweep = exp (-pow ((st.x * 0.3 - (fract (uBar) * 2.6 - 1.3)) * 3.0, 2.0)); pulse += sweep * 0.8 * uIntensity; }
  if (uVariant == 5) { vec2 cell = floor (st * tiles / 3.2); float b = band (fract (hash (cell) * 7.0)); pulse += b * b * 1.2 * uIntensity; }
  vec3 tileCol = base * (light + pulse) * (0.82 + 0.18 * hash (floor (st * tiles / 3.2)));
  if (uVariant == 6) tileCol = mix (tileCol, uColC * 0.9, 0.5 + 0.5 * sin (st.x * 0.6 + uTime * 0.7));
  if (uVariant == 7) tileCol *= 0.35 + react (uLevel) * 0.9;
  col = mix (vec3 (0.0), tileCol, grout);
  float fog = exp (-0.04 * tBest);
  col *= fog;
  if (n.y > 0.5) floorMask = 1.0;
  return col;
}
vec4 scene (vec2 p) {
  float cam = uVariant == 2 ? 0.35 : 0.0;
  vec3 ro = vec3 (sin (uTime * 0.11) * 0.35 + cam, 0.25 + 0.05 * sin (uTime * 0.23), -3.0);
  vec3 rd = normalize (vec3 (p * 0.62 * camZoom(), 1.4));
  rd.yz *= rot (-0.04);
  float fm; vec3 col = roomColor (ro, rd, fm);
  if (fm > 0.5) {
    // mirror floor: reflect the room, darker and blurred by a touch of noise
    float tf = (-1.0 - ro.y) / rd.y; vec3 hp = ro + rd * tf;
    vec3 rr = reflect (rd, vec3 (0, 1, 0)); rr.xz += (noise (hp.xz * 8.0) - 0.5) * 0.02;
    float fm2; vec3 refl = roomColor (hp + vec3 (0, 0.001, 0), rr, fm2);
    col = mix (col * 0.35, refl, 0.55);
  }
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 1: Scope (oscilloscope)
static const char* scope = R"(
float lineGlow (float d, float w) { return w / (abs (d) + w) ; }
vec4 scene (vec2 p) {
  vec3 bg = uColA * 0.08;
  vec3 col = bg;
  float glow = mix (0.004, 0.03, uParam);
  float amp = 0.55 * mix (0.6, 1.8, uIntensity);
  if (uVariant <= 1) {            // 0 line, 1 mirrored
    float x = vUv.x; vec2 w = wave (x);
    float d = p.y - w.x * amp; col += uColB * lineGlow (d, glow) * 0.6;
    if (uVariant == 1) col += uColC * lineGlow (p.y + w.y * amp, glow) * 0.5;
  } else if (uVariant == 2 || uVariant == 3) {   // 2 circle, 3 circle + bars
    float r = length (p), a = atan (p.y, p.x) / (2.0 * PI) + 0.5;
    float wr = 0.55 + wave (a).x * 0.25 * amp + react (uKick) * 0.08;
    col += uColB * lineGlow (r - wr, glow) * 0.7;
    if (uVariant == 3) { float b = band (abs (a * 2.0 - 1.0)); col += uColC * smoothstep (0.01, 0.0, abs (r - (0.85 + b * 0.35)) - 0.01) * 0.8; }
  } else if (uVariant == 4) {     // lissajous XY (stereo)
    float best = 1e9;
    for (int i = 0; i < 256; ++i) { float t = float (i) / 256.0; vec2 w = wave (t); vec2 q = vec2 (w.x - w.y, w.x + w.y) * 0.7 * amp; best = min (best, length (p - q)); }
    col += uColB * lineGlow (best, glow * 0.7);
  } else if (uVariant == 5) {     // spiral
    float r = length (p), a = atan (p.y, p.x);
    float s = fract ((r * 6.0 - a / (2.0 * PI)) - uTime * 0.2);
    float w = wave (fract (r * 0.8)).x * amp * 0.06;
    col += uColB * lineGlow (abs (s - 0.5) * 0.18 - w, glow);
  } else if (uVariant == 6) {     // stacked lines (history)
    for (int k = 0; k < 6; ++k) { float y0 = (float (k) - 2.5) * 0.3; float d = p.y - y0 - wave (fract (vUv.x + float (k) * 0.13)).x * amp * 0.35; col += mix (uColB, uColC, float (k) / 5.0) * lineGlow (d, glow * 0.6) * 0.35; }
  } else {                        // 7 dots
    vec2 g = vec2 (vUv.x * 96.0, p.y); float x = (floor (g.x) + 0.5) / 96.0; float y = wave (x).x * amp;
    col += uColB * smoothstep (0.02, 0.0, length (vec2 (fract (g.x) - 0.5, (p.y - y) * 24.0)) * 0.04);
  }
  col += uColA * react (uKick) * 0.12;
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 2: Meter (spectrum)
static const char* meter = R"(
vec4 scene (vec2 p) {
  vec3 col = uColA * 0.06;
  float n = (uVariant == 2) ? 24.0 : 32.0;
  if (uVariant == 0 || uVariant == 1 || uVariant == 2) {   // bars / mirrored / LED blocks
    float i = floor (vUv.x * n), fx = fract (vUv.x * n);
    float b = band ((i + 0.5) / n) * mix (0.7, 1.15, uIntensity);
    float y = (uVariant == 1) ? abs (vUv.y - 0.5) * 2.0 : vUv.y;
    float on = step (y, b) * smoothstep (0.08, 0.14, fx) * smoothstep (0.92, 0.86, fx);
    if (uVariant == 2) on *= step (0.18, fract (y * 18.0));
    col = mix (col, mix (uColB, uColC, y), on);
  } else if (uVariant == 3) {      // radial bars
    float r = length (p), a = atan (p.y, p.x) / (2.0 * PI) + 0.5;
    float i = floor (a * 64.0), fa = fract (a * 64.0);
    float b = band (abs ((i + 0.5) / 64.0 * 2.0 - 1.0));
    float on = step (0.35, r) * step (r, 0.35 + b * 0.6) * smoothstep (0.1, 0.2, fa) * smoothstep (0.9, 0.8, fa);
    col = mix (col, mix (uColB, uColC, b), on);
    col += uColB * smoothstep (0.36, 0.34, r) * react (uKick) * 0.5;
  } else if (uVariant == 4) {      // mountains
    for (int k = 0; k < 4; ++k) { float s = float (k) * 0.08; float h = band (vUv.x * (1.0 - s) + s * 0.5) * (0.7 - float (k) * 0.12) * mix (0.7, 1.2, uIntensity); if (vUv.y < h + float (k) * 0.05) col = mix (uColB, uColA, float (k) / 4.0) * (1.0 - float (k) * 0.18); }
  } else if (uVariant == 5) {      // dot matrix
    vec2 g = vec2 (vUv.x * 32.0, vUv.y * 18.0); vec2 c = floor (g); float b = band ((c.x + 0.5) / 32.0);
    float on = step (c.y / 18.0, b); float d = length (fract (g) - 0.5);
    col = mix (col, mix (uColB, uColC, c.y / 18.0), on * smoothstep (0.4, 0.3, d));
  } else if (uVariant == 6) {      // centre bloom: low in the middle, highs to the edges
    float x = abs (vUv.x - 0.5) * 2.0; float b = band (x); float h = abs (vUv.y - 0.5) * 2.0;
    col = mix (col, mix (uColB, uColC, x), smoothstep (b + 0.01, b - 0.01, h));
  } else {                          // 7 the living wordmark: five block letters filled by bands
    float w = 0.17; float i = floor (vUv.x / 0.2); float lx = fract (vUv.x / 0.2);
    float b = band (0.1 + i * 0.18) * 0.85 + react (uKick) * 0.1;
    float inLetter = step (0.08, lx) * step (lx, 0.92) * step (0.2, vUv.y) * step (vUv.y, 0.8);
    col = mix (col, uColB * 0.18, inLetter);
    col = mix (col, mix (uColB, uColC, vUv.y), inLetter * step (vUv.y, 0.2 + 0.6 * b));
  }
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 3: Chrome (raymarched metal blobs)
static const char* chrome = R"(
float smin (float a, float b, float k) { float h = clamp (0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix (b, a, h) - k * h * (1.0 - h); }
float map (vec3 q) {
  float t = uTime * 0.6, d = 1e9;
  int n = (uVariant == 0) ? 1 : (uVariant == 1 ? 4 : (uVariant == 2 ? 7 : 3));
  if (uVariant == 3) { vec3 r = q; r.xy *= rot (t * 0.5); r.xz *= rot (t * 0.3); vec2 tq = vec2 (length (r.xz) - 0.9 - react (uBass) * 0.2, r.y); return length (tq) - 0.28 - react (uKick) * 0.08; }
  if (uVariant == 4) { float s = length (q) - 0.9 - react (uKick) * 0.25 - 0.1 * sin (q.x * 6.0 + t * 2.0) * sin (q.y * 5.0 - t) * (0.3 + react (uBass)); return s * 0.7; }
  for (int i = 0; i < 7; ++i) {
    if (i >= n) break;
    float fi = float (i);
    vec3 c = vec3 (sin (t * (0.7 + fi * 0.13) + fi * 2.1), cos (t * (0.5 + fi * 0.17) + fi * 1.3), sin (t * 0.3 + fi)) * (n == 1 ? 0.0 : 0.75);
    float r = (n == 1 ? 0.85 : 0.42) + react (fi < 2.0 ? uKick : uSnare) * 0.18 + react (uBass) * 0.08;
    d = smin (d, length (q - c) - r, 0.45);
  }
  return d;
}
vec3 envRoom (vec3 rd) {   // the blue room, as a reflection
  vec2 g = fract (vec2 (atan (rd.x, rd.z) * 3.0, rd.y * 4.0));
  float grout = smoothstep (0.0, 0.04, g.x) * smoothstep (0.0, 0.04, g.y);
  vec3 c = mix (vec3 (0.02), uColA * (0.6 + 0.6 * max (rd.y, 0.0)), grout);
  c = mix (c, mix (vec3 (0.6), vec3 (1.0), smoothstep (0.0, 0.8, rd.y)), smoothstep (-0.1, 0.5, rd.y) * 0.55);
  c += vec3 (1.0) * pow (max (dot (rd, normalize (vec3 (0.3, 0.8, -0.5))), 0.0), 40.0) * 3.0;
  return c;
}
vec4 scene (vec2 p) {
  vec3 ro = vec3 (0.0, 0.0, -3.2), rd = normalize (vec3 (p * 0.55, 1.0));
  float t = 0.0; bool hit = false;
  for (int i = 0; i < 80; ++i) { float d = map (ro + rd * t); if (d < 0.001) { hit = true; break; } t += d; if (t > 8.0) break; }
  vec3 col = (uVariant >= 5) ? envRoom (rd) * 0.7 : mix (uColA * 0.15, uColA * 0.5, vUv.y);
  if (uVariant == 6) col = vec3 (0.0);
  if (uVariant == 7) col = mix (uColA, uColC, vUv.y) * 0.4;
  if (hit) {
    vec3 q = ro + rd * t; vec2 e = vec2 (0.002, 0.0);
    vec3 n = normalize (vec3 (map (q + e.xyy) - map (q - e.xyy), map (q + e.yxy) - map (q - e.yxy), map (q + e.yyx) - map (q - e.yyx)));
    vec3 r = reflect (rd, n);
    float fres = pow (1.0 - max (dot (-rd, n), 0.0), 3.0);
    col = envRoom (r) * (0.75 + 0.25 * fres) + uColB * fres * 0.25;
  }
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 4: Space (stars, warp, tunnel)
static const char* space = R"(
vec4 scene (vec2 p) {
  vec3 col = vec3 (0.0);
  float speed = mix (0.2, 2.0, uParam) * (1.0 + react (uBass));
  if (uVariant == 0 || uVariant == 1) {   // starfield / warp
    for (int layer = 0; layer < 4; ++layer) {
      float z = fract (float (layer) * 0.25 - uTime * speed * 0.08);
      vec2 q = p / (z * 1.5 + 0.05);
      vec2 cell = floor (q * 6.0); vec2 f = fract (q * 6.0) - 0.5;
      float h = hash (cell + float (layer) * 13.0);
      vec2 off = vec2 (hash (cell + 1.7), hash (cell + 3.1)) - 0.5;
      float d = length ((f - off * 0.7) * (uVariant == 1 ? vec2 (1.0, 1.0) : vec2 (1.0)));
      float star = smoothstep (0.12 * (1.0 - z) + 0.02, 0.0, d) * step (0.55, h) * (1.0 - z);
      if (uVariant == 1) { vec2 dir = normalize (q + 1e-4); float streak = smoothstep (0.03, 0.0, abs (dot (f - off * 0.7, vec2 (-dir.y, dir.x)))) * smoothstep (0.4, 0.0, abs (dot (f - off * 0.7, dir))); star = max (star, streak * step (0.6, h) * (1.0 - z) * react (uLevel)); }
      col += mix (vec3 (1.0), mix (uColB, uColC, h), 0.4) * star * 3.0;
    }
    col += uColA * 0.25 * react (uKick) * (1.0 - length (p) * 0.4);
  } else if (uVariant == 2 || uVariant == 3) {   // tunnel rings / square tunnel
    float r = (uVariant == 2) ? length (p) : max (abs (p.x), abs (p.y));
    float a = atan (p.y, p.x);
    float z = 0.35 / max (r, 0.01) + uTime * speed;
    float ring = smoothstep (0.08, 0.0, abs (fract (z) - 0.5) - 0.38);
    float seg = step (0.5, fract (a / PI * 8.0 + z * 0.25));
    col = mix (uColA * 0.2, mix (uColB, uColC, seg), ring) * smoothstep (0.0, 0.6, r) * (0.6 + react (uKick));
  } else if (uVariant == 4) {     // galaxy swirl
    float r = length (p), a = atan (p.y, p.x);
    float arms = sin (a * 3.0 + log (r + 0.05) * 6.0 - uTime * speed);
    float dust = fbm (vec2 (a * 2.0, r * 4.0 - uTime * 0.2));
    col = mix (uColA, uColC, dust) * smoothstep (0.2, 1.0, arms * 0.5 + 0.5) * exp (-r * 1.4) * (1.5 + react (uBass));
    col += vec3 (1.0) * exp (-r * 12.0) * (1.0 + react (uKick));
  } else if (uVariant == 5) {     // strobe field
    float h = hash (floor (p * 20.0) + floor (uTime * 10.0));
    col = uColB * step (0.985 - react (uHats) * 0.05, h) * 1.5;
  } else if (uVariant == 6) {     // outlines of your image flying past
    for (int k = 0; k < 5; ++k) {
      float z = fract (float (k) * 0.2 - uTime * speed * 0.06);
      vec4 im = imageAt (p, vec2 (0.0), 1.6 * z + 0.05);
      float edge = im.a * (1.0 - smoothstep (0.2, 0.5, length (im.rgb - 0.5)));
      col += mix (uColB, uColC, z) * edge * (1.0 - z) * 0.9;
    }
  } else {                        // 7 nebula
    float n = fbm (p * 1.5 + vec2 (uTime * 0.05, 0.0));
    col = mix (uColA * 0.2, uColC, n * n) * (0.8 + react (uLevel));
    vec2 cell = floor (p * 40.0); col += vec3 (1.0) * step (0.995, hash (cell)) * (0.5 + react (uHats));
  }
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 5: Plasma (bending light beams, liquid)
static const char* plasma = R"(
vec4 scene (vec2 p) {
  float t = uTime * mix (0.2, 1.2, uParam);
  vec3 col;
  if (uVariant == 0 || uVariant == 1) {      // classic plasma / sharp bands
    float v = sin (p.x * 3.0 + t) + sin (p.y * 4.0 - t * 1.3) + sin ((p.x + p.y) * 2.5 + t * 0.7) + sin (length (p) * 5.0 - t * 2.0 - react (uKick) * 2.0);
    float s = (uVariant == 1) ? step (0.0, sin (v * 2.0)) : 0.5 + 0.5 * sin (v * PI * 0.5);
    col = mix (uColA, uColB, s); col = mix (col, uColC, 0.5 + 0.5 * sin (v + t));
  } else if (uVariant <= 4) {               // 2 beams, 3 ribbons, 4 rings of light
    col = uColA * 0.08;
    for (int k = 0; k < 6; ++k) {
      float fk = float (k);
      float y = sin (p.x * (1.5 + fk * 0.3) + t * (1.0 + fk * 0.2) + fk) * (0.3 + react (band (fk / 6.0)) * 0.4) + (fk - 2.5) * (uVariant == 3 ? 0.12 : 0.0);
      float d = (uVariant == 4) ? abs (length (p) - (0.3 + fk * 0.15) - sin (atan (p.y, p.x) * 4.0 + t + fk) * 0.05 * (1.0 + react (uBass))) : abs (p.y - y);
      col += mix (uColB, uColC, fk / 5.0) * 0.012 / (d + 0.008) * (0.5 + react (uLevel) * 0.5);
    }
  } else if (uVariant == 5) {               // liquid (domain-warped noise)
    vec2 q = vec2 (fbm (p + t * 0.1), fbm (p + 5.2 - t * 0.1));
    float n = fbm (p + 2.0 * q + react (uBass) * 0.4);
    col = mix (uColA, uColB, smoothstep (0.3, 0.7, n)); col = mix (col, uColC, smoothstep (0.65, 0.9, n));
  } else if (uVariant == 6) {               // interference rings from two points
    vec2 a = vec2 (sin (t * 0.7), cos (t * 0.5)) * 0.6, b = -a;
    float v = sin (length (p - a) * 18.0 - t * 4.0) + sin (length (p - b) * 18.0 - t * 4.0 - react (uKick) * 3.0);
    col = mix (uColA * 0.2, uColB, smoothstep (0.5, 1.5, v));
  } else {                                   // 7 aurora
    float n = fbm (vec2 (p.x * 1.2 + t * 0.2, t * 0.1));
    float curtain = exp (-pow ((p.y - (n - 0.4)) * 3.0, 2.0)) * (0.6 + react (uVox));
    col = mix (vec3 (0.0), mix (uColB, uColC, vUv.x), curtain) + uColA * 0.1;
  }
  col *= 0.8 + react (uKick) * 0.35;
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 6: Lava (slow morphing blobs)
static const char* lava = R"(
vec4 scene (vec2 p) {
  float t = uTime * mix (0.15, 0.8, uParam);
  float f = 0.0;
  int n = 6 + uVariant;
  for (int i = 0; i < 14; ++i) {
    if (i >= n) break;
    float fi = float (i);
    vec2 c = vec2 (sin (t * (0.4 + fi * 0.07) + fi * 1.7) * 0.9, sin (t * (0.3 + fi * 0.05) + fi * 2.9) * 0.8);
    float r = 0.18 + 0.05 * sin (fi) + react (uBass) * 0.12 + (fi < 2.0 ? react (uKick) * 0.1 : 0.0);
    f += r * r / dot (p - c, p - c);
  }
  float edge = smoothstep (0.9, 1.1, f);
  vec3 col = mix (uColA * 0.15, uColB, edge);
  col = mix (col, uColC, smoothstep (1.6, 3.0, f) * 0.8);
  col += react (uHats) * 0.15 * edge * noise (p * 30.0 + t * 10.0);   // highs add shimmer
  if (uVariant >= 4) col = mix (col, vec3 (1.0), smoothstep (0.02, 0.0, abs (f - 1.0)) * 0.7);   // outline styles
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 7: Code (falling glyphs)
static const char* code = R"(
uniform sampler2D uGlyphs;   // 16 x 4 grid of glyphs
vec4 scene (vec2 p) {
  float cols = (uVariant == 1) ? 60.0 : (uVariant == 2 ? 24.0 : 40.0);
  vec2 g = vec2 (vUv.x * cols, vUv.y * cols * uRes.y / uRes.x);
  vec2 c = floor (g), f = fract (g);
  float speed = (2.0 + hash (vec2 (c.x, 1.0)) * 6.0) * mix (0.4, 2.0, uParam) * (1.0 + react (uBass) * 0.8);
  float head = fract (hash (vec2 (c.x, 7.0)) - uTime * speed * 0.03);
  float y = vUv.y;
  float trail = fract (y - head); float on = smoothstep (0.6, 0.0, trail);
  float gi = floor (hash (c + floor (uTime * (uVariant == 3 ? 12.0 : 4.0) + hash (c) * 10.0)) * 64.0);
  vec2 cell = vec2 (mod (gi, 16.0), floor (gi / 16.0));
  float glyph = texture (uGlyphs, (cell + vec2 (f.x, 1.0 - f.y)) / vec2 (16.0, 4.0)).r;
  vec3 col = mix (uColA, uColB, on) * glyph * on;
  col += vec3 (1.0) * glyph * smoothstep (0.03, 0.0, trail) * (0.6 + react (uKick));
  if (uVariant == 4) col *= step (0.5, band (c.x / cols)) + 0.15;
  if (uVariant >= 5) { vec4 im = imageAt (p, vec2 (0.0), 0.9); col = mix (col, col * 1.8 + uColC * glyph * 0.6, im.a * dot (im.rgb, vec3 (0.33))); }
  if (uVariant == 6) col = mix (col, vec3 (glyph) * uColC, 0.4);
  if (uVariant == 7) col = vec3 (dot (col, vec3 (0.33))) * mix (uColB, vec3 (1.0), 0.3);
  return vec4 (tonemap (col), 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 8: Pixel (8-bit grid)
static const char* pixel = R"(
vec4 scene (vec2 p) {
  float px = mix (64.0, 10.0, clamp (react (uLevel) * 0.8 + uParam * 0.4, 0.0, 1.0));
  if (uVariant >= 4) px = 48.0 - react (uKick) * 30.0;
  vec2 g = floor (vUv * vec2 (px, px * uRes.y / uRes.x)) / vec2 (px, px * uRes.y / uRes.x);
  vec2 q = g * 2.0 - 1.0; q.x *= uRes.x / uRes.y;
  vec3 col;
  if (uVariant == 0 || uVariant == 4) {          // pixel plasma
    float v = sin (q.x * 3.0 + uTime) + sin (q.y * 3.0 - uTime * 1.2) + band (g.x);
    float lv = floor ((0.5 + 0.25 * v) * 4.0) / 4.0;
    col = mix (uColA, uColB, lv); if (lv > 0.7) col = uColC;
  } else if (uVariant == 1 || uVariant == 5) {   // pixel bars
    float b = band (g.x); col = (g.y < b) ? mix (uColB, uColC, g.y) : uColA * 0.15;
  } else if (uVariant == 2 || uVariant == 6) {   // your image, pixelated and colour-cycled
    vec4 im = imageAt (q, vec2 (0.0), 0.9);
    float l = dot (im.rgb, vec3 (0.3, 0.59, 0.11)); float lv = floor (l * 4.0) / 4.0;
    col = mix (uColA * 0.15, mix (uColB, uColC, fract (lv + uBar)), im.a * step (0.01, lv + 0.01));
  } else {                                        // 3 / 7 sprite invaders
    vec2 c = floor (g * 12.0); float h = hash (c + floor (uTime * 2.0));
    col = mix (uColA * 0.1, uColB, step (0.75 - react (uKick) * 0.2, h));
  }
  // pixel grid lines
  vec2 f = fract (vUv * vec2 (px, px * uRes.y / uRes.x));
  col *= 0.85 + 0.15 * step (0.08, min (f.x, f.y));
  return vec4 (col, 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 9: TV (static, scanlines, dropouts)
static const char* tv = R"(
vec4 scene (vec2 p) {
  vec2 uv = vUv;
  float roll = (uVariant == 1) ? fract (uTime * 0.3) : 0.0;
  float tear = (hash (vec2 (floor (uv.y * 40.0), floor (uTime * 15.0))) - 0.5) * react (uSnare) * 0.08;
  uv.x += tear;
  float lines = 0.75 + 0.25 * sin (uv.y * uRes.y * 1.4);
  float snow = hash (uv * uRes + uTime * 100.0);
  vec3 col;
  vec4 im = imageAt ((uv * 2.0 - 1.0) * vec2 (uRes.x / uRes.y, 1.0), vec2 (0.0), 0.85);
  if (uVariant == 0 || uVariant == 1) col = mix (vec3 (snow) * 0.6, uColB * snow, 0.3) * (0.4 + react (uLevel) * 0.8);
  else if (uVariant == 2) col = mix (uColA * 0.3, im.rgb, im.a) + snow * 0.15;   // your picture on TV
  else if (uVariant == 3) { float bars = floor (uv.x * 7.0); col = vec3 (hash1 (bars), hash1 (bars + 2.0), hash1 (bars + 5.0)); col = mix (col, uColB, 0.3); }
  else if (uVariant == 4) { float b = band (uv.x); col = mix (uColA * 0.2, uColB, step (abs (uv.y - 0.5) * 2.0, b)) + snow * 0.2; }
  else if (uVariant == 5) col = mix (uColA, uColC, step (0.5, fract (uv.y * 3.0 + uTime * 0.2))) * 0.6 + snow * 0.25;
  else if (uVariant == 6) col = vec3 (dot (mix (vec3 (snow), im.rgb, im.a * 0.8), vec3 (0.33))) * uColC;
  else col = uColA * (0.3 + 0.7 * smoothstep (0.4, 0.6, fract (uv.y - roll))) + snow * 0.3;
  // dropout: a black band on the snare
  float drop = step (0.6, react (uSnare)) * step (abs (uv.y - fract (uTime * 0.7)), 0.05);
  col *= (1.0 - drop) * lines;
  // vignette and curvature tint
  vec2 v = vUv - 0.5; col *= 1.0 - dot (v, v) * 1.2;
  return vec4 (col, 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 10: Wash (flat colour, gradients, strobes)
static const char* wash = R"(
vec4 scene (vec2 p) {
  vec3 col;
  float k = react (uKick), l = react (uLevel);
  if (uVariant == 0) col = mix (uColA * 0.25, uColA, l);
  else if (uVariant == 1) col = mix (uColA, uColB, vUv.y + 0.3 * sin (uTime * 0.5));
  else if (uVariant == 2) col = mix (uColA, uColB, step (0.5, fract (float (int (uBeat > 0.5)) + floor (uBar * 4.0) * 0.5)));
  else if (uVariant == 3) col = mix (uColA, vec3 (1.0), step (0.6, k));
  else if (uVariant == 4) col = mix (uColA, uColB, smoothstep (0.0, 1.0, length (p) * 0.6 - l * 0.4));
  else if (uVariant == 5) { float i = floor (vUv.x * 4.0); col = mix (uColA, uColB, step (0.5, band (i / 4.0 + 0.1))); }
  else if (uVariant == 6) col = mix (uColA, uColC, 0.5 + 0.5 * sin (uTime * 0.8 + length (p) * 2.0 - k * 2.0));
  else col = (fract (uBar * 4.0) < 0.5) ? uColA : uColB;
  return vec4 (col, 1.0);
}
)";

// ------------------------------------------------------------------ ROOM 11: Picture (your image as the hero)
static const char* picture = R"(
vec4 scene (vec2 p) {
  vec3 col = uColA * 0.25;
  float zoom = 1.0 + react (uKick) * 0.08;
  vec2 q = p / zoom;
  if (uVariant == 1) q.x += sin (q.y * 20.0 + uTime * 3.0) * 0.02 * react (uBass);           // wobble
  if (uVariant == 2) { float s = floor (q.y * 12.0); q.x += (hash1 (s + floor (uTime * 8.0)) - 0.5) * 0.15 * react (uSnare); }  // slice glitch
  if (uVariant == 3) { float a = atan (q.y, q.x), r = length (q); a = mod (a, PI / 3.0); a = abs (a - PI / 6.0); q = vec2 (cos (a), sin (a)) * r; }  // kaleidoscope
  if (uVariant == 5) q *= 1.0 + 0.3 * sin (uTime * 0.5);
  vec4 im = imageAt (q, vec2 (0.0), 0.75);
  if (uVariant == 4) {   // RGB split on hits
    float o = react (uKick) * 0.04;
    im.r = imageAt (q + vec2 (o, 0.0), vec2 (0.0), 0.75).r; im.b = imageAt (q - vec2 (o, 0.0), vec2 (0.0), 0.75).b;
  }
  if (uVariant == 6) { float l = dot (im.rgb, vec3 (0.33)); im.rgb = mix (uColA, uColC, l); }            // duotone
  if (uVariant == 7) { vec4 r = imageAt (q * (1.0 + float (int (uBar * 4.0) % 4) * 0.25), vec2 (0.0), 0.75); im = mix (im, r, 0.5); }  // echo
  col = mix (col, im.rgb, im.a);
  if (uHasImage < 0.5) { col = mix (uColA * 0.2, uColA, vUv.y); }
  return vec4 (col, 1.0);
}
)";
} // namespace cntnt::glsl
