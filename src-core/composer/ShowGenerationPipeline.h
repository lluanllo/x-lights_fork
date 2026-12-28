#pragma once

#include "composer/Choreography.h"
#include "composer/MusicAssist.h"
#include "composer/VisualDirection.h"
#include "composer/RecipeLibrary.h"
#include "composer/MusicEar.h"
#include "composer/ShowHand.h"
#include "composer/ShowPhrases.h"
#include "composer/SongVisualPlan.h"
#include "composer/ComposerTypes.h"
#include "composer/CompositionPlan.h"
#include "composer/GenerationSidecar.h"
#include "composer/MediaAnalysis.h"
#include "composer/MediaDirection.h"
#include "composer/MediaLibrary.h"
#include "composer/GenerationValidator.h"
#include "composer/LyricAligner.h"
#include "composer/LyricDocument.h"
#include "composer/ModelCapabilities.h"
#include "composer/SongAnalysis.h"
#include "composer/TemplateLibrary.h"
#include "composer/FigureSemantics.h"
#include "composer/RenderUnderstanding.h"
#include "composer/ChromaticDirector.h"
#include "composer/ArtEvaluation.h"
#include "composer/ColorCheck.h"
#include "composer/StageCheck.h"
#include "composer/StageDirector.h"
#include "composer/UnderstandingStore.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class HeadlessRenderContext;

// From a song to a native xLights sequence: every Composer phase, in order, each one
// keeping its data and its findings, and nothing published until the file has been
// reopened, validated and rendered.
//
// Each stage is a function of its own over the same GenerationRun, so a stage can be
// run, inspected and repeated alone; GenerateShow only calls them in order and stops
// at the first that fails. Nothing here writes to the layout or the networks file,
// and nothing overwrites a file: the only files created are the new sequence, its
// sidecar and fseq, the analysis cache and the diagnostics in the report folder.
namespace composer {

inline constexpr const char* PIPELINE_VERSION = "1.0.0";

enum class GenerationStage {
    Inputs,
    Layout,
    Analysis,
    Lyrics,
    Plan,
    Choreography,
    Spec,
    Write,
    Publish
};
inline constexpr int GENERATION_STAGE_COUNT = 9;

enum class StageStatus {
    NotRun,
    Ok,
    Warning, // done, with findings a person should read
    Failed,
    Cancelled
};

struct StageOutcome {
    StageStatus status = StageStatus::NotRun;
    long long ms = 0;
    std::vector<std::string> notes; // "code: detail", stable codes first
};

struct GenerationRequest {
    std::string audioPath;    // required; whatever AudioManager decodes
    std::string showDir;      // required: the show folder whose layout is used
    std::string sequenceName; // "<name>.xsq", published at <showDir>/<name>.xsq; never replaced
    std::string reportDir;    // required: analysis, plan, choreography, fseq and reports; must be new or empty
    std::string profilePath;  // empty: the neutral starter profile
    std::string rolesPath;    // empty: <showDir>/ShowComposer/roles.json when it exists
    std::string templatesDir; // empty: resources/composer/templates
    std::string cacheDir;     // empty: <showDir>/ShowComposer/cache
    std::string lyricsPath;   // plain text, LRC or SRT (UTF-8)
    std::string timingPath;   // an .xtiming holding a synchronized lyrics track
    std::string timingTrack;  // which track of timingPath; empty: the first with three layers
    std::string lyricSessionPath; // the marks of the "Sync Lyrics" dialog
    std::string correctionsPath;  // a CorrectionSet file
    std::string previousSidecarPath; // regenerate: its corrections and locks are kept
    std::string themesPath;     // empty: resources/composer/themes.json
    std::string characterPath;  // a song description saved by the music assistant
    // The artistic director (needs a profile whose ensemble is on). Recipes come from
    // `recipesPath`, or <showDir>/ShowComposer/recipes.json when it exists.
    std::string recipesPath;
    // Phrases of finished shows (ShowPhrases.h): with a library, the house plays them and the
    // Composer adds what belongs to this song: its faces, its words, its pictures.
    std::string phrasesPath;
    std::string showMood;    // empty or "auto", "calm", "lively", "harmonic"
    std::string phraseShows; // "d01,d05" only those, "-d03" all but that one; empty: all
    // The same library read as words (ShowHand.h): the house is built on this song's own bars,
    // drums and voices with the gestures those shows taught. Wins over `phrasesPath`.
    std::string handPath;
    std::string showPace; // with handPath: empty or "auto", "calm", "medium", "lively"
    // Hears the song with the models of this folder (MusicEar.h); "auto": <showDir>/ai-models.
    std::string earModels;
    std::string leadFaces;  // who sings the lead when the ear tells the voices, "A;B"; empty: the largest face
    std::string choirFaces; // one more of these for each voice of the choir, in this order
    std::optional<bool> useRecipes;           // default: on, or the previous show's
    std::optional<bool> colorEngine;          // default: on, or the previous show's
    std::optional<double> christmasInfluence; // 0-1; default 0.5, or the previous show's
    std::optional<double> variety;            // 0-1; default 0.5, or the previous show's
    std::string briefPath;                    // a SongVisualBrief (from the music assistant); empty: read from the lyrics, locally
    std::string transcriptPath; // a transcription saved by the music assistant: word times for the lyrics
    std::optional<AutomationLevel> level; // default: balanced, or the previous sidecar's
    std::optional<uint64_t> seed;         // default: 1, or the previous sidecar's
    int frameMS = 25;
    bool render = true;
    int renderTimeoutMS = 0; // 0: no limit
    AnalysisOptions analysisOptions;
    CorrectionSet corrections; // added to the files' and the previous sidecar's
    std::string lyricTrackName = "Composer Lyrics";
    std::string mediaCueTrackName = "Composer Media Cues";
    // The show's pictures and videos. The saved library is used as it is, so a generation
    // needs no network and no folder that is not there; it is searched again only when
    // asked, or when there is none yet.
    std::string mediaLibraryPath;          // empty: <showDir>/ShowComposer/media-library.json
    std::vector<std::string> mediaFolders; // empty: the previous show's
    bool scanMedia = false;
    std::optional<bool> mediaAutomatic;    // default: on, or the previous show's
    std::optional<double> mediaMaxShare;   // default: by level, or the previous show's
    bool copyMediaIntoShow = false;        // a person agreed: files outside the show are copied into Images or Videos
    std::optional<int> mediaVariant;       // another montage from the same files; default: the previous show's
    // The show maker's preferences (<showDir>/ShowComposer/preferences.json) shape the
    // montage; false: generate as if nothing had been learned (a person's own values too).
    bool learning = true;
    // Synchronized lyrics lay the sections out again: what is sung again is the chorus.
    bool lyricStructure = true;
    // Looks at the files again before planning (otherwise only the ones never analysed
    // are, without a model); with `visionModelDir` the image-text model is used too.
    bool analyzeMedia = false;
    std::string visionModelDir;
    // What the recording says (who speaks or sings when, the choir, the instruments'
    // turns) and which figures show it. Default: on when the song was already understood
    // (ShowComposer/understanding/<audio id> exists) or the previous show used it; false
    // generates as before, to compare.
    std::optional<bool> understanding;
    std::vector<StemInput> stems; // the song's separate recordings, when there are
    // The stage director: the whole installation planned as one stage (modes, gestures
    // across figures, layers that keep each figure's colours). Default: on, or the
    // previous show's; false generates as before, to compare.
    std::optional<bool> stageDirector;
    // How far the stage director develops the song's ideas (ArtLevel, StageDirector.h): "f19"
    // as in phase 19, "direction", "motifs", "full" (phase 20), "compositions", "presence" or
    // "orchestra" (phase 21) or "calibrated" (phase 22). Default: calibrated, or the previous show's.
    std::optional<std::string> artDirection;
    // Phase 22, to compare one at a time: "song" (the compositions planned for the whole song) or
    // "local" (scene by scene); "mask" (group effects kept whole, members masked) or "split".
    // Default: as the level says.
    std::optional<std::string> compositionPlan;
    std::optional<std::string> groupPresence;
    // Phase 22, regenerating only some scenes: the show is generated whole as always, then only
    // what falls inside `onlyScenes` ([from, to) ms) is taken from it; everything outside comes
    // from `keepOutside` (an earlier sequence of the same song) exactly as it was. The result is
    // validated and rendered like any show, and published under its own name.
    std::string keepOutside;
    std::vector<std::pair<int, int>> onlyScenes;
    // How bright the figures the scene keeps as a quiet glow are (0.05-1; ArtLevel presence and
    // above). Default: the previous show's, else 0.4.
    std::optional<double> ambientLevel;
    // The colour direction: a family of colours with a hierarchy, a palette per scene, a
    // colour role per figure and gestures that stand out from what is lit. Default: on,
    // or the previous show's; false keeps the colours as before, to compare. The sliders
    // (0-1) and the song's colours default to the previous show's, else to the middle.
    std::optional<bool> colorDirector;
    std::optional<double> colorVariety;
    std::optional<double> colorStyle;   // 0 contained, 1 expressive
    std::optional<double> colorContrast;
    std::optional<double> colorAccents;
    std::optional<double> colorEvolution;
    std::optional<std::vector<std::string>> songColors;
    CancelCheck cancel;
    std::function<void(GenerationStage stage, const std::string& what)> progress;
};

// Who took part and what the render showed of it, to find a figure that the plan used
// and that never lit up.
struct TargetCoverage {
    std::string target;
    int plannedSegments = 0; // segments where the plan gave it something other than rest
    int events = 0;
    int written = 0;
    int effectsLit = 0;  // written effects whose channels lit in the render
    int framesLit = 0;
    std::string note; // why it has no event, when the choreography said
};

struct RenderSummary {
    bool ran = false;
    int frames = 0;
    int expectedFrames = 0;
    int stepMS = 0;
    uint32_t channels = 0;
    uint32_t layoutChannels = 0;
    long long fileBytes = 0;
    long long renderMS = 0;
};

// Everything one generation made and found, stage by stage.
struct GenerationRun {
    GenerationRequest request;
    std::array<StageOutcome, GENERATION_STAGE_COUNT> stages{};
    bool ok = false;
    bool cancelled = false;
    std::vector<std::string> problems;

    // Inputs
    std::string sequencePath;
    std::string sidecarPath;
    std::string fseqPath;
    std::string protectedHashes; // the layout and networks files, before anything ran
    GenerationSidecar previous;
    bool hasPrevious = false;
    CorrectionSet corrections; // everything that will be applied

    // Layout
    std::unique_ptr<HeadlessRenderContext> context;
    ModelCapabilities capabilities;
    MetadataLookup metadata;
    TemplateLibrary library;
    StyleProfile profile;
    std::string layoutFingerprint;

    // Analysis
    SongAnalysis analysis;
    bool analysisFromCache = false;
    std::string analysisCachePath;

    // Lyrics
    LyricDocument lyrics;
    LyricAlignment alignment;
    LyricSession lyricSession;
    TimingTrackSpec lyricTrack; // empty layers: nothing synchronized to write
    VoiceCast cast;             // the voices with their faces; empty: one unnamed voice
    std::vector<TimingTrackSpec> voiceTracks;
    bool hasLyrics = false;

    // Plan and choreography
    CompositionPlan plan;
    ShowVisualDirection direction;
    DirectionMetrics directionMetrics;
    RecipeLibrary recipes;
    std::string recipesFrom;
    SongVisualBrief brief;
    SongVisualPlan visualPlan;
    ThemeCatalog themes;
    SongCharacter character;
    bool hasCharacter = false;
    Transcript transcript;
    TranscriptAlignment transcriptAlignment;
    MediaLibrary mediaLibrary;
    MediaPlan media;
    std::map<std::string, double> preferences; // the preferences the montage used
    MediaSession mediaSession;
    MediaAnalysisSummary mediaAnalysis;
    Choreography choreography;
    PhraseLibrary phrases;
    PhraseShow phraseShow;
    HandShow handShow; // its effects are moved to phraseShow, which is drawn
    MusicEar ear;
    ValidationReport planValidation;
    ValidationReport choreographyValidation;

    // Understanding of the recording (when on)
    bool understood = false;
    SongUnderstanding understanding;
    FigureCatalog figures;
    FigureSemantics semantics;
    PerformanceMap performers;
    CastFromUnderstanding castFromUnderstanding;
    RenderUnderstanding renderUnderstanding;
    bool renderUnderstood = false;

    // The stage director (when on)
    bool stageWanted = false; // asked for, or kept from the previous show
    int artLevel = 3;         // the ArtLevel used (F19 0 .. Full 3)
    bool staged = false;      // and done
    StageSpace stageSpace;
    GlobalStageScore stageScore;
    int stageEdits = 0;
    StageCheck stageCheck; // what the render did with the installation

    // The colour direction (when on)
    bool colorWanted = false;
    bool colored = false;
    ChromaticScore chromatic;
    int colorEdits = 0;
    ColorCheck colorCheck; // the colours the render really showed
    CompositionEvaluation composition; // what those colours say of the composition

    // Sequence
    SequenceSpec spec;
    std::map<std::string, std::string> trackNames; // stable id -> name
    WriteResult write;
    ValidationReport renderValidation;
    RenderSummary render;
    std::vector<TargetCoverage> coverage;
    std::vector<std::string> findings; // what the checks after the render saw, "code: detail"
    std::string resavedPath;
    GenerationSidecar sidecar;

    GenerationRun();
    ~GenerationRun();
    GenerationRun(GenerationRun&&) noexcept;
    GenerationRun& operator=(GenerationRun&&) noexcept;

    [[nodiscard]] StageOutcome& Stage(GenerationStage stage) { return stages[static_cast<int>(stage)]; }
    [[nodiscard]] const StageOutcome& Stage(GenerationStage stage) const { return stages[static_cast<int>(stage)]; }
};

// The stages, in order. Each returns false when the run cannot go on, with the reason
// in its StageOutcome and in `problems`.
[[nodiscard]] bool CheckInputs(GenerationRun& run);
[[nodiscard]] bool LoadLayout(GenerationRun& run);
[[nodiscard]] bool AnalyzeAudio(GenerationRun& run);
[[nodiscard]] bool PrepareLyrics(GenerationRun& run);
[[nodiscard]] bool PlanShow(GenerationRun& run);
[[nodiscard]] bool ChoreographShow(GenerationRun& run);
[[nodiscard]] bool BuildSequence(GenerationRun& run);
// Writes, reopens, validates and renders the temporary file, and publishes the
// sequence and its sidecar only when all of that passed.
[[nodiscard]] bool WriteAndPublish(GenerationRun& run);
// Diagnostics into the report folder, whatever happened before.
void WriteDiagnostics(GenerationRun& run);

// Every stage up to `last`, then the diagnostics.
[[nodiscard]] GenerationRun GenerateShow(const GenerationRequest& request, GenerationStage last = GenerationStage::Publish);

[[nodiscard]] const char* StageId(GenerationStage stage);
[[nodiscard]] bool StageFromId(const std::string& id, GenerationStage& stage);
[[nodiscard]] const char* StageStatusId(StageStatus status);
// The run in words: stages, numbers, findings and what still needs a person.
[[nodiscard]] std::string GenerationReport(const GenerationRun& run);
[[nodiscard]] std::string SummaryJson(const GenerationRun& run);
// What was written, as a stable hash: effects and tracks in order, settings sorted.
[[nodiscard]] std::string SpecHash(const SequenceSpec& spec);

// Saves an opened sequence again through SequenceFile, as xLights does when a person saves
// it, keeping the audio and the timing.
bool ResaveSequence(HeadlessRenderContext& ctx, const SequenceSpec& spec, const std::string& path, std::string& error);

} // namespace composer
