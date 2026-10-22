// Tests for Gauge and TriColorGauge: the range of the value, where they draw
// their fill, bands and thumb, and how a press and a drag move the value.

#include "game/ui/gauge.h"

#include <ranges>

#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/widget_skin.h"
#include "gtest/gtest.h"

namespace game {

namespace {

using engine::gfx::PaletteIndex;
using engine::window::ButtonKey;
using engine::window::KeyNumber;
using InputFlags = Gadget::InputFlags;

constexpr int kId = 3;
constexpr PaletteIndex kFill{9};
constexpr PaletteIndex kBlank{0};

// By default a horizontal bar 100 pixels long inside its border, from x = 11
// to 110, running from 0 to 100, so that a value ends on the pixel 10 past
// it. Exposes Action(), which GadgetList::Input() calls, and set_colorized().
class TestGauge : public Gauge {
 public:
  explicit TestGauge(const WidgetSkin& skin,
                     const base::Rect& region = base::Rect{10, 10, 102, 8},
                     const int maximum = 100)
      : Gauge(skin, kId, region) {
    Gauge::SetMaximum(maximum);
  }
  using Gauge::Action;
  using Gauge::set_colorized;
};

// A peer that counts what its gauge tells it.
class Peer : public Gadget {
 public:
  void OnPeerAction(const InputFlags flags, KeyNumber& /*key*/,
                    const Gadget& /*sender*/) override {
    ++calls;
    last_flags = flags;
  }

  int calls = 0;
  InputFlags last_flags = InputFlags::kLeftPress;
};

// The same bar, with three bands: red to 20, yellow to 60, green beyond.
class TestTriColorGauge : public TriColorGauge {
 public:
  explicit TestTriColorGauge(const WidgetSkin& skin)
      : TriColorGauge(skin, kId, base::Rect{10, 10, 102, 8}) {
    TriColorGauge::SetMaximum(100);
    SetLimits(20, 60);
  }
  using TriColorGauge::set_colorized;
};

class GaugeTest : public testing::Test {
 protected:
  // The last sunken box (the body) and raised box (the thumb) the skin was
  // asked to draw; empty if none was.
  [[nodiscard]] base::Rect Body() const { return LastBox(false); }
  [[nodiscard]] base::Rect ThumbBox() const { return LastBox(true); }

  // Calls Action() with `flags` at `position`, and returns the key it left.
  static KeyNumber Act(TestGauge& gauge, const InputFlags flags,
                       const base::Point position) {
    KeyNumber key = engine::window::KN_NONE;
    gauge.Action(flags, key, position);
    return key;
  }

  // The colour of the bar's middle row at `x`.
  [[nodiscard]] PaletteIndex RowAt(const int x) const {
    return view_.GetPixel(x, 14);
  }

  [[nodiscard]] base::Rect LastBox(const bool raised) const {
    for (const auto& call : std::views::reverse(skin_.gauge_box_calls)) {
      if (call.raised == raised) {
        return call.box;
      }
    }
    return {};
  }

  FakeWidgetSkin skin_;
  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  PixelBuffer page_{128, 64};
  PixelView& view_ = page_.view();
};

TEST_F(GaugeTest, ANewGaugeRunsFrom0To255) {
  Gauge gauge(skin_, kId, base::Rect{10, 10, 102, 8});
  EXPECT_EQ(gauge.value(), 0);
  EXPECT_TRUE(gauge.SetValue(1000));
  EXPECT_EQ(gauge.value(), 255);
}

TEST_F(GaugeTest, SetValueHoldsTheValueInRangeAndReportsAChange) {
  TestGauge gauge(skin_);
  EXPECT_FALSE(gauge.SetValue(-5));
  EXPECT_EQ(gauge.value(), 0);

  gauge.CancelRedraw();
  EXPECT_TRUE(gauge.SetValue(150));
  EXPECT_EQ(gauge.value(), 100);
  EXPECT_TRUE(gauge.IsToRedraw());

  gauge.CancelRedraw();
  EXPECT_FALSE(gauge.SetValue(100));
  EXPECT_FALSE(gauge.IsToRedraw());
}

TEST_F(GaugeTest, SetMaximumReportsAChangeAndPullsTheValueUnderIt) {
  TestGauge gauge(skin_);
  gauge.SetValue(80);
  gauge.CancelRedraw();
  EXPECT_FALSE(gauge.SetMaximum(100));
  EXPECT_FALSE(gauge.IsToRedraw());
  EXPECT_TRUE(gauge.SetMaximum(50));
  EXPECT_TRUE(gauge.IsToRedraw());
  EXPECT_EQ(gauge.value(), 50);
}

TEST_F(GaugeTest, FillsTheInsideUpToTheValuesPixel) {
  TestGauge gauge(skin_);
  gauge.SetValue(30);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(Body(), gauge.region());
  EXPECT_EQ(RowAt(10), kBlank);
  EXPECT_EQ(RowAt(11), kFill);
  EXPECT_EQ(RowAt(40), kFill);
  EXPECT_EQ(RowAt(41), kBlank);
  EXPECT_EQ(view_.GetPixel(20, 10), kBlank);
  EXPECT_EQ(view_.GetPixel(20, 11), kFill);
  EXPECT_EQ(view_.GetPixel(20, 16), kFill);
  EXPECT_EQ(view_.GetPixel(20, 17), kBlank);
}

TEST_F(GaugeTest, AVerticalGaugeFillsDownFromItsTop) {
  TestGauge gauge(skin_, base::Rect{10, 10, 8, 42}, 40);
  gauge.SetValue(10);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(view_.GetPixel(14, 10), kBlank);
  EXPECT_EQ(view_.GetPixel(14, 11), kFill);
  EXPECT_EQ(view_.GetPixel(14, 20), kFill);
  EXPECT_EQ(view_.GetPixel(14, 21), kBlank);
  EXPECT_EQ(view_.GetPixel(10, 15), kBlank);
  EXPECT_EQ(view_.GetPixel(17, 15), kBlank);
}

TEST_F(GaugeTest, AnUncolorizedGaugeDrawsNoFill) {
  TestGauge gauge(skin_);
  gauge.set_colorized(false);
  gauge.SetValue(30);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(RowAt(20), kBlank);
}

TEST_F(GaugeTest, TheThumbStartsOnTheValuesPixel) {
  TestGauge gauge(skin_);
  gauge.SetValue(30);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), (base::Rect{40, 10, 4, 8}));
}

// At 98 the thumb would start on x = 108 and end past the bar; it is pulled
// back to end on the far border, x = 111. At 97 it already ends there.
TEST_F(GaugeTest, NearTheEndTheThumbIsPulledBackOntoTheBar) {
  TestGauge gauge(skin_);
  gauge.SetValue(97);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), (base::Rect{107, 10, 4, 8}));
  gauge.SetValue(98);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), (base::Rect{108, 10, 4, 8}));
  gauge.SetValue(100);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), (base::Rect{108, 10, 4, 8}));
}

TEST_F(GaugeTest, OnABarShorterThanTheThumbTheThumbStartsOnTheNearBorder) {
  TestGauge gauge(skin_, base::Rect{10, 10, 3, 2}, 10);
  gauge.SetValue(10);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), (base::Rect{10, 10, 4, 2}));
}

TEST_F(GaugeTest, VerticalThumbStartsAtTheValueWhateverTheLeftEdge) {
  // Right of its own top: x() = 50 > y() = 10.
  Gauge gauge(skin_, kId, base::Rect{50, 10, 8, 40});
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), (base::Rect{50, 10, 8, 4}));
}

TEST_F(GaugeTest, WithoutAThumbTheGaugeDrawsNoneAndIgnoresTheMouse) {
  TestGauge gauge(skin_);
  gauge.set_has_thumb(false);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), base::Rect{});

  KeyNumber key = engine::window::KN_NONE;
  EXPECT_FALSE(gauge.Action(InputFlags::kLeftPress, key, base::Point{60, 12}));
  EXPECT_EQ(key, engine::window::KN_NONE);
  EXPECT_EQ(gauge.value(), 0);
  EXPECT_FALSE(gauge.HoldsMouse());
}

// A press is placed where it happened: by the time the list reads it, the
// mouse may have moved on. The fill then ends on the pixel pressed.
TEST_F(GaugeTest, PressSetsTheValueWhereThePressHappened) {
  TestGauge gauge(skin_);
  TheMouse().RecordPosition(80, 12);
  EXPECT_EQ(Act(gauge, InputFlags::kLeftPress, base::Point{30, 12}),
            ButtonKey(kId));
  EXPECT_EQ(gauge.value(), 20);
  EXPECT_TRUE(gauge.HoldsMouse());
}

TEST_F(GaugeTest, AVerticalGaugeTakesThePressAlongItsHeight) {
  TestGauge gauge(skin_, base::Rect{10, 10, 8, 42}, 40);
  Act(gauge, InputFlags::kLeftPress, base::Point{60, 31});
  EXPECT_EQ(gauge.value(), 21);
}

// With fewer values than pixels, a press between two values' pixels sets the
// first value whose fill covers it: 11 of 30 ends on x = 46, 10 on x = 43.
TEST_F(GaugeTest, APressBetweenValuesSetsTheFirstThatReachesIt) {
  TestGauge gauge(skin_, base::Rect{10, 10, 102, 8}, 30);
  Act(gauge, InputFlags::kLeftPress, base::Point{45, 12});
  EXPECT_EQ(gauge.value(), 11);
}

TEST_F(GaugeTest, APressPastTheBarSetsTheMaximumAndBeforeItZero) {
  TestGauge gauge(skin_);
  Act(gauge, InputFlags::kLeftPress, base::Point{120, 12});
  EXPECT_EQ(gauge.value(), 100);
  // Already at the maximum, a drag further past the bar changes nothing.
  EXPECT_EQ(Act(gauge, InputFlags::kLeftHeld, base::Point{125, 12}),
            engine::window::KN_NONE);
  Act(gauge, InputFlags::kLeftPress, base::Point{5, 12});
  EXPECT_EQ(gauge.value(), 0);
}

// How far past the thumb's start a press still grabs it is the skin's:
// Red Alert's 4 pixels, Tiberian Dawn's 8. The thumb of 50 starts at x = 60;
// a press at 66 is on it for the wider grab only, and elsewhere jumps the
// thumb to the mouse.
TEST_F(GaugeTest, TheSkinsThumbGrabWidthDecidesWhereAPressGrabsTheThumb) {
  const FakeWidgetSkin wide({.gauge_thumb_pixels = 8,
                             .edit_height_pad = 1,
                             .list_out_of_range_selects_first = true});
  TestGauge grabbed(wide);
  grabbed.SetValue(50);
  Act(grabbed, InputFlags::kLeftPress, base::Point{66, 12});
  EXPECT_EQ(grabbed.value(), 50);

  TestGauge missed(skin_);
  missed.SetValue(50);
  Act(missed, InputFlags::kLeftPress, base::Point{66, 12});
  EXPECT_EQ(missed.value(), 56);
}

// With 1000 values over 100 pixels, 505 shares x = 60 with 500 to 509.
// Grabbing the thumb leaves it at 505 rather than snapping it to 500, and a
// drag moves it to the first value of the pixel the thumb reaches.
TEST_F(GaugeTest, GrabbingTheThumbLeavesAValueThatSharesItsPixel) {
  TestGauge gauge(skin_, base::Rect{10, 10, 102, 8}, 1000);
  gauge.SetValue(505);
  EXPECT_EQ(Act(gauge, InputFlags::kLeftPress, base::Point{61, 12}),
            engine::window::KN_NONE);
  EXPECT_EQ(gauge.value(), 505);
  EXPECT_EQ(Act(gauge, InputFlags::kLeftHeld, base::Point{61, 12}),
            engine::window::KN_NONE);
  EXPECT_EQ(gauge.value(), 505);
  Act(gauge, InputFlags::kLeftHeld, base::Point{71, 12});
  EXPECT_EQ(gauge.value(), 600);
}

// The thumb at 50 starts on x = 60. A press two pixels into it grabs it there,
// so the press moves nothing: the peer hears of it, but the key the list
// carried is swallowed. A drag then carries the thumb at that offset.
TEST_F(GaugeTest, APressOnTheThumbGrabsItAndADragCarriesIt) {
  TestGauge gauge(skin_);
  Peer peer;
  gauge.SetPeer(peer);
  gauge.SetValue(50);
  KeyNumber key = ButtonKey(99);
  EXPECT_TRUE(gauge.Action(InputFlags::kLeftPress, key, base::Point{62, 12}));
  EXPECT_EQ(key, engine::window::KN_NONE);
  EXPECT_EQ(peer.calls, 1);
  EXPECT_EQ(peer.last_flags, InputFlags::kNone);
  EXPECT_EQ(gauge.value(), 50);
  EXPECT_TRUE(gauge.HoldsMouse());

  EXPECT_EQ(Act(gauge, InputFlags::kLeftHeld, base::Point{72, 12}),
            ButtonKey(kId));
  EXPECT_EQ(gauge.value(), 60);

  EXPECT_EQ(Act(gauge, InputFlags::kLeftRelease, base::Point{72, 12}),
            ButtonKey(kId));
  EXPECT_FALSE(gauge.HoldsMouse());
}

// At 100 the thumb is drawn pulled back over x = 108 to 111, before the
// value's pixel, 110. A press on it where it is drawn grabs it, rather than
// moving the value to the pixel pressed.
TEST_F(GaugeTest, APressOnAPulledBackThumbGrabsIt) {
  TestGauge gauge(skin_);
  gauge.SetValue(100);
  Act(gauge, InputFlags::kLeftPress, base::Point{109, 12});
  EXPECT_EQ(gauge.value(), 100);
  EXPECT_TRUE(gauge.HoldsMouse());
  Act(gauge, InputFlags::kLeftHeld, base::Point{99, 12});
  EXPECT_EQ(gauge.value(), 90);
}

// Past the thumb's hit length the press is not on the thumb: the value jumps
// to the pixel pressed.
TEST_F(GaugeTest, APressPastTheThumbMovesTheValueToIt) {
  TestGauge gauge(skin_);
  gauge.SetValue(50);
  Act(gauge, InputFlags::kLeftPress, base::Point{64, 12});
  EXPECT_EQ(gauge.value(), 54);
}

TEST_F(GaugeTest, APressBeforeTheThumbMovesTheValueBackToIt) {
  TestGauge gauge(skin_);
  gauge.SetValue(50);
  Act(gauge, InputFlags::kLeftPress, base::Point{40, 12});
  EXPECT_EQ(gauge.value(), 30);
}

TEST_F(GaugeTest, AButtonHeldSinceAPressElsewhereIsIgnored) {
  TestGauge gauge(skin_);
  EXPECT_EQ(Act(gauge, InputFlags::kLeftHeld, base::Point{60, 12}),
            engine::window::KN_NONE);
  EXPECT_EQ(gauge.value(), 0);
}

TEST_F(GaugeTest, TriColorGaugeAtZeroLeavesItsEdgeAlone) {
  TriColorGauge gauge(skin_, kId, base::Rect{10, 10, 40, 8});
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(view_.GetPixel(10, 11), kBlank);
  EXPECT_EQ(view_.GetPixel(11, 11), kBlank);
}

// With both limits at 0, the red and yellow bands end on the bar's edge;
// only the green band is drawn, from the first pixel inside.
TEST_F(GaugeTest, TriColorBandsThatCoverNoPixelLeaveTheEdgeAlone) {
  TriColorGauge gauge(skin_, kId, base::Rect{10, 10, 40, 8});
  gauge.SetValue(100);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(view_.GetPixel(10, 11), kBlank);
  EXPECT_EQ(view_.GetPixel(11, 11), kGreen);
}

TEST_F(GaugeTest, TriColorGaugeInTheRedIsAllPink) {
  TestTriColorGauge gauge(skin_);
  gauge.SetValue(15);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(RowAt(11), kPink);
  EXPECT_EQ(RowAt(25), kPink);
  EXPECT_EQ(RowAt(26), kBlank);
}

TEST_F(GaugeTest, TriColorGaugeInTheYellowIsPinkThenYellow) {
  TestTriColorGauge gauge(skin_);
  gauge.SetValue(40);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(RowAt(29), kPink);
  EXPECT_EQ(RowAt(31), kYellow);
  EXPECT_EQ(RowAt(49), kYellow);
  EXPECT_EQ(RowAt(55), kBlank);
}

TEST_F(GaugeTest, TriColorGaugeInTheGreenHasAllThreeBands) {
  TestTriColorGauge gauge(skin_);
  gauge.SetValue(80);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(RowAt(29), kPink);
  EXPECT_EQ(RowAt(69), kYellow);
  EXPECT_EQ(RowAt(71), kGreen);
  EXPECT_EQ(RowAt(89), kGreen);
  EXPECT_EQ(RowAt(95), kBlank);
}

// Lowering the maximum pulls the value down to it, which fills the whole bar.
TEST_F(GaugeTest, TriColorGaugeBelowItsOldValueFillsToTheEnd) {
  TestTriColorGauge gauge(skin_);
  gauge.SetValue(80);
  gauge.SetMaximum(70);
  EXPECT_EQ(gauge.value(), 70);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(RowAt(11), kPink);
  EXPECT_EQ(RowAt(110), kGreen);
}

TEST_F(GaugeTest, AnUncolorizedTriColorGaugeDrawsNoBands) {
  TestTriColorGauge gauge(skin_);
  gauge.set_colorized(false);
  gauge.SetValue(80);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(RowAt(20), kBlank);
  EXPECT_EQ(RowAt(80), kBlank);
}

TEST_F(GaugeTest, TriColorLimitsMustBeOrderedAndInRange) {
  TestTriColorGauge gauge(skin_);
  // GoogleTest's death-test macro formats subprocess diagnostics with libc.
  // NOLINTBEGIN(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(gauge.SetLimits(-1, 60), "Check failed");
  EXPECT_DEATH(gauge.SetLimits(70, 60), "Check failed");
  EXPECT_DEATH(gauge.SetLimits(20, 100), "Check failed");
  // NOLINTEND(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  gauge.SetLimits(30, 30);
  gauge.SetValue(40);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(RowAt(39), kPink);
  EXPECT_EQ(RowAt(41), kGreen);
}

TEST_F(GaugeTest, TriColorGaugeDrawsItsBodySunkenEvenWhileDisabled) {
  TestTriColorGauge gauge(skin_);
  gauge.set_has_thumb(false);
  gauge.Disable();
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(Body(), gauge.region());
  EXPECT_EQ(ThumbBox(), base::Rect{});
}

TEST_F(GaugeTest, TriColorGaugeDrawsItsThumb) {
  TestTriColorGauge gauge(skin_);
  gauge.SetValue(40);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ThumbBox(), (base::Rect{50, 10, 4, 8}));
}

}  // namespace
}  // namespace game
