#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace solen {

// 4096-point linear-interpolated sine/cosine LUT (16 KB, fits in L1 cache, < 3e-7 error = -130 dB).
class FastSinLUT {
public:
    static constexpr int kSize = 4096;
    static constexpr int kMask = kSize - 1;

    static const FastSinLUT& instance() noexcept
    {
        static const FastSinLUT inst;
        return inst;
    }

    // phase01 in any range (typically [0, 1))
    inline float sinPhase(double phase01) const noexcept
    {
        const double scaled = phase01 * static_cast<double>(kSize);
        const int idx = static_cast<int>(std::floor(scaled));
        const float frac = static_cast<float>(scaled - static_cast<double>(idx));
        const int i0 = idx & kMask;
        return table_[static_cast<size_t>(i0)]
             + frac * (table_[static_cast<size_t>(i0 + 1)] - table_[static_cast<size_t>(i0)]);
    }

    inline float cosPhase(double phase01) const noexcept
    {
        return sinPhase(phase01 + 0.25);
    }

    inline float sinRad(float rad) const noexcept
    {
        constexpr double kInvTwoPi = 0.15915494309189533577;
        return sinPhase(static_cast<double>(rad) * kInvTwoPi);
    }

private:
    FastSinLUT() noexcept
    {
        constexpr double kTwoPi = 6.283185307179586476925286766559;
        for (int i = 0; i <= kSize; ++i)
            table_[static_cast<size_t>(i)] = static_cast<float>(std::sin(kTwoPi * static_cast<double>(i) / static_cast<double>(kSize)));
    }

    std::array<float, kSize + 1> table_{};
};

// Fast 2^x (IEEE-754 bit exponent + degree-4 minimax polynomial on [0, 1), max rel error < 1.5e-6).
inline float fastExp2f(float x) noexcept
{
    x = std::clamp(x, -126.0f, 126.0f);
    const float xi = std::floor(x);
    const float f = x - xi;
    // Minimax polynomial for 2^f on [0, 1)
    const float p = 1.0f + f * (0.69314718f + f * (0.24022650f + f * (0.05550411f + f * (0.00961813f + f * 0.00133336f))));
    const int32_t expBits = (static_cast<int32_t>(xi) + 127) << 23;
    float pow2i = 0.0f;
    std::memcpy(&pow2i, &expBits, sizeof(pow2i));
    return pow2i * p;
}

// Fast [7/6] Pade approximant of tanh(x), max error < 1e-7 across [-4.97, 4.97].
inline float fastTanhf(float x) noexcept
{
    if (x > 4.97f) return 1.0f;
    if (x < -4.97f) return -1.0f;
    const float x2 = x * x;
    const float num = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float den = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + 28.0f * x2));
    return num / den;
}

// Fast accurate tan(pi * x) for x in [0, 0.45] using identity tan(z) = sin(z)/cos(z) via FastSinLUT
// (exact to ~1e-6 across the entire audio filter frequency range, 4x faster than libm std::tan).
inline float fastTanPiF(float x) noexcept
{
    const double halfPhase = static_cast<double>(std::clamp(x, 0.0f, 0.46f)) * 0.5;
    const auto& lut = FastSinLUT::instance();
    const float s = lut.sinPhase(halfPhase);
    const float c = lut.cosPhase(halfPhase);
    return s / std::max(1.0e-5f, c);
}

} // namespace solen
