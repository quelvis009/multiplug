#pragma once
#include "PluginProcessor.h"

class RackLook : public juce::LookAndFeel_V4
{
public:
    RackLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 17; }
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

// Zona transparente sobre cada ficha de la coleccion.
class LibraryTile : public juce::Component
{
public:
    LibraryTile (Rack44Processor& p, int t) : processor (p), type (t) { setRepaintsOnMouseActivity (true); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    Rack44Processor& processor;
    int type;
};

// Panel de un modulo (tamano interno fijo 1158 x 158). Con processor == nullptr es solo la vista previa.
class ModuleRow : public juce::Component
{
public:
    static constexpr int faceWidth = 1158, faceHeight = 158;
    ModuleRow (Rack44Processor*, int slot, std::function<void (int, int)> onKnobTouched);
    ~ModuleRow() override;
    void setType (int newType);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    void layoutControls();
    Rack44Processor* processor;
    int slot, type = -1, scrollStart = 0;
    float shownGr = 0.0f, shownLevel = 0.0f;
    std::array<juce::Slider, r44::kNumKnobs> knobs;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, r44::kNumKnobs> attachments;
    juce::ToggleButton power;
    juce::TextButton remove { "X" };
    std::unique_ptr<juce::ButtonParameterAttachment> powerAttachment;
};

class RackView : public juce::Component, public juce::DragAndDropTarget
{
public:
    static constexpr int viewWidth = 1144, rowHeight = 162, emptyHeight = 92;
    RackView (Rack44Processor&, std::function<void (int, int)> onKnobTouched);
    void refresh();
    void autoScrollWhileDragging();
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails&) override { return true; }
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
private:
    int indexAt (int y) const;
    Rack44Processor& processor;
    juce::OwnedArray<ModuleRow> rows;
    int used = 0, insertIndex = -1, scrollStart = 0;
};

// Todo el contenido (1523 x 1033). Soltar un modulo fuera del rack lo elimina.
class Content : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    explicit Content (Rack44Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("slot:"); }
    void itemDropped (const SourceDetails&) override;
private:
    void timerCallback() override;
    void showMenu();
    Rack44Processor& processor;
    RackView rack;
    juce::Viewport viewport;
    juce::OwnedArray<LibraryTile> tiles;
    juce::Slider output;
    juce::SliderParameterAttachment outputAttachment;
    juce::TextButton menuButton { "v" };
    int touchedSlot = -1, touchedKnob = 0;
    float levelL = 0.0f, levelR = 0.0f;
};

class Rack44Editor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer
{
public:
    static constexpr int baseWidth = 1523, baseHeight = 1033;
    explicit Rack44Editor (Rack44Processor&);
    ~Rack44Editor() override;
    void resized() override;
private:
    RackLook look;
    Content content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Rack44Editor)
};
