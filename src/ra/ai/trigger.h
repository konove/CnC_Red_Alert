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

// TriggerInstance, a scenario trigger in play: the live instance of a
// TriggerType, with the state its events keep between checks and what it is
// attached to.

#ifndef CNC_RED_ALERT_RA_AI_TRIGGER_H_
#define CNC_RED_ALERT_RA_AI_TRIGGER_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "absl/base/attributes.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/core/object_heap.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/core/defines.h"
#include "ra/objects/object.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

// A trigger in play. Each TriggerType the scenario defines has one, made by
// FindOrMakeTrigger() when the scenario loads or the trigger is first attached;
// objects, cells and the trigger lists point at it. Lives in the trigger
// heap (TheObjectHeaps().trigger()), so it is made with base::NewPooled() and
// destroyed with base::DeletePooled() or by Spring().
//
// Example:
//   TriggerInstance* trigger = FindOrMakeTrigger(trigger_type);
//   if (trigger != nullptr && trigger->Spring(TriggerEventType::kTime)) {
//     // The trigger went off and is gone; do not use `trigger` again.
//   }
class TriggerInstance {
 public:
  // Always RTTI_TRIGGER.
  RTTIType rtti_;
  // The trigger's slot in the trigger heap; -1 once destroyed.
  int32_t ID;

  // What the trigger does and when. nullptr only in the shell
  // ObjectHeap::Load makes, until Serialize() fills it in.
  TriggerType* Class = nullptr;

  // What each of the type's two events remembers between checks: whether a
  // momentary event has happened, and the countdown of a time event.
  TriggerEventState Event1;
  TriggerEventState Event2;

  // Makes the trigger for `type` with both events armed. Returns through
  // operator new, which yields nullptr when the heap is full.
  explicit TriggerInstance(TriggerType* type ABSL_ATTRIBUTE_LIFETIME_BOUND);
  // Lifts the hold this trigger kept on its house's win, if its first action
  // is "allow win", and starts the pause before the win.
  ~TriggerInstance();
  TriggerInstance(const TriggerInstance&) = delete;
  TriggerInstance& operator=(const TriggerInstance&) = delete;
  TriggerInstance(TriggerInstance&&) = delete;
  TriggerInstance& operator=(TriggerInstance&&) = delete;

  // Frees every trigger, for a new scenario. The destructors do not run:
  // the houses whose win they would release are being cleared too.
  static void FreeAll();

  // Offers `event` to the trigger, set off by `object` (nullptr when none is
  // involved) at `cell` (Cell{} when none is). When the events count as
  // having happened under the type's event control, the trigger carries out
  // its actions under the type's action control; with linked events, only
  // the action of the event that happened. `forced` carries out the actions
  // whatever the events say (with linked events, only the first), at the cell
  // the trigger was last placed in instead of `cell`.
  //
  // A semi-persistent trigger lets go of `object` and `cell` each time it is
  // set off, and acts only once the last of them has set it off. Once an
  // action has been performed, a volatile or semi-persistent trigger is
  // deleted and a persistent one has its events armed again.
  //
  // Returns true when the trigger no longer exists, deleted by Spring() or
  // by one of its own actions; the caller must not touch it again, and a
  // caller walking a trigger list must look at the same index again, since
  // the trigger is gone from the list. Returns false otherwise, whether or
  // not the trigger went off.
  bool Spring(TriggerEventType event = TriggerEventType::kAny,
              ObjectClass* object = nullptr, ra::Cell cell = ra::Cell{},
              bool forced = false);
  // Called on every trigger when `target` is about to go away. A trigger
  // refers to nothing but its type, and its type is never detached from it:
  // Detach_This_From_All() deletes the triggers of a trigger type before it
  // calls this, which DCHECKs that it did. `all` is ignored.
  void Detach(Target target, bool all = true) const;

  // Saved-game support; defined in ioobj.cc.
  template <class Archive>
  void Serialize(Archive& ar);

  // Returns the trigger as a Target, the handle saves and detaching use.
  [[nodiscard]] Target AsTarget() const;
  // Returns the name of the trigger's type.
  [[nodiscard]] const char* Name() const { return Class->Name(); }

  // Takes a slot from the trigger heap and marks it active. Returns nullptr,
  // so that no constructor runs, when the heap is full.
  void* operator new(std::size_t size) noexcept;
  // Placement form, for constructing a trigger in a slot the heap has already
  // handed out (ObjectHeap::Load).
  void* operator new(std::size_t /*unused*/,
                     void* ptr ABSL_ATTRIBUTE_LIFETIME_BOUND) noexcept {
    return ptr;
  }
  // Marks the slot inactive and returns it to the trigger heap.
  void operator delete(void* pointer);

  // True while the trigger exists; operator delete clears it. Spring() reads
  // it after the actions run to find out whether one of them destroyed the
  // trigger.
  // operator new sets this before the constructor runs; the initializer
  // must agree with it.
  bool is_active_ : 1 = true;

  // How many objects and cells the trigger is attached to. Whatever attaches
  // it (the INI readers, ObjectClass::Attach_Trigger()) must count it here; a
  // semi-persistent trigger counts it down as each of them sets it off, and
  // goes off at zero.
  int32_t AttachCount = 0;

  // The cell the trigger was last attached to, for triggers that live in one
  // cell and need to know where: a forced spring acts here, and the "enters
  // zone" event compares the zone of this cell. Cell{} until a cell trigger
  // is read from the INI; ignored by every other trigger.
  ra::Cell Cell{};

 private:
  // Shell for ObjectHeap::Load: a fully initialized object with no
  // trigger type, filled in by Serialize().
  TriggerInstance();
  friend class game::ObjectHeap<TriggerInstance>;
};

// Returns the trigger made from `type`, making one when there is none
// yet. Returns nullptr when `type` is nullptr, or when there is no
// trigger yet and the trigger heap is full.
TriggerInstance* FindOrMakeTrigger(TriggerType* type);

// Removes `trigger` from `triggers`, a list the AI walks with `cursor` as its
// index, and steps `cursor` back when the removal moves the trigger it points
// at down a slot, so the walk goes on with the trigger after it. Does nothing
// if `trigger` is not in the list.
void EraseTrigger(std::vector<TriggerInstance*>& triggers, int& cursor,
                  const TriggerInstance* trigger);

extern template void TriggerInstance::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void TriggerInstance::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_AI_TRIGGER_H_
