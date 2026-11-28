// Pawphet-800 parameter list. One X-macro drives the engine struct, the plugin parameters and the tests.
// Names and defaults are the same as the playable mockup (reference/engine.js).
#pragma once
#include <cstring>

#define PAW_PARAM_LIST(X) \
  X(pmFenv,0) X(pmOscB,0) X(pmDestA,1) X(pmDestF,0) X(vmode,0) \
  X(lfoRate,0.36) X(lfoAmt,0) X(lfoShape,1) X(lfoFreq,1) X(lfoPW,1) X(lfoFilt,0) X(lfoMode,0) \
  X(glide,0) X(drift,0.3) X(uniVoices,6) X(uniDetune,0.32) X(uniSpread,0.7) X(layers,1) X(layerOct,0) X(layerSub,0) \
  X(arp,0) X(seq,0) X(hold,0) X(arpMode,2) X(arpOct,2) X(arpGate,0.62) X(arpRate,2) X(bpm,128) \
  X(aFreq,0) X(aPW,0.5) X(aSaw,1) X(aTri,0) X(aPulse,0) X(sync,0) X(aOct,0) X(aFine,0) \
  X(bFreq,0) X(bPW,0.38) X(bSaw,0) X(bTri,0) X(bPulse,1) X(bKbd,1) X(bFine,0.07) X(bOct,0) \
  X(mixA,0.62) X(mixB,0.5) X(mixN,0) \
  X(cutoff,0.58) X(res,0.3) X(envAmt,0.36) X(kbd,0.5) \
  X(fA,0.3) X(fD,0.52) X(fS,0.35) X(fR,0.5) X(aA,0.18) X(aD,0.45) X(aS,0.75) X(aR,0.58) \
  X(pwmA,0) X(pwmB,0) \
  X(drive,0) X(choMix,0) X(choRate,0.35) X(choDepth,0.5) X(dlyMix,0) X(dlyDiv,1) X(dlyFb,0.35) X(dlyTone,0.6) X(revMix,0) X(revSize,0.55) X(revDamp,0.4) X(revPre,0.1) X(revLow,0.3) X(ottAmt,0) \
  X(volume,0.7) X(trim,0) X(poly,32) X(tune,0) X(velSens,0.55) X(os,4)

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
