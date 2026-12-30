#pragma once
#ifndef ES_APP_RETRO_ACHIEVEMENTS_INFO_RUST_H
#define ES_APP_RETRO_ACHIEVEMENTS_INFO_RUST_H

#include "RetroAchievementsModel.h"

struct EsRaOverview;

// Reads the summary of a player in Rust (rust/es-utils/src/achievements_page.rs)
RetroAchievementInfo retroAchievementsInfoFromRust(UserSummary& summary);

// Copies what Rust gives to the structure of the screen
void setRetroAchievementsInfo(void* out, const EsRaOverview* shown) noexcept;

#endif
