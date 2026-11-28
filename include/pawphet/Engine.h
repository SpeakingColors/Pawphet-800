// Pawphet-800 engine: C++ port of reference/engine.js (the playable mockup engine). Pure C++17, no JUCE.
// Smoothness: PolyBLEP saw/pulse, 2x or 4x oversampled voices, ZDF 4-pole ladder with soft feedback saturation,
// exponential analog-style envelopes, 10 ms parameter smoothing, 3 ms steal fades, 2.8 ms onset ramp,
// Kaiser FIR decimation, smooth-knee safety clip.
#pragma once
#include "Fx.h"
#include "Params.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#ifndef M_PI
 #define M_PI 3.14159265358979323846   // MSVC has no M_PI without _USE_MATH_DEFINES
#endif

namespace pawphet
{
namespace dsp
{
inline double exp2f_(double x)
{
    static double T[161]; static bool init = false;
    if (! init) { for (int i = 0; i < 161; ++i) T[i] = std::pow (2.0, i - 80); init = true; }
    if (x < -79) x = -79; else if (x > 79) x = 79;
    const double fl = std::floor (x), f = x - fl;
    return T[(int) fl + 80] * (1 + f * (0.6931471806 + f * (0.2402265070 + f * (0.0555041087 + f * (0.0096181291 + f * 0.0013333558)))));
}
inline double frac (double x) { return x - std::floor (x); }
inline double blep (double t, double dt)
{
    if (t < dt) { const double x = t / dt; return x + x - x * x - 1; }
    if (t > 1 - dt) { const double x = (t - 1) / dt; return x * x + x + x + 1; }
    return 0;
}
inline double sat (double x)
{
    if (x > 3) return 1; if (x < -3) return -1;
    return x * (27 + x * x) / (27 + 9 * x * x);
}
// master: 0.7 = -3.1 dB (presets are levelled there); above 0.7 the range goes on up to +9.1 dB at 1.0
inline double masterGain (double v) { return v * v * 1.43 * (v > 0.7 ? std::pow (10.0, 6.0 * ((v - 0.7) / 0.3) / 20.0) : 1.0); }
inline double softClip (double x)
{
    const double T = 0.9, a = std::fabs (x);
    if (a <= T) return x;
    const double y = T + (1 - T) * std::tanh ((a - T) / (1 - T));
    return x < 0 ? -y : y;
}
}

struct Voice
{
    bool on = false, gate = false, steal = false, uni = false, mono = false;
    double note = 60, key = 60, vel = 1, pitch = 60, target = 60;
    long long age = 0;
    double pA = 0, pB = 0, triA = 0, triB = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, fe = 0, fst = 0, ae = 0, ast = 0;
    double lA[3] {}, lB[3] {}, tA[3] {}, tB[3] {};
    double fade = 1, fadeStep = 0, det = 0, pan = 0, dRnd = 0, cutRnd = 0, uniRnd = 0, g = 0;
    double tolA = 0, tolB = 0, tolT = 0, jit = 0, lpA = 0, lpB = 0, aPend = 0, bLast = 0, onT = 1e9;
};

class Engine
{
public:
    static constexpr int maxPool = 272;

    explicit Engine (double sampleRate = 44100.0) { reset (sampleRate); }

    void reset (double sampleRate)
    {
        sr = sampleRate; P = Params(); S = Params(); fx.reset (sampleRate);
        voices.assign (maxPool, Voice());
        for (auto& v : voices) { v.pA = rand(); v.pB = rand(); }
        held.clear(); latched.clear(); monoKey = -1; monoVel = 0.85; chord = { 0, 3, 7, 10 }; age = 0;
        lfoPh = lfoSH = lfoOut = lfoSmooth = 0; rng = 22222; peakL = peakR = 0; clipL = clipR = 0;
        dcL = dcR = dcxL = dcxR = 0; lastHz = 130.81; sAB = sAA = sBB = 0; syncPolT = 1; syncPol = 1;
        seqSteps.clear(); seqPos = 0; seqT = 0; seqNote = -1; arpPos = 0; arpT = 0; arpNote = -1;
        hasLast = false; lastNote = 60; wasStereo = 0;
        std::fill (std::begin (lg), std::end (lg), 0.0);
        setOS (4);
    }

    // ---- parameters ----
    void set (int idx, double v)
    {
        int n; const auto* t = paramTable (n);
        if (idx < 0 || idx >= n) return;
        const char* k = t[idx].id;
        if (! std::strcmp (k, "os")) { const int o = v >= 3 ? 4 : 2; if (o != os) setOS (o); P.os = o; return; }
        P.*(t[idx].ptr) = v;
        if (! isSmooth (k)) S.*(t[idx].ptr) = v;
        if (! std::strcmp (k, "vmode") || ! std::strcmp (k, "uniVoices")) { allOff (true); monoKey = -1; }
        if (! std::strcmp (k, "hold") && v == 0) { latched.clear(); releaseNotHeld(); }
        if (! std::strcmp (k, "arp") || ! std::strcmp (k, "seq")) allOff (true);
    }
    void set (const char* id, double v) { set (paramIndex (id), v); }

    // ---- notes ----
    void keyOn (int n, double vel)
    {
        if (std::find (held.begin(), held.end(), n) == held.end()) held.push_back (n);
        if (P.hold != 0 && std::find (latched.begin(), latched.end(), n) == latched.end()) latched.push_back (n);
        if (P.arp != 0 || P.seq != 0) return;
        play (n, vel);
    }
    void keyOff (int n)
    {
        auto it = std::find (held.begin(), held.end(), n); if (it != held.end()) held.erase (it);
        if (P.arp != 0 || P.seq != 0) return;
        if (P.hold != 0) return;
        const int vm = (int) P.vmode;
        if (vm >= 1 && vm <= 3)
        {
            if (n != monoKey) return;
            if (! held.empty()) monoPlay (held.back(), monoVel != 0 ? monoVel : 0.85, vm == 2);
            else { stop (n); monoKey = -1; }
            return;
        }
        stop (n);
    }
    void setChord (const std::vector<int>& iv) { chord = iv; }
    void panic() { held.clear(); latched.clear(); allOff (true); }
    void setSeqSteps (const std::vector<int>& s) { seqSteps = s; }
    int latencySamples() const { return fx.latency(); }
    double scopeHz() const
    {
        double lo = 999;
        for (auto& v : voices) if (v.on && v.gate && ! v.steal && v.note < lo) lo = v.note;
        return lo < 999 ? 440 * std::pow (2.0, (lo + P.aFreq + 12 * P.aOct - 69) / 12) : lastHz;
    }
    std::vector<int> heldNotes() const { return held; }
    int activeVoices() const { int a = 0; for (auto& v : voices) if (v.on) ++a; return a; }

    // ---- render ----
    void render (float* L, float* R, int n)
    {
        stepClock (n);
        for (int i0 = 0; i0 < n; i0 += 16) sub (L, R, i0, std::min (16, n - i0));
    }

    Params P, S;
    double peakL = 0, peakR = 0, clipL = 0, clipR = 0;
    int os = 4;
    double sr = 44100;
    Fx fx; double fxL[16] = {}, fxR[16] = {};

private:
    static bool isSmooth (const char* k)
    {
        static const char* keys[] = { "pmFenv","pmOscB","lfoAmt","aPW","bPW","mixA","mixB","mixN","cutoff","res","envAmt","kbd","volume","uniDetune","uniSpread","drift","aFine","bFine","pwmA","pwmB" };
        for (auto* s : keys) if (! std::strcmp (s, k)) return true;
        return false;
    }
    double rand() { rng = (uint32_t) (rng * 1664525u + 1013904223u); return (double) rng / 4294967296.0; }
    static double tms (double x) { return 0.001 * std::pow (10000.0, std::pow (std::max (0.0, x), 0.6)); }
    double lfoHz() const { return 0.05 * std::pow (600.0, P.lfoRate); }

    void setOS (int o)
    {
        os = o; fsOS = sr * o;
        const int N = 32 * o; const double fc = std::min (20500.0, sr * 0.43) / fsOS;
        fir.assign (N, 0.f); std::vector<double> h (N); double sum = 0;
        const double beta = 7.5;
        auto I0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 25; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        for (int i = 0; i < N; ++i)
        {
            const double m = i - (N - 1) / 2.0;
            const double sinc = m == 0 ? 2 * fc : std::sin (2 * M_PI * fc * m) / (M_PI * m);
            const double r = 2.0 * i / (N - 1) - 1;
            h[i] = sinc * I0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / I0 (beta); sum += h[i];
        }
        for (int i = 0; i < N; ++i) fir[i] = (float) (h[i] / sum);
        firN = N; bufL.assign (N * 2, 0.f); bufR.assign (N * 2, 0.f); bpos = 0;
        for (auto& v : voices) v.s1 = v.s2 = v.s3 = v.s4 = 0;
    }

    static double uniDs (int U) { return 0.7 + 0.3 * std::log2 ((double) std::max (2, U)); }
    static double uniPan (int i, int U) { if (U < 2) return 0; const double x = (double) i / (U - 1) * 2 - 1; return (i % 2 ? 1 : -1) * (0.78 + 0.22 * std::fabs (x)); }

    void play (int n, double vel)
    {
        if ((int) P.lfoMode == 2) lfoPh = 0;
        const int mode = (int) P.vmode;
        if (mode >= 1 && mode <= 3) { monoPlay (n, vel, mode == 2); lastHz = 440 * std::pow (2.0, (n - 69) / 12.0); return; }
        if (mode == 4)
        {
            const int U = std::max (1, std::min ((int) std::lround (P.uniVoices), (int) P.poly));
            for (auto& v : voices) if (v.on && v.uni && v.key == n && ! v.steal) { v.steal = true; v.fadeStep = 1 / (0.003 * sr); }
            for (int i = 0; i < U; ++i)
            {
                const double x = U == 1 ? 0 : (double) i / (U - 1) * 2 - 1;
                Voice* v = startVoice (n, n, vel, x * uniDs (U), uniPan (i, U), std::pow ((double) U, -0.3), true);
                v->uni = U > 1; v->uniRnd = (rand() - 0.5) * 0.2; v->cutRnd = x * 0.15;
            }
            lastHz = 440 * std::pow (2.0, (n - 69) / 12.0); return;
        }
        std::vector<int> notes;
        if (mode == 5) for (int iv : chord) notes.push_back (n + iv); else notes.push_back (n);
        for (int m : notes) startVoice (m, n, vel, 0, 0, notes.size() > 1 ? 0.75 : 1, false);
        lastHz = 440 * std::pow (2.0, (notes[0] - 69) / 12.0);
    }

    void monoPlay (int n, double vel, bool legato)
    {
        const int U = (int) P.vmode == 3 ? std::max (1, std::min ((int) std::lround (P.uniVoices), (int) P.poly)) : 1;
        const double g = std::pow ((double) U, -0.3), ds = uniDs (U);
        std::vector<Voice*> cur;
        for (auto& v : voices) if (v.on && v.mono && ! v.steal) cur.push_back (&v);
        monoKey = n; monoVel = vel;
        if ((int) cur.size() == U)
        {
            for (int i = 0; i < (int) cur.size(); ++i)
            {
                Voice& v = *cur[i];
                const double x = U == 1 ? 0 : (double) i / (U - 1) * 2 - 1;
                if (legato && v.gate) { v.note = n; v.key = n; v.target = n; if (P.glide <= 0.001) v.pitch = n; v.age = ++age; }
                else { trig (v, n, n, vel, x * ds, uniPan (i, U), g, false); v.uni = U > 1; v.mono = true; }
            }
        }
        else
        {
            for (auto* v : cur) { v->steal = true; v->fadeStep = 1 / (0.003 * sr); }
            for (int i = 0; i < U; ++i)
            {
                const double x = U == 1 ? 0 : (double) i / (U - 1) * 2 - 1;
                Voice* v = startVoice (n, n, vel, x * ds, uniPan (i, U), g, true);
                v->uni = U > 1; v->mono = true; v->uniRnd = (rand() - 0.5) * 0.2; v->cutRnd = x * 0.15;
            }
        }
        lastNote = n; hasLast = true;
    }

    void stop (int n) { for (auto& v : voices) if (v.on && v.gate && v.key == n) v.gate = false; }

    Voice* startVoice (double note, double key, double vel, double det, double pan, double gain, bool uni)
    {
        const int poly = (int) P.poly;
        int active = 0; Voice* freeV = nullptr; Voice* oldest = nullptr;
        for (auto& v : voices)
        {
            if (v.on && ! v.steal) { ++active; if (! oldest || v.age < oldest->age) oldest = &v; }
            else if (! v.on && ! freeV) freeV = &v;
        }
        if (! uni)
            for (auto& v : voices)
                if (v.on && ! v.steal && v.note == note && v.key == key && ! v.uni) { trig (v, note, key, vel, det, pan, gain, false); return &v; }
        if (active >= poly && oldest) { oldest->steal = true; oldest->fadeStep = 1 / (0.003 * sr); }
        if (! freeV)
        {
            freeV = &voices[0];
            for (auto& v : voices) if (v.fade < freeV->fade) freeV = &v;
        }
        trig (*freeV, note, key, vel, det, pan, gain, true);
        return freeV;
    }

    void trig (Voice& v, double note, double key, double vel, double det, double pan, double gain, bool fresh)
    {
        const bool glide = P.glide > 0.001;
        if (fresh)
        {
            v.pitch = glide ? (hasLast ? lastNote : note) : note;
            v.s1 = v.s2 = v.s3 = v.s4 = 0; v.fe = 0; v.ae = 0; v.triA = 0; v.triB = 0;
            v.pA = rand(); v.pB = rand();
            for (int l = 0; l < 3; ++l)
            {
                v.lA[l] = std::fmod (v.pA * (l + 2) * 0.6180339 + 0.37 * (l + 1), 1.0);
                v.lB[l] = std::fmod (v.pB * (l + 2) * 0.7548777 + 0.29 * (l + 1), 1.0);
                v.tA[l] = 0; v.tB[l] = 0;
            }
            v.cutRnd = (rand() - 0.5) * 0.6; v.dRnd = rand() * 6.28;
            v.tolA = rand() - 0.5; v.tolB = rand() - 0.5; v.tolT = rand() - 0.5; v.jit = 0; v.lpA = 0; v.lpB = 0;
            v.fade = 1; v.steal = false; v.on = true; v.onT = 0; v.aPend = 0; v.bLast = 0; v.uniRnd = 0;
        }
        v.note = note; v.key = key; v.target = note; v.vel = vel; v.det = det; v.pan = pan; v.g = gain;
        v.gate = true; v.fst = 0; v.ast = 0; v.age = ++age; v.uni = false; v.mono = false;
        if (! glide) v.pitch = note;
        lastNote = note; hasLast = true;
    }

    void releaseNotHeld()
    {
        for (auto& v : voices)
            if (v.on && v.gate && std::find (held.begin(), held.end(), (int) v.key) == held.end()) v.gate = false;
    }
    void allOff (bool fast)
    {
        for (auto& v : voices) if (v.on) { v.gate = false; if (fast) { v.steal = true; v.fadeStep = 1 / (0.005 * sr); } }
        arpNote = -1; seqNote = -1;
    }

    void stepClock (int n)
    {
        const double spb = 60.0 / P.bpm * sr;
        if (P.arp != 0)
        {
            std::vector<int> notes = P.hold != 0 ? latched : held; std::sort (notes.begin(), notes.end());
            static const double divs[] = { 1, 0.5, 0.25, 0.125 };
            const int ar = (int) P.arpRate; const double div = (ar >= 0 && ar < 4) ? divs[ar] : 0.25;
            const double stepLen = div * spb, gateLen = stepLen * P.arpGate;
            for (int i = 0; i < n; ++i)
            {
                if (arpT == 0 && ! notes.empty())
                {
                    std::vector<int> sq; for (int o = 0; o < (int) P.arpOct; ++o) for (int m : notes) sq.push_back (m + 12 * o);
                    const int L = (int) sq.size(), mode = (int) P.arpMode; int idx;
                    if (mode == 0) idx = arpPos % L;
                    else if (mode == 1) idx = L - 1 - (arpPos % L);
                    else if (mode == 2) { const int P2 = std::max (1, 2 * L - 2); const int q = arpPos % P2; idx = q < L ? q : P2 - q; }
                    else idx = (int) std::floor (rand() * L);
                    arpNote = sq[idx]; play (arpNote, 0.85); ++arpPos;
                }
                if (arpT == (int) std::floor (gateLen) && arpNote >= 0) { stop (arpNote); arpNote = -1; }
                ++arpT; if (arpT >= stepLen) arpT = 0;
                if (notes.empty()) arpPos = 0;
            }
        }
        else if (P.seq != 0 && ! seqSteps.empty())
        {
            const double stepLen = 0.25 * spb, gateLen = stepLen * 0.6;
            const int tr = held.empty() ? 0 : held.back() - seqSteps[0];
            for (int i = 0; i < n; ++i)
            {
                if (seqT == 0) { seqNote = seqSteps[seqPos % seqSteps.size()] + tr; play (seqNote, 0.85); ++seqPos; }
                if (seqT == (int) std::floor (gateLen) && seqNote >= 0) { stop (seqNote); seqNote = -1; }
                ++seqT; if (seqT >= stepLen) seqT = 0;
            }
        }
    }

    void sub (float* L, float* R, int i0, int m);

    // state
    double fsOS = 176400; std::vector<Voice> voices; std::vector<int> held, latched, chord;
    int monoKey = -1; double monoVel = 0.85; long long age = 0;
    double lfoPh = 0, lfoSH = 0, lfoOut = 0, lfoSmooth = 0; uint32_t rng = 22222;
    double dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, lastHz = 130.81;
    double sAB = 0, sAA = 0, sBB = 0, syncPolT = 1, syncPol = 1;
    std::vector<int> seqSteps; int seqPos = 0, seqT = 0, seqNote = -1, arpPos = 0, arpT = 0, arpNote = -1;
    bool hasLast = false; double lastNote = 60; double wasStereo = 0;
    std::vector<float> fir, bufL, bufR; int firN = 0, bpos = 0;
    double lr[3] {}, lg[3] {}, lw[3] {}, lrv[3] {};
    double mixL[128] {}, mixR[128] {};
};

inline void Engine::sub (float* L, float* R, int i0, int m)
{
    using namespace dsp;
    const Params& p = P; Params& s = S;
    const int OS = os; const double sr_ = sr;
    const double sm = 1 - std::exp (-m / (0.010 * sr_));
    s.pmFenv += (p.pmFenv - s.pmFenv) * sm; s.pmOscB += (p.pmOscB - s.pmOscB) * sm; s.lfoAmt += (p.lfoAmt - s.lfoAmt) * sm;
    s.aPW += (p.aPW - s.aPW) * sm; s.bPW += (p.bPW - s.bPW) * sm; s.mixA += (p.mixA - s.mixA) * sm; s.mixB += (p.mixB - s.mixB) * sm;
    s.mixN += (p.mixN - s.mixN) * sm; s.cutoff += (p.cutoff - s.cutoff) * sm; s.res += (p.res - s.res) * sm; s.envAmt += (p.envAmt - s.envAmt) * sm;
    s.kbd += (p.kbd - s.kbd) * sm; s.volume += (p.volume - s.volume) * sm; s.uniDetune += (p.uniDetune - s.uniDetune) * sm;
    s.uniSpread += (p.uniSpread - s.uniSpread) * sm; s.drift += (p.drift - s.drift) * sm; s.aFine += (p.aFine - s.aFine) * sm; s.bFine += (p.bFine - s.bFine) * sm; s.pwmA += (p.pwmA - s.pwmA) * sm; s.pwmB += (p.pwmB - s.pwmB) * sm;

    static const double lfoDiv[] = { 4, 2, 1, 0.5, 0.25, 0.125 };
    const double lfoInc = ((int) p.lfoMode == 1 ? (p.bpm / 60) / lfoDiv[std::min (5, (int) std::floor (p.lfoRate * 6))] : lfoHz()) / sr_;
    lfoPh += lfoInc * m; if (lfoPh >= 1) { lfoPh -= std::floor (lfoPh); lfoSH = rand() * 2 - 1; }
    const double ph = lfoPh; double lo;
    switch ((int) p.lfoShape)
    {
        case 0: lo = std::sin (6.283185307 * ph); break;
        case 1: lo = 1 - 4 * std::fabs (ph - 0.5); break;
        case 2: lo = 2 * ph - 1; break;
        case 3: lo = 1 - 2 * ph; break;
        case 4: lo = ph < 0.5 ? 1 : -1; break;
        default: lo = lfoSH;
    }
    lfoSmooth += (lo - lfoSmooth) * (1 - std::exp (-m / (0.004 * sr_)));
    const double lfo = lfoSmooth * s.lfoAmt;
    const double lfoPitch = p.lfoFreq != 0 ? lfo * 2.0 : 0, lfoPW = p.lfoPW != 0 ? lfo * 0.42 : 0, lfoCut = p.lfoFilt != 0 ? lfo * 36 : 0;
    auto ec = [&] (double t) { return 1 - std::exp (-4.6 / (std::max (t, 0.001) * sr_)); };
    const double fAc = 1 - std::exp (-1.25 / (tms (p.fA) * sr_)), fDc = ec (tms (p.fD)), fRc = ec (tms (p.fR));
    const double aAc = 1 - std::exp (-1.25 / (tms (p.aA) * sr_)), aDc = ec (tms (p.aD)), aRc = ec (std::max (0.003, tms (p.aR)));
    const double glideC = p.glide < 0.001 ? 1 : 1 - std::exp (-4.6 * m / ((0.002 + 2.5 * p.glide * p.glide) * sr_));
    const double tune = p.tune / 100;
    const bool aSaw = p.aSaw != 0, aTri = p.aTri != 0, aPul = p.aPulse != 0, bSaw = p.bSaw != 0, bTri = p.bTri != 0, bPul = p.bPulse != 0, sync = p.sync != 0;
    const double aOn = p.aSaw + p.aTri + p.aPulse, bOn = p.bSaw + p.bTri + p.bPulse;
    const double aNorm = aOn != 0 ? 1 / std::sqrt (aOn) : 0, bNorm = bOn != 0 ? 1 / std::sqrt (bOn) : 0;
    const double cutBase = 20 * std::pow (1000.0, s.cutoff);
    const double k = 4.05 * std::pow (s.res, 1.15), comp = 1 + k * 0.42;
    const double fmax = std::min (24000.0, fsOS * 0.22);
    const bool pmDestA = p.pmDestA != 0, pmDestF = p.pmDestF != 0;
    const double pmB = pmDestA ? s.pmOscB * 30 / 12 : 0, pmBF = pmDestF ? s.pmOscB * 2 : 0;
    const double mixA = s.mixA, mixB = s.mixB, mixN = s.mixN * 0.6;
    const double piOS = M_PI / fsOS, velS = p.velSens, kSlew = 1 - std::exp (-2 * M_PI * 16000 / fsOS);
    const int NLt = std::min (3, std::max (0, (int) std::lround (p.layers) - 1));
    const double dc = 4 + s.uniDetune * 36;
    double ex[5]; int nex = 0;
    if (p.layerOct != 0) ex[nex++] = 1200 + dc * 0.5;
    if (p.layerSub != 0) ex[nex++] = -1200 - dc * 0.5;
    ex[nex++] = dc; ex[nex++] = -dc; ex[nex++] = dc * 2;
    int NL = 0; double w2s = 0;
    for (int l = 0; l < 3; ++l)
    {
        lg[l] += ((l < NLt ? 1 : 0) - lg[l]) * sm; if (lg[l] < 0.0005 && l >= NLt) lg[l] = 0;
        lr[l] = exp2f_ (ex[l] / 1200); lw[l] = 0.8 * lg[l]; w2s += lw[l] * lw[l]; if (lg[l] > 0) NL = l + 1;
    }
    const double lNorm = 1 / std::sqrt (1 + w2s);
    const int NB = m * OS;
    double* mxL = mixL; double* mxR = mixR;
    for (int t = 0; t < NB; ++t) { mxL[t] = 0; mxR[t] = 0; }
    const double pol0 = syncPol, polT = sync ? syncPolT : 1;
    const double pol1 = pol0 + std::max (-1.0, std::min (1.0, polT - pol0)) * std::min (1.0, m / (0.010 * sr_) * 2);
    syncPol = pol1; const double polStep = (pol1 - pol0) / (m * OS);
    double cAB = 0, cAA = 0, cBB = 0;
    bool stereo = false; uint32_t rngLocal = rng;
    const double onN = std::max (1.0, std::round (0.0028 * sr_));
    for (int vi = 0; vi < (int) voices.size(); ++vi)
    {
        Voice& v = voices[vi]; if (! v.on) continue;
        v.pitch += (v.target - v.pitch) * glideC;
        v.dRnd += 0.7 * m / sr_ * 6.283 * (1 + (vi % 7) * 0.13);
        v.jit = v.jit * 0.97 + (rand() - 0.5) * 0.004;
        const double drift = s.drift * (0.06 * (std::sin (v.dRnd) + 0.5 * std::sin (v.dRnd * 2.31 + vi)) + v.jit);
        const double uniDet = v.uni ? (v.det * s.uniDetune * 0.5 + v.uniRnd * s.uniDetune * 0.1
                              + (0.02 + 0.06 * s.uniDetune) * (0.65 * std::sin (v.dRnd * 0.45 + vi * 1.3) + 0.35 * std::sin (v.dRnd * 0.19 + vi * 2.7))) : 0;
        const double base = v.pitch + tune + drift + uniDet + lfoPitch;
        const double pAst = base + p.aFreq + 12 * p.aOct + s.aFine + v.tolA * s.drift * 0.05;
        const double pBst = (p.bKbd != 0 ? base : 24 + tune + lfoPitch) + p.bFreq + 12 * p.bOct + s.bFine + v.tolB * s.drift * 0.05;
        const double fA0 = 440 * exp2f_ ((pAst - 69) / 12) / fsOS;
        const double dtB = std::min (0.45, 440 * exp2f_ ((pBst - 69) / 12) / fsOS);
        const double pwA = std::min (0.95, std::max (0.05, s.aPW + lfoPW + s.pwmA * 0.42 * lfoSmooth)), pwB = std::min (0.95, std::max (0.05, s.bPW + lfoPW + s.pwmB * 0.42 * lfoSmooth));
        const double kt = s.kbd * (v.pitch - 60);
        const double ampBase = (1 - velS + velS * v.vel) * v.g * 0.42;
        double gl = 1, gr = 1;
        if (v.pan != 0 && s.uniSpread > 0.001) { const double a = (v.pan * s.uniSpread + 1) * 0.785398; gl = std::cos (a) * 1.4142; gr = std::sin (a) * 1.4142; stereo = true; }
        double* lA = v.lA; double* lB = v.lB; double* tA = v.tA; double* tB = v.tB;
        const double wd = 1.5 + 4 * s.uniDetune;
        for (int l = 0; l < NL; ++l) lrv[l] = lr[l] * exp2f_ (wd * std::sin (v.dRnd * 0.35 + l * 2.1 + vi * 0.9) / 1200);
        double aPend = v.aPend, lpA = v.lpA, lpB = v.lpB;
        double s1 = v.s1, s2 = v.s2, s3 = v.s3, s4 = v.s4, pa = v.pA, pb = v.pB, ta = v.triA, tb = v.triB, bPrev = v.bLast;
        const double tf = 1 + v.tolT * s.drift * 0.08;
        const double fAcv = std::min (1.0, fAc * tf), fDcv = std::min (1.0, fDc * tf), aDcv = std::min (1.0, aDc / tf);
        double fe = v.fe, ae = v.ae, fst = v.fst, ast = v.ast, fade = v.fade; bool dead = false;
        double onT = v.onT;
        const bool gate = v.gate;
        for (int i = 0; i < m; ++i)
        {
            if (gate)
            {
                if (fst == 0) { fe += (1.3 - fe) * fAcv; if (fe >= 1) { fe = 1; fst = 1; } } else fe += (p.fS - fe) * fDcv;
                if (ast == 0) { ae += (1.3 - ae) * aAc; if (ae >= 1) { ae = 1; ast = 1; } } else ae += (p.aS - ae) * aDcv;
            }
            else { fe -= fe * fRc; ae -= ae * aRc; }
            if (v.steal) { fade -= v.fadeStep; if (fade <= 0) { fade = 0; dead = true; } }
            const double cutSt = s.envAmt * 72 * fe + kt + lfoCut + v.cutRnd + (pmDestF ? s.pmFenv * 48 * fe : 0);
            const double fcB = cutBase * exp2f_ (cutSt / 12);
            const double pmA = pmDestA ? s.pmFenv * 4 * fe : 0;
            double onG = 1; if (onT < onN) { const double q = onT / onN; onG = q * q * (3 - 2 * q); onT += 1; }
            const double ampG = ae * ampBase * fade * onG;
            const double fA1 = fA0 * exp2f_ (pmA);
            for (int o = 0; o < OS; ++o)
            {
                pb += dtB; bool wrapB = false; if (pb >= 1) { pb -= 1; wrapB = true; }
                double bo = 0;
                if (bSaw) bo += 2 * pb - 1 - blep (pb, dtB);
                if (bPul) bo += (pb < pwB ? 1 : -1) + blep (pb, dtB) - blep (frac (pb - pwB + 1), dtB);
                if (bTri) { tb = tb * 0.9995 + ((pb < 0.5 ? 1 : -1) + blep (pb, dtB) - blep (frac (pb + 0.5), dtB)) * 4 * dtB; bo += tb; }
                if (NL) for (int l = 0; l < NL; ++l)
                {
                    const double dl = std::min (0.45, dtB * lrv[l]); double pp = lB[l] + dl; if (pp >= 1) pp -= 1; lB[l] = pp; double w = 0;
                    if (bSaw) w += 2 * pp - 1 - blep (pp, dl);
                    if (bPul) w += (pp < pwB ? 1 : -1) + blep (pp, dl) - blep (frac (pp - pwB + 1), dl);
                    if (bTri) { const double t = tB[l] * 0.9995 + ((pp < 0.5 ? 1 : -1) + blep (pp, dl) - blep (frac (pp + 0.5), dl)) * 4 * dl; tB[l] = t; w += t; }
                    bo += w * lw[l];
                }
                bo *= bNorm * lNorm; lpB += (bo - lpB) * kSlew; bo = lpB;
                double dtA = pmB != 0 ? fA1 * exp2f_ (pmB * bPrev) : fA1; if (dtA > 0.45) dtA = 0.45;
                const double paPrev = pa;
                pa += dtA;
                double ao = 0, prevCorr = 0;
                if (sync && wrapB)
                {
                    const double d = pb / dtB, paE = frac (paPrev + dtA * (1 - d)), r1 = -(1 - d) * (1 - d) * 0.5, r0 = d * d * 0.5;
                    pa = dtA * d;
                    if (aSaw) { const double h = -2 * paE; ao += 2 * pa - 1 + h * r1; prevCorr += h * r0; }
                    if (aPul) { const double h = 1 - (paE < pwA ? 1 : -1); ao += (pa < pwA ? 1 : -1) + h * r1; prevCorr += h * r0; }
                    if (aTri) { ta = ta * 0.9995 + (pa < 0.5 ? 1 : -1) * 4 * dtA; ao += ta; }
                }
                else
                {
                    if (pa >= 1) pa -= std::floor (pa);
                    if (aSaw) ao += 2 * pa - 1 - blep (pa, dtA);
                    if (aPul) ao += (pa < pwA ? 1 : -1) + blep (pa, dtA) - blep (frac (pa - pwA + 1), dtA);
                    if (aTri) { ta = ta * 0.9995 + ((pa < 0.5 ? 1 : -1) + blep (pa, dtA) - blep (frac (pa + 0.5), dtA)) * 4 * dtA; ao += ta; }
                }
                const double aOut = (aPend + prevCorr) * aNorm; aPend = ao; ao = aOut;
                if (NL && ! sync)
                {
                    double sumL = 0;
                    for (int l = 0; l < NL; ++l)
                    {
                        const double dl = std::min (0.45, dtA * lrv[l]); double pp = lA[l] + dl; if (pp >= 1) pp -= 1; lA[l] = pp; double w = 0;
                        if (aSaw) w += 2 * pp - 1 - blep (pp, dl);
                        if (aPul) w += (pp < pwA ? 1 : -1) + blep (pp, dl) - blep (frac (pp - pwA + 1), dl);
                        if (aTri) { const double t = tA[l] * 0.9995 + ((pp < 0.5 ? 1 : -1) + blep (pp, dl) - blep (frac (pp + 0.5), dl)) * 4 * dl; tA[l] = t; w += t; }
                        sumL += w * lw[l];
                    }
                    ao = (ao + sumL * aNorm) * lNorm;
                }
                if (sync) { cAB += ao * bo; cAA += ao * ao; cBB += bo * bo; }
                ao *= pol0 + polStep * (i * OS + o);
                lpA += (ao - lpA) * kSlew; ao = lpA;
                bPrev = bo;
                double x = mixA * ao + mixB * bo;
                if (mixN > 0) { rngLocal = (uint32_t) (rngLocal * 1664525u + 1013904223u); x += mixN * ((double) rngLocal / 2147483648.0 - 1); }
                double fc = pmBF != 0 ? fcB * exp2f_ (pmBF * bo) : fcB;
                if (fc < 15) fc = 15; else if (fc > fmax) fc = fmax;
                const double w = fc * piOS, w2 = w * w, g = w * (15 - w2) / (15 - 6 * w2);
                const double G = g / (1 + g), beta = 1 / (1 + g), G2 = G * G, G3 = G2 * G, G4 = G3 * G;
                double xm = x * 0.8; xm = xm > 3 ? 1 : xm < -3 ? -1 : xm * (27 + xm * xm) / (27 + 9 * xm * xm); const double u = xm * 1.25 * comp;
                const double y4e = (G4 * u + beta * (G3 * s1 + G2 * s2 + G * s3 + s4)) / (1 + k * G4);
                double xin = u - k * y4e; xin = xin > 3 ? 1 : xin < -3 ? -1 : xin * (27 + xin * xin) / (27 + 9 * xin * xin);
                double vv = (xin - s1) * G; const double y1 = vv + s1; s1 = y1 + vv;
                double q = y1 * 0.7; q = q > 3 ? 1 : q < -3 ? -1 : q * (27 + q * q) / (27 + 9 * q * q);
                vv = (q * 1.4286 - s2) * G; const double y2 = vv + s2; s2 = y2 + vv;
                q = y2 * 0.7; q = q > 3 ? 1 : q < -3 ? -1 : q * (27 + q * q) / (27 + 9 * q * q);
                vv = (q * 1.4286 - s3) * G; const double y3 = vv + s3; s3 = y3 + vv;
                vv = (y3 - s4) * G; const double y4 = vv + s4; s4 = y4 + vv;
                const double out = y4 * ampG; const int idx = i * OS + o;
                mxL[idx] += out * gl; mxR[idx] += out * gr;
            }
        }
        v.s1 = s1; v.s2 = s2; v.s3 = s3; v.s4 = s4; v.pA = pa; v.pB = pb; v.triA = ta; v.triB = tb; v.bLast = bPrev; v.aPend = aPend; v.lpA = lpA; v.lpB = lpB;
        v.fe = fe; v.ae = ae; v.fst = fst; v.ast = ast; v.fade = fade; v.onT = onT;
        if (dead || (! gate && ae < 1e-4)) { v.on = false; v.steal = false; }
    }
    rng = rngLocal;
    if (sync)
    {
        const double dk = std::exp (-m / (0.030 * sr_));
        sAB = sAB * dk + cAB; sAA = sAA * dk + cAA; sBB = sBB * dk + cBB;
        const double corr = sAB / std::sqrt (sAA * sBB + 1e-12);
        if (corr < -0.06) syncPolT = -1; else if (corr > 0.06) syncPolT = 1;
    }
    else { sAB = sAA = sBB = 0; }
    const int N = firN;
    double pkL = peakL, pkR = peakR;
    const double vol = s.volume, mg = masterGain (vol) * std::pow (10.0, p.trim / 20);
    for (int i = 0; i < m; ++i)
    {
        for (int o = 0; o < OS; ++o)
        {
            const int pp = bpos, idx = i * OS + o; bufL[pp] = bufL[pp + N] = (float) mxL[idx]; bufR[pp] = bufR[pp + N] = (float) mxR[idx];
            bpos = pp + 1 == N ? 0 : pp + 1;
        }
        const int b0 = bpos; double yl = 0, yr = 0;
        if (stereo || wasStereo > 0) { for (int t = 0; t < N; ++t) { const double h = fir[t]; yl += h * bufL[b0 + t]; yr += h * bufR[b0 + t]; } }
        else { for (int t = 0; t < N; ++t) yl += fir[t] * bufL[b0 + t]; yr = yl; }
        const double dl = yl - dcxL + 0.9995 * dcL; dcxL = yl; dcL = dl;
        const double dr = yr - dcxR + 0.9995 * dcR; dcxR = yr; dcR = dr;
        fxL[i] = dl * mg; fxR[i] = dr * mg;
    }
    fx.run (fxL, fxR, m, S, P.bpm);
    for (int i = 0; i < m; ++i)
    {
        const double ol = fxL[i], orr = fxR[i], al = std::fabs (ol), ar = std::fabs (orr);
        if (al > pkL) pkL = al; if (ar > pkR) pkR = ar;
        if (al > 1) clipL = 1; if (ar > 1) clipR = 1;
        L[i0 + i] = (float) softClip (ol); R[i0 + i] = (float) softClip (orr);
    }
    wasStereo = stereo ? N : std::max (0.0, wasStereo - m * OS);
    peakL = pkL; peakR = pkR;
}
}
