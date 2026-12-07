// Pawphet-800 parameter list. One X-macro drives the engine struct, the plugin parameters and the tests.
// Names and defaults are the same as the playable mockup (reference/engine.js).
#pragma once
#include <cstring>

#define PAW_PARAM_LIST(X) \
  X(pmFenv,0) X(pmOscB,0) X(pmOscA,0) X(pmDestA,1) X(pmDestF,0) X(pmDestM,0) X(pmExp,0) X(vmode,0) X(lfoRate,0.36) X(lfoAmt,0) X(lfoShape,1) \
  X(lfoFreq,1) X(lfoPW,1) X(lfoFilt,0) X(lfoMode,0) X(lfoFM,0) X(lfo2Rate,0.4) X(lfo2Shape,0) X(lfo2Mode,0) X(meA,0) X(meD,0.5) X(meS,0) X(meR,0.4) \
  X(mw,0) X(at,0) X(bend,0) X(m1s,0) X(m1d,0) X(m1a,0) X(m2s,0) X(m2d,0) X(m2a,0) X(m3s,0) X(m3d,0) X(m3a,0) X(m4s,0) X(m4d,0) X(m4a,0) X(m5s,0) \
  X(m5d,0) X(m5a,0) X(m6s,0) X(m6d,0) X(m6a,0) X(m7s,0) X(m7d,0) X(m7a,0) X(m8s,0) X(m8d,0) X(m8a,0) X(glide,0) X(drift,0.3) X(uniVoices,6) \
  X(uniDetune,0.32) X(uniSpread,0.7) X(layers,1) X(layerOct,0) X(layerSub,0) X(arp,0) X(seq,0) X(hold,0) X(arpMode,2) X(arpOct,2) X(arpGate,0.62) \
  X(arpRate,2) X(bpm,128) X(aFreq,0) X(aPW,0.5) X(pwmA,0) X(pwmB,0) X(aSaw,1) X(aTri,0) X(aPulse,0) X(sync,0) X(aOct,0) X(aFine,0) X(bFreq,0) \
  X(bPW,0.38) X(bSaw,0) X(bTri,0) X(bPulse,1) X(bKbd,1) X(bFine,0.07) X(bOct,0) X(mixA,0.62) X(mixB,0.5) X(mixN,0) X(cutoff,0.58) X(res,0.3) \
  X(envAmt,0.36) X(kbd,0.5) X(fA,0.3) X(fD,0.52) X(fS,0.35) X(fR,0.5) X(aA,0.18) X(aD,0.45) X(aS,0.75) X(aR,0.58) X(volume,0.7) X(trim,0) X(poly,32) \
  X(tune,0) X(velSens,0.55) X(os,4) X(drive,0) X(trans,0) X(fuzz,0) X(drvMix,1) X(choMix,0) X(choRate,0.35) X(choDepth,0.5) X(dlyMix,0) X(dlyDiv,1) \
  X(dlyFb,0.35) X(dlyTone,0.6) X(dlyType,2) X(dlyShift,0) X(dlyShim,0) X(dlyWide,0) X(dlyDuck,0) X(dlyMod,0) X(dlySync,0) X(dlyMs,400) X(dlyRst,0) X(revMix,0) X(revType,1) X(revSize,1) \
  X(revDecay,0.6) X(revDamp,6000) X(revPre,10) X(revMod,0.5) X(revColor,0) X(revShift,12) X(revShim,0) X(revShift2,7) X(revShim2,0) X(revHp,20) \
  X(revLp,20000) X(revLevel,1) X(lexMix,0) X(lexMode,0) X(lexBass,1) X(lexXover,500) X(lexShape,0.5) X(lexSpread,0.5) X(lexDiff,0.7) X(lexSpin,0.5) \
  X(lexWander,0.5) X(lexEarly,0.5) X(opMode,0) X(opPr,22) X(opGn,50) X(opMix,0) X(ottAmt,0) X(dmMix,0) X(dmAmt,0.5) X(dmB1,1) X(dmB2,1) X(dmB3,1) \
  X(dmB4,1) X(dmOut,0) X(e1on,0) X(e1ty,0) X(e1f,30) X(e1g,0) X(e1q,1) X(e1dy,0) X(e1th,-24) X(e1dg,-6) X(e1sa,0) X(e1am,0.3) X(e2on,0) X(e2ty,0) \
  X(e2f,120) X(e2g,0) X(e2q,1) X(e2dy,0) X(e2th,-24) X(e2dg,-6) X(e2sa,0) X(e2am,0.3) X(e3on,0) X(e3ty,0) X(e3f,300) X(e3g,0) X(e3q,1) X(e3dy,0) \
  X(e3th,-24) X(e3dg,-6) X(e3sa,0) X(e3am,0.3) X(e4on,0) X(e4ty,0) X(e4f,700) X(e4g,0) X(e4q,1) X(e4dy,0) X(e4th,-24) X(e4dg,-6) X(e4sa,0) X(e4am,0.3) \
  X(e5on,0) X(e5ty,0) X(e5f,1500) X(e5g,0) X(e5q,1) X(e5dy,0) X(e5th,-24) X(e5dg,-6) X(e5sa,0) X(e5am,0.3) X(e6on,0) X(e6ty,0) X(e6f,3500) X(e6g,0) \
  X(e6q,1) X(e6dy,0) X(e6th,-24) X(e6dg,-6) X(e6sa,0) X(e6am,0.3) X(e7on,0) X(e7ty,0) X(e7f,8000) X(e7g,0) X(e7q,1) X(e7dy,0) X(e7th,-24) X(e7dg,-6) \
  X(e7sa,0) X(e7am,0.3) X(e8on,0) X(e8ty,0) X(e8f,16000) X(e8g,0) X(e8q,1) X(e8dy,0) X(e8th,-24) X(e8dg,-6) X(e8sa,0) X(e8am,0.3)

namespace pawphet
{
struct Params
{
#define X(n, d) double n = d;
    PAW_PARAM_LIST(X)
#undef X
};

struct ParamInfo { const char* id; double Params::* ptr; double def; };
inline const ParamInfo* paramTable (int& count)
{
    static const ParamInfo t[] = {
#define X(n, d) { #n, &Params::n, d },
        PAW_PARAM_LIST(X)
#undef X
    };
    count = (int) (sizeof (t) / sizeof (t[0]));
    return t;
}
inline int paramIndex (const char* id)
{
    int n; const auto* t = paramTable (n);
    for (int i = 0; i < n; ++i) if (std::strcmp (t[i].id, id) == 0) return i;
    return -1;
}
}
