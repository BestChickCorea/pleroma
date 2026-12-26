/* SPDX-License-Identifier: MPL-2.0 */
/* The plugin without a DAW: this is the host. With a folder named, pictures of the window are put there (it needs a display). */
#include "Processor.h"
#include "Editor.h"
#include <iostream>


static int checks = 0, bad = 0;
#define OK(c, ...) do { ++checks; if (! (c)) { ++bad; if (bad < 40) std::cout << "  FAIL: " << juce::String::formatted (__VA_ARGS__) << "\n"; } } while (0)

struct Host : juce::AudioPlayHead
{
    double bpm = 120, beat = 0, rate = 48000;
    bool runs = false, known = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        if (known) p.setBpm (bpm), p.setPpqPosition (beat);
        p.setIsPlaying (runs);
        return p;
    }
    void on (int n) { if (runs) beat += n * bpm / 60.0 / rate; }
};
struct Note { int at; juce::MidiMessage m; };
using Out = std::array<std::vector<float>, 2>;

static std::unique_ptr<PleromaProcessor> fresh() { return std::unique_ptr<PleromaProcessor> (static_cast<PleromaProcessor*> (createPluginFilter())); }
static Out render (PleromaProcessor& p, Host& h, int samples, int size, const std::vector<Note>& notes, std::function<void (int)> each = {})
{
    Out o;
    p.setPlayHead (&h);
    p.setRateAndBufferSizeDetails (h.rate, size);
    p.prepareToPlay (h.rate, size);
    for (int at = 0; at < samples;)
    {
        const int n = juce::jmin (size, samples - at);
        juce::AudioBuffer<float> b (2, n);
        juce::MidiBuffer m;
        for (auto& x : notes)
            if (x.at >= at && x.at < at + n)
                m.addEvent (x.m, x.at - at);
        if (each) each (at);
        p.processBlock (b, m);
        h.on (n);
        for (int c = 0; c < 2; ++c)
            o[(size_t) c].insert (o[(size_t) c].end(), b.getReadPointer (c), b.getReadPointer (c) + n);
        at += n;
    }
    return o;
}
static juce::uint32 played (PleromaProcessor& p) { juce::uint32 n = 0; for (auto& h : p.hits) n += h.load(); return n; }
static double strength (const std::vector<float>& x, int from, int n, double hz, double rate)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / n), a = 2 * juce::MathConstants<double>::pi * hz * i / rate;
        re += x[(size_t) (from + i)] * w * std::cos (a), im += x[(size_t) (from + i)] * w * std::sin (a);
    }
    return std::sqrt (re * re + im * im) / n;
}
static const auto on = [] (int n, float v = 0.8f) { return juce::MidiMessage::noteOn (1, n, v); };
static const auto off = [] (int n) { return juce::MidiMessage::noteOff (1, n); };

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    /* the same notes give the same sound at any buffer size, bit for bit */
    {
        Out first;
        for (int size : { 512, 16, 64, 441, 1000, 4096 })
            for (int scene : { 0 })
            {
                auto p = fresh();
                Host h;
                h.known = false;
                p->loadFactory (scene);
                const auto o = render (*p, h, 48000 * 3, size, { { 100, on (48) }, { 5000, on (55) }, { 5003, on (60) }, { 70000, off (48) }, { 90000, off (55) }, { 90000, off (60) } });
                if (first[0].empty()) first = o;
                OK (o == first, "a buffer of %d sounds different", size);
                float top = 0;
                for (float v : o[0]) top = juce::jmax (top, std::abs (v));
                OK (top > 0.05f && top < 1.0f, "loudness %.3f", top);
            }
    }
    /* in tune at every rate, and the FM-1's own pitch */
    for (double rate : { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        auto p = fresh();
        Host h;
        h.rate = rate;
        p->param (P_PICK) = PICK_SMOOTH, p->param (P_X) = 0, p->param (P_Y) = 0, p->param (P_ECHO) = 0, p->param (P_SPACE) = 0, p->param (P_SCALE) = 0;
        const auto o = render (*p, h, (int) rate * 3, 512, { { 0, on (69) } });
        double best = 0, at = 0;
        for (double c = -30; c <= 30; c += 0.5)
            if (const double s = strength (o[0], (int) rate, (int) rate, 440.0 * std::pow (2.0, c / 1200.0), rate); s > best)
                best = s, at = c;
        OK (best > 0.001 && std::abs (at) <= 1.0, "A4 at %.0f Hz is %.1f cents off (%.4f)", rate, at, best);
    }
    /* nothing folds back: above the FM-1's 22 kHz there is next to nothing at 96 kHz */
    {
        auto p = fresh();
        Host h;
        h.rate = 96000;
        p->param (P_X) = 255, p->param (P_Y) = 255, p->param (P_COMPRESS) = 0;
        const auto o = render (*p, h, 96000 * 2, 512, { { 0, on (96) } });
        double low = 0, high = 0;
        for (double f = 1000; f < 20000; f += 371) low += strength (o[0], 48000, 48000, f, 96000);
        for (double f = 25000; f < 46000; f += 371) high += strength (o[0], 48000, 48000, f, 96000);
        OK (low > 0 && high / low < 0.002, "images: %.5f of the sound", high / low);
    }
    /* the steps lie on the song's beats, less the latency it reports, at any tempo, buffer and place; also after a jump */
    for (double bpm : { 60.0, 97.3, 120.0, 174.0, 240.0 })
        for (int size : { 32, 64, 480 })
            for (double start : { 0.0, 16.0, 7.25, 1000.0 })
            {
                auto p = fresh();
                Host h;
                h.bpm = bpm, h.runs = true, h.beat = start;
                p->loadFactory (1);                      // GRID, sixteenths
                p->param (P_RHYTHM) = RHY_GRID, p->param (P_DIV) = 4, p->param (P_SWING) = 0, p->param (P_CLOCKS) = 0, p->param (P_TEMPO) = 77;
                juce::uint32 was = 0;
                std::vector<double> at;
                const int small = juce::jmin (size, 32);
                render (*p, h, 48000 * 6, small, { { 0, on (60) } }, [&] (int s) {
                    if (const auto n = played (*p); n != was) was = n, at.push_back (start + (double) (s - small - p->getLatencySamples()) * bpm / 60.0 / 48000.0);
                });
                double worst = 0;
                for (double b : at) worst = juce::jmax (worst, std::abs (b * 4 - std::round (b * 4)) / 4 * 60.0 / bpm);
                const int want = (int) (6.0 * bpm / 60.0 * 4);
                OK (std::abs ((int) at.size() - want) <= 2, "%.1f BPM from %.2f: %d steps, not %d", bpm, start, (int) at.size(), want);
                OK (worst < 0.0045, "%.1f BPM from %.2f: a step %.1f ms off its beat", bpm, start, worst * 1000);
                OK (at.empty() || std::abs (at[0] - start) * 60 / bpm < 0.005 || start == 7.25, "%.1f BPM: the first beat at %.2f is missed", bpm, start);
            }
    {   /* a loop of one bar, eight times round: 16 steps each time, the first among them */
        auto p = fresh();
        Host h;
        h.runs = true;
        p->loadFactory (1);
        p->param (P_RHYTHM) = RHY_GRID, p->param (P_DIV) = 4, p->param (P_SWING) = 30, p->param (P_CLOCKS) = 0;
        juce::uint32 was = 0;
        std::vector<int> per (9, 0);
        std::vector<bool> firsts (9, false);
        render (*p, h, 96000 * 8 + 9000, 100, { { 0, on (60) } }, [&] (int s) {
            if (h.beat >= 4.0 - 1e-9) h.beat -= 4.0;
            const double t = s - 100 - p->getLatencySamples();
            if (const auto n = played (*p); n != was)
            {
                was = n;
                const auto lap = (size_t) juce::jlimit (0, 8, (int) std::floor ((t + 1500) / 96000.0));
                ++per[lap];
                if (std::abs (t - 96000.0 * (double) lap) < 500) firsts[lap] = true;
            }
        });
        for (size_t k = 0; k < 8; ++k)
            OK (per[k] == 16 && firsts[k], "lap %d of the loop: %d steps, its first %s", (int) k + 1, per[k], firsts[k] ? "there" : "missed");
    }
    {   /* the host's tempo off: TEMPO's */
        auto p = fresh();
        Host h;
        h.runs = true;
        p->loadFactory (1);
        *p->sync = false;
        p->param (P_RHYTHM) = RHY_GRID, p->param (P_DIV) = 4, p->param (P_TEMPO) = 60;
        render (*p, h, 48000 * 5, 256, { { 0, on (60) } });
        OK (std::abs ((int) p->tempo.load() - 60) < 1, "TEMPO is not used");
    }
    /* all that is set comes back; what is not understood does no harm */
    {
        juce::Random r (7);
        for (int k = 0; k < 40; ++k)
        {
            auto a = fresh(), b = fresh();
            for (auto* p : a->getParameters()) p->setValueNotifyingHost (r.nextFloat());
            for (int i = 0; i < 4; ++i) a->setWaves (i, (juce::uint32) r.nextInt() | 1u);
            a->sceneName = "TEST " + juce::String (k);
            a->theme = k % Look::themes();
            juce::MemoryBlock m, n;
            a->getStateInformation (m);
            b->setStateInformation (m.getData(), (int) m.getSize());
            b->getStateInformation (n);
            OK (m == n, "state %d does not come back", k);
            const auto x = a->scene(), y = b->scene();
            OK (std::memcmp (&x, &y, sizeof x) == 0 && pl_scene_valid (&x), "scene %d", k);
            m.setSize ((size_t) r.nextInt ((int) m.getSize()));
            b->setStateInformation (m.getData(), (int) m.getSize());
        }
        auto p = fresh();
        p->loadFactory (6);
        juce::MemoryBlock m;
        p->getStateInformation (m);
        auto q = fresh();
        q->setStateInformation (m.getData(), (int) m.getSize());
        q->setCurrentProgram (6);                        // (as a host may, after a project is loaded)
        OK (q->sceneName == "13 MOONS" && q->getCurrentProgram() == 6, "the program after a project");
        const auto x = p->scene();
        scene_t f;
        pl_scene_factory (6, &f);
        OK (! std::memcmp (x.p, f.p, sizeof x.p) && ! std::memcmp (x.waves, f.waves, sizeof x.waves), "F07 is not F07");
    }
    /* every value of every parameter reads, and is read back */
    {
        auto p = fresh();
        for (int id = 0; id < P_N; ++id)
        {
            auto& q = static_cast<juce::RangedAudioParameter&> (p->param (id));
            OK (q.getName (99).isNotEmpty() && q.getParameterID() == PL_KEYS[id], "parameter %d", id);
            for (int v = PARAM[id].min; v <= PARAM[id].max; ++v)
            {
                const auto t = q.getText (q.convertTo0to1 ((float) v), 64);
                const int back = juce::roundToInt (q.convertFrom0to1 (q.getValueForText (t)));
                OK (t.isNotEmpty() && q.getText (q.convertTo0to1 ((float) back), 64) == t, "%s: %d reads %s, and that is %d", PL_KEYS[id], v, t.toRawUTF8(), back);
            }
        }
        juce::StringArray names;
        for (auto* q : p->getParameters()) names.add (q->getName (99));
        const int n = names.size();
        names.removeDuplicates (true);
        OK (names.size() == n, "two parameters have one name");
    }
    /* two at once are two; anything at all is no NaN and not too loud */
    {
        auto a = fresh(), b = fresh(), c = fresh();
        Host h, i, k;
        h.known = i.known = k.known = false;
        const std::vector<Note> one { { 0, on (50) } }, two { { 0, on (62) }, { 300, on (69) } };
        b->loadFactory (4), c->loadFactory (4);
        const auto alone = render (*c, k, 48000, 256, two);
        Out other;
        render (*a, h, 48000, 256, one, [&] (int s) { if (s == 24064) other = render (*b, i, 48000, 256, two); });
        OK (other == alone, "two instances share something");
        juce::Random r (3);
        auto p = fresh();
        std::vector<Note> notes;
        for (int t = 0; t < 48000 * 60; t += r.nextInt (2500))
        {
            const int w = r.nextInt (12), x = 24 + r.nextInt (90);
            notes.push_back ({ t, w < 5 ? on (x, r.nextFloat()) : w < 9 ? off (x) : w == 9 ? juce::MidiMessage::pitchWheel (1, r.nextInt (16384))
                                  : juce::MidiMessage::controllerEvent (1, r.nextInt (128), r.nextInt (128)) });
        }
        h.known = true;
        const auto o = render (*p, h, 48000 * 60, 333, notes, [&] (int) {
            if (r.nextInt (3) == 0) p->getParameters()[r.nextInt (p->getParameters().size())]->setValueNotifyingHost (r.nextFloat());
            if (r.nextInt (50) == 0) h.runs = ! h.runs, h.beat = r.nextFloat() * 500;
            if (r.nextInt (50) == 0) h.bpm = 20 + r.nextFloat() * 400;
            if (r.nextInt (400) == 0) p->silence = true;
        });
        float top = 0;
        bool sane = true;
        for (auto& ch : o) for (float v : ch) sane &= std::isfinite (v), top = juce::jmax (top, std::abs (v));
        OK (sane && top <= 1.05f && top > 0.1f, "anything at all: %s, up to %.3f", sane ? "numbers" : "not a number", top);
        notes.clear();
        for (int t = 0; t < 128; ++t) notes.push_back ({ 0, off (t) });
        notes.push_back ({ 0, juce::MidiMessage::controllerEvent (1, 121, 0) });
        *p->latch = false;
    }
    {   /* a key let go ends, the latch keeps it, bypass leaves nothing hanging */
        auto p = fresh();
        Host h;
        render (*p, h, 48000 * 3, 256, { { 0, on (60) }, { 48000, off (60) } });
        OK (p->notes == 0, "a note hangs");
        *p->latch = true;
        render (*p, h, 48000 * 3, 256, { { 0, on (60) }, { 48000, off (60) } });
        OK (p->notes == 1, "the latch lets go");
    }
    double load = 0;
    {
        auto p = fresh();
        Host h;
        p->loadFactory (15);
        const auto t = juce::Time::getMillisecondCounterHiRes();
        render (*p, h, 48000 * 20, 256, { { 0, on (48) }, { 0, on (51) }, { 0, on (55) }, { 0, on (58) } });
        load = (juce::Time::getMillisecondCounterHiRes() - t) / 20000 * 100;
        OK (load < 20, "%.1f %% of a core", load);
    }
    if (argc > 1)
    {
        const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        dir.createDirectory();
        const auto shot = [&] (int scene, int theme, const char* file, float scale, std::function<void (PleromaProcessor&)> more = {}) {
            auto p = fresh();
            Host h;
            p->loadFactory (scene);
            if (more) more (*p);
            p->theme = theme;
            std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditor());
            e->setSize ((int) (1120 * scale), (int) (760 * scale));
            render (*p, h, 48000 * 2 + 700, 256, { { 0, on (48) }, { 0, on (51) }, { 0, on (55) }, { 0, on (58) } });
            for (int i = 0; i < 5; ++i) static_cast<PleromaEditor*> (e.get())->tick();
            const auto im = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
            const auto f = dir.getChildFile (file);
            f.deleteFile();
            juce::FileOutputStream s (f);
            juce::PNGImageFormat().writeImageToStream (im, s);
        };
        shot (0, 0, "plugin.png", 2.0f, [] (PleromaProcessor& p) { p.param (P_PROG) = 3; });
        shot (15, 7, "plugin-paper.png", 1.0f);
        shot (12, 6, "plugin-high-dark.png", 1.0f, [] (PleromaProcessor& p) { p.param (P_PROG) = PROG_MINE; });
    }
    std::cout << "plugin: " << checks << " checks, " << bad << " failed; four notes of F16 take " << juce::String (load, 1) << " % of a core\n";
    return bad ? 1 : 0;
}
