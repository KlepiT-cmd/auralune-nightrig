#include "nightrig/core/RcNetwork.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace nightrig {

// Gauss-Jordan with partial pivoting: a (n x n) and rhs (n x m) in one row array.
template <int W>
static bool solveInPlace(double (*m)[W], int n, int cols) noexcept {
    for (int c = 0; c < n; ++c) {
        int p = c;
        for (int r = c + 1; r < n; ++r) if (std::fabs(m[r][c]) > std::fabs(m[p][c])) p = r;
        if (std::fabs(m[p][c]) < 1e-18) return false;
        if (p != c) for (int k = 0; k < cols; ++k) std::swap(m[p][k], m[c][k]);
        const double inv = 1.0 / m[c][c];
        for (int k = c; k < cols; ++k) m[c][k] *= inv;
        for (int r = 0; r < n; ++r) {
            if (r == c) continue;
            const double f = m[r][c];
            for (int k = c; k < cols; ++k) m[r][k] -= f * m[c][k];
        }
    }
    return true;
}

void RcNetwork::resistor(int a, int b, double ohms) noexcept {
    if (numRes_ >= kMaxResistors) return;
    res_[static_cast<size_t>(numRes_++)] = { a, b, std::max(ohms, 1.0) };
    maxNode_ = std::max({ maxNode_, a, b });
}

void RcNetwork::capacitor(int a, int b, double farads) noexcept {
    if (numCaps_ >= kMaxCaps) return;
    caps_[static_cast<size_t>(numCaps_++)] = { a, b, farads };
    maxNode_ = std::max({ maxNode_, a, b });
}

bool RcNetwork::build(int outputNode, double sampleRate) noexcept {
    // Modified nodal analysis with each capacitor replaced by a voltage source.
    // Unknowns: node voltages 1..N, then source currents (input, capacitors).
    constexpr int kDim = kMaxNodes + 1 + kMaxCaps, kWidth = kDim + 1 + kMaxCaps;
    double m[kDim][kWidth] = {};
    const int nodes = maxNode_, sources = 1 + numCaps_, dim = nodes + sources;
    auto stamp = [&](int row, int col, double v) { if (row > 0 && col > 0) m[row - 1][col - 1] += v; };
    for (int i = 0; i < numRes_; ++i) {
        const auto& r = res_[static_cast<size_t>(i)];
        const double g = 1.0 / r.value;
        stamp(r.a, r.a, g); stamp(r.b, r.b, g); stamp(r.a, r.b, -g); stamp(r.b, r.a, -g);
    }
    for (int i = 0; i < sources; ++i) {
        const int a = i == 0 ? kInput : caps_[static_cast<size_t>(i - 1)].a;
        const int b = i == 0 ? kGround : caps_[static_cast<size_t>(i - 1)].b;
        const int k = nodes + i;
        if (a > 0) { m[a - 1][k] += 1.0; m[k][a - 1] += 1.0; }
        if (b > 0) { m[b - 1][k] -= 1.0; m[k][b - 1] -= 1.0; }
        m[k][dim + i] = 1.0; // unit excitation of this source
    }
    auto fail = [&] { d_ = 1.0; for (auto& c : c_) c = 0.0; return false; };
    if (!solveInPlace<kWidth>(m, dim, dim + sources)) return fail();

    // dx/dt = A x + B u; the source current unknown flows from a to b: it charges the capacitor.
    const double h = 0.5 / sampleRate;
    double w[kMaxCaps][2 * kMaxCaps + 1] = {}; // [I - hA | I + hA | hB]
    for (int i = 0; i < numCaps_; ++i) {
        const double k = h / caps_[static_cast<size_t>(i)].value;
        for (int j = 0; j < numCaps_; ++j) {
            const double a = k * m[nodes + 1 + i][dim + 1 + j];
            w[i][j] = (i == j ? 1.0 : 0.0) - a;
            w[i][numCaps_ + j] = (i == j ? 1.0 : 0.0) + a;
        }
        w[i][2 * numCaps_] = k * m[nodes + 1 + i][dim];
    }
    if (numCaps_ > 0 && !solveInPlace<2 * kMaxCaps + 1>(w, numCaps_, 2 * numCaps_ + 1)) return fail();
    for (int i = 0; i < numCaps_; ++i) {
        for (int j = 0; j < numCaps_; ++j) ad_[i][j] = w[i][numCaps_ + j];
        bd_[i] = w[i][2 * numCaps_];
        c_[i] = m[outputNode - 1][dim + 1 + i];
    }
    d_ = m[outputNode - 1][dim];
    return true;
}

} // namespace nightrig
