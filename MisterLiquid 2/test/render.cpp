// Standalone sanity test: renders every named patch with an impulse + noise burst,
// checks for NaN/Inf/runaway levels, and writes a WAV for listening.
#include "../Source/MisterLiquidDSP.h"
#include "../Source/Patches.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace MisterLiquid;

static Params fromPatch(int p) {
    const float* v = kPatchValues[p]; Params P;
    P.ch[0].io = v[1] > 0.5f; P.ch[1].io = v[0] > 0.5f;
    P.ch[1].splash = v[2]; P.ch[0].splash = v[3];
    P.ch[1].ripple = v[4]; P.ch[0].ripple = v[5];
    P.ch[1].visc = v[6];   P.ch[0].visc = v[7];
    P.ch[1].type = (int)v[8]; P.ch[0].type = (int)v[9];
    P.ch[1].rev = v[10];   P.ch[0].rev = v[11];
    return P;
}
static void wav(const char* fn, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    FILE* f = fopen(fn, "wb"); uint32_t n = (uint32_t)L.size(), dl = n * 4, rl = 36 + dl, br = sr * 4; uint16_t fmt = 1, ch = 2, ba = 4, bps = 16; uint32_t s16 = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&rl, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&s16, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    uint32_t s = (uint32_t)sr; fwrite(&s, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bps, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i) { int16_t a = (int16_t)(std::max(-1.f, std::min(1.f, L[i])) * 32767), b = (int16_t)(std::max(-1.f, std::min(1.f, R[i])) * 32767); fwrite(&a, 2, 1, f); fwrite(&b, 2, 1, f); }
    fclose(f);
}
int main(int argc, char** argv) {
    const int sr = 44100, N = sr * 6; int bad = 0;
    std::vector<float> allL, allR;
    for (int p = 0; p < 16; ++p) {
        Processor pr; pr.prepare((float)sr); pr.setParams(fromPatch(p));
        std::vector<float> iL(N, 0.f), iR(N, 0.f), oL(N), oR(N);
        srand(1); for (int i = 0; i < sr / 4; ++i) { float t = (float)i / sr; iL[i] = iR[i] = 0.4f * std::sin(6.2831853f * 220.f * t) * (1.f - 4.f * t); }
        pr.process(iL.data(), iR.data(), oL.data(), oR.data(), N);
        double peak = 0, tailRms = 0; int tn = 0;
        for (int i = 0; i < N; ++i) {
            if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) { bad++; break; }
            peak = std::max(peak, (double)std::max(std::fabs(oL[i]), std::fabs(oR[i])));
            if (i > 4 * sr) { tailRms += oL[i] * oL[i] + oR[i] * oR[i]; tn += 2; }
        }
        printf("%-24s peak %.3f  tail(4-6s) rms %.5f\n", kPatchNames[p], peak, std::sqrt(tailRms / std::max(1, tn)));
        if (peak > 1.0001) bad++;
        allL.insert(allL.end(), oL.begin(), oL.begin() + 3 * sr); allR.insert(allR.end(), oR.begin(), oR.begin() + 3 * sr);
    }
    wav(argc > 1 ? argv[1] : "render.wav", allL, allR, sr);
    printf(bad ? "FAIL (%d)\n" : "OK\n", bad);
    return bad ? 1 : 0;
}
