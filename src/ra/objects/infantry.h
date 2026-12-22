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

/* $Header: /CounterStrike/INFANTRY.H 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : INFANTRY.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : August 15, 1994 *
 *                                                                                             *
 *                  Last Update : August 15, 1994   [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_RA_OBJECTS_INFANTRY_H_
#define CNC_RED_ALERT_RA_OBJECTS_INFANTRY_H_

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
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/objects/bullet.h"
#include "ra/objects/cell.h"
#include "ra/objects/foot.h"
#include "ra/objects/object.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

class InfantryClass final : public FootClass {
 public:
  const InfantryTypeClass* Class = nullptr;

  /*
  **	If the infantry is undergoing some choreographed animation sequence,
  *then *	this holds the particular sequence number. The frame of
  *animation is kept *	track of by the regular frame tracking system. When
  *performing an animation *	sequence, the infantry cannot perform anything
  *else (even move).
  */
  DoType Doing = DO_NOTHING;

  /*
  **	Certain infantry will either perform some comment or say something after
  *an *	amount of time has expired subsequent to an significant event. This is
  *the *	timer the counts down.
  */
  engine::platform::Countdown<game::FrameTickSource> Comment{0};

  /*
  **	If this civilian is actually a technician, then this flag will be true.
  **	It should only be set for the civilian type infantry. Typically, the
  **	technician appears after a building is destroyed.
  */
  bool IsTechnician : 1 = false;

  /*
  **	If the infantry just performed some feat, then it may respond with an
  *action. *	This flag will be true if an action is to be performed when the
  *Comment timer *	has expired.
  */
  bool IsStoked : 1 = false;

  /*
  **	This flag indicates if the infantry unit is prone. Prone infantry become
  *that way *	when they are fired upon. Infantry in the prone position are
  *less vulnerable to *	combat.
  */
  bool IsProne : 1 = false;

  /*
  **	If the infantry is allowed to move one cell from one zone to another,
  *then this *	flag will be true. It exists only so that when a bridge is
  *destroyed, the bomb *	placer is allowed to run from the destroyed
  *bridge cell back onto a real cell.
  */
  bool IsZoneCheat : 1 = false;

  /*
  ** This flag is set for the dogs, when they launch into bullet mode.
  ** it's to remember if the unit was selected, and if it was, then
  ** when the dog is re-enabled, he'll reselect himself.
  */
  bool WasSelected : 1 = false;

  /*
  **	The fear rating of this infantry unit. The more afraid the infantry, the
  *more *	likely it is to panic and seek cover.
  */
  FearType Fear = FEAR_NONE;

  // Shell for ObjectHeap::Load; Serialize() supplies every value.
  InfantryClass() = default;
  friend class game::ObjectHeap<InfantryClass>;

  /*---------------------------------------------------------------------
  **	Constructors, Destructors, and overloaded operators.
  */
  void* operator new(std::size_t size) noexcept;
  void* operator new(std::size_t /*unused*/,
                     void* ptr ABSL_ATTRIBUTE_LIFETIME_BOUND) noexcept {
    return ptr;
  }
  void operator delete(void* ptr);
  InfantryClass(InfantryType classid, HousesType house);
  ~InfantryClass() override;
  InfantryClass(const InfantryClass&) = delete;
  InfantryClass& operator=(const InfantryClass&) = delete;
  InfantryClass(InfantryClass&&) = delete;
  InfantryClass& operator=(InfantryClass&&) = delete;
  // objects compare directly against their type ID.
  // NOLINTNEXTLINE(*-explicit-constructor)
  operator InfantryType() const { return Class->Type; }

  /*---------------------------------------------------------------------
  **	Member function prototypes.
  */
  static void Init();

  void Assign_Destination(Target /*target*/) override;

  /*
  **	Query functions.
  */
  [[nodiscard]] bool Is_Ready_To_Random_Animate() const override;
  [[nodiscard]] std::span<const std::byte> Get_Image_Data() const override;
  [[nodiscard]] int Shape_Number() const;
  [[nodiscard]] const ObjectTypeClass& Class_Of() const override;
  [[nodiscard]] int Full_Name() const override;

  /*
  **	Object entry and exit from the game system.
  */
  bool Unlimbo(Coordinate coord, game::Direction facing) override;
  bool Paradrop(Coordinate coord) override;
  bool Limbo() override;
  void Detach(Target target, bool all) override;

  /*
  **	Display and rendering support functionality. Supports imagery and how
  **	object interacts with the map and thus indirectly controls rendering.
  */
  [[nodiscard]] CellOffsetList Overlap_List(bool redraw = false) const override;
  void Draw_It(PixelView& view, int x, int y,
               WindowNumberType window) const override;

  /*
  **	User I/O.
  */
  void Response_Select() override;
  void Response_Move() override;
  void Response_Attack() override;
  void Active_Click_With(ActionType action, ObjectClass* object) override;
  void Active_Click_With(ActionType action, Cell cell) override {
    FootClass::Active_Click_With(action, cell);
  }

  /*
  **	Combat related.
  */
  ActionType What_Action(ObjectClass* object) override;
  [[nodiscard]] ActionType What_Action(Cell cell) const override;
  BulletClass* Fire_At(Target target, int which) override;
  game::ResultType Take_Damage(int& damage, int distance, WarheadType warhead,
                               TechnoClass* source = nullptr,
                               bool forced = false) override;
  [[nodiscard]] game::FireErrorType Can_Fire(Target target,
                                             int which) const override;
  void Assign_Target(Target /*target*/) override;
  void Set_Occupy_Bit(Coordinate coord) {
    Set_Occupy_Bit(Cell::Containing(coord), CellClass::Spot_Index(coord));
  }
  void Set_Occupy_Bit(Cell cell, int spot_index);
  void Clear_Occupy_Bit(Coordinate coord) {
    Clear_Occupy_Bit(Cell::Containing(coord), CellClass::Spot_Index(coord));
  }
  void Clear_Occupy_Bit(Cell cell, int spot_index);

  /*
  **	Driver control support functions. These are used to control cell
  **	occupation flags and driver instructions.
  */
  bool Stop_Driver() override;
  bool Start_Driver(Coordinate& headto) override;

  /*
  **	AI.
  */
  void AI() override;
  void Fear_AI();
  Target Greatest_Threat(ThreatType threat) override;  // const;
  int Mission_Attack() override;
  bool Edge_Of_World_AI();
  void Firing_AI();
  // Advances the animation sequence and starts whatever comes next.
  // Returns true when a death sequence finished and the object deleted
  // itself, in which case the caller must not touch it again.
  [[nodiscard]] bool Doing_AI();
  void Movement_AI();

  /*
  **	Scenario and debug support.
  */

  /*
  **	File I/O.
  */
  static void Read_INI(engine::file::IniFile& ini);
  static void Write_INI(engine::file::IniFile& ini);
  static const char* INI_Name() { return "INFANTRY"; }
  // Saved-game support; defined in ioobj.cc.
  template <class Archive>
  void Serialize(Archive& ar);

  /*
  **	Movement and animation.
  */
  bool Do_Action(DoType todo, bool force = false);
  bool Random_Animate() override;
  [[nodiscard]] game::MoveType Can_Enter_Cell(
      Cell /*cell*/,
      game::Facing /*from*/ = game::Facing::kNone) const override;
  [[nodiscard]] bool Per_Cell_Process(PCPType why) override;
  void Enter_Idle_Mode(bool initial = false) override;
  void Scatter(Coordinate threat, bool forced = false,
               bool nokidding = false) override;

  /*
  **	Translation table to convert facing into infantry shape number. This
  *special *	table is needed since several facing stages are reused and
  *flipped about the Y *	axis.
  */
  static const int HumanShape[32];

 private:
  static const base::EnumArray<DoType, DoStruct> MasterDoControls;
};

extern template void InfantryClass::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void InfantryClass::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_OBJECTS_INFANTRY_H_
