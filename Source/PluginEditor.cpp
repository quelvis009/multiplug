#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour kGold { 0xffffc21f };

    juce::Image asset (const juce::String& name)
    {
        int size = 0;
        if (auto* data = BinaryData::getNamedResource ((name + "_png").toRawUTF8(), size))
            return juce::ImageCache::getFromMemory (data, size);
        return {};
    }

    juce::Font font (float size, bool bold = true)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    void drawImage (juce::Graphics& g, const juce::Image& im, juce::Rectangle<float> area)
    {
        g.drawImage (im, area, juce::RectanglePlacement::stretchToFit);
    }

    juce::String valueText (int type, int k, float norm)
    {
        const auto& knob = r44::info (type).knobs[k];
        const float v = r44::toReal (knob, norm);
        if (type == r44::Microfono && k == 0) return r44::micName (juce::roundToInt (v));
        if (type == r44::DeEsser && k == 3)   return norm > 0.5f ? "Si" : "No";
        const int decimals = std::abs (v) >= 100.0f ? 0 : 1;
        return juce::String (v, decimals) + " " + knob.unit;
    }

    bool hasGrMeter (int type) { return type == r44::CompRayo || type == r44::CompLuz || type == r44::DeEsser; }

    int numKnobs (int type)
    {
        int n = 0;
        while (n < r44::kNumKnobs && juce::String (r44::info (type).knobs[n].name).isNotEmpty()) ++n;
        return n;
    }

    // Centro horizontal de cada control, en coordenadas del panel.
    float knobCentre (int type, int k)
    {
        if (type == r44::EqConsola) return k < 9 ? 230.0f + (float) k * 80.0f : 990.0f;
        const float left = hasGrMeter (type) ? 382.0f : 356.0f;
        const float right = type == r44::Valvula ? 902.0f : 1064.0f;
        const float step = (right - left) / (float) juce::jmax (1, numKnobs (type));
        return left + step * ((float) k + 0.5f);
    }

    // pos: 0..1 a lo largo de la escala de la cara del medidor
    void drawNeedle (juce::Graphics& g, const juce::Image& face, juce::Rectangle<float> r, float pos)
    {
        drawImage (g, face, r);
        const juce::Point<float> pivot (r.getCentreX(), r.getY() + r.getHeight() * 0.95f);
        const float angle = juce::degreesToRadians (-42.0f + 84.0f * juce::jlimit (0.0f, 1.0f, pos));
        g.setColour (juce::Colour (0xff1a0e08));
        g.drawLine ({ pivot, pivot.getPointOnCircumference (r.getHeight() * 0.68f, angle) }, 2.5f);
        g.fillEllipse (pivot.x - 6.0f, pivot.y - 6.0f, 12.0f, 12.0f);
    }

    float vuPosition (float level)
    {
        static const float marks[6] = { -20.0f, -10.0f, -7.0f, -3.0f, 0.0f, 3.0f };
        const float vu = r44::gainToDb (level) + 18.0f;   // 0 VU = -18 dBFS
        if (vu <= marks[0]) return 0.0f;
        for (int i = 1; i < 6; ++i)
            if (vu <= marks[i]) return ((float) (i - 1) + (vu - marks[i - 1]) / (marks[i] - marks[i - 1])) / 5.0f;
        return 1.0f;
    }

    // Imagen del panel que acompana al cursor mientras se arrastra.
    void startPanelDrag (juce::Component& source, const juce::String& what, int type, const SlotState* state)
    {
        auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (&source);
        auto* editor = source.findParentComponentOfClass<Rack44Editor>();
        if (dnd == nullptr || editor == nullptr || dnd->isDragAndDropActive()) return;

        ModuleRow preview (nullptr, -1, {});
        preview.setLookAndFeel (&editor->getLookAndFeel());
        preview.setSize (ModuleRow::faceWidth, ModuleRow::faceHeight);
        preview.setType (type);
        if (state != nullptr)
            for (int k = 0; k < r44::kNumKnobs; ++k)
                if (auto* s = dynamic_cast<juce::Slider*> (preview.getChildComponent (k)))
                    s->setValue (state->knobs[(size_t) k], juce::dontSendNotification);

        const float scale = 0.7f * (float) editor->getWidth() / (float) Rack44Editor::baseWidth;
        const auto image = preview.createComponentSnapshot (preview.getLocalBounds(), true, scale);
        preview.setLookAndFeel (nullptr);
        const juce::Point<int> offset (-image.getWidth() / 8, -image.getHeight() / 2);
        dnd->startDragging (what, &source, juce::ScaledImage (image), false, &offset);
    }
}

//==============================================================================
RackLook::RackLook()
{
    setColour (juce::ScrollBar::thumbColourId, kGold.withAlpha (0.8f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xcc14100e));
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1b1714));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff6b4c12));
}

void RackLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto centre = area.getCentre();
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) / 2.0f;
    const bool dark = s.getProperties()["dark"];

    g.setColour (dark ? juce::Colour (0xff1a1a1c) : juce::Colour (0xffece6dc));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        g.drawLine ({ centre.getPointOnCircumference (radius * 0.89f, a),
                      centre.getPointOnCircumference (radius * 0.99f, a) }, 1.6f);
    }

    const float cap = radius * 0.86f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (centre.x - cap + 2.0f, centre.y - cap + 5.0f, cap * 2.0f, cap * 2.0f);
    drawImage (g, asset ("perilla"), { centre.x - cap, centre.y - cap, cap * 2.0f, cap * 2.0f });

    const float angle = startAngle + pos * (endAngle - startAngle);
    g.setColour (juce::Colour (0xff111111));
    g.drawLine ({ centre.getPointOnCircumference (cap * 0.22f, angle),
                  centre.getPointOnCircumference (cap * 0.72f, angle) }, 3.5f);
}

void RackLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                 juce::Slider::SliderStyle, juce::Slider&)
{
    const float cx = (float) x + (float) w * 0.5f;
    g.setColour (juce::Colour (0xff0e0e10));
    g.fillRoundedRectangle (cx - 3.5f, (float) y - 8.0f, 7.0f, (float) h + 16.0f, 3.0f);
    g.setColour (juce::Colour (0xff222226));
    for (int i = 0; i <= 8; ++i)
    {
        const float yy = (float) y + (float) h * (float) i / 8.0f;
        g.fillRect (cx - 18.0f, yy, 11.0f, 1.5f);
        g.fillRect (cx + 7.0f, yy, 11.0f, 1.5f);
    }
    drawImage (g, asset ("fader"), { cx - 19.0f, pos - 17.0f, 38.0f, 34.0f });
}

void RackLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    const auto area = b.getLocalBounds().toFloat().reduced (3.0f);
    if (b.getButtonText() == "IN")
    {
        g.setColour (juce::Colour (0xff15151a));
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (on ? juce::Colour (0xff31d6ff) : juce::Colour (0xff2a4650));
        g.fillRoundedRectangle (area.reduced (4.0f), 4.0f);
        g.setColour (juce::Colours::white);
        g.setFont (font (20.0f));
        g.drawText ("IN", area, juce::Justification::centred);
        return;
    }
    const auto c = area.getCentre();
    g.setColour (juce::Colour (0xff17120f));
    g.fillEllipse (area);
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x99ff3b1f), c.x, c.y, juce::Colour (0x00ff3b1f), area.getRight(), c.y, true));
        g.fillEllipse (area);
    }
    g.setColour (on ? juce::Colour (0xffff4a2a) : juce::Colour (0xff4a1d16));
    g.fillEllipse (area.reduced (area.getWidth() * 0.27f));
    g.setColour (juce::Colours::white.withAlpha (on ? 0.8f : 0.2f));
    g.fillEllipse (c.x - 4.0f, c.y - 6.0f, 5.0f, 4.0f);
}

//==============================================================================
void LibraryTile::paint (juce::Graphics& g)
{
    if (! isMouseOver()) return;
    g.setColour (kGold.withAlpha (0.9f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 8.0f, 2.5f);
}

void LibraryTile::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() >= 6)
        startPanelDrag (*this, "new:" + juce::String (type), type, nullptr);
}

void LibraryTile::mouseDoubleClick (const juce::MouseEvent&) { processor.insertModule (type, kNumSlots); }

//==============================================================================
ModuleRow::ModuleRow (Rack44Processor* p, int s, std::function<void (int, int)> onKnobTouched)
    : processor (p), slot (s)
{
    for (int k = 0; k < r44::kNumKnobs; ++k)
    {
        auto& knob = knobs[(size_t) k];
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        knob.setScrollWheelEnabled (false);   // la rueda desplaza el rack
        knob.setRange (0.0, 1.0);
        addChildComponent (knob);             // hijos 0..9, en orden
        if (processor == nullptr) continue;

        attachments[(size_t) k] = std::make_unique<juce::SliderParameterAttachment> (*processor->apvts.getParameter (knobId (s, k)), knob);
        knob.onDragStart = [onKnobTouched, s, k] { onKnobTouched (s, k); };
        knob.onValueChange = [this, onKnobTouched, s, k]
        {
            if (knobs[(size_t) k].isMouseOverOrDragging()) onKnobTouched (s, k);
        };
    }
    addAndMakeVisible (power);
    addAndMakeVisible (remove);
    power.setToggleState (true, juce::dontSendNotification);
    if (processor != nullptr)
    {
        powerAttachment = std::make_unique<juce::ButtonParameterAttachment> (*processor->apvts.getParameter (onId (s)), power);
        remove.onClick = [this] { processor->removeModule (slot); };
    }
}

ModuleRow::~ModuleRow() = default;

void ModuleRow::setType (int newType)
{
    if (newType == type) return;
    type = newType;
    for (int k = 0; k < r44::kNumKnobs; ++k)
    {
        const auto& spec = r44::info (type).knobs[k];
        auto& knob = knobs[(size_t) k];
        const bool used = juce::String (spec.name).isNotEmpty();
        knob.setVisible (used);
        if (! used) continue;

        const float def = r44::toNorm (spec, spec.def);
        knob.setSliderStyle (type == r44::EqConsola && k < 9 ? juce::Slider::LinearVertical
                                                             : juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        knob.setDoubleClickReturnValue (true, def);
        knob.getProperties().set ("dark", type == r44::EqConsola || type == r44::CompLuz);
        if (processor == nullptr) knob.setValue (def, juce::dontSendNotification);
    }
    power.setButtonText (type == r44::EqConsola ? "IN" : "");
    layoutControls();
    repaint();
}

void ModuleRow::layoutControls()
{
    if (type <= r44::Empty) return;
    for (int k = 0; k < numKnobs (type); ++k)
    {
        const int cx = juce::roundToInt (knobCentre (type, k));
        if (type == r44::EqConsola && k < 9) knobs[(size_t) k].setBounds (cx - 24, 36, 48, 110);
        else                                 knobs[(size_t) k].setBounds (cx - 48, 22, 96, 96);
    }
    power.setBounds (type == r44::EqConsola ? juce::Rectangle<int> (1062, 56, 62, 46)
                                            : juce::Rectangle<int> (1078, 56, 48, 48));
    remove.setBounds (1088, 8, 28, 24);
}

void ModuleRow::resized() { layoutControls(); }

void ModuleRow::refresh()
{
    if (processor == nullptr) return;
    const auto rack = processor->readRack();
    const int now = slot < (int) rack.size() ? rack[(size_t) slot].type : (int) r44::Empty;
    setVisible (now != r44::Empty);
    setType (now);
    if (now == r44::Empty) return;

    shownGr = juce::jmax (processor->gainReduction[(size_t) slot].load(), shownGr * 0.8f);
    shownLevel = juce::jmax (processor->slotLevel[(size_t) slot].load(), shownLevel * 0.85f);
    if (hasGrMeter (type))         repaint (196, 14, 172, 130);
    else if (type == r44::Valvula) repaint (908, 18, 160, 124);
}

void ModuleRow::paint (juce::Graphics& g)
{
    if (type <= r44::Empty) return;
    drawImage (g, asset ("face" + juce::String (type)), { 0.0f, 0.0f, (float) faceWidth, (float) faceHeight });

    const bool dark = type == r44::EqConsola || type == r44::CompLuz;
    for (int k = 0; k < numKnobs (type); ++k)
    {
        const int cx = juce::roundToInt (knobCentre (type, k));
        const int ty = type == r44::EqConsola && k < 9 ? 8 : 122;
        const juce::String name (r44::info (type).knobs[k].name);
        g.setFont (font (17.0f));
        g.setColour (dark ? juce::Colours::white.withAlpha (0.5f) : juce::Colours::black.withAlpha (0.7f));
        g.drawFittedText (name, cx - 55, ty + 1, 110, 22, juce::Justification::centred, 1);
        g.setColour (dark ? juce::Colour (0xff141416) : juce::Colours::white);
        g.drawFittedText (name, cx - 55, ty, 110, 22, juce::Justification::centred, 1);
    }

    if (hasGrMeter (type))
        drawNeedle (g, asset ("medidor_gr"), { 200.0f, 16.0f, 162.0f, 126.0f }, shownGr / 20.0f);
    else if (type == r44::Valvula)
        drawNeedle (g, asset ("medidor_vu"), { 912.0f, 20.0f, 152.0f, 120.0f }, vuPosition (shownLevel));
}

// La placa con el nombre mueve el modulo; el resto del panel desplaza el rack.
void ModuleRow::mouseDown (const juce::MouseEvent&)
{
    if (auto* vp = findParentComponentOfClass<juce::Viewport>())
        scrollStart = vp->getViewPositionY();
}

void ModuleRow::mouseDrag (const juce::MouseEvent& e)
{
    if (processor == nullptr || e.getDistanceFromDragStart() < 6) return;
    if (e.getMouseDownX() < 190)
    {
        const auto rack = processor->readRack();
        if (slot < (int) rack.size())
            startPanelDrag (*this, "slot:" + juce::String (slot), rack[(size_t) slot].type, &rack[(size_t) slot]);
    }
    else if (auto* vp = findParentComponentOfClass<juce::Viewport>())
    {
        vp->setViewPosition (0, scrollStart - e.getEventRelativeTo (vp).getDistanceFromDragStartY());
    }
}

//==============================================================================
RackView::RackView (Rack44Processor& p, std::function<void (int, int)> onKnobTouched) : processor (p)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto* row = rows.add (new ModuleRow (&p, s, onKnobTouched));
        addChildComponent (row);
        row->setBounds (0, 0, ModuleRow::faceWidth, ModuleRow::faceHeight);
        const float scale = (float) viewWidth / (float) ModuleRow::faceWidth;
        row->setTransform (juce::AffineTransform::scale (scale).translated (0.0f, (float) (s * rowHeight)));
    }
}

void RackView::refresh()
{
    const int now = (int) processor.readRack().size();
    for (auto* r : rows) r->refresh();
    const int height = now * rowHeight + (kNumSlots - now) * emptyHeight;
    if (now != used || getHeight() != height)
    {
        used = now;
        setSize (viewWidth, height);
        repaint();
    }
}

void RackView::paint (juce::Graphics& g)
{
    const auto image = asset ("vacia");
    for (int s = used; s < kNumSlots; ++s)
    {
        const juce::Rectangle<float> area (0.0f, (float) (used * rowHeight + (s - used) * emptyHeight),
                                           (float) viewWidth, (float) emptyHeight - 4.0f);
        drawImage (g, image, area);
        g.setColour (juce::Colour (0xffb9b4ae));
        g.setFont (font (34.0f));
        g.drawText (juce::String (s + 1), area, juce::Justification::centred);
    }
}

void RackView::paintOverChildren (juce::Graphics& g)
{
    if (insertIndex < 0) return;
    g.setColour (kGold);
    g.fillRoundedRectangle (6.0f, (float) juce::jlimit (0, juce::jmax (0, getHeight() - 6), insertIndex * rowHeight - 4),
                            (float) viewWidth - 12.0f, 6.0f, 3.0f);
}

void RackView::mouseDown (const juce::MouseEvent&)
{
    if (auto* vp = findParentComponentOfClass<juce::Viewport>())
        scrollStart = vp->getViewPositionY();
}

void RackView::mouseDrag (const juce::MouseEvent& e)
{
    if (auto* vp = findParentComponentOfClass<juce::Viewport>())
        vp->setViewPosition (0, scrollStart - e.getEventRelativeTo (vp).getDistanceFromDragStartY());
}

int RackView::indexAt (int y) const { return juce::jlimit (0, used, (y + rowHeight / 2) / rowHeight); }

void RackView::autoScrollWhileDragging()
{
    if (insertIndex < 0) return;
    if (auto* vp = findParentComponentOfClass<juce::Viewport>())
    {
        const auto mouse = vp->getMouseXYRelative();
        if (vp->autoScroll (mouse.x, mouse.y, 70, 16))
        {
            insertIndex = indexAt (getMouseXYRelative().y);
            repaint();
        }
    }
}

void RackView::itemDragMove (const SourceDetails& d) { insertIndex = indexAt (d.localPosition.y); repaint(); }
void RackView::itemDragExit (const SourceDetails&)   { insertIndex = -1; repaint(); }

void RackView::itemDropped (const SourceDetails& d)
{
    const auto what = d.description.toString();
    const int value = what.fromFirstOccurrenceOf (":", false, false).getIntValue();
    const int index = indexAt (d.localPosition.y);
    insertIndex = -1;
    if (what.startsWith ("new:")) processor.insertModule (value, index);
    else                          processor.moveModule (value, index);
    refresh();
    repaint();
}

//==============================================================================
Content::Content (Rack44Processor& p)
    : processor (p),
      rack (p, [this] (int s, int k) { touchedSlot = s; touchedKnob = k; }),
      outputAttachment (*p.apvts.getParameter ("salida"), output)
{
    for (int t = 1; t < r44::NumTypes; ++t)
        addAndMakeVisible (tiles.add (new LibraryTile (p, t)));

    viewport.setViewedComponent (&rack, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (12);
    addAndMakeVisible (viewport);

    output.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    output.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    addAndMakeVisible (output);

    menuButton.onClick = [this] { showMenu(); };
    addAndMakeVisible (menuButton);

    rack.refresh();
    startTimerHz (30);
}

void Content::resized()
{
    // posiciones de las fichas en la imagen de fondo
    static const int tops[9]    = { 165, 254, 342, 434, 524, 604, 681, 756, 829 };
    static const int heights[9] = {  83,  82,  87,  84,  75,  72,  69,  68,  76 };
    for (int i = 0; i < tiles.size() && i < 9; ++i)
        tiles[i]->setBounds (12, tops[i], 318, heights[i]);

    viewport.setBounds (354, 142, RackView::viewWidth + 12, 878);
    output.setBounds (1424, 24, 80, 80);
    menuButton.setBounds (598, 62, 36, 34);
}

void Content::paint (juce::Graphics& g)
{
    drawImage (g, asset ("fondo"), getLocalBounds().toFloat());

    juce::String title = "Toca una perilla", value = "44 Musik";
    const auto state = processor.readRack();
    if (touchedSlot >= 0 && touchedSlot < (int) state.size())
    {
        const auto& st = state[(size_t) touchedSlot];
        const auto& m = r44::info (st.type);
        if (juce::String (m.knobs[touchedKnob].name).isNotEmpty())
        {
            title = juce::String (m.name) + " / " + m.knobs[touchedKnob].name;
            value = valueText (st.type, touchedKnob, st.knobs[(size_t) touchedKnob]);
        }
    }
    g.setColour (juce::Colours::white);
    g.setFont (font (23.0f));
    g.drawText (title, 442, 30, 430, 26, juce::Justification::left);
    g.setColour (kGold);
    g.setFont (font (36.0f));
    g.drawFittedText (value, 442, 60, 152, 40, juce::Justification::left, 1);

    g.setColour (juce::Colours::white);
    g.setFont (font (24.0f));
    const float db = -24.0f + 36.0f * (float) output.valueToProportionOfLength (output.getValue());
    g.drawText (juce::String (db, 1) + " dB", 1322, 64, 100, 28, juce::Justification::left);

    // vumetro estereo, con la misma escala que la imagen: -60 -36 -24 -12 -6 0
    static const float marks[6] = { -60.0f, -36.0f, -24.0f, -12.0f, -6.0f, 0.0f };
    const float levels[2] = { levelL, levelR };
    for (int ch = 0; ch < 2; ++ch)
    {
        const float d = r44::gainToDb (levels[ch]);
        float pos = d >= 0.0f ? 1.0f : 0.0f;
        for (int i = 1; i < 6; ++i)
            if (d > marks[i - 1] && d <= marks[i])
                pos = ((float) (i - 1) + (d - marks[i - 1]) / (marks[i] - marks[i - 1])) / 5.0f;

        for (int i = 0; i < 42; ++i)
        {
            const float f = (float) i / 41.0f;
            const auto c = f < 0.5f ? juce::Colour (0xff35e03a) : f < 0.72f ? juce::Colour (0xfff2dc25)
                         : f < 0.9f ? juce::Colour (0xffff9a1f) : juce::Colour (0xffff3426);
            g.setColour (f < pos ? c : c.withAlpha (0.14f));
            g.fillRect (939.0f + (float) i * 8.0f, 35.0f + (float) ch * 23.0f, 5.5f, 19.0f);
        }
    }
}

void Content::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Cadena: voz limpia");
    menu.addItem (2, "Cadena: voz urbana");
    menu.addSeparator();
    menu.addItem (3, "Vaciar rack");

    juce::Component::SafePointer<Content> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton),
        [safe] (int choice)
        {
            if (safe == nullptr || choice == 0) return;
            if (choice == 1) safe->processor.loadChain ({ r44::EqConsola, r44::DeEsser, r44::CompLuz, r44::Aire });
            if (choice == 2) safe->processor.loadChain ({ r44::Microfono, r44::Valvula, r44::CompRayo, r44::EqSeda, r44::DeEsser });
            if (choice == 3) safe->processor.loadChain ({});
            safe->touchedSlot = -1;
        });
}

void Content::itemDropped (const SourceDetails& d)
{
    if (viewport.getBounds().contains (d.localPosition)) return;   // p. ej. sobre la barra
    processor.removeModule (d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue());
    rack.refresh();
}

void Content::timerCallback()
{
    levelL = juce::jmax (processor.peakLeft.load(), levelL * 0.85f);
    levelR = juce::jmax (processor.peakRight.load(), levelR * 0.85f);
    rack.refresh();
    rack.autoScrollWhileDragging();
    repaint (428, 22, 1090, 82);
}

//==============================================================================
Rack44Editor::Rack44Editor (Rack44Processor& p) : AudioProcessorEditor (p), content (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseWidth, baseHeight);
    setResizable (true, true);
    setResizeLimits (baseWidth / 2, baseHeight / 2, baseWidth, baseHeight);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth * 3 / 4, baseHeight * 3 / 4);
}

Rack44Editor::~Rack44Editor() { setLookAndFeel (nullptr); }

void Rack44Editor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}
