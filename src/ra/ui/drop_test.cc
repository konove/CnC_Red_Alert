// Tests for a drop-down list in a dialog's gadget list.

#include "ra/ui/drop.h"

#include <array>
#include <cstddef>

#include "base/array.h"
#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "gtest/gtest.h"
#include "ra/assets/assets.h"
#include "ra/assets/palettes.h"
#include "ra/core/defines.h"
#include "ra/ui/ui_skin.h"

namespace ra {

namespace {

// A typed list entry that draws nothing; the tests never draw.
struct Item {
  [[nodiscard]] static const char* Description() { return "item"; }
  void Draw_It(PixelView& /*view*/, int /*index*/, int /*x*/, int /*y*/,
               int /*width*/, int /*height*/, bool /*selected*/,
               FontType /*font*/, TextPrintType /*flags*/) const {}
};

// Building the list selects and measures the font it prints in, which reads
// the fonts and colour schemes Game installs in the real game. Default ones
// have no fonts, so text measures as nothing, which is all these tests need.
class DropListClassTest : public testing::Test {
 protected:
  Assets assets_;
  base::Installed<Assets>::Scope assets_scope_{assets_};
  Palettes palettes_;
  base::Installed<Palettes>::Scope palettes_scope_{palettes_};
  char text_[16] = {};
  // No arrow shapes: the tests never draw.
  DropListClass drop_{kUiSkin,
                      1,
                      text_,
                      sizeof(text_),
                      FontType::k6Point,
                      TPF_NONE,
                      base::Point{0, 0},
                      100,
                      40,
                      {},
                      {}};
  game::Gadget button_{base::Rect{0, 0, 10, 10},
                       game::Gadget::InputFlags::kNone};
};

TEST_F(DropListClassTest, ListHeightIsIndependentOfTheFieldAndButton) {
  // Only the shape header is read before drawing the 12 by 8 arrow.
  std::array<std::byte, 14> arrow{};
  base::At(arrow, 6) = std::byte{12};
  base::At(arrow, 8) = std::byte{8};
  char text[16] = {};
  DropListClass drop(kUiSkin, 1, text, sizeof(text), FontType::k6Point,
                     TPF_NONE, base::Point{10, 20}, 100, 40, {}, arrow);
  // With no font installed the field is just the skin's one pixel of padding.
  EXPECT_EQ(drop.region(), (base::Rect{10, 20, 100, 1}));
  EXPECT_EQ(drop.DropButton.region(), (base::Rect{110, 20, 12, 8}));
  EXPECT_EQ(drop.List.region(), (base::Rect{10, 28, 112, 40}));

  char typed_text[16] = {};
  TDropListClass<Item*> typed(kUiSkin, 2, typed_text, sizeof(typed_text),
                              FontType::k6Point, TPF_NONE, base::Point{10, 20},
                              100, 40, {}, arrow);
  EXPECT_EQ(typed.region(), (base::Rect{10, 20, 100, 9}));
  EXPECT_EQ(typed.DropButton.region(), drop.DropButton.region());
  EXPECT_EQ(typed.List.region(), drop.List.region());

  game::GadgetList gadgets;
  gadgets.Add(drop);
  gadgets.Add(typed);
  drop.Expand();
  typed.Expand();
  EXPECT_EQ(drop.List.height(), 40);
  EXPECT_EQ(typed.List.height(), 40);
}

TEST_F(DropListClassTest, TheDropButtonFollowsTheFieldIntoAGadgetList) {
  game::GadgetList gadgets;
  gadgets.Add(button_);
  gadgets.Add(drop_);
  ASSERT_EQ(gadgets.gadgets().size(), 3U);
  EXPECT_EQ(base::At(gadgets.gadgets(), 1), &drop_);
  EXPECT_EQ(base::At(gadgets.gadgets(), 2), &drop_.DropButton);

  gadgets.Remove(drop_);
  ASSERT_EQ(gadgets.gadgets().size(), 1U);
  EXPECT_EQ(base::At(gadgets.gadgets(), 0), &button_);
}

// The dropped list is offered input second, as it was in the chain: behind
// the first gadget and in front of whatever it covers.
TEST_F(DropListClassTest, ExpandingPutsTheListSecondInTheGadgetList) {
  game::GadgetList gadgets;
  gadgets.Add(button_);
  gadgets.Add(drop_);
  drop_.Expand();
  ASSERT_EQ(gadgets.gadgets().size(), 4U);
  EXPECT_EQ(base::At(gadgets.gadgets(), 0), &button_);
  EXPECT_EQ(base::At(gadgets.gadgets(), 1), &drop_.List);

  drop_.Collapse();
  EXPECT_EQ(gadgets.gadgets().size(), 3U);
  EXPECT_EQ(drop_.List.list(), nullptr);
}

TEST_F(DropListClassTest, ExpandingOutsideAGadgetListDoesNothing) {
  drop_.Expand();
  EXPECT_FALSE(drop_.IsDropped);

  // So the list is not left out when the field is added afterwards.
  game::GadgetList gadgets;
  gadgets.Add(drop_);
  EXPECT_EQ(gadgets.gadgets().size(), 2U);
  drop_.Expand();
  EXPECT_TRUE(drop_.IsDropped);
  EXPECT_EQ(drop_.List.list(), &gadgets);
}

TEST_F(DropListClassTest, ExpandingATypedListOutsideAGadgetListDoesNothing) {
  char text[16] = {};
  TDropListClass<Item*> typed{kUiSkin,
                              2,
                              text,
                              sizeof(text),
                              FontType::k6Point,
                              TPF_NONE,
                              base::Point{0, 0},
                              100,
                              40,
                              {},
                              {}};
  typed.Expand();
  EXPECT_FALSE(typed.IsDropped);
  EXPECT_EQ(typed.List.list(), nullptr);
}

TEST_F(DropListClassTest, LeavingAGadgetListClosesTheDroppedList) {
  game::GadgetList gadgets;
  gadgets.Add(drop_);
  drop_.Expand();
  gadgets.Remove(drop_);
  EXPECT_TRUE(gadgets.empty());
  EXPECT_FALSE(drop_.IsDropped);
}

TEST_F(DropListClassTest, ClearingTheGadgetListClosesTheDroppedList) {
  game::GadgetList gadgets;
  gadgets.Add(drop_);
  drop_.Expand();
  gadgets.Clear();
  EXPECT_TRUE(gadgets.empty());
  EXPECT_FALSE(drop_.IsDropped);
  EXPECT_EQ(drop_.List.list(), nullptr);

  // And it opens again in the list it is added to next.
  gadgets.Add(drop_);
  drop_.Expand();
  EXPECT_EQ(gadgets.gadgets().size(), 3U);
}

// A drop list that leaves the dialog must not keep the keystrokes.
TEST_F(DropListClassTest, LeavingAGadgetListDropsTheKeyboardFocus) {
  game::GadgetList gadgets;
  gadgets.Add(drop_);
  drop_.SetFocus();
  ASSERT_TRUE(drop_.HasFocus());
  drop_.Expand();

  gadgets.Remove(drop_);
  EXPECT_FALSE(drop_.HasFocus());
  EXPECT_FALSE(drop_.IsDropped);
}

TEST_F(DropListClassTest, LeavingAGadgetListDropsATypedListsKeyboardFocus) {
  char text[16] = {};
  TDropListClass<Item*> typed{kUiSkin,
                              2,
                              text,
                              sizeof(text),
                              FontType::k6Point,
                              TPF_NONE,
                              base::Point{0, 0},
                              100,
                              40,
                              {},
                              {}};
  game::GadgetList gadgets;
  gadgets.Add(typed);
  typed.SetFocus();
  ASSERT_TRUE(typed.HasFocus());
  typed.Expand();

  gadgets.Remove(typed);
  EXPECT_FALSE(typed.HasFocus());
  EXPECT_FALSE(typed.IsDropped);
}

TEST_F(DropListClassTest, LosingTheFocusClosesTheDroppedList) {
  game::GadgetList gadgets;
  gadgets.Add(drop_);
  drop_.SetFocus();
  drop_.Expand();
  drop_.ClearFocus();
  EXPECT_FALSE(drop_.IsDropped);
}

// Enabling or disabling clears the focus the list does not have.
TEST_F(DropListClassTest, EnablingOrDisablingWithoutTheFocusKeepsTheListOpen) {
  game::GadgetList gadgets;
  gadgets.Add(drop_);
  drop_.Expand();
  drop_.Disable();
  EXPECT_TRUE(drop_.IsDropped);
  drop_.Enable();
  EXPECT_TRUE(drop_.IsDropped);
}

TEST_F(DropListClassTest, ATypedListStaysOpenUnlessItLosesTheFocus) {
  char text[16] = {};
  TDropListClass<Item*> typed{kUiSkin,
                              2,
                              text,
                              sizeof(text),
                              FontType::k6Point,
                              TPF_NONE,
                              base::Point{0, 0},
                              100,
                              40,
                              {},
                              {}};
  game::GadgetList gadgets;
  gadgets.Add(typed);
  typed.Expand();
  typed.Disable();
  EXPECT_TRUE(typed.IsDropped);

  typed.Enable();
  typed.SetFocus();
  typed.ClearFocus();
  EXPECT_FALSE(typed.IsDropped);
}

// Clicking the field of a list that has the focus already keeps it open.
TEST_F(DropListClassTest, FocusingTheFocusedListAgainKeepsItOpen) {
  game::GadgetList gadgets;
  gadgets.Add(drop_);
  drop_.SetFocus();
  drop_.Expand();
  drop_.SetFocus();
  EXPECT_TRUE(drop_.IsDropped);
}

}  // namespace

}  // namespace ra
