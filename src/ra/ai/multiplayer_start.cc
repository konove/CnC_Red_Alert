#include "ra/ai/multiplayer_start.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

#include "absl/log/check.h"
#include "base/array.h"
#include "base/enum_array.h"
#include "base/numeric.h"
#include "base/pooled.h"
#include "base/strings/safe_string.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "ra/ai/carryover.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_action.h"
#include "ra/ai/trigger_event.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/random_pick.h"
#include "ra/core/special_flags.h"
#include "ra/data/rules.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/cell.h"
#include "ra/objects/house.h"
#include "ra/objects/infantry.h"
#include "ra/objects/object.h"
#include "ra/objects/techno.h"
#include "ra/objects/unit.h"

namespace ra {

// Returns `cell` moved by up to `max_distance` cells at random along each axis,
// kept on the map. Draws from the synchronized random number generator.
static Cell ScatterWithinMap(Cell cell, int max_distance);

// Returns `cell` moved `distance` cells towards `facing`, kept on the map.
static Cell MoveWithinMap(Cell cell, game::Facing facing, int distance);

// Places `object` on `cell` or the nearest free cell around it. Returns whether
// it was placed.
static bool PlaceObjectNear(ObjectClass* object, Cell cell);

// The tech level each multiplayer build level (the lobby's 1..10) gives a
// house; the two are not the same scale.
static constexpr std::array<int, 11> kBuildLevelTech = {
    2, 2,  // Tech level 0 and 1 are the same (tech 0 is never used).
    4, 5, 7, 8, 9, 10, 11, 12, 13};

// The multiplayer house of house slot `slot`; slot 0 is HOUSE_MULTI1.
static HousesType MultiplayerHouse(const int slot) {
  return static_cast<HousesType>(static_cast<int>(HOUSE_MULTI1) + slot);
}

// The house a player gets is their position in colour order: the lowest
// colour plays HOUSE_MULTI1. A player's ID becomes that house, which is also
// the connection ID the network code uses for them.
void AssignHouses() {
  std::array<bool, kMaxPlayers> is_assigned{};
  base::EnumArray<PlayerColorType, bool, 8> color_used{};

  // The human players, in order of their colours, which are unique.
  for (int i = 0; i < TheSession().Players.Count(); i++) {
    // Find the unassigned player with the lowest colour.
    int player_index = 0;
    PlayerColorType lowest_color = PCOLOR_NONE;
    for (int j = 0; j < TheSession().Players.Count(); j++) {
      if (is_assigned.at(base::ToSize(j))) {
        continue;
      }
      if (lowest_color == PCOLOR_NONE ||
          TheSession().Players.at(j)->Color < lowest_color) {
        lowest_color = TheSession().Players.at(j)->Color;
        player_index = j;
      }
    }

    is_assigned.at(base::ToSize(player_index)) = true;
    auto& player = *TheSession().Players.at(player_index);
    color_used.at(player.Color) = true;

    // Give them the next multiplayer house.
    const HousesType house_id = MultiplayerHouse(i);
    HouseClass* house = HouseClass::As_Pointer(house_id);
    base::SafeCopy(house->IniName, player.Name);
    // A second copy that stays put for the whole game -- see InitialName.
    base::SafeCopy(house->InitialName, player.Name);
    house->IsHuman = true;
    house->Init_Data(player.Color, player.House, TheSession().Options.Credits);
    if (player_index == 0) {
      ThePlayer() = house;
    }
    house->Control.TechLevel =
        kBuildLevelTech.at(base::ToSize(TheWorld().build_level()));

    house->Assign_Handicap(TheScenario().Difficulty);

    player.ID = house_id;
  }

  // The computer players take the houses after the humans'.
  for (int i = static_cast<int>(TheSession().Players.Count());
       i < TheSession().Players.Count() + TheSession().Options.AIPlayers; i++) {
    HouseClass* house = HouseClass::As_Pointer(MultiplayerHouse(i));
    const HousesType country = PercentChance(50) ? HOUSE_GREECE : HOUSE_USSR;

    // Pick a random colour no one has. There are eight colours and at most
    // eight players, so one is always free.
    PlayerColorType color = PCOLOR_NONE;
    do {
      color = static_cast<PlayerColorType>(RandomPick(0, 7));
    } while (color_used.at(color));
    color_used.at(color) = true;

    house->IsHuman = false;
    house->IsStarted = true;

    base::SafeCopy(house->IniName, TextString(TXT_COMPUTER));

    if (TheSession().Type != GAME_NORMAL) {
      house->IQ = TheRules().MaxIQ;
    }

    house->Init_Data(color, country, TheSession().Options.Credits);
    house->Control.TechLevel =
        kBuildLevelTech.at(base::ToSize(TheWorld().build_level()));

    // With more than one human, the rules can make the computer a level
    // easier.
    DifficultyLevel difficulty = TheScenario().CDifficulty;

    if (TheSession().Players.Count() > 1 && TheRules().IsCompEasyBonus &&
        difficulty > DifficultyLevel::kEasy) {
      difficulty =
          static_cast<DifficultyLevel>(static_cast<int>(difficulty) - 1);
    }
    house->Assign_Handicap(difficulty);
  }

  // Nobody plays the houses left over.
  for (int i = static_cast<int>(TheSession().Players.Count()) +
               TheSession().Options.AIPlayers;
       i < TheRules().MaxPlayers; i++) {
    HouseClass* house = HouseClass::As_Pointer(MultiplayerHouse(i));
    if (house != nullptr) {
      house->IsDefeated = true;
    }
  }
}

// AssignHouses() has marked the houses in play, the humans' and then the
// computers', so the first AIPlayers houses not human are the computer
// players and the rest go. Clobber_All() deletes the house itself too.
void RemoveUnusedComputerHouses() {
  int computer_count = 0;

  for (int i = 0; i < kMaxPlayers; i++) {
    HouseClass* house = HouseClass::As_Pointer(MultiplayerHouse(i));
    if (!house->IsHuman) {
      computer_count++;
      if (computer_count > TheSession().Options.AIPlayers) {
        house->Clobber_All();
      }
    }
  }
}

void CreateStartingUnits(bool is_official_map) {
  // The units each side gets: a row is open from its tech level on, and each
  // count of the row gives one of each type listed (UNIT_NONE gives nothing).
  static constexpr struct {
    int min_level;
    UnitType ally_types[2];
    UnitType soviet_types[2];
  } kUnitsByTechLevel[] = {
      {4, {UNIT_MTANK2, UNIT_LTANK}, {UNIT_MTANK, UNIT_NONE}},
      {5, {UNIT_APC, UNIT_NONE}, {UNIT_V2_LAUNCHER, UNIT_NONE}},
      {8, {UNIT_ARTY, UNIT_JEEP}, {UNIT_MTANK, UNIT_NONE}},
      {10, {UNIT_MTANK2, UNIT_MTANK2}, {UNIT_HTANK, UNIT_NONE}}};
  // # of each type of unit to create
  std::array<int, std::size(kUnitsByTechLevel)> unit_counts{};

  // The infantry, likewise; each count of a row gives that many soldiers.
  static constexpr struct {
    int min_level;
    int ally_count;
    InfantryType ally_type;
    int soviet_count;
    InfantryType soviet_type;
  } kInfantryByTechLevel[] = {
      {0, 1, INFANTRY_E1, 1, INFANTRY_E1},
      {2, 1, INFANTRY_E3, 1, INFANTRY_E2},
      {4, 1, INFANTRY_E3, 1, INFANTRY_E4},
      // Engineers, spies, thieves, medics and dogs were dropped from this
      // table: bug B478, inappropriate infantry given in a bases-off game.
  };
  // # of each type of infantry to create
  std::array<int, std::size(kInfantryByTechLevel)> infantry_counts{};

  // How many rows of each table are open at this tech level.
  int unit_rows = 0;
  int infantry_rows = 0;

  // Every house uses the local player's tech level, which comes from the
  // lobby's build level.
  for (int i = 0; i < std::ssize(kUnitsByTechLevel); i++) {
    if (ThePlayer()->Control.TechLevel >=
        base::At(kUnitsByTechLevel, i).min_level) {
      unit_rows = i + 1;
    }
  }
  for (int i = 0; i < std::ssize(kInfantryByTechLevel); i++) {
    if (ThePlayer()->Control.TechLevel >=
        base::At(kInfantryByTechLevel, i).min_level) {
      infantry_rows = i + 1;
    }
  }

  // Two thirds of the lobby's unit count are vehicles, dealt round the open
  // kUnitsByTechLevel rows; the rest are infantry, dealt round the
  // kInfantryByTechLevel rows.
  int total_units =
      TheSession().Options.UnitCount * 2 / 3;  // total # units to create
  if (unit_rows == 0) {
    total_units = 0;
  }

  int next_row = 0;
  for (int i = 0; i < total_units; i++) {
    unit_counts.at(base::ToSize(next_row))++;
    next_row++;
    if (next_row >= unit_rows) {
      next_row = 0;
    }
  }

  const int total_infantry = TheSession().Options.UnitCount -
                             total_units;  // total # infantry to create

  next_row = 0;
  for (int i = 0; i < total_infantry; i++) {
    infantry_counts.at(base::ToSize(next_row))++;
    next_row++;
    if (next_row >= infantry_rows) {
      next_row = 0;
    }
  }

  // Collect the start positions: the map's first waypoints that are set. The
  // designer should have set the first N, but a missing one is skipped
  // rather than trusted. `taken` marks the ones a house has.
  std::array<bool, 26> taken{};
  std::array<Cell, 26> start_cells{};
  DCHECK(TheRules().MaxPlayers < std::ssize(start_cells));
  int start_cell_count = 0;

  // How many waypoints to draw from. With four players or fewer an official
  // map uses only its first four, so the players start in the positions the
  // designer meant for a small game; an unofficial map uses its first eight.
  const int candidate_count =
      is_official_map
          ? std::max(4, static_cast<int>(TheSession().Players.Count()) +
                            TheSession().Options.AIPlayers)
          : 8;

  for (int waypoint = 0; waypoint < candidate_count; waypoint++) {
    if (base::At(TheScenario().Waypoint, waypoint) != Cell::None()) {
      start_cells.at(base::ToSize(start_cell_count)) =
          base::At(TheScenario().Waypoint, waypoint);
      start_cell_count++;
    }
  }

  // Make up each missing waypoint from a random cell that tracked units can
  // reach.
  const int missing_count = candidate_count - start_cell_count;
  for (int index = 0; index < missing_count; index++) {
    Cell cell = Cell::FromXY(
        TheMap().MapCellX + RandomPick(0, TheMap().MapCellWidth - 1),
        TheMap().MapCellY + RandomPick(0, TheMap().MapCellHeight - 1));

    cell = TheMap().Nearby_Location(cell, SPEED_TRACK);
    start_cells.at(base::ToSize(start_cell_count)) = cell;
    start_cell_count++;
  }

  // Every multiplayer house still in the game. A computer house gets the same
  // units as a human one, and with bases on the same MCV, though it has no
  // base-building AI to use it.
  bool any_taken = false;
  for (int slot = 0; slot < TheSession().MaxPlayers; slot++) {
    const HousesType house_id = MultiplayerHouse(slot);
    // RemoveUnusedComputerHouses() has deleted the houses not in play.
    HouseClass* house = HouseClass::As_Pointer(house_id);
    if (house == nullptr) {
      continue;
    }

    // Pick the house's start position. The first house picks one at random;
    // each later one takes the one farthest from those already taken.
    Cell start_cell{};
    if (!any_taken) {
      const int pick = RandomPick(0, start_cell_count - 1);
      start_cell = start_cells.at(base::ToSize(pick));
      taken.at(base::ToSize(pick)) = true;
      any_taken = true;
    } else {
      std::array<int, 26> distance_sums{};

      // Score each free waypoint by the sum of its distances to the taken
      // ones.
      for (int index = 0; index < start_cell_count; index++) {
        if (!taken.at(base::ToSize(index))) {
          for (int other = 0; other < start_cell_count; other++) {
            if (taken.at(base::ToSize(other))) {
              distance_sums.at(base::ToSize(index)) +=
                  Distance(start_cells.at(base::ToSize(index)).Center(),
                           start_cells.at(base::ToSize(other)).Center());
            }
          }
        }
      }

      // Take the highest sum: the waypoint farthest from all the taken
      // ones.
      int best = 0;
      int best_score = 0;
      for (int candidate = 0; candidate < start_cell_count; candidate++) {
        if (distance_sums.at(base::ToSize(candidate)) > best_score ||
            best_score == 0) {
          best_score = distance_sums.at(base::ToSize(candidate));
          best = candidate;
        }
      }

      start_cell = start_cells.at(base::ToSize(best));
      taken.at(base::ToSize(best)) = true;
    }

    house->Center = start_cell.Center();

    // With bases on, every house also gets an MCV, which carries its flag in
    // capture-the-flag.
    if (TheSession().Options.Bases) {
      TechnoClass* object = base::NewPooled<UnitClass>(UNIT_MCV, house_id);
      if ((!object->Unlimbo(start_cell.Center(), game::Direction::kNorth)) &&
          (!PlaceObjectNear(object, start_cell))) {
        base::DeletePooled(object);
        object = nullptr;
      }

      if (object != nullptr) {
        house->FlagHome = Cell{};
        house->FlagLocation = Target{};
        if (TheSpecialFlags().capture_the_flag) {
          house->Flag_Attach(dynamic_cast<UnitClass*>(object), true);
        }
      }
    }

    // Puts a new `object` near `gather_cell`, or deletes it when there is no
    // room. A computer house's guard their area; a human's just guard. The
    // mission is set after Unlimbo(), which sends infantry hunting.
    const auto place = [house](TechnoClass* object, const Cell gather_cell) {
      if (!PlaceObjectNear(object, gather_cell)) {
        base::DeletePooled(object);
        return;
      }
      object->Set_Mission(house->IsHuman ? MISSION_GUARD : MISSION_GUARD_AREA);
    };
    const bool is_soviet = IsSovietHouse(house->ActLike);

    // The vehicles, each row gathered round its own point near the start.
    for (int i = 0; i < unit_rows; i++) {
      const Cell gather_cell = ScatterWithinMap(start_cell, 4);
      const auto& row = base::At(kUnitsByTechLevel, i);
      for (int copy = 0; copy < unit_counts.at(base::ToSize(i)); copy++) {
        for (const UnitType unit_type :
             is_soviet ? row.soviet_types : row.ally_types) {
          if (unit_type != UNIT_NONE) {
            place(base::NewPooled<UnitClass>(unit_type, house_id), gather_cell);
          }
        }
      }
    }

    // The infantry, likewise.
    for (int i = 0; i < infantry_rows; i++) {
      const Cell gather_cell = ScatterWithinMap(start_cell, 4);
      const auto& row = base::At(kInfantryByTechLevel, i);
      const int soldiers = is_soviet ? row.soviet_count : row.ally_count;
      const InfantryType type = is_soviet ? row.soviet_type : row.ally_type;
      for (int copy = 0; copy < infantry_counts.at(base::ToSize(i)); copy++) {
        for (int soldier = 0; soldier < soldiers; soldier++) {
          place(base::NewPooled<InfantryClass>(type, house_id), gather_cell);
        }
      }
    }
  }
}

// A cell can take the object when it holds no techno, or when both are
// infantry, which share cells.
static bool PlaceObjectNear(ObjectClass* object, Cell cell) {
  TechnoClass* occupant = nullptr;

  // First try to unlimbo the object in the given cell.
  if (TheMap().In_Radar(cell)) {
    occupant = TheMap().at(cell).Cell_Techno();
    if ((!occupant || (occupant->What_Am_I() == RTTI_INFANTRY &&
                       object->What_Am_I() == RTTI_INFANTRY)) &&
        object->Unlimbo(cell.Center(), game::Direction::kNorth)) {
      return true;
    }
  }

  // Then ring by ring, out to 31 cells: the cell that far along each of the
  // eight directions, starting from a random one, and on a second pass the
  // same cells scattered by one, so the objects do not line up along spokes.
  // The nearest free cells fill first.
  for (int distance = 1; distance < 32; distance++) {
    game::Facing facing =
        RandomPick(game::Facing::kNorth,
                   game::Facing::kNorthWest);  // for object placement

    for (int pass = 0; pass < 2; pass++) {
      for (game::Facing step = game::Facing::kNorth;
           step <= game::Facing::kNorthWest; step++) {
        bool skip = false;

        Cell candidate = MoveWithinMap(cell, facing, distance);

        if (pass > 0) {
          candidate = ScatterWithinMap(candidate, 1);
        }

        // The scatter can land back on the centre, which was tried already.
        if (candidate == cell) {
          skip = true;
        }

        if (!skip) {
          occupant = TheMap().at(candidate).Cell_Techno();
          if ((!occupant || (occupant->What_Am_I() == RTTI_INFANTRY &&
                             object->What_Am_I() == RTTI_INFANTRY)) &&
              object->Unlimbo(candidate.Center(), game::Direction::kNorth)) {
            return true;
          }
        }

        facing = facing + 1;
      }
    }
  }

  return false;
}

static Cell ScatterWithinMap(Cell cell, int max_distance) {
  int x = cell.x();
  int y = cell.y();

  // The playable map's bounds.
  const int xmin = TheMap().MapCellX;
  const int xmax = xmin + TheMap().MapCellWidth - 1;
  const int ymin = TheMap().MapCellY;
  const int ymax = ymin + TheMap().MapCellHeight - 1;

  const int x_offset = RandomPick(0, max_distance);
  if (PercentChance(50)) {
    x += x_offset;
    x = std::min(x, xmax);
  } else {
    x -= x_offset;
    x = std::max(x, xmin);
  }

  const int y_offset = RandomPick(0, max_distance);
  if (PercentChance(50)) {
    y += y_offset;
    y = std::min(y, ymax);
  } else {
    y -= y_offset;
    y = std::max(y, ymin);
  }

  return Cell::FromXY(x, y);
}

static Cell MoveWithinMap(Cell cell, game::Facing facing, int distance) {
  int x = cell.x();
  int y = cell.y();

  // The playable map's bounds.
  const int xmin = TheMap().MapCellX;
  const int xmax = xmin + TheMap().MapCellWidth - 1;
  const int ymin = TheMap().MapCellY;
  const int ymax = ymin + TheMap().MapCellHeight - 1;

  // North is up, so towards north y falls.
  switch (facing) {
    case game::Facing::kNorth:
      y -= distance;
      break;

    case game::Facing::kNorthEast:
      x += distance;
      y -= distance;
      break;

    case game::Facing::kEast:
      x += distance;
      break;

    case game::Facing::kSouthEast:
      x += distance;
      y += distance;
      break;

    case game::Facing::kSouth:
      y += distance;
      break;

    case game::Facing::kSouthWest:
      x -= distance;
      y += distance;
      break;

    case game::Facing::kWest:
      x -= distance;
      break;

    case game::Facing::kNorthWest:
      x -= distance;
      y -= distance;
      break;
    case game::Facing::kNone:
    default:
      break;
  }

  x = std::clamp(x, xmin, xmax);
  y = std::clamp(y, ymin, ymax);

  return Cell::FromXY(x, y);
}

}  // namespace ra
