// The real-world amplifiers each bass head refers to, shown as plain text at the owner's
// request (ADR 0004). Together with modules/amp/.../HeadNames.h this is the ONLY place that
// names them: edit or blank the strings here and every UI follows. No logos, artwork or
// faceplate layouts are used. scripts/ip_guard.py exempts these two files only.
#pragma once
#include "nightrig/amp/HeadNames.h"

namespace nightrig::bass {

inline constexpr std::array<amp::HeadName, 8> kBassNames { {
    { "Fender", "Bassman 5F6-A (Tweed)" },
    { "Ampeg", "B-15N Portaflex" },
    { "Ampeg", "SVT" },
    { "Marshall", "1992 Super Bass" },
    { "Acoustic", "360" },
    { "Gallien-Krueger", "800RB" },
    { "Hartke", "HA3500" },
    { "Darkglass", "Microtubes B7K" },
} };

} // namespace nightrig::bass
