// Offline test: raw float32 stereo in -> engine -> raw float32 stereo out
// usage: offline_test in.raw out.raw sr bpm fftSize preset
#include "../Source/StrataEngine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>

int main(int argc, char** argv)
{
    if (argc < 7) { std::fprintf(stderr, "usage\n"); return 1; }
    FILE* f = std::fopen(argv[1], "rb"); std::fseek(f, 0, SEEK_END); long bytes = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    std::vector<float> in((size_t) bytes / 4); std::fread(in.data(), 4, in.size(), f); std::fclose(f);
    const double sr = std::atof(argv[3]), bpm = std::atof(argv[4]);
    const int N = std::atoi(argv[5]);
    const std::string preset = argv[6];
    const size_t frames = in.size() / 2;

    strata::Settings s;
    if (preset == "prisma16")   // round-2 #16: 4 bands 250/1200/4500, speeds 1, .5, -1, 1.5
    {
        s.xover[0] = 250; s.xover[1] = 1200; s.xover[2] = 4500; s.xover[3] = 20000;
        float sp[5] = { 1, .5f, -1, 1.5f, 1 };
        for (int b = 0; b < 5; ++b) { s.band[b].mode = strata::Speed; s.band[b].speed = sp[b]; }
        s.cycleBars = 8;
    }
    else if (preset == "mix")   // the default of the GUI mockup
    {
        s.band[0].mode = strata::Speed;
        s.band[1].mode = strata::Slicer; s.band[1].pattern = 1;
        s.band[2].mode = strata::Layers; s.band[2].offsetEighths = 3;
        s.band[3].mode = strata::Stutter; s.band[3].stutterIdx = 2;
        s.band[4].mode = strata::Scratch; s.band[4].scratchIdx = 2;
    }
    // "bypass": all defaults

    const int block = 512;
    std::vector<float> L(frames), R(frames);
    for (size_t i = 0; i < frames; ++i) { L[i] = in[2 * i]; R[i] = in[2 * i + 1]; }
    strata::ChannelEngine eL, eR; eL.prepare(sr, N); eR.prepare(sr, N);
    const int lat = eL.latency();
    // pad tail by latency
    L.resize(frames + (size_t) lat, 0.f); R.resize(frames + (size_t) lat, 0.f);
    for (size_t pos = 0; pos < L.size(); pos += block)
    {
        const int n = (int) std::min<size_t>(block, L.size() - pos);
        const double ppq = pos / sr * bpm / 60.0;
        eL.process(L.data() + pos, n, ppq, bpm, s);
        eR.process(R.data() + pos, n, ppq, bpm, s);
    }
    std::vector<float> out(frames * 2);
    for (size_t i = 0; i < frames; ++i) { out[2 * i] = L[i + (size_t) lat]; out[2 * i + 1] = R[i + (size_t) lat]; }
    FILE* o = std::fopen(argv[2], "wb"); std::fwrite(out.data(), 4, out.size(), o); std::fclose(o);
    std::printf("ok latency=%d frames=%zu\n", lat, frames);
}
