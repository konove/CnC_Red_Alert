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

// The trigger type: a scenario's description of one trigger - the events that
// spring it, the actions it then performs, the house it belongs to and how
// long it lives. TriggerInstance (trigger.h) is the live instance that objects,
// cells and houses attach to. The scenario editor's dialog for a trigger type
// lives here too.

#ifndef CNC_RED_ALERT_RA_AI_TRIGGER_TYPE_H_
#define CNC_RED_ALERT_RA_AI_TRIGGER_TYPE_H_

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "absl/base/attributes.h"
#include "engine/file/ini_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "ra/ai/trigger_action.h"
#include "ra/ai/trigger_event.h"
#include "ra/core/defines.h"
#include "ra/objects/object.h"
#include "ra/objects/type.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

// How a trigger type's second event or action relates to its first. Scenario
// INI files and saved games store the number, so the order is fixed.
enum class MultiStyle {
  kOnly,   // Only the first event or action counts.
  kAnd,    // Both events must occur; both actions are performed.
  kOr,     // Events only: either event springs the trigger.
  kLinked  // Events only: either event springs the trigger, and each
           // performs just its own action (event 1 -> action 1, event 2
           // -> action 2).
};

// One trigger of a scenario, as its INI file describes it. Trigger types live
// in the trigger type heap (TheObjectHeaps().trigger_type()): create one with
// base::NewPooled<TriggerType>() and destroy it with base::DeletePooled().
// The name (IniName) is at most four characters in the editor and is how the
// scenario's objects and cells name the trigger they carry.
class TriggerType : public AbstractTypeClass {
 public:
  // Whether a trigger of this type survives going off. Scenario INI files and
  // saved games store the number.
  enum class Persistence {
    // The trigger destroys itself as soon as it has gone off, detaching from
    // everything it is attached to.
    kVolatile = 0,
    // The trigger counts the objects it is attached to and springs only once
    // every one of them has set it off; then it destroys itself.
    kSemiPersistent = 1,
    // The trigger never goes away and springs every time its events occur.
    kPersistent = 2
  };

  // The INI section the trigger types are stored in.
  static constexpr std::string_view kIniSection = "Trigs";

  TriggerType();
  TriggerType(const TriggerType&) = delete;
  TriggerType& operator=(const TriggerType&) = delete;
  TriggerType(TriggerType&&) = delete;
  TriggerType& operator=(TriggerType&&) = delete;
  ~TriggerType() override;

  // Takes a slot from the trigger type heap; returns nullptr when it is full.
  // noexcept is what makes `new` test for that instead of constructing at
  // null.
  void* operator new(std::size_t /*unused*/) noexcept;
  void* operator new(std::size_t /*unused*/,
                     void* memory ABSL_ATTRIBUTE_LIFETIME_BOUND) noexcept {
    return memory;
  }
  // Returns the slot to the trigger type heap.
  void operator delete(void* memory);

  // Destroys every trigger type, in preparation for a new scenario.
  static void DestroyAll();

  // Creates a trigger type for every entry of the [Trigs] section of `ini`.
  // Team types must be loaded first: the events and actions look their teams
  // up as they are read. An action may refer to a trigger type that comes
  // later in the section. The objects, cells and houses that carry a trigger
  // find its type by name afterwards, so this runs before their sections are
  // read.
  static void ReadIni(const engine::file::IniFile& ini);

  // Replaces the [Trigs] section of `ini` with one entry per trigger type, and
  // clears the [Triggers] section the pre-Red Alert format used.
  static void WriteIni(engine::file::IniFile& ini);

  // Names the trigger type `name` and sets it from the INI value `entry`:
  //   persistence,house,event control,action control,event 1,event 2,
  //   action 1,action 2
  // with each event and action a comma separated group of its own (see
  // TriggerEvent::ReadIni() and ReadTriggerActionRecord()). The first four are
  // enum numbers; a missing or unreadable one reads as 0. The team types and
  // trigger types its actions refer to must exist already.
  void ReadIniEntry(std::string_view name, std::string_view entry);

  // Returns the INI value ReadIniEntry() reads.
  [[nodiscard]] std::string ToIniEntry() const;

  // Saved-game support; defined in ioobj.cc.
  template <class Archive>
  void Serialize(Archive& ar);

  // Drops the references this trigger type's events and actions hold to the
  // team type or trigger type `target`, which is being destroyed.
  void Detach(Target target);

  // Returns what triggers of this type can be attached to: the union of what
  // its events allow, the second event counting only when it is in use.
  [[nodiscard]] TriggerAttachment AttachesTo() const;

  // Returns the trigger type named `name`, ignoring case, or nullptr when
  // there is none or `name` is empty.
  static TriggerType* FromName(std::string_view name);

  // Runs the scenario editor's dialog on this trigger type. Returns true when
  // the user confirmed, with the dialog's values stored in the object; false
  // when the user cancelled, leaving it as it was apart from an unset house,
  // which becomes HOUSE_GOOD either way.
  bool Edit();

  // Returns a one-line summary for the editor's trigger list: name, house,
  // persistence, event and action control marks, and the first event with its
  // value. An empty string in builds without the cheat keys or the scenario
  // editor.
  [[nodiscard]] std::string Description() const;

  // Draws Description() as a list box entry in the box at (`x`, `y`) of
  // `width` by `height` pixels, highlighted when `selected`. The entry's
  // `index` in the list is not used. Draws nothing in builds without the cheat
  // keys or the scenario editor.
  void Draw_It(PixelView& view, int index, int x, int y, int width, int height,
               bool selected, FontType font, TextPrintType flags) const;

  // The accessors below are documented at the data members.
  [[nodiscard]] bool is_active() const { return is_active_; }
  [[nodiscard]] Persistence persistence() const { return persistence_; }
  void set_persistence(const Persistence value) { persistence_ = value; }
  [[nodiscard]] HousesType house() const { return house_; }
  void set_house(const HousesType value) { house_ = value; }

  [[nodiscard]] const TriggerEvent& event1() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event1_;
  }
  TriggerEvent& mutable_event1() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event1_;
  }
  [[nodiscard]] const TriggerEvent& event2() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event2_;
  }
  TriggerEvent& mutable_event2() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return event2_;
  }
  [[nodiscard]] MultiStyle event_control() const { return event_control_; }
  void set_event_control(const MultiStyle value) { event_control_ = value; }

  [[nodiscard]] const TriggerAction& action1() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *action1_;
  }
  TriggerAction& mutable_action1() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *action1_;
  }
  [[nodiscard]] const TriggerAction& action2() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *action2_;
  }
  TriggerAction& mutable_action2() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *action2_;
  }
  // Replace the action with the one `record` describes, which also destroys
  // the action the getters returned.
  void set_action1(const TriggerActionRecord& record) {
    action1_ = MakeTriggerAction(record);
  }
  void set_action2(const TriggerActionRecord& record) {
    action2_ = MakeTriggerAction(record);
  }
  [[nodiscard]] MultiStyle action_control() const { return action_control_; }
  void set_action_control(const MultiStyle value) { action_control_ = value; }

 private:
  // True while the object occupies its heap slot. operator new sets this
  // before the constructor runs; the initializer must agree with it.
  bool is_active_ : 1 = true;

  Persistence persistence_ = Persistence::kVolatile;

  // The house the trigger belongs to: the one its house events are about and
  // the one its actions affect when they name no house of their own.
  HousesType house_ = HOUSE_SPAIN;

  // The events that spring the trigger. event2_ only counts when
  // event_control_ is not kOnly.
  TriggerEvent event1_;
  TriggerEvent event2_;
  MultiStyle event_control_ = MultiStyle::kOnly;

  // The actions performed when the trigger springs; never null. action2_ is
  // only performed when action_control_ is kAnd or event_control_ is kLinked.
  std::unique_ptr<TriggerAction> action1_ = MakeTriggerAction({});
  std::unique_ptr<TriggerAction> action2_ = MakeTriggerAction({});
  MultiStyle action_control_ = MultiStyle::kOnly;  // kOnly or kAnd.
};

extern template void TriggerType::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void TriggerType::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_AI_TRIGGER_TYPE_H_
