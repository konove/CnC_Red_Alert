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

// TriggerInstance: making, springing and destroying the triggers in play.

#include "ra/ai/trigger.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "absl/log/check.h"
#include "base/algorithm.h"
#include "base/pooled.h"
#include "base/types.h"
#include "engine/platform/timer.h"
#include "game/core/object_heap.h"
#include "ra/ai/trigger_action.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/target.h"
#include "ra/map/world.h"
#include "ra/objects/cell.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"
#include "ra/objects/tracker.h"
#include "ra/startup/game_state.h"

namespace ra {

TriggerInstance::TriggerInstance(TriggerType* type)
    : rtti_(RTTI_TRIGGER),
      ID(TheObjectHeaps().trigger().SlotIndexOf(this)),
      Class(type) {
  Class->event1.Reset(Event1);
  Class->event2.Reset(Event2);
}

TriggerInstance::TriggerInstance()
    : rtti_(RTTI_TRIGGER), ID(TheObjectHeaps().trigger().SlotIndexOf(this)) {}

TriggerInstance::~TriggerInstance() {
  // Fill_In_Data() counts each trigger type with an "allow win" action
  // against its house's win (Blockage); a trigger going away releases its
  // count, and BorrowedTime holds the win back four more seconds for effect.
  // Outside a running game (the editor deleting a trigger) there is no win to
  // hold back, and the shell Load makes has no type yet.
  // TODO: Fill_In_Data() also counts a type whose second action is "allow win"
  // (unless the action control is "only"), but only the first action is
  // checked here, so such a trigger blocks its house's win forever.
  if (TheGameState().active() && Class != nullptr &&
      Class->house != HOUSE_NONE &&
      Class->action1->type() == TriggerActionType::kAllowWin) {
    if (HouseClass::As_Pointer(Class->house)->Blockage) {
      HouseClass::As_Pointer(Class->house)->Blockage--;
    }
    HouseClass::As_Pointer(Class->house)
        ->BorrowedTime.Set(int64_t{kTicksPerSecond} * 4);
  }
  // Marks the slot as no longer holding a trigger, for the heap checks.
  ID = -1;
}

void TriggerInstance::FreeAll() { TheObjectHeaps().trigger().FreeAll(); }

bool TriggerInstance::Spring(TriggerEventType event, ObjectClass* object,
                             ra::Cell cell, bool forced) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().trigger(), this);

  const bool event1_happened =
      Class->event1.HasHappened(Event1, event, Class->house, object, forced);
  bool event2_happened = false;
  bool events_happened = false;

  // A forced spring comes from another trigger's action, which has no cell
  // to give, so the trigger acts at the cell it was placed in.
  if (forced) {
    cell = Cell;
  } else {
    // The event control decides whether the trigger needs its first event,
    // both events, or either of them.
    switch (Class->event_control) {
      case MULTI_ONLY:
        events_happened = event1_happened;
        break;

      case MULTI_AND:
        event2_happened = Class->event2.HasHappened(Event2, event, Class->house,
                                                    object, forced);
        events_happened = event1_happened && event2_happened;
        break;

      case MULTI_LINKED:
      case MULTI_OR:
        event2_happened = Class->event2.HasHappened(Event2, event, Class->house,
                                                    object, forced);
        events_happened = event1_happened || event2_happened;
        break;
      default:
        break;
    }
  }

  // See if the trigger is sprung with a qualifying event.
  if (events_happened || forced) {
    // A semi-persistent trigger only acts once every object and cell it is
    // attached to has set it off.
    if (Class->persistence == TriggerType::SEMIPERSISTANT) {
      // Let go of whatever set it off, so that one cannot set it off again,
      // and count one attachment fewer. Cell{} (index 0) is the "no cell"
      // the callers pass.
      if (object) {
        object->Trigger = nullptr;
      }
      if (cell.index() != 0) {
        TheMap().at(cell).Trigger = nullptr;
      }

      // While other attachments have yet to set it off, wait for them. The
      // last one makes it act, and the deletion below then removes it.
      AttachCount--;
      if (AttachCount > 0) {
        return false;
      }
    }

    // With linked events each event has its own action: perform the action
    // of each event that happened (a forced spring counts as the first).
    // Otherwise the action control decides whether one action or both run.
    // `performed` is whether any action reports that it was carried out.
    bool performed = false;
    const TriggerActionContext context{.house = Class->house,
                                       .object = object,
                                       .trigger_id = ID,
                                       .cell = cell};
    if (Class->event_control == MULTI_LINKED) {
      if (event1_happened || forced) {
        performed |= Class->action1->Perform(context);
      }
      if (event2_happened && !forced) {
        performed |= Class->action2->Perform(context);
      }
    } else {
      switch (Class->action_control) {
        case MULTI_ONLY:
          performed |= Class->action1->Perform(context);
          break;

        case MultiStyle::MULTI_OR:
        case MultiStyle::MULTI_LINKED:
        default:
        case MULTI_AND:
          performed |= Class->action1->Perform(context);
          performed |= Class->action2->Perform(context);
          break;
      }
    }
    // An action may have destroyed this trigger (TriggerActionType::
    // kDestroyTrigger on its own type). The heap slot outlives the object,
    // so is_active_, which operator delete cleared, can still be read.
    // TODO: The second action is still read through `Class` and performed
    // after the first has destroyed the trigger, and if it then makes a
    // trigger (kForceTrigger) that new trigger takes this freed slot, so
    // is_active_ reads true and the code below treats it as this one.
    if (!is_active_) {
      return true;
    }

    // If at least one action was performed, the trigger has done its job: a
    // volatile one is removed from the game, and so is a semi-persistent one,
    // whose count is at zero by now.
    if (performed) {
      if (Class->persistence == TriggerType::VOLATILE ||
          (Class->persistence == TriggerType::SEMIPERSISTANT &&
           AttachCount <= 1)) {
        Detach_This_From_All(AsTarget(), true);
        delete this;
        return true;
      }
      // A persistent trigger stays: arm its events again so that they can
      // repeat.
      Class->event1.Reset(Event1);
      Class->event2.Reset(Event2);
    }
  }

  return false;
}

void* TriggerInstance::operator new(std::size_t /*unused*/) noexcept {
  void* slot = TheObjectHeaps().trigger().Allocate();
  if (slot) {
    static_cast<TriggerInstance*>(slot)->is_active_ = true;
  }

  return slot;
}

void TriggerInstance::operator delete(void* pointer) {
  if (pointer) {
    static_cast<TriggerInstance*>(pointer)->is_active_ = false;
  }
  TheObjectHeaps().trigger().Free(static_cast<TriggerInstance*>(pointer));
}

Target TriggerInstance::AsTarget() const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().trigger(), this);

  return Target::Make(RTTI_TRIGGER, ID);
}

TriggerInstance* FindOrMakeTrigger(TriggerType* type) {
  if (!type) {
    return nullptr;
  }

  for (int index = 0; index < TheObjectHeaps().trigger().Count(); index++) {
    if (type == TheObjectHeaps().trigger().ActiveAt(index)->Class) {
      return TheObjectHeaps().trigger().ActiveAt(index);
    }
  }

  // No trigger was found, so make one.
  return base::NewPooled<TriggerInstance>(type);
}

void EraseTrigger(std::vector<TriggerInstance*>& triggers, int& cursor,
                  const TriggerInstance* trigger) {
  const base::ssize index = base::IndexOf(triggers, trigger);
  if (index < 0) {
    return;
  }
  triggers.erase(triggers.begin() + index);
  // The trigger being sprung may be the one removed (a volatile trigger
  // deletes itself) or another one (TriggerActionType::kDestroyTrigger); only
  // a removal at or before the cursor shifts what it points at.
  if (index <= cursor) {
    cursor--;
  }
}

void TriggerInstance::Detach(Target target, bool /*unused*/) const {
  if (target.kind() == RTTI_TRIGGERTYPE) {
    DCHECK(Class != target.AsTriggerType());
  }
}

}  // namespace ra
