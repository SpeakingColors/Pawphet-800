// Pawphet-800 FX chain: drive, chorus, ping-pong delay, reverb, OTT, lookahead limiter.
// Mirrors PawFx in reference/engine.js (parity-tested). Everything is off by default except the limiter.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "Params.h"

namespace pawphet
{
struct FxBq { double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0; double z[4][2] = {}; };

class Fx
{
public:
    explicit Fx (double sampleRate = 44100.0) { reset (sampleRate); }
    int latency() const { return la; }

    void reset (double sampleRate)
    {
        sr = sampleRate;
        auto z = [] (int n) { return std::vector<float> ((size_t) n, 0.0f); };
        dx1[0] = dx1[1] = 0; dy = 0;
        choN = (int) std::ceil (0.05 * sr); choL = z (choN); choR = z (choN); choW = 0; choPh = 0;
        dN = (int) std::ceil (2.6 * sr); dL = z (dN); dR = z (dN); dW = 0; dT = 0.25 * 60 / 128 * sr; dLp[0] = dLp[1] = 0;
        const double k = sr / 44100.0;
        const double bases[4] = { 1087, 1283, 1559, 1823 };
        for (int i = 0; i < 4; ++i)
        {
            rBase[i] = bases[i] * k; rMax[i] = (int) std::ceil (rBase[i] * 1.5 + 40);
            rBuf[i] = z (rMax[i]); rPos[i] = 0; rLp[i] = 0;
        }
        rPreN = (int) std::ceil (0.1 * sr); rPre = z (rPreN); rPreW = 0;
        apN[0] = (int) std::lround (142 * k); apN[1] = (int) std::lround (107 * k);
        for (int i = 0; i < 2; ++i) { apB[i] = z (apN[i]); apP[i] = 0; }
        rHp[0] = rHp[1] = 0; const double ph[4] = { 0, 0.7, 1.9, 3.1 }; for (int i = 0; i < 4; ++i) rPh[i] = ph[i];
        ottInit();
        la = std::max (8, (int) std::lround (0.0015 * sr));
        limL = z (la); limR = z (la); limG.assign ((size_t) la, 1.0f); limMin.assign ((size_t) la, 1.0f); limPos = 0; limSum = la; limOut = 1;
        relC = 1 - std::exp (-1 / (0.08 * sr));
        dHold = 0; rTail = 0; dIn = dOut = 0; dG = 1; rmsC = 1 - std::exp (-1 / (0.25 * sr));
        for (double& v : sm) v = 0;
    }

    // processes m samples in place; reads the FX params from S (unsmoothed) and the tempo from bpm
    void run (double* inL, double* inR, int m, const Params& S, double bpm)
    {
        static const double divs[6] = { 0.25, 0.5, 0.75, 1, 1.5, 2 };
        const double smc = 1 - std::exp (-m / (0.012 * sr));
        const double tgt[14] = { S.drive, S.choMix, S.choRate, S.choDepth, S.dlyMix, S.dlyDiv, S.dlyFb, S.dlyTone, S.revMix, S.revSize, S.revDamp, S.revPre, S.revLow, S.ottAmt };
        for (int i = 0; i < 14; ++i) sm[i] += (tgt[i] - sm[i]) * smc;
        sm[5] = S.dlyDiv;
        const double drive = sm[0], choMix = sm[1], dlyMix = sm[4], revMix = sm[8], ott = sm[13];
        const double g = 1 + 9 * drive, dWet = std::min (1.0, drive * 4);
        const double choHz = 0.1 * std::pow (30.0, sm[2]), choInc = choHz / sr, choDepth = (0.0008 + 0.0038 * sm[3]) * sr, choBase = 0.0115 * sr;
        const double beats = divs[std::min (5, std::max (0, (int) std::lround (sm[5])))];
        const double dTarget = std::min ((double) (dN - 4), beats * 60 / bpm * sr);
        const double dFb = 0.9 * sm[6], dLpC = 1 - std::exp (-2 * M_PI_ * (1500 * std::pow (8.0, sm[7])) / sr);
        const double size = sm[9], rtLen = 0.6 + 0.9 * size, rt60 = 0.4 + 7 * std::pow (size, 1.7);
        double rg[4]; for (int i = 0; i < 4; ++i) rg[i] = std::pow (10.0, -3 * (rBase[i] * rtLen) / (rt60 * sr));
        const double rLpC = 1 - std::exp (-2 * M_PI_ * (14000 * std::pow (0.12, sm[10])) / sr);
        const int preS = (int) std::lround (sm[11] * 0.08 * sr);
        const double hpC = 1 - std::exp (-2 * M_PI_ * (20 * std::pow (30.0, sm[12])) / sr);
        const bool drOn = drive > 0.001, choOn = choMix > 0.001, dlOn = dlyMix > 0.001, rvOn = revMix > 0.001 || rTail > 0, otOn = ott > 0.001;
        rTail = revMix > 0.001 ? sr * 4 : std::max (0.0, rTail - m);
        for (int i = 0; i < m; ++i)
        {
            double l = inL[i], r = inR[i];
            if (drOn)
            {
                const double wl0 = sat (l * g, 0), wr0 = sat (r * g, 1);
                dIn += (0.5 * (l * l + r * r) - dIn) * rmsC; dOut += (0.5 * (wl0 * wl0 + wr0 * wr0) - dOut) * rmsC;
                const double tg = dOut > 1e-10 && dIn > 1e-10 ? std::min (1.5, std::max (0.2, std::sqrt (dIn / dOut))) : 1; dG += (tg - dG) * 0.0005;
                const double wl = wl0 * dG, wr = wr0 * dG; l += (wl - l) * dWet; r += (wr - r) * dWet;
            }
            if (choOn)
            {
                choL[(size_t) choW] = (float) l; choR[(size_t) choW] = (float) r;
                choPh += choInc; if (choPh >= 1) choPh -= 1;
                auto rd = [&] (const std::vector<float>& buf, double ph)
                {
                    const double d = choBase + choDepth * std::sin (6.283185307 * ph); double p = choW - d; if (p < 0) p += choN;
                    const int i0 = (int) std::floor (p); const double f = p - i0; const int i1 = i0 + 1 >= choN ? 0 : i0 + 1;
                    return buf[(size_t) i0] * (1 - f) + buf[(size_t) i1] * f;
                };
                const double wl = 0.675 * (rd (choL, choPh) + rd (choR, choPh + 0.5)), wr = 0.675 * (rd (choR, choPh + 0.25) + rd (choL, choPh + 0.75));
                choW = choW + 1 == choN ? 0 : choW + 1;
                l += (wl - l) * choMix * 0.7; r += (wr - r) * choMix * 0.7;
            }
            if (dlOn || dHold > 0)
            {
                dT += (dTarget - dT) * 0.0006;
                double p = dW - dT; if (p < 0) p += dN; const int i0 = (int) std::floor (p); const double f = p - i0; const int i1 = i0 + 1 >= dN ? 0 : i0 + 1;
                double tl = dL[(size_t) i0] * (1 - f) + dL[(size_t) i1] * f, tr = dR[(size_t) i0] * (1 - f) + dR[(size_t) i1] * f;
                dLp[0] += (tl - dLp[0]) * dLpC; dLp[1] += (tr - dLp[1]) * dLpC; tl = dLp[0]; tr = dLp[1];
                const double mono = 0.5 * (l + r);
                dL[(size_t) dW] = (float) (mono * dlyMix + tr * dFb); dR[(size_t) dW] = (float) (tl * dFb);
                dW = dW + 1 == dN ? 0 : dW + 1;
                l += tl; r += tr;
                dHold = dlOn ? sr * 6 : std::max (0.0, dHold - 1);
            }
            if (rvOn)
            {
                double x = 0.5 * (l + r);
                rPre[(size_t) rPreW] = (float) x; int pp = rPreW - preS; if (pp < 0) pp += rPreN; x = rPre[(size_t) pp]; rPreW = rPreW + 1 == rPreN ? 0 : rPreW + 1;
                for (int a = 0; a < 2; ++a)
                {
                    auto& b = apB[a]; const int n = apN[a], q = apP[a]; const double bz = b[(size_t) q], y = -0.6 * x + bz;
                    b[(size_t) q] = (float) (x + 0.6 * y); apP[a] = q + 1 == n ? 0 : q + 1; x = y;
                }
                double o[4];
                for (int k = 0; k < 4; ++k)
                {
                    const int n = rMax[k]; const double len = rBase[k] * rtLen + 14 * std::sin (rPh[k]); rPh[k] += 6.283185307 * (0.11 + 0.05 * k) / sr;
                    double q = rPos[k] - len; while (q < 0) q += n; const int i0 = (int) std::floor (q); const double f = q - i0; const int i1 = i0 + 1 >= n ? 0 : i0 + 1;
                    o[k] = rBuf[k][(size_t) i0] * (1 - f) + rBuf[k][(size_t) i1] * f;
                }
                const double h0 = 0.5 * (o[0] + o[1] + o[2] + o[3]), h1 = 0.5 * (o[0] - o[1] + o[2] - o[3]), h2 = 0.5 * (o[0] + o[1] - o[2] - o[3]), h3 = 0.5 * (o[0] - o[1] - o[2] + o[3]);
                const double mix[4] = { h0, h1, h2, h3 };
                for (int k = 0; k < 4; ++k)
                {
                    double v = mix[k] * rg[k]; rLp[k] += (v - rLp[k]) * rLpC; v = rLp[k];
                    rBuf[k][(size_t) rPos[k]] = (float) (v + x * 0.5); rPos[k] = rPos[k] + 1 == rMax[k] ? 0 : rPos[k] + 1;
                }
                double wl = 0.5 * (o[0] - o[1] + o[2] - o[3]), wr = 0.5 * (o[0] + o[1] - o[2] - o[3]);
                rHp[0] += (wl - rHp[0]) * hpC; rHp[1] += (wr - rHp[1]) * hpC; wl -= rHp[0]; wr -= rHp[1];
                l += wl * revMix * 1.6; r += wr * revMix * 1.6;
            }
            if (otOn)
            {
                double bl[3], br[3]; split (l, 0, bl); split (r, 1, br);
                double oL = 0, oR = 0, dLs = 0, dRs = 0;
                for (int b = 0; b < 3; ++b)
                {
                    const double pk = std::max (std::fabs (bl[b]), std::fabs (br[b])); const double e = ottEnv[b]; ottEnv[b] += (pk - e) * (pk > e ? ottAA : ottAR[b]);
                    const double db = 20 * std::log10 (ottEnv[b] + 1e-9); double gd = 0;
                    if (db > -16) gd = -(db + 16) * 0.75; else if (db > -62) gd = std::min (18.0, (-16 - db) * 0.6) * std::min (1.0, (db + 62) / 12);
                    ottGain[b] += (gd - ottGain[b]) * 0.01;
                    const double gl = std::pow (10.0, ottGain[b] / 20) * (b == 0 ? 1.15 : b == 1 ? 1.0 : 1.2);
                    oL += bl[b] * gl; oR += br[b] * gl; dLs += bl[b]; dRs += br[b];
                }
                l = dLs + (oL - dLs) * ott; r = dRs + (oR - dRs) * ott;
            }
            inL[i] = l; inR[i] = r;
        }
        const double C = 0.966;
        for (int i = 0; i < m; ++i)
        {
            const int p = limPos; const double l = inL[i], r = inR[i];
            const float need = (float) std::min (1.0, C / std::max ({ std::fabs (l), std::fabs (r), 1e-9 }));
            limL[(size_t) p] = (float) l; limR[(size_t) p] = (float) r; limG[(size_t) p] = need;
            float mn = 1; for (int k = 0; k < la; ++k) { const float v = limG[(size_t) k]; if (v < mn) mn = v; }
            limSum += mn - limMin[(size_t) p]; limMin[(size_t) p] = mn;
            const double box = limSum / la;
            limOut = box < limOut ? box : limOut + (box - limOut) * relC;
            const int q = p + 1 == la ? 0 : p + 1;
            inL[i] = limL[(size_t) q] * limOut; inR[i] = limR[(size_t) q] * limOut;
            limPos = q;
        }
    }

private:
    static constexpr double M_PI_ = 3.14159265358979323846;
    static FxBq lr (double f, double sr, bool high)
    {
        const double w = 2 * M_PI_ * f / sr, c = std::cos (w), s = std::sin (w), a = s / std::sqrt (2.0);
        const double a0 = 1 + a;
        const double b0 = high ? (1 + c) / 2 : (1 - c) / 2, b1 = high ? -(1 + c) : 1 - c, b2 = b0;
        FxBq q; q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = -2 * c / a0; q.a2 = (1 - a) / a0; return q;
    }
    static double lc (double v) { const double a = std::fabs (v); return a + std::log (1 + std::exp (-2 * a)) - 0.6931471805599453; }
    double sat (double u, int c)
    {
        const double d = u - dx1[c];
        const double y = std::fabs (d) < 1e-4 ? std::tanh (0.5 * (u + dx1[c])) : (lc (u) - lc (dx1[c])) / d;
        dx1[c] = u; return y;
    }
    static double bq (FxBq& f, double x, int ch, int st)
    {
        double* z = f.z[ch * 2 + st]; const double y = f.b0 * x + z[0]; z[0] = f.b1 * x - f.a1 * y + z[1]; z[1] = f.b2 * x - f.a2 * y; return y;
    }
    struct Pair { FxBq f1, f2; };
    void ottInit()
    {
        auto mk = [this] (double f, bool h) { Pair p; p.f1 = lr (f, sr, h); p.f2 = lr (f, sr, h); return p; };
        lo1 = mk (130, false); hi1 = mk (130, true); lo2 = mk (2800, false); hi2 = mk (2800, true); apLo = mk (2800, false); apHi = mk (2800, true);
        for (int i = 0; i < 3; ++i) { ottEnv[i] = 0; ottGain[i] = 0; }
        ottAA = 1 - std::exp (-1 / (0.002 * sr));
        const double t[3] = { 0.15, 0.09, 0.06 }; for (int i = 0; i < 3; ++i) ottAR[i] = 1 - std::exp (-1 / (t[i] * sr));
    }
    void split (double x, int c, double* out)
    {
        const double lo = bq (lo1.f1, bq (lo1.f2, x, c, 1), c, 0), hi = bq (hi1.f1, bq (hi1.f2, x, c, 1), c, 0);
        const double mlo = bq (lo2.f1, bq (lo2.f2, hi, c, 1), c, 0), mhi = bq (hi2.f1, bq (hi2.f2, hi, c, 1), c, 0);
        const double aplo = bq (apLo.f1, bq (apLo.f2, lo, c, 1), c, 0) + bq (apHi.f1, bq (apHi.f2, lo, c, 1), c, 0);
        out[0] = aplo; out[1] = mlo; out[2] = mhi;
    }

    double sr = 44100;
    double dx1[2] = { 0, 0 }, dy = 0;
    int choN = 0, choW = 0; std::vector<float> choL, choR; double choPh = 0;
    int dN = 0, dW = 0; std::vector<float> dL, dR; double dT = 0, dLp[2] = { 0, 0 };
    double rBase[4] = {}; int rMax[4] = {}; std::vector<float> rBuf[4]; int rPos[4] = {}; double rLp[4] = {};
    int rPreN = 0, rPreW = 0; std::vector<float> rPre;
    int apN[2] = {}; std::vector<float> apB[2]; int apP[2] = {};
    double rHp[2] = {}, rPh[4] = {};
    Pair lo1, hi1, lo2, hi2, apLo, apHi; double ottEnv[3] = {}, ottGain[3] = {}, ottAA = 0, ottAR[3] = {};
    int la = 8; std::vector<float> limL, limR, limG, limMin; int limPos = 0; double limSum = 0, limOut = 1, relC = 0;
    double dHold = 0, rTail = 0, dIn = 0, dOut = 0, dG = 1, rmsC = 0;
    double sm[14] = {};
};
}
