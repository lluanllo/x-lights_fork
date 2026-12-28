#pragma once

#include "composer/LyricAligner.h"
#include "composer/SongAnalysis.h"

#include <string>
#include <vector>

// An ear for the parts of a song. The analyzer reads the mix as one sound: it can count a slow
// song twice as fast, and it cannot tell a singer from the choir. With two models a person puts
// in <show>/ai-models/, run on this computer, the pulse and the bars come from a beat tracker
// (Beat This!, CPJKU, MIT) and drums, instruments and voices are heard one by one (HTDemucs,
// the model of xLights' own stem view). Nothing is sent anywhere, and without them everything
// works as before.
namespace composer {

inline constexpr int MUSIC_EAR_SCHEMA_VERSION = 3; // 2: one bar length for the song; 3: one count of beats
inline constexpr const char* BEAT_MODEL_FILE = "beat_this.onnx";
inline constexpr double NO_DRUMS_DB = -20; // below, what is left on their track are remains of the rest
inline constexpr const char* BEAT_FILTERS_FILE = "mel-filterbank.bin";

enum class DrumKind {
    Kick,
    Snare,
    Cymbal
};

// An attack of the drums, or of the instruments that are not drums, bass or voice.
struct EarHit {
    int timeMS = 0;
    double strength = 0; // 0-1, relative to this song
    DrumKind drum = DrumKind::Kick;
};

// A stretch with a voice. `choir` counts the voices behind the lead: 0 it sings alone, 1 to 3
// more voices, the last for three or more.
struct VoiceSpan {
    int startMS = 0;
    int endMS = 0;
    int choir = 0;
    double width = 0; // how much of the voice is off the centre, in decibels
};

// How fast the song feels, whatever its beats are counted at.
enum class Pace {
    Calm,
    Medium,
    Lively
};

struct MusicEar {
    int schemaVersion = MUSIC_EAR_SCHEMA_VERSION;
    std::string audioHash;
    std::string models; // which were used: "beats", "beats+stems"
    int durationMS = 0;
    std::vector<int> beats;
    std::vector<int> downbeats; // each one is also a beat
    int beatsPerBar = 0;        // 0: the bars do not agree
    double barAgreement = 0;    // 0-1: how well one bar length explains the first beats heard
    std::vector<EarHit> drums;
    std::vector<EarHit> notes;
    std::vector<VoiceSpan> voices;
    double choirSplit = 0; // the width that tells the choir here; 0: no choir was found
    double drumLevel = 0;      // decibels of the drums against everything together
    double drumsPerSecond = 0; // the strong ones
    Pace pace = Pace::Medium;

    [[nodiscard]] bool HasBeats() const { return beats.size() >= 8; }
    [[nodiscard]] bool HasStems() const { return models.find("stems") != std::string::npos; }
    [[nodiscard]] double BeatMS() const; // the median; 0 without beats
};

[[nodiscard]] const char* PaceId(Pace pace);
[[nodiscard]] bool PaceFromId(const std::string& id, Pace& pace);

[[nodiscard]] std::string ToJson(const MusicEar& ear);
[[nodiscard]] bool FromJson(const std::string& text, MusicEar& ear, std::string& error);

enum class EarStatus {
    Ok,
    NoModel, // nothing to hear with: not an error
    Cancelled,
    Failed
};

// Hears `audioPath` with what `modelDir` has, or reads `cachePath` when it was made from these
// same bytes with the same models. Minutes on a computer without a fast card.
[[nodiscard]] EarStatus HearSong(const std::string& audioPath, const std::string& audioHash, const std::string& modelDir, const std::string& cachePath, MusicEar& ear, std::string& error, const AnalysisProgress& progress = {}, const AnalysisCancel& cancel = {});

// Puts the beats and the bars heard in the place of the analyzer's, and moves every section to
// the bar next to it. What a person corrected stays. The corrections are applied again.
void ApplyEar(const MusicEar& ear, SongAnalysis& analysis);

// Who sings each line: the lead always, but for a line all in brackets, and as many voices of
// the choir as were heard over most of it. Gives the voices, with the faces named here, and
// writes each line's in `alignment`; a line somebody already gave a voice to keeps it.
[[nodiscard]] std::vector<VoiceDef> CastFromEar(const MusicEar& ear, LyricAlignment& alignment, const std::vector<std::string>& lead, const std::vector<std::string>& choir);

// The pieces, for the tests.
struct PeakPick {
    std::vector<double> frames;
};
[[nodiscard]] PeakPick PickBeatPeaks(const std::vector<float>& logits);
[[nodiscard]] std::vector<float> ResampleMono(const float* left, const float* right, long count, long rate, long wanted);
void CountBars(MusicEar& ear);
void KeepOneCount(MusicEar& ear);
void HearDrums(const std::vector<float>& mono, int rate, std::vector<EarHit>& hits);
void HearNotes(const std::vector<float>& mono, int rate, std::vector<EarHit>& hits);
void HearVoices(const std::vector<float>& left, const std::vector<float>& right, int rate, MusicEar& ear);
void FeelPace(MusicEar& ear);

// 0 when every check passes.
[[nodiscard]] int RunEarTest(const std::string& outDir);

} // namespace composer
