// GadgetList, the gadgets a dialog or the map screen offers input to.

#ifndef CNC_RED_ALERT_GAME_UI_GADGET_LIST_H_
#define CNC_RED_ALERT_GAME_UI_GADGET_LIST_H_

#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/functional/any_invocable.h"
#include "base/types.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"

namespace game {

class Control;

// The gadgets of one dialog, in the order they are offered input and drawn.
// The list does not own them: a gadget is usually a local next to the list, and
// either may be destroyed first.
//
// A gadget is in one list at most. Adding it to a list takes it out of the one
// it was in, so a gadget two dialogs share is handed over by adding it. The
// gadget keeps its keyboard focus on the way, and takes it from the gadget of
// its new list that had it. The parts of a composite gadget (a list box's
// scroll gadgets, a drop list's button and dropped list) do not: their owner
// takes them out with Remove(), so adding a list box again lets go of a scroll
// thumb that is being dragged.
//
// Input() gives an event to the first gadget that takes it, so the order is
// part of a dialog's behavior where gadgets overlap.
//
// Example:
//   game::GadgetList commands;
//   commands.Add(ok_button);
//   commands.Add(cancel_button);
//   while (process) {
//     const auto input = commands.Input(view);
//     ...
//   }
class GadgetList {
 public:
  GadgetList() = default;
  // Not copyable or movable: its gadgets point back at it.
  GadgetList(const GadgetList&) = delete;
  GadgetList& operator=(const GadgetList&) = delete;
  GadgetList(GadgetList&&) = delete;
  GadgetList& operator=(GadgetList&&) = delete;
  // Empties the list as Clear() does.
  ~GadgetList();

  // Adds `gadget` at the end, where it is offered input last.
  void Add(Gadget& gadget);
  // Adds `gadget` at the front, where it is offered input first.
  void AddFront(Gadget& gadget);
  // Adds `gadget` right behind `predecessor`, which has to be in this list.
  // Does nothing when the two are the same gadget.
  void AddAfter(Gadget& gadget, const Gadget& predecessor);

  // Takes `gadget` out and drops its keyboard focus and its hold on the mouse
  // (a sticky gadget being pressed), and those of its parts. Does nothing when
  // it is not in this list.
  void Remove(Gadget& gadget);

  // Takes every gadget out. Unlike Remove() this keeps the focus where it is,
  // so a dialog that builds its list again on every redraw does not take the
  // focus from the edit field being typed in.
  void Clear();

  // Reads one input event, if any, offers it to the gadgets and redraws them on
  // `view`. Returns the event. When a gadget acted on it, its key is what the
  // gadget left there (its ButtonKey(), or KN_NONE) and it is no longer a
  // click, so a click still in the event is one no gadget took. The event
  // keeps the click's position either way.
  //
  // The first call after another list had its turn draws every gadget and
  // drops the focus and the hold on the mouse, both this list's and that
  // list's: a button pressed when a dialog opened over it must not hold the
  // mouse when its list gets the input back.
  engine::window::InputEvent Input(PixelView& view);
  // What Input() hands every key it reads, before any gadget sees it.
  using KeyHook = absl::AnyInvocable<void(engine::window::KeyNumber key)>;
  // Sets the hook every list's Input() calls (the games save a screenshot on
  // K this way), replacing the one set before. An empty hook, the default,
  // does nothing.
  static void SetKeyHook(KeyHook hook);
  // Makes the next Input(), of whichever list, report KN_ESC without reading
  // anything, once: how code that runs inside a dialog's input loop (WOL,
  // whose server answered before the player did) takes that dialog down. Ask
  // only while such a loop runs, since the request waits for the next Input()
  // wherever it is.
  static void RequestCancel();
  // Takes back a cancel requested and not yet reported, and returns whether
  // there was one: for a loop that waits without reading input.
  static bool TakeCancelRequest();

  // Draws every gadget on `view`; with `forced` false only those flagged to
  // be redrawn.
  void DrawAll(PixelView& view, bool forced = true);

  // Makes the next Input() draw every gadget. Like a change of list it also
  // drops the focus and the hold on the mouse.
  void FlagToRedraw();

  // Returns whether any gadget is flagged to be redrawn.
  [[nodiscard]] bool IsToRedraw() const;

  // Returns whether the last Input() drew any of the gadgets, which a caller
  // that draws them to a hidden page has to show.
  [[nodiscard]] bool DrewInLastInput() const { return drew_in_input_; }

  // Returns the first gadget whose id() is `id`, or nullptr when there is
  // none, when it is no Control or when `id` is 0, which is no ID.
  [[nodiscard]] Control* Extract(int id) const;

  // Returns the gadget that has the focus or holds the mouse, or nullptr when
  // none does.
  [[nodiscard]] Gadget* FocusedGadget() const;
  [[nodiscard]] Gadget* MouseHolder() const;

  [[nodiscard]] bool empty() const { return gadgets_.empty(); }
  [[nodiscard]] std::span<Gadget* const> gadgets() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return gadgets_;
  }

 private:
  // Takes the gadget out with Erase(), without the hooks it can no longer
  // call.
  friend Gadget::~Gadget();
  // Sets drew_in_input_.
  friend bool Gadget::DrawIfNeeded(PixelView& view, bool forced);

  // Takes `gadget` out of the list it is in, if any, and tells it so. Keeps
  // its focus.
  static void Detach(Gadget& gadget);

  // Erases `gadget` from gadgets_ and clears its back pointer.
  void Erase(Gadget& gadget);

  // Puts `gadget`, which is in no list, at `index` and tells it so. A gadget
  // that has the focus takes it from the one in this list that had it.
  void InsertAt(base::ssize index, Gadget& gadget);

  // Takes the focus and the hold on the mouse from every gadget, without
  // telling them.
  void DropFocusAndMouse();

  // The steps of Input(). ReadInput() takes one event, if any, from the
  // keyboard and describes it.
  static Gadget::PendingInput ReadInput();
  // Gives `input` to the gadget holding the mouse, then draws the flagged
  // gadgets, or, for a key, gives it to the one with the focus. Returns
  // whether there was one, which leaves the others out.
  bool OfferToStuckOrFocused(PixelView& view, Gadget::PendingInput& input);
  // Returns the event as Input() reports it.
  static engine::window::InputEvent FinishInput(
      const Gadget::PendingInput& input);

  // The hook SetKeyHook() set; empty when none is.
  static KeyHook& key_hook();

  // Whether a cancel is requested and not yet reported.
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline bool cancel_requested_ = false;

  // The list Input() ran on last; nullptr when the next call is to draw
  // everything.
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline GadgetList* last_input_ = nullptr;

  std::vector<Gadget*> gadgets_;

  // See DrewInLastInput(). Cleared when Input() starts and set by any draw
  // until the next one, so it is read after Input() returns.
  bool drew_in_input_ = false;
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_GADGET_LIST_H_
