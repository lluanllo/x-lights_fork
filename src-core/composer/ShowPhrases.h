#pragma once

#include "composer/CompositionPlan.h"
#include "composer/ComposerTypes.h"
#include "composer/SongAnalysis.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Phrases: a finished show read as its maker wrote it, cut where the whole house changes,
// and played again on another song. A recipe keeps one moment of a show turned into general
// parts; a phrase keeps the stretch itself, every effect on its own figure with its layers,
// settings and colours, and when each one starts counted in beats of its song. On the same
// installation that is the maker's own hand: nothing is guessed about how the figures work
// together.
//
// A library is private: it holds pieces of the shows it was read from. It never travels with
// the program, and only makes sense on the layout it was read on.
namespace composer {

inline constexpr int PHRASE_LIBRARY_SCHEMA_VERSION = 2; // 2: what each effect answers to

using EffectSettings = std::vector<std::pair<std::string, std::string>>;

// What an effect starts on in its show: the marks its maker put there by hand say it.
enum class PhraseAnchor {
    Loose, // on none, or not known
    Part,  // where the song changes
    Bar,
    Beat,
    Hit,   // drums, trumpets, strings: marks with no regular step
    Voice  // a word or a line
};

// Indices into the library's tables; times are milliseconds from the start of the phrase.
struct PhraseEffect {
    int target = 0;
    int layer = 0;
    int effect = 0;
    int settings = 0;
    int palette = 0;
    int startMS = 0;
    int endMS = 0;
    PhraseAnchor anchor = PhraseAnchor::Loose;
};

// A picture or a video of its own song, taken out: that screen has nothing there now.
struct PhraseHole {
    int target = 0;
    int startMS = 0;
    int endMS = 0;
};

struct ShowPhrase {
    int source = 0;
    int index = 0; // its place among the phrases of its show
    int startMS = 0;
    int endMS = 0;
    std::vector<int> beats; // from the start of the phrase; the first is 0
    double energy = 0;      // 0-1, its place among everything that song does
    double trend = 0;       // how much the energy goes up (or down) inside it
    double vocals = 0;      // share of it with a voice
    int figures = 0;        // different rows with an effect
    double lit = -1;        // figures lit at once in its show's own render; -1: not measured
    std::string section;
    std::vector<PhraseEffect> effects;
    std::vector<PhraseHole> holes;

    [[nodiscard]] double Beats() const { return static_cast<double>(beats.size()); }
};

struct PhraseSource {
    std::string id;
    std::string name;
    std::string sequenceHash;
    int durationMS = 0;
    double bpm = 0;
    // How far the show's effects start from the beats heard, and how much they agree on it:
    // taken away on reading, so a phrase lands on the beat even when its show was off it.
    int beatShiftMS = 0;
    double beatAgreement = 0;
    double effectsPerMinute = 0;
    double sharedStarts = 0; // share of effects starting together with others
    double loudness = 0;     // what its song sounds like: the mean of its energy's intensity...
    double bass = 0;         // ...and of its low end
    std::string mood;        // "calm", "lively" or "harmonic", from the numbers above or given
    std::vector<int> rows;   // targets in the order its rows are drawn
};

struct PhraseLibrary {
    int schemaVersion = PHRASE_LIBRARY_SCHEMA_VERSION;
    std::string layoutFingerprint;
    std::vector<std::string> targets; // "Figure" or "Figure/Submodel"
    std::vector<std::string> effects;
    std::vector<EffectSettings> settings;
    std::vector<std::string> palettes;
    std::vector<PhraseSource> sources;
    std::vector<ShowPhrase> phrases;

    [[nodiscard]] bool Empty() const { return phrases.empty(); }
};

// A setting naming a timing track of its show; what it stands for in the new one.
inline constexpr const char* PHRASE_TRACK_BEATS = "@beats";
inline constexpr const char* PHRASE_TRACK_ONSETS = "@onsets";

// Reads a show into the library: `spec` as its rows are drawn, `analysis` of its song (with
// no beats: `spec`'s own beat track, if it has one). Faces and words belong to their song and are
// left out; so are pictures and videos, but those whose file's name holds one of `media` (a
// present, some snow: what could play on any song). Returns how many phrases it gave.
int AddShowToLibrary(PhraseLibrary& library, const PhraseSource& source, const SequenceSpec& spec, const SongAnalysis& analysis, const std::vector<std::string>& media = {});

[[nodiscard]] std::string ToJson(const PhraseLibrary& library);
[[nodiscard]] bool FromJson(const std::string& text, PhraseLibrary& library, std::string& error);

struct PhraseOptions {
    uint64_t seed = 1;
    int frameMS = 25;
    std::string mood;              // "" or "auto": the song decides; "calm", "lively", "harmonic"
    std::set<std::string> only;    // source ids; empty: all
    std::set<std::string> without; // source ids left out
    int maxSources = 4;            // more shows mixed in one song stop looking like one hand
    double variety = 0.5;          // 0: the same music gets the same phrase; 1: never twice
};

struct PhraseChoice {
    std::string segmentId;
    int startMS = 0;
    int endMS = 0;
    int phrase = -1; // -1: the music rests
    double stretch = 1;
    int loops = 1;
    double energy = 0;
    double cost = 0;
    std::vector<std::pair<int, int>> screens; // a row, and the phrase that fills it
    std::string why;
};

struct PhraseShow {
    std::vector<PhraseChoice> choices;
    std::vector<EffectSpec> effects; // rows in the order to draw them
    std::vector<std::string> notes;
    double rowOrderKept = 1; // share of the rows drawn over one another as in their show
};

// A stretch of a figure's own row kept for something else: a face singing, a picture.
struct PhraseReserve {
    std::string target;
    int startMS = 0;
    int endMS = 0;
};

// The song's stretches (the plan's segments), each given a phrase, and the phrases played on
// its beats. The same library, song and seed always give the same show.
[[nodiscard]] PhraseShow ComposeFromPhrases(const PhraseLibrary& library, const CompositionPlan& plan, const SongAnalysis& analysis, const std::vector<PhraseReserve>& reserved, const PhraseOptions& options);

[[nodiscard]] std::string PhraseReport(const PhraseLibrary& library, const PhraseShow& show);

struct PhraseExtractOptions {
    std::string showDir;   // a copy with every controller inactive
    std::string showsPath; // [{"id","sequence","audio"?,"mood"?,"media"?: [part of a file's name]}]
    std::string outPath;
};

// Reads the shows listed into one library. 0 written, 1 failed, 2 refused.
[[nodiscard]] int RunPhraseExtraction(const PhraseExtractOptions& options);

// The rules of the module on shows made up here. 0 when every check passes.
[[nodiscard]] int RunPhraseTest(const std::string& outDir);

} // namespace composer
