// Pawphet-800 FX rack: C++ port of the PawFx class in reference/engine.js (the mockup engine), kept line for line so
// tools/parity.js can compare both. Order: drive trio, 8-band EQ (dynamic + saturation per band), opto leveller, chorus,
// delay (Purrrverb shimmer delay), reverb (Purrrverb plate / hall / velvet / room / chamber / arena + Lexicat blend),
// OTT, multiband compressor, lookahead limiter (always on, -0.3 dBFS, 1.5 ms).
// The reverb and delay engines are ports of SpeakingColors/Purrrverb src/Reverb.h (via the JS copy).
#pragma once
#include "Params.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace pawphet
{
namespace fxd
{
constexpr double PI_ = 3.14159265358979323846;
inline double cl01 (double v) { return std::max (0.0, std::min (1.0, v)); }
inline uint32_t lcg (uint32_t s) { return s * 1664525u + 1013904223u; }
inline double sstep (double t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

// ---------- delay line and allpass (float storage, like the JS Float32Array) ----------
struct PDL
{
    std::vector<float> buf; int w = 0;
    PDL() = default;
    explicit PDL (int max) : buf ((size_t) max + 4, 0.0f) {}
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void keepRecent (int K)
    {
        const int n = (int) buf.size(); K = std::min (K, n); const int s = (w - K + n) % n;
        if (s <= w) { std::fill (buf.begin(), buf.begin() + s, 0.0f); std::fill (buf.begin() + w, buf.end(), 0.0f); } else std::fill (buf.begin() + w, buf.begin() + s, 0.0f);
    }
    void push (double x) { buf[(size_t) w] = (float) x; w = (w + 1) % (int) buf.size(); }
    double read (double d) const
    {
        const int n = (int) buf.size(); double p = w - d; while (p < 0) p += n;
        const int i = (int) std::floor (p), j = (i + 1) % n; const double f = p - i;
        return buf[(size_t) (i % n)] * (1 - f) + buf[(size_t) j] * f;
    }
    double readInt (int d) const { const int n = (int) buf.size(); return buf[(size_t) ((w + n - d) % n)]; }
    int capacity() const { return (int) buf.size() - 4; }
};
struct PAP
{
    int len = 0; PDL dl;
    PAP() = default;
    PAP (int l, int maxMod = 0) : len (l), dl (l + maxMod + 2) {}
    double readInt (int d) const { return dl.readInt (d); }
    double tick (double x, double g, double mod = 0) { const double d = dl.read (len + mod), v = x - g * d; dl.push (v); return d + g * v; }
};

struct RevP { double decay = 0.6, dampHz = 6000, preDelayMs = 0, size = 1, modDepth = 0.5, color = 0, special = 0.5, bass = 1, xoverHz = 500,
              shape = 0.5, spread = 0.5, diffusion = 0.7, spin = 0.5, wander = 0.5, early = 0.5; int lexMode = 0; };

class PlateRev
{
public:
    explicit PlateRev (double sr_) : sr (sr_), k (sr_ / 29761), pre ((int) std::trunc (0.5 * sr_))
    {
        const int ins[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) inn[i] = PAP (sc (ins[i]));
        for (int b = 0; b < 2; ++b) { ap1[b] = PAP (sc (b ? 908 : 672), 64); d1[b] = PDL (sc (b ? 4217 : 4453) + 8); ap2[b] = PAP (sc (b ? 2656 : 1800), sc (300)); d2[b] = PDL (sc (b ? 3163 : 3720) + 8); }
    }
    int sc (int n) const { return std::max (2, (int) std::round (n * k)); }
    void process (double inL, double inR, const RevP& p)
    {
        pre.push (0.5 * (inL + inR));
        double x = p.preDelayMs > 0 ? pre.read (std::max (1.0, p.preDelayMs * 0.001 * sr)) : pre.readInt (1);
        const double damp = std::exp (-2 * PI_ * p.dampHz / sr);
        x = inn[0].tick (x, 0.75); x = inn[1].tick (x, 0.75); x = inn[2].tick (x, 0.625); x = inn[3].tick (x, 0.625);
        const double decay = std::min (0.97, 0.2 + 0.77 * p.decay);
        lfo += 2 * PI_ * 0.8 / sr; if (lfo > 6.2831853) lfo -= 6.2831853;
        const double mod = p.modDepth * 16 * k * std::sin (lfo); double nb[2] = { 0, 0 };
        for (int b = 0; b < 2; ++b)
        {
            const double inp = x + decay * fb[1 - b]; const double s = ap1[b].tick (inp, -0.7, b ? -mod : mod); d1[b].push (s);
            const double v = d1[b].read (sc (b ? 4217 : 4453)); lp[b] = v * (1 - damp) + lp[b] * damp;
            const double t = ap2[b].tick (lp[b] * decay, 0.5); d2[b].push (t); nb[b] = d2[b].read (sc (b ? 3163 : 3720));
        }
        fb[0] = nb[0]; fb[1] = nb[1];
        oL = 0.3 * (d1[0].readInt (sc (266)) + d1[0].readInt (sc (2974)) - ap2[0].readInt (sc (1913)) + d2[0].readInt (sc (1996)) - d1[1].readInt (sc (1990)) - ap2[1].readInt (sc (187)) - d2[1].readInt (sc (1066)));
        oR = 0.3 * (d1[1].readInt (sc (353)) + d1[1].readInt (sc (3627)) - ap2[1].readInt (sc (1228)) + d2[1].readInt (sc (2673)) - d1[0].readInt (sc (2111)) - ap2[0].readInt (sc (335)) - d2[0].readInt (sc (121)));
    }
    double oL = 0, oR = 0;
private:
    double sr, k; PDL pre; PAP inn[4]; PAP ap1[2], ap2[2]; PDL d1[2], d2[2];
    double lp[2] {}, fb[2] {}, lfo = 0;
};

class HallRev
{
public:
    explicit HallRev (double sr_) : sr (sr_), pre ((int) std::trunc (0.5 * sr_))
    {
        static const double DIFF[4] = { 5.1, 7.7, 11.3, 13.9 };
        for (int i = 0; i < 8; ++i) dl[i] = PDL ((int) std::trunc (0.25 * sr_));
        for (int i = 0; i < 4; ++i) { dfL[i] = PAP ((int) std::trunc (DIFF[i] * 0.001 * sr_)); dfR[i] = PAP ((int) std::trunc ((DIFF[i] + 1.7) * 0.001 * sr_)); }
    }
    void process (double inL, double inR, const RevP& p)
    {
        static const double LINES[8] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 71.3 };
        pre.push (0.5 * (inL + inR));
        const double x = p.preDelayMs > 0 ? pre.read (std::max (1.0, p.preDelayMs * 0.001 * sr)) : pre.readInt (1);
        double dL = x, dR = x; for (int i = 0; i < 4; ++i) { dL = dfL[i].tick (dL, 0.6); dR = dfR[i].tick (dR, 0.6); }
        const double rt60 = 0.3 + 9.7 * p.decay * p.decay, damp = std::exp (-2 * PI_ * p.dampHz / sr);
        ph += 2 * PI_ * 0.37 / sr; if (ph > 6.2831853) ph -= 6.2831853;
        double sum = 0;
        for (int i = 0; i < 8; ++i)
        {
            double len = LINES[i] * 0.001 * sr * p.size; len = std::min (len, (double) dl[i].capacity() - 40);
            const double mod = p.modDepth * 6 * std::sin (ph * (1 + 0.13 * i) + i); const double v = dl[i].read (std::max (2.0, len + mod));
            const double g = std::pow (10.0, -3 * (len / sr) / rt60); lp[i] = v * (1 - damp) + lp[i] * damp; y[i] = lp[i] * g; sum += y[i];
        }
        const double mix = sum * (2.0 / 8); for (int i = 0; i < 8; ++i) dl[i].push (y[i] - mix + (i % 2 ? dR : dL) * 0.5);
        double L = 0, R = 0; for (int i = 0; i < 8; ++i) { const double v = y[i] * ((i & 2) ? -1 : 1); if (i % 2) R += v; else L += v; }
        oL = L * 0.5; oR = R * 0.5;
    }
    double oL = 0, oR = 0;
private:
    double sr; PDL dl[8]; PAP dfL[4], dfR[4]; PDL pre; double lp[8] {}, y[8] {}, ph = 0;
};

class VelvetRev
{
public:
    explicit VelvetRev (double sr) : a (sr), b (sr), k (1 - std::exp (-6.2831853 * 1200 / sr)) {}
    void process (double inL, double inR, const RevP& p)
    {
        RevP pa = p, pb = p; pb.size = p.size * 1.37; pb.modDepth = std::min (1.0, p.modDepth * 1.5 + 0.15); pa.dampHz = p.dampHz; pb.dampHz = p.dampHz * 0.8;
        a.process (inL, inR, pa); b.process (inR, inL, pb); const double L = 0.6 * (a.oL + b.oL), R = 0.6 * (a.oR + b.oR);
        const double t = std::max (-1.0, std::min (1.0, p.color)) * 0.7; loL += k * (L - loL); loR += k * (R - loR);
        oL = loL * (1 - t) + (L - loL) * (1 + t); oR = loR * (1 - t) + (R - loR) * (1 + t);
    }
    double oL = 0, oR = 0;
private:
    HallRev a, b; double k, loL = 0, loR = 0;
};

constexpr double LEX_LEVEL = 1.9;
class LexRev
{
public:
    explicit LexRev (double sr_) : sr (sr_), raw ((int) std::trunc (0.3 * sr_)), injL ((int) std::trunc (0.5 * sr_)), injR ((int) std::trunc (0.5 * sr_)),
                                   preL ((int) std::trunc (0.5 * sr_)), preR ((int) std::trunc (0.5 * sr_))
    {
        for (int i = 0; i < 8; ++i) { dl[i] = PDL ((int) std::trunc (0.32 * sr_)); ap[i] = PAP ((int) std::trunc (AP[i] * 0.001 * sr_), (int) std::trunc (0.003 * sr_) + 8); }
        for (int i = 0; i < 4; ++i) { dfL[i] = PAP ((int) std::trunc (DIFF[i] * 0.001 * sr_), 40); dfR[i] = PAP ((int) std::trunc ((DIFF[i] + 1.9) * 0.001 * sr_), 40); }
        for (int i = 0; i < 8; ++i) { rng[i] = 0x9E3779B9u * (uint32_t) (i + 1); ph[i] = i / 8.0; a[i] = rnd (i); b[i] = rnd (i); }
        for (int j = 0; j < 4; ++j) { eph[j] = 0.25 * j; erng[j] = 0x85EBCA6Bu * (uint32_t) (j + 7); ea[j] = ernd (j); eb[j] = ernd (j); }
    }
    void process (double inL, double inR, const RevP& p)
    {
        static const double MODES[5][6] = { { 1, 0.25, 0, 1, 1, 1 }, { 1, 1, 0, 1, 1, 1 }, { 0.55, 0.3, 0.9, 0.25, 0.2, 0.66 }, { 0.72, 0.4, 0.8, 1.2, 0.3, 0.52 }, { 0.42, 0.15, 0.7, 1.4, 0.2, 0.41 } };
        static const double LINES[8] = { 31.3, 37.9, 43.1, 47.9, 53.9, 61.1, 67.3, 73.9 }, EARLY[4] = { 11, 17.5, 26, 38 }, EG[4] = { 0.8, 0.65, 0.5, 0.4 };
        raw.push (0.5 * (inL + inR)); preL.push (inL); preR.push (inR);
        double xl = inL, xr = inR; if (p.preDelayMs > 0) { const double pd = std::max (1.0, p.preDelayMs * 0.001 * sr); xl = preL.read (pd); xr = preR.read (pd); }
        const double* md = MODES[std::max (0, std::min (4, p.lexMode))]; const double diffE = std::max (cl01 (p.diffusion), md[2]), sizeE = p.size * md[0], dg = 0.2 + 0.55 * diffE;
        for (int i = 0; i < 4; ++i) { xl = dfL[i].tick (xl, dg); xr = dfR[i].tick (xr, dg); }
        injL.push (xl); injR.push (xr);
        const double winMs = 3 + 190 * cl01 (p.spread) * cl01 (p.spread), sh = cl01 (p.shape * md[4]); double il = 0, ir = 0, wsum = 0;
        for (int k = 0; k < 8; ++k) { const double w = (1 - sh) * (k == 0 ? 1 : 0) + sh * (k + 1) / 36.0, dly = std::max (1.0, winMs * 0.001 * sr * k / 7); il += w * injL.read (dly); ir += w * injR.read (dly); wsum += w; }
        il /= wsum; ir /= wsum;
        const double rt60 = 0.3 + 9.7 * p.decay * p.decay, bass = std::max (0.3, std::min (3.0, p.bass)), damp = std::exp (-2 * PI_ * p.dampHz / sr), kx = 1 - std::exp (-2 * PI_ * std::min (p.xoverHz, 0.45 * sr) / sr);
        const double mv = md[1], spinHz = 0.05 + (0.7 + 0.9 * mv) * p.spin, wanderS = (0.0012 + 0.0073 * mv) * cl01 (p.wander) * sr * (0.5 + 0.5 * sizeE), apg = 0.3 + 0.3 * diffE;
        double sum = 0;
        for (int i = 0; i < 8; ++i)
        {
            adv (i, spinHz * (0.75 + 0.07 * i)); const double m = mod (i); double len = LINES[i] * 0.001 * sr * sizeE;
            len = std::min (len, dl[i].capacity() - 2 * wanderS - 8); double v = dl[i].read (std::max (2.0, len + wanderS * m)); v = ap[i].tick (v, apg, -0.25 * wanderS * m);
            const double lenS = (len + AP[i] * 0.001 * sr) / sr, gMid = std::min (0.9995, std::pow (10.0, -3 * lenS / rt60)), gLow = std::min (0.9995, std::pow (10.0, -3 * lenS / (rt60 * bass)));
            lp[i] = v * (1 - damp) + lp[i] * damp; lo[i] += kx * (lp[i] - lo[i]); y[i] = lo[i] * gLow + (lp[i] - lo[i]) * gMid; sum += y[i];
        }
        const double mixk = sum * (2.0 / 8); for (int i = 0; i < 8; ++i) dl[i].push (y[i] - mixk + (i % 2 ? ir : il) * 0.5);
        double L = 0, R = 0; for (int i = 0; i < 8; ++i) { const double v = y[i] * ((i & 2) ? -1 : 1); if (i % 2) R += v; else L += v; }
        L *= 0.5 * LEX_LEVEL * md[5]; R *= 0.5 * LEX_LEVEL * md[5];
        const double lvl = std::min (1.0, 0.9 * cl01 (p.early) * md[3]);
        for (int j = 0; j < 4; ++j)
        {
            eadv (j, spinHz * 0.6); const double d = EARLY[j] * 0.001 * sr * (0.4 + 0.6 * sizeE) + 0.0004 * sr * cl01 (p.wander) * emod (j);
            const double e = raw.read (std::max (2.0, d)) * lvl * EG[j]; if (j % 2) R += e; else L += e;
        }
        oL = L; oR = R;
    }
    double oL = 0, oR = 0;
private:
    static constexpr double AP[8] = { 5.3, 7.1, 8.9, 10.7, 6.1, 9.7, 11.3, 12.9 }, DIFF[4] = { 4.7, 6.9, 10.3, 14.3 };
    double rnd (int i) { rng[i] = lcg (rng[i]); return ((rng[i] >> 8) & 0xFFFF) / 32768.0 - 1; }
    double ernd (int j) { erng[j] = lcg (erng[j]); return ((erng[j] >> 8) & 0xFFFF) / 32768.0 - 1; }
    void adv (int i, double hz) { ph[i] += hz / sr; if (ph[i] >= 1) { ph[i] -= 1; a[i] = b[i]; b[i] = rnd (i); } }
    void eadv (int j, double hz) { eph[j] += hz / sr; if (eph[j] >= 1) { eph[j] -= 1; ea[j] = eb[j]; eb[j] = ernd (j); } }
    double mod (int i) const { double t = ph[i]; t = t * t * (3 - 2 * t); return a[i] + (b[i] - a[i]) * t; }
    double emod (int j) const { double t = eph[j]; t = t * t * (3 - 2 * t); return ea[j] + (eb[j] - ea[j]) * t; }
    double sr; PDL dl[8]; PAP ap[8], dfL[4], dfR[4]; PDL raw, injL, injR, preL, preR;
    double y[8] {}, lp[8] {}, lo[8] {}, ph[8] {}, a[8] {}, b[8] {}; uint32_t rng[8] {};
    uint32_t erng[4] {}; double eph[4] {}, ea[4] {}, eb[4] {};
};

class PShift
{
public:
    PShift (double sr, double winMs) : win (winMs * 0.001 * sr), buf ((int) std::trunc (win * 2) + 16) {}
    double tick (double x, double ratio)
    {
        buf.push (x); phase += (1 - ratio) / win; phase -= std::floor (phase); double p2 = phase + 0.5; p2 -= std::floor (p2);
        return head (phase) + head (p2);
    }
    void clearBuf() { buf.clear(); }
private:
    double head (double ph) const { double w = std::sin (PI_ * ph); w *= w; return w * buf.read (std::max (1.0, ph * win + 1)); }
    double win; PDL buf; double phase = 0;
};

struct DlyP { double timeMs = 450, feedback = 0.35, shiftSemis = 0, dampHz = 5000, mix = 0.5, shimmerAmount = 0, crossFb = 0, wide = 0, tap2 = 0, tap2Ratio = 0.5, voices = 1, slope = 0,
              wander = 0, spin = 0.5, diffusion = 0; int type = 2; bool hold = false; double duck = 0, duckThr = 0.3, smear = 0, modDepth = 0, modRate = 0.8, level = 1; };

class ShimDelay
{
public:
    explicit ShimDelay (double sr_) : sr (sr_), dl { PDL ((int) std::trunc (16.2 * sr_)), PDL ((int) std::trunc (16.2 * sr_)) }, ps { PShift (sr_, 60), PShift (sr_, 60) }
    {
        static const double DF[3] = { 0.0051, 0.0079, 0.0113 };
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 3; ++i) dif[c][i] = PAP ((int) std::trunc (DF[i] * sr_));
        for (int k = 0; k < 8; ++k) { rng[k] = 0x9E3779B9u * (uint32_t) (k + 3); ph[k] = k / 8.0; a[k] = rnd (k); b[k] = rnd (k); }
    }
    // CLEAR ON (note, beat, bar...): fade the echoes out over 4 ms, then wipe everything older than the fade
    void reset() { if (rc < 0) rc = std::max (1, (int) std::lround (0.004 * sr)); }
    void process (double inL, double inR, const DlyP& p)
    {
        if (rc >= 0)
        {
            rg = std::max (0.0, rg - 1 / (0.004 * sr));
            if (--rc <= 0) { const int K = (int) std::lround (0.004 * sr) + 2; dl[0].keepRecent (K); dl[1].keepRecent (K); lp[0] = lp[1] = sm[0] = sm[1] = 0; ps[0].clearBuf(); ps[1].clearBuf(); rc = -1; rg = 0; }
        }
        else if (rg < 1) rg = std::min (1.0, rg + 1 / (0.004 * sr));
        const double twoPi = 6.2831853; const double ratio = std::pow (2.0, p.shiftSemis / 12), damp = p.hold ? 0 : std::exp (-twoPi * p.dampHz / sr);
        const double dry[2] = { inL, inR }; double inn[2] = { inL, inR }, out[2] = { 0, 0 }, fb[2] = { 0, 0 }, d2[2] = { 0, 0 }, dv[2] = { 0, 0 }, mt[2] = { 0, 0 };
        const bool tape = p.type == 1, pong = p.type == 2, chor = p.type == 3, rev = p.type == 4;
        if (pong) { const double m = 0.5 * (inL + inR); inn[0] = m; inn[1] = 0; } if (p.hold) { inn[0] = 0; inn[1] = 0; }
        const double xf = pong ? 1 : p.crossFb, feedback = p.hold ? 1 : p.feedback; double dg = 1;
        {
            const double aa = std::max (std::fabs (inL), std::fabs (inR)); duckEnv += (aa > duckEnv ? 1 - std::exp (-1 / (0.002 * sr)) : 1 - std::exp (-1 / (0.12 * sr))) * (aa - duckEnv);
            if (p.duck > 0.0005)
            {
                const double thr = 0.01 + 0.4 * p.duckThr * p.duckThr, open = duckEnv > thr ? 1 : 0;
                duckG += (open > duckG ? 1 - std::exp (-1 / (0.01 * sr)) : 1 - std::exp (-1 / (0.25 * sr))) * (open - duckG); dg = std::pow (10.0, -18 * std::min (1.0, p.duck) * duckG / 20);
            }
            else duckG = 0;
        }
        if (tape || chor)
        {
            lfo[0] += (tape ? 0.6 * p.modRate : p.modRate) / sr; lfo[1] += 6.5 / sr; for (int i = 0; i < 2; ++i) lfo[i] -= std::floor (lfo[i]);
            for (int c = 0; c < 2; ++c)
            {
                if (tape) { const double depth = 0.3 + 0.7 * p.modDepth; mt[c] = (std::sin (twoPi * lfo[0]) * 0.0012 + std::sin (twoPi * (lfo[1] + 0.3 * c)) * 0.00025) * sr * depth; }
                else mt[c] = std::sin (twoPi * (lfo[0] + 0.25 * c)) * p.modDepth * 0.006 * sr;
            }
        }
        const double smearEff = tape ? std::max (p.smear, 0.3) : p.smear, ks = 1 - std::exp (-twoPi * (14000 * (1 - smearEff) + 1800 * smearEff) / sr);
        const double nv = std::max (1.0, std::min (8.0, p.voices)), wanderS = p.wander * 0.006 * sr, spinHz = 0.05 + 1.2 * p.spin;
        if (nv > 1 || p.wander > 0) for (int k = 0; k < 8; ++k) { ph[k] += spinHz * (0.8 + 0.06 * k) / sr; if (ph[k] >= 1) { ph[k] -= 1; a[k] = b[k]; b[k] = rnd (k); } }
        const double maxD = dl[0].capacity() - 4, base0 = std::min (maxD, std::max (2.0, p.timeMs * 0.001 * sr));
        if (rev) { revPh += 2 / base0; revPh -= std::floor (revPh); }
        for (int c = 0; c < 2; ++c)
        {
            const double base = std::min (maxD, std::max (2.0, p.timeMs * 0.001 * sr * (c ? 1 + p.wide : 1))), t = std::min (maxD, std::max (2.0, base + mt[c] + 0.25 * wanderS * mod (c))); double d;
            if (rev)
            {
                const double h1 = revPh, h2 = revPh + 0.5 - std::floor (revPh + 0.5), w1 = std::sin (PI_ * h1), w2 = std::sin (PI_ * h2);
                d = w1 * w1 * dl[c].read (std::min (maxD, std::max (2.0, base * h1 + 2))) + w2 * w2 * dl[c].read (std::min (maxD, std::max (2.0, base * h2 + 2)));
            }
            else d = dl[c].read (t);
            lp[c] = d * (1 - damp) + lp[c] * damp; if (smearEff > 0.001) { sm[c] += ks * (lp[c] - sm[c]); lp[c] = sm[c]; }
            const double shifted = ps[c].tick (lp[c], ratio); fb[c] = (lp[c] * (1 - p.shimmerAmount) + shifted * p.shimmerAmount) * feedback * rg;
            if (p.tap2 > 0) d2[c] = p.tap2 * dl[c].read (std::min (maxD, std::max (2.0, base * p.tap2Ratio)));
            if (nv > 1)
            {
                double sum = 0, wsq = 0;
                for (int k = 1; k < nv; ++k) { const double w = std::exp (p.slope * 1.5 * (k / nv - 0.5) * 2); sum += w * dl[c].read (std::min (maxD, std::max (2.0, base * k / nv + wanderS * mod ((k * 2 + c) % 8)))); wsq += w * w; }
                dv[c] = 0.7 * sum / std::sqrt (std::max (1e-6, wsq));
            }
        }
        const double ax = std::min (1.0, std::fabs (xf));
        for (int c = 0; c < 2; ++c)
        {
            double x = inn[c]; if (p.diffusion > 0) { const double g = 0.15 + 0.5 * p.diffusion; for (auto& ap : dif[c]) x = ap.tick (x, g); }
            dl[c].push (x + std::tanh (fb[c] * (1 - ax) + fb[1 - c] * xf)); out[c] = dry[c] * (1 - p.mix) + (lp[c] + d2[c] + dv[c]) * p.mix * dg * p.level * rg;
        }
        oL = out[0]; oR = out[1];
    }
    double oL = 0, oR = 0;
private:
    double rnd (int k) { rng[k] = lcg (rng[k]); return ((rng[k] >> 8) & 0xFFFF) / 32768.0 - 1; }
    double mod (int k) const { double t = ph[k]; t = t * t * (3 - 2 * t); return a[k] + (b[k] - a[k]) * t; }
    double sr; PDL dl[2]; PShift ps[2]; PAP dif[2][3];
    double rg = 1; int rc = -1;
    double lp[2] {}, sm[2] {}, lfo[2] {}, revPh = 0, duckEnv = 0, duckG = 0, ph[8] {}, a[8] {}, b[8] {}; uint32_t rng[8] {};
};

struct RevS { int type = 1; RevP p; double shimmerSemis = 12, shimmerAmount = 0, shimmer2Semis = 7, shimmer2Amount = 0, wetHpHz = 20, wetLpHz = 20000;
              bool shimmer = true; double spGain = 1, shGain = 1, lxGain = 1, lexBlend = 0, mix = 0, level = 1; };

class ReverbUnit
{
public:
    explicit ReverbUnit (double sr_) : sr (sr_), plate (sr_), hall (sr_), velvet (sr_), lex (sr_), ps { PShift (sr_, 80), PShift (sr_, 80) }, qs { PShift (sr_, 80), PShift (sr_, 80) } {}
    void process (double inL, double inR, const RevS& s)
    {
        const bool shim = s.shimmer && (s.shimmerAmount > 0 || s.shimmer2Amount > 0); const double ratio = std::pow (2.0, s.shimmerSemis / 12); double fl = inL, fr = inR;
        if (shim)
        {
            double g = 0.4 * std::min (1.0, std::max (0.0, s.shimmerAmount)) * s.shGain, g2 = 0.4 * std::min (1.0, std::max (0.0, s.shimmer2Amount)) * s.shGain;
            if (g + g2 > 0.4) { const double kk = 0.4 / (g + g2); g *= kk; g2 *= kk; }
            if (s.type == 0 && s.lexBlend < 0.5) { const double dk = std::min (1.0, std::max (0.25, (1 - s.p.decay) / 0.1)); g *= dk; g2 *= dk; }
            fl += g * ps[0].tick (last[0], ratio); fr += g * ps[1].tick (last[1], ratio);
            if (s.shimmer2Amount > 0) { const double r2 = std::pow (2.0, s.shimmer2Semis / 12); fl += g2 * qs[0].tick (last[0], r2); fr += g2 * qs[1].tick (last[1], r2); }
        }
        const double bl = std::min (1.0, std::max (0.0, s.lexBlend)); double wl = 0, wr = 0, xl = 0, xr = 0;
        if (bl < 0.999)
        {
            RevP pp = s.p;
            switch (s.type)
            {
                case 0: plate.process (fl, fr, s.p); wl = plate.oL; wr = plate.oR; break;
                case 2: velvet.process (fl, fr, s.p); wl = velvet.oL; wr = velvet.oR; break;
                case 3: pp.size = s.p.size * 0.28; pp.decay = s.p.decay * 0.6; pp.modDepth = s.p.modDepth * 0.4; hall.process (fl, fr, pp); wl = hall.oL * 0.89; wr = hall.oR * 0.89; break;
                case 4: pp.size = s.p.size * 0.55; pp.decay = s.p.decay * 0.85; pp.dampHz = s.p.dampHz * 0.9; hall.process (fl, fr, pp); wl = hall.oL * 0.94; wr = hall.oR * 0.94; break;
                case 5: pp.size = s.p.size * 1.6; pp.decay = 0.35 + 0.65 * s.p.decay; pp.dampHz = s.p.dampHz * 0.55; hall.process (fl, fr, pp); wl = hall.oL * 1.3; wr = hall.oR * 1.3; break;
                default: hall.process (fl, fr, s.p); wl = hall.oL; wr = hall.oR;
            }
        }
        wl *= s.spGain; wr *= s.spGain;
        if (bl > 0.001) { lex.process (fl, fr, s.p); xl = lex.oL * s.lxGain; xr = lex.oR * s.lxGain; }
        const double fbl = wl * (1 - bl) + xl * bl * (1 / LEX_LEVEL), fbr = wr * (1 - bl) + xr * bl * (1 / LEX_LEVEL);
        wl = wl * (1 - bl) + xl * bl; wr = wr * (1 - bl) + xr * bl; last[0] = std::tanh (fbl); last[1] = std::tanh (fbr);
        if (s.wetHpHz > 20.5 || s.wetLpHz < 19999)
        {
            const double kh = 1 - std::exp (-6.2831853 * std::min (s.wetHpHz, 0.45 * sr) / sr), kl = 1 - std::exp (-6.2831853 * std::min (s.wetLpHz, 0.45 * sr) / sr); double w[2] = { wl, wr };
            for (int c = 0; c < 2; ++c) { f[c * 2] += kl * (w[c] - f[c * 2]); w[c] = f[c * 2]; f[c * 2 + 1] += kh * (w[c] - f[c * 2 + 1]); w[c] -= f[c * 2 + 1]; }
            wl = w[0]; wr = w[1];
        }
        oL = inL * (1 - s.mix) + wl * s.mix * s.level; oR = inR * (1 - s.mix) + wr * s.mix * s.level;
    }
    double oL = 0, oR = 0;
private:
    double sr; PlateRev plate; HallRev hall; VelvetRev velvet; LexRev lex; PShift ps[2], qs[2]; double last[2] {}, f[4] {};
};

// ---------- drive trio (PurrOne colour stack) ----------
inline double pAsym (double u, double nl) { return u >= 0 ? std::tanh (u) : nl * std::tanh (u / nl); }
inline double purrShaper (double x, double drive, double xs, double fuzz)
{
    const double dn = sstep ((drive - 0.8) * 5), xn = sstep ((xs - 0.8) * 5), fn = sstep ((fuzz - 0.8) * 5); double y = x;
    if (drive > 0.001) { y = std::tanh (x * (1 + drive * 5 + dn * 30)); if (dn > 0) y += dn * (std::tanh (y * (2 + 10 * dn)) - y); }
    if (xs > 0.001)
    {
        const double nl = std::max (0.25, 1 - 0.3 * xs - 0.25 * xn), u = y * (1 + xs * 5 + xn * 30); y = pAsym (u, nl); y += (0.3 * xs + 0.25 * xn) * y * y;
        if (xn > 0) { const double y2 = pAsym (y * (2 + 10 * xn) + 0.15 * xn, nl); y += xn * (y2 - y); }
    }
    if (fuzz > 0.001)
    {
        const double fz = 1 + fuzz * 14 + fn * 70, bf = 0.5 * std::min (1.0, fuzz); y = std::tanh (y * fz + bf) - std::tanh (bf);
        if (fn > 0) { const double r = std::sqrt (y * y + 0.02) - 0.1414; y += fn * 0.7 * (r - 0.3); y = std::tanh (y * (1 + 0.8 * fn)); }
    }
    return y;
}
inline double purrMakeup (double drive, double xs, double fuzz, double ref)
{
    double a = 0, b = 0;
    for (int i = 0; i < 64; ++i) { const double x = ref * std::sin (2 * PI_ * i / 64); const double y1 = purrShaper (x, drive, xs, fuzz); a += x * x; b += y1 * y1; }
    const double m = b > 1e-9 ? std::sqrt (a / b) : 1; return std::min (4.0, std::max (0.25, m));
}
// 2x oversampler (31 tap halfband, Kaiser beta 7), 15 samples latency at the base rate
inline const std::array<double, 31>& osH()
{
    static const std::array<double, 31> h = [] {
        std::array<double, 31> t {}; const int n = 31, m = 15;
        auto i0 = [] (double x) { double s = 1, tt = 1; for (int k = 1; k < 30; ++k) { tt *= (x / (2 * k)) * (x / (2 * k)); s += tt; } return s; };
        double sum = 0;
        for (int i = 0; i < n; ++i) { const int k = i - m; const double r = 2.0 * i / (n - 1) - 1, w = i0 (7 * std::sqrt (1 - r * r)) / i0 (7); t[(size_t) i] = (k == 0 ? 0.5 : std::sin (PI_ * k / 2) / (PI_ * k)) * w; sum += t[(size_t) i]; }
        for (auto& v : t) v /= sum; return t; }();
    return h;
}
constexpr int OS_LAT = 15;
struct OS2
{
    double x[64] {}, z[64] {}; int xp = 0, zp = 0;
    void up (double v, double& o0, double& o1)
    {
        const auto& H = osH(); xp = (xp + 1) & 63; x[xp] = v; o0 = 0; o1 = 0;
        for (int t = 0; t < 31; t += 2) o0 += H[(size_t) t] * x[(xp - (t >> 1)) & 63];
        for (int t = 1; t < 31; t += 2) o1 += H[(size_t) t] * x[(xp - ((t - 1) >> 1)) & 63];
        o0 *= 2; o1 *= 2;
    }
    double down (double a, double b)
    {
        const auto& H = osH(); zp = (zp + 1) & 63; z[zp] = a; zp = (zp + 1) & 63; z[zp] = b; double s = 0;
        for (int t = 0; t < 31; ++t) s += H[(size_t) t] * z[(zp - 1 - t) & 63];
        return s;
    }
};

// ---------- EQ ----------
struct BQ { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
enum class RT { hp, lp, nt, bp, pk, ls, hs };
inline BQ rbj (RT type, double f, double q, double g, double sr)
{
    const double w = 2 * PI_ * std::min (f, 0.45 * sr) / sr, c = std::cos (w), s = std::sin (w); double b0, b1, b2, a0, a1, a2;
    if (type == RT::hp) { const double al = s / (2 * q); b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
    else if (type == RT::lp) { const double al = s / (2 * q); b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
    else if (type == RT::nt) { const double al = s / (2 * q); b0 = 1; b1 = -2 * c; b2 = 1; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
    else if (type == RT::bp) { const double al = s / (2 * q); b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
    else if (type == RT::pk) { const double A = std::pow (10.0, g / 40), al = s / (2 * q); b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; }
    else
    {
        const double A = std::pow (10.0, g / 40), al = s / 2 * std::sqrt (2.0), t = 2 * std::sqrt (A) * al;
        if (type == RT::ls) { b0 = A * ((A + 1) - (A - 1) * c + t); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - t); a0 = (A + 1) + (A - 1) * c + t; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - t; }
        else { b0 = A * ((A + 1) + (A - 1) * c + t); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - t); a0 = (A + 1) - (A - 1) * c + t; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - t; }
    }
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}
// one band: 1 or 2 sections. type 0 peak, 1 low shelf, 2 high shelf, 3 HPF, 4 LPF, 5 notch, 6 formant
inline int eqCoefs (int type, double f, double q, double g, double sr, BQ* out)
{
    q = std::max (0.2, q);
    switch (type)
    {
        case 1: out[0] = rbj (RT::ls, f, 1, g, sr); return 1;
        case 2: out[0] = rbj (RT::hs, f, 1, g, sr); return 1;
        case 3: out[0] = rbj (RT::hp, f, q, 0, sr); return 1;
        case 4: out[0] = rbj (RT::lp, f, q, 0, sr); return 1;
        case 5: out[0] = rbj (RT::nt, f, q, 0, sr); return 1;
        case 6: out[0] = rbj (RT::pk, f, q, g, sr); out[1] = rbj (RT::pk, std::min (f * 2.3, 0.45 * sr), q * 1.4, g * 0.6, sr); return 2;
        default: out[0] = rbj (RT::pk, f, q, g, sr); return 1;
    }
}
inline double eqSecDb (const BQ* secs, int n, double f, double sr)
{
    const double w = 2 * PI_ * f / sr, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w); double db = 0;
    for (int i = 0; i < n; ++i)
    {
        const BQ& k = secs[i];
        const double nr = k.b0 + k.b1 * c1 + k.b2 * c2, ni = -(k.b1 * s1 + k.b2 * s2), dr = 1 + k.a1 * c1 + k.a2 * c2, di = -(k.a1 * s1 + k.a2 * s2);
        db += 10 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di) + 1e-30);
    }
    return db;
}
inline double bqz (const BQ& k, double x, double* Z) { const double y = k.b0 * x + Z[0]; Z[0] = k.b1 * x - k.a1 * y + Z[1]; Z[1] = k.b2 * x - k.a2 * y; return y; }
inline double lnc (double x) { const double a = std::fabs (x); return a + std::log1p (std::exp (-2 * a)) - 0.6931471805599453; }
// band saturators (function and antiderivative) for ADAA: 1 warm, 2 tube, 3 transistor, 4 distortion, 5 saturation, 6 fat cat
inline double satF (int t, double x)
{
    switch (t)
    {
        case 1: return std::tanh (0.7 * x) / 0.7;
        case 2: return std::tanh (x + 0.3) - std::tanh (0.3);
        case 3: return x / (1 + std::fabs (x));
        case 4: return x > 1 ? 1 : x < -1 ? -1 : x;
        case 5: { const double a = std::fabs (x); return a >= 1 ? (x > 0 ? 1 : -1) : 1.5 * x - 0.5 * x * x * x; }
        default: { const double t2 = std::tanh (x); return t2 + 0.18 * t2 * t2; }
    }
}
inline double satA (int t, double x)
{
    switch (t)
    {
        case 1: return lnc (0.7 * x) / 0.49;
        case 2: return lnc (x + 0.3) - std::tanh (0.3) * x;
        case 3: return std::fabs (x) - std::log1p (std::fabs (x));
        case 4: { const double a = std::fabs (x); return a <= 1 ? 0.5 * x * x : a - 0.5; }
        case 5: { const double a = std::fabs (x); return a <= 1 ? 0.75 * x * x - 0.125 * x * x * x * x : a - 0.375; }
        default: return lnc (x) + 0.18 * (x - std::tanh (x));
    }
}
// Linkwitz-Riley 4th order section pair
struct LR { double b0, b1, b2, a1, a2; double z[4][2] {}; };
inline LR mkLR (double f, double sr, bool high)
{
    const double w = 2 * PI_ * f / sr, c = std::cos (w), s = std::sin (w), a = s / std::sqrt (2.0), a0 = 1 + a;
    LR r {};
    if (high) { r.b0 = (1 + c) / 2 / a0; r.b1 = -(1 + c) / a0; r.b2 = (1 + c) / 2 / a0; }
    else      { r.b0 = (1 - c) / 2 / a0; r.b1 = (1 - c) / a0;  r.b2 = (1 - c) / 2 / a0; }
    r.a1 = -2 * c / a0; r.a2 = (1 - a) / a0; return r;
}
inline double bq (LR& f, double x, int ch, int st) { double* z = f.z[ch * 2 + st]; const double y = f.b0 * x + z[0]; z[0] = f.b1 * x - f.a1 * y + z[1]; z[1] = f.b2 * x - f.a2 * y; return y; }
struct LRP { LR f1, f2; };
inline LRP mkP (double f, double sr, bool h) { return { mkLR (f, sr, h), mkLR (f, sr, h) }; }
inline double lr4 (LRP& p, double x, int c) { return bq (p.f1, bq (p.f2, x, c, 1), c, 0); }
} // namespace fxd

// FX parameter keys in the same order as FX_DEF in reference/engine.js; ints are stepped, the rest smoothed (12 ms)
#define PAW_FX_KEYS(X) \
  X(drive,0) X(trans,0) X(fuzz,0) X(drvMix,0) X(choMix,0) X(choRate,0) X(choDepth,0) X(dlyMix,0) X(dlyDiv,1) X(dlyFb,0) X(dlyTone,0) X(dlyType,1) X(dlyShift,0) \
  X(dlyShim,0) X(dlyWide,0) X(dlyDuck,0) X(dlyMod,0) X(dlySync,1) X(dlyMs,0) X(dlyRst,1) X(revMix,0) X(revType,1) X(revSize,0) X(revDecay,0) X(revDamp,0) X(revPre,0) X(revMod,0) X(revColor,0) \
  X(revShift,0) X(revShim,0) X(revShift2,0) X(revShim2,0) X(revHp,0) X(revLp,0) X(revLevel,0) X(lexMix,0) X(lexMode,1) X(lexBass,0) X(lexXover,0) X(lexShape,0) \
  X(lexSpread,0) X(lexDiff,0) X(lexSpin,0) X(lexWander,0) X(lexEarly,0) X(opMode,1) X(opPr,0) X(opGn,0) X(opMix,0) X(ottAmt,0) X(dmMix,0) X(dmAmt,0) X(dmB1,0) \
  X(dmB2,0) X(dmB3,0) X(dmB4,0) X(dmOut,0) \
  X(e1on,1) X(e1ty,1) X(e1f,0) X(e1g,0) X(e1q,0) X(e1dy,1) X(e1th,0) X(e1dg,0) X(e1sa,1) X(e1am,0) X(e2on,1) X(e2ty,1) X(e2f,0) X(e2g,0) X(e2q,0) X(e2dy,1) X(e2th,0) X(e2dg,0) X(e2sa,1) X(e2am,0) \
  X(e3on,1) X(e3ty,1) X(e3f,0) X(e3g,0) X(e3q,0) X(e3dy,1) X(e3th,0) X(e3dg,0) X(e3sa,1) X(e3am,0) X(e4on,1) X(e4ty,1) X(e4f,0) X(e4g,0) X(e4q,0) X(e4dy,1) X(e4th,0) X(e4dg,0) X(e4sa,1) X(e4am,0) \
  X(e5on,1) X(e5ty,1) X(e5f,0) X(e5g,0) X(e5q,0) X(e5dy,1) X(e5th,0) X(e5dg,0) X(e5sa,1) X(e5am,0) X(e6on,1) X(e6ty,1) X(e6f,0) X(e6g,0) X(e6q,0) X(e6dy,1) X(e6th,0) X(e6dg,0) X(e6sa,1) X(e6am,0) \
  X(e7on,1) X(e7ty,1) X(e7f,0) X(e7g,0) X(e7q,0) X(e7dy,1) X(e7th,0) X(e7dg,0) X(e7sa,1) X(e7am,0) X(e8on,1) X(e8ty,1) X(e8f,0) X(e8g,0) X(e8q,0) X(e8dy,1) X(e8th,0) X(e8dg,0) X(e8sa,1) X(e8am,0)

class Fx
{
public:
    static constexpr int EQ_N = 8;
    int latency() const { return la + fxd::OS_LAT; }

    void reset (double sampleRate)
    {
        using namespace fxd;
        sr = sampleRate; sk = Params();
        for (auto& o : os) o = OS2(); for (auto& d : drDry) std::fill (std::begin (d), std::end (d), 0.0); drP = 0; drDc[0] = drDc[1] = 0; mkKey.clear(); mk = 1;
        std::fill (std::begin (eqZ), std::end (eqZ), 0.0); std::fill (std::begin (eqD), std::end (eqD), 0.0); std::fill (std::begin (eqS), std::end (eqS), 0.0);
        std::fill (std::begin (eqXp), std::end (eqXp), 0.0); std::fill (std::begin (eqDc), std::end (eqDc), 0.0); std::fill (std::begin (eqPi), std::end (eqPi), 0.0); std::fill (std::begin (eqPo), std::end (eqPo), 0.0); std::fill (std::begin (eqMg), std::end (eqMg), 1.0);
        std::fill (std::begin (eqEnv), std::end (eqEnv), 0.0); std::fill (std::begin (eqKd), std::end (eqKd), 0.0); std::fill (std::begin (eqDyn), std::end (eqDyn), 0.0);
        opEnv = opGf = opGs = opGrS = 0; opGR = 0;
        choN = (int) std::ceil (0.05 * sr); choL.assign ((size_t) choN, 0.0f); choR.assign ((size_t) choN, 0.0f); choW = 0; choPh = 0;
        dly.reset(); rev.reset(); beat = 0; noteRst = false; dTms = 0; dHold = 0; rTail = 0; dlyP = DlyP(); revS = RevS();
        ottLo1 = mkP (130, sr, false); ottHi1 = mkP (130, sr, true); ottLo2 = mkP (2800, sr, false); ottHi2 = mkP (2800, sr, true); ottApLo = mkP (2800, sr, false); ottApHi = mkP (2800, sr, true);
        for (int b = 0; b < 3; ++b) { ottEnv[b] = 0; ottGain[b] = 0; } ottAA = 1 - std::exp (-1 / (0.002 * sr)); { const double t[3] = { 0.15, 0.09, 0.06 }; for (int b = 0; b < 3; ++b) ottAR[b] = 1 - std::exp (-1 / (t[b] * sr)); }
        static const double DM_F[3] = { 113, 1374, 8152 }, DM_ATT[4] = { 0.5, 40, 15.2, 10.7 }, DM_REL[4] = { 3.09, 120, 90, 38.86 };
        dmL1 = mkP (DM_F[0], sr, false); dmH1 = mkP (DM_F[0], sr, true); dmL2 = mkP (DM_F[1], sr, false); dmH2 = mkP (DM_F[1], sr, true); dmL3 = mkP (DM_F[2], sr, false); dmH3 = mkP (DM_F[2], sr, true);
        dmA2l = mkP (DM_F[1], sr, false); dmA2h = mkP (DM_F[1], sr, true); dmA3l = mkP (DM_F[2], sr, false); dmA3h = mkP (DM_F[2], sr, true); dmA3lb = mkP (DM_F[2], sr, false); dmA3hb = mkP (DM_F[2], sr, true);
        for (int b = 0; b < 4; ++b) { dmEnv[b] = 0; dmGr[b] = 0; dmGR[b] = 0; dmAA[b] = std::exp (-1 / (0.001 * DM_ATT[b] * sr)); dmAR[b] = std::exp (-1 / (0.001 * DM_REL[b] * sr)); }
        la = std::max (8, (int) std::lround (0.0015 * sr)); limL.assign ((size_t) la, 0.0f); limR.assign ((size_t) la, 0.0f); limG.assign ((size_t) la, 1.0f); limMin.assign ((size_t) la, 1.0f);
        limPos = 0; limSum = la; limOut = 1; relC = 1 - std::exp (-1 / (0.08 * sr)); limGR = 0;
        first = true;
    }

    // processes m samples in place; reads the FX parameters from S (smoothed here) and the tempo
    void run (double* inL, double* inR, int m, const Params& S, double bpm)
    {
        using namespace fxd;
        const double sm = 1 - std::exp (-m / (0.012 * sr));
#define X(n, isInt) sk.n = (isInt) ? S.n : sk.n + (S.n - sk.n) * sm;
        PAW_FX_KEYS (X)
#undef X
        const double drive = sk.drive, trans = sk.trans, fuzz = sk.fuzz, drvMix = sk.drvMix, choMix = sk.choMix, dlyMix = sk.dlyMix, revMix = sk.revMix, ott = sk.ottAmt, dmMix = sk.dmMix;
        // --- coefficients per block ---
        const bool drOn = drive + trans + fuzz > 0.001;
        double mkv = 1;
        if (drOn)
        {
            char key[64]; std::snprintf (key, sizeof (key), "%.3f%.3f%.3f", drive, trans, fuzz);
            if (mkKey != key) { mkKey = key; mk = purrMakeup (drive, trans, fuzz, 0.5); }
            mkv = mk;
        }
        const double eqAA = 1 - std::exp (-1 / (0.004 * sr)), eqAR = 1 - std::exp (-1 / (0.06 * sr)), eqDcK = 1 - std::exp (-6.2831853 * 15 / sr), eqPk = 1 - std::exp (-1 / (0.25 * sr)), eqGk = 1 - std::exp (-1 / (0.1 * sr));
        struct EqA { int n; int nsec; BQ secs[2]; bool det; BQ detK; double thr; int sat; BQ bps; double d, am; };
        EqA eqAct[EQ_N]; int nAct = 0;
        const double E_on[8] = { sk.e1on, sk.e2on, sk.e3on, sk.e4on, sk.e5on, sk.e6on, sk.e7on, sk.e8on }, E_ty[8] = { sk.e1ty, sk.e2ty, sk.e3ty, sk.e4ty, sk.e5ty, sk.e6ty, sk.e7ty, sk.e8ty };
        const double E_f[8] = { sk.e1f, sk.e2f, sk.e3f, sk.e4f, sk.e5f, sk.e6f, sk.e7f, sk.e8f }, E_g[8] = { sk.e1g, sk.e2g, sk.e3g, sk.e4g, sk.e5g, sk.e6g, sk.e7g, sk.e8g };
        const double E_q[8] = { sk.e1q, sk.e2q, sk.e3q, sk.e4q, sk.e5q, sk.e6q, sk.e7q, sk.e8q }, E_dy[8] = { sk.e1dy, sk.e2dy, sk.e3dy, sk.e4dy, sk.e5dy, sk.e6dy, sk.e7dy, sk.e8dy };
        const double E_th[8] = { sk.e1th, sk.e2th, sk.e3th, sk.e4th, sk.e5th, sk.e6th, sk.e7th, sk.e8th }, E_dg[8] = { sk.e1dg, sk.e2dg, sk.e3dg, sk.e4dg, sk.e5dg, sk.e6dg, sk.e7dg, sk.e8dg };
        const double E_sa[8] = { sk.e1sa, sk.e2sa, sk.e3sa, sk.e4sa, sk.e5sa, sk.e6sa, sk.e7sa, sk.e8sa }, E_am[8] = { sk.e1am, sk.e2am, sk.e3am, sk.e4am, sk.e5am, sk.e6am, sk.e7am, sk.e8am };
        for (int n = 0; n < EQ_N; ++n)
        {
            if (! (E_on[n] > 0.5)) { eqKd[n] = 0; eqDyn[n] = 0; continue; }
            const int ty = (int) E_ty[n]; const double f = std::min (std::max (E_f[n], 10.0), 0.45 * sr), q = E_q[n];
            const bool dynOk = E_dy[n] > 0.5 && (ty == 0 || ty == 1 || ty == 2 || ty == 6); const double g0 = E_g[n], geff = dynOk ? g0 + (E_dg[n] - g0) * eqKd[n] : g0;
            const int satT = (int) E_sa[n]; const bool satOn = satT > 0 && E_am[n] > 0.001 && ty != 3 && ty != 4, needF = (ty >= 3 && ty <= 5) || std::fabs (geff) > 0.02 || dynOk;
            EqA& a = eqAct[nAct++]; a.n = n; a.nsec = needF ? eqCoefs (ty, f, q, geff, sr, a.secs) : 0;
            a.det = dynOk; if (dynOk) a.detK = rbj (RT::bp, f, std::max (0.7, q), 0, sr); a.thr = E_th[n];
            a.sat = satOn ? satT : 0; if (satOn) a.bps = rbj (RT::bp, f, ty == 1 || ty == 2 ? 0.5 : std::min (8.0, std::max (0.5, q)), 0, sr); a.d = 1 + 8 * E_am[n]; a.am = E_am[n];
        }
        const bool opOn = sk.opMix > 0.001; const double opThr = -(4 + sk.opPr * 0.4), opRatio = (int) sk.opMode == 1 ? 10 : 3, opKnee = (int) sk.opMode == 1 ? 8 : 12, opGainDb = (sk.opGn - 50) / 50 * 15, opMix = sk.opMix;
        const double opAA = 1 - std::exp (-1 / (0.002 * sr)), opAR = 1 - std::exp (-1 / (0.04 * sr)), opFA = 1 - std::exp (-1 / (0.008 * sr)), opFR = 1 - std::exp (-1 / (0.09 * sr)), opSA = 1 - std::exp (-1 / (0.035 * sr)), opSR = 1 - std::exp (-1 / (1.6 * sr));
        const double choHz = 0.1 * std::pow (30.0, sk.choRate), choInc = choHz / sr, choDepth = (0.0008 + 0.0038 * sk.choDepth) * sr, choBase = 0.0115 * sr; const bool choOn = choMix > 0.001;
        static const double FX_DIVS[9] = { 0.25, 0.5, 0.75, 1, 1.5, 2, 4, 8, 16 };   // 1/16 ... 1/2, 1 bar, 2 bars, 4 bars
        static const double FX_RST[6] = { 0, 0, 1, 4, 8, 16 };                         // CLEAR ON: off, note, beat, bar, 2 bars, 4 bars
        const double beats = FX_DIVS[std::min (8, std::max (0, (int) std::round (sk.dlyDiv)))], dTarget = (int) sk.dlySync == 1 ? std::min (16000.0, std::max (1.0, sk.dlyMs)) : std::min (16.0, beats * 60 / bpm) * 1000;
        const int rstM = std::min (5, std::max (0, (int) std::lround (sk.dlyRst))); const double gl = FX_RST[rstM], bInc = bpm / 60 / sr;
        const bool dlOn = dlyMix > 0.001 || dHold > 0;
        if (dlOn && ! dly) { dly = std::make_unique<ShimDelay> (sr); dTms = dTarget; }
        dlyP.feedback = 0.9 * sk.dlyFb; dlyP.dampHz = 1500 * std::pow (8.0, sk.dlyTone); dlyP.mix = dlyMix; dlyP.type = (int) sk.dlyType; dlyP.shiftSemis = sk.dlyShift; dlyP.shimmerAmount = sk.dlyShim;
        dlyP.wide = 0.5 * sk.dlyWide; dlyP.duck = sk.dlyDuck; dlyP.modDepth = sk.dlyMod;
        const bool rvOn = revMix > 0.001 || rTail > 0;
        if (rvOn && ! rev) rev = std::make_unique<ReverbUnit> (sr);
        revS.type = (int) sk.revType; revS.mix = revMix; revS.level = sk.revLevel; revS.shimmerSemis = sk.revShift; revS.shimmerAmount = sk.revShim; revS.shimmer2Semis = sk.revShift2; revS.shimmer2Amount = sk.revShim2;
        revS.wetHpHz = sk.revHp; revS.wetLpHz = sk.revLp; revS.lexBlend = sk.lexMix;
        RevP& rp = revS.p;
        rp.decay = sk.revDecay; rp.dampHz = sk.revDamp; rp.preDelayMs = sk.revPre; rp.size = sk.revSize; rp.modDepth = sk.revMod; rp.color = sk.revColor;
        rp.bass = sk.lexBass; rp.xoverHz = sk.lexXover; rp.shape = sk.lexShape; rp.spread = sk.lexSpread; rp.diffusion = sk.lexDiff; rp.spin = sk.lexSpin; rp.wander = sk.lexWander; rp.early = sk.lexEarly; rp.lexMode = (int) sk.lexMode;
        rTail = revMix > 0.001 ? sr * 8 : std::max (0.0, rTail - m);
        const bool otOn = ott > 0.001;
        const bool dmOn = dmMix > 0.001; const double dmTh = -8 - 24 * sk.dmAmt, dmAmtB[4] = { sk.dmB1, sk.dmB2, sk.dmB3, sk.dmB4 }, dmOutG = std::pow (10.0, sk.dmOut / 20);
        static const double DM_RATIO[4] = { 4.74, 4.6, 2.83, 5.75 };
        for (int i = 0; i < m; ++i)
        {
            double l = inL[i], r = inR[i];
            // --- drive trio, 2x oversampled, dry path delayed by the oversampler latency ---
            {
                const int p = drP; const double dL = drDry[0][(p - OS_LAT) & 31], dR = drDry[1][(p - OS_LAT) & 31]; drDry[0][p & 31] = l; drDry[1][p & 31] = r; drP = p + 1;
                if (drOn)
                {
                    auto sh = [&] (int ch, double v) { double u0, u1; os[ch].up (v, u0, u1); const double a = purrShaper (u0 * 1.5, drive, trans, fuzz) * mkv / 1.5, b = purrShaper (u1 * 1.5, drive, trans, fuzz) * mkv / 1.5; return os[ch].down (a, b); };
                    double wl = sh (0, l), wr = sh (1, r); drDc[0] += 0.0005 * (wl - drDc[0]); drDc[1] += 0.0005 * (wr - drDc[1]); wl -= drDc[0]; wr -= drDc[1];
                    l = dL * (1 - drvMix) + wl * drvMix; r = dR * (1 - drvMix) + wr * drvMix;
                }
                else { double u0, u1; os[0].up (0, u0, u1); os[1].up (0, u0, u1); l = dL; r = dR; }
            }
            // --- eq ---
            for (int e = 0; e < nAct; ++e)
            {
                EqA& a = eqAct[e]; const int n = a.n;
                if (a.det) { const double pl = bqz (a.detK, l, &eqD[n * 4]), pr = bqz (a.detK, r, &eqD[n * 4 + 2]), pk = std::max (std::fabs (pl), std::fabs (pr)), ev = eqEnv[n]; eqEnv[n] = ev + (pk - ev) * (pk > ev ? eqAA : eqAR); }
                for (int t = 0; t < a.nsec; ++t) { const int o = (n * 2 + t) * 4; l = bqz (a.secs[t], l, &eqZ[o]); r = bqz (a.secs[t], r, &eqZ[o + 2]); }
                if (a.sat)
                {
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const double v = ch ? r : l, bp = bqz (a.bps, v, &eqS[n * 4 + ch * 2]), x = bp * a.d, xp = eqXp[n * 2 + ch], dx = x - xp; eqXp[n * 2 + ch] = x;
                        const double y = std::fabs (dx) > 1e-5 ? (satA (a.sat, x) - satA (a.sat, xp)) / dx : satF (a.sat, 0.5 * (x + xp)), ys = y / a.d; const int k2 = n * 2 + ch;
                        // closed-loop level match of the saturated band (250 ms power, 100 ms glide), so more drive adds harmonics, not a quieter band
                        eqPi[k2] += eqPk * (bp * bp - eqPi[k2]); eqPo[k2] += eqPk * (ys * ys - eqPo[k2]);
                        const double gt = eqPo[k2] > 1e-12 ? std::min (4.0, std::max (0.5, std::sqrt (eqPi[k2] / eqPo[k2]))) : 1.0; eqMg[k2] += eqGk * (gt - eqMg[k2]);
                        double ex = a.am * (eqMg[k2] * ys - bp);
                        eqDc[n * 2 + ch] += eqDcK * (ex - eqDc[n * 2 + ch]); ex -= eqDc[n * 2 + ch]; if (ch) r += ex; else l += ex;
                    }
                }
            }
            // --- opto leveller ---
            if (opOn)
            {
                const double pk = std::max (std::fabs (l), std::fabs (r)); opEnv += (pk - opEnv) * (pk > opEnv ? opAA : opAR);
                const double over = 20 * std::log10 (opEnv + 1e-9) - opThr; double t = 0;
                if (over > opKnee / 2) t = over * (1 - 1 / opRatio); else if (over > -opKnee / 2) { const double u = over + opKnee / 2; t = u * u / (2 * opKnee) * (1 - 1 / opRatio); }
                opGf += (t - opGf) * (t > opGf ? opFA : opFR); opGs += (t - opGs) * (t > opGs ? opSA : opSR);
                const double gr = 0.55 * opGf + 0.45 * opGs; opGrS = gr; const double gl = std::pow (10.0, (opGainDb - gr) / 20);
                l += (std::tanh (1.2 * l * gl) / 1.2 - l) * opMix; r += (std::tanh (1.2 * r * gl) / 1.2 - r) * opMix;
            }
            // --- chorus ---
            if (choOn)
            {
                choL[(size_t) choW] = (float) l; choR[(size_t) choW] = (float) r;
                choPh += choInc; if (choPh >= 1) choPh -= 1;
                auto rd = [&] (const std::vector<float>& buf, double ph) { const double d = choBase + choDepth * std::sin (6.283185307 * ph); double p = choW - d; if (p < 0) p += choN; const int i0 = (int) std::floor (p); const double f = p - i0; const int i1 = i0 + 1 >= choN ? 0 : i0 + 1; return buf[(size_t) i0] * (1 - f) + buf[(size_t) i1] * f; };
                const double wl = 0.675 * (rd (choL, choPh) + rd (choR, choPh + 0.5)), wr = 0.675 * (rd (choR, choPh + 0.25) + rd (choL, choPh + 0.75));
                choW = choW + 1 == choN ? 0 : choW + 1;
                l += (wl - l) * choMix * 0.7; r += (wr - r) * choMix * 0.7;
            }
            // --- delay ---
            if (dlOn) { if (gl > 0) { if (std::floor ((beat + bInc) / gl) != std::floor (beat / gl)) dly->reset(); } else if (rstM == 1 && noteRst) dly->reset(); }
            noteRst = false; beat += bInc;
            if (dlOn) { dTms += (dTarget - dTms) * 0.0006; dlyP.timeMs = dTms; dly->process (l, r, dlyP); l = dly->oL; r = dly->oR; dHold = dlyMix > 0.001 ? sr * 8 : std::max (0.0, dHold - 1); }
            // --- reverb ---
            if (rvOn) { rev->process (l, r, revS); l = rev->oL; r = rev->oR; }
            // --- OTT ---
            if (otOn)
            {
                double bl[3], br[3];
                auto split = [&] (double x, int c, double* o) {
                    const double lo = lr4 (ottLo1, x, c), hi = lr4 (ottHi1, x, c);
                    const double mlo = lr4 (ottLo2, hi, c), mhi = lr4 (ottHi2, hi, c);
                    const double aplo = lr4 (ottApLo, lo, c) + lr4 (ottApHi, lo, c);
                    o[0] = aplo; o[1] = mlo; o[2] = mhi; };
                split (l, 0, bl); split (r, 1, br);
                double oL = 0, oR = 0, dL = 0, dR = 0;
                for (int b = 0; b < 3; ++b)
                {
                    const double pk = std::max (std::fabs (bl[b]), std::fabs (br[b])); const double e = ottEnv[b]; ottEnv[b] += (pk - e) * (pk > e ? ottAA : ottAR[b]);
                    const double db = 20 * std::log10 (ottEnv[b] + 1e-9); double gd = 0;
                    if (db > -16) gd = -(db + 16) * 0.75; else if (db > -62) gd = std::min (18.0, (-16 - db) * 0.6) * std::min (1.0, (db + 62) / 12);
                    ottGain[b] += (gd - ottGain[b]) * 0.01;
                    const double gl = std::pow (10.0, ottGain[b] / 20) * (b == 0 ? 1.15 : b == 1 ? 1.0 : 1.2);
                    oL += bl[b] * gl; oR += br[b] * gl; dL += bl[b]; dR += br[b];
                }
                l = dL + (oL - dL) * ott; r = dR + (oR - dR) * ott;
            }
            // --- multiband compressor (4 bands, 113 / 1374 / 8152 Hz) ---
            if (dmOn)
            {
                double bl[4], br[4];
                auto split = [&] (double x, int c, double* o) {
                    const double b1 = lr4 (dmL1, x, c), r1 = lr4 (dmH1, x, c);
                    const double b2 = lr4 (dmL2, r1, c), r2 = lr4 (dmH2, r1, c);
                    const double b3 = lr4 (dmL3, r2, c), b4 = lr4 (dmH3, r2, c);
                    auto ap = [&] (LRP& a, LRP& bb, double v) { return lr4 (a, v, c) + lr4 (bb, v, c); };
                    o[0] = ap (dmA3l, dmA3h, ap (dmA2l, dmA2h, b1)); o[1] = ap (dmA3lb, dmA3hb, b2); o[2] = b3; o[3] = b4; };
                split (l, 0, bl); split (r, 1, br); double wL = 0, wR = 0, dL = 0, dR = 0;
                for (int b = 0; b < 4; ++b)
                {
                    const double pk = std::max (std::fabs (bl[b]), std::fabs (br[b])), e = dmEnv[b]; dmEnv[b] = pk > e ? dmAA[b] * e + (1 - dmAA[b]) * pk : dmAR[b] * e + (1 - dmAR[b]) * pk;
                    const double db = 20 * std::log10 (dmEnv[b] + 1e-9), over = db - dmTh, tgt = over > 0 ? over * (1 - 1 / DM_RATIO[b]) : 0;
                    dmGr[b] += (tgt - dmGr[b]) * (tgt > dmGr[b] ? 1 - dmAA[b] : 1 - dmAR[b]);
                    const double mkp = -dmTh * (1 - 1 / DM_RATIO[b]) * 0.4, g = std::pow (10.0, (mkp - dmGr[b]) * dmAmtB[b] / 20);
                    wL += bl[b] * g; wR += br[b] * g; dL += bl[b]; dR += br[b];
                }
                l = dL + (wL * dmOutG - dL) * dmMix; r = dR + (wR * dmOutG - dR) * dmMix;
            }
            inL[i] = l; inR[i] = r;
        }
        for (int e = 0; e < nAct; ++e) { const EqA& a = eqAct[e]; if (a.det) { const double db = 20 * std::log10 (eqEnv[a.n] + 1e-9); eqKd[a.n] = sstep ((db - a.thr) / 6 + 0.5); eqDyn[a.n] = eqKd[a.n]; } else { eqKd[a.n] = 0; eqDyn[a.n] = 0; } }
        opGR = opOn ? opGrS : 0; if (! opOn) { opGf = 0; opGs = 0; opEnv = 0; opGrS = 0; }
        for (int b = 0; b < 4; ++b) dmGR[b] = dmOn ? dmGr[b] * dmAmtB[b] : 0;
        // --- lookahead limiter (always on): ceiling -0.3 dBFS, 1.5 ms lookahead, 80 ms release ---
        const double C = 0.966;
        for (int i = 0; i < m; ++i)
        {
            const int p = limPos; const double l = inL[i], r = inR[i];
            const double need = std::min (1.0, C / std::max ({ std::fabs (l), std::fabs (r), 1e-9 }));
            limL[(size_t) p] = (float) l; limR[(size_t) p] = (float) r; limG[(size_t) p] = (float) need;
            double mn = 1; for (int k = 0; k < la; ++k) { const double v = limG[(size_t) k]; if (v < mn) mn = v; }
            limSum += mn - limMin[(size_t) p]; limMin[(size_t) p] = (float) mn;
            const double box = limSum / la;
            limOut = box < limOut ? box : limOut + (box - limOut) * relC;
            const int q = p + 1 == la ? 0 : p + 1;
            inL[i] = limL[(size_t) q] * limOut; inR[i] = limR[(size_t) q] * limOut;
            limPos = q;
        }
        limGR = -20 * std::log10 (limOut);
    }

    // meters for the editor
    double opGR = 0, limGR = 0, dmGR[4] {}, eqDyn[8] {};

private:
    double sr = 44100; Params sk; bool first = true;
    fxd::OS2 os[2]; double drDry[2][32] {}; int drP = 0; double drDc[2] {}; std::string mkKey; double mk = 1;
    double eqZ[EQ_N * 8] {}, eqD[EQ_N * 4] {}, eqS[EQ_N * 4] {}, eqXp[EQ_N * 2] {}, eqDc[EQ_N * 2] {}, eqPi[EQ_N * 2] {}, eqPo[EQ_N * 2] {}, eqMg[EQ_N * 2] { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }, eqEnv[EQ_N] {}, eqKd[EQ_N] {};
    double opEnv = 0, opGf = 0, opGs = 0, opGrS = 0;
    int choN = 1; std::vector<float> choL, choR; int choW = 0; double choPh = 0;
    std::unique_ptr<fxd::ShimDelay> dly; std::unique_ptr<fxd::ReverbUnit> rev; double dTms = 0, dHold = 0, rTail = 0;
public:
    double beat = 0; bool noteRst = false;   // song position in beats (the processor sets it from the host); delay CLEAR ON NOTE flag
private: fxd::DlyP dlyP; fxd::RevS revS;
    fxd::LRP ottLo1, ottHi1, ottLo2, ottHi2, ottApLo, ottApHi; double ottEnv[3] {}, ottGain[3] {}, ottAA = 0, ottAR[3] {};
    fxd::LRP dmL1, dmH1, dmL2, dmH2, dmL3, dmH3, dmA2l, dmA2h, dmA3l, dmA3h, dmA3lb, dmA3hb; double dmEnv[4] {}, dmGr[4] {}, dmAA[4] {}, dmAR[4] {};
    int la = 8; std::vector<float> limL, limR, limG, limMin; int limPos = 0; double limSum = 8, limOut = 1, relC = 0;
};
}
