// Chrome dancers: pose from the music, computed on the CPU so the shader draws it and the tags can
// lock onto the same head, hands and feet. Two blobby stick figures, like the brand's renders.
#pragma once
#include "Analysis.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace cntnt
{
struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+ (V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V3 operator* (V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }

struct Capsule { V3 a, b; float r; };
struct DancerPose { std::array<Capsule, 9> limbs; V3 head; float headR; V3 handL, handR, footL, footR, chest, pelvis; };

struct Dance
{
    int dancers = 2;       // 1..2
    int style = 0;         // 0 groove (mixed), 1 bounce, 2 two-step, 3 hype (arms), 4 kick-step, 5 sway
    float energy = 1.0f;   // how big the moves get
};

inline float h01 (float n) { float s = std::sin (n * 91.345f) * 47453.5453f; return s - std::floor (s); }

// one dancer; side = -1 left, +1 right
inline DancerPose posePerson (const Features& f, double time, float side, int seed, const Dance& d, float aspect = 16.0f / 9.0f)
{
    const float pi = 3.14159265f;
    const float ph = f.beatPhase, bar = f.barPhase;
    const int beat = f.beatIndex, barIdx = (int) std::floor ((beat >= 0 ? beat : beat - 3) / 4.0);
    const float e = d.energy;
    // which move this bar (changes every bar, different per dancer)
    int move = (d.style == 0 || d.style == 5) ? (int) (h01 ((float) barIdx * 1.37f + (float) seed * 7.1f) * 4.0f) : d.style - 1;
    if (move > 3) move = 3;
    const float kickDip = f.kick * 0.10f * e;
    const float bounce = (0.5f - 0.5f * std::cos (ph * 2 * pi)) * 0.10f * e;     // down on the beat
    const float sway = std::sin ((float) (time * 1.3) + (float) seed) * 0.08f;

    // keep both dancers in frame: closer together in a tall (9:16) frame
    const float zoom = std::max (1.0f, 0.72f / aspect);
    const float spread = std::clamp (aspect * zoom * 0.62f, 0.44f, 0.95f);
    V3 base { side * spread, -1.0f, 1.3f + (float) seed * 0.15f };
    float lean = 0, stepX = 0, jump = 0;
    float armLA = 0.6f, armRA = 0.6f, elbL = 0.3f, elbR = 0.3f;   // arm angles (radians, from hanging down)
    float kneeL = 0.1f, kneeR = 0.1f, footLift = 0, legSpread = 0.16f;

    switch (move)
    {
        case 0: // bounce: knees on the beat, arms pump
            kneeL = kneeR = 0.25f + bounce * 4.0f;
            armLA = 0.9f + std::sin (ph * 2 * pi) * 0.5f * e; armRA = 0.9f - std::sin (ph * 2 * pi) * 0.5f * e;
            elbL = elbR = 1.2f;
            break;
        case 1: // two-step: weight shifts side to side each beat
        {
            const float s = (beat % 2 == 0 ? 1.0f : -1.0f) * (0.5f - 0.5f * std::cos (ph * pi));
            stepX = s * 0.18f * e; lean = s * 0.15f;
            footLift = 0.12f * std::sin (ph * pi) * e;
            armLA = 1.1f + s * 0.4f; armRA = 1.1f - s * 0.4f; elbL = elbR = 1.6f;
            kneeL = beat % 2 == 0 ? 0.5f : 0.15f; kneeR = beat % 2 == 0 ? 0.15f : 0.5f;
            break;
        }
        case 2: // hype: arms thrown up on the snare, one at a time
            armLA = 2.4f + f.snare * 0.6f * e * (seed % 2 == 0 ? 1.0f : 0.4f);
            armRA = 0.8f + f.snare * 1.8f * e * (seed % 2 == 0 ? 0.4f : 1.0f);
            elbL = 0.4f; elbR = 0.6f;
            kneeL = kneeR = 0.2f + bounce * 3.0f;
            legSpread = 0.24f;
            break;
        default: // kick-step: alternate knee raise, arms opposite
        {
            const bool left = (beat % 2 == 0);
            const float up = std::sin (ph * pi) * e;
            kneeL = left ? 0.4f + 1.1f * up : 0.15f; kneeR = left ? 0.15f : 0.4f + 1.1f * up;
            armLA = left ? 0.4f : 1.5f; armRA = left ? 1.5f : 0.4f; elbL = elbR = 1.3f;
            lean = (left ? -0.06f : 0.06f);
            break;
        }
    }
    if (d.style == 5) { armLA = 0.5f + sway; armRA = 0.5f - sway; kneeL = kneeR = 0.15f + bounce; lean = sway; }
    // big moments jump (strong onset on a downbeat)
    if (f.onset > 0.85f && bar < 0.08f) jump = 0.18f * e;

    const float hipH = 0.95f - kickDip - bounce + jump;
    V3 pelvis = base + V3 { stepX, hipH, 0 };
    V3 chest = pelvis + V3 { lean * 0.6f + sway * 0.3f, 0.62f, 0 };
    V3 head = chest + V3 { lean * 0.4f + sway * 0.2f, 0.36f, -0.02f };
    const float upper = 0.36f, lower = 0.34f, thigh = 0.46f, shin = 0.44f;

    auto arm = [&] (float sgn, float a, float el, V3& elbow, V3& hand)
    {
        V3 sh = chest + V3 { sgn * 0.2f, -0.06f, 0 };
        elbow = sh + V3 { sgn * std::sin (a) * upper, -std::cos (a) * upper, -0.03f };
        const float a2 = a + el * (a > 1.6f ? -0.4f : 1.0f);
        hand = elbow + V3 { sgn * std::sin (a2) * lower, -std::cos (a2) * lower, -0.06f };
        return sh;
    };
    V3 eL, hL, eR, hR;
    V3 shL = arm (-1.0f, armLA, elbL, eL, hL);
    V3 shR = arm (1.0f, armRA, elbR, eR, hR);

    auto leg = [&] (float sgn, float knee, float lift, V3& kneeP, V3& foot)
    {
        V3 hip = pelvis + V3 { sgn * legSpread * 0.6f, -0.05f, 0 };
        // knee forward/up, shin back down; feet stay near the floor unless lifted
        kneeP = hip + V3 { sgn * 0.07f + std::sin (knee) * 0.12f * sgn, -std::cos (knee * 0.8f) * thigh, -std::sin (knee) * 0.25f };
        float fy = std::max (-1.0f + 0.07f + lift, kneeP.y - shin);
        foot = V3 { kneeP.x + sgn * 0.08f, fy, kneeP.z + 0.05f };
        return hip;
    };
    V3 kL, fL, kR, fR;
    V3 hipL = leg (-1.0f, kneeL, (move == 1 && beat % 2 == 0) ? footLift : 0.0f, kL, fL);
    V3 hipR = leg (1.0f, kneeR, (move == 1 && beat % 2 != 0) ? footLift : 0.0f, kR, fR);

    DancerPose p;
    p.limbs[0] = { pelvis, chest, 0.17f };
    p.limbs[1] = { shL, eL, 0.11f }; p.limbs[2] = { eL, hL, 0.105f };
    p.limbs[3] = { shR, eR, 0.11f }; p.limbs[4] = { eR, hR, 0.105f };
    p.limbs[5] = { hipL, kL, 0.12f }; p.limbs[6] = { kL, fL, 0.115f };
    p.limbs[7] = { hipR, kR, 0.12f }; p.limbs[8] = { kR, fR, 0.115f };
    p.head = head + V3 { 0, 0.04f, 0 }; p.headR = 0.17f;
    p.handL = hL; p.handR = hR; p.footL = fL; p.footR = fR; p.chest = chest; p.pelvis = pelvis;
    return p;
}

// the camera used by the room and the dancers: world -> screen (x scaled by aspect, y -1..1)
inline bool projectToScreen (V3 w, double time, float aspect, float& sx, float& sy)
{
    const float rx = (float) std::sin (time * 0.11) * 0.35f, ry = 0.25f + 0.05f * (float) std::sin (time * 0.23f), rz = -3.0f;
    float dx = w.x - rx, dy = w.y - ry, dz = w.z - rz;
    // undo the -0.04 rad pitch applied to rd.yz
    const float c = std::cos (0.04f), s = std::sin (0.04f);
    const float y2 = c * dy - s * dz, z2 = s * dy + c * dz;
    if (z2 <= 0.01f) return false;
    const float zoom = std::max (1.0f, 0.72f / aspect);
    const float px = dx / z2 * 1.4f / (0.62f * zoom), py = y2 / z2 * 1.4f / (0.62f * zoom);
    sx = px / aspect; sy = py;   // sx in -1..1 across the width
    return true;
}
} // namespace cntnt
