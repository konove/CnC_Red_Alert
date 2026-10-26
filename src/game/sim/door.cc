#include "game/sim/door.h"

#include "absl/log/check.h"
#include "absl/log/log.h"

namespace game {

Door::Door(const int frame_count, const int frames_per_stage)
    : frames_per_stage_(frames_per_stage), frame_count_(frame_count) {
  CHECK_GE(frame_count, 1);
  CHECK_GE(frames_per_stage, 1);
}

bool Door::AI() {
  if (state_ != State::kOpening && state_ != State::kClosing) {
    return false;
  }
  --countdown_;
  if (countdown_ > 0) {
    return false;
  }
  ++stage_;
  countdown_ = animation_frames_per_stage_;
  if (stage_ >= frame_count_) {
    state_ = state_ == State::kOpening ? State::kOpen : State::kClosed;
  }
  return true;
}

int Door::Frame() const {
  switch (state_) {
    case State::kOpening:
      return stage_;
    case State::kOpen:
      return frame_count_ - 1;
    case State::kClosing:
      return frame_count_ - 1 - stage_;
    case State::kClosed:
    default:
      return 0;
  }
}

bool Door::Open() {
  if (state_ != State::kClosed && state_ != State::kClosing) {
    return false;
  }
  StartAnimation(State::kOpening, frames_per_stage_);
  return true;
}

bool Door::OpenFast() {
  if (state_ != State::kClosed && state_ != State::kClosing) {
    return false;
  }
  StartAnimation(State::kOpening, 1);
  return true;
}

bool Door::Close() {
  if (state_ != State::kOpen && state_ != State::kOpening) {
    return false;
  }
  StartAnimation(State::kClosing, frames_per_stage_);
  return true;
}

bool Door::IsConsistent() const {
  // Only a door without frames can fail this: the frame count is not loaded.
  const bool frame_count_ok = frame_count_ >= 1;
  switch (state_) {
    case State::kClosed:
      return true;
    case State::kOpen:
      return frame_count_ok;
    case State::kOpening:
    case State::kClosing:
      return frame_count_ok && stage_ >= 0 && stage_ < frame_count_ &&
             animation_frames_per_stage_ >= 1 && countdown_ >= 1 &&
             countdown_ <= animation_frames_per_stage_;
    default:
      return false;
  }
}

void Door::CloseIfInconsistent() {
  if (IsConsistent()) {
    return;
  }
  DLOG(WARNING) << "Closing a loaded door with impossible values: stage "
                << stage_ << ", countdown " << countdown_
                << ", frames per stage " << animation_frames_per_stage_
                << ", frame count " << frame_count_ << ", state "
                << static_cast<int>(state_);
  stage_ = 0;
  countdown_ = 0;
  animation_frames_per_stage_ = 0;
  state_ = State::kClosed;
}

void Door::StartAnimation(const State state, const int frames_per_stage) {
  // Checked in release builds too: the frame is a shape index in the draw
  // code, and without a frame an open door would be on frame -1.
  CHECK_GE(frame_count_, 1);
  // Read the frame before the state it depends on changes.
  const int frame = Frame();
  stage_ = state == State::kOpening ? frame : frame_count_ - 1 - frame;
  state_ = state;
  countdown_ = frames_per_stage;
  animation_frames_per_stage_ = frames_per_stage;
}

}  // namespace game
