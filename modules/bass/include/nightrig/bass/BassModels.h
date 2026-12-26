// Bass amplifiers, cabinets and drive pedals as data. See docs/dsp/nightrig-bass.md.
#pragma once
#include "nightrig/amp/CabModel.h"
#include "nightrig/amp/HeadModel.h"
#include "nightrig/pedals/FrontPedals.h"

namespace nightrig::bass {

constexpr int kNumHeads = 8, kNumCabs = 8, kNumDrives = 6;
constexpr double kWeightFromHz = 45.0;       // cabinets are matched in loudness from here upwards

const std::array<amp::HeadModel, kNumHeads>& headModels() noexcept;
const std::array<amp::CabSpec, kNumCabs>& cabinets() noexcept;
const std::array<pedals::DriveModel, kNumDrives>& driveModels() noexcept;

} // namespace nightrig::bass
