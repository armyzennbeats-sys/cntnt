// CNTNT renderer: ROOM -> BODY -> composite -> FX -> overlay (type, tags, tracking, guides).
// Runs on the OpenGL thread. The same code draws the preview and every exported frame.
#pragma once
#include <juce_opengl/juce_opengl.h>
#include "VisualState.h"

namespace cntnt
{
struct MediaFrame
{
    const juce::Image* image = nullptr;   // camera / video / picture frame (ARGB)
    bool changed = false;                  // upload only when it changed
};

class Renderer
{
public:
    explicit Renderer (juce::OpenGLContext& c) : ctx (c) {}
    ~Renderer() { release(); }

    bool init (juce::String& error);      // compile shaders, make the quad (GL thread)
    void release();

    void setUserImage (const juce::Image& img);   // the picture/logo the ROOMs can use
    // draw one frame at w x h into the internal target; returns the GL texture id of the result
    unsigned int render (const VisualState& vs, const Features& f, double time, const float* wave1024x2,
                         const MediaFrame& media, int w, int h, bool preview);
    // draw a texture into the current viewport (letterboxed to keep its aspect)
    void present (unsigned int tex, int texW, int texH, juce::Rectangle<int> viewport, int fbW, int fbH);
    // read the last frame as top-down BGRA rows
    void readPixels (juce::uint8* dst, int w, int h);

    // overlay positions the editor can show (tags follow these)
    struct TagBox { int part; juce::Rectangle<float> box; juce::String text; };
    std::vector<TagBox> lastTags;

private:
    void ensureTargets (int w, int h);
    juce::OpenGLShaderProgram* program (const char* name);
    void drawQuad (juce::OpenGLShaderProgram& p);
    void setCommon (juce::OpenGLShaderProgram& p, const VisualState& vs, const Features& f, double time, int w, int h);
    void drawOverlay (const VisualState& vs, const Features& f, double time, int w, int h, bool preview, const std::array<DancerPose, 2>* poses, int nPoses);
    void computeTracking (int w, int h, std::vector<juce::Rectangle<float>>& out, int maxBoxes);

    juce::OpenGLContext& ctx;
    std::map<juce::String, std::unique_ptr<juce::OpenGLShaderProgram>> programs;
    unsigned int vao = 0, vbo = 0;
    juce::OpenGLTexture bandsTex, waveTex, glyphTex, imageTex, mediaTex;
    bool hasImage = false; int imageW = 1, imageH = 1, mediaW = 1, mediaH = 1;
    juce::Image pendingImage; bool imageDirty = false;
    std::unique_ptr<juce::OpenGLFrameBuffer> roomFb, bodyFb, compFb, fxFb, smallFb;
    int tw = 0, th = 0;
    juce::Typeface::Ptr heroBold, heroReg;
};
} // namespace cntnt
