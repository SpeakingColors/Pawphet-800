// Offline render: reads "param value" lines (scenario file) then "on note vel" / "off note" / "run seconds" commands, writes float32 stereo to a file.
// Used to check the C++ engine against reference/engine.js (see tools/parity.js).
#include "pawphet/Engine.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
int main (int argc, char** argv)
{
    if (argc < 3) { std::fprintf (stderr, "usage: render scenario.txt out.f32 [samplerate]\n"); return 1; }
    const double sr = argc > 3 ? std::atof (argv[3]) : 44100.0;
    pawphet::Engine e (sr);
    std::ifstream in (argv[1]); std::string line; std::vector<float> out;
    while (std::getline (in, line))
    {
        std::istringstream ss (line); std::string a; ss >> a; if (a.empty()) continue;
        if (a == "on") { int n; double v; ss >> n >> v; e.keyOn (n, v); }
        else if (a == "off") { int n; ss >> n; e.keyOff (n); }
        else if (a == "run")
        {
            double sec; ss >> sec; const int total = (int) (sec * sr);
            std::vector<float> L (128), R (128);
            for (int i = 0; i < total; i += 128)
            {
                const int n = std::min (128, total - i); e.render (L.data(), R.data(), n);
                for (int j = 0; j < n; ++j) { out.push_back (L[j]); out.push_back (R[j]); }
            }
        }
        else { double v; ss >> v; e.set (a.c_str(), v); }
    }
    std::ofstream f (argv[2], std::ios::binary); f.write ((const char*) out.data(), out.size() * sizeof (float));
    return 0;
}
