// Tests for Control: the key a click on it is reported as, and what it tells
// and draws of its peer.

#include "game/ui/control.h"

#include <vector>

#include "base/installed.h"
#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

namespace game {
namespace {

using engine::window::ButtonKey;
using engine::window::KeyNumber;
using engine::window::MouseButton;
using testing::ElementsAre;

constexpr int kId = 7;

// A control that lets the tests call Action() and NotifyPeer() the way a
// derived control does.
class TestControl : public Control {
 public:
  explicit TestControl(const int id) : Control(id, 20, 20, 10, 10) {}

  using Control::Action;
  using Control::NotifyPeer;
};

// A peer that records what its control tells it and how often it is drawn,
// and replaces the key with `replacement` when one is set.
class Peer : public Gadget {
 public:
  struct Call {
    InputFlags flags = InputFlags::kNone;
    KeyNumber key = engine::window::KN_NONE;
    const Control* control = nullptr;
    bool operator==(const Call&) const = default;
  };

  void OnPeerAction(const InputFlags flags, KeyNumber& key,
                    Control& peer) override {
    calls.push_back({flags, key, &peer});
    if (replacement != engine::window::KN_NONE) {
      key = replacement;
    }
  }

  bool DrawIfNeeded(PixelView& view, const bool forced) override {
    if (!Gadget::DrawIfNeeded(view, forced)) {
      return false;
    }
    ++draws;
    return true;
  }

  std::vector<Call> calls;
  KeyNumber replacement = engine::window::KN_NONE;
  int draws = 0;
};

class ControlTest : public testing::Test {
 protected:
  // Queues a left press at (`x`, `y`) and returns what the list makes of it.
  KeyNumber PressAt(const int x, const int y) {
    EXPECT_TRUE(input_.keyboard().PutClick(MouseButton::kLeft, false, x, y));
    return list_.Input(view_).key;
  }

  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  PixelView view_;
  GadgetList list_;
};

TEST_F(ControlTest, AClickIsReportedAsTheButtonKeyOfTheId) {
  TestControl control(kId);
  list_.Add(control);
  EXPECT_EQ(PressAt(25, 25), ButtonKey(kId));
}

TEST_F(ControlTest, AControlWithoutAnIdTakesTheClickAndReportsNoKey) {
  TestControl control(0);
  TestControl behind(kId);
  list_.Add(control);
  list_.Add(behind);
  EXPECT_EQ(PressAt(25, 25), engine::window::KN_NONE);
}

TEST_F(ControlTest, ACallWithoutEventsLeavesTheKeyAlone) {
  TestControl control(kId);
  KeyNumber key = engine::window::KN_A;
  EXPECT_FALSE(control.Action(Gadget::InputFlags::kNone, key, base::Point{}));
  EXPECT_EQ(key, engine::window::KN_A);
}

TEST_F(ControlTest, ThePeerIsToldOfTheActionAfterTheKeyIsSet) {
  TestControl control(kId);
  Peer peer;
  control.SetPeer(peer);
  KeyNumber key = engine::window::KN_A;
  EXPECT_TRUE(
      control.Action(Gadget::InputFlags::kLeftPress, key, base::Point{}));
  EXPECT_THAT(peer.calls, ElementsAre(Peer::Call{Gadget::InputFlags::kLeftPress,
                                                 ButtonKey(kId), &control}));
}

TEST_F(ControlTest, ThePeerIsToldOfACallWithoutEventsToo) {
  TestControl control(kId);
  Peer peer;
  control.SetPeer(peer);
  KeyNumber key = engine::window::KN_A;
  control.Action(Gadget::InputFlags::kNone, key, base::Point{});
  EXPECT_THAT(peer.calls,
              ElementsAre(Peer::Call{Gadget::InputFlags::kNone,
                                     engine::window::KN_A, &control}));
}

TEST_F(ControlTest, NotifyPeerTellsThePeerAndLeavesTheControlAlone) {
  TestControl control(kId);
  Peer peer;
  peer.replacement = engine::window::KN_B;
  control.SetPeer(peer);
  KeyNumber key = engine::window::KN_A;
  control.NotifyPeer(Gadget::InputFlags::kNone, key);
  EXPECT_THAT(peer.calls,
              ElementsAre(Peer::Call{Gadget::InputFlags::kNone,
                                     engine::window::KN_A, &control}));
  EXPECT_EQ(key, engine::window::KN_B);
  EXPECT_FALSE(control.IsToRedraw());
}

TEST_F(ControlTest, NotifyPeerWithoutAPeerDoesNothing) {
  TestControl control(kId);
  KeyNumber key = engine::window::KN_A;
  control.NotifyPeer(Gadget::InputFlags::kLeftPress, key);
  EXPECT_EQ(key, engine::window::KN_A);
  EXPECT_FALSE(control.IsToRedraw());
}

TEST_F(ControlTest, ThePeerMayReplaceTheKey) {
  TestControl control(kId);
  Peer peer;
  peer.replacement = ButtonKey(kId + 1);
  control.SetPeer(peer);
  list_.Add(control);
  EXPECT_EQ(PressAt(25, 25), ButtonKey(kId + 1));
}

TEST_F(ControlTest, SetPeerReplacesTheEarlierPeer) {
  TestControl control(kId);
  Peer first;
  Peer second;
  control.SetPeer(first);
  control.SetPeer(second);
  KeyNumber key = engine::window::KN_NONE;
  control.Action(Gadget::InputFlags::kLeftPress, key, base::Point{});
  EXPECT_TRUE(first.calls.empty());
  EXPECT_EQ(second.calls.size(), 1);
}

TEST_F(ControlTest, DrawingTheControlDrawsAFlaggedPeer) {
  TestControl control(kId);
  Peer peer;
  control.SetPeer(peer);
  peer.FlagToRedraw();
  // The control itself was not flagged, so only the peer draws.
  EXPECT_FALSE(control.DrawIfNeeded(view_));
  EXPECT_EQ(peer.draws, 1);
  // Nor is a peer forced along with its control.
  EXPECT_TRUE(control.DrawIfNeeded(view_, true));
  EXPECT_EQ(peer.draws, 1);
}

}  // namespace
}  // namespace game
