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

// TeamInstance, a team in play: the units, infantry, aircraft and vessels a
// TeamType gathers for one house, and the script of team missions they carry
// out together.

#ifndef CNC_RED_ALERT_RA_AI_TEAM_H_
#define CNC_RED_ALERT_RA_AI_TEAM_H_

#include <cstddef>
#include <cstdint>
#include <optional>

#include "absl/base/attributes.h"
#include "engine/platform/timer.h"
#include "game/core/game_clock.h"
#include "game/core/object_heap.h"
#include "game/sim/enums.h"
#include "ra/ai/team_type.h"
#include "ra/core/defines.h"
#include "ra/objects/abstract.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

// A team in play: the members a TeamType gathers for one house and the
// script of team missions (the type's missions()) they work through.
//
// A team starts out forming: each AI() recruits the house's idle objects of
// the listed types, nearest the team's origin waypoint first. Once it is at
// full strength (or forced active, as reinforcements are) it is "moving": it
// steps through the script one line at a time, ordering its members for each
// line until the line is done. A team whose members are all gone, or whose
// script runs out or jumps to a line it does not have, deletes itself.
//
// The members form a singly linked list through FootClass::Member, newest
// first; each member points back through FootClass::Team. Lives in the team
// heap (TheObjectHeaps().team()), so it is made with base::NewPooled() and
// destroyed with base::DeletePooled() or by its own AI().
//
// Example:
//   TeamInstance* team = base::NewPooled<TeamInstance>(team_type);
//   if (team != nullptr) {
//     team->ForceActive();  // Skip recruiting; start the script at once.
//   }
class TeamInstance : public AbstractClass {
 public:
  // Makes a team of `type` for `owner`, or for the type's house when `owner`
  // is nullptr. The team starts at the type's origin waypoint, if it has one,
  // with an instance of the type's trigger. Returns through operator new,
  // which yields nullptr when the team heap is full.
  explicit TeamInstance(
      TeamType* type ABSL_ATTRIBUTE_LIFETIME_BOUND,
      HouseClass* owner ABSL_ATTRIBUTE_LIFETIME_BOUND = nullptr);
  TeamInstance(const TeamInstance&) = delete;
  TeamInstance& operator=(const TeamInstance&) = delete;
  TeamInstance(TeamInstance&&) = delete;
  TeamInstance& operator=(TeamInstance&&) = delete;
  // Lets go of every member (in a running game) and deletes the team's
  // trigger instance if no object holds it any more: only player
  // reinforcements that broke off the team keep it alive.
  ~TeamInstance() override;
  // Returns the team to the team heap, marking it inactive.
  void operator delete(void* ptr);
  // Takes a team from the team heap and marks it active. Returns nullptr
  // when the heap is full.
  void* operator new(std::size_t size) noexcept;
  void* operator new(std::size_t /*unused*/,
                     void* ptr ABSL_ATTRIBUTE_LIFETIME_BOUND) noexcept {
    return ptr;
  }
  // Frees every team, for a new scenario.
  static void FreeAll();
  // Breaks up every team of `house` whose type's recruit priority is below
  // `survival_priority` and suspends it for the rules' SuspendDelay, freeing
  // its members for the house's other uses. Called when the house's base is
  // under attack.
  static void SuspendTeams(int survival_priority, const HouseClass* house);

  // Saved-game support; defined in ioobj.cc.
  template <class Archive>
  void Serialize(Archive& ar);

  // The type this team was made from: its member list, script and flags.
  [[nodiscard]] TeamType* type() const { return type_; }
  // True when the team has every member its type lists. A full strength team
  // does not recruit.
  [[nodiscard]] bool is_full_strength() const { return is_full_strength_; }
  // True when the team was forced to start its script whatever its strength.
  [[nodiscard]] bool is_forced_active() const { return is_forced_active_; }
  // True once the team has started on its script, ever.
  [[nodiscard]] bool has_been_active() const { return has_been_active_; }
  // True when a member joined or left since the team's last AI().
  [[nodiscard]] bool just_altered() const { return just_altered_; }
  // True while the team is working through its script.
  [[nodiscard]] bool is_moving() const { return is_moving_; }
  // True once a member has left the map.
  [[nodiscard]] bool member_left_map() const { return member_left_map_; }
  // The sum of the members' Risk() values.
  [[nodiscard]] int32_t risk() const { return risk_; }

  // Records that a member left the map, for the logic triggers waiting for
  // the team to leave, which the team springs once it is empty.
  void NoteMemberLeftMap() { member_left_map_ = true; }
  // Returns true when the team has no members.
  [[nodiscard]] bool IsEmpty() const { return first_member_ == nullptr; }
  // Returns true when every member has entered the map (is "locked" to it),
  // which tells a team made off the map from one already in play.
  // TODO: walks FootClass::Next, the cell or cargo chain, instead of
  // first_member_, as the original did, so it looks at the first member and
  // whatever shares its cell rather than at the team.
  [[nodiscard]] bool HasEnteredMap() const;
  // Starts the team on its script at its next AI(), at whatever strength.
  void ForceActive() {
    is_forced_active_ = true;
    is_under_strength_ = false;
  }
  // Takes `foot` out of the team, if it is a member: it loses the team's
  // trigger (unless it is the player's), its suspended orders and its link,
  // and goes idle. When no initiated member is left, the first remaining one
  // becomes initiated and the center is worked out again around it.
  void Remove(FootClass* foot);
  // Forgets `target`, which is leaving the game, as the team's target,
  // mission target or trigger.
  void Detach(ra::Target target);
  // Runs the team for one game frame: recounts its strength after a change,
  // falls back to regroup when it drops under strength, starts the script
  // when it is complete, recruits while there is room, moves on to the next
  // script line when the current one is done and orders the members for the
  // line. May delete the team: the caller must not touch it afterwards.
  void AI() override;
  // Tells the team that one of its members was hit by `attacker` with
  // `result`. A moving team (not a suicide one, and not led by an aircraft or
  // a transport ship) turns on the attacker, unless its current target can
  // shoot back and is in range or the attacker is one the members could not
  // normally fight.
  void ReactToDamage(game::ResultType result, const TechnoClass* attacker);
  // Adds `foot` to the team if JoinableTypeIndex() allows it, taking it from
  // its old team first. The first member is initiated at once; later ones must
  // reach the team before they take part. Returns whether it was added.
  bool Add(FootClass* foot);
  // Makes `new_target` the target of the current script line. Members
  // heading for or aiming at the old mission target are put on guard and
  // lose it. The team's target_ follows unless it is dealing with something
  // else, which it finishes first.
  void AssignMissionTarget(ra::Target new_target);
  // Returns true when the team is moving to a waypoint off the map's visible
  // area, which allows its members to leave the map.
  [[nodiscard]] bool IsLeavingMap() const;
  // Clears the team's mission target and every member's target, and limits
  // the members' target scans to their weapons' range: called when a member
  // cannot reach the team's target, so the team picks one it can.
  void LimitTargetScans();

 private:
  friend class game::ObjectHeap<TeamInstance>;

  // Shell for ObjectHeap::Load; Serialize() supplies every value.
  TeamInstance() = default;

  // The script lines, one function each. Each orders the members for the
  // current line and sets advance_mission_ once the line is done.

  // Sets the formation the line names: each member's group, offset and
  // speed. Done at once.
  void RunFormationMission();
  // Has the leader pick a target of the line's quarry type, when the team
  // has no mission target, and attacks it. Done when there is nothing left
  // to attack.
  void RunAttackMission();
  // Spies on (or, for a chrono tank team, teleports to) the building at the
  // line's waypoint, or attacks the mission target when it is not a cell.
  void RunSpyMission();
  // Follows the nearest friendly object that is not in the team. Never done.
  void RunFollowMission();
  // Jumps to the script line the line names. Done at once.
  void RunLoopMission();
  // Puts every member onto the team's transport, one at a time. Done when no
  // member is left to board, or at once when there is no transport.
  void RunLoadMission();
  // Unloads the transports, lays mines and sets off MAD tanks. A loaner
  // transport with nothing left aboard leaves the team and the map.
  void RunUnloadMission();
  // Puts every member under the Iron Curtain. Done at once.
  void RunInvulnerableMission();
  // Sets the scenario global the line names. Done at once.
  void RunSetGlobalMission();
  // Moves to the line's waypoint, now and then stopping to attack the
  // biggest threat in range.
  void RunPatrolMission();
  // Deploys the MCVs and lays mines.
  void RunDeployMission();

  // Gathers the members at center_: sends the far ones back and puts the rest
  // on guard. Returns true when every playing member is there (or in a
  // formation, which always counts as there).
  bool Regroup();
  // Attacks the team's target_: an object in a targeted cell becomes the
  // target, and an empty cell that is not a bridge ends the line unless an
  // aircraft leads the team. Spies capture, chrono tanks on a spy line
  // teleport, and the others attack. Ends the line when there is no target.
  void AttackTarget();
  // Moves the members to the team's target_. Ends the line once every playing
  // member is within the stray distance (or exactly on its formation spot)
  // and has stopped.
  void MoveToTarget();
  // Sends `recruit`, still on its way, toward center_, or initiates it
  // once it is within the stray distance. Returns true while it is still on
  // its way. Not const although it writes no member: it orders the recruit.
  bool GuideRecruit(FootClass* recruit);
  // Gives every member the unit mission the line names, sending the ones far
  // from center_ back first. Never done.
  void RunDoMission();
  // Works out the team's center into center_ and the cell of the playing member
  // nearest target_ into closest_member_; both are Target{} when there is no
  // member to work them out from. On a "follow friendlies" line the center is
  // the nearest friendly object outside the team, and closest_member_ the first
  // member.
  void UpdateCenter();
  // Recruits for the type's member `type_index`, nearest the team's origin
  // waypoint (or its center) first.
  void Recruit(int type_index);
  // Returns true when `techno` is a member of this team.
  bool IsMember(const TechnoClass* techno) const;
  // Returns the first playing member with a weapon, or the first member when
  // there is none; nullptr only for an empty team.
  [[nodiscard]] FootClass* FindLeader() const;
  // Returns foot's index in the type's member list if `foot` may join: alive
  // and on the map, of the team's house, not in radio contact, on a mission a
  // team may interrupt, not in a team of equal or higher recruit priority,
  // armed with ammunition if it is an armed aircraft, and of a type the team
  // still needs. Returns std::nullopt if it may not.
  std::optional<int> JoinableTypeIndex(FootClass* foot) const;
  // Returns foot's index in the type's member list, or -1 when its type is
  // not listed.
  [[nodiscard]] int MemberTypeIndex(const FootClass* foot) const;

  // The type this team was made from: its member list, script and flags.
  TeamType* type_ = nullptr;

  // The house the team belongs to and recruits from.
  HouseClass* house_ = nullptr;

  // Starts the script whether or not the team is at full strength. Set by
  // ForceActive(), for reinforcements, which arrive complete.
  bool is_forced_active_ : 1 = false;

  // Set when the team first starts on its script, and never cleared. A team
  // that has been active and has lost all its members deletes itself; one
  // that never was keeps waiting for recruits.
  bool has_been_active_ : 1 = false;

  // True when the team has every member its type lists. A full strength team
  // does not recruit.
  bool is_full_strength_ : 1 = false;

  // True while the team is too weak to carry on with its script: below a
  // third of its strength for a reinforceable team, or not yet started for
  // the others. A moving team that drops under strength falls back to regroup
  // and recruit.
  bool is_under_strength_ : 1 = true;

  // Set when the team crosses the under-strength line in either direction;
  // while set, the members gather at center_ instead of following the script,
  // and the flag clears once Regroup() reports them all there.
  bool is_reforming_ : 1 = false;

  // Always false. The original's check for members lagging behind on a move
  // ran only while it was set, and nothing set it, so the check is gone. Kept
  // because saves hold it.
  bool is_lagging_ : 1 = false;

  // Set whenever a member joins or leaves; AI() recounts the strength flags
  // when it sees is_altered_ and clears both. The houses' production planning
  // reads just_altered_: it builds for a forming team only while the team has
  // not changed since its last AI().
  bool is_altered_ : 1 = true;
  bool just_altered_ : 1 = false;

  // True once the team is past forming and is working through its script.
  // The change from forming to moving usually needs the team to give its
  // members new orders.
  bool is_moving_ : 1 = false;

  // Set when the current script line is done; the next AI() moves on to the
  // next line, or deletes the team when there is none.
  bool advance_mission_ : 1 = true;

  // Set by a member that leaves the map. When the team, now empty, deletes
  // itself, it springs the logic triggers waiting for its type to leave.
  bool member_left_map_ : 1 = false;

  // Set by SuspendTeams(): the team does nothing until suspend_timer_ runs
  // out.
  bool is_suspended_ : 1 = false;

  // The team's center: the average position of the members that are playing
  // (or, following friendlies, the friendly being followed). Members farther
  // than the rules' stray distance from it are sent back. Target{} until it
  // has been worked out.
  ra::Target center_ = ra::Target{};

  // The cell of the playing member nearest the team's target_, where lagging
  // members regroup on the move. Target{} when there is none.
  ra::Target closest_member_ = ra::Target{};

  // What the current script line is after: an object to attack, or a cell to
  // move to. Target{} when the line has none.
  ra::Target mission_target_ = ra::Target{};
  // What the team is dealing with right now: mission_target_, or an attacker
  // that ReactToDamage() turned the team on. Reverts to mission_target_ once
  // cleared.
  ra::Target target_ = ra::Target{};

  // The number of members.
  int32_t size_ = 0;

  // The sum of the members' Risk() values, which pathfinding of a roundabout
  // team weighs instead of a single member's.
  int32_t risk_ = 0;

  // The formation the last "change formation" line set, or FORMATION_NONE for
  // a loose grouping, as in the first game. Saved; nothing reads it back.
  FormationType formation_ = FORMATION_NONE;

  // Counts down a suspension (see is_suspended_).
  engine::platform::Countdown<game::FrameTickSource> suspend_timer_;

  // The instance of the type's trigger, attached to every member as it joins.
  // nullptr when the type has none.
  TriggerInstance* trigger_ = nullptr;

  // The script line the team is on, an index into the type's missions().
  // -1 before the first line, and while the team forms or regroups.
  int32_t current_mission_ = -1;

  // The time limit of the current line: set from the line's value, in tenths
  // of a minute, when the line starts. Only a guard line ends on it.
  engine::platform::Countdown<game::FrameTickSource> mission_timeout_;

  // The newest member, the head of the list through FootClass::Member.
  // nullptr when the team is empty.
  FootClass* first_member_ = nullptr;

  // How many members of each of the type's member types the team has, by
  // index into the type's members().
  uint8_t type_counts_[TeamType::kMaxMemberTypes] = {};
};

extern template void TeamInstance::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void TeamInstance::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_AI_TEAM_H_
