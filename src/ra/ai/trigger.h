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
#include <vector>

#include "absl/base/attributes.h"
#include "game/core/object_heap.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/core/defines.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

class ObjectClass;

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
  // Makes the trigger for `type` with both events armed. Returns through
  // operator new, which yields nullptr when the heap is full.
  explicit TriggerInstance(TriggerType* type ABSL_ATTRIBUTE_LIFETIME_BOUND);
  TriggerInstance(const TriggerInstance&) = delete;
  TriggerInstance& operator=(const TriggerInstance&) = delete;
  TriggerInstance(TriggerInstance&&) = delete;
  TriggerInstance& operator=(TriggerInstance&&) = delete;
  // Lifts the hold this trigger kept on its house's win, if its first action
  // is "allow win", and starts the pause before the win.
  ~TriggerInstance();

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
  // by one of its own actions; the caller must not touch it again. It is gone
  // from the world's trigger lists too: EraseTrigger() steps back the cursor
  // of a walk over the map or logic triggers, and a walk with an index of its
  // own must step back itself. Returns false otherwise, whether or not the
  // trigger went off.
  bool Spring(TriggerEventType event = TriggerEventType::kAny,
              ObjectClass* object = nullptr, ra::Cell cell = ra::Cell{},
              bool forced = false);

  // Saved-game support; defined in ioobj.cc.
  template <class Archive>
  void Serialize(Archive& ar);

  // Returns the trigger as a Target, the handle saves and detaching use.
  [[nodiscard]] Target AsTarget() const;
  // Returns the name of the trigger's type.
  [[nodiscard]] const char* Name() const { return type_->Name(); }

  // What the trigger does and when. nullptr only in the shell
  // ObjectHeap::Load makes, until Serialize() fills it in.
  [[nodiscard]] TriggerType* type() const { return type_; }

  // What each of the type's two events remembers between checks: whether a
  // momentary event has happened, and the countdown of a time event.
  [[nodiscard]] const TriggerEventState& event1_state() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event1_state_;
  }
  TriggerEventState& mutable_event1_state() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event1_state_;
  }
  [[nodiscard]] const TriggerEventState& event2_state() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event2_state_;
  }
  TriggerEventState& mutable_event2_state() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event2_state_;
  }
  // Arms the first or second event again, as Spring() does once a persistent
  // trigger has acted: a momentary event is forgotten and a time event's
  // countdown starts over.
  void RearmEvent1();
  void RearmEvent2();

  // How many objects and cells the trigger is attached to.
  [[nodiscard]] int32_t attach_count() const { return attach_count_; }
  // Counts one more or one fewer object or cell the trigger is attached to.
  // Whatever attaches the trigger (the INI readers,
  // ObjectClass::Attach_Trigger()) must count it here.
  void AddAttachment() { attach_count_++; }
  void RemoveAttachment() { attach_count_--; }

  // The cell the trigger was last attached to; see cell_.
  [[nodiscard]] ra::Cell cell() const { return cell_; }
  void set_cell(ra::Cell cell) { cell_ = cell; }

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

 private:
  friend class game::ObjectHeap<TriggerInstance>;

  // Shell for ObjectHeap::Load: a fully initialized object with no
  // trigger type, filled in by Serialize().
  TriggerInstance();

  // Always RTTI_TRIGGER.
  RTTIType rtti_;
  // The trigger's slot in the trigger heap; -1 once destroyed.
  int32_t ID;

  TriggerType* type_ = nullptr;

  TriggerEventState event1_state_;
  TriggerEventState event2_state_;

  // True while the trigger exists; operator delete clears it. Spring() reads
  // it after the actions run to find out whether one of them destroyed the
  // trigger.
  // operator new sets this before the constructor runs; the initializer
  // must agree with it.
  bool is_active_ : 1 = true;

  // A semi-persistent trigger counts this down as each attachment sets it
  // off, and goes off at zero.
  int32_t attach_count_ = 0;

  // The cell the trigger was last attached to, for triggers that live in one
  // cell and need to know where: a forced spring acts here, and the "enters
  // zone" event compares the zone of this cell. Cell{} until a cell trigger
  // is read from the INI; ignored by every other trigger.
  ra::Cell cell_{};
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
