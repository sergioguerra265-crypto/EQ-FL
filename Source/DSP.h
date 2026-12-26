#pragma once
#include <cmath>
#include <complex>
#include <algorithm>
enum Type { LowCut, HighCut, LowShelf, HighShelf, BandPass, Bell };
constexpr int NB = 8;
constexpr double PI = 3.14159265358979323846;
// Filtro SVF (A. Simper): estable al modular. Coeficientes suavizados = sin clics.
struct Coef {
    double g = 0.1, k = 1, m0 = 1, m1 = 0, m2 = 0;
    static Coef make(int t, double f, double db, double q, bool on, double sr) {
        const double A = std::pow(10.0, db / 40.0);
        Coef c; c.g = std::tan(PI * std::min(f, sr * 0.49) / sr); c.k = 1.0 / q;
        if (!on) return c;
        switch (t) {
            case LowCut:    c.m1 = -c.k; c.m2 = -1; break;
            case HighCut:   c.m0 = 0; c.m2 = 1; break;
            case LowShelf:  c.g /= std::sqrt(A); c.m1 = c.k * (A - 1); c.m2 = A * A - 1; break;
            case HighShelf: c.g *= std::sqrt(A); c.m0 = A * A; c.m1 = c.k * (1 - A) * A; c.m2 = 1 - A * A; break;
            case BandPass:  c.m0 = 0; c.m1 = c.k; break;
            default:        c.k = 1.0 / (q * A); c.m1 = c.k * (A * A - 1); break;
        }
        return c;
    }
    double magnitude(double f, double sr) const {
        const std::complex<double> s(0, std::tan(PI * std::min(f, sr * 0.49) / sr) / g);
        return std::abs(m0 + (m1 * s + m2) / (s * s + k * s + 1.0));
    }
};
struct Band {
    Coef cur, tgt; double z1[2]{}, z2[2]{};
    void reset() { cur = tgt; for (int c = 0; c < 2; ++c) z1[c] = z2[c] = 0; }
    void tick(double* x, int chans, double a) {
        cur.g += a * (tgt.g - cur.g); cur.k += a * (tgt.k - cur.k);
        cur.m0 += a * (tgt.m0 - cur.m0); cur.m1 += a * (tgt.m1 - cur.m1); cur.m2 += a * (tgt.m2 - cur.m2);
        const double a1 = 1 / (1 + cur.g * (cur.g + cur.k)), a2 = cur.g * a1, a3 = cur.g * a2;
        for (int c = 0; c < chans; ++c) {
            const double v3 = x[c] - z2[c], v1 = a1 * z1[c] + a2 * v3, v2 = z2[c] + a2 * z1[c] + a3 * v3;
            z1[c] = 2 * v1 - z1[c]; z2[c] = 2 * v2 - z2[c];
            x[c] = cur.m0 * x[c] + cur.m1 * v1 + cur.m2 * v2;
        }
    }
};
