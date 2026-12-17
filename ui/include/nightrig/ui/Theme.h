// Auralune Nightrig design tokens (framework-independent). Mirrors ui/tokens.json.
#pragma once
#include <cstdint>

namespace nightrig::ui {

struct Palette {
    uint32_t background, surface, surfaceRaised, outline;
    uint32_t text, textDim;
    uint32_t silver, violet, teal, amber;   // brand: silver -> violet -> teal gradient, amber tube glow
    uint32_t curve, spectrum, warning;
};

// Deep midnight navy, silver -> violet -> teal, warm amber accent (CLAUDE.md §1).
constexpr Palette kDark {
    0xFF0E0F2Bu, 0xFF15173Au, 0xFF1D2050u, 0xFF2E3270u,
    0xFFE6E8F2u, 0xFF9BA0C4u,
    0xFFD9DBE8u, 0xFF8B5CF6u, 0xFF4FD1C5u, 0xFFFFA43Au,
    0xFFE6E8F2u, 0x668B5CF6u, 0xFFFF6B6Bu
};

// High-contrast theme (accessibility, CLAUDE.md §4.4): >= 7:1 text contrast.
constexpr Palette kHighContrast {
    0xFF000000u, 0xFF0A0A0Au, 0xFF141414u, 0xFFFFFFFFu,
    0xFFFFFFFFu, 0xFFE0E0E0u,
    0xFFFFFFFFu, 0xFFC4A7FFu, 0xFF5FFFF0u, 0xFFFFC266u,
    0xFFFFFFFFu, 0x99C4A7FFu, 0xFFFF8080u
};

constexpr float kMinScale = 0.75f, kMaxScale = 2.0f;   // scalable UI 75–200 %
constexpr int kBaseWidth = 1040, kBaseHeight = 600;
constexpr float kCornerRadius = 6.0f;

} // namespace nightrig::ui
