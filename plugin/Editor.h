/* SPDX-License-Identifier: MPL-2.0 */
/* The window: the map, and every control beside it. Colours, words and what is idle are the firmware's (theme_data.h, PARAM,
 * pl_idle). It is drawn at 1120 x 760 and scaled, so it can be made as large as one needs. */
#pragma once
#include "Processor.h"

struct Look : juce::LookAndFeel_V4
{
    juce::Colour bg, line, dim, gray, fg, hi, eng[PL_ENGINES];
    void set (int theme);
    static int themes();
    static juce::String themeName (int);
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {}
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (14.0f)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (16.0f)); }
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
};

/* one control: an arc, its name, its value. Drag, wheel or arrow keys; a click lists the choices, or types a number */
class Knob : public juce::Slider
{
public:
    Knob (PleromaProcessor&, int id, Look&, std::function<void (Knob&)> touched);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void setIdle (const juce::String& why);
    juce::String reading() const { return param.getCurrentValueAsText(); }
    juce::String title() const { return label; }
    const int id;

private:
    void choose();
    void type();
    juce::RangedAudioParameter& ranged() { return param; }
    PleromaProcessor& proc;
    juce::AudioParameterInt& param;
    Look& look;
    juce::String label, idle;
    bool listed;                                         // its values are few, and words
    juce::SliderParameterAttachment link;
    std::unique_ptr<juce::TextEditor> box;
};

class Map : public juce::Component, public juce::SettableTooltipClient
{
public:
    Map (PleromaProcessor&, Look&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void tick();
    void say (const juce::String& a, const juce::String& b) { big = a; small = b; bigFor = 30; repaint(); }

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (14.0f, 22.0f); }
    void go (juce::Point<float>);
    PleromaProcessor& proc;
    Look& look;
    std::array<micro_patch_t, PL_CORPUS> patches;
    std::array<float, PL_CORPUS> glow {};
    std::array<juce::uint32, PL_CORPUS> seen {};
    juce::String big, small;
    int bigFor = 0;
};

/* sixteen families of eight waves. A click lights a family or puts it out; the small cells, one wave */
class Waves : public juce::Component, public juce::TooltipClient
{
public:
    Waves (PleromaProcessor& p, Look& l) : proc (p), look (l) { setTitle ("Wavetables"); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String getTooltip() override;

private:
    juce::Rectangle<float> cell (int family) const;
    int waveAt (juce::Point<float>, int& family) const;   // -1: the family's own part
    bool lit (int w) const { return proc.waves (w / 32) >> (w % 32) & 1u; }
    PleromaProcessor& proc;
    Look& look;
};

class PleromaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PleromaEditor (PleromaProcessor&);
    ~PleromaEditor() override;
    void tick() { timerCallback(); }                     // (for the tests)
    void resized() override;

    struct Page : juce::Component
    {
        explicit Page (PleromaEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void resized() override;
        PleromaEditor& ed;
    };

private:
    struct Card { juce::String name; std::vector<int> ids; juce::Rectangle<int> at; };
    void timerCallback() override;
    void refresh();
    void scenes();
    void moreMenu();
    void step (int by);
    Knob& knob (int id) { return *knobs[(size_t) id]; }

    PleromaProcessor& proc;
    Look look;
    Page page { *this };
    std::array<std::unique_ptr<Knob>, P_N> knobs;
    Map map;
    Waves waves;
    std::vector<Card> cards;
    juce::TextButton before { "<" }, after { ">" }, name, loop { "New loop" }, latch { "Latch" }, sync { "Host tempo" }, silence { "Silence" }, more { "More" };
    std::array<juce::TextButton, PL_ENGINES> engines;
    std::unique_ptr<juce::ButtonParameterAttachment> latchLink, syncLink;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 500 };
    juce::Rectangle<int> meters, chords;
    int beats = 0, theme = -1;
    juce::String shownName;
};
