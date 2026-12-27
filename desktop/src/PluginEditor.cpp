// The panel is laid out in fixed design coordinates (1200 wide) and scaled to
// the window as a whole.
#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
const juce::Colour cream  { 0xffefe6cc };
const juce::Colour ink    { 0xff101b1e };
const juce::Colour enamel { 0xff17333a };
const juce::Colour orange { 0xfff09a4a };
const juce::Colour amber  { 0xffffb347 };
const juce::Colour frame  { 0xff6f8a8c };

constexpr int panelWidth = 1200, panelHeight = 460, keyboardHeight = 220, woodWidth = 26;

juce::Font condensed (float height, bool bold = false, float tracking = 0.08f)
{
    static const auto semi = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedSemiBold_ttf,
                                                                      BinaryData::BarlowCondensedSemiBold_ttfSize);
    static const auto heavy = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedBold_ttf,
                                                                       BinaryData::BarlowCondensedBold_ttfSize);
    return juce::Font (juce::FontOptions (bold ? heavy : semi).withPointHeight (height)).withExtraKerningFactor (tracking);
}

juce::Font wide (float height, float tracking = 0.15f)
{
    static const auto face = juce::Typeface::createSystemTypefaceFor (BinaryData::MichromaRegular_ttf,
                                                                      BinaryData::MichromaRegular_ttfSize);
    return juce::Font (juce::FontOptions (face).withPointHeight (height)).withExtraKerningFactor (tracking);
}

void drawText (juce::Graphics& g, const juce::String& text, const juce::Font& font, juce::Colour colour,
               juce::Rectangle<float> area, juce::Justification justification = juce::Justification::centred)
{
    g.setFont (font);
    g.setColour (colour);
    g.drawText (text, area, justification, false);
}

void drawLamp (juce::Graphics& g, juce::Point<float> centre, float diameter, bool on)
{
    auto dot = juce::Rectangle<float> (diameter, diameter).withCentre (centre);
    if (on)
    {
        g.setGradientFill ({ amber.withAlpha (0.7f), centre, amber.withAlpha (0.0f),
                             centre.translated (diameter * 1.3f, 0.0f), true });
        g.fillEllipse (dot.expanded (diameter * 0.8f));
    }
    g.setColour (on ? amber : juce::Colour (0xff4a3520));
    g.fillEllipse (dot);
}

//==============================================================================
class KnobLookAndFeel final : public juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        const float unit = (float) juce::jmin (width, height) / 100.0f;
        const juce::Point<float> centre ((float) x + (float) width * 0.5f, (float) y + (float) height * 0.5f);
        const auto circle = [&] (float radius) { return juce::Rectangle<float> (radius * 2 * unit, radius * 2 * unit).withCentre (centre); };
        const auto pointAt = [&] (float radius, float angle) { return centre.getPointOnCircumference (radius * unit, angle); };

        g.setColour (cream);
        for (int i = 0; i <= 10; ++i)
        {
            const bool major = i % 5 == 0;
            const float angle = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
            g.drawLine ({ pointAt (major ? 41.0f : 43.0f, angle), pointAt (49.0f, angle) }, (major ? 2.4f : 1.4f) * unit);
        }

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (circle (36).translated (0, 3 * unit));
        g.setColour (juce::Colour (0xff121212));
        g.fillEllipse (circle (36));
        g.setColour (juce::Colour (0xff4a4a4a));
        g.drawEllipse (circle (36), 1.5f * unit);
        g.setColour (juce::Colour (0xff232323));
        g.fillEllipse (circle (30));
        g.setColour (juce::Colours::black);
        for (int i = 0; i < 30; ++i) // grip ribs
        {
            const float angle = juce::MathConstants<float>::twoPi * (float) i / 30.0f;
            g.drawLine ({ pointAt (26.0f, angle), pointAt (31.0f, angle) }, 3.0f * unit);
        }
        g.setColour (juce::Colour (0xffcfc9b8));
        g.fillEllipse (circle (21));
        g.setColour (juce::Colour (0xff8d877a));
        g.drawEllipse (circle (21), 2.0f * unit);

        const float angle = startAngle + position * (endAngle - startAngle);
        g.setColour (juce::Colour (0xfffff8e4));
        g.drawLine ({ pointAt (20.0f, angle), pointAt (34.0f, angle) }, 5.0f * unit);
        g.setColour (juce::Colour (0xff121212));
        g.drawLine ({ pointAt (2.0f, angle), pointAt (19.0f, angle) }, 5.0f * unit);
    }
};

//==============================================================================
// Label, knob and amber readout.
class Knob final : public juce::Component
{
public:
    Knob (TandemProcessor& processor, int paramIndex, const juce::String& labelText, int knobSize, bool showSigns = false)
        : index (paramIndex), label (labelText), size (knobSize), signs (showSigns),
          attachment (processor.parameter (paramIndex), slider)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity (260);
        // Ctrl, Cmd or Shift while dragging gives fine adjustment.
        slider.setVelocityModeParameters (0.25, 1, 0.0, true,
            juce::ModifierKeys::Flags (juce::ModifierKeys::ctrlAltCommandModifiers | juce::ModifierKeys::shiftModifier));
        slider.setTitle (processor.parameter (paramIndex).getName (64));
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (slider);
    }

    // Places the knob unit with its top centre at the given point.
    void place (int centreX, int top, int width)
    {
        setBounds (centreX - width / 2, top, width, 16 + size + (signs ? 7 : 0) + 17);
    }

    void resized() override  { slider.setBounds ((getWidth() - size) / 2, 16, size, size); }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        drawText (g, label, condensed (13.0f, false, 0.11f), cream, area.removeFromTop (16.0f));

        if (signs)
        {
            const auto row = juce::Rectangle<float> ((float) slider.getX(), (float) slider.getBottom() - 8.0f, (float) size, 14.0f);
            drawText (g, "-", condensed (13.0f), cream, row, juce::Justification::centredLeft);
            drawText (g, "+", condensed (13.0f), cream, row, juce::Justification::centredRight);
        }

        char text[32];
        tandem_param_format (index, (float) slider.getValue(), text, sizeof (text));
        drawText (g, text, condensed (13.0f), amber, area.removeFromBottom (17.0f));
    }

    void setDimmed (bool dimmed)  { slider.setAlpha (dimmed ? 0.4f : 1.0f); }

private:
    const int index;
    const juce::String label;
    const int size;
    const bool signs;
    juce::Slider slider;
    juce::SliderParameterAttachment attachment;
};

//==============================================================================
class WaveButton final : public juce::Button
{
public:
    WaveButton (const juce::String& waveName, int waveIndex) : juce::Button (waveName), wave (waveIndex) {}

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        const bool on = getToggleState();
        const auto foreground = on ? ink : cream;
        g.fillAll (on ? cream : (highlighted ? ink.brighter (0.2f) : ink));

        static const float shapes[3][16] = {
            { 2,15, 13,3, 13,15, 24,3, 24,15, -1 },
            { 2,15, 2,3, 8,3, 8,15, 14,15, 14,3, 20,3, 20,15 },
            { 2,15, 2,3, 4,3, 4,15, 8,15, 8,3, 17,3, 17,15 }
        };
        juce::Path path;
        const float left = (float) getWidth() * 0.5f - 14.0f, top = 8.0f;
        for (int i = 0; i + 1 < 16; i += 2)
        {
            if (shapes[wave][i] <= 0)
                break;
            const juce::Point<float> p (left + shapes[wave][i], top + shapes[wave][i + 1]);
            if (i == 0) path.startNewSubPath (p); else path.lineTo (p);
        }
        if (wave == 2) // the narrow third pulse of the PWM symbol
        {
            for (const auto& p : { juce::Point<float> (20, 15), { 20, 3 }, { 22, 3 }, { 22, 15 }, { 26, 15 } })
                path.lineTo (left + p.x, top + p.y);
        }
        else if (wave == 1)
        {
            path.lineTo (left + 26, top + 15);
        }

        g.setColour (foreground);
        g.strokePath (path, juce::PathStrokeType (2.0f));
        drawText (g, getName().toUpperCase(), condensed (12.0f, false, 0.08f), foreground,
                  getLocalBounds().toFloat().withTrimmedTop (30.0f).withTrimmedBottom (5.0f));
    }

private:
    const int wave;
};

class WaveSwitch final : public juce::Component
{
public:
    WaveSwitch (TandemProcessor& processor, int paramIndex, std::function<void (int)> onChange)
        : changed (std::move (onChange)),
          attachment (processor.parameter (paramIndex), [this] (float v) { select (juce::roundToInt (v)); })
    {
        const char* names[] = { "Saw", "Pulse", "PWM" };
        for (int i = 0; i < 3; ++i)
        {
            auto* button = buttons.add (new WaveButton (names[i], i));
            button->setTitle (processor.parameter (paramIndex).getName (64) + " " + names[i]);
            button->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (button);
        }
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (frame);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    }

    void resized() override
    {
        for (int i = 0; i < 3; ++i)
            buttons[i]->setBounds (3 + i * 56, 3, 54, getHeight() - 6);
    }

private:
    void select (int wave)
    {
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (i == wave, juce::dontSendNotification);
        changed (wave);
    }

    std::function<void (int)> changed;
    juce::OwnedArray<WaveButton> buttons;
    juce::ParameterAttachment attachment;
};

//==============================================================================
class LampButton final : public juce::Button
{
public:
    explicit LampButton (const juce::String& caption) : juce::Button (caption) {}

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        auto area = getLocalBounds().toFloat().withTrimmedBottom (3.0f);
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (area.translated (0, 3), 5.0f);
        if (down)
            area.translate (0, 2);
        g.setColour (cream);
        g.fillRoundedRectangle (area, 5.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (area.reduced (1), 5.0f, 2.0f);

        drawLamp (g, { area.getX() + 18.0f, area.getCentreY() }, 9.0f, getToggleState() || (down && ! getClickingTogglesState()));
        drawText (g, getName(), condensed (15.0f, true, 0.13f), ink, area.withTrimmedLeft (22.0f));
    }
};

//==============================================================================
// Three fixed octaves, multi-touch, no scrolling.
class Keyboard final : public juce::Component, private juce::MidiKeyboardState::Listener, private juce::AsyncUpdater
{
public:
    explicit Keyboard (juce::MidiKeyboardState& s) : state (s)  { state.addListener (this); }

    ~Keyboard() override
    {
        state.removeListener (this);
        cancelPendingUpdate();
        for (const auto& [source, note] : touches)
            state.noteOff (1, note, 0.0f);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0b0b0b));

        for (int note = TANDEM_KEYBOARD_LOW_NOTE; note <= TANDEM_KEYBOARD_HIGH_NOTE; ++note)
        {
            if (isBlack (note))
                continue;
            const auto key = keyBounds (note);
            const bool down = state.isNoteOnForChannels (0xffff, note);
            juce::Path shape;
            shape.addRoundedRectangle (key.getX(), key.getY(), key.getWidth() - 2, key.getHeight(), 5, 5, false, false, true, true);
            g.setColour (down ? orange : juce::Colour (0xfff4eeda));
            g.fillPath (shape);
            g.setColour (juce::Colour (0x22000000));
            g.fillRect (key.getX(), key.getBottom() - 6, key.getWidth() - 2, 3.0f);
            if (note % 12 == 0)
                drawText (g, "C" + juce::String (note / 12 - 1), condensed (12.0f), juce::Colour (0xff4a4434),
                          key.withTrimmedTop (key.getHeight() - 24));
        }

        for (int note = TANDEM_KEYBOARD_LOW_NOTE; note <= TANDEM_KEYBOARD_HIGH_NOTE; ++note)
        {
            if (! isBlack (note))
                continue;
            const auto key = keyBounds (note);
            juce::Path shape;
            shape.addRoundedRectangle (key.getX(), key.getY(), key.getWidth(), key.getHeight(), 4, 4, false, false, true, true);
            g.setColour (state.isNoteOnForChannels (0xffff, note) ? orange.darker (0.3f) : juce::Colour (0xff161616));
            g.fillPath (shape);
            g.setColour (juce::Colour (0xff333333));
            g.fillRect (key.getX() + 1, key.getBottom() - 8, key.getWidth() - 2, 5.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override  { touch (e); }
    void mouseDrag (const juce::MouseEvent& e) override  { touch (e); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto found = touches.find (e.source.getIndex());
        if (found != touches.end())
        {
            state.noteOff (1, found->second, 0.0f);
            touches.erase (found);
        }
    }

private:
    static bool isBlack (int note)  { return juce::MidiMessage::isMidiNoteBlack (note); }

    static int whiteKeysBelow (int note)
    {
        int count = 0;
        for (int n = TANDEM_KEYBOARD_LOW_NOTE; n < note; ++n)
            count += isBlack (n) ? 0 : 1;
        return count;
    }

    juce::Rectangle<float> keyBounds (int note) const
    {
        const float white = (float) getWidth() / (float) (whiteKeysBelow (TANDEM_KEYBOARD_HIGH_NOTE) + 1);
        const float x = (float) whiteKeysBelow (note) * white;
        if (isBlack (note))
            return { x - white * 0.32f - 1.0f, 0.0f, white * 0.64f, (float) getHeight() * 0.6f };
        return { x, 0.0f, white, (float) getHeight() };
    }

    int noteAt (juce::Point<float> position) const
    {
        for (const bool black : { true, false })
            for (int note = TANDEM_KEYBOARD_LOW_NOTE; note <= TANDEM_KEYBOARD_HIGH_NOTE; ++note)
                if (isBlack (note) == black && keyBounds (note).contains (position))
                    return note;
        return -1;
    }

    // Sliding across the keys plays each one.
    void touch (const juce::MouseEvent& e)
    {
        const int source = e.source.getIndex();
        const int note = noteAt (e.position);
        const auto found = touches.find (source);
        const int previous = found != touches.end() ? found->second : -1;

        if (note == previous)
            return;
        if (previous >= 0)
        {
            state.noteOff (1, previous, 0.0f);
            touches.erase (source);
        }
        if (note >= 0)
        {
            touches[source] = note;
            state.noteOn (1, note, 1.0f);
        }
    }

    void handleNoteOn (juce::MidiKeyboardState*, int, int, float) override   { triggerAsyncUpdate(); }
    void handleNoteOff (juce::MidiKeyboardState*, int, int, float) override  { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override                                        { repaint(); }

    juce::MidiKeyboardState& state;
    std::map<int, int> touches;
};
} // namespace

//==============================================================================
class TandemPanel final : public juce::Component, private juce::Timer
{
public:
    TandemPanel (TandemProcessor& p, bool withKeyboard) : processor (p)
    {
        setLookAndFeel (&look);

        for (int v = 0; v < 2; ++v)
        {
            const int base = v == 0 ? TANDEM_VCO1_FREQ : TANDEM_VCO2_FREQ;
            const int centre = v == 0 ? 191 : 351;
            auto& frequency = addKnob (base + (TANDEM_VCO1_FREQ - TANDEM_VCO1_FREQ), "FREQUENCY", 100);
            auto& level = addKnob (base + (TANDEM_VCO1_LEVEL - TANDEM_VCO1_FREQ), "LEVEL", 78);
            auto& divide = addKnob (base + (TANDEM_VCO1_PWM_DIVIDE - TANDEM_VCO1_FREQ),
                                    juce::String::fromUTF8 ("PWM \xc3\xb7"), 78);
            frequency.place (141, centre - 66, 118);
            level.place (431, centre - 55, 90);
            divide.place (529, centre - 55, 90);

            auto* waves = switches.add (new WaveSwitch (p, base + (TANDEM_VCO1_WAVE - TANDEM_VCO1_FREQ),
                [&divide] (int wave) { divide.setDimmed (wave != TANDEM_WAVE_PWM); }));
            waves->setBounds (208, centre - 31, 172, 62);
            addAndMakeVisible (waves);
        }

        addKnob (TANDEM_CUTOFF, "CUTOFF", 128).place (709, 135, 180);
        addKnob (TANDEM_RESONANCE, "RESONANCE", 78).place (656, 310, 104);
        addKnob (TANDEM_EG_AMOUNT, "EG AMOUNT", 78, true).place (762, 310, 104);
        addKnob (TANDEM_VCF_ATTACK, "ATTACK", 80).place (889, 147, 96);
        addKnob (TANDEM_VCF_DECAY, "DECAY", 80).place (985, 147, 96);
        addKnob (TANDEM_VCA_ATTACK, "ATTACK", 80).place (889, 297, 96);
        addKnob (TANDEM_VCA_DECAY, "DECAY", 80).place (985, 297, 96);
        addKnob (TANDEM_VOLUME, "VOLUME", 90).place (1107, 135, 100);

        triggerButton.setTriggeredOnMouseDown (true);
        triggerButton.onClick = [this] { processor.trigger(); };
        holdButton.setClickingTogglesState (true);
        holdButton.setToggleState (p.isHeld(), juce::dontSendNotification);
        holdButton.onClick = [this] { processor.setHold (holdButton.getToggleState()); };
        triggerButton.setBounds (1055, 286, 104, 53);
        holdButton.setBounds (1055, 355, 104, 53);
        addAndMakeVisible (triggerButton);
        addAndMakeVisible (holdButton);

        if (withKeyboard)
        {
            keyboard = std::make_unique<Keyboard> (p.keyboardState);
            keyboard->setBounds (woodWidth, panelHeight + 13, panelWidth - 2 * woodWidth, keyboardHeight - 13);
            addAndMakeVisible (*keyboard);
        }

        setSize (panelWidth, panelHeight + (withKeyboard ? keyboardHeight : 0));
        lastNoteCounter = p.getNoteCounter();
        startTimerHz (30);
    }

    ~TandemPanel() override  { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (enamel);
        paintWood (g, 0.0f);
        paintWood (g, (float) (panelWidth - woodWidth));

        for (const auto& screw : { juce::Point<float> (39, 13), { 1161, 13 }, { 39, 447 }, { 1161, 447 } })
        {
            g.setColour (juce::Colour (0xff9a958a));
            g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (screw));
            g.setColour (juce::Colour (0xff333333));
            g.drawLine ({ screw.translated (-4, 3), screw.translated (4, -3) }, 2.0f);
        }

        drawText (g, "TANDEM", wide (34.0f, 0.22f), cream, { 56, 12, 300, 58 }, juce::Justification::centredLeft);
        drawText (g, "TWIN OSCILLATOR SYNTHESIZER", condensed (15.0f, false, 0.26f), cream,
                  { 360, 24, 420, 40 }, juce::Justification::centredLeft);
        drawLamp (g, { 1096, 40 }, 11.0f, midiLamp > 0);
        drawText (g, "MIDI", condensed (13.0f, false, 0.15f), cream, { 1108, 30, 46, 20 });

        g.setColour (orange);
        g.fillRect (46, 78, 1108, 4);
        g.setColour (cream);
        g.fillRect (46, 85, 1108, 2);

        paintSection (g, { 35, 111, 550, 320 }, "OSCILLATORS");
        paintSection (g, { 593, 111, 232, 320 }, "FILTER");
        paintSection (g, { 833, 111, 208, 320 }, "ENVELOPES");
        paintSection (g, { 1049, 111, 116, 320 }, "OUTPUT");

        drawText (g, "FILTER", wide (11.0f), cream, { 833, 128, 208, 18 });
        drawText (g, "AMP", wide (11.0f), cream, { 833, 278, 208, 18 });

        for (int v = 0; v < 2; ++v)
        {
            const juce::Point<float> centre (64.0f, v == 0 ? 191.0f : 351.0f);
            juce::Graphics::ScopedSaveState saved (g);
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, centre.x, centre.y));
            drawText (g, "VCO " + juce::String (v + 1), wide (13.0f), cream,
                      juce::Rectangle<float> (100, 20).withCentre (centre));
        }

        if (keyboard != nullptr)
        {
            g.setColour (juce::Colour (0xff0b0b0b));
            g.fillRect (woodWidth, panelHeight, panelWidth - 2 * woodWidth, 13);
            g.setColour (orange);
            g.fillRect (woodWidth, panelHeight, panelWidth - 2 * woodWidth, 3);
        }
    }

private:
    Knob& addKnob (int index, const juce::String& label, int size, bool signs = false)
    {
        auto* knob = knobs.add (new Knob (processor, index, label, size, signs));
        addAndMakeVisible (knob);
        return *knob;
    }

    void paintWood (juce::Graphics& g, float x) const
    {
        const juce::uint32 grain[] = { 0xff4a2a16, 0xff6a3f22, 0xff54301a, 0xff764a2a };
        const float widths[] = { 7, 4, 8, 8 };
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion ((int) x, 0, woodWidth, getHeight());
        float at = x;
        for (int i = 0; at < x + (float) woodWidth; ++i)
        {
            g.setColour (juce::Colour (grain[i % 4]));
            g.fillRect (at, 0.0f, widths[i % 4], (float) getHeight());
            at += widths[i % 4];
        }
    }

    static void paintSection (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title)
    {
        g.setColour (frame);
        g.drawRoundedRectangle (area, 8.0f, 1.5f);
        const auto font = wide (11.0f, 0.18f);
        const float width = juce::GlyphArrangement::getStringWidth (font, title) + 20.0f;
        const auto plate = juce::Rectangle<float> (width, 17.0f).withCentre ({ area.getCentreX(), area.getY() });
        g.setColour (enamel);
        g.fillRect (plate);
        drawText (g, title, font, orange, plate);
    }

    void timerCallback() override
    {
        const int counter = processor.getNoteCounter();
        const int previous = midiLamp;
        if (counter != lastNoteCounter)
        {
            lastNoteCounter = counter;
            midiLamp = 4;
        }
        else if (midiLamp > 0)
        {
            --midiLamp;
        }
        if ((previous > 0) != (midiLamp > 0))
            repaint (1085, 28, 24, 24);
    }

    TandemProcessor& processor;
    KnobLookAndFeel look;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<WaveSwitch> switches;
    LampButton triggerButton { "TRIGGER" }, holdButton { "HOLD" };
    std::unique_ptr<Keyboard> keyboard;
    int midiLamp = 0, lastNoteCounter = 0;
};

//==============================================================================
TandemEditor::TandemEditor (TandemProcessor& p) : AudioProcessorEditor (p)
{
    // Only the standalone app has the on-screen keyboard.
    const bool standalone = p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    panel = std::make_unique<TandemPanel> (p, standalone);
    addAndMakeVisible (*panel);

    const int width = panel->getWidth(), height = panel->getHeight();
    float scale = 1.0f;

    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        scale = juce::jlimit (0.5f, 1.0f, juce::jmin (0.95f * (float) display->userBounds.getWidth() / (float) width,
                                                      0.85f * (float) display->userBounds.getHeight() / (float) height));

    setResizable (true, true);
    setResizeLimits (width / 2, height / 2, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio ((double) width / (double) height);
    setSize (juce::roundToInt ((float) width * scale), juce::roundToInt ((float) height * scale));
}

TandemEditor::~TandemEditor() = default;

void TandemEditor::resized()
{
    if (panel != nullptr)
        panel->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) panel->getWidth()));
}
