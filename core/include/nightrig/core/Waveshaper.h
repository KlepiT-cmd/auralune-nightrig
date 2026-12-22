#pragma once
#include <cmath>

namespace nightrig {

/** Asymmetric algebraic saturator y = k x / sqrt(k^2 + x^2) with separate knees
    for positive and negative input, evaluated with first-order antiderivative
    anti-aliasing. The difference quotient is written in a form that does not
    cancel, so no small-difference fallback is needed. Uses only + - * / sqrt,
    which IEEE 754 rounds identically on every platform. */
class AntialiasedClipper {
public:
    void reset() noexcept { x0_ = 0.0; s0_ = 0.0; fresh_ = true; }

    inline double process(double x, double kPos, double kNeg) noexcept {
        const double k = x >= 0.0 ? kPos : kNeg;
        const double s = std::sqrt(k * k + x * x);
        if (fresh_) { fresh_ = false; x0_ = x; s0_ = s; }
        double y;
        if ((x >= 0.0) == (x0_ >= 0.0)) {
            y = k * (x + x0_) / (s + s0_);
        } else {
            const double k0 = x0_ >= 0.0 ? kPos : kNeg;
            y = (k * x * x / (s + k) - k0 * x0_ * x0_ / (s0_ + k0)) / (x - x0_);
        }
        x0_ = x; s0_ = s;
        return y;
    }

    static double shape(double x, double kPos, double kNeg) noexcept {
        const double k = x >= 0.0 ? kPos : kNeg;
        return k * x / std::sqrt(k * k + x * x);
    }

private:
    double x0_ = 0.0, s0_ = 0.0;
    bool fresh_ = true;
};

} // namespace nightrig
