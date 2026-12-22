#pragma once
#include "PluginProcessor.h"
#include "Look.h"
#include "Panels.h"
#include "Renderer.h"
#include "Exporter.h"
#include "Camera.h"
#include "VideoSource.h"

namespace cntnt::ui
{
// waveform of the clip with the export section (in/out) you drag
class ClipBar : public Component
{
public:
    explicit ClipBar (CntntProcessor& proc) : p (proc) {}
    void paint (Graphics& g) override;
    void mouseDown (const MouseEvent& e) override;
    void mouseDrag (const MouseEvent& e) override;
    void mouseUp (const MouseEvent&) override { drag = None; }
    void mouseMove (const MouseEvent& e) override;
    std::function<void()> onLoad;
    double maxSeconds = 180;          // the platform's longest clip
private:
    float xOf (double t, double len) const { return (float) (t / jmax (0.001, len)) * (float) getWidth(); }
    double tOf (float x, double len) const { return jlimit (0.0, len, (double) x / jmax (1, getWidth()) * len); }
    enum Drag { None, In, Out, Move, Seek } drag = None;
    double grabT = 0, grabIn = 0, grabOut = 0;
    CntntProcessor& p;
};

// after an export: send it to the phone, open the upload page, find the file
class SendPanel : public Component
{
public:
    SendPanel (CntntProcessor& proc);
    void show (const File& video, const File& cover, int platform);
    void paint (Graphics& g) override;
    void resized() override;
    std::function<void()> onClose;
private:
    void startShare();
    CntntProcessor& p;
    File video, cover; int platform = 0;
    Image thumb, qr; String url;
    TextButton phone { "Send to phone" }, upload { "Open upload page" }, reveal { "Show the file" }, close { "Done" }, stop { "Stop sharing" };
    Label info;
};

class CntntEditor : public AudioProcessorEditor, public FileDragAndDropTarget, private OpenGLRenderer, private Timer
{
public:
    explicit CntntEditor (CntntProcessor&);
    ~CntntEditor() override;
    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    bool isInterestedInFileDrag (const StringArray&) override { return true; }
    void filesDropped (const StringArray& files, int, int) override;
    void mouseDoubleClick (const MouseEvent&) override;

private:
    // GL thread
    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;
    void timerCallback() override;

    void showTab (int i);
    void loadFile (const File& f);
    void chooseFile (const String& title, const String& patterns, std::function<void (const File&)> fn, bool multiple = false);
    void startExport();
    void presetMenu();
    void stepPreset (int d);
    void setClean (bool c);
    void filmTake();
    void toggleCamera();
    void resetFx (bool random);
    void setParam (const char* id, float value);
    static bool isAudio (const File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;aac;wma"); }
    static bool isImage (const File& f) { return f.hasFileExtension ("png;jpg;jpeg;gif;bmp;webp;heic"); }
    static bool isVideo (const File& f) { return f.hasFileExtension ("mp4;mov;m4v;avi;wmv;webm;mkv"); }
    static bool isFont (const File& f) { return f.hasFileExtension ("ttf;otf"); }

    CntntProcessor& p;
    Look look;
    TooltipWindow tips { this, 600 };

    // top bar
    ImageComponent logo;
    TextButton presetBtn, prevPreset { "<" }, nextPreset { ">" }, saveBtn { "Save" };
    OwnedArray<TextButton> tabs;
    TextButton sendBtn { "Send it" }, hideBtn { "Hide" }, fullBtn { "Full" };
    int tab = 0;

    // the picture
    Component viewer;
    OpenGLContext gl;
    std::unique_ptr<Renderer> renderer;
    Exporter exporter;
    std::atomic<int> rendererReady { 0 };
    int glImageSerial = -1;
    double startMs = Time::getMillisecondCounterHiRes();
    Rectangle<int> viewerPx; float viewerScale = 1.0f;   // copied for the GL thread
    std::atomic<bool> guidesOn { true }, strobeHeld { false }, invertFlash { false };
    std::atomic<int> previewW { 0 }, previewH { 0 };
    std::atomic<int> lastBeatSeen { -100000 };
    int exportTick = 0; unsigned int lastTex = 0;
    String glError;   // set when the graphics can't run CNTNT

    // media for the BODY layer
    CameraSource camera; int cameraIndex = 0;
    VideoSource videoSrc, takeSrc;
    Image glMedia; int camSerial = -1, vidSerial = -1, takeSerial = -1;
    bool filming = false; bool loopBeforeTake = true;

    // right panel
    Hooks hooks;
    Viewport panelView;
    std::unique_ptr<Panel> panel;
    PerformPanel* perform = nullptr;

    // clip bar
    ClipBar clipBar { p };
    Label clipName, clipRange, status;
    TextButton playBtn { "Play" }, loopBtn { "Loop clip" }, recBtn { "REC" }, loadBtn { "Load song" };
    ComboBox platformBox, fpsBox;
    ToggleButton guidesBtn { "Guides" };
    TextButton exportBtn { "Export video" };
    double exportProgress = 0;

    SendPanel send { p };
    bool clean = false;
    int lastStatus = -1, lastPresetSerial = -1, lastExportSerial = 0;
    int autoBarMark = -1;
    std::unique_ptr<FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CntntEditor)
};
} // namespace cntnt::ui

using CntntEditor = cntnt::ui::CntntEditor;
