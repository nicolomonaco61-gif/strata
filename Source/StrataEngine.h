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
#include <climits>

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
    bool  reverse = false;       // play the (mode-processed) previous bar backwards
    int   octave = 0;            // -2 .. +2
};

struct Settings
{
    float xover[kNumBands - 1] { 180.0f, 900.0f, 3500.0f, 9000.0f };
    BandSettings band[kNumBands];
    float gTonal = 1.0f, gNoise = 1.0f, gTrans = 1.0f;
    bool  transientsDry = true;  // transients bypass the time engine
    int   cycleBars = 1;         // speed-mode cycle length
    float beatsPerBar = 4.0f;

    // ---- MATTER chain: TIME -> INTONA -> SPECCHIO -> CASCATA -> DADI -> SUONA
    bool  intonaOn = false; int root = 0; int chord = 2; float strength = 1.0f; int intonaOct = 0;
    bool  mirrorOn = false; float pivot = 650.0f; float mirrorMix = 1.0f;
    bool  cascOn = false; float cascMs = 480.0f; float cascFb = 0.6f; float cascMix = 1.0f; bool cascHighLate = true;
    bool  dadiOn = false; int dadiOps[16] {}; int dadiRate = 0;
    bool  suonaOn = false; float suonaMix = 1.0f; float suonaHits = 0.5f; int suonaBands = 40;
};

enum DadiOp { DOrig = 0, DMirror, DOctDown, DAlien, DFreeze, DReverse, DStutter, DSkeleton, NumDadiOps };

// pitch-class sets relative to the root
inline const std::array<std::array<int, 12>, 8>& chordTable()
{
    // 1 = allowed pitch class
    static const std::array<std::array<int, 12>, 8> t {{
        {{1,0,0,0,1,0,0,1,0,0,0,0}},   // maggiore
        {{1,0,0,1,0,0,0,1,0,0,0,0}},   // minore
        {{1,0,0,1,0,0,0,1,0,0,1,0}},   // min7
        {{1,0,0,0,1,0,0,1,0,0,0,1}},   // maj7
        {{1,0,0,0,0,0,0,1,0,0,0,0}},   // quinte
        {{1,0,0,0,0,1,0,1,0,0,0,0}},   // sus4
        {{1,0,1,1,0,1,0,1,1,0,1,0}},   // scala minore
        {{1,0,1,0,1,1,0,1,0,1,0,1}},   // scala maggiore
    }};
    return t;
}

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

// musical source position (beats) for a band's mode, given current position t
inline double sourcePositionMode(const BandSettings& b, const Settings& s, double t, double bpm)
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

// with REVERSE the band hears its mode applied to a mirrored timeline: the previous bar, backwards
inline double sourcePosition(const BandSettings& b, const Settings& s, double t, double bpm)
{
    if (! b.reverse) return sourcePositionMode(b, s, t, bpm);
    const double bar = s.beatsPerBar;
    const double bs = std::floor(t / bar) * bar;
    const double tm = bs - (t - bs) - 1e-6;          // mirrored inside the previous bar
    return std::min(t, sourcePositionMode(b, s, tm, bpm));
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
        const size_t Ks = (size_t) K;
        tn.assign(Ks, {}); tr.assign(Ks, {}); tmpC.assign(Ks, {}); tmpC2.assign(Ks, {}); Xs.assign(Ks, {});
        tnF.assign(Ks, 0.f); trF.assign(Ks, 0.f); fTmp.assign(Ks, 0.f); fTmp2.assign(Ks, 0.f);
        magTmp.assign(Ks, 0.f); strong.assign(Ks, 0.f); sortTmp.assign(Ks, 0.f);
        accIntona.assign(Ks, 0.f); accOct.assign(Ks, 0.f); accMirA.assign(Ks, 0.f); accMirB.assign(Ks, 0.f); accDadi.assign(Ks, 0.f); accDadiR.assign(Ks, 0.f);
        D = (int) std::ceil(1.05 * sr / hop) + 2;
        cascBuf.assign((size_t) D * Ks, {});
        R = std::max(64, (int) std::ceil(2.2 * sr / hop));
        dHistMag.assign((size_t) R * Ks, 0.f); dHistF.assign((size_t) R * Ks, 0.f);
        scFifo.assign((size_t) N, 0.f);
        scBandOfBin.assign(Ks, 0);
        reset();
    }
    void reset()
    {
        std::fill(inFifo.begin(), inFifo.end(), 0.f); std::fill(outAcc.begin(), outAcc.end(), 0.f);
        std::fill(histMag.begin(), histMag.end(), 0.f); std::fill(histIF.begin(), histIF.end(), 0.f);
        std::fill(medRing.begin(), medRing.end(), 0.f); std::fill(prevPhase.begin(), prevPhase.end(), 0.f);
        std::fill(acc.begin(), acc.end(), 0.f);
        fifoPos = 0; hopCount = 0; outRead = 0; frameIndex = 0; medPos = 0;
        std::fill(cascBuf.begin(), cascBuf.end(), std::complex<float>{}); cascW = 0;
        std::fill(dHistMag.begin(), dHistMag.end(), 0.f); std::fill(dHistF.begin(), dHistF.end(), 0.f);
        std::fill(scFifo.begin(), scFifo.end(), 0.f);
        dadiStep = -1; dadiStepStart = 0; lastStepAbs = INT64_MIN; scNb = -1; scLevel = 0.f;
    }
    int currentDadiStep() const { return dadiStep; }
    float sidechainLevel() const { return scLevel; }
    int latency() const { return N; }
    int fftSize() const { return N; }
    int numBins() const { return K; }
    const std::vector<float>& lastMagnitudes() const { return mag; }

    // process n samples in place. ppqStart = musical position (beats) of sample 0
    void process(float* io, int n, double ppqStart, double bpm, const Settings& s, const float* sc = nullptr)
    {
        const double beatsPerSample = bpm / 60.0 / sr;
        for (int i = 0; i < n; ++i)
        {
            scFifo[(size_t) fifoPos] = sc != nullptr ? sc[i] : 0.f;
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
            tn[(size_t) k] = y * g;
            tnF[(size_t) k] = back[b] == 0 ? ifreq[(size_t) k] : histIF[(size_t) ((frameIndex - back[b]) % H) * K + (size_t) k];
            tr[(size_t) k] = X[(size_t) k] * transGain(k) * g;   // solo / mute also act on the hits
            trF[(size_t) k] = ifreq[(size_t) k];
        }
        // ---- per band octave shift (moves the band's content up / down)
        bool anyOct = false;
        for (int b = 0; b < kNumBands; ++b) anyOct |= s.band[b].octave != 0;
        if (anyOct)
        {
            std::fill(magTmp.begin(), magTmp.end(), 0.f);
            std::fill(strong.begin(), strong.end(), 0.f);
            for (int k = 0; k < K; ++k) fTmp[(size_t) k] = (float) (k * sr / N);
            for (int k = 0; k < K; ++k)
            {
                const int oc = s.band[bandOfBin[(size_t) k]].octave;
                if (oc == 0) { tmpC2[(size_t) k] = tn[(size_t) k]; continue; }
                tmpC2[(size_t) k] = {};
                const float m = std::abs(tn[(size_t) k]);
                if (m < 1e-9f) continue;
                const float f = std::max(1.f, tnF[(size_t) k]) * std::pow(2.f, (float) oc);
                const int kn = (int) std::lround(f * N / sr);
                if (kn <= 0 || kn >= K) continue;
                magTmp[(size_t) kn] += m * m;
                if (m > strong[(size_t) kn]) { strong[(size_t) kn] = m; fTmp[(size_t) kn] = f; }
            }
            for (int k = 0; k < K; ++k)
            {
                accOct[(size_t) k] = princarg(accOct[(size_t) k] + (float) (2 * kPi * fTmp[(size_t) k] * hop / sr));
                if (magTmp[(size_t) k] > 0.f)
                {
                    tmpC2[(size_t) k] += std::polar(std::sqrt(magTmp[(size_t) k]), accOct[(size_t) k]);
                    if (std::abs(tn[(size_t) k]) < std::sqrt(magTmp[(size_t) k])) tnF[(size_t) k] = fTmp[(size_t) k];
                }
            }
            std::copy(tmpC2.begin(), tmpC2.end(), tn.begin());
        }
        matterChain(t, bpm, s);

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


    // ================================================================ MATTER
    // move every bin to map(f), phase-vocoder resynthesis with its own phase accumulators
    template <typename Map>
    void remap(const std::complex<float>* in, const float* fin, std::complex<float>* out, float* fout, float* accum, Map map)
    {
        std::fill(magTmp.begin(), magTmp.end(), 0.f);
        std::fill(strong.begin(), strong.end(), 0.f);
        for (int k = 0; k < K; ++k) fTmp[(size_t) k] = (float) (k * sr / N);
        for (int k = 0; k < K; ++k)
        {
            const float m = std::abs(in[k]);
            if (m < 1e-9f) continue;
            const float f = map(std::max(fin[k], 1.0f));
            const int kn = (int) std::lround(f * N / sr);
            if (kn <= 0 || kn >= K) continue;
            magTmp[(size_t) kn] += m * m;
            if (m > strong[(size_t) kn]) { strong[(size_t) kn] = m; fTmp[(size_t) kn] = f; }
        }
        for (int k = 0; k < K; ++k)
        {
            accum[k] = princarg(accum[k] + (float) (2 * kPi * fTmp[(size_t) k] * hop / sr));
            out[k] = std::polar(std::sqrt(magTmp[(size_t) k]), accum[k]);
            fout[k] = fTmp[(size_t) k];
        }
    }

    static float mirrorMap(float f, float fc) { return f > 15.f ? fc * fc / f : 0.f; }

    void matterChain(double t, double bpm, const Settings& s)
    {
        const size_t Ks = (size_t) K;
        // ---- 01 INTONA (tonal + noise)
        if (s.intonaOn)
        {
            const auto& ch = chordTable()[(size_t) std::clamp(s.chord, 0, 7)];
            const int root = ((s.root % 12) + 12) % 12;
            const float st = s.strength;
            remap(tn.data(), tnF.data(), tmpC.data(), fTmp2.data(), accIntona.data(), [&](float f)
            {
                const float midi = 69.f + 12.f * std::log2(f / 440.f);
                float best = 99.f;
                const int base = (int) std::floor(midi);
                for (int c = base - 6; c <= base + 6; ++c)
                {
                    const int pc = (((c - root) % 12) + 12) % 12;
                    if (ch[(size_t) pc] && std::abs((float) c - midi) < std::abs(best)) best = (float) c - midi;
                }
                const float octMul = std::pow(2.f, (float) s.intonaOct);
                if (best > 50.f) return f * octMul;
                return f * std::pow(2.f, best * st / 12.f) * octMul;
            });
            std::copy(tmpC.begin(), tmpC.end(), tn.begin()); std::copy(fTmp2.begin(), fTmp2.end(), tnF.begin());
        }
        // ---- 02 SPECCHIO (all layers)
        if (s.mirrorOn)
        {
            const float fc = s.pivot, mx = s.mirrorMix;
            remap(tn.data(), tnF.data(), tmpC.data(), fTmp2.data(), accMirA.data(), [fc](float f) { return mirrorMap(f, fc); });
            for (size_t k = 0; k < Ks; ++k) { tn[k] = tn[k] * (1.f - mx) + tmpC[k] * mx; if (mx > 0.5f) tnF[k] = fTmp2[k]; }
            remap(tr.data(), trF.data(), tmpC.data(), fTmp2.data(), accMirB.data(), [fc](float f) { return mirrorMap(f, fc); });
            for (size_t k = 0; k < Ks; ++k) { tr[k] = tr[k] * (1.f - mx) + tmpC[k] * mx; if (mx > 0.5f) trF[k] = fTmp2[k]; }
        }
        // ---- 03 CASCATA (tonal + noise): every bin its own delay, with feedback
        if (s.cascOn)
        {
            const double hopMs = 1000.0 * hop / sr;
            const int maxF = std::clamp((int) std::lround(s.cascMs / hopMs), 1, D - 2);
            std::complex<float>* w = &cascBuf[(size_t) cascW * Ks];
            for (int k = 0; k < K; ++k)
            {
                float x = (float) k / (float) (K - 1);
                if (! s.cascHighLate) x = 1.f - x;
                const int d = std::max(1, (int) std::lround(std::pow(x, 0.8f) * maxF));
                const int r = (cascW - d + D) % D;
                const std::complex<float> out = tn[(size_t) k] + s.cascFb * cascBuf[(size_t) r * Ks + (size_t) k];
                w[k] = out;
                tn[(size_t) k] = tn[(size_t) k] + s.cascMix * (out - tn[(size_t) k]);
            }
            cascW = (cascW + 1) % D;
        }
        // ---- merge layers
        for (size_t k = 0; k < Ks; ++k)
        {
            const float a = std::abs(tn[k]), b = std::abs(tr[k]);
            Y[k] = tn[k] + tr[k];
            fTmp2[k] = a >= b ? tnF[k] : trF[k];
        }
        // ---- 04 DADI: a mutation per step
        {
            const int cur = (int) (frameIndex % R);
            for (size_t k = 0; k < Ks; ++k) { dHistMag[(size_t) cur * Ks + k] = std::abs(Y[k]); dHistF[(size_t) cur * Ks + k] = fTmp2[k]; }
            const double stepBeats = s.beatsPerBar / (s.dadiRate == 0 ? 16.0 : 8.0);
            const int64_t stepAbs = (int64_t) std::floor(t / stepBeats);
            if (stepAbs != lastStepAbs) { lastStepAbs = stepAbs; dadiStepStart = frameIndex; }
            dadiStep = (int) (((stepAbs % 16) + 16) % 16);
            if (s.dadiOn)
            {
                const int op = s.dadiOps[dadiStep];
                const int64_t into = frameIndex - dadiStepStart;
                const int stepFrames = std::max(1, (int) std::lround(stepBeats * 60.0 / bpm * sr / hop));
                auto fromHistory = [&](int64_t idx)
                {
                    idx = std::clamp<int64_t>(idx, std::max<int64_t>(0, frameIndex - R + 1), frameIndex);
                    const size_t h = (size_t) (idx % R) * Ks;
                    for (size_t k = 0; k < Ks; ++k)
                    {
                        accDadiR[k] = princarg(accDadiR[k] + (float) (2 * kPi * dHistF[h + k] * hop / sr));
                        Y[k] = std::polar(dHistMag[h + k], accDadiR[k]);
                    }
                };
                switch (op)
                {
                    case DMirror:  remap(Y.data(), fTmp2.data(), tmpC.data(), sortTmp.data(), accDadi.data(), [](float f) { return mirrorMap(f, 650.f); }); std::copy(tmpC.begin(), tmpC.end(), Y.begin()); break;
                    case DOctDown: remap(Y.data(), fTmp2.data(), tmpC.data(), sortTmp.data(), accDadi.data(), [](float f) { return f * 0.5f; }); std::copy(tmpC.begin(), tmpC.end(), Y.begin()); break;
                    case DAlien:   remap(Y.data(), fTmp2.data(), tmpC.data(), sortTmp.data(), accDadi.data(), [](float f) { return f * 1.37f + 40.f; }); std::copy(tmpC.begin(), tmpC.end(), Y.begin()); break;
                    case DFreeze:  fromHistory(dadiStepStart); break;
                    case DReverse: fromHistory(dadiStepStart - 1 - into); break;
                    case DStutter: fromHistory(dadiStepStart + into % std::max<int64_t>(1, stepFrames / 3)); break;
                    case DSkeleton:
                    {
                        for (size_t k = 0; k < Ks; ++k) sortTmp[k] = std::abs(Y[k]);
                        auto nth = sortTmp.begin() + (ptrdiff_t) (Ks * 97 / 100);
                        std::nth_element(sortTmp.begin(), nth, sortTmp.end());
                        const float thr = *nth;
                        for (size_t k = 0; k < Ks; ++k) if (std::abs(Y[k]) < thr) Y[k] = {};
                        break;
                    }
                    default: break;
                }
            }
        }
        // ---- 05 SUONA: the rhythm and band shape of this signal play the sidechain
        {
            for (int i = 0; i < N; ++i)
                buf[(size_t) i] = { scFifo[(size_t) ((fifoPos + i) % N)] * win[(size_t) i], 0.f };
            fft.transform(buf, false);
            float lvl = 0.f;
            for (int k = 0; k < K; ++k) { Xs[(size_t) k] = buf[(size_t) k]; lvl = std::max(lvl, std::abs(Xs[(size_t) k])); }
            scLevel = lvl / (0.318f * N);
            if (s.suonaOn)
            {
                const int nb = std::clamp(s.suonaBands, 8, 64);
                if (nb != scNb)
                {
                    scNb = nb;
                    for (int k = 0; k < K; ++k)
                    {
                        const double f = std::max(30.0, k * sr / N);
                        const double pos = std::log(f / 30.0) / std::log((sr * 0.5) / 30.0);
                        scBandOfBin[(size_t) k] = std::clamp((int) (pos * nb), 0, nb - 1);
                    }
                }
                float Ed[64] {}, Es[64] {}; int cnt[64] {};
                for (int k = 0; k < K; ++k)
                {
                    const int b = scBandOfBin[(size_t) k];
                    Ed[b] += std::norm(Y[(size_t) k]); Es[b] += std::norm(Xs[(size_t) k]); ++cnt[b];
                }
                for (int b = 0; b < nb; ++b)
                {
                    const float c = (float) std::max(1, cnt[b]);
                    Ed[b] = std::sqrt(Ed[b] / c); Es[b] = std::sqrt(Es[b] / c);
                }
                for (int k = 0; k < K; ++k)
                {
                    const int b = scBandOfBin[(size_t) k];
                    const std::complex<float> cross = Es[b] > 1e-7f ? Xs[(size_t) k] * (Ed[b] / Es[b]) : std::complex<float>{};
                    const std::complex<float> wet = cross + s.suonaHits * tr[(size_t) k];
                    Y[(size_t) k] = Y[(size_t) k] * (1.f - s.suonaMix) + wet * s.suonaMix;
                }
            }
        }
    }

    std::vector<std::complex<float>> tn, tr, tmpC, tmpC2, Xs, cascBuf;
    std::vector<float> tnF, trF, fTmp, fTmp2, magTmp, strong, sortTmp;
    std::vector<float> accOct, accIntona, accMirA, accMirB, accDadi, accDadiR, dHistMag, dHistF, scFifo;
    std::vector<int> scBandOfBin;
    int D = 64, cascW = 0, R = 64, dadiStep = -1, scNb = -1;
    int64_t dadiStepStart = 0, lastStepAbs = INT64_MIN;
    float scLevel = 0.f;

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
