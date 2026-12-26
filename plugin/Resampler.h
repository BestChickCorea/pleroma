/* SPDX-License-Identifier: MPL-2.0 */
/* From the FM-1's 44,117.6 Hz to the project's rate: a windowed sinc, 32 points wide, its shape kept at 512 places and
 * a line drawn between them. Above the FM-1's rate it only fills in; below it, it also takes out what would fold back. */
#pragma once
#include <cmath>
#include <cstring>
#include <vector>

struct Resampler
{
    static constexpr int half = 16, taps = 2 * half, phases = 512;

    void prepare (double inRate, double outRate)
    {
        step = inRate / outRate;
        const double cut = std::min (1.0, outRate / inRate) * 0.97, pi = 3.14159265358979323846;
        table.assign ((size_t) (phases + 1) * taps, 0.0f);
        for (int p = 0; p <= phases; ++p)
        {
            double sum = 0;
            for (int i = 0; i < taps; ++i)
            {
                const double x = i - half + 1 - (double) p / phases, w = x / half;
                const double s = std::abs (x) < 1e-9 ? cut : std::sin (pi * x * cut) / (pi * x);
                sum += row (p)[i] = (float) (std::abs (w) >= 1.0 ? 0.0 : s * (0.42 + 0.5 * std::cos (pi * w) + 0.08 * std::cos (2 * pi * w)));
            }
            for (int i = 0; i < taps; ++i)
                row (p)[i] = (float) (row (p)[i] / sum);          // (a steady level comes out as it went in)
        }
    }
    /* one sample at `frac` past the sixteenth of these 32 */
    float read (const float* in, double frac) const
    {
        const double at = frac * phases;
        const int p = (int) at;
        const float k = (float) (at - p), *a = row (p), *b = a + taps;
        float out = 0;
        for (int i = 0; i < taps; ++i)
            out += in[i] * (a[i] + k * (b[i] - a[i]));
        return out;
    }
    double step = 1.0;

private:
    float* row (int p) { return table.data() + p * taps; }
    const float* row (int p) const { return table.data() + p * taps; }
    std::vector<float> table;
};
