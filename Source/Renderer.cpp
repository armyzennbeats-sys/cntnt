#include "Renderer.h"
#include "Shaders.h"
#include "ShadersFx.h"
#include "BinaryData.h"

using namespace juce;
using namespace juce::gl;

namespace cntnt
{
static float hash1d (float n) { float s = std::sin (n * 91.345f) * 47453.5453f; return s - std::floor (s); }

static const char* roomSource (int r)
{
    switch (r)
    {
        case RoomBlue: return glsl::room;     case RoomScope: return glsl::scope;   case RoomMeter: return glsl::meter;
        case RoomChrome: return glsl::chrome; case RoomSpace: return glsl::space;   case RoomPlasma: return glsl::plasma;
        case RoomLava: return glsl::lava;     case RoomCode: return glsl::code;     case RoomPixel: return glsl::pixel;
        case RoomTV: return glsl::tv;         case RoomWash: return glsl::wash;     default: return glsl::picture;
    }
}

static const char* mainFn = "\nvoid main() { fragColor = scene (aspectUv()); }\n";

bool Renderer::init (String& error)
{
    // CNTNT's shaders are GLSL 1.50 (OpenGL 3.2 core). On older or generic drivers (e.g. Windows with no
    // graphics driver, remote desktops) building them can crash inside the driver, so check first.
    {
        GLint major = 0, minor = 0;
        while (glGetError() != GL_NO_ERROR) {}
        glGetIntegerv (GL_MAJOR_VERSION, &major); glGetIntegerv (GL_MINOR_VERSION, &minor);
        while (glGetError() != GL_NO_ERROR) {}
        const double glsl = OpenGLShaderProgram::getLanguageVersion();
        if (major * 10 + minor < 32 || glsl < 1.499 || glGenVertexArrays == nullptr || glGenFramebuffers == nullptr || glBindVertexArray == nullptr)
        {
            const char* ver = (const char*) glGetString (GL_VERSION);
            error = "OpenGL 3.2 or newer is needed (this computer reports " + String (ver != nullptr ? ver : "no OpenGL") + ")";
            return false;
        }
    }
    auto build = [&] (const String& name, const char* body) -> bool
    {
        auto p = std::make_unique<OpenGLShaderProgram> (ctx);
        if (! p->addVertexShader (glsl::vertex)
            || ! p->addFragmentShader (String (glsl::common) + body + mainFn))
        { error = name + ": " + p->getLastError(); return false; }
        glBindAttribLocation (p->getProgramID(), 0, "aPos");
        if (! p->link()) { error = name + " (link): " + p->getLastError(); return false; }
        programs[name] = std::move (p);
        return true;
    };
    for (int r = 0; r < NumRooms; ++r)
        if (! build ("room" + String (r), roomSource (r))) return false;
    if (! build ("dancers", glsl::dancers) || ! build ("media", glsl::media) || ! build ("composite", glsl::composite)
        || ! build ("fx", glsl::fx) || ! build ("blit", glsl::blit)) return false;

    const float quad[] = { -1, -1, 1, -1, -1, 1, 1, 1 };
    glGenVertexArrays (1, &vao); glBindVertexArray (vao);
    glGenBuffers (1, &vbo); glBindBuffer (GL_ARRAY_BUFFER, vbo);
    glBufferData (GL_ARRAY_BUFFER, sizeof (quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray (0);
    glVertexAttribPointer (0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindVertexArray (0);

    heroBold = Typeface::createSystemTypefaceFor (BinaryData::HerosBold_ttf, BinaryData::HerosBold_ttfSize);
    heroReg = Typeface::createSystemTypefaceFor (BinaryData::HerosRegular_ttf, BinaryData::HerosRegular_ttfSize);

    // glyph atlas for CODE and the symbol dither: 16 x 4 cells
    {
        Image atlas (Image::ARGB, 1024, 256, true);
        Graphics g (atlas);
        g.fillAll (Colours::black);
        g.setColour (Colours::white);
        g.setFont (Font (FontOptions (heroBold).withHeight (52.0f)));
        const String chars = ".:-=+*#%@0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ<>/\\|[]{}()!?$&^~;";
        for (int i = 0; i < 64; ++i)
            g.drawText (chars.substring (i, i + 1), (i % 16) * 64, (i / 16) * 64, 64, 64, Justification::centred);
        glyphTex.loadImage (atlas);
    }
    {
        Image blank (Image::ARGB, 4, 4, true);
        imageTex.loadImage (blank); mediaTex.loadImage (blank);
    }
    return true;
}

void Renderer::release()
{
    programs.clear();
    if (vbo) { glDeleteBuffers (1, &vbo); vbo = 0; }
    if (vao) { glDeleteVertexArrays (1, &vao); vao = 0; }
    bandsTex.release(); waveTex.release(); glyphTex.release(); imageTex.release(); mediaTex.release();
    roomFb.reset(); bodyFb.reset(); compFb.reset(); fxFb.reset(); smallFb.reset();
}

void Renderer::setUserImage (const Image& img)
{
    pendingImage = img.isValid() ? img.convertedToFormat (Image::ARGB) : Image();
    imageDirty = true;
}

void Renderer::ensureTargets (int w, int h)
{
    if (w == tw && h == th && fxFb) return;
    tw = w; th = h;
    auto make = [&] (std::unique_ptr<OpenGLFrameBuffer>& fb)
    {
        fb = std::make_unique<OpenGLFrameBuffer>();
        fb->initialise (ctx, w, h);
    };
    make (roomFb); make (bodyFb); make (compFb); make (fxFb);
    smallFb = std::make_unique<OpenGLFrameBuffer>();
    smallFb->initialise (ctx, 64, jmax (16, 64 * h / jmax (1, w)));
}

OpenGLShaderProgram* Renderer::program (const char* name)
{
    auto it = programs.find (name);
    return it == programs.end() ? nullptr : it->second.get();
}

void Renderer::drawQuad (OpenGLShaderProgram&)
{
    glBindVertexArray (vao);
    glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray (0);
}

static void u1f (OpenGLShaderProgram& p, const char* n, float v) { auto l = glGetUniformLocation (p.getProgramID(), n); if (l >= 0) glUniform1f (l, v); }
static void u1i (OpenGLShaderProgram& p, const char* n, int v) { auto l = glGetUniformLocation (p.getProgramID(), n); if (l >= 0) glUniform1i (l, v); }
static void u2f (OpenGLShaderProgram& p, const char* n, float a, float b) { auto l = glGetUniformLocation (p.getProgramID(), n); if (l >= 0) glUniform2f (l, a, b); }
static void u3c (OpenGLShaderProgram& p, const char* n, Colour c) { auto l = glGetUniformLocation (p.getProgramID(), n); if (l >= 0) glUniform3f (l, c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue()); }
static void bindTex (OpenGLShaderProgram& p, const char* n, int unit, GLuint id)
{
    glActiveTexture ((GLenum) GL_TEXTURE0 + (GLenum) unit);
    glBindTexture (GL_TEXTURE_2D, id);
    u1i (p, n, unit);
}

void Renderer::setCommon (OpenGLShaderProgram& p, const VisualState& vs, const Features& f, double time, int w, int h)
{
    p.use();
    u2f (p, "uRes", (float) w, (float) h);
    u1f (p, "uTime", (float) time);
    u1f (p, "uBeat", f.beat); u1f (p, "uBeatPhase", f.beatPhase); u1f (p, "uBar", f.barPhase);
    u1f (p, "uKick", f.kick); u1f (p, "uBass", f.bass); u1f (p, "uSnare", f.snare); u1f (p, "uHats", f.hats);
    u1f (p, "uVox", f.vox); u1f (p, "uLevel", f.level); u1f (p, "uOnset", f.onset);
    u1f (p, "uIntensity", vs.intensity); u1f (p, "uParam", vs.param); u1i (p, "uVariant", vs.variant);
    u3c (p, "uColA", vs.colA); u3c (p, "uColB", vs.colB); u3c (p, "uColC", vs.colC);
    u1f (p, "uHasImage", hasImage ? 1.0f : 0.0f); u2f (p, "uImageSize", (float) imageW, (float) imageH);
    u1f (p, "uSeed", vs.seed);
    bindTex (p, "uBands", 0, bandsTex.getTextureID());
    bindTex (p, "uWave", 1, waveTex.getTextureID());
    bindTex (p, "uImage", 2, imageTex.getTextureID());
    bindTex (p, "uGlyphs", 3, glyphTex.getTextureID());
}

unsigned int Renderer::render (const VisualState& vs, const Features& f, double time, const float* wave,
                               const MediaFrame& media, int w, int h, bool preview)
{
    ensureTargets (w, h);
    glDisable (GL_BLEND); glDisable (GL_DEPTH_TEST);

    // data textures
    {
        PixelARGB px[kBands];
        for (int i = 0; i < kBands; ++i) px[i] = PixelARGB (255, (uint8) jlimit (0, 255, (int) (f.bands[(size_t) i] * 255.0f)), 0, 0);
        bandsTex.loadARGB (px, kBands, 1);
        std::vector<PixelARGB> wv (1024);
        for (int i = 0; i < 1024; ++i)
        {
            const float l = wave ? wave[i * 2] : 0.0f, r = wave ? wave[i * 2 + 1] : 0.0f;
            wv[(size_t) i] = PixelARGB (255, (uint8) jlimit (0, 255, (int) ((l * 0.5f + 0.5f) * 255.0f)), (uint8) jlimit (0, 255, (int) ((r * 0.5f + 0.5f) * 255.0f)), 0);
        }
        waveTex.loadARGB (wv.data(), 1024, 1);
    }
    if (imageDirty)
    {
        imageDirty = false;
        hasImage = pendingImage.isValid();
        if (hasImage) { imageTex.loadImage (pendingImage); imageW = pendingImage.getWidth(); imageH = pendingImage.getHeight(); }
    }
    if (media.image != nullptr && media.image->isValid() && media.changed)
    {
        mediaTex.loadImage (*media.image); mediaW = media.image->getWidth(); mediaH = media.image->getHeight();
    }

    // ROOM
    roomFb->makeCurrentRenderingTarget();
    glViewport (0, 0, w, h);
    if (vs.gridCols > 0 && vs.gridRows > 0 && ! vs.tiles.empty())
    {
        // MULTIPLE: every cell runs its own room; a thin black gap between cells
        glClearColor (0, 0, 0, 1); glClear (GL_COLOR_BUFFER_BIT);
        const int gap = jmax (2, h / 270);
        for (int r = 0; r < vs.gridRows; ++r)
            for (int c = 0; c < vs.gridCols; ++c)
            {
                const auto& t = vs.tiles[(size_t) ((r * vs.gridCols + c) % (int) vs.tiles.size())];
                const int x0 = c * w / vs.gridCols, x1 = (c + 1) * w / vs.gridCols;
                const int y0 = r * h / vs.gridRows, y1 = (r + 1) * h / vs.gridRows;
                const int tw2 = x1 - x0 - gap, th2 = y1 - y0 - gap;
                if (tw2 < 4 || th2 < 4) continue;
                VisualState tv = vs; tv.room = t.room; tv.variant = t.variant; tv.colA = t.a; tv.colB = t.b; tv.colC = t.c;
                if (auto* p = program (("room" + String (tv.room)).toRawUTF8()))
                {
                    glViewport (x0 + gap / 2, h - y1 + gap / 2, tw2, th2);
                    setCommon (*p, tv, f, time + (r * 7 + c) * 0.37, tw2, th2);
                    drawQuad (*p);
                }
            }
        glViewport (0, 0, w, h);
    }
    else if (auto* p = program (("room" + String (vs.room)).toRawUTF8()))
    {
        setCommon (*p, vs, f, time, w, h);
        drawQuad (*p);
    }
    roomFb->releaseAsRenderingTarget();

    // BODY
    std::array<DancerPose, 2> poses; int nPoses = 0;
    bool bodyOn = false;
    bodyFb->makeCurrentRenderingTarget();
    glViewport (0, 0, w, h);
    glClearColor (0, 0, 0, 0); glClear (GL_COLOR_BUFFER_BIT);
    if (vs.body == BodyDancers)
    {
        if (auto* p = program ("dancers"))
        {
            setCommon (*p, vs, f, time, w, h);
            nPoses = jlimit (1, 2, vs.dance.dancers);
            std::vector<float> ca, cb; std::vector<float> heads;
            for (int d = 0; d < nPoses; ++d)
            {
                poses[(size_t) d] = posePerson (f, time, nPoses == 1 ? 0.0f : (d == 0 ? -1.0f : 1.0f), d, vs.dance, (float) w / (float) h);
                for (auto& c : poses[(size_t) d].limbs)
                {
                    ca.insert (ca.end(), { c.a.x, c.a.y, c.a.z, c.r });
                    cb.insert (cb.end(), { c.b.x, c.b.y, c.b.z, 0.0f });
                }
                heads.insert (heads.end(), { poses[(size_t) d].head.x, poses[(size_t) d].head.y, poses[(size_t) d].head.z, poses[(size_t) d].headR });
            }
            glUniform4fv (glGetUniformLocation (p->getProgramID(), "uCapA"), (GLsizei) (ca.size() / 4), ca.data());
            glUniform4fv (glGetUniformLocation (p->getProgramID(), "uCapB"), (GLsizei) (cb.size() / 4), cb.data());
            u1i (*p, "uCaps", (int) (ca.size() / 4));
            glUniform4fv (glGetUniformLocation (p->getProgramID(), "uHeads"), nPoses, heads.data());
            u1i (*p, "uHeadCount", nPoses);
            u1f (*p, "uFloor", vs.room == RoomBlue ? 1.0f : 0.0f);
            bindTex (*p, "uRoom", 4, roomFb->getTextureID());
            drawQuad (*p);
            bodyOn = true;
        }
    }
    else if (vs.body == BodyImage || vs.body == BodyCamera || vs.body == BodyVideo)
    {
        const bool haveMedia = vs.body == BodyImage ? hasImage : (media.image != nullptr && media.image->isValid());
        if (auto* p = program ("media"); p != nullptr && haveMedia)
        {
            setCommon (*p, vs, f, time, w, h);
            const bool useImage = vs.body == BodyImage;
            bindTex (*p, "uMedia", 4, useImage ? imageTex.getTextureID() : mediaTex.getTextureID());
            u2f (*p, "uMediaSize", (float) (useImage ? imageW : mediaW), (float) (useImage ? imageH : mediaH));
            u2f (*p, "uCentre", vs.mediaX, vs.mediaY);
            u1f (*p, "uScale", vs.mediaScale);
            u1i (*p, "uKey", vs.mediaKey); u1f (*p, "uKeyAmt", vs.mediaKeyAmt);
            u1f (*p, "uPulse", f.kick * vs.mediaPulse * 0.12f * (0.4f + vs.intensity));
            u1f (*p, "uShake", f.snare * vs.mediaPulse * vs.intensity);
            u1i (*p, "uFit", vs.mediaFit); u1i (*p, "uMirror", vs.mediaMirror ? 1 : 0);
            drawQuad (*p);
            bodyOn = true;
        }
    }
    bodyFb->releaseAsRenderingTarget();

    // composite
    compFb->makeCurrentRenderingTarget();
    glViewport (0, 0, w, h);
    if (auto* p = program ("composite"))
    {
        setCommon (*p, vs, f, time, w, h);
        bindTex (*p, "uRoom", 4, roomFb->getTextureID());
        bindTex (*p, "uBody", 5, bodyFb->getTextureID());
        u1f (*p, "uBodyOn", bodyOn ? 1.0f : 0.0f);
        drawQuad (*p);
    }
    compFb->releaseAsRenderingTarget();

    // FX
    fxFb->makeCurrentRenderingTarget();
    glViewport (0, 0, w, h);
    if (auto* p = program ("fx"))
    {
        setCommon (*p, vs, f, time, w, h);
        bindTex (*p, "uSrc", 4, compFb->getTextureID());
        u1f (*p, "uTexAmt", vs.fx.tex); u1i (*p, "uTexStyle", vs.fx.texStyle);
        u1f (*p, "uDithAmt", vs.fx.dither); u1i (*p, "uDithStyle", vs.fx.ditherStyle);
        u1f (*p, "uGlassAmt", vs.fx.glass); u1i (*p, "uGlassStyle", vs.fx.glassStyle);
        u1f (*p, "uChroma", vs.fx.chroma); u1f (*p, "uStrobe", vs.fx.strobe); u1f (*p, "uInvert", vs.fx.invert);
        drawQuad (*p);
    }
    fxFb->releaseAsRenderingTarget();

    glActiveTexture (GL_TEXTURE0);
    drawOverlay (vs, f, time, w, h, preview, nPoses > 0 ? &poses : nullptr, nPoses);
    return fxFb->getTextureID();
}

void Renderer::present (unsigned int tex, int texW, int texH, Rectangle<int> vp, int fbW, int fbH)
{
    glViewport (0, 0, fbW, fbH);
    // letterbox
    const float s = jmin ((float) vp.getWidth() / texW, (float) vp.getHeight() / texH);
    const int w = roundToInt (texW * s), h = roundToInt (texH * s);
    const int x = vp.getX() + (vp.getWidth() - w) / 2, y = fbH - (vp.getY() + (vp.getHeight() - h) / 2) - h;
    glViewport (x, y, w, h);
    if (auto* p = program ("blit"))
    {
        p->use();
        u2f (*p, "uRes", (float) w, (float) h);
        bindTex (*p, "uSrc", 0, tex);
        u1f (*p, "uFlip", 0.0f);
        drawQuad (*p);
    }
}

void Renderer::readPixels (uint8* dst, int w, int h)
{
    fxFb->makeCurrentRenderingTarget();
    glPixelStorei (GL_PACK_ALIGNMENT, 1);
    std::vector<uint8> tmp ((size_t) w * (size_t) h * 4);
    glReadPixels (0, 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, tmp.data());
    fxFb->releaseAsRenderingTarget();
    // GL rows are bottom-up
    for (int y = 0; y < h; ++y)
        std::memcpy (dst + (size_t) y * (size_t) w * 4, tmp.data() + (size_t) (h - 1 - y) * (size_t) w * 4, (size_t) w * 4);
}

// ---------------------------------------------------------------- tracking (the TRACK fx and tags on camera / video)
void Renderer::computeTracking (int w, int h, std::vector<Rectangle<float>>& out, int maxBoxes)
{
    const int sw = smallFb->getWidth(), sh = smallFb->getHeight();
    smallFb->makeCurrentRenderingTarget();
    glViewport (0, 0, sw, sh);
    if (auto* p = program ("blit"))
    {
        p->use(); u2f (*p, "uRes", (float) sw, (float) sh);
        bindTex (*p, "uSrc", 0, compFb->getTextureID()); u1f (*p, "uFlip", 0.0f);
        drawQuad (*p);
    }
    std::vector<uint8> px ((size_t) sw * (size_t) sh * 4);
    glPixelStorei (GL_PACK_ALIGNMENT, 1);
    glReadPixels (0, 0, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    smallFb->releaseAsRenderingTarget();

    static std::vector<float> prev;
    std::vector<float> lum ((size_t) sw * (size_t) sh);
    for (size_t i = 0; i < lum.size(); ++i) lum[i] = (0.299f * px[i * 4] + 0.587f * px[i * 4 + 1] + 0.114f * px[i * 4 + 2]) / 255.0f;
    if (prev.size() != lum.size()) prev = lum;
    // score = brightness + motion, then pick separated peaks
    std::vector<float> score (lum.size());
    for (size_t i = 0; i < lum.size(); ++i) score[i] = lum[i] * 0.6f + std::abs (lum[i] - prev[i]) * 3.0f;
    prev = lum;
    out.clear();
    for (int k = 0; k < maxBoxes; ++k)
    {
        size_t best = 0; float bv = 0.25f;
        for (size_t i = 0; i < score.size(); ++i) if (score[i] > bv) { bv = score[i]; best = i; }
        if (bv <= 0.25f) break;
        const int bx = (int) (best % (size_t) sw), by = (int) (best / (size_t) sw);
        // grow a box while neighbours stay bright
        int x0 = bx, x1 = bx, y0 = by, y1 = by;
        const float thr = bv * 0.55f;
        auto at = [&] (int x, int y) { return score[(size_t) y * (size_t) sw + (size_t) x]; };
        while (x0 > 0 && at (x0 - 1, by) > thr && bx - x0 < sw / 4) --x0;
        while (x1 < sw - 1 && at (x1 + 1, by) > thr && x1 - bx < sw / 4) ++x1;
        while (y0 > 0 && at (bx, y0 - 1) > thr && by - y0 < sh / 4) --y0;
        while (y1 < sh - 1 && at (bx, y1 + 1) > thr && y1 - by < sh / 4) ++y1;
        const float pad = 1.5f;
        // GL row 0 is the bottom: flip to top-down
        Rectangle<float> r ((x0 - pad) / sw * w, (sh - 1 - y1 - pad) / sh * h, (x1 - x0 + 1 + 2 * pad) / sw * w, (y1 - y0 + 1 + 2 * pad) / sh * h);
        out.push_back (r);
        // suppress the area around it
        for (int y = jmax (0, y0 - 4); y <= jmin (sh - 1, y1 + 4); ++y)
            for (int x = jmax (0, x0 - 4); x <= jmin (sw - 1, x1 + 4); ++x) score[(size_t) y * (size_t) sw + (size_t) x] = 0;
    }
}

// ---------------------------------------------------------------- overlay: tags, tracking, type, guides
static void tagFrame (Graphics& g, Rectangle<float> r, const String& label, const String& value, int style, float scale, Font bold, Font reg, std::vector<Rectangle<float>>& placed)
{
    const float lw = jmax (1.5f, 2.2f * scale);
    switch (style)
    {
        case 1: { // corner brackets
            const float c = jmin (r.getWidth(), r.getHeight()) * 0.25f;
            g.setColour (Colours::white);
            Path p;
            p.startNewSubPath (r.getX(), r.getY() + c); p.lineTo (r.getX(), r.getY()); p.lineTo (r.getX() + c, r.getY());
            p.startNewSubPath (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY()); p.lineTo (r.getRight(), r.getY() + c);
            p.startNewSubPath (r.getRight(), r.getBottom() - c); p.lineTo (r.getRight(), r.getBottom()); p.lineTo (r.getRight() - c, r.getBottom());
            p.startNewSubPath (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c);
            g.strokePath (p, PathStrokeType (lw * 1.4f));
            break; }
        case 2: // glow
            for (int i = 3; i > 0; --i) { g.setColour (Colour (0xff8ea2ff).withAlpha (0.18f)); g.drawRect (r.expanded ((float) i * 2.0f * scale), lw * 2.0f); }
            g.setColour (Colours::white); g.drawRect (r, lw);
            break;
        case 3: // system: dashed
        {
            Path p; p.addRectangle (r); Path d; float dl[] = { 6.0f * scale, 4.0f * scale };
            PathStrokeType (lw).createDashedStroke (d, p, dl, 2); g.setColour (Colours::white); g.fillPath (d);
            break;
        }
        case 4: // terminal: green-ish mono
            g.setColour (Colour (0xff8ea2ff)); g.drawRect (r, lw);
            break;
        default:
            g.setColour (Colours::white); g.drawRect (r, lw);
            break;
    }
    // label chip on the top-left corner, like the brand tag: bold name, regular value
    const float fh = 22.0f * scale;
    const float wl = GlyphArrangement::getStringWidth (bold.withHeight (fh), label), wv = value.isEmpty() ? 0.0f : GlyphArrangement::getStringWidth (reg.withHeight (fh), value) + 6.0f * scale;
    auto chip = Rectangle<float> (r.getX() - lw * 0.5f, r.getY() - fh - 7.0f * scale, wl + wv + 12.0f * scale, fh + 7.0f * scale);
    // two parts on the same body can sit close: keep their labels apart (try below the box, then step down)
    auto clashes = [&placed] (Rectangle<float> c) { for (auto& o : placed) if (o.intersects (c)) return true; return false; };
    if (clashes (chip))
    {
        auto below = chip.withY (r.getBottom());
        if (! clashes (below)) chip = below;
        else for (int i = 1; i < 6 && clashes (chip); ++i) chip = chip.withY (chip.getY() + chip.getHeight() + 2.0f * scale);
    }
    chip = chip.constrainedWithin (g.getClipBounds().toFloat());   // never half off the edge
    placed.push_back (chip);
    g.setColour (style == 4 ? Colour (0xff8ea2ff) : Colours::white); g.fillRect (chip);
    g.setColour (Colours::black);
    g.setFont (bold.withHeight (fh)); g.drawText (label, chip.withTrimmedLeft (6.0f * scale), Justification::centredLeft);
    if (value.isNotEmpty()) { g.setFont (reg.withHeight (fh)); g.drawText (value, chip.withTrimmedLeft (6.0f * scale + wl + 6.0f * scale), Justification::centredLeft); }
}

void Renderer::drawOverlay (const VisualState& vs, const Features& f, double time, int w, int h, bool preview,
                            const std::array<DancerPose, 2>* poses, int nPoses)
{
    const bool needTrack = vs.fx.track > 0.0f || (vs.tags.on && (vs.body == BodyCamera || vs.body == BodyVideo || vs.body == BodyImage));
    std::vector<Rectangle<float>> tracked;
    if (needTrack) computeTracking (w, h, tracked, 8);

    std::unique_ptr<LowLevelGraphicsContext> glc (createOpenGLGraphicsContext (ctx, fxFb->getFrameBufferID(), w, h));
    if (glc == nullptr) return;
    Graphics g (*glc);
    const float scale = (float) h / 1080.0f * (w < h ? 1.0f : 1.0f);
    Font bold { FontOptions (heroBold) }, reg { FontOptions (heroReg) };
    lastTags.clear();
    std::vector<Rectangle<float>> placedChips;

    const float sx0 = vs.guide.show ? vs.guide.left * w : 0.04f * w, sx1 = w - (vs.guide.show ? vs.guide.right * w : 0.04f * w);
    const float sy0 = vs.guide.show ? vs.guide.top * h : 0.04f * h, sy1 = h - (vs.guide.show ? vs.guide.bottom * h : 0.04f * h);
    const Rectangle<float> safe (sx0, sy0, sx1 - sx0, sy1 - sy0);

    // TRACK fx: boxes on bright / moving areas
    if (vs.fx.track > 0.0f)
    {
        const int n = jlimit (1, (int) tracked.size(), 1 + (int) (vs.fx.track * 7.0f));
        for (int i = 0; i < n && i < (int) tracked.size(); ++i)
        {
            auto r = tracked[(size_t) i];
            String v = String::toHexString ((int) (hash1d (i * 7.0f + (float) (int) (time * 4.0)) * 65535.0f)).toUpperCase();
            tagFrame (g, r, "#" + String (i + 1), vs.fx.trackStyle == 4 ? v : "", vs.fx.trackStyle, scale * 0.8f, bold, reg, placedChips);
        }
    }

    // TAGS: lock onto the dancers, else onto tracked areas, else a calm layout
    if (vs.tags.on)
    {
        const float aspect = (float) w / (float) h;
        auto toPx = [&] (V3 p, float& x, float& y) -> bool
        {
            float sx, sy; if (! projectToScreen (p, time, aspect, sx, sy)) return false;
            x = (sx * 0.5f + 0.5f) * w; y = (0.5f - sy * 0.5f) * h; return true;
        };
        const float levels[5] = { f.vox, f.bass, f.kick, f.hats, f.snare };
        const float dbs[5] = { f.voxDb, f.bassDb, f.kickDb, f.hatsDb, f.snareDb };
        for (int part = 0; part < 5; ++part)
        {
            const auto& tp = vs.tags.parts[(size_t) part];
            if (! tp.on) continue;
            Rectangle<float> box;
            const float grow = 1.0f + levels[part] * 0.35f * vs.intensity;
            if (poses != nullptr && nPoses > 0)
            {
                const auto& P = (*poses)[(size_t) (part == 4 && nPoses > 1 ? 1 : (part == 3 ? 0 : (part % nPoses)))];
                V3 a, b;
                switch (part)
                {
                    case 0: a = P.head + V3 { -0.2f, -0.2f, 0 }; b = P.head + V3 { 0.2f, 0.22f, 0 }; break;
                    case 1: a = P.pelvis + V3 { -0.26f, -0.1f, 0 }; b = P.chest + V3 { 0.26f, 0.05f, 0 }; break;
                    case 2: a = V3 { std::min (P.footL.x, P.footR.x) - 0.12f, -1.0f, P.footL.z }; b = V3 { std::max (P.footL.x, P.footR.x) + 0.12f, std::max (P.footL.y, P.footR.y) + 0.25f, P.footL.z }; break;
                    case 3: a = P.handR + V3 { -0.13f, -0.13f, 0 }; b = P.handR + V3 { 0.13f, 0.13f, 0 }; break;
                    default: { const auto& hnd = nPoses > 1 ? P.handL : P.handL; a = hnd + V3 { -0.13f, -0.13f, 0 }; b = hnd + V3 { 0.13f, 0.13f, 0 }; break; }
                }
                float x0, y0, x1, y1;
                if (! toPx (a, x0, y0) || ! toPx (b, x1, y1)) continue;
                box = Rectangle<float>::leftTopRightBottom (jmin (x0, x1), jmin (y0, y1), jmax (x0, x1), jmax (y0, y1));
            }
            else if (! tracked.empty())
            {
                box = tracked[(size_t) (part % (int) tracked.size())];
            }
            else
            {
                // calm layout inside the safe zone
                const float cx[5] = { 0.30f, 0.35f, 0.30f, 0.72f, 0.70f }, cy[5] = { 0.18f, 0.42f, 0.74f, 0.30f, 0.55f };
                const float bw[5] = { 0.16f, 0.24f, 0.30f, 0.18f, 0.18f }, bh[5] = { 0.10f, 0.18f, 0.14f, 0.12f, 0.13f };
                const float jx = std::sin ((float) time * 0.7f + part) * 0.01f;
                box = Rectangle<float> ((cx[part] + jx - bw[part] * 0.5f) * w, (cy[part] - bh[part] * 0.5f) * h, bw[part] * jmin (w, h), bh[part] * h);
                box = box.withX (safe.getX() + (box.getX() / w) * safe.getWidth()).withY (safe.getY() + (box.getY() / h) * safe.getHeight());
            }
            box = box.withSizeKeepingCentre (box.getWidth() * grow, box.getHeight() * grow);
            String value;
            if (tp.value == 1) value = String (roundToInt (dbs[part])) + " dB";
            else if (tp.value == 2) value = String (roundToInt (f.bpm)) + " bpm";
            tagFrame (g, box, tp.label, value, vs.tags.style, scale, bold, reg, placedChips);
            lastTags.push_back ({ part, box, tp.label });
        }
    }

    // TYPE
    if (vs.type.on && vs.type.lines.size() > 0)
    {
        const String line = vs.type.lines[jlimit (0, vs.type.lines.size() - 1, vs.type.index)];
        if (line.isNotEmpty())
        {
            Typeface::Ptr face = vs.type.customFace != nullptr ? vs.type.customFace : heroBold;
            Font font = vs.type.fontName.isNotEmpty() && vs.type.customFace == nullptr
                          ? Font (FontOptions (vs.type.fontName, 10.0f, Font::bold)) : Font (FontOptions (face));
            float fh = (40.0f + vs.type.size * 170.0f) * scale;
            const float age = vs.type.lineAge;
            float sc = 1.0f; float dx = 0; String shown = line; float alpha = 1.0f;
            switch (vs.type.anim)
            {
                case 0: sc = 1.0f + f.kick * 0.12f * vs.intensity; break;                       // pulse
                case 1: dx = (hash1d ((float) (int) (time * 24.0)) - 0.5f) * 30.0f * scale * f.snare; break;  // glitch
                case 2: shown = line.substring (0, jmin (line.length(), (int) (age * 28.0f) + 1)); break;      // typewriter
                case 3: sc = 1.0f + jmax (0.0f, 0.5f - age * 4.0f); alpha = jmin (1.0f, age * 8.0f); break;   // slam
                case 4: dx = jmin (0.0f, (age * 5.0f - 1.0f)) * w * 0.4f; break;                         // slide
                default: break;
            }
            font = font.withHeight (fh).withExtraKerningFactor (-0.035f);
            // wrap to the safe width
            while (fh > 18.0f && GlyphArrangement::getStringWidth (font, shown) > safe.getWidth() * 0.95f && shown.length() < 14)
            { fh *= 0.92f; font = font.withHeight (fh); }
            GlyphArrangement ga;
            const float boxW = safe.getWidth() * 0.95f;
            ga.addFittedText (font, shown, 0, 0, boxW, fh * 3.2f, Justification::centred, 3, 0.9f);
            auto bounds = ga.getBoundingBox (0, -1, true);
            const float ty = vs.type.position == 0 ? safe.getY() + 10.0f * scale
                           : vs.type.position == 2 ? safe.getBottom() - bounds.getHeight() - 10.0f * scale
                                                   : safe.getCentreY() - bounds.getHeight() * 0.5f;
            const float tx = safe.getX() + (safe.getWidth() - boxW) * 0.5f + dx;
            Path p; ga.createPath (p);
            p.applyTransform (AffineTransform::translation (tx, ty - bounds.getY())
                                .scaled (sc, sc, safe.getCentreX(), ty + bounds.getHeight() * 0.5f));
            auto pb = p.getBounds();
            switch (vs.type.style)
            {
                case 1: g.setColour (vs.type.colour.withAlpha (alpha)); g.strokePath (p, PathStrokeType (3.0f * scale)); break;
                case 2: g.setColour (Colours::white.withAlpha (alpha)); g.fillRect (pb.expanded (16 * scale, 10 * scale)); g.setColour (Colours::black.withAlpha (alpha)); g.fillPath (p); break;
                case 3: { ColourGradient cg (Colours::white, 0, pb.getY(), Colour (0xff42454c), 0, pb.getBottom(), false); cg.addColour (0.48, Colour (0xffa9adb6)); cg.addColour (0.55, Colour (0xff2b2e36)); cg.addColour (0.62, Colour (0xffc9cdd6));
                          g.setGradientFill (cg); g.setOpacity (alpha); g.fillPath (p); g.setColour (Colour (0xff8ea2ff).withAlpha (0.8f * alpha)); g.strokePath (p, PathStrokeType (1.2f * scale)); break; }
                case 4: g.setColour (vs.type.boxColour.withAlpha (alpha)); g.fillRect (pb.expanded (20 * scale, 12 * scale)); g.setColour (vs.type.colour.withAlpha (alpha)); g.fillPath (p); break;
                case 5: { Path q = p; auto b = q.getBounds(); const float s2 = 0.45f; q.applyTransform (AffineTransform::scale (s2, s2, b.getX(), b.getBottom()).translated (safe.getX() - b.getX() + 8 * scale, safe.getBottom() - b.getBottom() - 10 * scale));
                          auto qb = q.getBounds(); g.setColour (vs.type.boxColour.withAlpha (alpha)); g.fillRect (Rectangle<float> (qb.getX() - 8 * scale, qb.getY() - 8 * scale, 6 * scale, qb.getHeight() + 16 * scale)); g.setColour (vs.type.colour.withAlpha (alpha)); g.fillPath (q); break; }
                default:
                    g.setColour (Colours::black.withAlpha (0.35f * alpha)); g.fillPath (p, AffineTransform::translation (0, 4 * scale));
                    g.setColour (vs.type.colour.withAlpha (alpha)); g.fillPath (p);
                    g.strokePath (p, PathStrokeType (1.2f * scale));   // brand: a thin outline for extra weight
                    break;
            }
        }
    }

    // safe-zone guides (preview only)
    if (preview && vs.guide.draw)
    {
        g.setColour (Colour (0xffffd60a).withAlpha (0.18f));
        g.fillRect (0.0f, 0.0f, (float) w, safe.getY());
        g.fillRect (0.0f, safe.getBottom(), (float) w, h - safe.getBottom());
        g.fillRect (0.0f, safe.getY(), safe.getX(), safe.getHeight());
        g.fillRect (safe.getRight(), safe.getY(), w - safe.getRight(), safe.getHeight());
        if (vs.guide.railW > 0) g.fillRect (w * (1.0f - vs.guide.railW), h * (1.0f - vs.guide.railFromBottom), w * vs.guide.railW, h * vs.guide.railFromBottom - (h - safe.getBottom()));
        g.setColour (Colour (0xffffd60a).withAlpha (0.7f)); g.drawRect (safe, 1.5f);
    }
}
} // namespace cntnt
