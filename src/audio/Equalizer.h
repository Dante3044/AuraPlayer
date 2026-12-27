#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace aura
{
    // EQ gráfico de 10 bandas (biquads "peaking" RBJ) sobre audio estéreo entrelazado.
    // Los setters se llaman desde la UI (atómicos); process() desde el hilo DSP.
    class Equalizer
    {
    public:
        static constexpr int numBands = 10;
        static constexpr std::array<float, numBands> frequencies { 31.f, 62.f, 125.f, 250.f, 500.f,
                                                                   1000.f, 2000.f, 4000.f, 8000.f, 16000.f };

        void setGain (int band, float db) { gains[(size_t) band] = db; ++version; }
        float getGain (int band) const    { return gains[(size_t) band]; }
        void setBypass (bool b)           { bypassed = b; }
        bool isBypassed() const           { return bypassed; }

        void reset()
        {
            for (auto& f : filters)
                f.z1 = f.z2 = {};
        }

        void process (float* data, int frames, double sampleRate)
        {
            if (bypassed)
                return;

            const int v = version.load();
            if (v != seenVersion || sampleRate != seenRate)
                update (v, sampleRate);

            if (! anyActive)
                return;

            for (int i = 0; i < frames * 2; ++i)
                data[i] *= preamp;

            for (auto& f : filters)
            {
                if (! f.active)
                    continue;
                for (int ch = 0; ch < 2; ++ch)
                {
                    float z1 = f.z1[(size_t) ch], z2 = f.z2[(size_t) ch];
                    for (int i = ch; i < frames * 2; i += 2)
                    {
                        const float x = data[i];
                        const float y = f.b0 * x + z1;
                        z1 = f.b1 * x - f.a1 * y + z2;
                        z2 = f.b2 * x - f.a2 * y;
                        data[i] = y;
                    }
                    f.z1[(size_t) ch] = std::abs (z1) < 1.0e-15f ? 0.f : z1;
                    f.z2[(size_t) ch] = std::abs (z2) < 1.0e-15f ? 0.f : z2;
                }
            }

            for (int i = 0; i < frames * 2; ++i)
                data[i] = std::clamp (data[i], -1.f, 1.f);
        }

    private:
        struct Biquad
        {
            float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
            std::array<float, 2> z1 {}, z2 {};
            bool active = false;
        };

        void update (int v, double sampleRate)
        {
            seenVersion = v;
            seenRate = sampleRate;
            anyActive = false;
            float maxBoost = 0.f;

            for (int i = 0; i < numBands; ++i)
            {
                auto& f = filters[(size_t) i];
                const float db = gains[(size_t) i];
                f.active = std::abs (db) > 0.05f && frequencies[(size_t) i] < 0.45 * sampleRate;
                if (! f.active)
                {
                    f.z1 = f.z2 = {};
                    continue;
                }
                anyActive = true;
                maxBoost = std::max (maxBoost, db);

                const double a = std::pow (10.0, db / 40.0);
                const double w = 2.0 * 3.14159265358979323846 * frequencies[(size_t) i] / sampleRate;
                const double alpha = std::sin (w) / (2.0 * 1.41);
                const double a0 = 1.0 + alpha / a;
                f.b0 = (float) ((1.0 + alpha * a) / a0);
                f.b1 = (float) ((-2.0 * std::cos (w)) / a0);
                f.b2 = (float) ((1.0 - alpha * a) / a0);
                f.a1 = f.b1;
                f.a2 = (float) ((1.0 - alpha / a) / a0);
            }
            // Margen para no saturar al realzar bandas
            preamp = (float) std::pow (10.0, -0.5 * maxBoost / 20.0);
        }

        std::array<std::atomic<float>, numBands> gains {};
        std::atomic<bool> bypassed { false };
        std::atomic<int> version { 0 };

        std::array<Biquad, numBands> filters;
        int seenVersion = -1;
        double seenRate = 0.0;
        float preamp = 1.f;
        bool anyActive = false;
    };
}
