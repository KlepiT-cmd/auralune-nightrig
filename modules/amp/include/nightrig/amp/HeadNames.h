// The real-world amplifiers each head model refers to, shown as plain text at
// the owner's request (ADR 0004). This is the ONLY file that names them: edit
// or blank the strings here and every UI follows. No logos, artwork or
// faceplate layouts are used. scripts/ip_guard.py exempts this file only.
#pragma once
#include <array>

namespace nightrig::amp {

struct HeadName { const char* make; const char* model; };

inline constexpr std::array<HeadName, 8> kHeadNames { {
    { "Fender", "Tweed Deluxe 5E3" },
    { "Fender", "Twin Reverb '65" },
    { "Vox", "AC30 Top Boost" },
    { "Marshall", "1959 Super Lead (Plexi)" },
    { "Marshall", "JCM800 2203" },
    { "Marshall", "JVM410H" },
    { "Mesa/Boogie", "Dual Rectifier" },
    { "PRS", "Archon 100" },
} };

} // namespace nightrig::amp
