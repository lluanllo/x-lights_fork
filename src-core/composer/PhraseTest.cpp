#include "composer/ShowPhrases.h"

#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace composer {

namespace {

// A song of `beats` beats: quiet for the first half and loud for the second.
SongAnalysis Song(int beats, double gap, int offset = 0) {
    SongAnalysis a;
    a.durationMS = static_cast<int>(beats * gap);
    for (int b = 0; b < beats; ++b) {
        MusicalEvent e;
        e.type = MusicalEventType::Beat;
        e.timeMS = offset + static_cast<int>(b * gap);
        a.events.push_back(e);
    }
    for (int t = 0; t < a.durationMS; t += 100) {
        EnergyPoint p;
        p.timeMS = t;
        p.intensity = (t < a.durationMS / 2 ? 0.2 : 0.8) + 0.0001 * t / 100;
        p.rms = p.intensity * 0.3;
        a.energy.push_back(p);
    }
    return a;
}

EffectSpec On(const std::string& target, int start, int end, int layer = 0, const std::string& effect = "On") {
    EffectSpec e;
    e.target = target;
    e.effect = effect;
    e.layer = layer;
    e.startMS = start;
    e.endMS = end;
    e.palette = "C_BUTTON_Palette1=#FF0000,C_CHECKBOX_Palette1=1";
    e.settings = { { "T_TEXTCTRL_Fadeout", "0.50" } };
    return e;
}

// 64 beats of 500 ms: every eight beats the whole house changes. The second half is busier.
SequenceSpec Show(int late = 0) {
    SequenceSpec s;
    s.durationMS = 32000;
    for (int part = 0; part < 8; ++part) {
        const int a = part * 4000 + (part > 0 ? late : 0), b = part < 7 ? (part + 1) * 4000 + late : 32000;
        for (int f = 0; f < 9; ++f) {
            s.effects.push_back(On(fmt::format("Group {}", f), a, b));
        }
        for (int beat = 0; part >= 4 && beat < 8; ++beat) {
            s.effects.push_back(On("Star", a + beat * 500, std::min(b, a + beat * 500 + 250), 1, "Shockwave"));
        }
    }
    std::stable_sort(s.effects.begin(), s.effects.end(), [](const EffectSpec& x, const EffectSpec& y) { return x.target < y.target; });
    s.effects.push_back(On("Face", 0, 32000, 0, "Faces"));
    return s;
}

CompositionPlan Plan(int durationMS, int parts) {
    CompositionPlan p;
    for (int i = 0; i < parts; ++i) {
        PlanSegment s;
        s.id = fmt::format("s{}", i);
        s.startMS = durationMS * i / parts;
        s.endMS = durationMS * (i + 1) / parts;
        s.priority = 1;
        p.segments.push_back(s);
    }
    return p;
}

class Suite {
public:
    int Run() {
        TestReading();
        TestBeats();
        TestPlaying();
        TestReserve();
        TestScreens();
        TestRowsOfTwoShows();
        TestChoices();
        printf("composer-phrases-test: %d checks passed, %d failed\n", _passed, _failed);
        return _failed == 0 ? 0 : 1;
    }

private:
    void Check(bool ok, const std::string& what) {
        printf("  %s %s\n", ok ? "OK   " : "FAILED", what.c_str());
        ok ? ++_passed : ++_failed;
    }

    static PhraseLibrary Library(const SequenceSpec& show, const SongAnalysis& song, const char* id = "a", const char* mood = "") {
        PhraseLibrary l;
        PhraseSource s;
        s.id = id;
        s.mood = mood;
        AddShowToLibrary(l, s, show, song);
        return l;
    }

    void TestReading() {
        const PhraseLibrary l = Library(Show(), Song(64, 500));
        bool onChange = !l.phrases.empty();
        for (const ShowPhrase& p : l.phrases) {
            onChange = onChange && p.startMS % 4000 == 0;
        }
        Check(onChange, fmt::format("a show is cut only where the whole house changes ({} phrases)", l.phrases.size()));
        Check(std::find(l.effects.begin(), l.effects.end(), "Faces") == l.effects.end(), "a singing face belongs to its song and is left out");
        Check(!l.phrases.empty() && l.phrases.front().energy < 0.5 && l.phrases.back().energy > 0.5, "each phrase knows how strong its music was");
        std::string error;
        PhraseLibrary back;
        Check(FromJson(ToJson(l), back, error) && ToJson(back) == ToJson(l), "a library written and read back is the same");
        std::string broken = ToJson(l);
        broken.replace(broken.find("\"effects\":[\""), 12, "\"effects\":[],\"x\":[\"");
        Check(!FromJson(broken, back, error) && !error.empty(), "a library that names what it does not hold is refused: " + error);
        Check(!FromJson("{\"kind\":1}", back, error) && !FromJson("{\"kind\":\"composer-phrases\",\"schemaVersion\":\"x\"}", back, error), "a file of the wrong shape is refused, never thrown at the caller");
        SequenceSpec tracked = Show();
        tracked.effects.front().settings.push_back({ "E_CHOICE_VUMeter_TimingTrack", "Drums" });
        const PhraseLibrary t = Library(tracked, Song(64, 500));
        const bool role = std::any_of(t.settings.begin(), t.settings.end(), [](const EffectSettings& s) { return std::any_of(s.begin(), s.end(), [](const auto& kv) { return kv.second == PHRASE_TRACK_ONSETS; }); });
        Check(role, "a timing track of its show is kept as what it stands for");
    }

    void TestBeats() {
        const PhraseLibrary l = Library(Show(120), Song(64, 500));
        Check(l.sources.size() == 1 && std::abs(l.sources[0].beatShiftMS - 120) <= 25, fmt::format("a show made 120 ms off the beats heard is read as such ({} ms)", l.sources.empty() ? 0 : l.sources[0].beatShiftMS));
        const SongAnalysis song = Song(80, 460);
        const PhraseShow show = ComposeFromPhrases(l, Plan(song.durationMS, 5), song, {}, {});
        int off = 0, hits = 0;
        for (const EffectSpec& e : show.effects) {
            if (e.effect == "Shockwave") {
                ++hits;
                const double beat = std::fmod(e.startMS + 230.0, 460.0) - 230.0;
                off += std::abs(beat) > 40 ? 1 : 0;
            }
        }
        Check(hits > 0 && off == 0, fmt::format("played on another song its hits fall on that song's beats ({} of {} off)", off, hits));
    }

    void TestPlaying() {
        const PhraseLibrary l = Library(Show(), Song(64, 500));
        const SongAnalysis song = Song(128, 400);
        const PhraseShow a = ComposeFromPhrases(l, Plan(song.durationMS, 6), song, {}, {});
        const PhraseShow b = ComposeFromPhrases(l, Plan(song.durationMS, 6), song, {}, {});
        bool same = a.effects.size() == b.effects.size();
        for (size_t i = 0; same && i < a.effects.size(); ++i) {
            same = a.effects[i].target == b.effects[i].target && a.effects[i].startMS == b.effects[i].startMS && a.effects[i].endMS == b.effects[i].endMS;
        }
        Check(same && !a.effects.empty(), "the same song and seed give the same show");
        std::map<std::pair<std::string, int>, int> until;
        bool clean = true, inside = true;
        for (const EffectSpec& e : a.effects) {
            int& last = until[{ e.target, e.layer }];
            clean = clean && e.startMS >= last && e.endMS - e.startMS >= 50 && e.startMS % 25 == 0 && e.endMS % 25 == 0;
            inside = inside && e.startMS >= 0 && e.endMS <= song.durationMS;
            last = e.endMS;
        }
        Check(clean, "no two effects of a layer overlap, and every time is on a frame");
        Check(inside, "nothing falls outside the song");
        int gap = 0, at = 0;
        for (const EffectSpec& e : a.effects) {
            if (e.target == "Group 0") {
                gap = std::max(gap, e.startMS - at);
                at = e.endMS;
            }
        }
        Check(gap <= 50 && song.durationMS - at <= 50, fmt::format("a phrase shorter than its part is played again until it is full (gap {} ms)", gap));
        bool fades = true;
        for (const EffectSpec& e : a.effects) {
            for (const auto& [k, v] : e.settings) {
                fades = fades && (k != "T_TEXTCTRL_Fadeout" || std::strtod(v.c_str(), nullptr) * 1000 <= e.endMS - e.startMS + 1);
            }
        }
        Check(fades, "no fade is longer than its effect");
    }

    void TestReserve() {
        const PhraseLibrary l = Library(Show(), Song(64, 500));
        const SongAnalysis song = Song(64, 500);
        const PhraseShow s = ComposeFromPhrases(l, Plan(song.durationMS, 4), song, { { "Star", 18000, 22000 } }, {});
        const bool free = std::none_of(s.effects.begin(), s.effects.end(), [](const EffectSpec& e) { return e.target == "Star" && e.startMS < 22000 && e.endMS > 18000; });
        const bool others = std::any_of(s.effects.begin(), s.effects.end(), [](const EffectSpec& e) { return e.target == "Star" && e.startMS >= 22000; });
        Check(free && others, "a figure kept for a face or a picture is left alone then, and only then");
    }

    void TestScreens() {
        const auto screen = [](const char* file) {
            SequenceSpec s = Show();
            for (int part = 0; part < 8; ++part) {
                EffectSpec e = On("Matrix", part * 4000, (part + 1) * 4000, 0, part % 2 == 0 ? "Pictures" : "Bars");
                if (part % 2 == 0) {
                    e.settings.push_back({ "E_TEXTCTRL_Pictures_Filename", file });
                }
                s.effects.push_back(e);
            }
            return s;
        };
        const auto library = [](const SequenceSpec& s) {
            PhraseLibrary l;
            PhraseSource source;
            source.id = "a";
            AddShowToLibrary(l, source, s, Song(64, 500), { "snow" });
            return l;
        };
        const SongAnalysis song = Song(64, 500);
        const PhraseShow train = ComposeFromPhrases(library(screen("dir/train.png")), Plan(song.durationMS, 4), song, {}, {});
        int lit = 0, pictures = 0;
        for (const EffectSpec& e : train.effects) {
            lit += e.target == "Matrix" ? e.endMS - e.startMS : 0;
            pictures += e.effect == "Pictures" ? 1 : 0;
        }
        Check(pictures == 0 && lit >= song.durationMS * 9 / 10, fmt::format("a picture of its own song is left out and its screen does what a similar phrase did ({} of {} ms)", lit, song.durationMS));
        const PhraseShow snow = ComposeFromPhrases(library(screen("dir/snow.png")), Plan(song.durationMS, 4), song, {}, {});
        Check(std::any_of(snow.effects.begin(), snow.effects.end(), [](const EffectSpec& e) { return e.effect == "Pictures"; }), "a picture that could play on any song stays");
    }

    void TestRowsOfTwoShows() {
        PhraseLibrary l = Library(Show(), Song(64, 500));
        SequenceSpec other = Show();
        for (EffectSpec& e : other.effects) {
            if (e.target == "Star") {
                e.target = "Matrix";
            }
        }
        PhraseSource s;
        s.id = "b";
        AddShowToLibrary(l, s, other, Song(64, 500));
        const SongAnalysis song = Song(128, 500);
        PhraseOptions o;
        o.variety = 1;
        const PhraseShow show = ComposeFromPhrases(l, Plan(song.durationMS, 10), song, {}, o);
        size_t firstTop = show.effects.size(), lastGroup = 0;
        for (size_t i = 0; i < show.effects.size(); ++i) {
            if (show.effects[i].target == "Star" || show.effects[i].target == "Matrix") {
                firstTop = std::min(firstTop, i);
            } else {
                lastGroup = i;
            }
        }
        Check(show.rowOrderKept >= 0.999 && lastGroup < firstTop, fmt::format("rows of two shows keep the order each had where they light together ({:.2f})", show.rowOrderKept));
    }

    void TestChoices() {
        PhraseLibrary l = Library(Show(), Song(64, 500), "quiet", "calm");
        PhraseSource s;
        s.id = "party";
        s.mood = "lively";
        AddShowToLibrary(l, s, Show(), Song(64, 500));
        const SongAnalysis song = Song(64, 500);
        const auto from = [&](const PhraseShow& show, const char* id) {
            return std::all_of(show.choices.begin(), show.choices.end(), [&](const PhraseChoice& c) { return c.phrase >= 0 && l.sources[static_cast<size_t>(l.phrases[static_cast<size_t>(c.phrase)].source)].id == id; });
        };
        PhraseOptions o;
        o.mood = "lively";
        Check(from(ComposeFromPhrases(l, Plan(song.durationMS, 4), song, {}, o), "party"), "a mood asked for picks the shows of that mood");
        PhraseOptions without;
        without.without = { "party" };
        Check(from(ComposeFromPhrases(l, Plan(song.durationMS, 4), song, {}, without), "quiet"), "a show left out gives nothing");
        const PhraseShow show = ComposeFromPhrases(l, Plan(song.durationMS, 4), song, {}, without);
        const auto energy = [&](size_t i) { return l.phrases[static_cast<size_t>(show.choices[i].phrase)].energy; };
        Check(energy(0) < 0.5 && energy(3) > 0.5, "quiet music gets a quiet phrase and strong music a strong one");
        CompositionPlan rests = Plan(song.durationMS, 4);
        PhraseLibrary seen = Library(Show(), Song(64, 500));
        for (ShowPhrase& p : seen.phrases) {
            p.lit = p.index % 2 == 0 ? 35 : 6;
        }
        const PhraseShow full = ComposeFromPhrases(seen, Plan(song.durationMS, 4), song, {}, {});
        const auto dark = std::count_if(full.choices.begin(), full.choices.end(), [&](const PhraseChoice& c) { return seen.phrases[static_cast<size_t>(c.phrase)].lit < 10; });
        Check(dark == 0, fmt::format("of two moments that suit the music, the one that lit the house is played ({} dark)", dark));
        SongAnalysis paused = song;
        MusicalEvent silence;
        silence.type = MusicalEventType::Silence;
        silence.timeMS = rests.segments[1].startMS;
        silence.durationMS = rests.segments[1].endMS - rests.segments[1].startMS;
        paused.events.push_back(silence);
        const PhraseShow r = ComposeFromPhrases(l, rests, paused, {}, o);
        Check(r.choices[1].phrase < 0 && std::none_of(r.effects.begin(), r.effects.end(), [&](const EffectSpec& e) { return e.startMS < r.choices[1].endMS && e.endMS > r.choices[1].startMS; }), "where the music rests nothing plays");
        SongAnalysis breath = song;
        silence.timeMS = 0;
        silence.durationMS = 1000;
        breath.events.push_back(silence);
        CompositionPlan mistaken = Plan(song.durationMS, 4);
        mistaken.segments[0].flags = { "silence" };
        mistaken.segments[0].priority = 0;
        const PhraseShow i = ComposeFromPhrases(l, mistaken, breath, {}, o);
        const int begins = i.effects.empty() ? -1 : std::min_element(i.effects.begin(), i.effects.end(), [](const EffectSpec& a, const EffectSpec& b) { return a.startMS < b.startMS; })->startMS;
        Check(begins >= 900 && begins <= 1100, fmt::format("a breath before the first note does not darken the introduction (it starts at {} ms)", begins));
        PhraseOptions nothing;
        nothing.only = { "nobody" };
        const PhraseShow none = ComposeFromPhrases(l, Plan(song.durationMS, 4), song, {}, nothing);
        Check(none.effects.empty() && !none.notes.empty(), "with no show to draw from it says so");
    }

    int _passed = 0;
    int _failed = 0;
};

} // namespace

int RunPhraseTest(const std::string& /*outDir*/) {
    return Suite().Run();
}

} // namespace composer
