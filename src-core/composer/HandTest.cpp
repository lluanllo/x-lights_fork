#include "composer/ShowHand.h"

#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

// The ear and the hand on sounds and shows made up here: no model, no file, no real song.
namespace composer {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr int RATE = 22050;

class Checks {
public:
    explicit Checks(const char* name) : _name(name) {}

    void That(bool ok, const std::string& what) {
        printf("  %s %s\n", ok ? "OK   " : "FAILED", what.c_str());
        ok ? ++_passed : ++_failed;
    }

    [[nodiscard]] int Done() const {
        printf("%s: %d checks passed, %d failed\n", _name, _passed, _failed);
        return _failed == 0 ? 0 : 1;
    }

private:
    const char* _name;
    int _passed = 0;
    int _failed = 0;
};

// The same noise every time.
class Noise {
public:
    float Next() {
        _x = _x * 1664525u + 1013904223u;
        return static_cast<float>(_x >> 8) / 8388608.0f - 1.0f;
    }

private:
    uint32_t _x = 1;
};

void AddBurst(std::vector<float>& to, double atMS, double hz, double lastsMS, double loud, Noise* noise) {
    const size_t from = static_cast<size_t>(atMS * RATE / 1000);
    const size_t n = static_cast<size_t>(lastsMS * RATE / 1000);
    for (size_t i = 0; i < n && from + i < to.size(); ++i) {
        const double fade = std::exp(-5.0 * static_cast<double>(i) / static_cast<double>(n));
        const double v = noise != nullptr ? noise->Next() : std::sin(2 * PI * hz * static_cast<double>(i) / RATE);
        to[from + i] += static_cast<float>(loud * fade * v);
    }
}

// A voice as its harmonics, placed between the two sides (0 the left, 1 the right).
void AddVoice(std::vector<float>& left, std::vector<float>& right, double fromMS, double toMS, double hz, double place, double loud) {
    const size_t to = std::min(left.size(), static_cast<size_t>(toMS * RATE / 1000));
    for (size_t i = static_cast<size_t>(fromMS * RATE / 1000); i < to; ++i) {
        double v = 0;
        for (int h = 1; h <= 8; ++h) {
            v += std::sin(2 * PI * hz * h * static_cast<double>(i) / RATE + h) / h;
        }
        left[i] += static_cast<float>(loud * v * (1 - place));
        right[i] += static_cast<float>(loud * v * place);
    }
}

int ChoirAt(const MusicEar& ear, int t) {
    for (const VoiceSpan& v : ear.voices) {
        if (t >= v.startMS && t < v.endMS) {
            return v.choir;
        }
    }
    return -1;
}

AlignedPhrase Line(const char* text, int from, int to) {
    AlignedPhrase p;
    p.id = text;
    p.text = text;
    p.startMS = from;
    p.endMS = to;
    return p;
}

// ---------------------------------------------------------------------------- a show and a song

EffectSpec Effect(const std::string& target, int a, int b, const char* effect, const char* palette, const char* setting = "0") {
    EffectSpec e;
    e.target = target;
    e.effect = effect;
    e.settings = { { "E_SLIDER_Test", setting } };
    e.palette = palette;
    e.startMS = a;
    e.endMS = b;
    return e;
}

constexpr const char* RED = "C_BUTTON_Palette1=#FF0000,C_CHECKBOX_Palette1=1";
constexpr const char* GREEN = "C_BUTTON_Palette1=#00FF00,C_CHECKBOX_Palette1=1";
constexpr const char* WHITE = "C_BUTTON_Palette1=#FFFFFF,C_CHECKBOX_Palette1=1";

SequenceSpec FinishedShow() {
    SequenceSpec s;
    s.durationMS = 64000;
    TimingTrackSpec beats, drums, parts;
    beats.name = "one";
    drums.name = "two";
    parts.name = "three";
    beats.layers.resize(1);
    drums.layers.resize(1);
    parts.layers.resize(1);
    for (int t = 0; t < s.durationMS; t += 500) {
        beats.layers[0].push_back({ std::to_string(t / 500 % 4 + 1), t, t + 500 });
    }
    for (int k = 0; k < 60; ++k) {
        const int t = k * 1000 + (k % 3) * 170 + 60;
        drums.layers[0].push_back({ "", t, t + 100 });
    }
    for (int t = 0; t < s.durationMS; t += 16000) {
        parts.layers[0].push_back({ "", t, t + 16000 });
    }
    s.timingTracks = { beats, drums, parts };
    for (int f = 0; f < 6; ++f) {
        for (int t = 0; t < s.durationMS; t += 500) { // two turns, over and over
            s.effects.push_back(Effect(fmt::format("Pulse {}", f), t, t + 500, "SingleStrand", t / 500 % 2 == 0 ? RED : GREEN, t / 500 % 2 == 0 ? "1" : "2"));
        }
        for (const TimingMark& m : drums.layers[0]) {
            s.effects.push_back(Effect(fmt::format("Drum {}", f), m.startMS, m.startMS + 250, "Shockwave", WHITE));
        }
        for (int t = 0; t < s.durationMS; t += 2000) {
            s.effects.push_back(Effect(fmt::format("Slow {}", f), t, t + 2000, "Fan", GREEN));
        }
        for (int t = 0; t < s.durationMS; t += 8000) {
            s.effects.push_back(Effect(fmt::format("Bed {}", f), t, t + 8000, "Color Wash", RED));
        }
    }
    return s;
}

ModelCapabilities Layout() {
    ModelCapabilities c;
    TargetInfo group;
    group.type = TargetType::Group;
    group.name = "All Pulses";
    for (const char* kind : { "Bed", "Drum", "Pulse", "Slow" }) {
        for (int f = 0; f < 6; ++f) {
            TargetInfo t;
            t.name = fmt::format("{} {}", kind, f);
            c.targets.push_back(t);
            if (kind[0] == 'P') {
                group.flatModels.push_back(t.name);
            }
        }
    }
    c.targets.push_back(group);
    for (size_t i = 0; i < c.targets.size(); ++i) {
        c.index[c.targets[i].name] = static_cast<int>(i);
    }
    return c;
}

struct Song {
    SongAnalysis analysis;
    CompositionPlan plan;
    MusicEar ear;
    std::vector<int> lines;
};

Song MakeSong(int beatMS, int perBar, bool drums, Pace pace) {
    Song s;
    const int duration = 96000;
    s.ear.models = "beats+stems";
    s.ear.durationMS = s.analysis.durationMS = s.analysis.musicEndMS = duration;
    for (int i = 0; 310 + i * beatMS < duration; ++i) {
        const int t = 310 + i * beatMS;
        s.ear.beats.push_back(t);
        if (i % perBar == 0) {
            s.ear.downbeats.push_back(t);
        }
        if (drums) {
            s.ear.drums.push_back({ t, 0.9, i % 2 == 0 ? DrumKind::Kick : DrumKind::Snare });
        }
    }
    CountBars(s.ear);
    s.ear.pace = pace;
    for (int k = 0; k < 4; ++k) {
        SongSection x;
        x.startMS = k * duration / 4;
        x.endMS = (k + 1) * duration / 4;
        s.analysis.sections.push_back(x);
        PlanSegment p;
        p.id = fmt::format("s{}.0", k);
        p.startMS = x.startMS;
        p.endMS = x.endMS;
        p.repeatGroup = k % 2;
        p.sectionKind = k % 2 == 0 ? "verse" : "chorus";
        s.plan.segments.push_back(p);
    }
    for (int t = 0; t < duration; t += 100) {
        EnergyPoint e;
        e.timeMS = t;
        e.intensity = (t / (duration / 4)) % 2 == 0 ? 0.3 : 0.9;
        s.analysis.energy.push_back(e);
    }
    ApplyEar(s.ear, s.analysis);
    return s;
}

HandShow Build(const Song& s, uint64_t seed = 7, const std::vector<PhraseReserve>& reserved = {}, const std::vector<PhraseReserve>& off = {}) {
    PhraseLibrary l;
    PhraseSource source;
    source.id = "a";
    AddShowToLibrary(l, source, FinishedShow(), SongAnalysis());
    HandOptions o;
    o.seed = seed;
    o.off = off;
    return BuildByHand(l, Layout(), s.plan, s.analysis, s.ear, s.lines, reserved, o);
}

std::string Flat(const HandShow& s) {
    std::string out;
    for (const EffectSpec& e : s.effects) {
        out += fmt::format("{}|{}|{}|{}|{}\n", e.target, e.effect, e.palette, e.startMS, e.endMS);
    }
    return out;
}

double PulseGap(const HandShow& s) {
    std::vector<int> gaps;
    for (const HandScene& h : s.scenes) {
        for (const HandPart& p : h.parts) {
            if (p.role == "pulse" && p.everyMS > 0) {
                gaps.push_back(p.everyMS);
            }
        }
    }
    std::sort(gaps.begin(), gaps.end());
    return gaps.empty() ? 0 : gaps[gaps.size() / 2];
}

} // namespace

int RunEarTest(const std::string&) {
    Checks c("composer-ear-test");
    {
        std::vector<float> x(44100 * 2);
        for (size_t i = 0; i < x.size(); ++i) {
            x[i] = static_cast<float>(std::sin(2 * PI * 440 * static_cast<double>(i) / 44100));
        }
        const std::vector<float> y = ResampleMono(x.data(), nullptr, static_cast<long>(x.size()), 44100, RATE);
        double worst = 0;
        for (size_t i = 500; i + 500 < y.size(); ++i) {
            worst = std::max(worst, std::abs(y[i] - std::sin(2 * PI * 440 * static_cast<double>(i) / RATE)));
        }
        c.That(y.size() == static_cast<size_t>(RATE) * 2 && worst < 0.01, fmt::format("half the rate, the same wave (off by {:.4f})", worst));
    }
    {
        std::vector<float> l(200, -5);
        l[49] = 1, l[50] = 3, l[51] = 2;
        l[120] = 2, l[121] = 2;
        const PeakPick p = PickBeatPeaks(l);
        c.That(p.frames.size() == 2 && p.frames[0] > 50 && p.frames[0] < 50.5 && std::abs(p.frames[1] - 120.5) < 1.1, fmt::format("a beat is the top of its peak, and two equal frames are one ({} found)", p.frames.size()));
    }
    {
        const Song s = MakeSong(560, 3, false, Pace::Calm);
        c.That(s.ear.beatsPerBar == 3 && s.ear.barAgreement > 0.99, "bars of three are bars of three");
        MusicEar messy; // fours, with a first beat heard in the middle of some bars and missed in others
        for (int i = 0; i < 160; ++i) {
            messy.beats.push_back(i * 500);
            if ((i % 4 == 0 && i % 28 != 0) || (i % 4 == 2 && i % 12 == 2)) {
                messy.downbeats.push_back(i * 500);
            }
        }
        CountBars(messy);
        const bool even = messy.downbeats.size() == 40 && std::all_of(messy.downbeats.begin(), messy.downbeats.end(), [](int t) { return t % 2000 == 0; });
        MusicEar two;
        for (int i = 0; i < 120; ++i) {
            two.beats.push_back(i * 600);
            if (i % 2 == 0) {
                two.downbeats.push_back(i * 600);
            }
        }
        CountBars(two);
        c.That(two.beatsPerBar == 4 && two.barAgreement > 0.9 && two.downbeats.size() == 30, fmt::format("music in two is heard in bars of four, without doubt ({:.0f}%)", two.barAgreement * 100));
        for (const size_t run : { size_t(40), size_t(41) }) {
            MusicEar jump; // counted twice as fast in the middle, and one beat missed later
            int t = 0;
            for (size_t i = 0; i < 160; ++i) {
                if (i != 130) {
                    jump.beats.push_back(t);
                }
                if (t % 2400 == 0) {
                    jump.downbeats.push_back(t);
                }
                t += i >= 40 && i < 40 + run ? 300 : 600;
            }
            KeepOneCount(jump);
            CountBars(jump);
            int odd = 0;
            for (size_t i = 1; i < jump.beats.size(); ++i) {
                odd += jump.beats[i] - jump.beats[i - 1] != 600 ? 1 : 0;
            }
            c.That(odd <= static_cast<int>(run % 2) && (run % 2 == 1 || (jump.beatsPerBar == 4 && jump.barAgreement > 0.9)), fmt::format("a part counted twice as fast keeps the count of the song ({} uneven gaps, {:.0f}% of the bars)", odd, jump.barAgreement * 100));
        }
        c.That(messy.beatsPerBar == 4 && even, fmt::format("a doubt here and there does not change the bar ({} bars of {})", messy.downbeats.size(), messy.beatsPerBar));
    }
    {
        std::vector<float> x(RATE * 12, 0);
        Noise noise;
        for (int k = 0; k < 20; ++k) {
            AddBurst(x, 300 + k * 550, 60, 160, 0.8, k % 2 == 0 ? nullptr : &noise);
        }
        std::vector<EarHit> hits;
        HearDrums(x, RATE, hits);
        int good = 0, kind = 0;
        for (int k = 0; k < 20; ++k) {
            for (const EarHit& h : hits) {
                if (std::abs(h.timeMS - (300 + k * 550)) <= 25) {
                    ++good;
                    kind += (h.drum == DrumKind::Kick) == (k % 2 == 0) ? 1 : 0;
                    break;
                }
            }
        }
        c.That(good == 20 && hits.size() <= 22, fmt::format("every drum is heard where it is ({} of 20, {} heard)", good, hits.size()));
        c.That(kind >= 18, fmt::format("a kick is not a snare ({} of 20)", kind));
    }
    {
        std::vector<float> left(RATE * 40, 0), right = left;
        AddVoice(left, right, 1000, 39000, 220, 0.5, 0.2);
        AddVoice(left, right, 10000, 18000, 277, 0.15, 0.08);
        for (const auto& [hz, place] : { std::pair(277.0, 0.0), std::pair(330.0, 1.0), std::pair(415.0, 0.05), std::pair(494.0, 0.95) }) {
            AddVoice(left, right, 25000, 33000, hz, place, 0.2);
        }
        MusicEar ear;
        HearVoices(left, right, RATE, ear);
        c.That(ChoirAt(ear, 5000) == 0 && ChoirAt(ear, 21000) == 0 && ChoirAt(ear, 37000) == 0, "a singer alone is alone");
        c.That(ChoirAt(ear, 14000) == 1 && ChoirAt(ear, 29000) == 3, fmt::format("one voice behind is one, a wide choir is three ({} and {})", ChoirAt(ear, 14000), ChoirAt(ear, 29000)));
        c.That(ChoirAt(ear, 500) == -1, "before the voice there is none");
        std::vector<float> l2(RATE * 30, 0), r2 = l2;
        AddVoice(l2, r2, 0, 30000, 220, 0.3, 0.2);
        HearVoices(l2, r2, RATE, ear);
        c.That(ear.choirSplit == 0 && ChoirAt(ear, 15000) == 0, "a voice that is off the centre all along is not a choir");
    }
    {
        MusicEar ear;
        ear.models = "beats+stems";
        ear.durationMS = 60000;
        ear.drumLevel = -25;
        FeelPace(ear);
        const bool calm = ear.pace == Pace::Calm;
        ear.drumLevel = -5;
        for (int k = 0; k < 150; ++k) {
            ear.drums.push_back({ k * 400, 0.8, DrumKind::Snare });
        }
        FeelPace(ear);
        c.That(calm && ear.pace == Pace::Lively, "no drums feel calm, two and a half a second feel lively");
        MusicEar back;
        std::string error;
        ear.beats = { 0, 500, 1000 };
        ear.voices = { { 10, 900, 2, -6.5 } };
        c.That(FromJson(ToJson(ear), back, error) && ToJson(back) == ToJson(ear), "what was heard, written and read back, is the same");
        c.That(!FromJson("{\"kind\":\"composer-ear\",\"schemaVersion\":\"x\"}", back, error) && !FromJson("[1]", back, error), "a file of another shape is refused");
    }
    {
        MusicEar ear;
        ear.models = "beats+stems";
        ear.voices = { { 0, 4000, 0, -20 }, { 4000, 8000, 1, -10 }, { 8000, 12000, 3, -3 }, { 12000, 12800, 3, -3 }, { 12800, 16000, 0, -20 } };
        LyricAlignment a;
        a.phrases = { Line("alone", 200, 3800), Line("with one", 4100, 7900), Line("with all", 8100, 11900), Line("an echo", 12000, 15800), Line("(an answer)", 200, 3800) };
        const std::vector<VoiceDef> cast = CastFromEar(ear, a, { "Tree" }, { "B1", "B2", "B3" });
        const auto n = [&](size_t i) { return a.phrases[i].voices.size(); };
        c.That(n(0) == 1 && n(1) == 2 && n(2) == 4 && n(3) == 1, fmt::format("as many voices as were heard over the line ({} {} {} {})", n(0), n(1), n(2), n(3)));
        c.That(cast.size() == 4 && cast[0].faces == std::vector<std::string>{ "Tree" } && cast[1].faces == std::vector<std::string>{ "B1" } && cast[3].faces == std::vector<std::string>{ "B3" }, "the lead has its face and every voice of the choir its own");
        c.That(n(4) == 1 && a.phrases[4].voices[0] == cast[1].id, "a line in brackets is the choir's, not the lead's");
    }
    {
        Song s = MakeSong(500, 4, false, Pace::Medium);
        const auto beats = std::count_if(s.analysis.events.begin(), s.analysis.events.end(), [](const MusicalEvent& e) { return e.type == MusicalEventType::Beat; });
        c.That(beats == static_cast<long>(s.ear.beats.size()) && std::abs(s.analysis.globalBpm - 120) < 0.1 && s.analysis.beatsPerBar == 4, "the pulse heard takes the place of the analyzer's");
        bool onBar = true;
        for (size_t i = 1; i < s.analysis.sections.size(); ++i) {
            onBar = onBar && std::binary_search(s.ear.downbeats.begin(), s.ear.downbeats.end(), s.analysis.sections[i].startMS) && s.analysis.sections[i].startMS == s.analysis.sections[i - 1].endMS;
        }
        c.That(onBar, "every section begins on a bar");
        Song fixed = MakeSong(500, 4, false, Pace::Medium);
        for (MusicalEvent& e : fixed.analysis.events) {
            if (e.type == MusicalEventType::Beat && e.timeMS == 10310) {
                e.timeMS = 10380;
                e.provenance = Provenance::Locked;
            }
        }
        ApplyEar(fixed.ear, fixed.analysis);
        const auto beside = std::count_if(fixed.analysis.events.begin(), fixed.analysis.events.end(), [](const MusicalEvent& e) { return e.type == MusicalEventType::Beat && std::abs(e.timeMS - 10345) < 100; });
        c.That(beside == 1, "a beat a person moved stays, with no other beside it");
        std::string error;
        MusicEar none;
        c.That(HearSong("x.mp3", "h", "", "", none, error) == EarStatus::NoModel && !none.HasBeats(), "with no models nothing is heard, and nothing fails");
    }
    return c.Done();
}

int RunHandTest(const std::string&) {
    Checks c("composer-hand-test");
    const Song lively = MakeSong(500, 4, true, Pace::Lively);
    const Song calm = MakeSong(560, 3, false, Pace::Calm);
    const HandShow a = Build(lively), b = Build(calm);
    if (a.scenes.empty() || b.scenes.empty()) {
        c.That(false, "a show is built");
        return c.Done();
    }
    const auto starts = [](const HandShow& s, const Song& song) {
        std::set<int> marks;
        for (size_t i = 0; i < song.ear.beats.size(); ++i) {
            marks.insert(song.ear.beats[i]);
            marks.insert(i + 1 < song.ear.beats.size() ? (song.ear.beats[i] + song.ear.beats[i + 1]) / 2 : song.ear.beats[i]);
        }
        size_t on = 0;
        for (const EffectSpec& e : s.effects) {
            const int t = e.startMS == 0 ? 0 : e.startMS + HandLeadMS(e.effect);
            const auto it = marks.lower_bound(t - 25);
            on += (it != marks.end() && *it <= t + 25) || e.startMS == 0 ? 1 : 0;
        }
        return s.effects.empty() ? 0.0 : static_cast<double>(on) / static_cast<double>(s.effects.size());
    };
    c.That(!a.effects.empty() && !b.effects.empty() && starts(a, lively) > 0.995 && starts(b, calm) > 0.995, fmt::format("nothing starts where the music has nothing ({:.3f}, {:.3f})", starts(a, lively), starts(b, calm)));
    const bool early = std::any_of(a.effects.begin(), a.effects.end(), [&](const EffectSpec& e) {
        return e.effect == "Shockwave" && std::any_of(lively.ear.beats.begin(), lively.ear.beats.end(), [&](int t) { return t - e.startMS > 25 && t - e.startMS <= 75; });
    });
    c.That(early, "a wave opens a little before the drum, so that its light falls on it");
    const double fast = PulseGap(a), slow = PulseGap(b);
    c.That(fast >= 330 && fast <= 1000 && slow >= 1000, fmt::format("a lively song moves every {:.0f} ms and a calm one every {:.0f}", fast, slow));
    c.That(a.effects.size() > 2 * b.effects.size(), fmt::format("and much more happens in it ({} effects, {})", a.effects.size(), b.effects.size()));
    bool onBar = b.scenes.size() >= 4;
    for (size_t i = 1; i < b.scenes.size(); ++i) {
        onBar = onBar && std::binary_search(calm.ear.downbeats.begin(), calm.ear.downbeats.end(), b.scenes[i].startMS);
    }
    c.That(onBar, fmt::format("a waltz changes on its bars of three ({} scenes)", b.scenes.size()));
    bool drums = false, both = true;
    std::map<std::string, std::set<std::string>> bySection;
    for (const HandScene& h : a.scenes) {
        std::set<std::string> targets;
        for (const HandPart& p : h.parts) {
            drums = drums || (p.role == "hits" && p.target.rfind("Drum", 0) == 0);
            both = both && targets.insert(p.target).second;
        }
    }
    c.That(drums, "the figures that answered to drums answer to these");
    c.That(both, "no figure does two things at once");
    size_t weak = 0, strong = 0;
    for (const HandScene& h : a.scenes) {
        const size_t n = static_cast<size_t>(std::count_if(h.parts.begin(), h.parts.end(), [](const HandPart& p) { return p.role != "bed"; }));
        (h.section.rfind("verse", 0) == 0 ? weak : strong) += n;
    }
    c.That(strong > weak, fmt::format("more moves in the chorus than in the verse ({} and {})", strong, weak));
    {
        const auto cast = [](const HandScene& h) {
            std::set<std::string> t;
            for (const HandPart& p : h.parts) {
                t.insert(p.target + p.effect);
            }
            return t;
        };
        const HandScene* first = nullptr;
        const HandScene* again = nullptr;
        for (const HandScene& h : a.scenes) {
            if (h.segmentId == "s1.0") {
                first = &h;
            } else if (h.segmentId == "s3.0" && again == nullptr) {
                again = &h;
            }
        }
        size_t same = 0;
        if (first != nullptr && again != nullptr) {
            const std::set<std::string> x = cast(*first), y = cast(*again);
            same = static_cast<size_t>(std::count_if(x.begin(), x.end(), [&](const std::string& t) { return y.contains(t); }));
            c.That(same * 10 >= x.size() * 7, fmt::format("the chorus that comes back is the same chorus ({} of {})", same, x.size()));
            c.That(first->colours == again->colours, "in the same colours");
        } else {
            c.That(false, "the chorus comes back");
        }
    }
    c.That(Flat(Build(lively)) == Flat(a) && Flat(Build(lively, 8)) != Flat(a), "the same seed gives the same show, another seed another one");
    {
        std::vector<PhraseReserve> sings;
        for (const HandPart& p : a.scenes.front().parts) {
            sings = { { p.target, 0, 96000 } };
        }
        const HandShow s = Build(lively, 7, sings);
        c.That(std::none_of(s.effects.begin(), s.effects.end(), [&](const EffectSpec& e) { return e.target == sings.front().target; }), "a face that sings is not lit as a figure");
        const HandShow x = Build(lively, 7, {}, { { "Pulse 2", 0, 96000 } });
        c.That(!x.effects.empty() && std::none_of(x.effects.begin(), x.effects.end(), [](const EffectSpec& e) { return e.target == "Pulse 2" || e.target == "All Pulses"; }), "what a person leaves out stays dark, in its groups too");
        Song rest = lively;
        MusicalEvent quiet;
        quiet.type = MusicalEventType::Silence;
        quiet.timeMS = 40000;
        quiet.durationMS = 3000;
        rest.analysis.events.push_back(quiet);
        const HandShow q = Build(rest);
        c.That(!q.effects.empty() && std::none_of(q.effects.begin(), q.effects.end(), [](const EffectSpec& e) { return e.startMS < 42950 && e.endMS > 40050; }), "the house rests when the music does");
    }
    {
        bool legal = true;
        std::map<std::string, std::vector<std::pair<int, int>>> rows;
        for (const EffectSpec& e : a.effects) {
            legal = legal && e.endMS > e.startMS && e.startMS % 25 == 0 && e.endMS % 25 == 0;
            rows[fmt::format("{}/{}/{}", e.target, e.subModel, e.layer)].push_back({ e.startMS, e.endMS });
        }
        for (auto& [row, spans] : rows) {
            std::sort(spans.begin(), spans.end());
            for (size_t i = 1; i < spans.size(); ++i) {
                legal = legal && spans[i].first >= spans[i - 1].second;
            }
        }
        c.That(legal, "on the frames, and never one over another on a row");
    }
    return c.Done();
}

} // namespace composer
