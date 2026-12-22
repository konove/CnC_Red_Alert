/*
**	Command & Conquer Red Alert(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/* $Header: /CounterStrike/BUILDING.H 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : BUILDING.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : April 14, 1994 *
 *                                                                                             *
 *                  Last Update : April 14, 1994   [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_RA_OBJECTS_BUILDING_H_
#define CNC_RED_ALERT_RA_OBJECTS_BUILDING_H_

#include <cstddef>
#include <cstdint>
#include <span>

#include "absl/base/attributes.h"
#include "base/enum_array.h"
#include "engine/file/ini_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "game/core/game_clock.h"
#include "game/sim/direction.h"
#include "ra/core/cell_offset_list.h"
#include "ra/core/defines.h"
#include "ra/objects/factory.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"
#include "ra/objects/radio.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

#define MAX_DOOR_STAGE 18  // # of frames of door opening on weapons factory
#define DOOR_OPEN_STAGE 9  // frame on which the door is entirely open
#define MAX_REPAIR_ANIM_STAGE \
  5  // # of stages of anim for repair center cycling

/****************************************************************************
**	For each instance of a building in the game, there is one of
**	these structures. This structure holds information that is specific
**	and dynamic for a particular building.
*/
class BuildingClass : public TechnoClass {
 public:
  /*
  **	This points to the control data that gives this building its
  *characteristics.
  */
  const BuildingTypeClass* Class = nullptr;

  /*
  **	If this building is in the process of producing something, then this
  **	will point to the factory manager.
  */
  FactoryClass* Factory = nullptr;

  /*
  **	This is the house that originally owned this factory. Objects buildable
  **	by this house type will be produced from this factory regardless of who
  **	the current owner is.
  */
  HousesType ActLike;

  /*
  **	This building should be rebuilt if it is destroyed. This is in spite
  **	of the condition of the prebuilt base list.
  */
  bool IsToRebuild : 1 = false;

  /*
  **	Is the building allowed to repair itself?
  */
  bool IsToRepair : 1 = false;

  /*
  **	If the computer owns this building, then it is allowed to sell it if
  **	the situation warrants it. In the other case, it cannot sell the
  **	building regardless of conditions.
  */
  bool IsAllowedToSell : 1 = true;

  /*
  **	If the building is at a good point to change orders, then this
  **	flag will be set to true.
  */
  bool IsReadyToCommence : 1 = false;

  /*
  **	If this building is currently spending money to repair itself, then
  **	this flag is true. It will automatically be set to false when the
  *building *	has reached full strength, when money is exhausted, or if the
  *player *	specifically stops the repair process.
  */
  bool IsRepairing : 1 = false;

  /*
  **	If repair is currently in progress and this flag is true, then a wrench
  *graphic *	will be overlaid on the building to give visual feedback for the
  *repair process.
  */
  bool IsWrenchVisible : 1 = false;

  /*
  ** This flag is set when a commando has raided the building and planted
  ** plastic explosives.  When the CommandoCountDown timer expires, the
  ** building takes massive damage.
  */
  bool IsGoingToBlow : 1 = false;

  /*
  **	If this building was destroyed by some method that would prevent
  **	survivors, then this flag will be true.
  */
  bool IsSurvivorless : 1 = false;

  /*
  **	These state control variables are used by the obelisk for the charging
  **	animation.
  */
  bool IsCharging : 1 = false;
  bool IsCharged : 1 = false;

  /*
  **	A building that has been captured will not contain the full compliment
  **	of crew. This is true even if it subsequently gets captured back.
  */
  bool IsCaptured : 1 = false;

  /*
  ** Used by the gap generator to decide if it should jam or unjam
  */
  bool IsJamming : 1 = false;

  /*
  ** Used by radar facilities to know if they're being jammed by a mobile
  ** radar jammer
  */
  bool IsJammed : 1 = false;

  /*
  ** Used only by advanced tech center, this keeps track of whether the
  ** GPS satellite has been fired or not.
  */
  bool HasFired : 1 = false;

  /*
  **	If Grand_Opening was already called for this building, then this
  **	flag will be true. By utilizing this flag, multiple inadvertant
  **	calls to Grand_Opening won't cause problems.
  */
  bool HasOpened : 1 = false;

  /*
  **	Special countdown to destruction value. If the building is destroyed,
  **	it won't actually be removed from the map until this value reaches
  **	zero. This delay is for cosmetic reasons.
  */
  engine::platform::Countdown<game::FrameTickSource> CountDown{0};

  /*
  **	This is the current animation processing state that the building is
  **	in.
  */
  game::BStateType BState = game::BSTATE_NONE;
  game::BStateType QueueBState = game::BSTATE_NONE;

  /*
  ** For multiplayer games, this keeps track of the last house to damage
  ** this building, so if it burns to death or otherwise gradually dies,
  ** proper credit can be given for the kill.
  */
  HousesType WhoLastHurtMe = HOUSE_NONE;

  /*
  **	This is the saboteur responsible for this building's destruction.
  */
  Target WhomToRepay = Target{};

  /*
  **	This is a record of the last strength of the building. Every so often,
  **	it will compare this strength to the current strength. If there is a
  **	discrepancy, then the owner power is adjusted accordingly.
  */
  int LastStrength = 0;

  /*
  ** This is a target id of an animation we're keeping track of.  Examples
  ** of this usage are the advanced tech center, which needs to know
  ** when the sputdoor animation has reached a certain stage.
  */
  Target AnimToTrack = Target{};

  /*
  **	This is the countdown timer that regulates placement retry logic
  **	for factory type buildings.
  */
  engine::platform::Countdown<game::FrameTickSource> PlacementDelay{0};

  // Shell for ObjectHeap::Load; Serialize() supplies every value but the
  // door's frame count and rate, which the constructor sets.
  BuildingClass();
  friend class game::ObjectHeap<BuildingClass>;

  /*---------------------------------------------------------------------
  **	Constructors, Destructors, and overloaded operators.
  */
  void* operator new(std::size_t size) noexcept;
  void* operator new(std::size_t /*unused*/,
                     void* ptr ABSL_ATTRIBUTE_LIFETIME_BOUND) noexcept {
    return ptr;
  }
  void operator delete(void* ptr);
  BuildingClass(StructType type, HousesType house);
  ~BuildingClass() override;
  BuildingClass(const BuildingClass&) = delete;
  BuildingClass& operator=(const BuildingClass&) = delete;
  BuildingClass(BuildingClass&&) = delete;
  BuildingClass& operator=(BuildingClass&&) = delete;
  // objects compare directly against their type ID.
  // NOLINTNEXTLINE(*-explicit-constructor)
  operator StructType() const { return Class->Type; }

  /*---------------------------------------------------------------------
  **	Member function prototypes.
  */
  static void Init();

  Target Target_Scan();
  [[nodiscard]] const BuildingTypeClass::AnimControlType* Fetch_Anim_Control()
      const {
    return &Class->Anims.at(BState);
  }

  /*
  **	Query functions.
  */
  [[nodiscard]] int Value() const override;
  [[nodiscard]] std::span<const std::byte> Get_Image_Data() const override;
  [[nodiscard]] int How_Many_Survivors() const override;
  [[nodiscard]] game::Direction Turret_Facing() const override;
  Cell Find_Exit_Cell(const TechnoClass* techno) const override;
  [[nodiscard]] InfantryType Crew_Type() const override;
  [[nodiscard]] int Pip_Count() const override;
  [[nodiscard]] bool Can_Player_Move() const override;
  ActionType What_Action(ObjectClass* object) override;
  [[nodiscard]] ActionType What_Action(Cell cell) const override;
  [[nodiscard]] bool Can_Demolish() const override;
  [[nodiscard]] const ObjectTypeClass& Class_Of() const override {
    return *Class;
  }
  [[nodiscard]] game::Direction Fire_Direction() const override;
  [[nodiscard]] CellOffsetList Overlap_List(bool redraw = false) const override;
  [[nodiscard]] int Shape_Number() const;
  [[nodiscard]] int Power_Output() const;
  [[nodiscard]] Cell Check_Point(CheckPointType cp) const;

  /*
  **	Coordinate inquiry functions. These are used for both display and
  **	combat purposes.
  */
  [[nodiscard]] Coordinate Target_Coord() const override;
  [[nodiscard]] Coordinate Docking_Coord() const override;
  [[nodiscard]] Coordinate Center_Coord() const override;
  [[nodiscard]] Coordinate Sort_Y() const override;
  [[nodiscard]] Coordinate Exit_Coord() const override;

  /*
  **	Object entry and exit from the game system.
  */
  void Detach(Target target, bool all) override;
  void Detach_All(bool all = true) override;
  virtual void Grand_Opening(bool captured = false);
  virtual void Update_Buildables();
  [[nodiscard]] game::MoveType Can_Enter_Cell(
      Cell cell, game::Facing /*unused*/ = game::Facing::kNone) const override;
  bool Unlimbo(Coordinate /*coord*/ /*unused*/,
               game::Direction dir = game::Direction::kNorth) override;
  bool Limbo() override;

  /*
  **	Display and rendering support functionality. Supports imagery and how
  **	object interacts with the map and thus indirectly controls rendering.
  */
  int Exit_Object(TechnoClass* base) override;
  void Draw_It(PixelView& view, int x, int y,
               WindowNumberType window) const override;
  bool Mark(MarkType mark = MARK_CHANGE) override;
  void Fire_Out() override;
  void Begin_Mode(game::BStateType bstate);

  /*
  **	User I/O.
  */
  void Active_Click_With(ActionType action, ObjectClass* object) override;
  void Active_Click_With(ActionType action, Cell cell) override;

  /*
  **	Combat related.
  */
  void Death_Announcement(const TechnoClass* source = nullptr) const override;
  [[nodiscard]] game::FireErrorType Can_Fire(Target /*target*/,
                                             int which) const override;
  Target Greatest_Threat(ThreatType threat) override;  // const;
  game::ResultType Take_Damage(int& damage, int distance, WarheadType warhead,
                               TechnoClass* source = nullptr,
                               bool forced = false) override;
  bool Captured(HouseClass* newowner) override;
  void Update_Radar_Spied();

  /*
  **	AI.
  */
  void Charging_AI();
  void Rotation_AI();
  void Factory_AI();
  void Repair_AI();
  void Animation_AI();
  bool Revealed(HouseClass* house) override;
  void Repair(int control) override;
  void Sell_Back(int control) override;
  RadioMessageType Receive_Message(TechnoClass* from, RadioMessageType message,
                                   int32_t& param) override;
  void AI() override;
  void Assign_Target(Target target) override;
  virtual bool Toggle_Primary();
  bool Flush_For_Placement(TechnoClass* techno, Cell cell);

  int Mission_Unload() override;
  int Mission_Repair() override;
  int Mission_Attack() override;
  int Mission_Harvest() override;
  int Mission_Guard() override;
  int Mission_Construction() override;
  int Mission_Deconstruction() override;
  int Mission_Missile() override;
  void Enter_Idle_Mode(bool initial = false) override;
  void Remove_Gap_Effect();

  /*
  **	Scenario and debug support.
  */

  /*
  **	File I/O.
  */
  static void Read_INI(engine::file::IniFile& ini);
  static void Write_INI(engine::file::IniFile& ini);
  static const char* INI_Name() { return "STRUCTURES"; }
  // Saved-game support; defined in ioobj.cc.
  template <class Archive>
  void Serialize(Archive& ar);

 private:
  void Drop_Debris(Target source = Target{});

  static const base::EnumArray<game::BSizeType, Coordinate> CenterOffset;
};

extern template void BuildingClass::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void BuildingClass::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_OBJECTS_BUILDING_H_
