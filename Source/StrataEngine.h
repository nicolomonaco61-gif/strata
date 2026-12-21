// STRATA - spectral "time bands" engine (pure C++, no framework dependency)
//
// Per channel: STFT (sqrt-Hann, 75% overlap) -> causal separation into
// Tonal / Noise / Transient layers -> history of past frames (magnitude +
// instantaneous frequency) -> every frequency band reads that history at its
// own musical position (speed, offset, slice order, stutter, scratch) with
// phase-vocoder resynthesis -> inverse FFT, overlap-add.
#pragma once
#include <vector>
#include <complex>
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdint>

namespace strata
{
static constexpr double kPi = 3.14159265358979323846;
static constexpr int kNumBands = 5;

enum Mode { Speed = 0, Layers, Slicer, Stutter, Scratch, NumModes };

// ------------------------------------------------------------ tables
inline const std::array<std::array<int, 8>, 6>& slicerPatterns()
{
    static const std::array<std::array<int, 8>, 6> p {{
        {{0,1,2,3,4,5,6,7}},   // straight
        {{0,0,2,2,4,4,6,6}},   // doubled
        {{7,6,5,4,3,2,1,0}},   // backwards
        {{0,3,6,1,4,7,2,5}},   // shuffle
        {{0,1,0,1,4,5,4,5}},   // ping
        {{0,0,0,0,4,4,4,4}},   // hold
    }};
    return p;
}
// stutter lengths in beats (quarter notes): 1/2,1/4,1/8.,1/8,1/8T,1/16,1/16T,1/32
inline const std::array<double, 8>& stutterLengths()
{ static const std::array<double, 8> t {{2.0, 1.0, 0.75, 0.5, 1.0/3.0, 0.25, 1.0/6.0, 0.125}}; return t; }
// scratch period in beats: 1 bar, 1/2, 1/4, 1/8, 1/16
inline const std::array<double, 5>& scratchPeriods()
{ static const std::array<double, 5> t {{4.0, 2.0, 1.0, 0.5, 0.25}}; return t; }

struct BandSettings
{
    int   mode = Speed;
    float speed = 1.0f;          // -2 .. 2
    int   offsetEighths = 0;     // 0 .. 7  (Layers)
    int   pattern = 0;           // slicer pattern index
    int   stutterIdx = 3;
    int   scratchIdx = 2;
    float scratchDepthMs = 120.0f;
    float gain = 1.0f;           // linear, already includes mute/solo
};

struct Settings
{
    float xover[kNumBands - 1] { 180.0f, 900.0f, 3500.0f, 9000.0f };
    BandSettings band[kNumBands];
    float gTonal = 1.0f, gNoise = 1.0f, gTrans = 1.0f;
    bool  transientsDry = true;  // transients bypass the time engine
    int   cycleBars = 1;         // speed-mode cycle length
    float beatsPerBar = 4.0f;
};

// ------------------------------------------------------------ tiny FFT
class FFT
{
public:
    void prepare(int n)
    {
        N = n; log2n = 0; while ((1 << log2n) < n) ++log2n;
        rev.resize(n);
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < log2n; ++b) if (i & (1 << b)) r |= 1 << (log2n - 1 - b); rev[i] = r; }
        tw.resize(n / 2);
        for (int i = 0; i < n / 2; ++i) tw[i] = std::polar(1.0f, (float) (-2.0 * kPi * i / n));
    }
    void transform(std::vector<std::complex<float>>& a, bool inverse) const
    {
        for (int i = 0; i < N; ++i) if (i < rev[i]) std::swap(a[i], a[rev[i]]);
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len / 2, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[j * step]; if (inverse) w = std::conj(w);
                    auto u = a[i + j], v = a[i + j + half] * w;
                    a[i + j] = u + v; a[i + j + half] = u - v;
                }
        }
    }
private:
    int N = 0, log2n = 0;
    std::vector<int> rev;
    std::vector<std::complex<float>> tw;
};

inline float princarg(float p) { p = std::fmod(p + (float) kPi, (float) (2 * kPi)); if (p < 0) p += (float) (2 * kPi); return p - (float) kPi; }
inline double wrapPos(double x, double m) { double r = std::fmod(x, m); return r < 0 ? r + m : r; }

// musical source position (beats) for a band, given current position t
inline double sourcePosition(const BandSettings& b, const Settings& s, double t, double bpm)
{
    const double bar = s.beatsPerBar;
    switch (b.mode)
    {
        case Speed:
        {
            if (std::abs(b.speed - 1.0f) < 1e-3f) return t;
            const double C = bar * std::max(1, s.cycleBars);
            const double cs = std::floor(t / C) * C;
            double src = cs + wrapPos(b.speed * (t - cs), C);
            if (src > t + 1e-9) src -= C;
            return src;
        }
        case Layers: return t - 0.5 * b.offsetEighths;
        case Slicer:
        {
            const auto& pat = slicerPatterns()[(size_t) std::clamp(b.pattern, 0, 5)];
            const double sl = bar / 8.0;
            const double bs = std::floor(t / bar) * bar;
            const int i = std::clamp((int) std::floor((t - bs) / sl), 0, 7);
            double src = bs + pat[(size_t) i] * sl + wrapPos(t - bs, sl);
            if (src > t + 1e-9) src -= bar;
            return src;
        }
        case Stutter:
        {
            const double L = stutterLengths()[(size_t) std::clamp(b.stutterIdx, 0, 7)];
            const double cs = std::floor(t / bar) * bar;
            return cs + wrapPos(t - cs, L);
        }
        case Scratch:
        {
            const double P = scratchPeriods()[(size_t) std::clamp(b.scratchIdx, 0, 4)];
            const double depthBeats = b.scratchDepthMs * 0.001 * bpm / 60.0;
            return t - depthBeats * (0.5 + 0.5 * std::sin(2 * kPi * t / P));
        }
        default: return t;
    }
}

// ------------------------------------------------------------ channel engine
class ChannelEngine
{
public:
    void prepare(double sampleRate, int fftSize, double historySeconds = 16.0)
    {
        sr = sampleRate; N = fftSize; hop = N / 4; K = N / 2 + 1;
        fft.prepare(N);
        win.resize((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = (float) std::sqrt(0.5 - 0.5 * std::cos(2 * kPi * i / N)); // sqrt periodic Hann
        inFifo.assign((size_t) N, 0.f); outAcc.assign((size_t) (2 * N), 0.f);
        buf.assign((size_t) N, {});
        X.assign((size_t) K, {}); Y.assign((size_t) K, {});
        mag.assign((size_t) K, 0.f); phase.assign((size_t) K, 0.f); prevPhase.assign((size_t) K, 0.f);
        ifreq.assign((size_t) K, 0.f); acc.assign((size_t) K, 0.f);
        H = std::max(64, (int) std::ceil(historySeconds * sr / hop));
        histMag.assign((size_t) H * K, 0.f); histIF.assign((size_t) H * K, 0.f);
        medDepth = 9; medRing.assign((size_t) medDepth * K, 0.f);
        hMed.assign((size_t) K, 0.f); pMed.assign((size_t) K, 0.f);
        tmp.reserve(32);
        bandOfBin.assign((size_t) K, 0);
        reset();
    }
    void reset()
    {
        std::fill(inFifo.begin(), inFifo.end(), 0.f); std::fill(outAcc.begin(), outAcc.end(), 0.f);
        std::fill(histMag.begin(), histMag.end(), 0.f); std::fill(histIF.begin(), histIF.end(), 0.f);
        std::fill(medRing.begin(), medRing.end(), 0.f); std::fill(prevPhase.begin(), prevPhase.end(), 0.f);
        std::fill(acc.begin(), acc.end(), 0.f);
        fifoPos = 0; hopCount = 0; outRead = 0; frameIndex = 0; medPos = 0;
    }
    int latency() const { return N; }
    int fftSize() const { return N; }
    int numBins() const { return K; }
    const std::vector<float>& lastMagnitudes() const { return mag; }

    // process n samples in place. ppqStart = musical position (beats) of sample 0
    void process(float* io, int n, double ppqStart, double bpm, const Settings& s)
    {
        const double beatsPerSample = bpm / 60.0 / sr;
        for (int i = 0; i < n; ++i)
        {
            inFifo[(size_t) fifoPos] = io[i];
            fifoPos = (fifoPos + 1) % N;

            io[i] = outAcc[(size_t) outRead];
            outAcc[(size_t) outRead] = 0.f;
            outRead = (outRead + 1) % (2 * N);

            if (++hopCount >= hop)
            {
                hopCount = 0;
                const double tFrame = ppqStart + (i + 1) * beatsPerSample - (N * 0.5) * beatsPerSample;
                processFrame(tFrame, bpm, s);
            }
        }
    }

private:
    void updateBandMap(const Settings& s)
    {
        for (int k = 0; k < K; ++k)
        {
            const float f = (float) (k * sr / N);
            int b = 0; while (b < kNumBands - 1 && f >= s.xover[b]) ++b;
            bandOfBin[(size_t) k] = b;
        }
    }

    float median(const float* data, int count, int stride)
    {
        tmp.clear();
        for (int i = 0; i < count; ++i) tmp.push_back(data[(size_t) i * (size_t) stride]);
        auto mid = tmp.begin() + count / 2;
        std::nth_element(tmp.begin(), mid, tmp.end());
        return *mid;
    }

    void processFrame(double t, double bpm, const Settings& s)
    {
        updateBandMap(s);
        // ---- analysis
        for (int i = 0; i < N; ++i)
            buf[(size_t) i] = { inFifo[(size_t) ((fifoPos + i) % N)] * win[(size_t) i], 0.f };
        fft.transform(buf, false);
        const float expectBase = (float) (2 * kPi * hop / N);
        for (int k = 0; k < K; ++k)
        {
            X[(size_t) k] = buf[(size_t) k];
            mag[(size_t) k] = std::abs(X[(size_t) k]);
            phase[(size_t) k] = std::arg(X[(size_t) k]);
            const float expected = expectBase * k;
            const float dev = princarg(phase[(size_t) k] - prevPhase[(size_t) k] - expected);
            ifreq[(size_t) k] = (float) ((expected + dev) / (2 * kPi * hop) * sr);
            prevPhase[(size_t) k] = phase[(size_t) k];
        }

        // ---- causal separation (median over past frames / over frequency)
        std::copy(mag.begin(), mag.end(), medRing.begin() + (ptrdiff_t) medPos * K);
        medPos = (medPos + 1) % medDepth;
        const int fhalf = 8;
        for (int k = 0; k < K; ++k)
        {
            hMed[(size_t) k] = median(&medRing[(size_t) k], medDepth, K);
            const int a = std::max(0, k - fhalf), b = std::min(K - 1, k + fhalf);
            pMed[(size_t) k] = median(&mag[(size_t) a], b - a + 1, 1);
        }

        // ---- layers -> history
        const int cur = (int) (frameIndex % H);
        float* hm = &histMag[(size_t) cur * K];
        float* hf = &histIF[(size_t) cur * K];
        const float beta = 2.0f;
        for (int k = 0; k < K; ++k)
        {
            const float h = hMed[(size_t) k], p = pMed[(size_t) k];
            const float mT = h > beta * p ? 1.f : 0.f;
            const float mX = p >= beta * h ? 1.f : 0.f;
            const float mN = 1.f - mT - mX;
            float gTN = mT * s.gTonal + mN * s.gNoise;
            float gX  = mX * s.gTrans;
            if (! s.transientsDry) { gTN += gX; gX = 0.f; }
            transGain(k) = gX;
            hm[k] = mag[(size_t) k] * gTN;
            hf[k] = ifreq[(size_t) k];
            tnGain(k) = gTN;
        }

        // ---- per band: where does it read?
        int back[kNumBands];
        const double framesPerBeat = 60.0 / bpm * sr / hop;
        const int64_t maxBack = std::min<int64_t>(H - 1, frameIndex);
        for (int b = 0; b < kNumBands; ++b)
        {
            const double src = sourcePosition(s.band[b], s, t, bpm);
            int64_t d = (int64_t) std::llround((t - src) * framesPerBeat);
            back[b] = (int) std::clamp<int64_t>(d, 0, maxBack);
        }

        // ---- resynthesis
        for (int k = 0; k < K; ++k)
        {
            const int b = bandOfBin[(size_t) k];
            const float g = s.band[b].gain;
            std::complex<float> y;
            if (back[b] == 0)
            {
                y = X[(size_t) k] * tnGain(k);
                acc[(size_t) k] = phase[(size_t) k];
            }
            else
            {
                const int src = (int) ((frameIndex - back[b]) % H);
                const float m = histMag[(size_t) src * K + (size_t) k];
                const float f = histIF[(size_t) src * K + (size_t) k];
                acc[(size_t) k] = princarg(acc[(size_t) k] + (float) (2 * kPi * f * hop / sr));
                y = std::polar(m, acc[(size_t) k]);
            }
            Y[(size_t) k] = y * g + X[(size_t) k] * transGain(k);
        }

        // ---- inverse
        for (int k = 0; k < K; ++k) buf[(size_t) k] = Y[(size_t) k];
        for (int k = K; k < N; ++k) buf[(size_t) k] = std::conj(Y[(size_t) (N - k)]);
        fft.transform(buf, true);
        const float scale = 1.0f / (float) N * 0.5f; // sqrt-hann^2 at 75% overlap sums to 2
        for (int i = 0; i < N; ++i)
        {
            const int pos = (outRead + i) % (2 * N);
            outAcc[(size_t) pos] += buf[(size_t) i].real() * win[(size_t) i] * scale;
        }
        ++frameIndex;
    }

    float& transGain(int k) { return tgain[(size_t) k]; }
    float& tnGain(int k)    { return tng[(size_t) k]; }

    double sr = 44100;
    int N = 1024, hop = 256, K = 513, H = 64;
    FFT fft;
    std::vector<float> win, inFifo, outAcc;
    std::vector<std::complex<float>> buf, X, Y;
    std::vector<float> mag, phase, prevPhase, ifreq, acc;
    std::vector<float> histMag, histIF, medRing, hMed, pMed, tmp;
    std::vector<int> bandOfBin;
    std::vector<float> tgain = std::vector<float>(8193, 0.f), tng = std::vector<float>(8193, 1.f);
    int fifoPos = 0, hopCount = 0, outRead = 0, medPos = 0, medDepth = 9;
    int64_t frameIndex = 0;
};
} // namespace strata
