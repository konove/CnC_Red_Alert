// Field lists for Red Alert's scenario and other non-heap save state.

#include <cstdint>

#include "base/random.h"
#include "engine/platform/timer.h"
#include "engine/stream/archive.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/core/special_flags.h"
#include "ra/data/options.h"
#include "ra/net/session.h"
#include "ra/screens/score.h"

namespace ra {

template <class Archive>
void ScenarioClass::Serialize(Archive& ar) {
  uint32_t seed = sync_rng_.seed();
  ar(seed, difficulty_, computer_difficulty_, elapsed_time_, waypoints_,
     mission_timer_, shroud_timer_, number_, theater_, file_name_, title_,
     intro_movie_, briefing_movie_, win_movie_, lose_movie_, action_movie_,
     briefing_text_, action_theme_, player_house_, carryover_fraction_,
     carryover_credits_, carryover_cap_, base_percent_, globals_, bookmarks_,
     bridge_count_, carryover_timer_);
  uint16_t flags = 0;
  flags |= static_cast<uint16_t>(bridge_changed_ << 0);
  flags |= static_cast<uint16_t>(global_changed_ << 1);
  flags |= static_cast<uint16_t>(carries_over_ << 2);
  flags |= static_cast<uint16_t>(inherits_objects_ << 3);
  flags |= static_cast<uint16_t>(evacuates_civilians_ << 4);
  flags |= static_cast<uint16_t>(is_last_mission_ << 5);
  flags |= static_cast<uint16_t>(inherits_timer_ << 6);
  flags |= static_cast<uint16_t>(no_spy_plane_ << 7);
  flags |= static_cast<uint16_t>(skips_score_ << 8);
  flags |= static_cast<uint16_t>(is_one_time_only_ << 9);
  flags |= static_cast<uint16_t>(skips_map_selection_ << 10);
  flags |= static_cast<uint16_t>(trucks_drop_crates_ << 11);
  flags |= static_cast<uint16_t>(fills_silos_ << 12);
  ar(flags);
  if constexpr (Archive::kIsReading) {
    sync_rng_.set_seed(seed);
    bridge_changed_ = (flags & (1U << 0)) != 0;
    global_changed_ = (flags & (1U << 1)) != 0;
    carries_over_ = (flags & (1U << 2)) != 0;
    inherits_objects_ = (flags & (1U << 3)) != 0;
    evacuates_civilians_ = (flags & (1U << 4)) != 0;
    is_last_mission_ = (flags & (1U << 5)) != 0;
    inherits_timer_ = (flags & (1U << 6)) != 0;
    no_spy_plane_ = (flags & (1U << 7)) != 0;
    skips_score_ = (flags & (1U << 8)) != 0;
    is_one_time_only_ = (flags & (1U << 9)) != 0;
    skips_map_selection_ = (flags & (1U << 10)) != 0;
    trucks_drop_crates_ = (flags & (1U << 11)) != 0;
    fills_silos_ = (flags & (1U << 12)) != 0;
    fading_to_gray_ = fading_to_color_ = false;
    fade_timer_.Set(0);
    auto_sonar_timer_.Set(0);
    local_proposes_draw_ = other_proposes_draw_ = false;
    file_name_[sizeof(file_name_) - 1] = '\0';
    title_[sizeof(title_) - 1] = '\0';
    briefing_text_[sizeof(briefing_text_) - 1] = '\0';
    if (!magic_enum::enum_contains(theater_)) {
      ar.Fail("invalid scenario theater");
    }
  }
}
template void ScenarioClass::Serialize(ArchiveWriter&);
template void ScenarioClass::Serialize(ArchiveReader&);

template <class Archive>
void ScoreClass::Serialize(Archive& ar) {
  ar(Score, NKilled, GKilled, CKilled, NBKilled, GBKilled, CBKilled,
     NHarvested, GHarvested, CHarvested, ElapsedTime, RealTime);
}
template void ScoreClass::Serialize(ArchiveWriter&);
template void ScoreClass::Serialize(ArchiveReader&);

template <class Archive>
void SpecialFlags::Serialize(Archive& ar) {
  uint8_t flags = 0;
  flags |= static_cast<uint8_t>(shadow_grows << 0);
  flags |= static_cast<uint8_t>(speed_build << 1);
  flags |= static_cast<uint8_t>(from_install << 2);
  flags |= static_cast<uint8_t>(capture_the_flag << 3);
  flags |= static_cast<uint8_t>(inert_weapons << 4);
  flags |= static_cast<uint8_t>(three_point_turns << 5);
  flags |= static_cast<uint8_t>(ore_grows << 6);
  flags |= static_cast<uint8_t>(ore_spreads << 7);
  ar(flags);
  if constexpr (Archive::kIsReading) {
    shadow_grows = (flags & (1U << 0)) != 0;
    speed_build = (flags & (1U << 1)) != 0;
    from_install = (flags & (1U << 2)) != 0;
    capture_the_flag = (flags & (1U << 3)) != 0;
    inert_weapons = (flags & (1U << 4)) != 0;
    three_point_turns = (flags & (1U << 5)) != 0;
    ore_grows = (flags & (1U << 6)) != 0;
    ore_spreads = (flags & (1U << 7)) != 0;
  }
}
template void SpecialFlags::Serialize(ArchiveWriter&);
template void SpecialFlags::Serialize(ArchiveReader&);

template <class Archive>
void OptionsClass::Serialize(Archive& ar) {
  // Key bindings, volume and display settings belong to the local player.
  ar(GameSpeed);
}
template void OptionsClass::Serialize(ArchiveWriter&);
template void OptionsClass::Serialize(ArchiveReader&);

template <class Archive>
void PlayerNode::Serialize(Archive& ar) {
  if constexpr (Archive::kIsReading) {
    *this = {};
  }
  ar(Name, Address, House, Color, ID, ProcessTime);
  if constexpr (Archive::kIsReading) {
    Name[sizeof(Name) - 1] = '\0';
  }
}
template void PlayerNode::Serialize(ArchiveWriter&);
template void PlayerNode::Serialize(ArchiveReader&);

}  // namespace ra
