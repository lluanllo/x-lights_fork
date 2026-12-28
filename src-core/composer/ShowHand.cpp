#include "composer/ShowHand.h"

#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <tuple>

namespace composer {

namespace {

// In lively shows of a person's the gestures come every 450 to 825 ms, in calm ones every 1.5 to
// 3 seconds, whatever their songs count as a beat; what is faster is a drum, not a pulse.
struct PaceRule {
    double everyMS;     // the pulse aimed at
    double fastestMS;   // no pulse is quicker
    double hitGapMS;    // nor are two drums answered closer together
    double movers[2];   // figures that move, in the weakest scene and in the strongest
    double beds[2];     // figures that hold the light
};

const PaceRule& RuleOf(Pace p) {
    static const PaceRule CALM{ 2200, 1000, 900, { 1, 3 }, { 9, 16 } };
    static const PaceRule MEDIUM{ 1050, 480, 420, { 3, 8 }, { 8, 13 } };
    static const PaceRule LIVELY{ 600, 330, 230, { 6, 13 }, { 4, 8 } };
    return p == Pace::Calm ? CALM : p == Pace::Lively ? LIVELY : MEDIUM;
}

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

double Middle(std::vector<double> v) {
    if (v.empty()) {
        return 0;
    }
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

double GapOf(const std::vector<int>& t) {
    std::vector<double> g;
    for (size_t i = 1; i < t.size(); ++i) {
        g.push_back(t[i] - t[i - 1]);
    }
    return Middle(std::move(g));
}

std::string FigureOf(const std::string& target) {
    return target.substr(0, target.find('/'));
}

const std::string* Setting(const EffectSettings& s, const std::string& key) {
    for (const auto& [k, v] : s) {
        if (k == key) {
            return &v;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------- colours

struct Hsv {
    double h = 0, s = 0, v = 0;
};

Hsv ToHsv(unsigned rgb) {
    const double r = ((rgb >> 16) & 255) / 255.0, g = ((rgb >> 8) & 255) / 255.0, b = (rgb & 255) / 255.0;
    const double top = std::max({ r, g, b }), low = std::min({ r, g, b }), d = top - low;
    Hsv c;
    c.v = top;
    c.s = top > 0 ? d / top : 0;
    if (d > 0) {
        c.h = top == r ? 60 * std::fmod((g - b) / d + 6, 6.0) : top == g ? 60 * ((b - r) / d + 2) : 60 * ((r - g) / d + 4);
    }
    return c;
}

unsigned ToRgb(const Hsv& c) {
    const double x = c.v * c.s, h = c.h / 60, y = x * (1 - std::abs(std::fmod(h, 2.0) - 1)), m = c.v - x;
    double r = 0, g = 0, b = 0;
    switch (static_cast<int>(h) % 6) {
    case 0: r = x, g = y; break;
    case 1: r = y, g = x; break;
    case 2: g = x, b = y; break;
    case 3: g = y, b = x; break;
    case 4: r = y, b = x; break;
    default: r = x, b = y; break;
    }
    const auto byte = [&](double v) { return static_cast<unsigned>(std::lround(std::clamp((v + m) * 255, 0.0, 255.0))); };
    return byte(r) << 16 | byte(g) << 8 | byte(b);
}

bool Neutral(const Hsv& c) {
    return c.s < 0.25 || c.v < 0.12;
}

double HueApart(double a, double b) {
    const double d = std::fmod(std::abs(a - b), 360.0);
    return std::min(d, 360 - d);
}

// Where the hex colours of a palette's text are, one group for each button in use.
struct PaletteColour {
    size_t at = 0; // of the first digit
    unsigned rgb = 0;
};

std::vector<PaletteColour> ColoursInUse(const std::string& palette) {
    std::array<bool, 9> on{};
    for (int i = 1; i <= 8; ++i) {
        on[static_cast<size_t>(i)] = palette.find(fmt::format("C_CHECKBOX_Palette{}=1", i)) != std::string::npos;
    }
    std::vector<PaletteColour> out;
    for (int i = 1; i <= 8; ++i) {
        const std::string key = fmt::format("C_BUTTON_Palette{}=", i);
        const size_t from = palette.find(key);
        if (!on[static_cast<size_t>(i)] || from == std::string::npos) {
            continue;
        }
        const size_t end = std::min(palette.size(), palette.find(",C_", from));
        for (size_t p = palette.find('#', from); p != std::string::npos && p + 7 <= end; p = palette.find('#', p + 1)) {
            const std::string hex = palette.substr(p + 1, 6);
            if (hex.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
                out.push_back({ p + 1, static_cast<unsigned>(std::strtoul(hex.c_str(), nullptr, 16)) });
            }
        }
    }
    return out;
}

using Scheme = std::vector<unsigned>; // one to three colours, the first the main one

// The same gesture in the scene's colours: what is already one of them stays, whites and
// blacks too, and every other colour becomes one of the scene's, with its own light.
std::string Recolour(std::string palette, const Scheme& scheme) {
    if (scheme.empty()) {
        return palette;
    }
    std::vector<double> seen;
    for (const PaletteColour& c : ColoursInUse(palette)) {
        const Hsv is = ToHsv(c.rgb);
        if (Neutral(is) || std::any_of(scheme.begin(), scheme.end(), [&](unsigned s) { return HueApart(ToHsv(s).h, is.h) <= 25; })) {
            continue;
        }
        size_t which = 0;
        while (which < seen.size() && HueApart(seen[which], is.h) > 12) {
            ++which;
        }
        if (which == seen.size()) {
            seen.push_back(is.h);
        }
        Hsv to = ToHsv(scheme[which % scheme.size()]);
        to.v = std::max(is.v, 0.35);
        to.s = std::max(to.s * 0.8, is.s);
        palette.replace(c.at, 6, fmt::format("{:06X}", ToRgb(to)));
    }
    return palette;
}

// ---------------------------------------------------------------------------- the words

struct LookTurn {
    int settings = 0;
    int palette = 0;
};

struct LookLayer {
    int layer = 0;
    int effect = 0;
    std::vector<LookTurn> turns; // what changes each time it comes back, in order
    double everyMS = 0;          // 0: it came once
    double lastsMS = 0;
    double legato = 1; // how much of the gap to the next one it fills
};

struct Gesture {
    int target = 0;
    int source = 0;
    std::vector<LookLayer> layers; // the first is the one that counts
    PhraseAnchor anchor = PhraseAnchor::Loose;
    double seconds = 0; // it was on in the shows
    double energy = 0;
    bool moves = false; // it comes back within two and a half seconds
    std::vector<int> leaves;
    std::string id;
};

struct Was { // an effect of a show, on the show's own clock
    int a = 0, b = 0, effect = 0, settings = 0, palette = 0;
    double energy = 0;
    PhraseAnchor anchor = PhraseAnchor::Loose;
};

struct RunOf {
    int layer = 0;
    std::vector<Was> events;
    bool used = false;

    [[nodiscard]] int From() const { return events.front().a; }
    [[nodiscard]] int To() const { return events.back().b; }
};

constexpr double MOVES_WITHIN_MS = 2500;

std::vector<RunOf> RunsOf(std::map<int, std::vector<Was>>& byLayer) {
    std::vector<RunOf> out;
    for (auto& [layer, list] : byLayer) {
        std::sort(list.begin(), list.end(), [](const Was& x, const Was& y) { return std::tie(x.a, x.b) < std::tie(y.a, y.b); });
        std::vector<Was> whole; // what the end of a phrase cut in two
        for (const Was& w : list) {
            if (!whole.empty() && std::abs(w.a - whole.back().b) <= 1 && w.anchor == PhraseAnchor::Loose && w.effect == whole.back().effect && w.settings == whole.back().settings && w.palette == whole.back().palette) {
                whole.back().b = w.b;
            } else {
                whole.push_back(w);
            }
        }
        RunOf run{ layer, {}, false };
        std::vector<double> gaps;
        for (const Was& w : whole) {
            if (!run.events.empty()) {
                const Was& before = run.events.back();
                const double gap = w.a - before.a;
                const double usual = gaps.size() > 1 ? Middle(gaps) : gap;
                if (w.effect != before.effect || gap > std::max(2.2 * usual, 1200.0) || gap > 9000) {
                    out.push_back(run);
                    run.events.clear();
                    gaps.clear();
                } else {
                    gaps.push_back(gap);
                }
            }
            run.events.push_back(w);
        }
        if (!run.events.empty()) {
            out.push_back(run);
        }
    }
    return out;
}

LookLayer LayerOf(const RunOf& run) {
    LookLayer l;
    l.layer = run.layer;
    l.effect = run.events.front().effect;
    std::vector<double> gaps, lasts, fills;
    for (size_t i = 0; i < run.events.size(); ++i) {
        const Was& w = run.events[i];
        lasts.push_back(w.b - w.a);
        if (i + 1 < run.events.size()) {
            const double gap = std::max(1, run.events[i + 1].a - w.a);
            gaps.push_back(gap);
            fills.push_back(std::min(1.0, (w.b - w.a) / gap));
        }
    }
    l.everyMS = Middle(gaps);
    l.lastsMS = Middle(lasts);
    l.legato = fills.empty() ? 1 : Middle(fills);
    // The shortest order that keeps coming back; without one, its first turn alone is kept.
    std::vector<LookTurn> all;
    for (const Was& w : run.events) {
        all.push_back({ w.settings, w.palette });
    }
    const auto same = [](const LookTurn& x, const LookTurn& y) { return x.settings == y.settings && x.palette == y.palette; };
    size_t length = 1;
    for (size_t k = 1; k <= 8 && k * 2 <= all.size(); ++k) {
        size_t agree = 0;
        for (size_t i = k; i < all.size(); ++i) {
            agree += same(all[i], all[i - k]) ? 1 : 0;
        }
        if (static_cast<double>(agree) >= 0.8 * static_cast<double>(all.size() - k)) {
            length = k;
            break;
        }
        length = std::min<size_t>(4, all.size());
    }
    l.turns.assign(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(std::min(length, all.size())));
    return l;
}

// ---------------------------------------------------------------------------- the song's clock

struct Clock {
    std::vector<int> beats;
    std::vector<int> bars;
    int perBar = 4;
    double beatMS = 500;
    double barMS = 2000;
};

Clock ClockOf(const SongAnalysis& analysis) {
    Clock c;
    std::vector<int> down;
    for (const MusicalEvent& e : analysis.events) {
        if (e.type == MusicalEventType::Beat && (c.beats.empty() || e.timeMS > c.beats.back() + 60)) {
            c.beats.push_back(e.timeMS);
        } else if (e.type == MusicalEventType::Downbeat && (down.empty() || e.timeMS > down.back() + 60)) {
            down.push_back(e.timeMS);
        }
    }
    if (c.beats.size() < 8) {
        c.beats.clear();
        for (int t = 0; t < analysis.durationMS; t += 500) {
            c.beats.push_back(t);
        }
        down.clear();
    }
    c.beatMS = std::max(100.0, GapOf(c.beats));
    // Where no beat was heard the pulse goes on: at both ends, and in the holes.
    std::vector<int> full;
    for (double t = c.beats.front() - c.beatMS; t > 0; t -= c.beatMS) {
        full.push_back(static_cast<int>(std::lround(t)));
    }
    std::reverse(full.begin(), full.end());
    for (size_t i = 0; i < c.beats.size(); ++i) {
        full.push_back(c.beats[i]);
        const double end = i + 1 < c.beats.size() ? c.beats[i + 1] : analysis.durationMS + c.beatMS;
        const int parts = static_cast<int>(std::lround((end - c.beats[i]) / c.beatMS));
        for (int k = 1; k < parts; ++k) {
            full.push_back(static_cast<int>(std::lround(c.beats[i] + (end - c.beats[i]) * k / parts)));
        }
    }
    c.beats = std::move(full);
    c.perBar = analysis.beatsPerBar >= 2 ? analysis.beatsPerBar : 4;
    const auto indexOf = [&](int t) {
        const auto it = std::lower_bound(c.beats.begin(), c.beats.end(), t);
        size_t i = static_cast<size_t>(std::min<std::ptrdiff_t>(it - c.beats.begin(), static_cast<std::ptrdiff_t>(c.beats.size()) - 1));
        return i > 0 && std::abs(c.beats[i - 1] - t) < std::abs(c.beats[i] - t) ? i - 1 : i;
    };
    std::set<size_t> first;
    const size_t per = static_cast<size_t>(c.perBar);
    if (down.empty()) {
        for (size_t i = 0; i < c.beats.size(); i += per) {
            first.insert(i);
        }
    } else {
        for (size_t i = indexOf(down.front()); i >= per;) {
            first.insert(i -= per);
        }
        for (size_t d = 0; d < down.size(); ++d) {
            const size_t at = indexOf(down[d]);
            const size_t next = d + 1 < down.size() ? indexOf(down[d + 1]) : c.beats.size() + per;
            for (size_t i = at; i < std::min(next, c.beats.size()) && (i == at || i + per / 2 < next); i += per) {
                first.insert(i);
            }
        }
    }
    for (size_t i : first) {
        c.bars.push_back(c.beats[i]);
    }
    c.barMS = c.bars.size() > 2 ? GapOf(c.bars) : c.beatMS * c.perBar;
    return c;
}

// ---------------------------------------------------------------------------- building

class Hand {
public:
    Hand(const PhraseLibrary& library, const ModelCapabilities& layout, const CompositionPlan& plan, const SongAnalysis& analysis, const MusicEar& ear, const std::vector<int>& lines, const std::vector<PhraseReserve>& reserved, const HandOptions& options) :
        _lib(library), _layout(layout), _plan(plan), _analysis(analysis), _ear(ear), _lines(lines), _reserved(reserved), _o(options) {}

    HandShow Run() {
        _clock = ClockOf(_analysis);
        _pace = _ear.pace;
        if (!_o.pace.empty() && _o.pace != "auto") {
            PaceFromId(_o.pace, _pace);
        }
        Hear();
        Learn();
        _show.gestures = static_cast<int>(_words.size());
        if (_words.empty()) {
            return std::move(_show);
        }
        Scenes();
        for (size_t i = 0; i < _show.scenes.size(); ++i) {
            Build(i);
        }
        Finish();
        return std::move(_show);
    }

private:
    struct Chosen {
        size_t word = 0;
        std::string role;
        std::string on;
        int phase = 0;
    };

    // The attacks each kind of part answers to.
    void Hear() {
        for (const EarHit& h : _ear.drums) {
            if (h.strength < 0.25) {
                continue;
            }
            _drums.push_back(h.timeMS);
            (h.drum == DrumKind::Kick ? _kicks : h.drum == DrumKind::Snare ? _snares : _cymbals).push_back(h.timeMS);
        }
        for (const EarHit& h : _ear.notes) {
            _notes.push_back(h.timeMS);
        }
        if (!_ear.HasStems()) {
            for (const MusicalEvent& e : _analysis.events) {
                if (e.type == MusicalEventType::Onset && e.intensity >= 0.5) {
                    _drums.push_back(e.timeMS);
                }
            }
        }
        _lines2 = _lines;
        std::sort(_lines2.begin(), _lines2.end());
    }

    void Learn() {
        std::map<std::string, int> leaf;
        const auto leavesOf = [&](const std::string& target) {
            std::vector<int> out;
            const auto add = [&](const std::string& name) { out.push_back(leaf.emplace(name, static_cast<int>(leaf.size())).first->second); };
            const TargetInfo* t = _layout.Find(FigureOf(target));
            if (t != nullptr && t->type == TargetType::Group) {
                for (const std::string& m : t->flatModels) {
                    add(FigureOf(m));
                }
            } else if (t != nullptr) {
                add(t->name);
            }
            std::sort(out.begin(), out.end());
            out.erase(std::unique(out.begin(), out.end()), out.end());
            return out;
        };
        std::map<std::pair<int, int>, std::map<int, std::vector<Was>>> rows; // source, target -> layer
        for (const ShowPhrase& p : _lib.phrases) {
            const std::string& id = _lib.sources[static_cast<size_t>(p.source)].id;
            if ((!_o.only.empty() && !_o.only.contains(id)) || _o.without.contains(id)) {
                continue;
            }
            for (const PhraseEffect& e : p.effects) {
                if (_lib.effects[static_cast<size_t>(e.effect)] == "Off") {
                    continue;
                }
                rows[{ p.source, e.target }][e.layer].push_back({ p.startMS + e.startMS, p.startMS + e.endMS, e.effect, e.settings, e.palette, std::max(0.0, p.energy), e.anchor });
            }
        }
        std::map<std::string, size_t> known;
        for (auto& [key, layers] : rows) {
            const std::string figure = FigureOf(_lib.targets[static_cast<size_t>(key.second)]);
            const std::vector<int> leaves = leavesOf(figure);
            if (leaves.empty() || _layout.LightsExcluded(figure)) {
                continue;
            }
            std::vector<RunOf> runs = RunsOf(layers);
            std::vector<size_t> order(runs.size());
            for (size_t i = 0; i < order.size(); ++i) {
                order[i] = i;
            }
            std::stable_sort(order.begin(), order.end(), [&](size_t x, size_t y) { return runs[x].events.size() > runs[y].events.size(); });
            for (size_t i : order) {
                RunOf& r = runs[i];
                if (r.used) {
                    continue;
                }
                r.used = true;
                Gesture g;
                g.source = key.first;
                g.target = key.second;
                g.leaves = leaves;
                g.layers.push_back(LayerOf(r));
                std::map<PhraseAnchor, int> votes;
                for (const Was& w : r.events) {
                    g.seconds += (w.b - w.a) / 1000.0;
                    g.energy += w.energy / static_cast<double>(r.events.size());
                    ++votes[w.anchor];
                }
                for (const auto& [anchor, n] : votes) {
                    if (n * 10 >= static_cast<int>(r.events.size()) * 6) {
                        g.anchor = anchor;
                    }
                }
                std::set<int> has = { r.layer };
                for (RunOf& q : runs) {
                    const double both = std::min(q.To(), r.To()) - std::max(q.From(), r.From());
                    if (!has.contains(q.layer) && both >= 0.7 * (r.To() - r.From()) && has.size() < 4) {
                        has.insert(q.layer);
                        g.layers.push_back(LayerOf(q));
                        q.used = true;
                    }
                }
                if (!Stands(g)) {
                    continue;
                }
                const LookLayer& main = g.layers.front();
                g.moves = r.events.size() >= 3 && main.everyMS < MOVES_WITHIN_MS;
                // A single flash says nothing: it is neither a pulse nor a light to hold.
                if (!g.moves && main.lastsMS < 1500) {
                    continue;
                }
                g.id = fmt::format("{}|{}|{}|{}", g.target, main.effect, main.turns.front().settings, g.moves);
                const auto [it, fresh] = known.emplace(g.id, _words.size());
                if (fresh) {
                    _words.push_back(std::move(g));
                } else {
                    _words[it->second].seconds += g.seconds;
                }
            }
        }
        std::set<int> all;
        for (const Gesture& g : _words) {
            all.insert(g.leaves.begin(), g.leaves.end());
        }
        _figures = all.size();
        _leafCount = leaf.size();
        for (const PhraseReserve& r : _o.off) {
            for (int l : leavesOf(r.target)) {
                if (static_cast<size_t>(l) < _leafCount) {
                    _off[l].push_back({ r.startMS, r.endMS });
                }
            }
        }
        for (const PhraseReserve& r : _reserved) {
            if (const auto it = leaf.find(r.target); it != leaf.end()) {
                _kept[it->second].push_back({ r.startMS, r.endMS });
            }
        }
    }

    // A layer that only masks or reveals another shows nothing by itself.
    [[nodiscard]] bool Stands(const Gesture& g) const {
        if (g.layers.size() > 1) {
            return true;
        }
        const std::string* method = Setting(_lib.settings[static_cast<size_t>(g.layers.front().turns.front().settings)], "T_CHOICE_LayerMethod");
        return method == nullptr || (method->find("ask") == std::string::npos && method->find("eveal") == std::string::npos);
    }

    static int CountIn(const std::vector<int>& t, int from, int to) {
        return static_cast<int>(std::lower_bound(t.begin(), t.end(), to) - std::lower_bound(t.begin(), t.end(), from));
    }

    void Scenes() {
        const auto barNear = [&](int t) {
            const auto it = std::lower_bound(_clock.bars.begin(), _clock.bars.end(), t);
            int best = it == _clock.bars.end() ? _clock.bars.back() : *it;
            if (it != _clock.bars.begin() && std::abs(*(it - 1) - t) <= std::abs(best - t)) {
                best = *(it - 1);
            }
            return best;
        };
        const int end = _analysis.musicEndMS > 0 ? _analysis.musicEndMS : _analysis.durationMS;
        const int begin = std::max(0, _analysis.musicStartMS);
        const int block = _clock.barMS * 8 <= 15500 ? 8 : 4;
        int at = begin;
        for (size_t i = 0; i < _plan.segments.size(); ++i) {
            const PlanSegment& s = _plan.segments[i];
            const bool last = i + 1 == _plan.segments.size();
            const int to = last ? end : std::min(end, barNear(s.endMS));
            if (to - at < _clock.barMS * 2.5) {
                // Too short to be a scene: it goes with the next one, or at the end with the one before.
                if (last && to > at && !_show.scenes.empty()) {
                    HandScene& before = _show.scenes.back();
                    before.endMS = to;
                    before.bars = CountIn(_clock.bars, before.startMS - 60, to - 60);
                }
                continue;
            }
            std::vector<int> inside;
            for (int b : _clock.bars) {
                if (b > at + _clock.barMS * 0.5 && b < to - _clock.barMS * 0.5) {
                    inside.push_back(b);
                }
            }
            const int bars = static_cast<int>(inside.size()) + 1;
            const int pieces = std::max(1, static_cast<int>(std::lround(static_cast<double>(bars) / block)));
            int from = at;
            for (int k = 1; k <= pieces; ++k) {
                // Whole blocks first; what is left over goes to the last one.
                const size_t cut = static_cast<size_t>(k) * static_cast<size_t>(block);
                const int till = k == pieces || cut > inside.size() ? to : inside[cut - 1];
                HandScene h;
                h.segmentId = s.id;
                h.section = s.repeatGroup >= 0 ? fmt::format("{}:{}", s.sectionKind, s.repeatGroup) : s.sectionKind + ":" + s.id.substr(0, s.id.find('.'));
                h.startMS = from;
                h.endMS = till;
                h.bars = CountIn(_clock.bars, from - 60, till - 60);
                _show.scenes.push_back(h);
                from = till;
                if (till == to) {
                    break;
                }
            }
            at = to;
        }
        // How strong each scene is among the others: loudness and drums together.
        std::vector<double> loud, drums;
        for (const HandScene& h : _show.scenes) {
            double sum = 0;
            int n = 0;
            for (const EnergyPoint& p : _analysis.energy) {
                if (p.timeMS >= h.startMS && p.timeMS < h.endMS) {
                    sum += p.intensity;
                    ++n;
                }
            }
            loud.push_back(n > 0 ? sum / n : 0);
            drums.push_back(CountIn(_drums, h.startMS, h.endMS) * 1000.0 / std::max(1, h.endMS - h.startMS));
        }
        const auto rank = [](const std::vector<double>& v, size_t i) {
            double below = 0;
            for (double x : v) {
                below += x < v[i] - 1e-9 ? 1 : x <= v[i] + 1e-9 ? 0.5 : 0;
            }
            return below / static_cast<double>(v.size());
        };
        const double usual = Middle(drums);
        for (size_t i = 0; i < _show.scenes.size(); ++i) {
            HandScene& h = _show.scenes[i];
            h.energy = std::round((_drums.empty() ? rank(loud, i) : 0.65 * rank(loud, i) + 0.35 * rank(drums, i)) * 100) / 100;
            h.pace = _pace;
            // The drums stop, or the singer is left alone: the lights slow down with them.
            if (_pace == Pace::Lively && usual > 0 && drums[i] < 0.45 * usual) {
                h.pace = h.energy < 0.3 ? Pace::Calm : Pace::Medium;
            } else if (_pace == Pace::Medium && usual > 0 && drums[i] < 0.35 * usual && h.energy < 0.35) {
                h.pace = Pace::Calm;
            }
        }
        for (size_t i = 0; i + 1 < _show.scenes.size(); ++i) {
            _show.scenes[i].rising = _show.scenes[i + 1].energy >= _show.scenes[i].energy + 0.18 && _show.scenes[i].pace != Pace::Calm;
        }
    }

    // The colours of a moment of a show that was about as strong, for every scene of a section.
    Scheme ColoursFor(const HandScene& h) {
        if (const auto it = _schemes.find(h.section); it != _schemes.end()) {
            return it->second;
        }
        const char* mood = h.pace == Pace::Calm ? "calm" : h.pace == Pace::Lively ? "lively" : "harmonic";
        double best = -1e9;
        Scheme out;
        for (size_t p = 0; p < _lib.phrases.size(); ++p) {
            const ShowPhrase& phrase = _lib.phrases[p];
            const PhraseSource& source = _lib.sources[static_cast<size_t>(phrase.source)];
            if ((!_o.only.empty() && !_o.only.contains(source.id)) || _o.without.contains(source.id)) {
                continue;
            }
            std::map<int, std::pair<double, unsigned>> hues; // by thirty degrees
            double coloured = 0;
            for (const PhraseEffect& e : phrase.effects) {
                const auto colours = ColoursInUse(_lib.palettes[static_cast<size_t>(e.palette)]);
                for (const PaletteColour& c : colours) {
                    const Hsv v = ToHsv(c.rgb);
                    if (!Neutral(v)) {
                        const double w = (e.endMS - e.startMS) / 1000.0 / static_cast<double>(colours.size());
                        auto& slot = hues[static_cast<int>(v.h + 15) % 360 / 30];
                        slot.first += w;
                        slot.second = v.s * v.v > 0.5 || slot.second == 0 ? c.rgb : slot.second;
                        coloured += w;
                    }
                }
            }
            if (coloured < 8) {
                continue;
            }
            std::vector<std::pair<double, unsigned>> top;
            for (const auto& [hue, slot] : hues) {
                top.push_back(slot);
            }
            std::sort(top.begin(), top.end(), [](const auto& x, const auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
            Scheme s;
            double told = 0;
            for (const auto& [w, rgb] : top) {
                if (s.size() < 3 && (s.empty() || w >= 0.12 * coloured)) {
                    s.push_back(rgb);
                    told += w;
                }
            }
            double score = 0.8 * told / coloured - 0.8 * std::abs(phrase.energy - h.energy) + (source.mood == mood ? 0.35 : 0.0) + 0.8 * Unit(_o.seed, fmt::format("scheme|{}|{}", h.section, p));
            for (const auto& [section, used] : _schemes) {
                // Two parts of the song are told apart by their colours too.
                double apart = 0;
                for (unsigned c : s) {
                    double nearest = 180;
                    for (unsigned u : used) {
                        nearest = std::min(nearest, HueApart(ToHsv(c).h, ToHsv(u).h));
                    }
                    apart += nearest > 25 ? 1.0 / static_cast<double>(s.size()) : 0;
                }
                score -= (section == _before ? 0.9 : 0.25) * (1 - apart);
            }
            if (score > best) {
                best = score;
                out = s;
            }
        }
        _schemes[h.section] = out;
        return out;
    }

    struct Level {
        const char* name;
        double periodMS;
    };

    [[nodiscard]] std::vector<Level> Levels() const {
        std::vector<Level> l = { { "half-beat", _clock.beatMS / 2 }, { "beat", _clock.beatMS } };
        if (_clock.perBar % 2 == 0 && _clock.perBar > 2) {
            l.push_back({ "2 beats", _clock.beatMS * 2 });
        }
        l.push_back({ "bar", _clock.barMS });
        l.push_back({ "2 bars", _clock.barMS * 2 });
        l.push_back({ "4 bars", _clock.barMS * 4 });
        return l;
    }

    [[nodiscard]] Level LevelFor(double wantedMS, double fastestMS) const {
        Level best{ "bar", _clock.barMS };
        double off = 1e9;
        for (const Level& l : Levels()) {
            const double d = std::abs(std::log2(l.periodMS / wantedMS));
            if (l.periodMS >= fastestMS && d < off) {
                off = d;
                best = l;
            }
        }
        return best;
    }

    [[nodiscard]] double PeriodOf(const std::string& on, const HandScene& h) const {
        for (const Level& l : Levels()) {
            if (on == l.name) {
                return l.periodMS;
            }
        }
        const std::vector<int> t = EventsOf(on, 0, h);
        return t.size() > 1 ? GapOf(t) : h.endMS - h.startMS;
    }

    // The instants of the scene a part answers to.
    [[nodiscard]] std::vector<int> EventsOf(const std::string& on, int phase, const HandScene& h) const {
        std::vector<int> out;
        const int from = h.startMS, to = h.endMS;
        const auto within = [&](const std::vector<int>& t, double gap) {
            for (int x : t) {
                if (x >= from - 30 && x < to - 60 && (out.empty() || x - out.back() >= gap)) {
                    out.push_back(std::max(from, x));
                }
            }
        };
        const double gap = RuleOf(h.pace).hitGapMS;
        if (on == "kick") {
            within(_kicks, gap);
        } else if (on == "snare") {
            within(_snares, gap);
        } else if (on == "cymbal") {
            within(_cymbals, gap);
        } else if (on == "drums") {
            within(_drums, gap);
        } else if (on == "notes") {
            within(_notes, gap);
        } else if (on == "lines") {
            within(_lines2, 1200);
        } else if (on == "half-beat" || on == "beat" || on == "2 beats") {
            const auto first = std::lower_bound(_clock.beats.begin(), _clock.beats.end(), from - 60);
            int inBar = 0;
            for (auto it = first; it != _clock.beats.end() && *it < to - 60; ++it) {
                inBar = std::binary_search(_clock.bars.begin(), _clock.bars.end(), *it) ? 0 : inBar + 1;
                if (on == "2 beats" && inBar % 2 != phase % 2) {
                    continue;
                }
                out.push_back(std::max(from, *it));
                if (on == "half-beat" && it + 1 != _clock.beats.end() && (*it + *(it + 1)) / 2 < to - 60) {
                    out.push_back((*it + *(it + 1)) / 2);
                }
            }
        } else {
            const int step = on == "4 bars" ? 4 : on == "2 bars" ? 2 : 1;
            int k = 0;
            for (int b : _clock.bars) {
                if (b >= from - 60 && b < to - 60) {
                    if ((k + phase) % step == 0 || out.empty()) {
                        out.push_back(std::max(from, b));
                    }
                    ++k;
                }
            }
            if (out.empty() || out.front() > from + _clock.barMS * 0.5) {
                out.insert(out.begin(), from);
            }
        }
        return out;
    }

    [[nodiscard]] bool MustRest(int leaf, const HandScene& h) const {
        const auto it = _off.find(leaf);
        return it != _off.end() && std::any_of(it->second.begin(), it->second.end(), [&](const auto& s) { return s.first < h.endMS && s.second > h.startMS; });
    }

    [[nodiscard]] bool Sings(int leaf, const HandScene& h) const {
        const auto it = _kept.find(leaf);
        if (it == _kept.end()) {
            return false;
        }
        double busy = 0;
        for (const auto& [a, b] : it->second) {
            busy += std::max(0, std::min(b, h.endMS) - std::max(a, h.startMS));
        }
        return busy > 0.6 * (h.endMS - h.startMS);
    }

    // How well a gesture suits a part of the scene.
    [[nodiscard]] double Fit(const Gesture& g, const HandScene& h, const std::string& role, double periodMS, const std::map<std::pair<std::string, int>, int>& together) const {
        const LookLayer& main = g.layers.front();
        double fit = 0.35 * std::log(1 + g.seconds) - 1.1 * std::abs(g.energy - h.energy);
        if (role == "bed") {
            fit += main.lastsMS >= 4000 ? 0.4 : 0;
            fit += g.anchor == PhraseAnchor::Bar || g.anchor == PhraseAnchor::Part ? 0.3 : 0;
        } else {
            // Its speed is part of how it looks: it is not asked to run at another.
            fit -= 1.3 * std::max(0.0, std::abs(std::log2(std::max(50.0, main.everyMS) / periodMS)) - 0.25);
            fit += role == "hits" && g.anchor == PhraseAnchor::Hit ? 0.7 : 0;
            fit += role == "pulse" && (g.anchor == PhraseAnchor::Beat || g.anchor == PhraseAnchor::Bar) ? 0.4 : 0;
            // Figures that move together do the same thing.
            const auto it = together.find({ role, main.effect });
            fit += it != together.end() ? (it->second <= 3 ? 0.45 : -0.2) : 0;
        }
        fit += g.source == _source ? 0.5 : 0;
        const std::string& mood = _lib.sources[static_cast<size_t>(g.source)].mood;
        fit += (h.pace == Pace::Calm) == (mood == "calm") ? 0.25 : 0;
        const auto last = _lastUsed.find(g.id);
        fit -= last != _lastUsed.end() && last->second != h.section ? 0.6 : 0;
        return fit + (0.5 + 1.2 * _o.variety) * Unit(_o.seed, h.section + "|" + g.id + "|" + role);
    }

    void Build(size_t index) {
        HandScene& h = _show.scenes[index];
        const PaceRule& rule = RuleOf(h.pace);
        const Scheme scheme = ColoursFor(h);
        for (unsigned c : scheme) {
            h.colours.push_back(fmt::format("#{:06X}", c));
        }
        const double seconds = (h.endMS - h.startMS) / 1000.0;
        const auto mix = [&](const double (&r)[2]) { return static_cast<int>(std::lround(r[0] + (r[1] - r[0]) * h.energy)); };
        int movers = mix(rule.movers);
        const int beds = mix(rule.beds);

        std::vector<char> lit(_leafCount, 0);     // something moves or stays on it
        std::vector<char> held(_leafCount, 0);    // and does not leave it dark in between
        std::vector<size_t> over(_leafCount, 0);  // the figures of what only flashes there
        std::set<int> targets;
        std::vector<Chosen> cast;
        std::map<std::pair<std::string, int>, int> together;
        const auto free = [&](const Gesture& g, bool under) {
            if (targets.contains(g.target)) {
                return false;
            }
            size_t taken = 0, sings = 0;
            for (int l : g.leaves) {
                if (MustRest(l, h)) {
                    return false;
                }
                // A bigger group can hold the light below a figure that only flashes.
                const size_t at = static_cast<size_t>(l);
                taken += under && !held[at] && over[at] < g.leaves.size() ? 0 : lit[at] ? 1 : 0;
                sings += Sings(l, h) ? 1 : 0;
            }
            return sings * 2 < g.leaves.size() + (g.leaves.size() == 1 ? 0 : 1) && (under ? taken * 10 <= g.leaves.size() * 4 : taken == 0);
        };
        const auto take = [&](const Chosen& c) {
            const Gesture& g = _words[c.word];
            targets.insert(g.target);
            const bool stays = c.role == "bed" || (c.role == "pulse" && g.layers.front().legato >= 0.8);
            for (int l : g.leaves) {
                const size_t at = static_cast<size_t>(l);
                lit[at] = 1;
                held[at] = held[at] || stays;
                over[at] = stays ? over[at] : std::max(over[at], g.leaves.size());
            }
            ++together[{ c.role, g.layers.front().effect }];
            cast.push_back(c);
        };
        const auto pick = [&](const std::string& role, const std::string& on, int phase) {
            const double period = PeriodOf(on, h);
            double best = -1e9;
            size_t which = _words.size();
            for (size_t w = 0; w < _words.size(); ++w) {
                const Gesture& g = _words[w];
                if (g.moves != (role != "bed") || (role != "bed" && g.leaves.size() > _figures / 2) || !free(g, role == "bed")) {
                    continue;
                }
                const double fit = Fit(g, h, role, period, together);
                if (fit > best) {
                    best = fit;
                    which = w;
                }
            }
            if (which == _words.size() || best < -3.5) {
                return false;
            }
            if (cast.empty() || _source < 0) {
                _source = _words[which].source;
            }
            take({ which, role, on, phase });
            return true;
        };

        if (index == 0 || _show.scenes[index - 1].section != h.section) {
            _source = -1;
            _before = index > 0 ? _show.scenes[index - 1].section : std::string();
        }
        // What this part of the song did the last time comes back; inside it, two in three stay.
        const bool goesOn = index > 0 && _show.scenes[index - 1].section == h.section && _show.scenes[index - 1].segmentId.substr(0, h.segmentId.find('.')) == h.segmentId.substr(0, h.segmentId.find('.'));
        if (const auto it = _casts.find(h.section); it != _casts.end()) {
            int kept = 0;
            for (const Chosen& c : it->second) {
                const bool bed = c.role == "bed";
                if ((!bed && kept >= movers) || !free(_words[c.word], bed) || (goesOn && Unit(_o.seed, fmt::format("stay|{}|{}", index, _words[c.word].id)) > 0.67)) {
                    continue;
                }
                if (EventsOf(c.on, c.phase, h).empty() || (!bed && PeriodOf(c.on, h) < rule.hitGapMS)) {
                    continue;
                }
                _source = _source < 0 ? _words[c.word].source : _source;
                kept += bed ? 0 : 1;
                take(c);
            }
        }
        const auto countOf = [&](bool bed) { return static_cast<int>(std::count_if(cast.begin(), cast.end(), [&](const Chosen& c) { return (c.role == "bed") == bed; })); };
        const auto has = [&](const std::string& on) { return std::any_of(cast.begin(), cast.end(), [&](const Chosen& c) { return c.on == on; }); };

        // The drums first: they are what the eye checks against the ear.
        const int bars = std::max(1, h.bars);
        const auto enough = [&](const std::string& on) { return static_cast<int>(EventsOf(on, 0, h).size()) * 2 >= bars; };
        int hits = h.pace == Pace::Calm ? 0 : h.pace == Pace::Medium ? 1 + static_cast<int>(std::lround(h.energy)) : 2 + static_cast<int>(std::lround(2 * h.energy));
        for (const char* on : { "snare", "kick", "drums", "cymbal" }) {
            if (hits > 0 && countOf(false) < movers && enough(on)) {
                hits -= has(on) || pick("hits", on, 0) ? 1 : 0;
            }
        }
        // With nobody singing the instruments lead.
        double voice = 0;
        for (const VoiceSpan& v : _ear.voices) {
            voice += std::max(0, std::min(v.endMS, h.endMS) - std::max(v.startMS, h.startMS)) / 1000.0;
        }
        const bool sung = _ear.HasStems() ? voice > 0.35 * seconds : CountIn(_lines2, h.startMS, h.endMS) > 0;
        if (!sung && countOf(false) < movers && !has("notes") && enough("notes")) {
            pick("melody", "notes", 0);
        } else if (sung && h.pace != Pace::Lively && countOf(false) < movers && !has("lines") && CountIn(_lines2, h.startMS, h.endMS) >= 2) {
            pick("melody", "lines", 0);
        }
        // Then the pulse, some figures at the speed of the song, some at half of it, answering each other.
        const Level pulse = LevelFor(rule.everyMS, rule.fastestMS);
        const Level slower = LevelFor(pulse.periodMS * 2, rule.fastestMS);
        for (int k = 0; countOf(false) < movers && k < 2 * movers; ++k) {
            const bool half = k % 5 >= 3;
            if (!pick("pulse", half ? slower.name : pulse.name, k % 2)) {
                pick("pulse", half ? pulse.name : slower.name, k % 2);
            }
        }
        // And the light that holds the picture together, until the house is as full as the music.
        const double full = h.pace == Pace::Calm ? 0.45 + 0.35 * h.energy : 0.55 + 0.4 * h.energy;
        for (int k = 0; k < 3 * beds; ++k) {
            const auto now = static_cast<double>(std::count(held.begin(), held.end(), 1));
            if (countOf(true) >= beds + 8 || (countOf(true) >= beds && now >= full * static_cast<double>(_figures)) || !pick("bed", LevelFor(_clock.barMS * (k % 3 == 0 ? 4 : 2), 3000).name, k % 2)) {
                break;
            }
        }
        _casts[h.section] = cast;
        for (const Chosen& c : cast) {
            _lastUsed[_words[c.word].id] = h.section;
            Place(h, c, scheme);
        }
        h.figures = static_cast<int>(std::count(lit.begin(), lit.end(), 1));
    }

    [[nodiscard]] int Frame(double ms) const {
        return static_cast<int>(std::lround(ms / _o.frameMS)) * _o.frameMS;
    }

    void Place(HandScene& h, const Chosen& c, const Scheme& scheme) {
        const Gesture& g = _words[c.word];
        std::vector<int> events = EventsOf(c.on, c.phase, h);
        if (events.empty()) {
            return;
        }
        const bool bed = c.role == "bed";
        // Going up to something stronger, the pulse doubles in the last bar and the held light
        // leaves on the last beat, so that the next bar enters on a dark house.
        int until = h.endMS;
        if (h.rising) {
            const auto last = std::lower_bound(_clock.beats.begin(), _clock.beats.end(), h.endMS - 60);
            if (bed && last != _clock.beats.begin()) {
                until = std::max(h.startMS, *(last - 1));
            } else if (c.role == "pulse") {
                const double period = PeriodOf(c.on, h);
                const Level twice = LevelFor(period / 2, RuleOf(h.pace).fastestMS);
                if (twice.periodMS < period) {
                    const int from = h.endMS - static_cast<int>(_clock.barMS);
                    std::erase_if(events, [&](int t) { return t >= from - 60; });
                    for (int t : EventsOf(twice.name, 0, h)) {
                        if (t >= from - 60) {
                            events.push_back(t);
                        }
                    }
                }
            }
        }
        const LookLayer& main = g.layers.front();
        const double period = std::max(1.0, PeriodOf(c.on, h));
        const std::string& target = _lib.targets[static_cast<size_t>(g.target)];
        const std::string figure = FigureOf(target);
        const std::string sub = target.size() > figure.size() ? target.substr(figure.size() + 1) : std::string();
        int placed = 0;
        const auto put = [&](const LookLayer& l, size_t turn, int a, int b) {
            const int lead = bed ? 0 : HandLeadMS(_lib.effects[static_cast<size_t>(l.effect)]);
            a = Frame(std::max(0, a - lead));
            b = Frame(std::min(b, until) - lead);
            if (b - a < 2 * _o.frameMS) {
                return;
            }
            const LookTurn& t = l.turns[turn % l.turns.size()];
            EffectSpec x;
            x.target = figure;
            x.subModel = sub;
            x.layer = l.layer;
            x.effect = _lib.effects[static_cast<size_t>(l.effect)];
            x.settings = _lib.settings[static_cast<size_t>(t.settings)];
            for (auto& [key, value] : x.settings) {
                if (key == "T_TEXTCTRL_Fadein" || key == "T_TEXTCTRL_Fadeout") {
                    const double fade = std::strtod(value.c_str(), nullptr);
                    if (fade > 0) {
                        value = fmt::format("{:.2f}", std::min(fade * std::min(1.0, (b - a) / std::max(1.0, l.lastsMS)), (b - a) / 2000.0));
                    }
                }
            }
            x.palette = Recolour(_lib.palettes[static_cast<size_t>(t.palette)], scheme);
            x.startMS = a;
            x.endMS = b;
            x.authored = true;
            _made.push_back(std::move(x));
        };
        for (const LookLayer& l : g.layers) {
            const bool own = &l == &main;
            // A second layer that kept its own slow time is held under the first.
            if (!own && !bed && (l.everyMS <= 0 || l.everyMS > 1.6 * main.everyMS)) {
                put(l, 0, h.startMS, h.endMS);
                continue;
            }
            for (size_t i = 0; i < events.size(); ++i) {
                const int a = events[i];
                const int next = i + 1 < events.size() ? events[i + 1] : h.endMS;
                double lasts = next - a;
                if (!bed) {
                    if (c.role == "hits" || c.role == "melody") {
                        // A drum is a blow: it does not hold the light until the next one comes.
                        lasts = std::min(lasts, std::max(_clock.beatMS / 2, std::min(l.lastsMS, _clock.beatMS)));
                    } else {
                        lasts = std::min(lasts, period * 1.1);
                    }
                    lasts = l.legato >= 0.8 ? lasts : std::max(150.0, lasts * l.legato);
                }
                put(l, i, a, a + static_cast<int>(lasts));
                placed += own ? 1 : 0;
            }
        }
        HandPart part;
        part.target = target;
        part.effect = _lib.effects[static_cast<size_t>(main.effect)];
        part.role = c.role;
        part.on = c.on;
        part.everyMS = placed > 1 ? static_cast<int>(std::lround(GapOf(events))) : 0;
        part.events = placed;
        part.learnedFrom = _lib.sources[static_cast<size_t>(g.source)].id;
        h.parts.push_back(std::move(part));
    }

    void Finish() {
        // Nothing over a rest of the music, nor on a figure while it sings.
        std::map<std::string, std::vector<std::pair<int, int>>> off;
        std::vector<std::pair<int, int>> rests;
        for (const MusicalEvent& e : _analysis.events) {
            if (e.type == MusicalEventType::Silence && e.durationMS > 0) {
                rests.push_back({ e.timeMS, e.timeMS + e.durationMS });
            }
        }
        for (const PhraseReserve& r : _reserved) {
            off[r.target].push_back({ r.startMS, r.endMS });
        }
        std::vector<EffectSpec> out;
        for (EffectSpec& e : _made) {
            std::vector<std::pair<int, int>> parts = { { e.startMS, e.endMS } };
            const auto cut = [&](const std::vector<std::pair<int, int>>& spans) {
                for (const auto& [x, y] : spans) {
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
            };
            cut(rests);
            if (const auto it = off.find(e.target); it != off.end()) {
                cut(it->second);
            }
            for (const auto& [a, b] : parts) {
                const int from = Frame(a), to = Frame(b);
                if (to - from >= 2 * _o.frameMS) {
                    out.push_back(e);
                    out.back().startMS = from;
                    out.back().endMS = to;
                }
            }
        }
        // What holds many figures is drawn first, so that nothing smaller is hidden by it.
        std::map<std::string, size_t> size;
        for (const Gesture& g : _words) {
            size.emplace(FigureOf(_lib.targets[static_cast<size_t>(g.target)]), g.leaves.size());
        }
        std::stable_sort(out.begin(), out.end(), [&](const EffectSpec& a, const EffectSpec& b) {
            const size_t x = size[a.target], y = size[b.target];
            return std::tie(y, a.target, a.subModel, a.layer, a.startMS, a.endMS) < std::tie(x, b.target, b.subModel, b.layer, b.startMS, b.endMS);
        });
        for (EffectSpec& e : out) {
            if (!_show.effects.empty()) {
                EffectSpec& before = _show.effects.back();
                if (before.target == e.target && before.subModel == e.subModel && before.layer == e.layer && before.endMS > e.startMS) {
                    if (e.startMS - before.startMS < 2 * _o.frameMS) {
                        continue;
                    }
                    before.endMS = e.startMS;
                }
            }
            _show.effects.push_back(std::move(e));
        }
        std::vector<int> marks = _clock.beats;
        for (size_t i = 1; i < _clock.beats.size(); ++i) {
            marks.push_back((_clock.beats[i] + _clock.beats[i - 1]) / 2);
        }
        for (const std::vector<int>* t : { &_drums, &_notes, &_lines2 }) {
            marks.insert(marks.end(), t->begin(), t->end());
        }
        for (const HandScene& h : _show.scenes) {
            marks.push_back(h.startMS);
        }
        for (const auto& [target, spans] : off) {
            for (const auto& [a, b] : spans) {
                marks.push_back(b);
            }
        }
        for (const auto& [a, b] : rests) {
            marks.push_back(b);
        }
        std::sort(marks.begin(), marks.end());
        size_t on = 0;
        std::map<std::string, int> role, from;
        for (const EffectSpec& e : _show.effects) {
            const auto onMark = [&](int t) {
                const auto it = std::lower_bound(marks.begin(), marks.end(), t - _o.frameMS);
                return it != marks.end() && *it <= t + _o.frameMS;
            };
            on += onMark(e.startMS) || onMark(e.startMS + HandLeadMS(e.effect)) ? 1 : 0;
        }
        _show.onEvents = _show.effects.empty() ? 1 : static_cast<double>(on) / static_cast<double>(_show.effects.size());
        for (const HandScene& h : _show.scenes) {
            for (const HandPart& p : h.parts) {
                role[p.role] += p.events;
                from[p.learnedFrom] += 1;
            }
        }
        std::string roles, shows;
        for (const auto& [r, n] : role) {
            roles += fmt::format("{}{} {}", roles.empty() ? "" : ", ", n, r);
        }
        for (const auto& [s, n] : from) {
            shows += fmt::format("{}{} {}", shows.empty() ? "" : ", ", s, n);
        }
        _show.notes.push_back(fmt::format("the song feels {}: {:.0f} ms a beat, {} beats a bar, {:.1f} strong drums a second, {} drums, {} notes, {} lines heard", PaceId(_pace), _clock.beatMS, _clock.perBar, _ear.drumsPerSecond, _drums.size(), _notes.size(), _lines2.size()));
        _show.notes.push_back(fmt::format("{} scenes from {} gestures learned; events: {}; {:.0f}% of the effects start on the music", _show.scenes.size(), _words.size(), roles, _show.onEvents * 100));
        _show.notes.push_back("gestures read in: " + shows);
    }

    const PhraseLibrary& _lib;
    const ModelCapabilities& _layout;
    const CompositionPlan& _plan;
    const SongAnalysis& _analysis;
    const MusicEar& _ear;
    const std::vector<int>& _lines;
    const std::vector<PhraseReserve>& _reserved;
    const HandOptions& _o;
    Clock _clock;
    Pace _pace = Pace::Medium;
    std::vector<int> _drums, _kicks, _snares, _cymbals, _notes, _lines2;
    std::vector<Gesture> _words;
    size_t _figures = 0;
    size_t _leafCount = 0;
    std::map<int, std::vector<std::pair<int, int>>> _kept; // leaf -> when it sings
    std::map<int, std::vector<std::pair<int, int>>> _off;  // leaf -> when a person wants it dark
    std::map<std::string, Scheme> _schemes;
    std::map<std::string, std::vector<Chosen>> _casts;
    std::map<std::string, std::string> _lastUsed; // gesture -> section
    std::string _before;
    int _source = -1;
    std::vector<EffectSpec> _made;
    HandShow _show;
};

} // namespace

int HandLeadMS(const std::string& effect) {
    // Measured in finished shows: the most light comes 50 to 150 ms after its start.
    return effect == "Shockwave" ? 50 : 0;
}

HandShow BuildByHand(const PhraseLibrary& library, const ModelCapabilities& layout, const CompositionPlan& plan, const SongAnalysis& analysis, const MusicEar& ear, const std::vector<int>& lines, const std::vector<PhraseReserve>& reserved, const HandOptions& options) {
    return Hand(library, layout, plan, analysis, ear, lines, reserved, options).Run();
}

std::string HandReport(const HandShow& show) {
    std::string out = "A show built on this song with gestures learned from finished ones\n\n";
    for (const std::string& n : show.notes) {
        out += n + "\n";
    }
    for (const HandScene& h : show.scenes) {
        std::string colours;
        for (const std::string& c : h.colours) {
            colours += " " + c;
        }
        out += fmt::format("\n{:6.1f}-{:6.1f} s  {} {} | {} bars | energy {:.2f} | {}{} | {} figures |{}\n", h.startMS / 1000.0, h.endMS / 1000.0, h.segmentId, h.section, h.bars, h.energy, PaceId(h.pace), h.rising ? ", rising" : "", h.figures, colours);
        for (const HandPart& p : h.parts) {
            out += fmt::format("    {:7s} on {:9s} x{:3d} every {:5d} ms  {:28s} {:14s} {}\n", p.role, p.on, p.events, p.everyMS, p.target, p.effect, p.learnedFrom);
        }
    }
    return out;
}

} // namespace composer
