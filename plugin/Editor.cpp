/* SPDX-License-Identifier: MPL-2.0 */
#include "Editor.h"
#include "theme_data.h"

static constexpr int W = 1120, H = 760;
static juce::Font font (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }
static juce::Colour c24 (uint32_t c) { return juce::Colour (0xFF000000u | c); }

/* ------------------------------------------------------------------- look --- */
int Look::themes() { return (int) juce::numElementsInArray (THEMES); }
juce::String Look::themeName (int i) { return THEMES[i % themes()].name; }
void Look::set (int i)
{
    const auto& t = THEMES[juce::jlimit (0, themes() - 1, i)];
    bg = c24 (t.bg), line = c24 (t.line), dim = c24 (t.dim), gray = c24 (t.gray), fg = c24 (t.fg), hi = c24 (t.hi);
    for (int e = 0; e < PL_ENGINES; ++e)
        eng[e] = c24 (t.eng[e]);
    setColour (juce::TextButton::textColourOffId, fg);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::PopupMenu::backgroundColourId, line);
    setColour (juce::PopupMenu::textColourId, fg);
    setColour (juce::PopupMenu::headerTextColourId, gray);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, hi);
    setColour (juce::PopupMenu::highlightedTextColourId, bg);
    setColour (juce::TextEditor::backgroundColourId, bg);
    setColour (juce::TextEditor::textColourId, fg);
    setColour (juce::TextEditor::highlightColourId, dim);
    setColour (juce::TextEditor::outlineColourId, hi);
    setColour (juce::TextEditor::focusedOutlineColourId, hi);
    setColour (juce::CaretComponent::caretColourId, fg);
    setColour (juce::AlertWindow::backgroundColourId, line);
    setColour (juce::AlertWindow::textColourId, fg);
}
void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (b.getToggleState() ? hi : over ? dim.withAlpha (0.6f) : line);
    g.fillRoundedRectangle (r, 6.0f);
    if (b.hasKeyboardFocus (true))
    {
        g.setColour (fg);
        g.drawRoundedRectangle (r, 6.0f, 2.0f);
    }
}
juce::Rectangle<int> Look::getTooltipBounds (const juce::String& t, juce::Point<int> p, juce::Rectangle<int> parent)
{
    juce::TextLayout l;
    juce::AttributedString s (t);
    s.setFont (font (15.0f));
    l.createLayout (s, 320.0f);
    return juce::Rectangle<int> (p.x + 12, p.y + 18, (int) l.getWidth() + 20, (int) l.getHeight() + 14).constrainedWithin (parent);
}
void Look::drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h)
{
    g.fillAll (line);
    g.setColour (hi);
    g.drawRect (0, 0, w, h);
    juce::AttributedString s (t);
    s.setFont (font (15.0f));
    s.setColour (fg);
    juce::TextLayout l;
    l.createLayout (s, 320.0f);
    l.draw (g, juce::Rectangle<float> (10.0f, 7.0f, (float) w - 20.0f, (float) h - 14.0f));
}

/* ------------------------------------------------------------------ a knob --- */
static juce::String labelOf (int id)
{
    switch (id)
    {
        case P_PICK: return "Pick";
        case P_PRESS: return "Pressure";
        case P_CHANGE: return "Change";
        case P_ROTATE: return "Rotate";
        case P_PROG: return "Progression";
        case P_COMPRESS: return "Compress";
        case P_MINE: return "Length";
        default: break;
    }
    if (id >= P_MINE1)
        return juce::String (id - P_MINE1 + 1);
    const auto s = juce::String (PARAM[id].name).toLowerCase();
    return s.substring (0, 1).toUpperCase() + s.substring (1);
}
Knob::Knob (PleromaProcessor& p, int i, Look& l, std::function<void (Knob&)> touched)
    : juce::Slider (RotaryHorizontalVerticalDrag, NoTextBox), id (i), proc (p), param (p.param (i)), look (l), label (labelOf (i)), link (param, *this)
{
    const int n = PARAM[id].max - PARAM[id].min;
    listed = n < 16 && id != P_STEPS && id != P_HITS && id != P_ROTATE && id != P_MINE && id < P_MINE1;
    setMouseDragSensitivity (n < 16 ? 26 * (n + 4) / 4 : 240);
    setDoubleClickReturnValue (true, PARAM[id].def);
    setWantsKeyboardFocus (true);
    setTitle (param.getName (64));
    setIdle ({});
    onValueChange = [this, touched] { if (hasKeyboardFocus (true) || isMouseButtonDown() || isMouseOver()) touched (*this); repaint(); };
}
void Knob::setIdle (const juce::String& why)
{
    if (why == idle && getTooltip().isNotEmpty())
        return;
    idle = why;
    setTooltip (juce::String (PARAM[id].help) + (why.isEmpty() ? juce::String() : "\n\nIt does nothing now: " + why.toLowerCase() + "."));
    repaint();
}
void Knob::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const bool faint = idle.isNotEmpty();
    const auto mid = juce::Point<float> (b.getCentreX(), 25.0f);
    const float r = 19.0f, a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
    const float at = (float) valueToProportionOfLength (getValue());
    if (hasKeyboardFocus (true) || isMouseOver())
    {
        g.setColour (look.dim.withAlpha (hasKeyboardFocus (true) ? 0.55f : 0.3f));
        g.fillRoundedRectangle (b.reduced (1.0f), 6.0f);
    }
    juce::Path back, front;
    back.addCentredArc (mid.x, mid.y, r, r, 0, a0, a1, true);
    g.setColour (faint ? look.line.brighter (0.08f) : look.dim);
    g.strokePath (back, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (! faint)
    {
        front.addCentredArc (mid.x, mid.y, r, r, 0, a0, a0 + (a1 - a0) * juce::jmax (0.004f, at), true);
        g.setColour (look.hi);
        g.strokePath (front, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float a = a0 + (a1 - a0) * at;
        g.setColour (look.fg);
        g.drawLine (mid.x + 6.0f * std::sin (a), mid.y - 6.0f * std::cos (a), mid.x + 13.0f * std::sin (a), mid.y - 13.0f * std::cos (a), 3.0f);
    }
    auto text = b.withTrimmedTop (46.0f);
    g.setColour (faint ? look.gray : look.fg);
    g.setFont (font (15.0f, ! faint));
    g.drawFittedText (reading(), text.removeFromTop (18.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    g.setColour (look.gray);
    g.setFont (font (13.0f));
    g.drawFittedText (label, text.removeFromTop (16.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
}
void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        listed ? choose() : type();
    else
        juce::Slider::mouseDown (e);
}
void Knob::mouseUp (const juce::MouseEvent& e)
{
    juce::Slider::mouseUp (e);
    if (listed && ! e.mods.isPopupMenu() && ! e.mouseWasDraggedSinceMouseDown() && e.getNumberOfClicks() == 1)
        choose();
    repaint();
}
bool Knob::keyPressed (const juce::KeyPress& k)
{
    const int big = juce::jmax (1, (PARAM[id].max - PARAM[id].min) / 12);
    if (k == juce::KeyPress::returnKey) { listed ? choose() : type(); return true; }
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { setValue (PARAM[id].def, juce::sendNotificationSync); return true; }
    for (auto [key, by] : { std::pair (juce::KeyPress::upKey, 1), { juce::KeyPress::rightKey, 1 }, { juce::KeyPress::downKey, -1 }, { juce::KeyPress::leftKey, -1 },
                            { juce::KeyPress::pageUpKey, big }, { juce::KeyPress::pageDownKey, -big } })
        if (k.isKeyCode (key)) { setValue (getValue() + by, juce::sendNotificationSync); return true; }
    return false;
}
void Knob::choose()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&look);
    for (int v = PARAM[id].min; v <= PARAM[id].max; ++v)
        m.addItem (v + 1, ranged().getText (param.convertTo0to1 ((float) v), 64), true, v == param.get());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<Knob> (this)] (int v)
                     { if (safe != nullptr && v > 0) safe->setValue (v - 1, juce::sendNotificationSync); });
}
void Knob::type()
{
    box = std::make_unique<juce::TextEditor>();
    addAndMakeVisible (*box);
    box->setBounds (2, 44, getWidth() - 4, 22);
    box->setFont (font (15.0f));
    box->setJustification (juce::Justification::centred);
    box->setText (reading(), false);
    box->selectAll();
    box->grabKeyboardFocus();
    const auto end = [safe = juce::Component::SafePointer<Knob> (this)] (bool take) {
        if (safe == nullptr || safe->box == nullptr) return;
        const auto t = safe->box->getText();
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->box = nullptr, safe->repaint(); });
        if (take) safe->setValue (juce::roundToInt (safe->param.convertFrom0to1 (safe->ranged().getValueForText (t))), juce::sendNotificationSync);
    };
    box->onReturnKey = [end] { end (true); };
    box->onEscapeKey = [end] { end (false); };
    box->onFocusLost = [end] { end (true); };
}

/* ----------------------------------------------------------------- the map --- */
static const char* const ENGINE[PL_ENGINES] = { "FM", "Wave", "Pluck", "Noise", "Voice" };
static const char* const ENGINE_SAYS[PL_ENGINES] = { "Metal, bells, bass", "The shapes you light below", "Strings, wood, snares", "Breath, hiss, crunch", "Vowels" };

Map::Map (PleromaProcessor& p, Look& l) : proc (p), look (l)
{
    auto mem = std::make_unique<pl_mem_t>();
    auto e = std::make_unique<pl_t>();
    pl_init (e.get(), mem.get());                        // (the 256 patches, from the engine itself)
    std::copy (std::begin (e->c), std::end (e->c), patches.begin());
    for (size_t i = 0; i < seen.size(); ++i)
        seen[i] = proc.hits[i].load();
    setTitle ("The map: dark to bright, calm to noisy");
    setWantsKeyboardFocus (true);
    setTooltip ("Drag to put the cursor. Left is dark, right is bright; low is calm, high is noisy. The wheel makes the circle wider.");
}
void Map::tick()
{
    for (size_t i = 0; i < seen.size(); ++i)
    {
        const auto n = proc.hits[i].load();
        glow[i] = n != seen[i] ? 1.0f : glow[i] * 0.86f;
        seen[i] = n;
    }
    if (bigFor > 0)
        --bigFor;
    repaint();
}
static void mark (juce::Graphics& g, float x, float y, float r, int engine)            // the engines differ in shape too
{
    juce::Path p;
    switch (engine)
    {
        case ENG_FM: p.addTriangle (x, y - r * 1.2f, x + r * 1.1f, y + r * 0.8f, x - r * 1.1f, y + r * 0.8f); break;
        case ENG_WAVE: p.addRectangle (x - r, y - r, 2 * r, 2 * r); break;
        case ENG_PLUCK: p.addEllipse (x - r, y - r, 2 * r, 2 * r); break;
        case ENG_NOISE: p.addRectangle (x - r * 1.3f, y - r * 0.4f, 2.6f * r, 0.8f * r); p.addRectangle (x - r * 0.4f, y - r * 1.3f, 0.8f * r, 2.6f * r); break;
        default: p.addQuadrilateral (x, y - r * 1.3f, x + r * 1.3f, y, x, y + r * 1.3f, x - r * 1.3f, y); break;
    }
    p.setUsingNonZeroWinding (true);
    g.fillPath (p);
}
void Map::paint (juce::Graphics& g)
{
    const auto whole = getLocalBounds().toFloat(), a = area();
    g.setColour (look.bg.darker (0.25f));
    g.fillRoundedRectangle (whole, 10.0f);
    const auto px = [&] (float x) { return a.getX() + x / 255.0f * a.getWidth(); };
    const auto py = [&] (float y) { return a.getBottom() - y / 255.0f * a.getHeight(); };
    const bool smooth = proc.param (P_PICK).get() == PICK_SMOOTH;
    const int on = proc.param (P_ENGINES).get();
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < patches.size(); ++i)
        {
            const auto& c = patches[i];
            const bool lit = glow[i] > 0.08f, use = smooth ? c.engine == ENG_FM : (on >> c.engine & 1) != 0;
            if (lit != (pass == 1))
                continue;
            g.setColour (look.eng[c.engine].withAlpha (lit ? 0.55f + 0.45f * glow[i] : use ? 0.62f : 0.18f));
            mark (g, px (c.x), py (c.y), lit ? 4.0f + 7.0f * glow[i] : use ? 3.6f : 2.6f, c.engine);
        }
    const float x = px (proc.cx), y = py (proc.cy), rx = proc.reach / 255.0f * a.getWidth(), ry = proc.reach / 255.0f * a.getHeight();
    if (! smooth)
    {
        g.setColour (look.hi.withAlpha (0.07f));
        g.fillEllipse (x - rx, y - ry, 2 * rx, 2 * ry);
        g.setColour (look.gray);
        g.drawEllipse (x - rx, y - ry, 2 * rx, 2 * ry, 1.5f);
    }
    if (proc.param (P_MOVE).get())
    {
        g.setColour (look.gray);
        g.fillEllipse (px ((float) proc.param (P_X).get()) - 3.5f, py ((float) proc.param (P_Y).get()) - 3.5f, 7.0f, 7.0f);
    }
    g.setColour (look.fg);
    g.fillRect (x - 13.0f, y - 1.0f, 26.0f, 2.0f);
    g.fillRect (x - 1.0f, y - 13.0f, 2.0f, 26.0f);
    g.setColour (look.gray);
    g.setFont (font (13.0f));
    const auto ends = getLocalBounds().reduced (14, 3);
    g.drawText ("DARK", ends, juce::Justification::bottomLeft);
    g.drawText ("BRIGHT", ends, juce::Justification::bottomRight);
    g.drawText ("CALM", ends, juce::Justification::centredBottom);
    g.drawText ("NOISY", ends, juce::Justification::centredTop);
    if (bigFor > 0)                                      /* what was turned, in large print */
    {
        const auto r = whole.withTrimmedTop (28.0f).removeFromTop (76.0f).reduced (14.0f, 0.0f);
        g.setColour (look.line.withAlpha (0.94f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (look.gray);
        g.setFont (font (16.0f));
        g.drawText (small, r.reduced (14.0f, 6.0f), juce::Justification::topLeft);
        g.setColour (look.fg);
        g.setFont (font (40.0f, true));
        g.drawFittedText (big, r.reduced (14.0f, 2.0f).toNearestInt(), juce::Justification::bottomLeft, 1);
    }
    if (hasKeyboardFocus (true))
    {
        g.setColour (look.fg);
        g.drawRoundedRectangle (whole.reduced (1.0f), 10.0f, 2.0f);
    }
}
void Map::go (juce::Point<float> p)
{
    const auto a = area();
    proc.param (P_X) = juce::jlimit (0, 255, juce::roundToInt ((p.x - a.getX()) / a.getWidth() * 255.0f));
    proc.param (P_Y) = juce::jlimit (0, 255, juce::roundToInt ((a.getBottom() - p.y) / a.getHeight() * 255.0f));
}
void Map::mouseDown (const juce::MouseEvent& e)
{
    proc.param (P_X).beginChangeGesture();
    proc.param (P_Y).beginChangeGesture();
    go (e.position);
}
void Map::mouseDrag (const juce::MouseEvent& e) { go (e.position); }
void Map::mouseUp (const juce::MouseEvent&)
{
    proc.param (P_X).endChangeGesture();
    proc.param (P_Y).endChangeGesture();
}
void Map::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    auto& p = proc.param (P_SCATTER);
    const float d = w.deltaY * (w.isReversed ? -1.0f : 1.0f) * 40.0f;
    if (const int by = d > 0 ? juce::jmax (1, (int) d) : d < 0 ? juce::jmin (-1, (int) d) : 0)
    {
        p.beginChangeGesture();
        p = juce::jlimit ((int) PARAM[P_SCATTER].min, (int) PARAM[P_SCATTER].max, p.get() + by);
        p.endChangeGesture();
        say (p.getCurrentValueAsText(), "Scatter");
    }
}
bool Map::keyPressed (const juce::KeyPress& k)
{
    const int by = k.getModifiers().isShiftDown() ? 1 : 6;
    int x = 0, y = 0;
    if (k.isKeyCode (juce::KeyPress::leftKey)) x = -by;
    else if (k.isKeyCode (juce::KeyPress::rightKey)) x = by;
    else if (k.isKeyCode (juce::KeyPress::upKey)) y = by;
    else if (k.isKeyCode (juce::KeyPress::downKey)) y = -by;
    else return false;
    auto& p = proc.param (x ? P_X : P_Y);
    p.beginChangeGesture();
    p = juce::jlimit (0, 255, p.get() + x + y);
    p.endChangeGesture();
    return true;
}

/* --------------------------------------------------------------- the waves --- */
juce::Rectangle<float> Waves::cell (int f) const
{
    const float w = (float) getWidth() / 8.0f, h = (float) getHeight() / 2.0f;
    return juce::Rectangle<float> ((float) (f % 8) * w, (float) (f / 8) * h, w, h).reduced (2.0f);
}
int Waves::waveAt (juce::Point<float> p, int& family) const
{
    for (family = 0; family < 16; ++family)
        if (const auto r = cell (family); r.contains (p))
            return p.y > r.getBottom() - 11.0f ? family * 8 + juce::jlimit (0, 7, (int) ((p.x - r.getX()) / r.getWidth() * 8.0f)) : -1;
    family = -1;
    return -1;
}
void Waves::paint (juce::Graphics& g)
{
    for (int f = 0; f < 16; ++f)
    {
        const auto r = cell (f);
        int on = 0;
        for (int k = 0; k < 8; ++k)
            on += lit (f * 8 + k);
        g.setColour (on ? look.line : look.bg.brighter (0.03f));
        g.fillRoundedRectangle (r, 4.0f);
        const int8_t* pic = pl_wave_pic ((uint32_t) (f * 8 + 4));
        juce::Path p;
        const auto a = r.withTrimmedTop (15.0f).withTrimmedBottom (12.0f).reduced (5.0f, 0.0f);
        for (int i = 0; i <= 64; ++i)
        {
            const float x = a.getX() + a.getWidth() * (float) i / 64.0f, y = a.getCentreY() - (float) pic[juce::jmin (255, i * 4)] / 128.0f * a.getHeight() * 0.5f;
            i ? p.lineTo (x, y) : p.startNewSubPath (x, y);
        }
        g.setColour (on ? look.eng[ENG_WAVE] : look.dim);
        g.strokePath (p, juce::PathStrokeType (1.5f));
        g.setColour (on ? look.fg : look.gray);
        g.setFont (font (11.0f));
        g.drawFittedText (pl_wave_family ((uint32_t) f), r.withHeight (15.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        for (int k = 0; k < 8; ++k)
        {
            const float w = r.getWidth() / 8.0f;
            g.setColour (lit (f * 8 + k) ? look.hi : look.dim.withAlpha (0.5f));
            g.fillRect (r.getX() + (float) k * w + 1.0f, r.getBottom() - 7.0f, w - 2.0f, 5.0f);
        }
    }
}
void Waves::mouseDown (const juce::MouseEvent& e)
{
    int f;
    const int w = waveAt (e.position, f);
    if (f < 0)
        return;
    std::array<juce::uint32, 4> v { proc.waves (0), proc.waves (1), proc.waves (2), proc.waves (3) };
    if (w >= 0)
        v[(size_t) w / 32] ^= 1u << (w % 32);
    else
    {
        const auto bits = 0xFFu << (f % 4 * 8);
        if ((v[(size_t) f / 4] & bits) == bits) v[(size_t) f / 4] &= ~bits;
        else v[(size_t) f / 4] |= bits;
    }
    if (! (v[0] | v[1] | v[2] | v[3]))
        return;                                          // (one stays lit, as on the FM-1)
    for (int i = 0; i < 4; ++i)
        proc.setWaves (i, v[(size_t) i]);
    repaint();
}
juce::String Waves::getTooltip()
{
    int f;
    const int w = waveAt (getMouseXYRelative().toFloat(), f);
    if (f < 0)
        return {};
    return w >= 0 ? juce::String (pl_wave_family ((uint32_t) f)) + " " + juce::String (w % 8 + 1) + ": click to light it or put it out"
                  : juce::String (pl_wave_family ((uint32_t) f)) + ": click for all eight. The bars below are one wave each, dark to bright";
}

/* --------------------------------------------------------------- the window --- */
PleromaEditor::PleromaEditor (PleromaProcessor& p)
    : AudioProcessorEditor (p), proc (p), map (p, look), waves (p, look)
{
    setLookAndFeel (&look);
    addAndMakeVisible (page);
    cards = { { "", { P_PICK, P_RATE, P_SCATTER, P_PRESS, P_MOVE, P_SPEED, P_SIZE }, {} },
              { "Grains", { P_STRETCH, P_CHANGE, P_CLOCKS }, {} }, { "Fades", { P_ATTACK, P_RELEASE, P_VELOCITY }, {} },
              { "Rhythm", { P_RHYTHM, P_TEMPO, P_DIV, P_SWING }, {} }, { "Euclid", { P_STEPS, P_HITS, P_ROTATE, P_ACCENT }, {} },
              { "Notes", { P_KEY, P_SCALE, P_SPREAD, P_SHIFT }, {} }, { "Chords", { P_PROG, P_EACH, P_CHORD, P_VOICING }, {} },
              { "Your own chords (progression MINE)", { P_MINE, P_MINE1, P_MINE1 + 1, P_MINE1 + 2, P_MINE1 + 3, P_MINE1 + 4, P_MINE1 + 5, P_MINE1 + 6, P_MINE1 + 7 }, {} },
              { "Effects", { P_DRIVE, P_CRUSH, P_ECHO, P_ECHOTIME, P_SPACE }, {} }, { "Output", { P_COMPRESS, P_LEVEL }, {} } };
    for (auto& c : cards)
        for (int id : c.ids)
        {
            knobs[(size_t) id] = std::make_unique<Knob> (proc, id, look, [this] (Knob& k) { map.say (k.reading(), k.title()); });
            page.addAndMakeVisible (*knobs[(size_t) id]);
        }
    page.addAndMakeVisible (map);
    page.addAndMakeVisible (waves);
    for (int i = 0; i < PL_ENGINES; ++i)
    {
        auto& b = engines[(size_t) i];
        b.setButtonText (ENGINE[i]);
        b.setTooltip (ENGINE_SAYS[i]);
        b.onClick = [this, i] {
            const int v = proc.param (P_ENGINES).get() ^ 1 << i;
            if (v)                                       // (one stays on)
            {
                proc.param (P_ENGINES).beginChangeGesture();
                proc.param (P_ENGINES) = v;
                proc.param (P_ENGINES).endChangeGesture();
            }
            refresh();
        };
        page.addAndMakeVisible (b);
    }
    for (auto* b : { &before, &after, &name, &loop, &latch, &sync, &silence, &more })
        page.addAndMakeVisible (*b);
    before.setTitle ("The scene before"), after.setTitle ("The next scene");
    before.onClick = [this] { step (-1); };
    after.onClick = [this] { step (1); };
    name.onClick = [this] { scenes(); };
    name.setTooltip ("The sixteen scenes, and your own");
    loop.onClick = [this] { proc.newLoop = true; map.say ("NEW LOOP", "Eight new grains"); };
    loop.setTooltip ("Deals eight new grains, as REC does on the FM-1. Heard when Pick is LOOP.");
    silence.onClick = [this] { proc.silence = true; };
    silence.setTooltip ("Everything stops, echoes too");
    more.onClick = [this] { moreMenu(); };
    latch.setClickingTogglesState (true);
    latch.setTooltip ("Notes go on after you let go, until you play others");
    sync.setClickingTogglesState (true);
    sync.setTooltip ("Takes the tempo from your DAW, and lays the steps on its beats. Off: the TEMPO knob.");
    latchLink = std::make_unique<juce::ButtonParameterAttachment> (*proc.latch, latch);
    syncLink = std::make_unique<juce::ButtonParameterAttachment> (*proc.sync, sync);
    page.setSize (W, H);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 5 / 2, H * 5 / 2);
    const auto screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const double fit = screen != nullptr ? juce::jmin (1.0, screen->userBounds.getHeight() * 0.85 / H, screen->userBounds.getWidth() * 0.9 / W) : 1.0;
    setSize ((int) (W * fit), (int) (H * fit));
    refresh();
    startTimerHz (25);
}
PleromaEditor::~PleromaEditor() { setLookAndFeel (nullptr); }
void PleromaEditor::resized() { page.setTransform (juce::AffineTransform::scale ((float) getWidth() / W)); }

void PleromaEditor::Page::resized()
{
    auto& e = ed;
    e.before.setBounds (196, 12, 34, 32), e.name.setBounds (234, 12, 220, 32), e.after.setBounds (458, 12, 34, 32);
    int x = getWidth() - 16;
    for (auto [b, w] : { std::pair (&e.more, 70), { &e.silence, 84 }, { &e.sync, 104 }, { &e.latch, 72 }, { &e.loop, 92 } })
        x -= w, b->setBounds (x, 12, w, 32), x -= 6;
    e.map.setBounds (16, 58, 476, 446);
    const auto row = [&] (std::vector<int> which, juce::Rectangle<int> r) {
        size_t n = 0;
        for (int c : which) n += e.cards[(size_t) c].ids.size();
        const int gap = 8, w = (r.getWidth() - gap * ((int) which.size() - 1)) / (int) n;
        for (size_t i = 0; i < which.size(); ++i)
        {
            auto& c = e.cards[(size_t) which[i]];
            c.at = i + 1 == which.size() ? r : r.removeFromLeft (w * (int) c.ids.size());
            r.removeFromLeft (gap);
            auto in = c.at.withTrimmedTop (c.name.isEmpty() ? 2 : 22).reduced (2, 0);
            const int each = in.getWidth() / (int) c.ids.size();
            for (int id : c.ids)
                e.knob (id).setBounds (in.removeFromLeft (each).withHeight (82));
        }
    };
    row ({ 0 }, { 16, 512, 476, 88 });
    for (int i = 0; i < PL_ENGINES; ++i)
        e.engines[(size_t) i].setBounds (16 + i * 476 / 5, 608, 476 / 5 - 3, 30);
    e.waves.setBounds (14, 644, 480, 104);
    const juce::Rectangle<int> right { 504, 58, 600, 106 };
    row ({ 1, 2 }, right);
    row ({ 3, 4 }, right.translated (0, 114));
    row ({ 5, 6 }, right.translated (0, 228));
    e.chords = { 504, 58 + 342, 600, 26 };
    row ({ 7 }, right.translated (0, 374));
    row ({ 8, 9 }, right.translated (0, 488));
    e.meters = { 504, 660, 600, 88 };
}
void PleromaEditor::Page::paint (juce::Graphics& g)
{
    auto& e = ed;
    const auto& l = e.look;
    g.fillAll (l.bg);
    g.setColour (l.hi);
    g.setFont (font (28.0f, true));
    g.drawText ("Pleroma", 18, 8, 170, 40, juce::Justification::centredLeft);
    for (auto& c : e.cards)
    {
        g.setColour (l.line.withAlpha (0.55f));
        g.fillRoundedRectangle (c.at.toFloat(), 8.0f);
        g.setColour (l.gray);
        g.setFont (font (13.0f, true));
        g.drawText (c.name, c.at.withHeight (22).reduced (10, 0), juce::Justification::centredLeft);
    }
    const auto s = e.proc.scene();                       /* the progression, chord by chord, the one that sounds lit */
    const auto n = pl_prog_len (&s);
    auto r = e.chords;
    g.setFont (font (14.0f, true));
    if (n == 0)
    {
        g.setColour (l.gray);
        g.setFont (font (14.0f));
        g.drawText (s.p[P_PROG] == PROG_DRIFT ? "DRIFT chooses each next chord as it goes. Hold one key."
                                              : "Choose a progression, then hold one key: it is home, and the chords follow.", r.reduced (8, 0), juce::Justification::centredLeft);
    }
    const int home = e.proc.home, minor = e.proc.minor, now = e.proc.chordAt;
    for (uint32_t i = 0; i < n; ++i)
    {
        const auto b = juce::Rectangle<float> ((float) r.getX() + (float) (r.getWidth() * (int) i) / (float) n, (float) r.getY(), (float) r.getWidth() / (float) n - 3.0f, (float) r.getHeight());
        const auto deg = pl_prog_degree (&s, i), m = pl_prog_scale (&s, minor), root = pl_degree (m, deg);
        const auto third = pl_degree (m, deg + 2) - root, fifth = pl_degree (m, deg + 4) - root;
        juce::String t = PL_NOTE[((uint32_t) home + root + s.p[P_SHIFT]) % 12u];
        t << (s.p[P_CHORD] == CH_FIFTH ? "5" : s.p[P_CHORD] == CH_SUS ? "sus" : third < 4 ? (fifth < 7 ? "dim" : "m") : fifth > 7 ? "+" : "");
        g.setColour (now == (int) i ? l.hi : l.line);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (now == (int) i ? l.bg : l.fg);
        g.drawFittedText (t, b.toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
    /* out, compressor, limiter */
    const auto db = [] (float v) { return 20.0f * std::log10 (juce::jmax (1.0e-4f, v)); };
    const float v[3] = { db (e.proc.peak), db (e.proc.squeeze), db (e.proc.held) };
    static const char* const N[3] = { "Out", "Compressor", "Limiter" };
    for (int i = 0; i < 3; ++i)
    {
        const auto line = juce::Rectangle<float> ((float) e.meters.getX(), (float) (e.meters.getY() + 4 + i * 28), (float) e.meters.getWidth(), 24.0f);
        const auto bar = line.withTrimmedLeft (96.0f).withTrimmedRight (84.0f).reduced (0.0f, 6.0f);
        const int d = juce::roundToInt (v[i]);
        g.setColour (l.gray);
        g.setFont (font (14.0f));
        g.drawText (N[i], line, juce::Justification::centredLeft);
        g.setColour (l.fg);
        g.drawText (i == 1 && ! s.p[P_COMPRESS] ? juce::String ("OFF") : i == 2 && d == 0 ? juce::String ("READY") : i == 0 && d <= -60 ? juce::String ("-") : (d > 0 ? "+" : "") + juce::String (d) + " dB",
                    line, juce::Justification::centredRight);
        g.setColour (l.line);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (l.hi);
        if (i == 0)
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, (v[0] + 48.0f) / 48.0f)), 3.0f);
        else
        {
            const float w = juce::jlimit (-1.0f, 1.0f, v[i] / 15.0f) * bar.getWidth() * 0.5f, mid = bar.getCentreX();
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (mid, mid + w), bar.getY(), juce::jmax (mid, mid + w), bar.getBottom()));
            g.setColour (l.gray);
            g.fillRect (mid - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
        }
    }
}
void PleromaEditor::refresh()
{
    if (theme != proc.theme.load())
    {
        theme = proc.theme;
        look.set (theme);
        sendLookAndFeelChange();
        page.repaint();
    }
    const auto s = proc.scene();
    for (int id = 0; id < P_N; ++id)
        if (auto* k = knobs[(size_t) id].get())
        {
            const char* why = pl_idle (&s, (uint32_t) id);
            k->setIdle (why ? why : id == P_TEMPO && proc.hostRuns ? "the host sets the tempo" : "");
        }
    for (int i = 0; i < PL_ENGINES; ++i)
        engines[(size_t) i].setToggleState (s.p[P_ENGINES] >> i & 1, juce::dontSendNotification);
    if (shownName != proc.sceneName)
        name.setButtonText (shownName = proc.sceneName), name.setTitle ("Scene: " + shownName);
    waves.repaint();
}
void PleromaEditor::timerCallback()
{
    map.tick();
    page.repaint (meters);
    page.repaint (chords);
    if (++beats % 5 == 0)
        refresh();
}
void PleromaEditor::step (int by)
{
    proc.loadFactory ((proc.getCurrentProgram() + by + (int) PL_NSCENES) % (int) PL_NSCENES);
    refresh();
    map.say (proc.sceneName, "Scene " + juce::String (proc.getCurrentProgram() + 1));
}

static juce::File ownFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Pleroma Scenes");
}
void PleromaEditor::scenes()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&look);
    m.addSectionHeader ("Built in");
    for (int i = 0; i < (int) PL_NSCENES; ++i)
        m.addItem (i + 1, "F" + juce::String (i + 1).paddedLeft ('0', 2) + "  " + proc.getProgramName (i), true, proc.sceneName == proc.getProgramName (i));
    auto files = ownFolder().findChildFiles (juce::File::findFiles, false, "*.pleroma");
    files.sort();
    m.addColumnBreak();
    m.addSectionHeader ("Your own");
    for (int i = 0; i < files.size() && i < 500; ++i)
        m.addItem (100 + i, files[i].getFileNameWithoutExtension());
    if (files.isEmpty())
        m.addItem (99, "(none yet)", false);
    m.addSeparator();
    m.addItem (50, "Save this scene...");
    m.addItem (51, "Open a scene from elsewhere...");
    const auto open = [this] (const juce::File& f) {
        const auto x = juce::XmlDocument::parse (f);
        if (x != nullptr && proc.fromXml (*x))
            refresh(), map.say (proc.sceneName, "Scene");
        else
            map.say ("CAN'T READ IT", f.getFileName());
    };
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name), [this, files, open, safe = juce::Component::SafePointer<PleromaEditor> (this)] (int r) {
        if (safe == nullptr || r == 0)
            return;
        if (r <= (int) PL_NSCENES)
            proc.loadFactory (r - 1), refresh();
        else if (r >= 100)
            open (files[r - 100]);
        else if (r == 50)
        {
            ownFolder().createDirectory();
            chooser = std::make_unique<juce::FileChooser> ("Save this scene", ownFolder().getChildFile (proc.sceneName + ".pleroma"), "*.pleroma");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& c) {
                                      if (c.getResult() == juce::File())
                                          return;
                                      const auto f = c.getResult().withFileExtension ("pleroma");
                                      proc.sceneName = f.getFileNameWithoutExtension().toUpperCase().substring (0, 13);
                                      const bool ok = proc.toXml()->writeTo (f);
                                      map.say (ok ? proc.sceneName : "NOT SAVED", ok ? "Saved" : "The file couldn't be written");
                                      refresh();
                                  });
        }
        else if (r == 51)
        {
            chooser = std::make_unique<juce::FileChooser> ("Open a scene", ownFolder(), "*.pleroma");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [open] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) open (c.getResult()); });
        }
    });
}
void PleromaEditor::moreMenu()
{
    juce::PopupMenu m, colours, sizes, tune;
    for (auto* x : { &m, &colours, &sizes, &tune })
        x->setLookAndFeel (&look);
    for (int i = 0; i < Look::themes(); ++i)
        colours.addItem (100 + i, Look::themeName (i), true, i == theme);
    for (int s : { 60, 75, 100, 125, 150, 200 })
        sizes.addItem (1000 + s, juce::String (s) + "%", true, std::abs (getWidth() - W * s / 100) < 12);
    for (int c : { -50, -32, -25, -10, 0, 10, 25, 50 })
        tune.addItem (2000 + c, (c > 0 ? "+" : "") + juce::String (c) + " cents" + (c == -32 ? "  (A = 432 Hz)" : ""), true, c == proc.tune->get());
    m.addSubMenu ("Colours", colours);
    m.addSubMenu ("Window size", sizes);
    m.addSubMenu ("Fine tune", tune);
    m.addSeparator();
    m.addItem (1, "Guide");
    m.addItem (2, "Web page");
    m.addSeparator();
    m.addItem (3, "Pleroma " PLEROMA_VERSION_TEXT ", the FM-1's own engine", false);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (more), [this, safe = juce::Component::SafePointer<PleromaEditor> (this)] (int r) {
        if (safe == nullptr || r == 0) return;
        if (r == 1) juce::URL ("https://bestchickcorea.github.io/pleroma/manual/#plugin").launchInDefaultBrowser();
        else if (r == 2) juce::URL ("https://bestchickcorea.github.io/pleroma/").launchInDefaultBrowser();
        else if (r >= 1900) { proc.tune->beginChangeGesture(); *proc.tune = r - 2000; proc.tune->endChangeGesture(); }
        else if (r >= 1000) setSize (W * (r - 1000) / 100, H * (r - 1000) / 100);
        else if (r >= 100) proc.theme = r - 100, refresh();
    });
}
