// ReversoEngine - reverse-echo reverb DSP (C++ port of ReversoVerb.jsfx, same algorithms/constants).
// Header-only, no allocations in process(), 64-bit internal processing, no JUCE dependency.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rv
{
constexpr double kPi  = 3.14159265358979323846;
constexpr double kHpi = kPi * 0.5;

inline bool differs (double a, double b) { return std::abs (a - b) > 1e-12; }
inline int pow2ge (double n) { int p = 1; while (p < n) p <<= 1; return p; }

//==============================================================================
struct Params
{
    double mix = 35, outDb = 0;
    double predelayMs = 20, size = 55, decay = 3.5, damp = 6000, diffusion = 75, modDepth = 30, modRate = 0.6;
    bool   freeze = false;
    double swBlend = 0, swLenMs = 450, swCurve = 2;
    int    route = 1;            // 0 parallel, 1 reverse > reverb, 2 reverb > reverse
    double revMix = 50, revLenMs = 400;
    int    revSync = 0;          // 0 off, 1..10 note values
    double revFb = 30, revXf = 15, revSwell = 50, revOff = 0;
    double lowCut = 150, highCut = 9000, width = 100, duck = 0, duckRelMs = 250;
};

//==============================================================================
struct Allpass
{
    std::vector<double> buf; int len = 1, pos = 0;
    void setup (double n) { len = std::max (1, (int) n); buf.assign ((size_t) len, 0.0); pos = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0); }
    inline double process (double x, double k) noexcept
    {
        const double z = buf[(size_t) pos];
        const double v = x - k * z;
        buf[(size_t) pos] = v;
        if (++pos >= len) pos = 0;
        return z + k * v;
    }
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowpass (double f, double q, double sr)
    {
        const double w = 2 * kPi * f / sr, cw = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 / (1 + al);
        b0 = (1 - cw) * 0.5 * a0; b1 = (1 - cw) * a0; b2 = b0; a1 = -2 * cw * a0; a2 = (1 - al) * a0;
    }
    void highpass (double f, double q, double sr)
    {
        const double w = 2 * kPi * f / sr, cw = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 / (1 + al);
        b0 = (1 + cw) * 0.5 * a0; b1 = -(1 + cw) * a0; b2 = b0; a1 = -2 * cw * a0; a2 = (1 - al) * a0;
    }
    void reset() { z1 = z2 = 0; }
    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

//==============================================================================
// Reverse engine: two read heads. A head started at t0 plays the buffer backwards: at age k it
// reads x(t0-1-k) -> integer read delay 2k+1, bit-exact samples. A new head starts every L samples,
// the old one fades out over X samples.
//   output   : equal-power crossfade (no level dip)
//   feedback : constant-amplitude sin^2 crossfade -> loop gain <= fb < 1 (provably stable)
struct ReverseLine
{
    struct Head { int64_t k = 0, kf = INT64_MAX; double L = 1, X = 1; bool on = false; };

    std::vector<double> buf; int64_t mask = 0, kmax = 0; int64_t w = 0;
    Head h[2]; int main = 0;

    void setup (double n)
    {
        const int s = pow2ge (n);
        buf.assign ((size_t) s, 0.0); mask = s - 1; kmax = s / 2 - 4; w = 0;
        h[0] = h[1] = Head(); main = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0); h[0] = h[1] = Head(); main = 0; }

    bool due() const noexcept
    {
        const Head& m = h[main]; const Head& o = h[1 - main];
        return (! m.on || (double) m.k >= m.L) && ! o.on;
    }
    bool isFree() const noexcept { return ! h[1 - main].on; }

    void trigger (double L, double X) noexcept
    {
        Head& m = h[main];
        if (m.on) m.kf = std::min (m.kf, m.k);
        main = 1 - main;
        Head& n = h[main];
        n.k = 0; n.kf = INT64_MAX; n.L = L; n.X = X; n.on = true;
    }

    inline double process (double x, double fb, double sw) noexcept
    {
        double o = 0, of = 0;
        for (auto& hd : h)
        {
            if (! hd.on) continue;
            double g = hd.k < hd.X ? std::sin (kHpi * (double) hd.k / hd.X) : 1.0;
            if (hd.k >= hd.kf)
            {
                const double t = (double) (hd.k - hd.kf) / hd.X;
                if (t >= 1.0) { hd.on = false; continue; }
                g *= std::cos (kHpi * t);
            }
            const double t = std::min ((double) hd.k / hd.L, 1.0);
            const double s = (1.0 - sw + sw * t * t) * buf[(size_t) ((w - 1 - 2 * hd.k) & mask)];
            o  += g * s;
            of += g * g * s;
            if (++hd.k > kmax) hd.on = false;
        }
        double t = fb * of;                    // soft bound above 0.8 (only with very hot input)
        const double a = std::abs (t);
        if (a > 0.8) { const double g = (a - 0.8) * 5; t = std::copysign (0.8 + 0.2 * g / (1 + g), t); }
        buf[(size_t) w] = x + t;
        w = (w + 1) & mask;
        return o;
    }
};

//==============================================================================
class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        pdN = pow2ge (0.5 * sr + 2); pdMask = pdN - 1;
        pdL.assign ((size_t) pdN, 0.0); pdR.assign ((size_t) pdN, 0.0); pdW = 0;

        revL.setup (6.2 * sr); revR.setup (6.2 * sr); pendR = -1;

        static constexpr double apMsL[4] = { 4.771, 3.595, 12.730, 9.307 };
        static constexpr double apMsR[4] = { 4.513, 3.867, 11.970, 9.833 };
        for (int i = 0; i < 4; ++i) { apL[i].setup (apMsL[i] * 1e-3 * sr); apR[i].setup (apMsR[i] * 1e-3 * sr); }

        fdnN = pow2ge (0.25 * sr); fdnMask = fdnN - 1; fdnW = 0;
        fdn.assign ((size_t) (8 * fdnN), 0.0);
        static constexpr double baseMs[8] = { 31.3, 37.9, 43.1, 47.7, 53.9, 61.3, 67.7, 73.1 };
        for (int i = 0; i < 8; ++i) { bd[i] = baseMs[i] * 1e-3 * sr; lp[i] = 0; }
        o1s = o2s = 0; o1c = o2c = 1;

        swN = pow2ge (1.6 * sr); swMask = swN - 1; swW = 0;
        swBufL.assign ((size_t) swN, 0.0); swBufR.assign ((size_t) swN, 0.0);
        for (int i = 0; i < NT; ++i)
        {
            // identical to the JSFX: (int(|v|) % 1000) / 1000 - 0.5
            auto j = [] (double v) { return (double) ((int64_t) std::abs (v) % 1000) / 1000.0 - 0.5; };
            jitL[(size_t) i] = j (std::sin ((i + 1) * 12.9898) * 43758.5453);
            jitR[(size_t) i] = j (std::sin ((i + 1) * 78.2330) * 12543.1234);
        }
        sapL[0].setup (0.0211 * sr); sapL[1].setup (0.0277 * sr);
        sapR[0].setup (0.0229 * sr); sapR[1].setup (0.0263 * sr);

        for (auto* b : { &hpL, &hpR, &lpL, &lpR }) b->reset();
        env = 0;
        smC  = 1 - std::exp (-1 / (0.02 * sr));
        szC  = 1 - std::exp (-1 / (0.15 * sr));
        first = true; fdnWasOff = swWasOff = false;
        lastSwLen = lastSwCurve = lastLow = lastHigh = -1;
    }

    // Call once per block (cheap: only recomputes what changed).
    void setParams (const Params& p, double bpm)
    {
        P = p;
        const double outG = std::pow (10.0, p.outDb / 20);
        const double m = p.mix / 100;
        gdryT = std::min (1.0, 2 * (1 - m)) * outG;
        gwetT = std::min (1.0, 2 * m) * outG;

        pdD = (int) std::floor (p.predelayMs * 1e-3 * sr);
        szT = 0.25 * std::pow (10.0, p.size / 100);
        if (first) szS = szT;
        dampA = p.damp >= 19990 ? 0.0 : std::exp (-2 * kPi * std::min (p.damp, 0.45 * sr) / sr);
        dk1 = p.diffusion * 0.0075; dk2 = p.diffusion * 0.00625;
        mdT = p.modDepth * 0.01 * 0.0006 * sr;
        const double mw1 = 2 * kPi * p.modRate / sr, mw2 = mw1 * 0.731;
        m1c = std::cos (mw1); m1s = std::sin (mw1); m2c = std::cos (mw2); m2s = std::sin (mw2);

        bST = std::sin (kHpi * p.swBlend / 100); bFT = std::cos (kHpi * p.swBlend / 100);
        if (bFT > 1e-4 && fdnWasOff) { std::fill (fdn.begin(), fdn.end(), 0.0); for (auto& v : lp) v = 0; }
        fdnWasOff = bFT <= 1e-4;
        if (bST > 1e-4 && swWasOff) { std::fill (swBufL.begin(), swBufL.end(), 0.0); std::fill (swBufR.begin(), swBufR.end(), 0.0); }
        swWasOff = bST <= 1e-4;

        if (differs (p.swLenMs, lastSwLen) || differs (p.swCurve, lastSwCurve))
        {
            lastSwLen = p.swLenMs; lastSwCurve = p.swCurve;
            double gsum = 0;
            for (int i = 0; i < NT; ++i)
            {
                const double t = (i + 1.0) / NT;
                tapG[(size_t) i] = std::pow (t, p.swCurve); gsum += tapG[(size_t) i] * tapG[(size_t) i];
                const double len = p.swLenMs * 1e-3 * sr;
                tapL[(size_t) i] = std::max (1, (int) std::floor (len * std::min (1.0, (i + 1 + 0.8 * jitL[(size_t) i]) / NT)));
                tapR[(size_t) i] = std::max (1, (int) std::floor (len * std::min (1.0, (i + 1 + 0.8 * jitR[(size_t) i]) / NT)));
            }
            gsum = 1.4 / std::sqrt (gsum);
            for (auto& g : tapG) g *= gsum;
        }

        rvMixFT = std::cos (kHpi * p.revMix / 100); rvMixRT = std::sin (kHpi * p.revMix / 100);
        rvFb = p.revFb / 100; rvSw = p.revSwell / 100;

        if (differs (p.lowCut, lastLow))   { lastLow = p.lowCut;   hpL.highpass (p.lowCut, 0.7071, sr); hpR.highpass (p.lowCut, 0.7071, sr); }
        if (differs (p.highCut, lastHigh)) { lastHigh = p.highCut; const double hc = std::min (p.highCut, 0.45 * sr);
                                     lpL.lowpass (hc, 0.7071, sr); lpR.lowpass (hc, 0.7071, sr); }
        wid = p.width / 100;
        duckK = p.duck / 100 * 20;
        dAtt = std::exp (-1 / (0.005 * sr)); dRel = std::exp (-1 / (p.duckRelMs * 1e-3 * sr));

        // reverse length (tempo sync)
        double rlMs = p.revLenMs;
        if (p.revSync > 0)
        {
            static constexpr double beats[11] = { 0, 0.25, 1.0 / 3, 0.5, 0.75, 2.0 / 3, 1, 1.5, 2, 3, 4 };
            rlMs = 60000.0 / std::max (bpm, 20.0) * beats[std::clamp (p.revSync, 1, 10)];
        }
        rlMs = std::clamp (rlMs, 20.0, 2000.0);
        Ls = std::floor (rlMs * 1e-3 * sr);
        Xs = std::max (16.0, std::floor (Ls * p.revXf * 0.01));
        offs = (int) std::floor (Ls * p.revOff * 0.01);

        // FDN decay gains from the smoothed size
        if (p.freeze) { for (auto& g : g8) g = 1; da = 0; inj = 0; }
        else
        {
            const double k = -6.907755 / (p.decay * sr) * szS;
            for (int i = 0; i < 8; ++i) g8[i] = std::exp (k * bd[i]);
            da = dampA; inj = 0.35;
        }
        double r = 1 / std::sqrt (o1s * o1s + o1c * o1c); o1s *= r; o1c *= r;
        r = 1 / std::sqrt (o2s * o2s + o2c * o2c); o2s *= r; o2c *= r;

        if (first)
        {
            gdry = gdryT; gwet = gwetT; rmF = rvMixFT; rmR = rvMixRT; bF = bFT; bS = bST; md = mdT;
            first = false;
        }
    }

    double tailSeconds() const
    {
        if (P.freeze) return 1e6;
        return P.predelayMs * 1e-3 + P.decay * 1.5 + 6 * P.revLenMs * 1e-3 / (1.0001 - P.revFb / 100) + P.swLenMs * 1e-3;
    }

    template <typename T>
    void process (T* chL, T* chR, int n) noexcept
    {
        for (int s = 0; s < n; ++s)
        {
            const double inL = (double) chL[s], inR = (double) chR[s];

            gdry += (gdryT - gdry) * smC;  gwet += (gwetT - gwet) * smC;
            rmF  += (rvMixFT - rmF) * smC; rmR  += (rvMixRT - rmR) * smC;
            bF   += (bFT - bF) * smC;      bS   += (bST - bS) * smC;
            md   += (mdT - md) * smC;
            szS  += (szT - szS) * szC;

            // pre-delay
            pdL[(size_t) pdW] = inL; pdR[(size_t) pdW] = inR;
            const int rp = (pdW - pdD) & pdMask;
            double xL = pdL[(size_t) rp], xR = pdR[(size_t) rp];
            pdW = (pdW + 1) & pdMask;

            // reverse grain scheduling (L self-clocks, R follows with optional offset)
            if (revL.due()) { revL.trigger (Ls, Xs); pendR = offs; }
            if (pendR == 0) { if (revR.isFree()) { revR.trigger (Ls, Xs); pendR = -1; } }
            else if (pendR > 0) --pendR;

            double rL = 0, rR = 0;
            if (P.route < 2)
            {
                rL = revL.process (xL, rvFb, rvSw); rR = revR.process (xR, rvFb, rvSw);
                if (P.route == 1) { xL = rmF * xL + rmR * rL; xR = rmF * xR + rmR * rR; }
            }

            double wL = 0, wR = 0, dL = 0, dR = 0;
            if (bF > 1e-4 || bS > 1e-4)
            {
                dL = apL[3].process (apL[2].process (apL[1].process (apL[0].process (xL, dk1), dk1), dk2), dk2);
                dR = apR[3].process (apR[2].process (apR[1].process (apR[0].process (xR, dk1), dk1), dk2), dk2);
            }

            if (bF > 1e-4) fdnTick (dL, dR, wL, wR);
            if (bS > 1e-4) swellTick (dL, dR, wL, wR);

            if (P.route == 0) { wL = rmF * wL + rmR * rL; wR = rmF * wR + rmR * rR; }
            else if (P.route == 2)
            {
                rL = revL.process (wL, rvFb, rvSw); rR = revR.process (wR, rvFb, rvSw);
                wL = rmF * wL + rmR * rL; wR = rmF * wR + rmR * rR;
            }

            wL = lpL.process (hpL.process (wL)); wR = lpR.process (hpR.process (wR));
            const double mm = (wL + wR) * 0.5, ss = (wL - wR) * 0.5 * wid;
            wL = mm + ss; wR = mm - ss;
            if (duckK > 0)
            {
                const double a = std::max (std::abs (inL), std::abs (inR));
                env = a > env ? a + dAtt * (env - a) : a + dRel * (env - a);
                const double dg = 1 / (1 + duckK * env);
                wL *= dg; wR *= dg;
            }
            chL[s] = (T) (gdry * inL + gwet * wL);
            chR[s] = (T) (gdry * inR + gwet * wR);
        }
        for (auto& v : lp) if (std::abs (v) < 1e-25) v = 0;
    }

private:
    static constexpr int NT = 24;

    inline double hermite (const double* b, double d) const noexcept
    {
        const double rp = (double) fdnW - d;
        const double fi = std::floor (rp);
        const double f  = rp - fi;
        const int i = (int) fi;
        const double xm1 = b[(i - 1) & fdnMask], x0 = b[i & fdnMask], x1 = b[(i + 1) & fdnMask], x2 = b[(i + 2) & fdnMask];
        const double c1 = 0.5 * (x1 - xm1);
        const double c2 = xm1 - 2.5 * x0 + 2 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    inline void fdnTick (double dL, double dR, double& wL, double& wR) noexcept
    {
        double t = o1s * m1c + o1c * m1s; o1c = o1c * m1c - o1s * m1s; o1s = t;
        t = o2s * m2c + o2c * m2s;        o2c = o2c * m2c - o2s * m2s; o2s = t;
        const double mod[8] = { 1 + o1s, 1 + o1c, 1 - o1s, 1 - o1c, 1 + o2s, 1 + o2c, 1 - o2s, 1 - o2c };

        double y[8], v[8];
        for (int i = 0; i < 8; ++i)
        {
            y[i]  = hermite (&fdn[(size_t) (i * fdnN)], bd[i] * szS + md * mod[i]);
            lp[i] = y[i] + da * (lp[i] - y[i]);
            v[i]  = g8[i] * lp[i];
        }
        // fast Walsh-Hadamard, scaled 1/sqrt(8): lossless mixing
        const double a0 = v[0] + v[1], a1 = v[0] - v[1], a2 = v[2] + v[3], a3 = v[2] - v[3];
        const double a4 = v[4] + v[5], a5 = v[4] - v[5], a6 = v[6] + v[7], a7 = v[6] - v[7];
        const double c0 = a0 + a2, c1 = a1 + a3, c2 = a0 - a2, c3 = a1 - a3;
        const double c4 = a4 + a6, c5 = a5 + a7, c6 = a4 - a6, c7 = a5 - a7;
        constexpr double sc = 0.35355339059327373;
        const double iL = inj * dL, iR = inj * dR;
        const double wv[8] = { (c0 + c4) * sc + iL, (c1 + c5) * sc + iR, (c2 + c6) * sc - iL, (c3 + c7) * sc - iR,
                               (c0 - c4) * sc + iL, (c1 - c5) * sc + iR, (c2 - c6) * sc - iL, (c3 - c7) * sc - iR };
        for (int i = 0; i < 8; ++i) fdn[(size_t) (i * fdnN + fdnW)] = wv[i];
        fdnW = (fdnW + 1) & fdnMask;
        wL += bF * (y[0] - y[2] + y[4] - y[6]) * 0.5;
        wR += bF * (y[1] - y[3] + y[5] - y[7]) * 0.5;
    }

    inline void swellTick (double dL, double dR, double& wL, double& wR) noexcept
    {
        swBufL[(size_t) swW] = dL; swBufR[(size_t) swW] = dR;
        double sL = 0, sR = 0;
        for (int i = 0; i < NT; ++i)
        {
            sL += tapG[(size_t) i] * swBufL[(size_t) ((swW - tapL[(size_t) i]) & swMask)];
            sR += tapG[(size_t) i] * swBufR[(size_t) ((swW - tapR[(size_t) i]) & swMask)];
        }
        swW = (swW + 1) & swMask;
        wL += bS * sapL[1].process (sapL[0].process (sL, 0.5), 0.5);
        wR += bS * sapR[1].process (sapR[0].process (sR, 0.5), 0.5);
    }

    Params P;
    double sr = 48000;

    std::vector<double> pdL, pdR; int pdN = 0, pdMask = 0, pdW = 0, pdD = 0;
    ReverseLine revL, revR; int pendR = -1; double Ls = 1, Xs = 1; int offs = 0;
    Allpass apL[4], apR[4], sapL[2], sapR[2];

    std::vector<double> fdn; int fdnN = 0, fdnMask = 0, fdnW = 0;
    double bd[8] {}, lp[8] {}, g8[8] {};
    double o1s = 0, o1c = 1, o2s = 0, o2c = 1, m1c = 1, m1s = 0, m2c = 1, m2s = 0;

    std::vector<double> swBufL, swBufR; int swN = 0, swMask = 0, swW = 0;
    std::array<int, NT> tapL {}, tapR {}; std::array<double, NT> tapG {}, jitL {}, jitR {};

    Biquad hpL, hpR, lpL, lpR;

    double gdry = 1, gwet = 0, gdryT = 1, gwetT = 0, rmF = 1, rmR = 0, rvMixFT = 1, rvMixRT = 0;
    double bF = 1, bS = 0, bFT = 1, bST = 0, md = 0, mdT = 0, szS = 1, szT = 1, smC = 0, szC = 0;
    double dampA = 0, da = 0, dk1 = 0, dk2 = 0, inj = 0.35, rvFb = 0, rvSw = 0, wid = 1;
    double duckK = 0, dAtt = 0, dRel = 0, env = 0;
    double lastSwLen = -1, lastSwCurve = -1, lastLow = -1, lastHigh = -1;
    bool first = true, fdnWasOff = false, swWasOff = false;
};
} // namespace rv
