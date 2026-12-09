#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

struct AnalysisResult
{
    bool ok = false;
    juce::String error;
    double bpm = 0.0;
    float bpmConfidence = 0.f;
    int keyIndex = -1;          // 0 = C ... 11 = B
    bool minor = false;
    float keyConfidence = 0.f;

    juce::String keyName() const
    {
        static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        if (keyIndex < 0) return "--";
        return juce::String(n[keyIndex]) + (minor ? " Minor" : " Major");
    }
    juce::String scaleName() const { return keyIndex < 0 ? "--" : (minor ? "Minor" : "Major"); }
};

/** Offline BPM (onset autocorrelation + harmonic comb) and key (chroma + Krumhansl-Schmuckler). */
struct Analyzer
{
    using StopFn = std::function<bool()>;

    static AnalysisResult analyse(const juce::File& file, const StopFn& stop)
    {
        AnalysisResult r;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(file));
        if (rd == nullptr) { r.error = "Cannot read audio file"; return r; }

        const double sr = rd->sampleRate;
        const auto total = rd->lengthInSamples;
        const auto n = std::min<juce::int64>(total, (juce::int64)(sr * 360.0)); // analyse up to 6 min
        if (n < (juce::int64)(sr * 2.0)) { r.error = "Audio too short to analyse"; return r; }

        std::vector<float> mono((size_t) n, 0.f);
        const int numCh = (int) juce::jmax<juce::uint32>(1, rd->numChannels);
        juce::AudioBuffer<float> buf(numCh, 65536);
        float peak = 0.f;
        for (juce::int64 pos = 0; pos < n;)
        {
            if (stop()) return r;
            const int num = (int) std::min<juce::int64>(65536, n - pos);
            rd->read(&buf, 0, num, pos, true, numCh > 1);
            for (int ch = 0; ch < numCh; ++ch)
            {
                const float* src = buf.getReadPointer(ch);
                for (int i = 0; i < num; ++i) mono[(size_t)(pos + i)] += src[i] / (float) numCh;
            }
            pos += num;
        }
        for (auto v : mono) peak = juce::jmax(peak, std::abs(v));
        if (peak < 1.0e-4f) { r.error = "Audio is silent"; return r; }

        detectBpm(mono, sr, r, stop);
        if (stop()) return r;
        detectKey(mono, sr, r, stop);
        r.ok = (r.keyIndex >= 0 || r.bpm > 0.0);
        if (! r.ok) r.error = "Analysis failed";
        return r;
    }

private:
    static void detectBpm(const std::vector<float>& x, double sr, AnalysisResult& r, const StopFn& stop)
    {
        constexpr int order = 10, N = 1 << order, hop = 512;
        if (x.size() < (size_t)(N * 64)) return;

        juce::dsp::FFT fft(order);
        juce::dsp::WindowingFunction<float> win((size_t) N, juce::dsp::WindowingFunction<float>::hann);
        std::vector<float> buf(2 * N), prev(N / 2, 0.f), env;
        const int kMax = juce::jmin(N / 2 - 1, (int)(5000.0 * N / sr));

        for (size_t p = 0; p + N <= x.size(); p += hop)
        {
            if (stop()) return;
            std::memcpy(buf.data(), x.data() + p, N * sizeof(float));
            std::fill(buf.begin() + N, buf.end(), 0.f);
            win.multiplyWithWindowingTable(buf.data(), (size_t) N);
            fft.performFrequencyOnlyForwardTransform(buf.data());
            float flux = 0.f;
            for (int k = 1; k <= kMax; ++k)
            {
                const float m = std::log1p(100.f * buf[(size_t) k]);
                const float d = m - prev[(size_t) k];
                if (d > 0.f) flux += d;
                prev[(size_t) k] = m;
            }
            env.push_back(flux);
        }

        const int n = (int) env.size();
        const double fps = sr / hop;
        std::vector<double> cs((size_t) n + 1, 0.0);
        for (int i = 0; i < n; ++i) cs[(size_t) i + 1] = cs[(size_t) i] + env[(size_t) i];
        std::vector<float> o((size_t) n);
        const int w = juce::jmax(1, (int)(fps * 0.5));
        for (int i = 0; i < n; ++i)
        {
            const int a = juce::jmax(0, i - w), b = juce::jmin(n, i + w + 1);
            const double mean = (cs[(size_t) b] - cs[(size_t) a]) / (double)(b - a);
            o[(size_t) i] = juce::jmax(0.f, env[(size_t) i] - (float) mean);
        }

        const int maxLag = (int)(fps * 4.0) + 2; // 4 beats at 60 BPM
        if (maxLag >= n / 2) return;
        std::vector<double> ac((size_t) maxLag + 1, 0.0);
        for (int lag = 0; lag <= maxLag; ++lag)
        {
            double s = 0.0;
            for (int i = 0; i < n - lag; ++i) s += (double) o[(size_t) i] * o[(size_t)(i + lag)];
            ac[(size_t) lag] = s / (double)(n - lag);
        }
        const double ac0 = juce::jmax(ac[0], 1.0e-12);
        for (auto& v : ac) v /= ac0;

        auto at = [&](double l) {
            const int i = (int) l;
            if (i < 0 || i + 1 > maxLag) return 0.0;
            const double f = l - i;
            return ac[(size_t) i] * (1.0 - f) + ac[(size_t) i + 1] * f;
        };

        double best = -1.0, bestBpm = 0.0, sum = 0.0;
        int cnt = 0;
        for (double b = 60.0; b <= 200.0; b += 0.1)
        {
            const double L = fps * 60.0 / b;
            double s = at(L) + 0.5 * at(2.0 * L) + 0.25 * at(4.0 * L);
            const double lg = std::log2(b / 125.0);
            s *= std::exp(-0.5 * lg * lg / (0.9 * 0.9)); // mild tempo-octave prior
            sum += s; ++cnt;
            if (s > best) { best = s; bestBpm = b; }
        }
        if (bestBpm <= 0.0 || cnt == 0) return;

        const double rounded = std::round(bestBpm);
        if (std::abs(bestBpm - rounded) < 0.25) bestBpm = rounded;
        r.bpm = std::round(bestBpm * 10.0) / 10.0;
        const double mean = juce::jmax(sum / cnt, 1.0e-12);
        r.bpmConfidence = juce::jlimit(0.f, 1.f, (float)((best / mean - 1.0) / 4.0));
    }

    static void detectKey(const std::vector<float>& x, double sr, AnalysisResult& r, const StopFn& stop)
    {
        constexpr int order = 13, N = 1 << order, hop = N / 2;
        if (x.size() < (size_t) N * 4) return;

        juce::dsp::FFT fft(order);
        juce::dsp::WindowingFunction<float> win((size_t) N, juce::dsp::WindowingFunction<float>::hann);

        std::vector<int> pcOf((size_t) N / 2, -1);
        const int kLo = (int) std::ceil(80.0 * N / sr), kHi = (int) std::floor(2000.0 * N / sr);
        for (int k = juce::jmax(1, kLo); k <= juce::jmin(kHi, N / 2 - 1); ++k)
        {
            const double f = k * sr / N;
            const double midi = 69.0 + 12.0 * std::log2(f / 440.0);
            const double nearest = std::round(midi);
            if (std::abs(midi - nearest) > 0.35) continue; // skip bins between semitones
            pcOf[(size_t) k] = (((int) nearest) % 12 + 12) % 12;
        }

        std::vector<float> buf(2 * N);
        std::array<double, 12> total{};
        int frames = 0;
        for (size_t p = 0; p + N <= x.size(); p += hop)
        {
            if (stop()) return;
            std::memcpy(buf.data(), x.data() + p, N * sizeof(float));
            std::fill(buf.begin() + N, buf.end(), 0.f);
            win.multiplyWithWindowingTable(buf.data(), (size_t) N);
            fft.performFrequencyOnlyForwardTransform(buf.data());

            std::array<double, 12> c{};
            double sum = 0.0;
            for (int k = 1; k < N / 2; ++k)
            {
                const int pc = pcOf[(size_t) k];
                if (pc < 0) continue;
                const double m = std::sqrt((double) buf[(size_t) k]);
                c[(size_t) pc] += m; sum += m;
            }
            if (sum < 1.0e-3) continue;
            for (int i = 0; i < 12; ++i) total[(size_t) i] += c[(size_t) i] / sum;
            ++frames;
        }
        if (frames < 4) return;

        static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

        double mc = 0.0;
        for (auto v : total) mc += v;
        mc /= 12.0;

        double scores[24];
        for (int mode = 0; mode < 2; ++mode)
        {
            const double* prof = mode == 0 ? maj : mnr;
            double mp = 0.0;
            for (int i = 0; i < 12; ++i) mp += prof[i];
            mp /= 12.0;
            for (int t = 0; t < 12; ++t)
            {
                double num = 0.0, dc = 0.0, dp = 0.0;
                for (int i = 0; i < 12; ++i)
                {
                    const double a = total[(size_t) i] - mc;
                    const double b = prof[(i - t + 12) % 12] - mp;
                    num += a * b; dc += a * a; dp += b * b;
                }
                scores[mode * 12 + t] = num / std::sqrt(juce::jmax(dc * dp, 1.0e-18));
            }
        }

        int bi = 0;
        for (int i = 1; i < 24; ++i) if (scores[i] > scores[bi]) bi = i;
        double second = -2.0;
        for (int i = 0; i < 24; ++i) if (i != bi && scores[i] > second) second = scores[i];

        r.keyIndex = bi % 12;
        r.minor = bi >= 12;
        r.keyConfidence = juce::jlimit(0.f, 1.f, (float)(0.6 * scores[bi] + 3.0 * (scores[bi] - second)));
    }
};
