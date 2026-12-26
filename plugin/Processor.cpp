/* SPDX-License-Identifier: MPL-2.0 */
#include "Processor.h"
#include "Editor.h"

const char* const PL_KEYS[P_N] = {
#include "dsp/pl_keys.h"
};

/* names for a DAW's lists. PARAM's own are the screen's: short, and some twice */
static juce::String titleOf (int id)
{
    switch (id)
    {
        case P_X: return "Map: dark to bright";
        case P_Y: return "Map: calm to noisy";
        case P_PRESS: return "Pressure widens";
        case P_CHANGE: return "Loop change";
        case P_DIV: return "Step length";
        case P_TEMPO: return "Tempo (own)";
        case P_LEVEL: return "Level";
        case P_MINE: return "Your chords: length";
        default: break;
    }
    if (id >= P_MINE1)
        return "Your chords: " + juce::String (id - P_MINE1 + 1);
    const auto s = juce::String (PARAM[id].name).toLowerCase();
    return s.substring (0, 1).toUpperCase() + s.substring (1);
}
static juce::String textOf (int id, int v)
{
    char t[24] = {};
    scene_t s {};
    for (int i = 0; i < P_N; ++i)
        s.p[i] = PARAM[i].def;
    s.p[id] = (uint8_t) v;
    if (id == P_ENGINES)
    {
        static const char* const N[PL_ENGINES] = { "FM", "Wave", "Pluck", "Noise", "Voice" };
        juce::StringArray on;
        for (int i = 0; i < PL_ENGINES; ++i)
            if (v >> i & 1)
                on.add (N[i]);
        return on.isEmpty() ? "None" : on.joinIntoString (" ");
    }
    pl_param_text (&s, (uint32_t) id, t);
    return juce::String (t).trim();
}
static int valueOf (int id, const juce::String& text)
{
    const auto want = text.trim();
    const int lo = PARAM[id].min, hi = PARAM[id].max;
    for (int v = lo; v <= hi; ++v)
        if (textOf (id, v).equalsIgnoreCase (want))
            return v;
    if (! want.containsAnyOf ("0123456789"))
        return PARAM[id].def;
    const double x = want.getDoubleValue();              // "300" for "300 MS": the nearest reading, or the number itself
    int best = juce::jlimit (lo, hi, juce::roundToInt (x));
    double least = 1e9;
    for (int v = lo; v <= hi; ++v)
    {
        const auto t = textOf (id, v);
        if (! t.containsAnyOf ("0123456789") || t.containsChar ('/'))
            continue;
        const bool seconds = t.endsWith (" S"), wantSeconds = want.toUpperCase().endsWith ("S") && ! want.toUpperCase().endsWith ("MS");
        const double d = std::abs (t.getDoubleValue() * (seconds ? 1000 : 1) - x * (wantSeconds ? 1000 : 1));
        if (d < least)
            least = d, best = v;
    }
    return best;
}

PleromaProcessor::PleromaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    scene_t first;
    pl_scene_factory (0, &first);
    for (int id = 0; id < P_N; ++id)
    {
        auto attributes = juce::AudioParameterIntAttributes()
                              .withStringFromValueFunction ([id] (int v, int) { return textOf (id, v); })
                              .withValueFromStringFunction ([id] (const juce::String& t) { return valueOf (id, t); });
        addParameter (params[(size_t) id] = new juce::AudioParameterInt (juce::ParameterID { PL_KEYS[id], 1 }, titleOf (id),
                                                                         PARAM[id].min, PARAM[id].max, first.p[id], attributes));
    }
    addParameter (latch = new juce::AudioParameterBool (juce::ParameterID { "latch", 1 }, "Latch", false));
    addParameter (sync = new juce::AudioParameterBool (juce::ParameterID { "sync", 1 }, "Follow the host's tempo", true));
    addParameter (tune = new juce::AudioParameterInt (juce::ParameterID { "tune", 1 }, "Fine tune", -50, 50, 0,
                                                      juce::AudioParameterIntAttributes().withLabel ("cents")));
    for (int w = 0; w < (int) lit.size(); ++w)
    {
        juce::uint32 v = 0;
        for (int i = 0; i < 32; ++i)
            v |= (juce::uint32) (first.waves[(w * 32 + i) >> 3] >> (i & 7) & 1) << i;
        lit[(size_t) w] = v;
    }
    sceneName = first.name;
    events.reserve (4096);
    pl_init (eng.get(), mem.get());
}

/* ------------------------------------------------------------------ sound --- */
bool PleromaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.inputBuses.isEmpty();
}
void PleromaProcessor::prepareToPlay (double r, int)
{
    rate = r;
    down.prepare (PL_SR, r);
    for (auto& c : ring)
        c.assign (ringSize * 2, 0.0f);
    std::memset (mem.get(), 0, sizeof (pl_mem_t));
    pl_init (eng.get(), mem.get());
    seen = eng->hits;
    made = 0;
    hostNow = 0;
    events.clear();
    taken = 0;
    songKnown = false;
    wavesMoved = true;
    takeParameters();
    setLatencySamples (juce::roundToInt ((shift + (int) PL_STEP) * r / PL_SR));      // (PL_STEP: the limiter's look ahead)
}
void PleromaProcessor::takeParameters()
{
    auto& s = eng->s;
    for (int i = 0; i < P_N; ++i)
        s.p[i] = (uint8_t) params[(size_t) i]->get();
    s.p[P_HITS] = juce::jmin (s.p[P_HITS], s.p[P_STEPS]);
    if (wavesMoved.exchange (false))
    {
        for (int i = 0; i < (int) PL_WAVES / 8; ++i)
            s.waves[i] = (uint8_t) (lit[(size_t) i / 4].load() >> (i % 4 * 8) & 255);
        pl_waves_changed (eng.get());
    }
    eng->latch = latch->get();
    eng->tune = (float) tune->get() * 0.01f;
    if (newLoop.exchange (false))
        eng->deal_loop = 1;
    if (silence.exchange (false))
        eng->panic = 1;
}
void PleromaProcessor::apply (const Event& ev)
{
    auto* e = eng.get();
    const int st = ev.b[0] & 0xF0, a = ev.b[1], b = ev.b[2];
    if (st == 0x90 && b) pl_note_hit (e, (uint32_t) a, (uint32_t) b);
    else if (st == 0x90 || st == 0x80) pl_note_off (e, (uint32_t) a);
    else if (st == 0xE0) pl_bend (e, (float) ((b << 7 | a) - 8192) * (2.0f / 8192.0f));
    else if (st == 0xD0) pl_wheel (e, (float) a / 127.0f);
    else if (st == 0xA0) pl_wheel (e, (float) b / 127.0f);
    else if (st == 0xB0)
        switch (a)
        {
            case 1: pl_wheel (e, (float) b / 127.0f); break;
            case 64: pl_pedal (e, b >= 64); break;
            case 120: pl_all_cut (e); break;
            case 121: pl_pedal (e, 0), pl_wheel (e, 0.0f), pl_bend (e, 0.0f); break;
            case 123: pl_all_off (e); break;
            default: break;
        }
}
void PleromaProcessor::engineBlock()
{
    auto* e = eng.get();
    /* the host's time this block stands for: the notes until then are in it, the song is there */
    const double there = (double) (made - shift) * rate / PL_SR;
    takeParameters();
    while (taken < events.size() && (double) events[taken].at <= there)
        apply (events[taken++]);
    const bool follow = songKnown && sync->get();
    pl_host (e, follow ? (float) songBpm : 0.0f, follow && songRuns);
    if (follow && songRuns)
        pl_host_at (e, songBeat + (there - (double) hostNow) * songBpm / (60.0 * rate));
    pl_block (e);
    const int at = (int) (made % ringSize);
    for (int i = 0; i < (int) PL_BLOCK; ++i)
    {
        ring[0][(size_t) (at + i)] = ring[0][(size_t) (at + i + ringSize)] = e->l[i];
        ring[1][(size_t) (at + i)] = ring[1][(size_t) (at + i + ringSize)] = e->r[i];
    }
    made += PL_BLOCK;

    for (juce::uint32 n = juce::jmin ((juce::uint32) PL_HITS, (juce::uint32) (e->hits - seen)); n > 0; --n)
        ++hits[e->hit[(e->hits - n) % PL_HITS]];
    seen = e->hits;
    cx = e->cx, cy = e->cy, reach = pl_reach (e);
    peak = e->peak, squeeze = e->squeeze, held = e->held_back, tempo = e->bpm;
    notes = (int) pl_alive (e);
    chordAt = e->prog && pl_gated (e) ? (int) e->pg_i : -1;
    home = e->home, minor = e->minor;
    hostRuns = follow;
}
void PleromaProcessor::processBlock (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals fast;
    const int n = out.getNumSamples();
    if (out.getNumChannels() < 2 || ring[0].empty())
    {
        out.clear();
        return;
    }
    songKnown = songRuns = false;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
            if (const auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 1.0)
            {
                songKnown = true;
                songBpm = *bpm;
                if (const auto ppq = pos->getPpqPosition(); ppq.hasValue() && pos->getIsPlaying())
                    songRuns = true, songBeat = *ppq;
            }
    events.erase (events.begin(), events.begin() + (std::ptrdiff_t) taken);
    taken = 0;
    for (const auto m : midi)
        if (m.numBytes >= 2 && m.numBytes <= 3 && events.size() < events.capacity())
            events.push_back ({ hostNow + m.samplePosition, { m.data[0], m.data[1], m.numBytes > 2 ? m.data[2] : (juce::uint8) 0 } });

    auto *l = out.getWritePointer (0), *r = out.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const double at = (double) (hostNow + i) * down.step;
        const auto whole = (juce::int64) at;
        while (made <= whole + lookahead)
            engineBlock();
        /* (before the first frame there is silence: the ring is zeros there) */
        const int from = (int) ((whole - Resampler::half + 1 + ringSize) % ringSize);
        l[i] = down.read (ring[0].data() + from, at - (double) whole);
        r[i] = down.read (ring[1].data() + from, at - (double) whole);
    }
    hostNow += n;
}
void PleromaProcessor::processBlockBypassed (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi)
{
    processBlock (out, midi);                            // (the notes are followed, so none hangs when it is on again)
    out.clear();
}

/* ------------------------------------------------------------- the scenes --- */
scene_t PleromaProcessor::scene() const
{
    scene_t s {};
    for (int i = 0; i < P_N; ++i)
        s.p[i] = (uint8_t) params[(size_t) i]->get();
    s.p[P_HITS] = juce::jmin (s.p[P_HITS], s.p[P_STEPS]);
    for (int i = 0; i < (int) PL_WAVES / 8; ++i)
        s.waves[i] = (uint8_t) (lit[(size_t) i / 4].load() >> (i % 4 * 8) & 255);
    sceneName.toUpperCase().copyToUTF8 (s.name, PL_NAME);
    pl_scene_seal (&s);
    return s;
}
void PleromaProcessor::loadScene (const scene_t& s, const juce::String& name)
{
    for (int i = 0; i < P_N; ++i)
        if (params[(size_t) i]->get() != s.p[i])
        {
            params[(size_t) i]->beginChangeGesture();
            *params[(size_t) i] = s.p[i];
            params[(size_t) i]->endChangeGesture();
        }
    for (int w = 0; w < (int) lit.size(); ++w)
    {
        juce::uint32 v = 0;
        for (int i = 0; i < 4; ++i)
            v |= (juce::uint32) s.waves[w * 4 + i] << (8 * i);
        lit[(size_t) w] = v;
    }
    wavesMoved = true;
    sceneName = name;
}
void PleromaProcessor::loadFactory (int i)
{
    scene_t s;
    program = juce::jlimit (0, (int) PL_NSCENES - 1, i);
    pl_scene_factory ((uint32_t) program, &s);
    loadScene (s, s.name);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}
void PleromaProcessor::setCurrentProgram (int i)
{
    if (i != program)                                    // (some hosts say it again after a project is loaded: that must not undo it)
        loadFactory (i);
}
const juce::String PleromaProcessor::getProgramName (int i)
{
    scene_t s;
    pl_scene_factory ((uint32_t) juce::jlimit (0, (int) PL_NSCENES - 1, i), &s);
    return s.name;
}
std::unique_ptr<juce::XmlElement> PleromaProcessor::toXml() const
{
    auto x = std::make_unique<juce::XmlElement> ("pleroma");
    x->setAttribute ("version", 1);
    x->setAttribute ("name", sceneName);
    x->setAttribute ("program", program);
    x->setAttribute ("theme", theme.load());
    juce::String w;
    for (auto& v : lit)
        w << juce::String::toHexString ((juce::int64) v.load()).paddedLeft ('0', 8);
    x->setAttribute ("waves", w);
    for (auto* p : getParameters())
    {
        auto* v = x->createNewChildElement ("p");
        v->setAttribute ("id", static_cast<juce::AudioProcessorParameterWithID*> (p)->paramID);
        v->setAttribute ("v", p == latch ? (int) latch->get() : p == sync ? (int) sync->get() : static_cast<juce::AudioParameterInt*> (p)->get());
    }
    return x;
}
bool PleromaProcessor::fromXml (const juce::XmlElement& x)
{
    if (! x.hasTagName ("pleroma"))
        return false;
    /* what an older one had no word for is as it was then: off (the engine's own rule for a scene, pl_scene_fill) */
    std::map<juce::String, int> v;
    for (auto* p : x.getChildWithTagNameIterator ("p"))
        v[p->getStringAttribute ("id")] = p->getIntAttribute ("v");
    for (auto* p : getParameters())
    {
        const auto id = static_cast<juce::AudioProcessorParameterWithID*> (p)->paramID;
        const auto it = v.find (id);
        if (p == latch || p == sync)
        {
            if (it != v.end())
                *static_cast<juce::AudioParameterBool*> (p) = it->second != 0;
            continue;
        }
        auto* i = static_cast<juce::AudioParameterInt*> (p);
        const auto range = i->getRange();
        if (it != v.end())
            *i = juce::jlimit (range.getStart(), range.getEnd(), it->second);
    }
    const auto w = x.getStringAttribute ("waves");
    if (w.length() == 32)
    {
        juce::uint32 any = 0;
        for (int i = 0; i < 4; ++i)
            any |= (juce::uint32) w.substring (i * 8, i * 8 + 8).getHexValue64();
        for (int i = 0; i < 4 && any; ++i)
            lit[(size_t) i] = (juce::uint32) w.substring (i * 8, i * 8 + 8).getHexValue64();
        wavesMoved = true;
    }
    sceneName = x.getStringAttribute ("name", "MY SCENE").substring (0, 13);
    return true;
}
void PleromaProcessor::getStateInformation (juce::MemoryBlock& m) { copyXmlToBinary (*toXml(), m); }
void PleromaProcessor::setStateInformation (const void* data, int size)
{
    if (const auto x = getXmlFromBinary (data, size))
        if (fromXml (*x))
        {
            program = juce::jlimit (0, (int) PL_NSCENES - 1, x->getIntAttribute ("program"));
            theme = juce::jlimit (0, 63, x->getIntAttribute ("theme"));
        }
}

juce::AudioProcessorEditor* PleromaProcessor::createEditor() { return new PleromaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PleromaProcessor(); }
