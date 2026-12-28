#include "composer/ShowPhrases.h"

#include <nlohmann/json.hpp>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <tuple>

namespace composer {

using json = nlohmann::json;

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr int MIN_PHRASE_MS = 3200;
constexpr int MAX_PHRASE_MS = 18000;
constexpr int SPILL_MS = 140; // an effect that only just crosses a cut belongs to one side of it

// What belongs to its own song: who sings, what is written, what is shown.
const std::set<std::string> OF_THEIR_SONG = { "Faces", "Text", "Lyrics", "State", "Duplicate" };

// Alone on a screen these leave it plain or dark: they work on what other layers draw.
const std::set<std::string> DRAWS_NOTHING = { "On", "Off", "Warp", "Adjust", "Sketch", "Strobe" };

bool ShowsAFile(const EffectSpec& e) {
    return e.effect == "Pictures" || e.effect == "Video";
}

std::string FileOf(const EffectSpec& e) {
    for (const auto& [k, v] : e.settings) {
        if (k.find("_Filename") != std::string::npos) {
            const size_t slash = v.find_last_of("/\\");
            return slash == std::string::npos ? v : v.substr(slash + 1);
        }
    }
    return {};
}

double Round3(double v) {
    return std::round(v * 1000.0) / 1000.0;
}

template <typename T>
class Table {
public:
    explicit Table(std::vector<T>& values) :
        _values(values) {
        for (size_t i = 0; i < values.size(); ++i) {
            _index.emplace(values[i], static_cast<int>(i));
        }
    }
    int Of(const T& value) {
        const auto [it, added] = _index.emplace(value, static_cast<int>(_values.size()));
        if (added) {
            _values.push_back(value);
        }
        return it->second;
    }

private:
    std::vector<T>& _values;
    std::map<T, int> _index;
};

std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::vector<double> BeatsOf(const SongAnalysis& analysis) {
    std::vector<double> beats;
    for (const MusicalEvent& e : analysis.events) {
        if (e.type == MusicalEventType::Beat && (beats.empty() || e.timeMS > beats.back() + 100)) {
            beats.push_back(e.timeMS);
        }
    }
    return beats;
}

double MedianGap(const std::vector<double>& beats) {
    std::vector<double> gaps;
    for (size_t i = 1; i < beats.size(); ++i) {
        gaps.push_back(beats[i] - beats[i - 1]);
    }
    if (gaps.empty()) {
        return 500;
    }
    std::nth_element(gaps.begin(), gaps.begin() + static_cast<std::ptrdiff_t>(gaps.size() / 2), gaps.end());
    return gaps[gaps.size() / 2];
}

// Beats over the whole length: gaps (a pause, an ending) filled at the song's own pulse.
std::vector<double> FillBeats(std::vector<double> beats, double durationMS) {
    if (beats.size() < 4) {
        beats.clear();
        for (double t = 0; t < durationMS; t += 500) {
            beats.push_back(t);
        }
        return beats;
    }
    const double gap = std::max(200.0, MedianGap(beats));
    std::vector<double> out;
    for (double t = beats.front() - gap; t > -gap * 0.5; t -= gap) {
        out.push_back(std::max(0.0, t));
    }
    std::reverse(out.begin(), out.end());
    for (size_t i = 0; i < beats.size(); ++i) {
        if (i > 0) {
            const int missing = static_cast<int>(std::lround((beats[i] - beats[i - 1]) / gap)) - 1;
            for (int m = 1; m <= missing; ++m) {
                out.push_back(beats[i - 1] + (beats[i] - beats[i - 1]) * m / (missing + 1));
            }
        }
        out.push_back(beats[i]);
    }
    for (double t = beats.back() + gap; t < durationMS; t += gap) {
        out.push_back(t);
    }
    return out;
}

// Where each moment stands among everything the song does: 0 its quietest, 1 its loudest.
class Energy {
public:
    explicit Energy(const SongAnalysis& a) :
        _points(a.energy) {
        for (const EnergyPoint& p : _points) {
            _sorted.push_back(p.intensity);
        }
        std::sort(_sorted.begin(), _sorted.end());
    }
    double Mean(double from, double to) const {
        double sum = 0;
        int n = 0;
        for (const EnergyPoint& p : _points) {
            if (p.timeMS >= from && p.timeMS < to) {
                sum += p.intensity;
                ++n;
            }
        }
        return n > 0 ? sum / n : 0.0;
    }
    double Rank(double value) const {
        if (_sorted.empty()) {
            return 0.5;
        }
        return static_cast<double>(std::lower_bound(_sorted.begin(), _sorted.end(), value) - _sorted.begin()) / static_cast<double>(_sorted.size());
    }
    bool Known() const { return !_sorted.empty(); }

private:
    const std::vector<EnergyPoint>& _points;
    std::vector<double> _sorted;
};

double VoiceShare(const SongAnalysis& a, double from, double to) {
    double sung = 0;
    for (const VocalSegment& v : a.vocalSegments) {
        sung += std::max(0.0, std::min<double>(to, v.endMS) - std::max<double>(from, v.startMS));
    }
    return to > from ? std::min(1.0, sung / (to - from)) : 0.0;
}

std::string SectionAt(const SongAnalysis& a, double t) {
    for (const SongSection& s : a.sections) {
        if (t >= s.startMS && t < s.endMS) {
            return SectionKindId(s.kind);
        }
    }
    return "unknown";
}

// The show's own beat track, for a song whose audio is not here: the longest with a beat's gap.
std::vector<double> BeatTrackOf(const SequenceSpec& spec) {
    std::vector<double> best;
    for (const TimingTrackSpec& t : spec.timingTracks) {
        const std::string name = Lower(t.name);
        if (t.layers.empty() || (name.find("beat") == std::string::npos && name.find("tempo") == std::string::npos)) {
            continue;
        }
        std::vector<double> marks;
        for (const TimingMark& m : t.layers.front()) {
            if (marks.empty() || m.startMS > marks.back() + 100) {
                marks.push_back(m.startMS);
            }
        }
        const double gap = MedianGap(marks);
        if (marks.size() > std::max<size_t>(16, best.size()) && gap >= 250 && gap <= 1300) {
            best = std::move(marks);
        }
    }
    return best;
}

// How far from the beats the effects start: the mean phase, and how much they agree. Effects
// on the half beat as often as on it agree at twice the pulse; then the nearest beat is meant.
std::pair<double, double> PhaseOf(const std::vector<int>& starts, const std::vector<double>& beats) {
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    int n = 0;
    for (int s : starts) {
        const auto it = std::upper_bound(beats.begin(), beats.end(), static_cast<double>(s));
        if (it == beats.begin() || it == beats.end()) {
            continue;
        }
        const double a = *(it - 1);
        const double phase = 2 * PI * (s - a) / (*it - a);
        x1 += std::cos(phase);
        y1 += std::sin(phase);
        x2 += std::cos(2 * phase);
        y2 += std::sin(2 * phase);
        ++n;
    }
    if (n < 24) {
        return { 0, 0 };
    }
    const double gap = MedianGap(beats);
    const double r1 = std::hypot(x1, y1) / n;
    const double r2 = std::hypot(x2, y2) / n;
    if (r1 >= 0.3) {
        return { std::atan2(y1, x1) / (2 * PI) * gap, r1 };
    }
    if (r2 >= 0.4) {
        return { std::atan2(y2, x2) / (4 * PI) * gap, r2 };
    }
    return { 0, std::max(r1, r2) };
}

bool NamesTrack(const std::string& key) {
    return key.find("TimingTrack") != std::string::npos;
}

// A track of its show stands for the beats or for what is played between them.
std::string TrackRole(const std::string& name) {
    const std::string n = Lower(name);
    for (const char* w : { "drum", "flourish", "perc", "onset", "note", "string", "trumpet", "flake" }) {
        if (n.find(w) != std::string::npos) {
            return PHRASE_TRACK_ONSETS;
        }
    }
    return PHRASE_TRACK_BEATS;
}

// The marks of a show by what they are, told by their shape and not by their name: a lyrics
// track has layers, beats and bars keep a step, a few marks are the parts of the song.
class Anchors {
public:
    explicit Anchors(const SequenceSpec& spec) {
        std::vector<std::pair<double, std::vector<int>>> regular;
        for (const TimingTrackSpec& t : spec.timingTracks) {
            for (size_t l = 0; l < t.layers.size(); ++l) {
                std::vector<int> marks;
                std::vector<int> ones;
                for (const TimingMark& m : t.layers[l]) {
                    marks.push_back(m.startMS);
                    if (m.label == "1") {
                        ones.push_back(m.startMS);
                    }
                }
                std::sort(marks.begin(), marks.end());
                marks.erase(std::unique(marks.begin(), marks.end()), marks.end());
                if (marks.size() < 4) {
                    continue;
                }
                if (t.layers.size() > 1) {
                    if (l < 2) { // lines and words; mouths fall everywhere
                        Add(PhraseAnchor::Voice, marks);
                    }
                    continue;
                }
                std::vector<double> gaps;
                for (size_t i = 1; i < marks.size(); ++i) {
                    gaps.push_back(marks[i] - marks[i - 1]);
                }
                std::vector<double> sorted = gaps;
                std::sort(sorted.begin(), sorted.end());
                const double middle = sorted[sorted.size() / 2];
                const auto even = std::count_if(gaps.begin(), gaps.end(), [&](double g) { return std::abs(g - middle) <= 0.12 * middle; });
                if (marks.size() >= 24 && static_cast<double>(even) >= 0.7 * static_cast<double>(gaps.size())) {
                    regular.push_back({ middle, marks });
                    if (ones.size() >= 10) {
                        Add(PhraseAnchor::Bar, ones);
                    }
                } else if (marks.size() <= 45 && middle >= 2500) {
                    Add(PhraseAnchor::Part, marks);
                } else {
                    Add(PhraseAnchor::Hit, marks);
                }
            }
        }
        for (const auto& [gap, marks] : regular) {
            Add(gap > 1150 ? PhraseAnchor::Bar : PhraseAnchor::Beat, marks);
        }
        for (auto& [kind, marks] : _marks) {
            std::sort(marks.begin(), marks.end());
        }
    }

    [[nodiscard]] PhraseAnchor Of(int startMS) const {
        for (PhraseAnchor k : { PhraseAnchor::Part, PhraseAnchor::Bar, PhraseAnchor::Beat, PhraseAnchor::Hit, PhraseAnchor::Voice }) {
            const auto it = _marks.find(k);
            if (it == _marks.end()) {
                continue;
            }
            const auto at = std::lower_bound(it->second.begin(), it->second.end(), startMS - 26);
            if (at != it->second.end() && *at <= startMS + 26) {
                return k;
            }
        }
        return PhraseAnchor::Loose;
    }

private:
    void Add(PhraseAnchor kind, const std::vector<int>& marks) {
        std::vector<int>& to = _marks[kind];
        to.insert(to.end(), marks.begin(), marks.end());
    }

    std::map<PhraseAnchor, std::vector<int>> _marks;
};

} // namespace

// ---------------------------------------------------------------------------- reading

int AddShowToLibrary(PhraseLibrary& library, const PhraseSource& given, const SequenceSpec& spec, const SongAnalysis& analysis, const std::vector<std::string>& media) {
    const double duration = spec.durationMS;
    std::vector<double> beats = BeatsOf(analysis);
    if (beats.size() < 16) {
        beats = BeatTrackOf(spec);
    }
    beats = FillBeats(std::move(beats), duration);

    std::vector<const EffectSpec*> kept;
    std::vector<const EffectSpec*> taken; // the pictures and videos of that song only
    std::vector<int> starts;
    for (const EffectSpec& e : spec.effects) {
        if (e.endMS <= e.startMS || OF_THEIR_SONG.contains(e.effect)) {
            continue;
        }
        if (ShowsAFile(e)) {
            const std::string file = FileOf(e);
            if (std::none_of(media.begin(), media.end(), [&](const std::string& m) { return !m.empty() && file.find(m) != std::string::npos; })) {
                taken.push_back(&e);
                continue;
            }
        }
        kept.push_back(&e);
        starts.push_back(e.startMS);
    }
    if (kept.empty()) {
        return 0;
    }

    PhraseSource source = given;
    source.durationMS = spec.durationMS;
    source.bpm = Round3(60000.0 / MedianGap(beats));
    const auto [shift, agreement] = PhaseOf(starts, beats);
    source.beatShiftMS = static_cast<int>(std::lround(shift));
    source.beatAgreement = Round3(agreement);
    for (double& b : beats) {
        b = std::clamp(b + shift, 0.0, duration);
    }
    beats.erase(std::unique(beats.begin(), beats.end(), [](double a, double b) { return b - a < 60; }), beats.end());
    source.effectsPerMinute = Round3(static_cast<double>(kept.size()) * 60000.0 / std::max(1.0, duration));
    {
        std::map<int, std::set<std::string>> together;
        for (const EffectSpec* e : kept) {
            together[e->startMS].insert(e->target);
        }
        int shared = 0;
        for (const EffectSpec* e : kept) {
            shared += together[e->startMS].size() >= 3 ? 1 : 0;
        }
        source.sharedStarts = Round3(static_cast<double>(shared) / static_cast<double>(kept.size()));
    }
    if (!analysis.energy.empty()) {
        for (const EnergyPoint& p : analysis.energy) {
            source.loudness += p.intensity;
            source.bass += p.low;
        }
        source.loudness = Round3(source.loudness / static_cast<double>(analysis.energy.size()));
        source.bass = Round3(source.bass / static_cast<double>(analysis.energy.size()));
    }
    if (source.mood.empty()) {
        source.mood = source.effectsPerMinute >= 700 ? "lively" : source.sharedStarts >= 0.6 ? "harmonic" : "calm";
    }

    // Where the show may be cut: on a beat, where many figures begin and few are caught halfway.
    const size_t n = beats.size();
    std::vector<double> at(n + 1, duration);
    std::vector<double> score(n + 1, 0);
    const double gap = MedianGap(beats);
    for (size_t i = 0; i < n; ++i) {
        const double reach = std::min(130.0, gap * 0.3);
        std::map<int, int> near;
        std::set<std::string> begin, end;
        int across = 0;
        for (const EffectSpec* e : kept) {
            if (std::abs(e->startMS - beats[i]) <= reach) {
                near[e->startMS]++;
                begin.insert(e->target);
            }
            if (std::abs(e->endMS - beats[i]) <= reach) {
                end.insert(e->target);
            }
            if (e->startMS < beats[i] - 250 && e->endMS > beats[i] + 250 && e->endMS - e->startMS < 30000) {
                ++across;
            }
        }
        at[i] = beats[i];
        if (!near.empty()) {
            at[i] = std::max_element(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;
        }
        score[i] = std::min<double>(1.0, begin.size() / 8.0) + 0.5 * std::min<double>(1.0, end.size() / 8.0) - 0.9 * std::min(1.0, across / 8.0);
    }
    at[0] = 0;
    score[0] = score[n] = 1;
    std::vector<double> total(n + 1, -1e9);
    std::vector<int> from(n + 1, -1);
    total[0] = 0;
    for (size_t j = 1; j <= n; ++j) {
        for (size_t i = j; i-- > 0;) {
            const double length = at[j] - at[i];
            if (length > MAX_PHRASE_MS && j - i > 1) {
                break;
            }
            if (length < MIN_PHRASE_MS && !(i == 0 && j == n)) {
                continue;
            }
            const double inBeats = static_cast<double>(j - i);
            // Music breathes in fours; a phrase of eight or sixteen is the usual one.
            const double shape = (j - i) % 8 == 0 ? 0.35 : (j - i) % 4 == 0 ? 0.2 : 0.0;
            const double value = total[i] + score[j] - 0.55 + shape - 0.22 * std::abs(std::log2(inBeats / 12.0));
            if (total[i] > -1e8 && value > total[j]) {
                total[j] = value;
                from[j] = static_cast<int>(i);
            }
        }
    }
    std::vector<size_t> cuts;
    for (int j = static_cast<int>(n); j > 0 && from[static_cast<size_t>(j)] >= 0; j = from[static_cast<size_t>(j)]) {
        cuts.push_back(static_cast<size_t>(j));
    }
    if (cuts.empty() || total[n] <= -1e8) {
        return 0;
    }
    cuts.push_back(0);
    std::reverse(cuts.begin(), cuts.end());

    Table<std::string> targets(library.targets), effects(library.effects), palettes(library.palettes);
    Table<EffectSettings> settings(library.settings);
    std::set<int> seen;
    for (const EffectSpec& e : spec.effects) {
        const int t = targets.Of(e.target);
        if (seen.insert(t).second) {
            source.rows.push_back(t);
        }
    }
    const Energy energy(analysis);
    const Anchors anchors(spec);
    const int sourceIndex = static_cast<int>(library.sources.size());
    int made = 0;
    for (size_t c = 0; c + 1 < cuts.size(); ++c) {
        const double a = at[cuts[c]], b = at[cuts[c + 1]];
        ShowPhrase p;
        p.source = sourceIndex;
        p.index = static_cast<int>(c);
        p.startMS = static_cast<int>(a);
        p.endMS = static_cast<int>(b);
        p.beats.push_back(0);
        for (size_t i = cuts[c] + 1; i < cuts[c + 1]; ++i) {
            p.beats.push_back(static_cast<int>(std::lround(std::clamp(beats[i] - a, p.beats.back() + 50.0, std::max(p.beats.back() + 50.0, b - a - 50)))));
        }
        p.section = SectionAt(analysis, (a + b) / 2);
        p.vocals = Round3(VoiceShare(analysis, a, b));
        if (energy.Known()) {
            const double middle = (a + b) / 2;
            p.energy = Round3(energy.Rank(energy.Mean(a, b)));
            p.trend = Round3(energy.Rank(energy.Mean(middle, b)) - energy.Rank(energy.Mean(a, middle)));
        } else {
            p.energy = -1; // filled below from what the show does
        }
        std::set<std::string> figures;
        for (const EffectSpec* e : kept) {
            int s = std::max(e->startMS, p.startMS), t = std::min(e->endMS, p.endMS);
            if (t <= s) {
                continue;
            }
            const bool clippedStart = s > e->startMS, clippedEnd = t < e->endMS;
            // The tail of what came before, or the head of what comes next.
            if ((clippedStart || clippedEnd) && t - s < SPILL_MS && e->endMS - e->startMS > t - s) {
                continue;
            }
            EffectSettings values = e->settings;
            for (auto& [key, value] : values) {
                if (NamesTrack(key) && !value.empty()) {
                    value = TrackRole(value);
                }
                // Cut there, it neither comes in nor goes out.
                if ((clippedStart && key == "T_TEXTCTRL_Fadein") || (clippedEnd && key == "T_TEXTCTRL_Fadeout")) {
                    value = "0.00";
                }
            }
            PhraseEffect x;
            x.target = targets.Of(e->subModel.empty() ? e->target : e->target + "/" + e->subModel);
            x.layer = e->layer;
            x.effect = effects.Of(e->effect);
            x.settings = settings.Of(values);
            x.palette = palettes.Of(e->palette);
            x.startMS = s - p.startMS;
            x.endMS = t - p.startMS;
            x.anchor = clippedStart ? PhraseAnchor::Loose : anchors.Of(e->startMS);
            p.effects.push_back(x);
            figures.insert(e->target);
        }
        for (const EffectSpec* e : taken) {
            const int s = std::max(e->startMS, p.startMS), t = std::min(e->endMS, p.endMS);
            if (t - s >= 500 && e->subModel.empty()) {
                p.holes.push_back({ targets.Of(e->target), s - p.startMS, t - p.startMS });
            }
        }
        p.figures = static_cast<int>(figures.size());
        library.phrases.push_back(std::move(p));
        ++made;
    }
    if (!energy.Known()) {
        // With no song to hear, what the show does says how strong it was.
        std::vector<std::pair<double, size_t>> order;
        for (size_t i = library.phrases.size() - static_cast<size_t>(made); i < library.phrases.size(); ++i) {
            const ShowPhrase& p = library.phrases[i];
            order.push_back({ static_cast<double>(p.effects.size()) / std::max(1, p.endMS - p.startMS), i });
        }
        std::sort(order.begin(), order.end());
        for (size_t k = 0; k < order.size(); ++k) {
            library.phrases[order[k].second].energy = Round3((static_cast<double>(k) + 0.5) / static_cast<double>(order.size()));
        }
    }
    library.sources.push_back(std::move(source));
    return made;
}

// ---------------------------------------------------------------------------- composing

namespace {

struct Slot {
    const PlanSegment* segment = nullptr;
    double from = 0, to = 0;
    double energy = 0, trend = 0, vocals = 0;
    double beats = 0;
    double gap = 500; // a beat here
    std::string section;
    bool rest = false;
};

double Unit(uint64_t seed, const std::string& key) {
    uint64_t h = 1469598103934665603ULL ^ (seed * 0x9E3779B97F4A7C15ULL);
    for (unsigned char c : key) {
        h = (h ^ c) * 1099511628211ULL;
    }
    h ^= h >> 31;
    h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 29;
    return static_cast<double>(h >> 11) / 9007199254740992.0;
}

// How many beats of the song one beat of the phrase lasts, so that it moves at about the speed
// it was made for: the same, half or double.
double StrideFor(double phraseGap, double songGap) {
    double best = 1, off = 1e9;
    for (double k : { 1.0, 0.5, 2.0 }) {
        const double d = std::abs(std::log2(songGap * k / phraseGap)) + (k == 1.0 ? 0.0 : 0.05);
        if (d < off) {
            off = d;
            best = k;
        }
    }
    return best;
}

double PhraseGap(const ShowPhrase& p) {
    return std::max(100.0, static_cast<double>(p.endMS - p.startMS) / std::max(1.0, p.Beats()));
}

class Composer {
public:
    Composer(const PhraseLibrary& library, const CompositionPlan& plan, const SongAnalysis& analysis, const std::vector<PhraseReserve>& reserved, const PhraseOptions& options) :
        _lib(library),
        _plan(plan),
        _analysis(analysis),
        _reserved(reserved),
        _o(options) {}

    PhraseShow Run() {
        _beats = FillBeats(BeatsOf(_analysis), _analysis.durationMS);
        Slots();
        Pool();
        if (_pool.empty()) {
            _show.notes.push_back("no-phrases: no show of the library fits what was asked");
            return std::move(_show);
        }
        Choose();
        for (size_t s = 0; s < _slots.size(); ++s) {
            Play(s);
        }
        Order();
        Finish();
        return std::move(_show);
    }

private:
    double NearestBeat(double t) const {
        const auto it = std::lower_bound(_beats.begin(), _beats.end(), t);
        double best = t, off = 1e9;
        for (auto x : { it, it == _beats.begin() ? it : it - 1 }) {
            if (x != _beats.end() && std::abs(*x - t) < off) {
                off = std::abs(*x - t);
                best = *x;
            }
        }
        return best;
    }

    void Slots() {
        const Energy energy(_analysis);
        const double gap = MedianGap(_beats);
        double previous = 0;
        for (size_t i = 0; i < _plan.segments.size(); ++i) {
            const PlanSegment& seg = _plan.segments[i];
            Slot s;
            s.segment = &seg;
            s.from = i == 0 ? seg.startMS : previous;
            s.to = seg.endMS;
            if (i + 1 < _plan.segments.size()) {
                // The change falls on the beat, unless the beat is too far to be the one meant.
                const double b = NearestBeat(seg.endMS);
                s.to = std::abs(b - seg.endMS) <= gap * 0.5 ? b : seg.endMS;
            }
            previous = s.to;
            if (s.to - s.from < 2 * _o.frameMS) {
                continue;
            }
            s.gap = gap;
            s.beats = std::max(1.0, (s.to - s.from) / gap);
            const double middle = (s.from + s.to) / 2;
            s.energy = energy.Known() ? energy.Rank(energy.Mean(s.from, s.to)) : seg.energy;
            s.trend = energy.Known() ? energy.Rank(energy.Mean(middle, s.to)) - energy.Rank(energy.Mean(s.from, middle)) : 0;
            s.vocals = VoiceShare(_analysis, s.from, s.to);
            s.section = seg.sectionKind;
            Silences(s);
        }
    }

    // Dark only where there is really nothing to hear: a breath before the first note does not
    // darken the whole introduction, whatever the plan's stretch says.
    void Silences(Slot s) {
        double silent = 0, lead = s.from;
        for (const MusicalEvent& e : _analysis.events) {
            if (e.type != MusicalEventType::Silence) {
                continue;
            }
            const double a = std::max<double>(s.from, e.timeMS), b = std::min<double>(s.to, e.timeMS + e.durationMS);
            if (b > a) {
                silent += b - a;
                if (a <= lead + 300) {
                    lead = b;
                }
            }
        }
        s.rest = silent >= 0.7 * (s.to - s.from);
        if (!s.rest && lead - s.from >= 600 && s.to - lead >= 1500) {
            Slot quiet = s;
            quiet.to = lead;
            quiet.rest = true;
            quiet.beats = std::max(1.0, (quiet.to - quiet.from) / s.gap);
            _slots.push_back(quiet);
            s.from = lead;
            s.beats = std::max(1.0, (s.to - s.from) / s.gap);
        }
        _slots.push_back(s);
    }

    void Pool() {
        for (size_t i = 0; i < _lib.sources.size(); ++i) {
            const PhraseSource& s = _lib.sources[i];
            if ((!_o.only.empty() && !_o.only.contains(s.id)) || _o.without.contains(s.id)) {
                continue;
            }
            _sources.push_back(static_cast<int>(i));
        }
        // How close each show's song is to this one: what it sounds like and its pulse. How many
        // effects a maker puts in a minute follows no song (measured on fifteen shows), but how
        // much the house moves follows how loud and how deep the song is.
        double loud = 0, bass = 0;
        for (const EnergyPoint& e : _analysis.energy) {
            loud += e.intensity;
            bass += e.low;
        }
        const double count = std::max<double>(1, static_cast<double>(_analysis.energy.size()));
        loud /= count;
        bass /= count;
        // Few long effects suit a gentle song; on any other the sparest shows look asleep.
        std::vector<double> perMinute;
        for (int i : _sources) {
            perMinute.push_back(_lib.sources[static_cast<size_t>(i)].effectsPerMinute);
        }
        std::sort(perMinute.begin(), perMinute.end());
        const double gentle = std::clamp((0.56 - loud) / 0.08, 0.0, 1.0);
        for (int i : _sources) {
            const PhraseSource& s = _lib.sources[static_cast<size_t>(i)];
            const double bySong = MedianGap(_beats);
            const double bySource = 60000.0 / std::max(20.0, s.bpm);
            double cost = 0.5 * std::abs(std::log2(bySong * StrideFor(bySource, bySong) / bySource));
            cost += s.loudness > 0 && loud > 0 ? std::min(0.6, 2.5 * std::abs(s.loudness - loud) + 2.0 * std::abs(s.bass - bass)) : 0.3;
            if (!_o.mood.empty() && _o.mood != "auto") {
                cost += s.mood == _o.mood ? 0.0 : 1.2;
            } else if (perMinute.size() > 2) {
                const double rank = static_cast<double>(std::lower_bound(perMinute.begin(), perMinute.end(), s.effectsPerMinute) - perMinute.begin()) / static_cast<double>(perMinute.size() - 1);
                cost += (1 - gentle) * 1.2 * std::max(0.0, 0.5 - rank) + gentle * 1.6 * std::max(0.0, rank - 0.5);
            }
            cost += 0.12 * Unit(_o.seed, "source/" + s.id);
            _sourceCost[i] = cost;
        }
        _show.notes.push_back(fmt::format("song: {:.0f} beats a minute, loudness {:.2f}, bass {:.2f}{}", 60000.0 / MedianGap(_beats), loud, bass, gentle > 0.5 ? ", gentle" : ""));
        std::vector<double> lit;
        for (const ShowPhrase& p : _lib.phrases) {
            if (p.lit >= 0) {
                lit.push_back(p.lit);
            }
        }
        std::sort(lit.begin(), lit.end());
        _fullHouse = lit.empty() ? 0 : lit[lit.size() * 6 / 10];
        const std::set<int> usable(_sources.begin(), _sources.end());
        for (size_t p = 0; p < _lib.phrases.size(); ++p) {
            if (usable.contains(_lib.phrases[p].source) && _lib.phrases[p].effects.size() >= 3) {
                _pool.push_back(static_cast<int>(p));
            }
        }
    }

    double Fit(const Slot& s, size_t index, int phrase) const {
        const ShowPhrase& p = _lib.phrases[static_cast<size_t>(phrase)];
        const double songGap = s.gap;
        const double stride = StrideFor(PhraseGap(p), songGap);
        const double length = p.Beats() * stride;
        double cost = _sourceCost.at(p.source);
        cost += 1.9 * std::abs(p.energy - s.energy);
        cost += 0.35 * std::abs(std::clamp(p.trend, -0.5, 0.5) - std::clamp(s.trend, -0.5, 0.5));
        cost += 0.6 * std::max(0.0, std::log2(s.beats / length)) + 0.12 * std::max(0.0, std::log2(length / s.beats));
        cost += 0.5 * std::abs(std::log2(songGap * stride / PhraseGap(p)));
        cost += 0.2 * std::abs(p.vocals - s.vocals);
        cost -= p.section == s.section ? 0.12 : 0.0;
        // Where its own render left most of the house dark, another moment serves better; music
        // that is quiet forgives it.
        cost += p.lit >= 0 ? (0.4 + 0.6 * s.energy) * std::clamp((_fullHouse - p.lit) / std::max(1.0, _fullHouse), 0.0, 1.0) : 0.0;
        // An opening opens and an ending ends.
        const bool first = index == 0, last = index + 1 == _slots.size();
        const bool opens = p.index == 0;
        const bool ends = p.endMS >= _lib.sources[static_cast<size_t>(p.source)].durationMS - 500;
        cost += first && opens ? -0.35 : !first && opens ? 0.5 : 0.0;
        cost += last && ends ? -0.45 : !last && ends ? 0.7 : 0.0;
        cost += 0.1 * Unit(_o.seed, fmt::format("{}/{}", index, phrase));
        return cost;
    }

    struct State {
        double cost = 0;
        std::vector<int> picked;
        std::set<int> sources;
    };

    // A beam over the song: each stretch's own fit, against following on from the phrase before
    // as its show did, coming back to the same phrase when the music comes back, and not
    // repeating or mixing shows without a reason.
    void Choose() {
        std::vector<State> beam(1);
        for (size_t s = 0; s < _slots.size(); ++s) {
            const Slot& slot = _slots[s];
            if (slot.rest) {
                for (State& b : beam) {
                    b.picked.push_back(-1);
                }
                continue;
            }
            std::vector<std::pair<double, int>> fits;
            for (int p : _pool) {
                fits.push_back({ Fit(slot, s, p), p });
            }
            std::sort(fits.begin(), fits.end());
            std::vector<State> next;
            for (const State& b : beam) {
                const int before = b.picked.empty() ? -1 : b.picked.back();
                const auto consider = [&](double fit, int p) {
                    const ShowPhrase& phrase = _lib.phrases[static_cast<size_t>(p)];
                    double cost = fit;
                    if (before >= 0) {
                        const ShowPhrase& was = _lib.phrases[static_cast<size_t>(before)];
                        if (was.source == phrase.source) {
                            cost -= phrase.index == was.index + 1 ? 0.45 : 0.1;
                        }
                    }
                    int uses = 0;
                    bool recalled = false;
                    for (size_t k = 0; k < b.picked.size(); ++k) {
                        if (b.picked[k] != p) {
                            continue;
                        }
                        ++uses;
                        const PlanSegment& there = *_slots[k].segment;
                        recalled = recalled || (slot.segment->repeatGroup >= 0 && there.repeatGroup == slot.segment->repeatGroup && there.occurrence != slot.segment->occurrence);
                    }
                    cost += recalled ? -0.35 * (1 - _o.variety) + 0.25 * _o.variety : 0.9 * uses;
                    cost += p == before ? 0.8 : 0.0;
                    if (!b.sources.contains(phrase.source)) {
                        cost += static_cast<int>(b.sources.size()) >= _o.maxSources ? 3.0 : 0.15 * static_cast<double>(b.sources.size());
                    }
                    State x = b;
                    x.cost += cost;
                    x.picked.push_back(p);
                    x.sources.insert(phrase.source);
                    next.push_back(std::move(x));
                };
                for (size_t f = 0; f < std::min<size_t>(40, fits.size()); ++f) {
                    consider(fits[f].first, fits[f].second);
                }
                for (size_t f = 40; f < fits.size(); ++f) {
                    const ShowPhrase& phrase = _lib.phrases[static_cast<size_t>(fits[f].second)];
                    const bool follows = before >= 0 && _lib.phrases[static_cast<size_t>(before)].source == phrase.source && _lib.phrases[static_cast<size_t>(before)].index + 1 == phrase.index;
                    if (follows || (static_cast<int>(b.sources.size()) >= _o.maxSources && b.sources.contains(phrase.source))) {
                        consider(fits[f].first, fits[f].second);
                    }
                }
            }
            std::sort(next.begin(), next.end(), [](const State& a, const State& b) { return a.cost != b.cost ? a.cost < b.cost : a.picked < b.picked; });
            next.resize(std::min<size_t>(64, next.size()));
            beam = std::move(next);
        }
        const State& best = beam.front();
        for (size_t s = 0; s < _slots.size(); ++s) {
            PhraseChoice c;
            c.segmentId = _slots[s].segment->id;
            c.startMS = static_cast<int>(std::lround(_slots[s].from));
            c.endMS = static_cast<int>(std::lround(_slots[s].to));
            c.phrase = best.picked[s];
            c.energy = Round3(_slots[s].energy);
            c.cost = c.phrase >= 0 ? Round3(Fit(_slots[s], s, c.phrase)) : 0;
            if (c.phrase >= 0) {
                _used.insert(_lib.phrases[static_cast<size_t>(c.phrase)].source);
            }
            _show.choices.push_back(std::move(c));
        }
    }

    double Covered(const ShowPhrase& p, int target, bool holes) const {
        std::vector<std::pair<int, int>> spans;
        for (const PhraseEffect& e : p.effects) {
            if (!holes && e.target == target && !DRAWS_NOTHING.contains(_lib.effects[static_cast<size_t>(e.effect)])) {
                spans.push_back({ e.startMS, e.endMS });
            }
        }
        for (const PhraseHole& h : p.holes) {
            if (holes && h.target == target) {
                spans.push_back({ h.startMS, h.endMS });
            }
        }
        std::sort(spans.begin(), spans.end());
        double sum = 0;
        int until = 0;
        for (const auto& [a, b] : spans) {
            sum += std::max(0, b - std::max(a, until));
            until = std::max(until, b);
        }
        return sum / std::max(1, p.endMS - p.startMS);
    }

    // A screen left empty by a picture of another song plays what a similar phrase did on it.
    void FillScreens(size_t index) {
        const Slot& slot = _slots[index];
        const ShowPhrase& p = _lib.phrases[static_cast<size_t>(_show.choices[index].phrase)];
        std::set<int> empty;
        for (const PhraseHole& h : p.holes) {
            if (Covered(p, h.target, true) >= 0.35 && Covered(p, h.target, false) < 0.5) {
                empty.insert(h.target);
            }
        }
        for (int target : empty) {
            int best = -1;
            double least = 1e9;
            for (int q : _pool) {
                const ShowPhrase& other = _lib.phrases[static_cast<size_t>(q)];
                if (Covered(other, target, false) < 0.8) {
                    continue;
                }
                const double cost = std::abs(other.energy - slot.energy) + (other.source == p.source ? 0.0 : _used.contains(other.source) ? 0.15 : 0.35) + 0.25 * _screens[q] +
                                    0.3 * std::max(0.0, std::log2(slot.beats / (other.Beats() * StrideFor(PhraseGap(other), slot.gap)))) + 0.05 * Unit(_o.seed, fmt::format("screen/{}/{}", index, q));
                if (cost < least) {
                    least = cost;
                    best = q;
                }
            }
            if (best >= 0) {
                ++_screens[best];
                PlayPhrase(index, best, target);
                _show.choices[index].screens.push_back({ target, best });
            }
        }
    }

    int Frame(double t) const { return static_cast<int>(std::lround(t / _o.frameMS)) * _o.frameMS; }

    void Play(size_t index) {
        const Slot& slot = _slots[index];
        PhraseChoice& choice = _show.choices[index];
        if (choice.phrase < 0) {
            choice.why = "the music rests";
            return;
        }
        const ShowPhrase& p = _lib.phrases[static_cast<size_t>(choice.phrase)];
        const PhraseSource& source = _lib.sources[static_cast<size_t>(p.source)];
        const double length = p.Beats() * StrideFor(PhraseGap(p), slot.gap);
        std::tie(choice.stretch, choice.loops) = PlayPhrase(index, choice.phrase, -1);
        FillScreens(index);
        choice.why = fmt::format("{} #{} ({}): energy {:.2f} for {:.2f}, {:.0f} beats for {:.0f}{}", source.id, p.index, source.mood, p.energy, slot.energy, length, slot.beats,
                                 index > 0 && _show.choices[index - 1].phrase >= 0 && _lib.phrases[static_cast<size_t>(_show.choices[index - 1].phrase)].source == p.source &&
                                         _lib.phrases[static_cast<size_t>(_show.choices[index - 1].phrase)].index + 1 == p.index
                                     ? ", as it went on in its show"
                                     : "");
        for (const auto& [target, phrase] : choice.screens) {
            const ShowPhrase& q = _lib.phrases[static_cast<size_t>(phrase)];
            choice.why += fmt::format("; {} from {} #{}", _lib.targets[static_cast<size_t>(target)], _lib.sources[static_cast<size_t>(q.source)].id, q.index);
        }
    }

    // A phrase on one stretch of the song, or only what it does on one figure's row.
    std::pair<double, int> PlayPhrase(size_t index, int phrase, int only) {
        const Slot& slot = _slots[index];
        const ShowPhrase& p = _lib.phrases[static_cast<size_t>(phrase)];
        // The song's beats from the start of the stretch, and past its end for what is cut off.
        std::vector<double> grid = { slot.from };
        for (double b : _beats) {
            if (b > slot.from + slot.gap * 0.5) {
                grid.push_back(b);
            }
        }
        const auto when = [&](double beat) {
            const double last = static_cast<double>(grid.size() - 1);
            if (beat >= last) {
                return grid.back() + (beat - last) * slot.gap;
            }
            const size_t i = static_cast<size_t>(std::max(0.0, beat));
            return grid[i] + (grid[i + 1] - grid[i]) * (beat - static_cast<double>(i));
        };
        const auto beatOf = [&](double ms) {
            const auto it = std::upper_bound(p.beats.begin(), p.beats.end(), static_cast<int>(ms));
            const size_t i = static_cast<size_t>(it - p.beats.begin()) - 1;
            const double a = p.beats[i];
            const double b = i + 1 < p.beats.size() ? p.beats[i + 1] : p.endMS - p.startMS;
            return static_cast<double>(i) + (b > a ? std::min(1.0, (ms - a) / (b - a)) : 0.0);
        };
        const double stride = StrideFor(PhraseGap(p), slot.gap);
        const double length = p.Beats() * stride;
        int loops = 0;
        const int from = Frame(slot.from), to = std::min(Frame(slot.to), _analysis.durationMS / _o.frameMS * _o.frameMS);
        for (double offset = 0; when(offset) < slot.to - 2 * _o.frameMS && loops < 32; offset += length) {
            ++loops;
            for (const PhraseEffect& e : p.effects) {
                if (only >= 0 && e.target != only) {
                    continue;
                }
                int a = std::max(from, Frame(when(offset + beatOf(e.startMS) * stride)));
                int b = Frame(when(offset + beatOf(e.endMS) * stride));
                if (a >= to) {
                    continue;
                }
                b = std::max(b, a + 2 * _o.frameMS);
                const bool cut = b > to;
                b = std::min(b, to);
                if (b - a < 2 * _o.frameMS) {
                    continue;
                }
                EffectSpec x;
                const std::string& target = _lib.targets[static_cast<size_t>(e.target)];
                const size_t slash = target.find('/');
                x.target = target.substr(0, slash);
                x.subModel = slash == std::string::npos ? std::string() : target.substr(slash + 1);
                x.layer = e.layer;
                x.effect = _lib.effects[static_cast<size_t>(e.effect)];
                x.settings = _lib.settings[static_cast<size_t>(e.settings)];
                x.palette = _lib.palettes[static_cast<size_t>(e.palette)];
                x.startMS = a;
                x.endMS = b;
                x.authored = true;
                Refit(x, e.endMS - e.startMS, cut);
                _made.push_back({ static_cast<int>(index), std::move(x) });
            }
        }
        return { Round3(slot.gap * stride / PhraseGap(p)), loops };
    }

    // Its fades last what they lasted, never more than it does now.
    void Refit(EffectSpec& e, int lastedMS, bool cut) const {
        const double ratio = static_cast<double>(e.endMS - e.startMS) / std::max(1, lastedMS);
        for (auto& [key, value] : e.settings) {
            if (key == "T_TEXTCTRL_Fadein" || key == "T_TEXTCTRL_Fadeout") {
                double seconds = std::strtod(value.c_str(), nullptr);
                if (seconds <= 0) {
                    continue;
                }
                if (ratio < 1 && !cut) {
                    seconds *= ratio;
                }
                value = fmt::format("{:.2f}", std::min(seconds, (e.endMS - e.startMS) / 1000.0));
            }
        }
    }

    // One order for the rows of several shows. A row drawn later covers the earlier ones, so the
    // order of two rows matters where they light together, and there their own show's is kept.
    void Order() {
        std::map<std::string, std::map<std::string, double>> over; // over[a][b]: a is drawn before b
        std::set<std::string> rows;
        for (size_t s = 0; s < _show.choices.size(); ++s) {
            const PhraseChoice& c = _show.choices[s];
            if (c.phrase < 0) {
                continue;
            }
            const ShowPhrase& p = _lib.phrases[static_cast<size_t>(c.phrase)];
            const PhraseSource& source = _lib.sources[static_cast<size_t>(p.source)];
            std::map<std::string, size_t> place;
            for (size_t r = 0; r < source.rows.size(); ++r) {
                place.emplace(_lib.targets[static_cast<size_t>(source.rows[r])], r);
            }
            std::set<std::string> here;
            for (const PhraseEffect& e : p.effects) {
                const std::string& t = _lib.targets[static_cast<size_t>(e.target)];
                here.insert(t.substr(0, t.find('/')));
            }
            rows.insert(here.begin(), here.end());
            const double weight = (c.endMS - c.startMS) / 1000.0;
            for (const std::string& a : here) {
                for (const std::string& b : here) {
                    if (a != b && place[a] < place[b]) {
                        over[a][b] += weight;
                    }
                }
            }
        }
        const auto wins = [&](const std::string& a, const std::string& b) {
            const auto it = over.find(a);
            if (it == over.end()) {
                return 0.0;
            }
            const auto at = it->second.find(b);
            return at == it->second.end() ? 0.0 : at->second;
        };
        std::vector<std::pair<double, std::string>> start;
        for (const std::string& r : rows) {
            double balance = 0;
            for (const std::string& o : rows) {
                balance += wins(r, o) - wins(o, r);
            }
            start.push_back({ -balance, r });
        }
        std::sort(start.begin(), start.end());
        for (const auto& [balance, r] : start) {
            _rows.push_back(r);
        }
        // Each row moved to where it breaks the fewest orders, until nothing gets better.
        for (int pass = 0; pass < 12; ++pass) {
            bool moved = false;
            for (size_t i = 0; i < _rows.size(); ++i) {
                double gain = 0, best = 1e-9;
                size_t to = i;
                for (size_t j = i; j-- > 0;) {
                    gain += wins(_rows[i], _rows[j]) - wins(_rows[j], _rows[i]);
                    if (gain > best) {
                        best = gain;
                        to = j;
                    }
                }
                gain = 0;
                for (size_t j = i + 1; j < _rows.size(); ++j) {
                    gain += wins(_rows[j], _rows[i]) - wins(_rows[i], _rows[j]);
                    if (gain > best) {
                        best = gain;
                        to = j;
                    }
                }
                if (to != i) {
                    const std::string r = _rows[i];
                    _rows.erase(_rows.begin() + static_cast<std::ptrdiff_t>(i));
                    _rows.insert(_rows.begin() + static_cast<std::ptrdiff_t>(to), r);
                    moved = true;
                }
            }
            if (!moved) {
                break;
            }
        }
        double kept = 0, all = 0;
        for (size_t i = 0; i < _rows.size(); ++i) {
            for (size_t j = i + 1; j < _rows.size(); ++j) {
                kept += wins(_rows[i], _rows[j]);
                all += wins(_rows[i], _rows[j]) + wins(_rows[j], _rows[i]);
            }
        }
        _show.rowOrderKept = all > 0 ? Round3(kept / all) : 1;
    }

    void Finish() {
        std::map<std::string, std::vector<std::pair<int, int>>> busy;
        for (const PhraseReserve& r : _reserved) {
            busy[r.target].push_back({ r.startMS, r.endMS });
        }
        // The figure's own row is free outside what is kept for a face or a picture.
        std::vector<EffectSpec> out;
        for (auto& [slot, e] : _made) {
            std::vector<std::pair<int, int>> parts = { { e.startMS, e.endMS } };
            if (const auto it = busy.find(e.target); it != busy.end()) {
                for (const auto& [x, y] : it->second) {
                    std::vector<std::pair<int, int>> left;
                    for (const auto& [a, b] : parts) {
                        if (y <= a || x >= b) {
                            left.push_back({ a, b });
                            continue;
                        }
                        if (x > a) {
                            left.push_back({ a, x });
                        }
                        if (y < b) {
                            left.push_back({ y, b });
                        }
                    }
                    parts = std::move(left);
                }
            }
            for (const auto& [a, b] : parts) {
                if (b - a >= 2 * _o.frameMS) {
                    EffectSpec x = e;
                    x.startMS = a;
                    x.endMS = b;
                    out.push_back(std::move(x));
                }
            }
        }
        std::map<std::string, size_t> row;
        for (size_t i = 0; i < _rows.size(); ++i) {
            row.emplace(_rows[i], i);
        }
        std::stable_sort(out.begin(), out.end(), [&](const EffectSpec& a, const EffectSpec& b) {
            return std::tuple(row[a.target], a.subModel, a.layer, a.startMS, a.endMS) < std::tuple(row[b.target], b.subModel, b.layer, b.startMS, b.endMS);
        });
        // On the frame grid two neighbours can come to share a frame: the later one keeps it.
        std::vector<EffectSpec> clean;
        for (EffectSpec& e : out) {
            if (!clean.empty()) {
                EffectSpec& before = clean.back();
                if (before.target == e.target && before.subModel == e.subModel && before.layer == e.layer && before.endMS > e.startMS) {
                    if (e.startMS - before.startMS >= 2 * _o.frameMS) {
                        before.endMS = e.startMS;
                    } else if (e.endMS - before.endMS >= 2 * _o.frameMS) {
                        e.startMS = before.endMS;
                    } else {
                        continue;
                    }
                }
            }
            clean.push_back(std::move(e));
        }
        _show.effects = std::move(clean);
        std::map<int, double> share;
        for (const PhraseChoice& c : _show.choices) {
            if (c.phrase >= 0) {
                share[_lib.phrases[static_cast<size_t>(c.phrase)].source] += c.endMS - c.startMS;
            }
        }
        std::string from;
        for (const auto& [s, ms] : share) {
            from += fmt::format("{}{} {:.0f} s", from.empty() ? "" : ", ", _lib.sources[static_cast<size_t>(s)].id, ms / 1000.0);
        }
        _show.notes.push_back("shows used: " + from);
    }

    const PhraseLibrary& _lib;
    const CompositionPlan& _plan;
    const SongAnalysis& _analysis;
    const std::vector<PhraseReserve>& _reserved;
    const PhraseOptions& _o;
    std::vector<double> _beats;
    std::vector<Slot> _slots;
    std::vector<int> _sources;
    std::map<int, double> _sourceCost;
    std::vector<int> _pool;
    double _fullHouse = 0; // the figures a good moment of the library has lit
    std::set<int> _used;         // the shows the song draws from
    std::map<int, int> _screens; // how often a phrase has filled a screen
    std::vector<std::pair<int, EffectSpec>> _made;
    std::vector<std::string> _rows;
    PhraseShow _show;
};

} // namespace

PhraseShow ComposeFromPhrases(const PhraseLibrary& library, const CompositionPlan& plan, const SongAnalysis& analysis, const std::vector<PhraseReserve>& reserved, const PhraseOptions& options) {
    return Composer(library, plan, analysis, reserved, options).Run();
}

std::string PhraseReport(const PhraseLibrary& library, const PhraseShow& show) {
    std::string out = "Phrases of finished shows played on this song\n\n";
    for (const std::string& n : show.notes) {
        out += n + "\n";
    }
    out += fmt::format("{} effects; rows drawn as in their show where they light together: {:.0f}%\n\n", show.effects.size(), show.rowOrderKept * 100);
    for (const PhraseChoice& c : show.choices) {
        out += fmt::format("{:7.1f}-{:6.1f} s  {:6s} x{} at {:.2f}  {}\n", c.startMS / 1000.0, c.endMS / 1000.0, c.segmentId, c.loops, c.stretch, c.why);
    }
    out += "\nShows of the library\n";
    for (const PhraseSource& s : library.sources) {
        out += fmt::format("{:8s} {:9s} {:5.0f} bpm {:5.0f} effects/min  together {:.2f}  on the beat {:+d} ms ({:.2f})  {}\n", s.id, s.mood, s.bpm, s.effectsPerMinute, s.sharedStarts, s.beatShiftMS, s.beatAgreement,
                           s.name);
    }
    return out;
}

// ---------------------------------------------------------------------------- the file

std::string ToJson(const PhraseLibrary& l) {
    json root;
    root["kind"] = "composer-phrases";
    root["schemaVersion"] = l.schemaVersion;
    root["layoutFingerprint"] = l.layoutFingerprint;
    root["targets"] = l.targets;
    root["effects"] = l.effects;
    root["palettes"] = l.palettes;
    json settings = json::array();
    for (const EffectSettings& s : l.settings) {
        json one = json::array();
        for (const auto& [k, v] : s) {
            one.push_back(k);
            one.push_back(v);
        }
        settings.push_back(std::move(one));
    }
    root["settings"] = std::move(settings);
    json sources = json::array();
    for (const PhraseSource& s : l.sources) {
        sources.push_back({ { "id", s.id }, { "name", s.name }, { "sequenceHash", s.sequenceHash }, { "durationMS", s.durationMS }, { "bpm", s.bpm }, { "beatShiftMS", s.beatShiftMS }, { "beatAgreement", s.beatAgreement }, { "effectsPerMinute", s.effectsPerMinute }, { "sharedStarts", s.sharedStarts }, { "loudness", s.loudness }, { "bass", s.bass }, { "mood", s.mood }, { "rows", s.rows } });
    }
    root["sources"] = std::move(sources);
    json phrases = json::array();
    for (const ShowPhrase& p : l.phrases) {
        json effects = json::array();
        for (const PhraseEffect& e : p.effects) {
            effects.push_back({ e.target, e.layer, e.effect, e.settings, e.palette, e.startMS, e.endMS, static_cast<int>(e.anchor) });
        }
        json holes = json::array();
        for (const PhraseHole& h : p.holes) {
            holes.push_back({ h.target, h.startMS, h.endMS });
        }
        phrases.push_back({ { "holes", std::move(holes) }, { "source", p.source }, { "index", p.index }, { "startMS", p.startMS }, { "endMS", p.endMS }, { "beats", p.beats }, { "energy", p.energy }, { "trend", p.trend }, { "vocals", p.vocals }, { "figures", p.figures }, { "lit", p.lit }, { "section", p.section }, { "effects", std::move(effects) } });
    }
    root["phrases"] = std::move(phrases);
    return root.dump();
}

bool FromJson(const std::string& text, PhraseLibrary& library, std::string& error) {
    const json root = json::parse(text, nullptr, false);
    PhraseLibrary l;
    try {
        if (root.is_discarded() || !root.is_object() || root.value("kind", std::string()) != "composer-phrases") {
            error = "not a phrase library";
            return false;
        }
        if (root.at("schemaVersion").get<int>() > PHRASE_LIBRARY_SCHEMA_VERSION) {
            error = "written by a newer version";
            return false;
        }
        l.schemaVersion = root.at("schemaVersion").get<int>();
        l.layoutFingerprint = root.value("layoutFingerprint", std::string());
        l.targets = root.at("targets").get<std::vector<std::string>>();
        l.effects = root.at("effects").get<std::vector<std::string>>();
        l.palettes = root.at("palettes").get<std::vector<std::string>>();
        for (const json& one : root.at("settings")) {
            EffectSettings s;
            for (size_t i = 0; i + 1 < one.size(); i += 2) {
                s.emplace_back(one[i].get<std::string>(), one[i + 1].get<std::string>());
            }
            l.settings.push_back(std::move(s));
        }
        const auto in = [](int i, size_t size) { return i >= 0 && static_cast<size_t>(i) < size; };
        for (const json& j : root.at("sources")) {
            PhraseSource s;
            s.id = j.at("id").get<std::string>();
            s.name = j.value("name", std::string());
            s.sequenceHash = j.value("sequenceHash", std::string());
            s.durationMS = j.value("durationMS", 0);
            s.bpm = j.value("bpm", 120.0);
            s.beatShiftMS = j.value("beatShiftMS", 0);
            s.beatAgreement = j.value("beatAgreement", 0.0);
            s.effectsPerMinute = j.value("effectsPerMinute", 0.0);
            s.sharedStarts = j.value("sharedStarts", 0.0);
            s.loudness = j.value("loudness", 0.0);
            s.bass = j.value("bass", 0.0);
            s.mood = j.value("mood", std::string());
            s.rows = j.at("rows").get<std::vector<int>>();
            if (!std::all_of(s.rows.begin(), s.rows.end(), [&](int r) { return in(r, l.targets.size()); })) {
                error = "a row that is not in the library: " + s.id;
                return false;
            }
            l.sources.push_back(std::move(s));
        }
        for (const json& j : root.at("phrases")) {
            ShowPhrase p;
            p.source = j.at("source").get<int>();
            p.index = j.at("index").get<int>();
            p.startMS = j.at("startMS").get<int>();
            p.endMS = j.at("endMS").get<int>();
            p.beats = j.at("beats").get<std::vector<int>>();
            p.energy = j.value("energy", 0.0);
            p.trend = j.value("trend", 0.0);
            p.vocals = j.value("vocals", 0.0);
            p.figures = j.value("figures", 0);
            p.lit = j.value("lit", -1.0);
            p.section = j.value("section", std::string());
            if (!in(p.source, l.sources.size()) || p.beats.empty() || p.beats.front() != 0 || p.endMS <= p.startMS) {
                error = "a phrase that cannot be played";
                return false;
            }
            for (const json& e : j.at("effects")) {
                PhraseEffect x;
                x.target = e.at(0).get<int>();
                x.layer = e.at(1).get<int>();
                x.effect = e.at(2).get<int>();
                x.settings = e.at(3).get<int>();
                x.palette = e.at(4).get<int>();
                x.startMS = e.at(5).get<int>();
                x.endMS = e.at(6).get<int>();
                x.anchor = e.size() > 7 ? static_cast<PhraseAnchor>(std::clamp(e.at(7).get<int>(), 0, 5)) : PhraseAnchor::Loose;
                if (!in(x.target, l.targets.size()) || !in(x.effect, l.effects.size()) || !in(x.settings, l.settings.size()) || !in(x.palette, l.palettes.size()) || x.layer < 0 || x.startMS < 0 || x.endMS <= x.startMS) {
                    error = "an effect that is not in the library";
                    return false;
                }
                p.effects.push_back(x);
            }
            for (const json& h : j.value("holes", json::array())) {
                const PhraseHole x{ h.at(0).get<int>(), h.at(1).get<int>(), h.at(2).get<int>() };
                if (!in(x.target, l.targets.size())) {
                    error = "a screen that is not in the library";
                    return false;
                }
                p.holes.push_back(x);
            }
            l.phrases.push_back(std::move(p));
        }
    } catch (const json::exception& e) {
        error = e.what();
        return false;
    }
    library = std::move(l);
    return true;
}

} // namespace composer
