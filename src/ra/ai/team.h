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
#include "ra/ai/team_type.h"
#include "ra/core/defines.h"
#include "ra/objects/abstract.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

// Units are only allowed to stray a certain distance away from their team.
// When they exceed this distance, some sort of fixup must be done.
#define STRAY_DISTANCE 2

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
  // The type this team was made from: its member list, script and flags.
  TeamType* Class = nullptr;

  // The house the team belongs to and recruits from.
  HouseClass* House = nullptr;

  // Starts the script whether or not the team is at full strength. Set by
  // ForceActive(), for reinforcements, which arrive complete.
  bool IsForcedActive : 1 = false;

  // Set when the team first starts on its script, and never cleared. A team
  // that has been active and has lost all its members deletes itself; one
  // that never was keeps waiting for recruits.
  bool IsHasBeen : 1 = false;

  // True when the team has every member its type lists. A full strength team
  // does not recruit.
  bool IsFullStrength : 1 = false;

  // True while the team is too weak to carry on with its script: below a
  // third of its strength for a reinforceable team, or not yet started for
  // the others. A moving team that drops under strength falls back to regroup
  // and recruit.
  bool IsUnderStrength : 1 = true;

  // Set when the team crosses the under-strength line in either direction;
  // while set, the members gather at Zone instead of following the script,
  // and the flag clears once Regroup() reports them all there.
  bool IsReforming : 1 = false;

  // WaitForLaggingMembers() acts only while this is set, but nothing ever sets
  // it, as in the original game, so the lagging check never runs. Saved.
  bool IsLagging : 1 = false;

  // Set whenever a member joins or leaves; AI() recounts the strength flags
  // when it sees IsAltered and clears both. The houses' production planning
  // reads JustAltered: it builds for a forming team only while the team has
  // not changed since its last AI().
  bool IsAltered : 1 = true;
  bool JustAltered : 1 = false;

  // True once the team is past forming and is working through its script.
  // The change from forming to moving usually needs the team to give its
  // members new orders.
  bool IsMoving : 1 = false;

  // Set when the current script line is done; the next AI() moves on to the
  // next line, or deletes the team when there is none.
  bool IsNextMission : 1 = true;

  // Set by a member that leaves the map. When the team, now empty, deletes
  // itself, it springs the logic triggers waiting for its type to leave.
  bool IsLeaveMap : 1 = false;

  // Set by SuspendTeams(): the team does nothing until SuspendTimer runs
  // out.
  bool Suspended : 1 = false;

  // The team's center: the average position of the members that are playing
  // (or, following friendlies, the friendly being followed). Members farther
  // than the rules' stray distance from it are sent back. Target{} until it
  // has been worked out.
  ra::Target Zone = ra::Target{};

  // The cell of the playing member nearest the team's Target, where lagging
  // members regroup on the move. Target{} when there is none.
  ra::Target ClosestMember = ra::Target{};

  // What the current script line is after: an object to attack, or a cell to
  // move to. Target{} when the line has none.
  ra::Target MissionTarget = ra::Target{};
  // What the team is dealing with right now: MissionTarget, or an attacker
  // that ReactToDamage() turned the team on. Reverts to MissionTarget once
  // cleared.
  ra::Target Target = ra::Target{};

  // The number of members.
  int32_t Total = 0;

  // The sum of the members' Risk() values, which pathfinding of a roundabout
  // team weighs instead of a single member's.
  int32_t Risk = 0;

  // The formation the last "change formation" line set, or FORMATION_NONE for
  // a loose grouping, as in the first game. Saved; nothing reads it back.
  FormationType Formation = FORMATION_NONE;

  // Counts down a suspension (see Suspended).
  engine::platform::Countdown<game::FrameTickSource> SuspendTimer;

  // The instance of the type's trigger, attached to every member as it joins.
  // nullptr when the type has none.
  TriggerInstance* Trigger = nullptr;

  // Makes a team of `type` for `owner`, or for the type's house when `owner`
  // is nullptr. The team starts at the type's origin waypoint, if it has one,
  // with an instance of the type's trigger. Returns through operator new,
  // which yields nullptr when the team heap is full.
  explicit TeamInstance(
      TeamType* type ABSL_ATTRIBUTE_LIFETIME_BOUND,
      HouseClass* owner ABSL_ATTRIBUTE_LIFETIME_BOUND = nullptr);
  // Lets go of every member (in a running game) and deletes the team's
  // trigger instance if no object holds it any more: only player
  // reinforcements that broke off the team keep it alive.
  ~TeamInstance() override;
  TeamInstance(const TeamInstance&) = delete;
  TeamInstance& operator=(const TeamInstance&) = delete;
  TeamInstance(TeamInstance&&) = delete;
  TeamInstance& operator=(TeamInstance&&) = delete;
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

  // Returns true when the team has no members.
  [[nodiscard]] bool IsEmpty() const {
    return first_member_ == static_cast<void*>(nullptr);
  }
  // Returns true when every member has entered the map (is "locked" to it),
  // which tells a team made off the map from one already in play.
  // TODO: walks FootClass::Next, the cell or cargo chain, instead of
  // first_member_, as the original did, so it looks at the first member and
  // whatever shares its cell rather than at the team.
  [[nodiscard]] bool HasEnteredMap() const;
  // Starts the team on its script at its next AI(), at whatever strength.
  void ForceActive() {
    IsForcedActive = true;
    IsUnderStrength = false;
  }
  // Takes `foot` out of the team, if it is a member: it loses the team's
  // trigger (unless it is the player's), its suspended orders and its link,
  // and goes idle. When no initiated member is left, the first remaining one
  // becomes initiated and the center is worked out again around it.
  // `typeindex` is foot's index in the type's member list, or -1 to look it
  // up. Always returns true.
  bool Remove(FootClass* foot, int typeindex = -1);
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
  void ReactToDamage(FootClass* obj, game::ResultType result,
                     TechnoClass* attacker);
  // Adds `foot` to the team if JoinableTypeIndex() allows it, taking it from
  // its old team first. The first member is initiated at once; later ones must
  // reach the team before they take part. Returns whether it was added.
  bool Add(FootClass* foot);
  // Returns foot's index in the type's member list if `foot` may join: alive
  // and on the map, of the team's house, not in radio contact, on a mission a
  // team may interrupt, not in a team of equal or higher recruit priority,
  // armed with ammunition if it is an armed aircraft, and of a type the team
  // still needs. Returns std::nullopt if it may not.
  std::optional<int> JoinableTypeIndex(FootClass* foot) const;
  // Makes `new_target` the target of the current script line. Members
  // heading for or aiming at the old mission target are put on guard and
  // lose it. The team's Target follows unless it is dealing with something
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
  // The script line the team is on, an index into the type's missions().
  // -1 before the first line, and while the team forms or regroups.
  int32_t current_mission_ = -1;

  // The time limit of the current line: set from the line's value, in tenths
  // of a minute, when the line starts. Only a guard line ends on it.
  engine::platform::Countdown<game::FrameTickSource> mission_timeout_;

  // The script lines, one function each. Each orders the members for the
  // current line and sets IsNextMission once the line is done. Each returns
  // 1, which nothing reads; the original meant it as the delay before the
  // team's next turn.

  // Sets the formation the line names: each member's group, offset and
  // speed. Done at once.
  int RunFormationMission();
  // Has the leader pick a target of the line's quarry type, when the team
  // has no mission target, and attacks it. Done when there is nothing left
  // to attack.
  int RunAttackMission();
  // Spies on (or, for a chrono tank team, teleports to) the building at the
  // line's waypoint, or attacks the mission target when it is not a cell.
  int RunSpyMission();
  // Follows the nearest friendly object that is not in the team. Never done.
  int RunFollowMission();
  // Jumps to the script line the line names. Done at once.
  int RunLoopMission();
  // Puts every member onto the team's transport, one at a time. Done when no
  // member is left to board, or at once when there is no transport.
  int RunLoadMission();
  // Unloads the transports, lays mines and sets off MAD tanks. A loaner
  // transport with nothing left aboard leaves the team and the map.
  int RunUnloadMission();
  // Puts every member under the Iron Curtain. Done at once.
  int RunInvulnerableMission();
  // Sets the scenario global the line names. Done at once.
  int RunSetGlobalMission();
  // Moves to the line's waypoint, now and then stopping to attack the
  // biggest threat in range.
  int RunPatrolMission();
  // Deploys the MCVs and lays mines.
  int RunDeployMission();

  // Gathers the members at Zone: sends the far ones back and puts the rest on
  // guard. Returns true when every playing member is there (or in a
  // formation, which always counts as there).
  bool Regroup();
  // Attacks the team's Target: an object in a targeted cell becomes the
  // target, and an empty cell that is not a bridge ends the line unless an
  // aircraft leads the team. Spies capture, chrono tanks on a spy line
  // teleport, and the others attack. Ends the line when there is no target.
  void AttackTarget();
  // Moves the members to the team's Target. Ends the line once every playing
  // member is within the stray distance (or exactly on its formation spot)
  // and has stopped.
  void MoveToTarget();
  // Sends `recruit`, still on its way, toward Zone, or initiates it
  // once it is within the stray distance. Returns true while it is still on
  // its way.
  bool GuideRecruit(FootClass* recruit);
  // Gives every member the unit mission the line names, sending the ones far
  // from Zone back first. Never done.
  void RunDoMission();
  // Works out the team's center into Zone and the cell of the playing member
  // nearest Target into ClosestMember; both are Target{} when there is no
  // member to work them out from. On a "follow friendlies" line the center is
  // the nearest friendly object outside the team, and ClosestMember the first
  // member.
  void UpdateCenter();
  // Recruits for the type's member `type_index`, nearest the team's origin
  // waypoint (or its center) first. Returns how many objects joined, not
  // counting a transport's passengers.
  int Recruit(int type_index);
  // Returns true when `techno` is a member of this team.
  bool IsMember(const TechnoClass* techno) const;
  // Holds the team while members fall behind: sends the stragglers to
  // ClosestMember and puts the rest on guard. Returns whether any member is
  // behind. Never acts, since nothing sets IsLagging.
  bool WaitForLaggingMembers();
  // Returns the first playing member with a weapon, or the first member when
  // there is none; nullptr only for an empty team.
  [[nodiscard]] FootClass* FindLeader() const;

  // The newest member, the head of the list through FootClass::Member.
  // nullptr when the team is empty.
  FootClass* first_member_ = nullptr;

  // How many members of each of the type's member types the team has, by
  // index into the type's members().
  uint8_t type_counts_[TeamType::kMaxMemberTypes] = {};

  // Shell for ObjectHeap::Load; Serialize() supplies every value.
  TeamInstance() = default;
  friend class game::ObjectHeap<TeamInstance>;
};

extern template void TeamInstance::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void TeamInstance::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_AI_TEAM_H_
