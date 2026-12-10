// Mister Liquid - DSP core (rebuild of DarkWare's 2005 SynthEdit effect).
// Plain C++17, no framework dependencies, so it can be unit-tested standalone.
//
// Signal path per channel (L and R are independent):
//   in -> Hydroverb (LFO-modulated feedback delays) -> [Normal reverb, if I/O on]
//      -> soft clipper -> out
//
// This is a re-creation by ear and by structure: the original used third-party
// SynthEdit modules (Unkargherth/UD-Reverb, EVM LFO, EVM SB-Clipper) whose
// exact internals are not available, so values below are tuned approximations.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace MisterLiquid {

struct ChannelParams {
    float splash = 0.0f;  // 0..10  hydroverb feedback ("Feedback" slider in the original)
    float ripple = 0.0f;  // -5..5  modulation depth, sign inverts LFO ("Modulation")
    float visc   = 0.0f;  // 0..10  LFO speed ("Speed")
    int   type   = 0;     // 0..7   LFO wave
    float rev    = 0.0f;  // 0..10  normal reverb amount ("Width" slider)
    bool  io     = false; // normal reverb in/out switch
};

struct Params {
    ChannelParams ch[2];  // 0 = left, 1 = right
    float mix = 50.0f;    // 0..100 % wet. 50 = original behaviour (dry + wet), 100 = fully wet, 0 = dry
};

// ---------------------------------------------------------------- helpers
inline float flushDenormal(float x) { return std::fabs(x) < 1.0e-20f ? 0.0f : x; }

class OnePole {  // parameter smoother
public:
    void setup(float sampleRate, float ms) { a = std::exp(-1.0f / (0.001f * ms * sampleRate)); }
    void reset(float v) { z = v; }
    float process(float target) { z = target + a * (z - target); return z; }
private:
    float a = 0.999f, z = 0.0f;
};

class Lfo {
public:
    void setSampleRate(float sr) { fs = sr; }
    void setRate(float hz) { inc = hz / fs; }
    void setPhase(float p) { phase = p; }
    // wave: 0 sine, 1 triangle, 2 saw up, 3 saw down, 4 square,
    //       5 smooth random, 6 sample & hold, 7 inverted triangle
    float tick(int wave) {
        phase += inc;
        if (phase >= 1.0f) { phase -= 1.0f; prevRnd = curRnd; curRnd = nextRandom(); }
        switch (wave) {
            case 0: return std::sin(6.28318530718f * phase);
            case 1: return 1.0f - 4.0f * std::fabs(phase - 0.5f) + 0.0f * phase; // tri -1..1 (starts at -1)
            case 2: return 2.0f * phase - 1.0f;
            case 3: return 1.0f - 2.0f * phase;
            case 4: return phase < 0.5f ? 1.0f : -1.0f;
            case 5: { float t = phase * phase * (3.0f - 2.0f * phase); return prevRnd + (curRnd - prevRnd) * t; }
            case 6: return curRnd;
            default: return -(1.0f - 4.0f * std::fabs(phase - 0.5f));
        }
    }
private:
    float nextRandom() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 8388608.0f - 1.0f; }
    float fs = 44100.0f, inc = 0.0f, phase = 0.0f, prevRnd = 0.0f, curRnd = 0.0f;
    uint32_t seed = 12345u;
};

class DelayLine {
public:
    void init(int maxSamples) { buf.assign((size_t)maxSamples + 4, 0.0f); w = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }
    void write(float x) { buf[(size_t)w] = x; if (++w >= (int)buf.size()) w = 0; }
    float read(float delaySamples) const {  // linear interpolation, 0 <= delay < size-2
        float rp = (float)w - 1.0f - delaySamples;
        int n = (int)buf.size();
        while (rp < 0.0f) rp += (float)n;
        int i0 = (int)rp; float f = rp - (float)i0;
        int i1 = i0 + 1; if (i1 >= n) i1 -= n;
        if (i0 >= n) i0 -= n;
        return buf[(size_t)i0] * (1.0f - f) + buf[(size_t)i1] * f;
    }
private:
    std::vector<float> buf; int w = 0;
};

// Freeverb-style mono reverb (public-domain algorithm by Jezar; UD-Reverb was
// itself derived from it).
class Freeverb {
public:
    void init(float sr, int spread) {
        static const int combT[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
        static const int apT[4]   = {556, 441, 341, 225};
        float k = sr / 44100.0f;
        for (int i = 0; i < 8; ++i) { combs[i].init((int)((combT[i] + spread) * k) + 1); }
        for (int i = 0; i < 4; ++i) { aps[i].init((int)((apT[i] + spread) * k) + 1); }
        setRoom(0.84f, 0.2f);
    }
    void setRoom(float room, float damp) { fb = room; d1 = damp; d2 = 1.0f - damp; }
    void clear() { for (auto& c : combs) c.clear(); for (auto& a : aps) a.clear(); }
    float process(float x) {
        float in = x * 0.015f, out = 0.0f;
        for (auto& c : combs) out += c.process(in, fb, d1, d2);
        for (auto& a : aps) out = a.process(out);
        return out;
    }
private:
    struct Comb {
        std::vector<float> b; int i = 0; float store = 0.0f;
        void init(int n) { b.assign((size_t)n, 0.0f); i = 0; store = 0.0f; }
        void clear() { std::fill(b.begin(), b.end(), 0.0f); store = 0.0f; }
        float process(float in, float fb, float d1, float d2) {
            float o = b[(size_t)i];
            store = flushDenormal(o * d2 + store * d1);
            b[(size_t)i] = in + store * fb;
            if (++i >= (int)b.size()) i = 0;
            return o;
        }
    };
    struct Allpass {
        std::vector<float> b; int i = 0;
        void init(int n) { b.assign((size_t)n, 0.0f); i = 0; }
        void clear() { std::fill(b.begin(), b.end(), 0.0f); }
        float process(float in) {
            float bo = b[(size_t)i];
            float out = -in + bo;
            b[(size_t)i] = flushDenormal(in + bo * 0.5f);
            if (++i >= (int)b.size()) i = 0;
            return out;
        }
    };
    Comb combs[8]; Allpass aps[4];
    float fb = 0.84f, d1 = 0.2f, d2 = 0.8f;
};

inline float softClip(float x) {
    const float knee = 0.8f;
    float a = std::fabs(x);
    if (a <= knee) return x;
    float y = knee + (1.0f - knee) * std::tanh((a - knee) / (1.0f - knee));
    return x < 0.0f ? -y : y;
}

// ------------------------------------------------------------ one channel
class Channel {
public:
    void prepare(float sampleRate, int index) {
        fs = sampleRate;
        float k = index == 0 ? 1.0f : 1.137f;  // decorrelate L and R
        t1 = 0.061f * k; t2 = 0.137f * k;
        d1.init((int)(0.40f * fs)); d2.init((int)(0.40f * fs));
        lfoA.setSampleRate(fs); lfoB.setSampleRate(fs);
        lfoB.setPhase(0.37f);
        rev.init(fs, index == 0 ? 0 : 23);
        for (auto* s : {&sFb, &sDepth, &sRate, &sRev, &sMix}) s->setup(fs, 20.0f);
        reset();
    }
    void reset() {
        d1.clear(); d2.clear(); rev.clear(); sFb.reset(0); sDepth.reset(0); sRate.reset(0); sRev.reset(0); sMix.reset(0.5f);
        started = false;
    }
    void setParams(const ChannelParams& p) { P = p; }
    void setMix(float percent) { mixT = percent; }
    float process(float x) {
        const float fbT   = std::min(0.92f, std::max(0.0f, P.splash / 10.0f) * 0.92f);
        const float depthT = std::max(-1.0f, std::min(1.0f, P.ripple / 5.0f));
        const float rateT = 0.1f * std::pow(2.0f, std::max(0.0f, std::min(10.0f, P.visc)) * 0.7f);
        const float revT  = std::max(0.0f, std::min(10.0f, P.rev)) / 10.0f;
        if (!started) { sFb.reset(fbT); sDepth.reset(depthT); sRate.reset(rateT); sRev.reset(revT); sMix.reset(mixT / 100.0f); started = true; }
        const float fb = sFb.process(fbT), depth = sDepth.process(depthT), rate = sRate.process(rateT), rv = sRev.process(revT);
        lfoA.setRate(rate); lfoB.setRate(rate * 1.13f);

        const float modSamples = std::fabs(depth) * 0.012f * fs;  // up to +/-12 ms
        const float sgn = depth < 0.0f ? -1.0f : 1.0f;
        const float m1 = sgn * lfoA.tick(P.type) * modSamples;
        const float m2 = sgn * lfoB.tick(P.type) * modSamples;
        const float maxD = (float)(0.40f * fs) - 4.0f;
        const float r1 = std::min(maxD, std::max(1.0f, t1 * fs + m1));
        const float r2 = std::min(maxD, std::max(1.0f, t2 * fs + m2));
        const float o1 = d1.read(r1), o2 = d2.read(r2);
        d1.write(flushDenormal(softClip(x + fb * o1)));
        d2.write(flushDenormal(softClip(x + fb * o2)));
        // feed-forward amount grows with splash/ripple so 0/0 is a clean pass-through
        const float ff = 0.6f * std::min(1.0f, fb * 1.2f + std::fabs(depth) * 0.6f);
        float y = x + ff * 0.5f * (o1 + o2);

        if (P.io) y += rv * kRevGain * rev.process(y);
        else      rev.process(0.0f);  // keep tails decaying while bypassed
        // Dry/wet: 50% = dry at unity + wet at unity (the original sound); 100% = wet only; 0% = dry only.
        const float mx = sMix.process(mixT / 100.0f);
        const float dryG = std::min(1.0f, 2.0f * (1.0f - mx)), wetG = std::min(1.0f, 2.0f * mx);
        return softClip(flushDenormal(dryG * x + wetG * (y - x)));
    }
private:
    static constexpr float kRevGain = 12.0f;  // Freeverb wet scaling (tuned by level test)
    float fs = 44100.0f, t1 = 0.06f, t2 = 0.13f;
    DelayLine d1, d2; Lfo lfoA, lfoB; Freeverb rev; OnePole sFb, sDepth, sRate, sRev, sMix;
    ChannelParams P; float mixT = 50.0f; bool started = false;
};

class Processor {
public:
    void prepare(float sampleRate) { ch[0].prepare(sampleRate, 0); ch[1].prepare(sampleRate, 1); }
    void reset() { ch[0].reset(); ch[1].reset(); }
    void setParams(const Params& p) { ch[0].setParams(p.ch[0]); ch[1].setParams(p.ch[1]); ch[0].setMix(p.mix); ch[1].setMix(p.mix); }
    void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        for (int i = 0; i < n; ++i) { outL[i] = ch[0].process(inL[i]); outR[i] = ch[1].process(inR ? inR[i] : inL[i]); }
    }
private:
    Channel ch[2];
};

}  // namespace MisterLiquid
