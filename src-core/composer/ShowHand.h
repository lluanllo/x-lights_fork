#pragma once

#include "composer/CompositionPlan.h"
#include "composer/ModelCapabilities.h"
#include "composer/MusicEar.h"
#include "composer/ShowPhrases.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

// Building a show the way a person does, not with pieces of theirs. Finished shows teach words:
// what each figure does, on what it answers (a bar, a beat, a drum, a line), how long it lasts
// and what changes when it comes back. The sentences are new: the song is cut in scenes on its
// own bars, and each scene gives some figures the drums, some the beat, some the bar, and lets
// the rest hold the light. How many move, and how often, follows how fast the song feels and
// how strong it is there. Nothing starts where the music has nothing.
namespace composer {

struct HandPart {
    std::string target; // "Figure" or "Figure/Submodel"
    std::string effect;
    std::string role; // "hits", "pulse", "melody", "bed"
    std::string on;   // "kick", "snare", "drums", "notes", "lines", "half-beat", "beat", "2 beats", "bar", "2 bars", "4 bars"
    int everyMS = 0;  // the usual gap between its events; 0: only one
    int events = 0;
    std::string learnedFrom; // the show the gesture was read in
};

struct HandScene {
    std::string segmentId;
    std::string section;
    int startMS = 0;
    int endMS = 0;
    int bars = 0;
    double energy = 0; // 0-1, its place among the scenes of the song
    Pace pace = Pace::Medium;
    bool rising = false; // what comes next is stronger
    std::vector<std::string> colours; // #rrggbb
    std::vector<HandPart> parts;
    int figures = 0; // lit by the parts
};

struct HandOptions {
    uint64_t seed = 1;
    int frameMS = 25;
    std::string pace; // "" or "auto": the song decides; "calm", "medium", "lively"
    std::set<std::string> only;
    std::set<std::string> without;
    std::vector<PhraseReserve> off; // a person said these rest there
    double variety = 0.5;
};

struct HandShow {
    std::vector<HandScene> scenes;
    std::vector<EffectSpec> effects; // rows in the order to draw them
    std::vector<std::string> notes;
    int gestures = 0; // words learned from the library
    double onEvents = 0; // share of the starts on a beat, a drum, a note or a line: always checked
};

// `ear` may be empty: then the analyzer's beats are used and the drums are its onsets. `lines`
// are the starts of what is sung.
// How long before the music an effect starts: a wave gives its light when it has opened.
[[nodiscard]] int HandLeadMS(const std::string& effect);
[[nodiscard]] HandShow BuildByHand(const PhraseLibrary& library, const ModelCapabilities& layout, const CompositionPlan& plan, const SongAnalysis& analysis, const MusicEar& ear, const std::vector<int>& lines, const std::vector<PhraseReserve>& reserved, const HandOptions& options);

[[nodiscard]] std::string HandReport(const HandShow& show);

// 0 when every check passes.
[[nodiscard]] int RunHandTest(const std::string& outDir);

} // namespace composer
