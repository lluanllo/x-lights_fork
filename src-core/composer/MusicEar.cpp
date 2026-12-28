#include "composer/MusicEar.h"

#include "composer/UnderstandingStore.h"
#include "media/AIModelStore.h"
#include "media/AudioManager.h"
#include "media/StemSeparator.h"
#include "media/kiss_fft/tools/kiss_fftr.h"

#include <nlohmann/json.hpp>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <numeric>
#include <thread>

#if !defined(__APPLE__) && defined(HAVE_ORT)
#define COMPOSER_EAR_ORT 1
#include <onnxruntime_cxx_api.h>
#if defined(_MSC_VER) && !defined(XLIGHTS_CMAKE_BUILD)
#pragma comment(lib, "onnxruntime.lib")
#endif
#endif

// Marks a text for the catalogs; the window translates it when showing.
#define COMPOSER_TEXT(text) text

using nlohmann::json;
namespace fs = std::filesystem;

namespace composer {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr int EAR_RATE = 22050;

// What the beat model was trained on.
constexpr int BEAT_WINDOW = 1024;
constexpr int BEAT_HOP = 441; // 20 ms
constexpr int BEAT_BANDS = 128;
constexpr int BEAT_CHUNK = 1500;
constexpr int BEAT_BORDER = 6;
constexpr double BEAT_FRAME_MS = 20;

fs::path P(const std::string& utf8) {
    return fs::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string S(const fs::path& p) {
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

double Quantile(std::vector<double> v, double q) {
    if (v.empty()) {
        return 0;
    }
    const size_t i = std::min(v.size() - 1, static_cast<size_t>(q * static_cast<double>(v.size() - 1) + 0.5));
    std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(i), v.end());
    return v[i];
}

// Real FFTs of one size over a signal extended by reflection, so that the first frame is
// centred on the first sample.
class Spectrum {
public:
    explicit Spectrum(int size) :
        _size(size), _cfg(kiss_fftr_alloc(size, 0, nullptr, nullptr)), _in(static_cast<size_t>(size)), _out(static_cast<size_t>(size / 2 + 1)), _window(static_cast<size_t>(size)) {
        for (int i = 0; i < size; ++i) {
            _window[static_cast<size_t>(i)] = static_cast<float>(0.5 - 0.5 * std::cos(2 * PI * i / size));
        }
    }
    ~Spectrum() {
        kiss_fftr_free(_cfg);
    }
    Spectrum(const Spectrum&) = delete;
    Spectrum& operator=(const Spectrum&) = delete;

    [[nodiscard]] int Bins() const {
        return _size / 2 + 1;
    }

    const std::vector<kiss_fft_cpx>& At(const std::vector<float>& x, long centre) {
        const long n = static_cast<long>(x.size());
        for (int i = 0; i < _size; ++i) {
            long j = centre - _size / 2 + i;
            if (j < 0) {
                j = -j;
            }
            if (j >= n) {
                j = 2 * (n - 1) - j;
            }
            _in[static_cast<size_t>(i)] = j >= 0 && j < n ? x[static_cast<size_t>(j)] * _window[static_cast<size_t>(i)] : 0.0f;
        }
        kiss_fftr(_cfg, _in.data(), _out.data());
        return _out;
    }

private:
    int _size;
    kiss_fftr_cfg _cfg;
    std::vector<float> _in;
    std::vector<kiss_fft_cpx> _out;
    std::vector<float> _window;
};

double Power(const kiss_fft_cpx& c) {
    return static_cast<double>(c.r) * c.r + static_cast<double>(c.i) * c.i;
}

// How much new sound each 10 ms brings, in all of it and in three bands.
struct Flux {
    double stepMS = 10;
    std::vector<double> all;
    std::array<std::vector<double>, 3> band;
};

constexpr std::array<std::pair<double, double>, 3> DRUM_BANDS = { { { 30, 130 }, { 180, 2500 }, { 6000, 11000 } } };

Flux FluxOf(const std::vector<float>& x, int rate) {
    Flux f;
    constexpr int SIZE = 1024;
    const int hop = rate / 100;
    f.stepMS = 1000.0 * hop / rate;
    if (hop < 1 || static_cast<int>(x.size()) < SIZE) {
        return f;
    }
    Spectrum spectrum(SIZE);
    const int bins = spectrum.Bins();
    const size_t frames = x.size() / static_cast<size_t>(hop) + 1;
    std::array<std::vector<float>, 3> past; // the last frames, in a ring
    f.all.assign(frames, 0);
    for (auto& b : f.band) {
        b.assign(frames, 0);
    }
    for (size_t t = 0; t < frames; ++t) {
        const std::vector<kiss_fft_cpx>& c = spectrum.At(x, static_cast<long>(t) * hop);
        std::vector<float>& now = past[t % 3];
        now.resize(static_cast<size_t>(bins));
        for (int b = 0; b < bins; ++b) {
            now[static_cast<size_t>(b)] = static_cast<float>(std::log1p(100.0 * std::sqrt(Power(c[static_cast<size_t>(b)])) / (SIZE / 2)));
        }
        if (t < 2) {
            continue;
        }
        const std::vector<float>& before = past[(t - 2) % 3];
        std::array<double, 3> sum{};
        std::array<int, 3> count{};
        double total = 0;
        for (int b = 0; b < bins; ++b) {
            const double up = std::max(0.0, static_cast<double>(now[static_cast<size_t>(b)]) - before[static_cast<size_t>(b)]);
            const double hz = static_cast<double>(b) * rate / SIZE;
            total += up;
            for (size_t k = 0; k < DRUM_BANDS.size(); ++k) {
                if (hz >= DRUM_BANDS[k].first && hz < DRUM_BANDS[k].second) {
                    sum[k] += up;
                    ++count[k];
                }
            }
        }
        // The change is seen between this frame and the one two before: it belongs to the middle.
        f.all[t - 1] = total / bins;
        for (size_t k = 0; k < sum.size(); ++k) {
            f.band[k][t - 1] = count[k] > 0 ? sum[k] / count[k] : 0;
        }
    }
    const auto scale = [](std::vector<double>& v) {
        const double top = Quantile(v, 0.995);
        for (double& d : v) {
            d = top > 1e-6 ? d / top : 0;
        }
    };
    scale(f.all);
    for (auto& b : f.band) {
        scale(b);
    }
    return f;
}

std::vector<size_t> Attacks(const std::vector<double>& flux, double threshold) {
    constexpr int BESIDE = 5;
    constexpr int CONTEXT = 30;
    constexpr size_t GAP = 7;
    std::vector<size_t> out;
    std::vector<double> sum(flux.size() + 1, 0);
    for (size_t i = 0; i < flux.size(); ++i) {
        sum[i + 1] = sum[i] + flux[i];
    }
    const int n = static_cast<int>(flux.size());
    for (int i = 0; i < n; ++i) {
        const double v = flux[static_cast<size_t>(i)];
        const int from = std::max(0, i - CONTEXT);
        const int to = std::min(n, i + CONTEXT + 1);
        if (v <= 1.3 * (sum[static_cast<size_t>(to)] - sum[static_cast<size_t>(from)]) / (2 * CONTEXT + 1) + threshold) {
            continue;
        }
        const auto lo = flux.begin() + std::max(0, i - BESIDE);
        const auto hi = flux.begin() + std::min(n, i + BESIDE + 1);
        if (*std::max_element(lo, hi) > v || (!out.empty() && static_cast<size_t>(i) - out.back() < GAP)) {
            continue;
        }
        out.push_back(static_cast<size_t>(i));
    }
    return out;
}

double Around(const std::vector<double>& v, size_t i) {
    const size_t from = i >= 2 ? i - 2 : 0;
    const size_t to = std::min(v.size(), i + 3);
    return from < to ? *std::max_element(v.begin() + static_cast<std::ptrdiff_t>(from), v.begin() + static_cast<std::ptrdiff_t>(to)) : 0;
}

#ifdef COMPOSER_EAR_ORT

// Magnitudes over the filters the model was trained with, read from the file next to it.
std::vector<float> BeatSpectrogram(const std::vector<float>& mono, const std::vector<float>& filters, const AnalysisCancel& cancel) {
    Spectrum spectrum(BEAT_WINDOW);
    const int bins = spectrum.Bins();
    const size_t frames = mono.size() / BEAT_HOP + 1;
    const double norm = 1.0 / std::sqrt(static_cast<double>(BEAT_WINDOW));
    std::vector<std::pair<int, int>> span(BEAT_BANDS, { bins, 0 });
    for (int b = 0; b < bins; ++b) {
        for (int m = 0; m < BEAT_BANDS; ++m) {
            if (filters[static_cast<size_t>(b * BEAT_BANDS + m)] != 0) {
                span[static_cast<size_t>(m)].first = std::min(span[static_cast<size_t>(m)].first, b);
                span[static_cast<size_t>(m)].second = b + 1;
            }
        }
    }
    std::vector<float> out(frames * BEAT_BANDS, 0);
    std::vector<double> magnitude(static_cast<size_t>(bins));
    for (size_t t = 0; t < frames; ++t) {
        if (t % 1000 == 0 && cancel && cancel()) {
            return {};
        }
        const std::vector<kiss_fft_cpx>& c = spectrum.At(mono, static_cast<long>(t) * BEAT_HOP);
        for (int b = 0; b < bins; ++b) {
            magnitude[static_cast<size_t>(b)] = std::sqrt(Power(c[static_cast<size_t>(b)])) * norm;
        }
        for (int m = 0; m < BEAT_BANDS; ++m) {
            double sum = 0;
            for (int b = span[static_cast<size_t>(m)].first; b < span[static_cast<size_t>(m)].second; ++b) {
                sum += magnitude[static_cast<size_t>(b)] * filters[static_cast<size_t>(b * BEAT_BANDS + m)];
            }
            out[t * BEAT_BANDS + static_cast<size_t>(m)] = static_cast<float>(std::log1p(1000.0 * sum));
        }
    }
    return out;
}

bool TrackBeats(const std::vector<float>& mono, const std::string& modelDir, MusicEar& ear, std::string& error, const AnalysisCancel& cancel) {
    std::vector<float> filters(static_cast<size_t>(BEAT_WINDOW / 2 + 1) * BEAT_BANDS);
    {
        std::ifstream in(P(modelDir) / BEAT_FILTERS_FILE, std::ios::binary);
        const std::streamsize bytes = static_cast<std::streamsize>(filters.size() * sizeof(float));
        if (!in.read(reinterpret_cast<char*>(filters.data()), bytes) || in.peek() != std::char_traits<char>::eof()) {
            error = "beat-filters-invalid";
            return false;
        }
    }
    const std::vector<float> spect = BeatSpectrogram(mono, filters, cancel);
    if (spect.empty()) {
        return false;
    }
    const long frames = static_cast<long>(spect.size() / BEAT_BANDS);
    std::vector<long> starts;
    constexpr long STRIDE = BEAT_CHUNK - 2 * BEAT_BORDER;
    for (long at = -BEAT_BORDER; at < frames - BEAT_BORDER; at += STRIDE) {
        starts.push_back(at);
    }
    if (starts.empty()) {
        starts.push_back(-BEAT_BORDER);
    }
    if (frames > STRIDE) {
        starts.back() = frames - (BEAT_CHUNK - BEAT_BORDER);
    }
    std::vector<float> beat(static_cast<size_t>(frames), -1000.0f);
    std::vector<float> down = beat;
    try {
        static Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "xLights_composer_ear");
        Ort::SessionOptions o;
        o.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        o.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
        o.SetIntraOpNumThreads(static_cast<int>(std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u)));
        const fs::path model = P(modelDir) / BEAT_MODEL_FILE;
        Ort::Session session(env, model.native().c_str(), o);
        Ort::AllocatorWithDefaultOptions allocator;
        if (session.GetOutputCount() < 2) {
            error = "beat-model-invalid";
            return false;
        }
        const auto in = session.GetInputNameAllocated(0, allocator);
        const auto out0 = session.GetOutputNameAllocated(0, allocator);
        const auto out1 = session.GetOutputNameAllocated(1, allocator);
        const char* inputs[] = { in.get() };
        const char* outputs[] = { out0.get(), out1.get() };
        const auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const std::array<int64_t, 3> shape = { 1, BEAT_CHUNK, BEAT_BANDS };
        std::vector<float> chunk(static_cast<size_t>(BEAT_CHUNK) * BEAT_BANDS);
        // Backwards, so that where two chunks overlap the first one stays, as in its own code.
        for (auto it = starts.rbegin(); it != starts.rend(); ++it) {
            if (cancel && cancel()) {
                return false;
            }
            const long at = *it;
            std::fill(chunk.begin(), chunk.end(), 0.0f);
            const long from = std::max(0L, at);
            const long to = std::min(frames, at + BEAT_CHUNK);
            std::copy(spect.begin() + from * BEAT_BANDS, spect.begin() + to * BEAT_BANDS, chunk.begin() + (from - at) * BEAT_BANDS);
            Ort::Value input = Ort::Value::CreateTensor<float>(memory, chunk.data(), chunk.size(), shape.data(), shape.size());
            const auto result = session.Run(Ort::RunOptions{ nullptr }, inputs, &input, 1, outputs, 2);
            if (result[0].GetTensorTypeAndShapeInfo().GetElementCount() < static_cast<size_t>(BEAT_CHUNK) || result[1].GetTensorTypeAndShapeInfo().GetElementCount() < static_cast<size_t>(BEAT_CHUNK)) {
                error = "beat-model-invalid";
                return false;
            }
            const float* b = result[0].GetTensorData<float>();
            const float* d = result[1].GetTensorData<float>();
            for (long t = std::max(0L, at + BEAT_BORDER); t < std::min(frames, at + BEAT_CHUNK - BEAT_BORDER); ++t) {
                beat[static_cast<size_t>(t)] = b[t - at];
                down[static_cast<size_t>(t)] = d[t - at];
            }
        }
    } catch (const Ort::Exception& e) {
        error = std::string("beat-model:") + e.what();
        return false;
    }
    for (double f : PickBeatPeaks(beat).frames) {
        ear.beats.push_back(static_cast<int>(std::lround(f * BEAT_FRAME_MS)));
    }
    if (!ear.beats.empty()) {
        for (double f : PickBeatPeaks(down).frames) {
            const double ms = f * BEAT_FRAME_MS;
            const int nearest = *std::min_element(ear.beats.begin(), ear.beats.end(), [&](int a, int b) { return std::abs(a - ms) < std::abs(b - ms); });
            if (ear.downbeats.empty() || ear.downbeats.back() < nearest) {
                ear.downbeats.push_back(nearest);
            }
        }
    }
    return true;
}

#endif

} // namespace

double MusicEar::BeatMS() const {
    std::vector<double> gaps;
    for (size_t i = 1; i < beats.size(); ++i) {
        gaps.push_back(beats[i] - beats[i - 1]);
    }
    return Quantile(std::move(gaps), 0.5);
}

const char* PaceId(Pace pace) {
    switch (pace) {
    case Pace::Calm:
        return "calm";
    case Pace::Medium:
        return "medium";
    case Pace::Lively:
        return "lively";
    }
    return "medium";
}

bool PaceFromId(const std::string& id, Pace& pace) {
    for (Pace p : { Pace::Calm, Pace::Medium, Pace::Lively }) {
        if (id == PaceId(p)) {
            pace = p;
            return true;
        }
    }
    return false;
}

PeakPick PickBeatPeaks(const std::vector<float>& logits) {
    PeakPick out;
    const int n = static_cast<int>(logits.size());
    std::vector<int> group;
    const auto flush = [&]() {
        if (group.empty()) {
            return;
        }
        const double mean = std::accumulate(group.begin(), group.end(), 0.0) / static_cast<double>(group.size());
        const int i = static_cast<int>(std::lround(mean));
        double shift = 0;
        if (i > 0 && i < n - 1) {
            // The top of a parabola through three frames: finer than the 20 ms the model gives.
            const double a = logits[static_cast<size_t>(i - 1)];
            const double b = logits[static_cast<size_t>(i)];
            const double c = logits[static_cast<size_t>(i + 1)];
            const double q = a - 2 * b + c;
            shift = q < 0 ? std::clamp(0.5 * (a - c) / q, -0.5, 0.5) : 0;
        }
        out.frames.push_back(i + shift);
        group.clear();
    };
    for (int i = 0; i < n; ++i) {
        const float v = logits[static_cast<size_t>(i)];
        if (v <= 0 || *std::max_element(logits.begin() + std::max(0, i - 3), logits.begin() + std::min(n, i + 4)) > v) {
            continue;
        }
        if (!group.empty() && i - group.back() > 1) {
            flush();
        }
        group.push_back(i);
    }
    flush();
    return out;
}

std::vector<float> ResampleMono(const float* left, const float* right, long count, long rate, long wanted) {
    std::vector<float> out;
    if (left == nullptr || count <= 0 || rate <= 0 || wanted <= 0) {
        return out;
    }
    // A windowed sinc, cut below half of the lower rate.
    constexpr int ZEROS = 16;
    constexpr int STEPS = 256;
    const double ratio = static_cast<double>(rate) / static_cast<double>(wanted);
    const double cut = 0.95 * std::min(1.0, 1.0 / ratio);
    const int half = static_cast<int>(std::ceil(ZEROS / cut));
    std::vector<float> kernel(static_cast<size_t>(half) * STEPS + 2, 0);
    for (size_t i = 0; i < kernel.size(); ++i) {
        const double x = static_cast<double>(i) / STEPS;
        const double w = x < half ? 0.5 + 0.5 * std::cos(PI * x / half) : 0;
        const double a = PI * x * cut;
        kernel[i] = static_cast<float>(cut * w * (a > 1e-9 ? std::sin(a) / a : 1));
    }
    out.resize(static_cast<size_t>(static_cast<double>(count) / ratio));
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = static_cast<double>(i) * ratio;
        const long from = std::max(0L, static_cast<long>(std::ceil(at)) - half + 1);
        const long to = std::min(count - 1, static_cast<long>(std::floor(at)) + half - 1);
        double sum = 0;
        for (long j = from; j <= to; ++j) {
            const float v = right != nullptr ? 0.5f * (left[j] + right[j]) : left[j];
            sum += static_cast<double>(v) * kernel[static_cast<size_t>(std::abs(static_cast<double>(j) - at) * STEPS + 0.5)];
        }
        out[i] = static_cast<float>(sum);
    }
    return out;
}

// The model may count twice as fast, or half as fast, in one part of a song. The count that
// covers more of the song is kept for all of it.
void KeepOneCount(MusicEar& ear) {
    const double middle = ear.BeatMS();
    if (ear.beats.size() < 8 || middle <= 0) {
        return;
    }
    const auto beside = [](double gap, double of) { return std::abs(gap / of - 1) < 0.2; };
    double period = middle;
    double most = 0;
    for (const double p : { middle, middle / 2, middle * 2 }) {
        double covered = 0;
        for (size_t i = 1; i < ear.beats.size(); ++i) {
            const int gap = ear.beats[i] - ear.beats[i - 1];
            covered += beside(gap, p) ? gap : 0;
        }
        // Nobody taps five times a second.
        covered *= p < 300 || p > 1000 ? 0.5 : 1;
        if (covered > most * 1.05) {
            most = covered;
            period = p;
        }
    }
    const std::vector<int> in = std::move(ear.beats);
    ear.beats = { in.front() };
    const auto first = [&](int t) { return std::binary_search(ear.downbeats.begin(), ear.downbeats.end(), t); };
    const auto gap = [&](size_t i) { return static_cast<double>(in[i + 1] - in[i]); };
    for (size_t i = 0; i + 1 < in.size();) {
        size_t end = i;
        while (end + 1 < in.size() && beside(gap(end), period / 2)) {
            ++end;
        }
        if (end - i < 2) {
            if (beside(gap(i), period * 2)) {
                ear.beats.push_back(in[i] + (in[i + 1] - in[i]) / 2);
            }
            ear.beats.push_back(in[++i]);
            continue;
        }
        // Every second beat of the run, counted from the end that keeps more first beats.
        int kept[2] = { 0, 0 };
        for (size_t k = i; k <= end; ++k) {
            kept[(k - i) % 2] += first(in[k]) ? 1 : 0;
        }
        const size_t phase = (end - i) % 2 == 1 && kept[1] > kept[0] ? 1 : 0;
        for (size_t k = i + 1; k <= end; ++k) {
            if ((k - i) % 2 == phase || k == end) {
                ear.beats.push_back(in[k]);
            }
        }
        i = end;
    }
    std::erase_if(ear.downbeats, [&](int t) { return !std::binary_search(ear.beats.begin(), ear.beats.end(), t); });
}

// The model hears first beats, now and then two in a bar or none. A song keeps its bar: the
// length and the phase that agree best with what was heard along all of it are its bars, and the
// phase moves only where the music insists.
void CountBars(MusicEar& ear) {
    constexpr double MOVED = 2.5;
    ear.beatsPerBar = 0;
    ear.barAgreement = 0;
    const size_t n = ear.beats.size();
    if (n < 8 || ear.downbeats.size() < 3) {
        return;
    }
    std::vector<int> best;
    for (const int length : { 4, 3 }) {
        const size_t m = static_cast<size_t>(length);
        std::vector<double> score(m, 0);
        std::vector<std::vector<size_t>> from(n, std::vector<size_t>(m, 0));
        for (size_t i = 0; i < n; ++i) {
            const bool heard = std::binary_search(ear.downbeats.begin(), ear.downbeats.end(), ear.beats[i]);
            const size_t top = static_cast<size_t>(std::max_element(score.begin(), score.end()) - score.begin());
            std::vector<double> now(m);
            // Music in two gives a first beat in the middle of a bar of four: no contradiction.
            const auto against = [&](size_t p) { return m == 4 && p == 2 ? 0.0 : -1.0; };
            for (size_t p = 0; p < m; ++p) {
                const size_t before = (p + m - 1) % m;
                const bool goesOn = i == 0 || score[before] >= score[top] - MOVED;
                from[i][p] = goesOn ? before : top;
                now[p] = (i == 0 ? 0 : goesOn ? score[before] : score[top] - MOVED) + (p == 0 ? (heard ? 1 : -0.5) : (heard ? against(p) : 0));
            }
            score = std::move(now);
        }
        size_t p = static_cast<size_t>(std::max_element(score.begin(), score.end()) - score.begin());
        const double agreement = score[p] / static_cast<double>(n) * length;
        if (agreement <= ear.barAgreement || agreement < 0.25) {
            continue;
        }
        ear.barAgreement = std::round(std::min(1.0, agreement) * 100) / 100;
        ear.beatsPerBar = length;
        best.clear();
        for (size_t i = n; i-- > 0;) {
            if (p == 0) {
                best.push_back(ear.beats[i]);
            }
            p = from[i][p];
        }
        std::reverse(best.begin(), best.end());
    }
    if (ear.beatsPerBar > 0) {
        ear.downbeats = std::move(best);
    }
}

void HearDrums(const std::vector<float>& mono, int rate, std::vector<EarHit>& hits) {
    hits.clear();
    const Flux f = FluxOf(mono, rate);
    // A deep kick moves a handful of frequencies: over all of them it would be lost.
    std::vector<double> both = f.all;
    for (size_t i = 0; i < both.size(); ++i) {
        both[i] = std::max(both[i], f.band[0][i]);
    }
    for (size_t i : Attacks(both, 0.12)) {
        EarHit h;
        h.timeMS = static_cast<int>(std::lround(static_cast<double>(i) * f.stepMS));
        h.strength = std::min(1.0, both[i]);
        const double kick = Around(f.band[0], i);
        const double snare = Around(f.band[1], i);
        const double cymbal = Around(f.band[2], i);
        // A kick moves the low end alone; a snare fills the middle, with or without the top.
        h.drum = kick >= snare && kick >= 0.35 ? DrumKind::Kick : snare >= 0.35 && snare >= 0.6 * cymbal ? DrumKind::Snare : cymbal > kick ? DrumKind::Cymbal : DrumKind::Kick;
        hits.push_back(h);
    }
}

void HearNotes(const std::vector<float>& mono, int rate, std::vector<EarHit>& hits) {
    hits.clear();
    const Flux f = FluxOf(mono, rate);
    for (size_t i : Attacks(f.all, 0.3)) {
        EarHit h;
        h.timeMS = static_cast<int>(std::lround(static_cast<double>(i) * f.stepMS));
        h.strength = std::min(1.0, f.all[i]);
        hits.push_back(h);
    }
}

// A singer is mixed in the centre; the voices behind are spread to the sides. How far a song's
// voice leaves the centre tells the two apart, and grows with every voice added. A voice with
// the same effect on it all along has only one width: there no choir is claimed.
void HearVoices(const std::vector<float>& left, const std::vector<float>& right, int rate, MusicEar& ear) {
    constexpr int SIZE = 4096;
    constexpr double FRAME_MS = 50;
    constexpr double CLEAR_DB = 6.5; // between the lead's width and the choir's
    ear.voices.clear();
    ear.choirSplit = 0;
    const size_t n = std::min(left.size(), right.size());
    if (rate <= 0 || n < SIZE) {
        return;
    }
    std::vector<float> mid(n), side(n);
    for (size_t i = 0; i < n; ++i) {
        mid[i] = 0.5f * (left[i] + right[i]);
        side[i] = 0.5f * (left[i] - right[i]);
    }
    Spectrum spectrum(SIZE);
    const double hop = rate * FRAME_MS / 1000;
    const size_t frames = static_cast<size_t>(static_cast<double>(n) / hop);
    const int from = static_cast<int>(150.0 * SIZE / rate), to = std::min(spectrum.Bins(), static_cast<int>(6000.0 * SIZE / rate));
    std::vector<double> m(frames), s(frames);
    const auto band = [&](const std::vector<float>& x, size_t t) {
        const std::vector<kiss_fft_cpx>& c = spectrum.At(x, std::lround(static_cast<double>(t) * hop));
        double sum = 0;
        for (int b = from; b < to; ++b) {
            sum += Power(c[static_cast<size_t>(b)]);
        }
        return sum;
    };
    for (size_t t = 0; t < frames; ++t) {
        m[t] = band(mid, t);
        s[t] = band(side, t);
    }
    std::vector<double> width(frames), level(frames);
    for (size_t t = 0; t < frames; ++t) {
        double a = 0, b = 0;
        for (size_t k = t >= 3 ? t - 3 : 0; k < std::min(frames, t + 4); ++k) {
            a += m[k];
            b += s[k];
        }
        level[t] = a + b;
        width[t] = std::max(-60.0, 10 * std::log10((b + 1e-9) / (a + 1e-9)));
    }
    const double loud = Quantile(level, 0.95);
    if (loud < 1e-3) {
        return;
    }
    std::vector<double> sung;
    std::vector<int> count(frames, -1);
    for (size_t t = 0; t < frames; ++t) {
        if (level[t] > loud * 0.002) {
            count[t] = 0;
            sung.push_back(width[t]);
        }
    }
    std::sort(sung.begin(), sung.end());
    if (sung.size() >= 100) {
        std::vector<double> sum(sung.size() + 1, 0);
        for (size_t i = 0; i < sung.size(); ++i) {
            sum[i + 1] = sum[i] + sung[i];
        }
        const double all = static_cast<double>(sung.size());
        double best = 0, split = 0, apart = 0;
        for (size_t i = sung.size() / 20; i < sung.size() - sung.size() / 20; ++i) {
            const double low = sum[i] / std::max<double>(1, static_cast<double>(i));
            const double high = (sum.back() - sum[i]) / (all - static_cast<double>(i));
            const double between = static_cast<double>(i) * (all - static_cast<double>(i)) / (all * all) * (high - low) * (high - low);
            if (between > best) {
                best = between;
                split = sung[i];
                apart = high - low;
            }
        }
        if (apart >= CLEAR_DB) {
            ear.choirSplit = split;
            for (size_t t = 0; t < frames; ++t) {
                if (count[t] == 0 && width[t] > split) {
                    count[t] = width[t] > -5 ? 3 : width[t] > -8.5 ? 2 : 1;
                }
            }
        }
    }
    // The count that lasts: the middle one of three quarters of a second.
    std::vector<int> steady = count;
    for (size_t t = 0; t < frames; ++t) {
        if (count[t] < 0) {
            continue;
        }
        std::vector<double> beside;
        for (size_t k = t >= 7 ? t - 7 : 0; k < std::min(frames, t + 8); ++k) {
            if (count[k] >= 0) {
                beside.push_back(count[k]);
            }
        }
        steady[t] = static_cast<int>(Quantile(std::move(beside), 0.5));
    }
    for (size_t t = 0; t < frames; ++t) {
        if (steady[t] < 0) {
            continue;
        }
        const int at = static_cast<int>(std::lround(static_cast<double>(t) * FRAME_MS));
        const int end = at + static_cast<int>(FRAME_MS);
        if (!ear.voices.empty() && at - ear.voices.back().endMS <= 300 && ear.voices.back().choir == steady[t]) {
            ear.voices.back().endMS = end;
        } else {
            ear.voices.push_back({ at, end, steady[t], 0 });
        }
    }
    // A change of less than half a second belongs to what it interrupts.
    for (size_t i = 1; i < ear.voices.size();) {
        VoiceSpan& before = ear.voices[i - 1];
        const VoiceSpan& v = ear.voices[i];
        if (v.startMS - before.endMS <= 300 && (v.endMS - v.startMS < 500 || v.choir == before.choir)) {
            before.endMS = v.endMS;
            ear.voices.erase(ear.voices.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
    std::erase_if(ear.voices, [](const VoiceSpan& v) { return v.endMS - v.startMS < 200; });
    for (VoiceSpan& v : ear.voices) {
        std::vector<double> w;
        for (size_t t = static_cast<size_t>(v.startMS / FRAME_MS); t < std::min(frames, static_cast<size_t>(v.endMS / FRAME_MS)); ++t) {
            w.push_back(width[t]);
        }
        v.width = std::round(Quantile(std::move(w), 0.5) * 10) / 10;
    }
}

// The beats alone do not say it: a carol in three is counted as fast as a dance. The drums do.
void FeelPace(MusicEar& ear) {
    ear.pace = Pace::Medium;
    if (!ear.HasStems() || ear.durationMS <= 0) {
        return;
    }
    const auto strong = std::count_if(ear.drums.begin(), ear.drums.end(), [](const EarHit& h) { return h.strength > 0.4; });
    ear.drumsPerSecond = std::round(static_cast<double>(strong) * 100000.0 / ear.durationMS) / 100;
    if (ear.drumLevel < -12) {
        ear.pace = static_cast<double>(ear.notes.size()) * 1000.0 / ear.durationMS < 1.5 ? Pace::Calm : Pace::Medium;
    } else if (ear.drumsPerSecond >= 2.1) {
        ear.pace = Pace::Lively;
    }
}

std::string ToJson(const MusicEar& ear) {
    const auto hits = [](const std::vector<EarHit>& v) {
        json out = json::array();
        for (const EarHit& h : v) {
            out.push_back({ h.timeMS, std::round(h.strength * 1000) / 1000, static_cast<int>(h.drum) });
        }
        return out;
    };
    json voices = json::array();
    for (const VoiceSpan& v : ear.voices) {
        voices.push_back({ v.startMS, v.endMS, v.choir, v.width });
    }
    return json{ { "kind", "composer-ear" }, { "schemaVersion", ear.schemaVersion }, { "audioHash", ear.audioHash }, { "models", ear.models }, { "durationMS", ear.durationMS },
                 { "beats", ear.beats }, { "downbeats", ear.downbeats }, { "beatsPerBar", ear.beatsPerBar }, { "barAgreement", ear.barAgreement }, { "drums", hits(ear.drums) }, { "notes", hits(ear.notes) },
                 { "voices", voices }, { "choirSplit", ear.choirSplit }, { "drumLevel", ear.drumLevel }, { "drumsPerSecond", ear.drumsPerSecond }, { "pace", PaceId(ear.pace) } }
        .dump();
}

bool FromJson(const std::string& text, MusicEar& ear, std::string& error) {
    const json root = json::parse(text, nullptr, false);
    MusicEar e;
    try {
        if (root.is_discarded() || !root.is_object() || root.value("kind", std::string()) != "composer-ear") {
            error = "not what an ear heard";
            return false;
        }
        if (root.at("schemaVersion").get<int>() != MUSIC_EAR_SCHEMA_VERSION) {
            error = "another version";
            return false;
        }
        e.audioHash = root.at("audioHash").get<std::string>();
        e.models = root.at("models").get<std::string>();
        e.durationMS = root.at("durationMS").get<int>();
        e.beats = root.at("beats").get<std::vector<int>>();
        e.downbeats = root.at("downbeats").get<std::vector<int>>();
        e.beatsPerBar = root.value("beatsPerBar", 0);
        e.barAgreement = root.value("barAgreement", 0.0);
        const auto hits = [&](const char* key) {
            std::vector<EarHit> out;
            for (const json& h : root.at(key)) {
                out.push_back({ h.at(0).get<int>(), h.at(1).get<double>(), static_cast<DrumKind>(std::clamp(h.at(2).get<int>(), 0, 2)) });
            }
            return out;
        };
        e.drums = hits("drums");
        e.notes = hits("notes");
        for (const json& v : root.at("voices")) {
            e.voices.push_back({ v.at(0).get<int>(), v.at(1).get<int>(), std::clamp(v.at(2).get<int>(), 0, 3), v.at(3).get<double>() });
        }
        e.choirSplit = root.value("choirSplit", 0.0);
        e.drumLevel = root.value("drumLevel", 0.0);
        e.drumsPerSecond = root.value("drumsPerSecond", 0.0);
        if (!PaceFromId(root.value("pace", std::string()), e.pace) || !std::is_sorted(e.beats.begin(), e.beats.end()) || !std::is_sorted(e.downbeats.begin(), e.downbeats.end())) {
            error = "values out of order";
            return false;
        }
    } catch (const json::exception& x) {
        error = x.what();
        return false;
    }
    ear = std::move(e);
    return true;
}

EarStatus HearSong(const std::string& audioPath, const std::string& audioHash, const std::string& modelDir, const std::string& cachePath, MusicEar& ear, std::string& error, const AnalysisProgress& progress, const AnalysisCancel& cancel) {
    ear = MusicEar();
    std::error_code ec;
    const auto has = [&](const char* name) { return !modelDir.empty() && fs::is_regular_file(P(modelDir) / name, ec); };
    const bool beats = has(BEAT_MODEL_FILE) && has(BEAT_FILTERS_FILE);
    const bool stems = has(AIModelStore::kDemucsOnnxModelName);
    if (!beats) {
        error = "no beat model in " + modelDir;
        return EarStatus::NoModel;
    }
#ifndef COMPOSER_EAR_ORT
    (void)audioPath, (void)audioHash, (void)cachePath, (void)stems, (void)progress, (void)cancel;
    error = "this build cannot run the models";
    return EarStatus::NoModel;
#else
    const std::string wanted = stems ? "beats+stems" : "beats";
    if (std::ifstream in(P(cachePath), std::ios::binary); in) {
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string why;
        if (FromJson(text, ear, why) && ear.audioHash == audioHash && ear.models == wanted) {
            return EarStatus::Ok;
        }
        ear = MusicEar();
    }
    const auto say = [&](int percent, const char* stage) {
        if (progress) {
            progress(percent, stage);
        }
    };
    say(0, "decode");
    AudioManager audio(audioPath);
    if (!audio.IsOk() || audio.GetTrackSize() <= 0 || audio.GetRate() <= 0) {
        error = "audio-unreadable";
        return EarStatus::Failed;
    }
    const long count = audio.GetTrackSize();
    const long rate = audio.GetRate();
    // The raw copy of the samples exists only once asked for: reading it before waits for ever.
    (void)audio.EnsureFilteredAudioData(AUDIOSAMPLETYPE::RAW, 0, 0);
    const float* left = audio.GetRawLeftDataPtr(0);
    const float* right = audio.GetRawRightDataPtr(0);
    if (left == nullptr) {
        error = "audio-unreadable";
        return EarStatus::Failed;
    }
    ear.audioHash = audioHash;
    ear.models = wanted;
    ear.durationMS = static_cast<int>(audio.LengthMS());
    say(5, "beats");
    if (!TrackBeats(ResampleMono(left, right, count, rate, EAR_RATE), modelDir, ear, error, cancel)) {
        return error.empty() ? EarStatus::Cancelled : EarStatus::Failed;
    }
    KeepOneCount(ear);
    CountBars(ear);
    if (stems) {
        StemOutput out;
        std::atomic<bool> stop{ false };
        const auto step = [&](int percent) {
            say(20 + percent * 7 / 10, "stems");
            stop = stop || (cancel && cancel());
        };
        if (!SeparateStems(&audio, S(P(modelDir) / AIModelStore::kDemucsOnnxModelName), out, StemSeparatorOptions{}, step, &stop)) {
            if (stop) {
                return EarStatus::Cancelled;
            }
            // The beats are good without them. Not kept: next time the parts are tried again.
            spdlog::warn("Composer ear: the parts of the song could not be separated, only its beats are used");
            ear.models = "beats";
            FeelPace(ear);
            return EarStatus::Ok;
        }
        say(92, "listening");
        const auto part = [&](const std::vector<float>& l, const std::vector<float>& r) {
            return ResampleMono(l.data(), r.size() == l.size() ? r.data() : nullptr, static_cast<long>(l.size()), out.sampleRate, EAR_RATE);
        };
        const auto power = [](const std::vector<float>& v) {
            double sum = 0;
            for (float x : v) {
                sum += static_cast<double>(x) * x;
            }
            return v.empty() ? 0.0 : sum / static_cast<double>(v.size());
        };
        const std::vector<float> drums = part(out.drumsL, out.drumsR);
        const std::vector<float> notes = part(out.otherL, out.otherR);
        const double total = power(drums) + power(notes) + power(part(out.bassL, out.bassR)) + power(part(out.vocalsL, out.vocalsR));
        ear.drumLevel = std::round(std::max(-60.0, 10 * std::log10(power(drums) / (total + 1e-12) + 1e-9)) * 10) / 10;
        if (ear.drumLevel > NO_DRUMS_DB) {
            HearDrums(drums, EAR_RATE, ear.drums);
        }
        HearNotes(notes, EAR_RATE, ear.notes);
        const auto one = [&](const std::vector<float>& v) { return ResampleMono(v.data(), nullptr, static_cast<long>(v.size()), out.sampleRate, EAR_RATE); };
        HearVoices(one(out.vocalsL), one(out.vocalsR), EAR_RATE, ear);
    }
    FeelPace(ear);
    if (!cachePath.empty()) {
        std::string why;
        if (!WriteTextFileAtomically(cachePath, ToJson(ear), why)) {
            spdlog::warn("Composer ear: {} was not kept: {}", cachePath, why);
        }
    }
    say(100, "done");
    return EarStatus::Ok;
#endif
}

void ApplyEar(const MusicEar& ear, SongAnalysis& a) {
    if (!ear.HasBeats()) {
        return;
    }
    std::erase_if(a.events, [](const MusicalEvent& e) {
        return (e.type == MusicalEventType::Beat || e.type == MusicalEventType::Downbeat) && e.provenance == Provenance::Detected;
    });
    const auto sectionAt = [&](int t) {
        for (size_t i = 0; i < a.sections.size(); ++i) {
            if (t >= a.sections[i].startMS && t < a.sections[i].endMS) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    const auto strengthAt = [&](int t) {
        const auto it = std::lower_bound(a.energy.begin(), a.energy.end(), t, [](const EnergyPoint& p, int at) { return p.timeMS < at; });
        return it == a.energy.end() ? 0.0 : it->intensity;
    };
    // A section that begins between two bars begins on the nearest of them.
    if (ear.downbeats.size() >= 4) {
        const auto snap = [&](int t) {
            const auto it = std::lower_bound(ear.downbeats.begin(), ear.downbeats.end(), t);
            int best = it == ear.downbeats.end() ? ear.downbeats.back() : *it;
            if (it != ear.downbeats.begin() && std::abs(*(it - 1) - t) <= std::abs(best - t)) {
                best = *(it - 1);
            }
            return std::abs(best - t) <= 2500 ? best : t;
        };
        for (size_t i = 1; i < a.sections.size(); ++i) {
            SongSection& now = a.sections[i];
            SongSection& before = a.sections[i - 1];
            const int at = snap(now.startMS);
            if (now.provenance != Provenance::Detected || before.endMS != now.startMS || at - before.startMS < 3000 || now.endMS - at < 3000) {
                continue;
            }
            for (MusicalEvent& e : a.events) {
                if ((e.type == MusicalEventType::SectionStart || e.type == MusicalEventType::SectionEnd) && e.timeMS == now.startMS && e.provenance == Provenance::Detected) {
                    e.timeMS = at;
                }
            }
            before.endMS = now.startMS = at;
        }
    }
    // Where a person put a beat there is no other one beside it.
    std::map<MusicalEventType, std::vector<int>> theirs;
    for (const MusicalEvent& e : a.events) {
        if (e.type == MusicalEventType::Beat || e.type == MusicalEventType::Downbeat) {
            theirs[e.type].push_back(e.timeMS);
        }
    }
    const auto taken = [&](MusicalEventType type, int t) {
        const std::vector<int>& v = theirs[type];
        return std::any_of(v.begin(), v.end(), [&](int x) { return std::abs(x - t) <= 100; });
    };
    int index = 0;
    int position = -1;
    for (int t : ear.beats) {
        const bool first = std::binary_search(ear.downbeats.begin(), ear.downbeats.end(), t);
        position = first ? 0 : position >= 0 ? position + 1 : -1;
        MusicalEvent e;
        e.timeMS = t;
        e.type = MusicalEventType::Beat;
        e.intensity = strengthAt(t);
        e.confidence = 0.9;
        e.sectionIndex = sectionAt(t);
        e.source = "beat-model";
        e.beatIndex = index++;
        e.barPosition = position;
        if (!taken(e.type, t)) {
            a.events.push_back(e);
        }
        if (first && !taken(MusicalEventType::Downbeat, t)) {
            e.type = MusicalEventType::Downbeat;
            e.confidence = std::max(0.5, ear.barAgreement);
            a.events.push_back(e);
        }
    }
    std::stable_sort(a.events.begin(), a.events.end(), [](const MusicalEvent& x, const MusicalEvent& y) { return std::pair(x.timeMS, static_cast<int>(x.type)) < std::pair(y.timeMS, static_cast<int>(y.type)); });
    a.globalBpm = std::round(6000000.0 / ear.BeatMS()) / 100;
    a.bpmConfidence = 0.9;
    a.beatsPerBar = ear.beatsPerBar;
    a.barConfidence = ear.barAgreement;
    a.tempoCandidates = { { a.globalBpm, 1.0, "beat-model" } };
    a.appliedTempoFactor = 1;
    ApplyCorrections(a);
}

std::vector<VoiceDef> CastFromEar(const MusicEar& ear, LyricAlignment& alignment, const std::vector<std::string>& lead, const std::vector<std::string>& choir) {
    // One voice more is not a passing echo: it has to last over the line.
    constexpr double OVER_THE_LINE = 0.45;
    const std::array<const char*, 4> names = { COMPOSER_TEXT("Lead voice"), COMPOSER_TEXT("Choir 1"), COMPOSER_TEXT("Choir 2"), COMPOSER_TEXT("Choir 3") };
    std::array<std::string, 4> ids;
    for (size_t i = 0; i < names.size(); ++i) {
        ids[i] = VoiceIdOf(names[i]);
    }
    std::array<int, 4> lines{};
    for (AlignedPhrase& p : alignment.phrases) {
        if (p.startMS < 0 || p.endMS <= p.startMS || p.instrumental || !p.voices.empty()) {
            continue;
        }
        std::array<double, 4> heard{}; // at least that many voices behind the lead
        for (const VoiceSpan& v : ear.voices) {
            const double both = std::min(v.endMS, p.endMS) - std::max(v.startMS, p.startMS);
            for (int k = 1; both > 0 && k <= v.choir; ++k) {
                heard[static_cast<size_t>(k)] += both;
            }
        }
        int count = 0;
        for (int k = 1; k <= 3; ++k) {
            count = heard[static_cast<size_t>(k)] >= OVER_THE_LINE * (p.endMS - p.startMS) ? k : count;
        }
        const size_t first = p.text.find_first_not_of(" \t"), last = p.text.find_last_not_of(" \t.,!?");
        const bool answer = first != std::string::npos && p.text[first] == '(' && p.text[last] == ')' && p.text.find(')') == last;
        count = answer ? std::max(1, count) : count;
        for (int k = answer ? 1 : 0; k <= count; ++k) {
            p.voices.push_back(ids[static_cast<size_t>(k)]);
            ++lines[static_cast<size_t>(k)];
        }
        p.voice = p.voices.front();
        p.voiceSource = "understanding";
    }
    std::vector<VoiceDef> cast;
    for (size_t i = 0; i < names.size(); ++i) {
        if (lines[i] == 0) {
            continue;
        }
        VoiceDef v;
        v.id = ids[i];
        v.name = names[i];
        v.role = i == 0 ? VoiceRole::Lead : i == 1 ? VoiceRole::Second : VoiceRole::Extra;
        v.source = "ear";
        if (i == 0) {
            v.faces = lead;
        } else if (i <= choir.size()) {
            v.faces = { choir[i - 1] };
        }
        cast.push_back(std::move(v));
    }
    return cast;
}

} // namespace composer
