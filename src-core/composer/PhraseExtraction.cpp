#include "composer/GenerationValidator.h"
#include "composer/ShowPhrases.h"
#include "composer/StageCheck.h"
#include "composer/StageDirector.h"
#include "composer/StageSpace.h"
#include "composer/UnderstandingStore.h"
#include "composer/WriterTest.h"
#include "render/HeadlessRenderContext.h"
#include "utils/ExternalHooks.h"
#include "utils/FileUtils.h"

#include <nlohmann/json.hpp>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace composer {

using json = nlohmann::json;

namespace {

bool NamesFile(const std::string& key) {
    return key.find("FILEPICKER") != std::string::npos || key.find("Filename") != std::string::npos;
}

// What the show says and this installation, on this computer, can really play.
void KeepWhatPlays(xLightsShowContext& ctx, const std::string& showDir, SequenceSpec& spec, std::map<std::string, int>& left) {
    std::erase_if(spec.effects, [&](EffectSpec& e) {
        Model* model = ctx.AllModels[e.target];
        if (model == nullptr || (!e.subModel.empty() && model->GetSubModel(e.subModel) == nullptr)) {
            left["on a figure that is not in the layout"]++;
            return true;
        }
        if (ctx.GetEffectManager().GetEffect(e.effect) == nullptr) {
            left["unknown to this xLights: " + e.effect]++;
            return true;
        }
        for (auto& [key, value] : e.settings) {
            value.erase(value.find_last_not_of(" \t") + 1); // "1 " is a number to xLights, not to a check
            if (!NamesFile(key) || value.empty()) {
                continue;
            }
            const std::string found = FileUtils::FixFile(showDir, value);
            if (FileExists(found)) {
                continue;
            }
            if (key == "E_FILEPICKER_SketchBackground") {
                value.clear(); // only the drawing board's picture
                continue;
            }
            if (e.effect == "Pictures" || e.effect == "Video") {
                value = "not-here"; // no name to keep it by: the screen it was on is filled instead
                continue;
            }
            left["its file is not here: " + fs::path(value).filename().string()]++;
            return true;
        }
        std::erase_if(e.settings, [](const auto& kv) { return kv.second.empty(); });
        if (e.effect == "Shader" && std::none_of(e.settings.begin(), e.settings.end(), [](const auto& kv) { return kv.first == "E_0FILEPICKERCTRL_IFS"; })) {
            left["a shader with no file"]++;
            return true;
        }
        return false;
    });
}

} // namespace

int RunPhraseExtraction(const PhraseExtractOptions& o) {
    std::string error;
    if (!ControllersAreInactive(o.showDir, error)) {
        printf("composer-phrases-extract: REFUSED: %s\n", error.c_str());
        return 2;
    }
    std::ifstream in(fs::path(o.showsPath), std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    const json shows = json::parse(text.str(), nullptr, false);
    if (!shows.is_array() || shows.empty()) {
        printf("composer-phrases-extract: REFUSED: %s is not a list of shows\n", o.showsPath.c_str());
        return 2;
    }
    PhraseLibrary library;
    int failed = 0;
    for (const json& s : shows) {
        PhraseSource source;
        source.id = s.value("id", std::string());
        source.name = s.value("name", source.id);
        source.mood = s.value("mood", std::string());
        const std::string sequence = s.value("sequence", std::string());
        const std::string audio = s.value("audio", std::string());
        HeadlessRenderContext ctx;
        if (source.id.empty() || !FileExists(sequence) || !ctx.LoadShowFolder(o.showDir) || !ctx.OpenSequence(sequence)) {
            printf("  %-8s NOT READ: %s\n", source.id.c_str(), sequence.c_str());
            ++failed;
            continue;
        }
        source.sequenceHash = Sha256OfFile(sequence);
        SequenceSpec spec = SpecFromSequence(ctx);
        std::map<std::string, int> left;
        KeepWhatPlays(ctx, o.showDir, spec, left);
        const std::string fingerprint = LayoutFingerprint(ctx);
        if (library.layoutFingerprint.empty()) {
            library.layoutFingerprint = fingerprint;
        }
        const FigureCatalog figures = DescribeFigures(ctx, ExtractCapabilities(ctx, nullptr), true);
        (void)ctx.CloseSequence();
        SongAnalysis analysis;
        if (!audio.empty() && FileExists(audio)) {
            const AnalysisResult heard = AnalyzeSong(audio);
            if (heard.status == AnalysisStatus::Ok) {
                analysis = heard.analysis;
            }
        }
        std::vector<std::string> media;
        for (const json& m : s.value("media", json::array())) {
            if (m.is_string()) {
                media.push_back(m.get<std::string>());
            }
        }
        const int made = AddShowToLibrary(library, source, spec, analysis, media);
        if (made == 0) {
            printf("  %-8s no phrases\n", source.id.c_str());
            continue;
        }
        // How much of the house each phrase really lit, when its show's render is beside it.
        const std::string render = fs::path(sequence).replace_extension(".fseq").string();
        if (FileExists(render)) {
            GlobalStageScore windows;
            windows.durationMS = spec.durationMS;
            const size_t first = library.phrases.size() - static_cast<size_t>(made);
            for (size_t p = first; p < library.phrases.size(); ++p) {
                StageScene scene;
                scene.id = std::to_string(p);
                scene.startMS = library.phrases[p].startMS;
                scene.endMS = library.phrases[p].endMS;
                windows.scenes.push_back(scene);
            }
            const StageCheck seen = CheckStage(render, figures, BuildStageSpace(figures, nullptr), &windows);
            for (const SceneLight& s : seen.scenes) {
                const size_t p = static_cast<size_t>(std::strtoul(s.id.c_str(), nullptr, 10));
                if (p >= first && p < library.phrases.size()) {
                    library.phrases[p].lit = std::round(s.figuresLit * 10) / 10;
                }
            }
        }
        const PhraseSource& read = library.sources.back();
        printf("  %-8s %3d phrases of %5zu effects, %s, %.0f bpm%s, starts %+d ms from the beat (%.2f)\n", read.id.c_str(), made, spec.effects.size(), read.mood.c_str(), read.bpm,
               analysis.energy.empty() ? " (no audio)" : "", read.beatShiftMS, read.beatAgreement);
        for (const auto& [why, n] : left) {
            printf("           %d left out, %s\n", n, why.c_str());
        }
        fflush(stdout);
    }
    if (library.Empty() || !WriteTextFileAtomically(o.outPath, ToJson(library), error)) {
        printf("composer-phrases-extract: NOT WRITTEN %s\n", error.c_str());
        return 1;
    }
    printf("composer-phrases-extract: %zu phrases of %zu shows in %s\n", library.phrases.size(), library.sources.size(), o.outPath.c_str());
    return failed > 0 ? 1 : 0;
}

} // namespace composer
