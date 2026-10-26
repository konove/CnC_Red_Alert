#include "game/sim/door.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "engine/stream/archive.h"
#include "engine/stream/span_sink.h"
#include "engine/stream/span_source.h"
#include "gtest/gtest.h"

namespace game {

namespace {

// Loads a door of `frame_count` frames that opens at a stage a call from a
// saved game's bytes, or returns nullopt if they cannot be read.
std::optional<Door> ReadDoor(std::span<const std::byte> bytes,
                             const int frame_count) {
  Door door(frame_count, /*frames_per_stage=*/1);
  SpanSource source(bytes);
  ArchiveReader reader(source);
  door.Serialize(reader);
  if (!reader.ok()) {
    return std::nullopt;
  }
  return door;
}

TEST(DoorTest, OpensThroughEveryStageThenStops) {
  Door door(3, 1);
  EXPECT_TRUE(door.IsClosed());
  ASSERT_TRUE(door.Open());
  EXPECT_TRUE(door.IsOpening());
  EXPECT_FALSE(door.Open());      // Already opening.
  EXPECT_FALSE(door.OpenFast());  // Likewise.
  // The third step finishes the opening, and the open door stays on frame 2.
  for (int frame = 1; frame <= 2; ++frame) {
    door.AI();
    EXPECT_EQ(door.Frame(), frame);
    EXPECT_TRUE(door.IsOpening());
  }
  EXPECT_TRUE(door.AI());
  EXPECT_TRUE(door.IsOpen());
  EXPECT_EQ(door.Frame(), 2);
  EXPECT_FALSE(door.AI());  // An open door has stopped.
  EXPECT_EQ(door.Frame(), 2);
}

TEST(DoorTest, AStageLastsFramesPerStageCalls) {
  Door door(2, 3);
  ASSERT_TRUE(door.Open());
  for (int stage = 1; stage <= 2; ++stage) {
    EXPECT_FALSE(door.AI());
    EXPECT_FALSE(door.AI());
    EXPECT_EQ(door.Frame(), stage - 1);
    EXPECT_TRUE(door.AI());
  }
  EXPECT_TRUE(door.IsOpen());
  EXPECT_EQ(door.Frame(), 1);
}

TEST(DoorTest, ClosingCountsTheStagesDown) {
  Door door(2, 1);
  door.Open();
  door.AI();
  door.AI();
  ASSERT_TRUE(door.IsOpen());
  ASSERT_TRUE(door.Close());
  EXPECT_EQ(door.Frame(), 1);
  door.AI();
  EXPECT_EQ(door.Frame(), 0);
  EXPECT_FALSE(door.IsClosed());
  door.AI();
  EXPECT_TRUE(door.IsClosed());
  EXPECT_EQ(door.Frame(), 0);
  EXPECT_FALSE(door.Close());  // Already closed.
}

TEST(DoorTest, OpenFastMovesAStageEveryCallAndCloseAtTheDoorsRate) {
  Door door(3, 4);
  ASSERT_TRUE(door.OpenFast());
  EXPECT_TRUE(door.IsOpening());
  for (int frame = 1; frame <= 2; ++frame) {
    EXPECT_TRUE(door.AI());
    EXPECT_EQ(door.Frame(), frame);
  }
  EXPECT_TRUE(door.AI());
  ASSERT_TRUE(door.IsOpen());
  EXPECT_FALSE(door.OpenFast());  // Already open.

  // Closing goes back to the door's own four calls a stage.
  ASSERT_TRUE(door.Close());
  for (int call = 1; call <= 3; ++call) {
    EXPECT_FALSE(door.AI());
  }
  EXPECT_TRUE(door.AI());
  EXPECT_EQ(door.Frame(), 1);

  // A closing door opens fast from the frame it shows.
  ASSERT_TRUE(door.OpenFast());
  EXPECT_EQ(door.Frame(), 1);
  EXPECT_TRUE(door.AI());
  EXPECT_EQ(door.Frame(), 2);
  EXPECT_TRUE(door.AI());
  EXPECT_TRUE(door.IsOpen());
}

TEST(DoorTest, TurningRoundCarriesOnFromTheFrameItShows) {
  Door door(4, 1);
  door.Open();
  door.AI();
  ASSERT_EQ(door.Frame(), 1);
  ASSERT_TRUE(door.Close());
  EXPECT_FALSE(door.IsOpening());
  EXPECT_EQ(door.Frame(), 1);
  EXPECT_FALSE(door.Close());  // Already closing.
  door.AI();
  EXPECT_EQ(door.Frame(), 0);
  ASSERT_TRUE(door.Open());
  EXPECT_TRUE(door.IsOpening());
  EXPECT_EQ(door.Frame(), 0);
  door.AI();
  door.AI();
  ASSERT_EQ(door.Frame(), 2);
  // Frames 2, 1 and 0 are left to close: a stage each, where a whole
  // animation takes four.
  ASSERT_TRUE(door.Close());
  for (int frame = 1; frame >= 0; --frame) {
    door.AI();
    EXPECT_EQ(door.Frame(), frame);
    EXPECT_FALSE(door.IsClosed());
  }
  door.AI();
  EXPECT_TRUE(door.IsClosed());
}

TEST(DoorDeathTest, ADoorNeedsFramesAndAPositiveRate) {
  // The switches and formatted diagnostics are inside GoogleTest's macro.
  // NOLINTNEXTLINE(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(Door(0, 1), "Check failed");
  // NOLINTNEXTLINE(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(Door(1, 0), "Check failed");
  Door without_frames;
  // NOLINTNEXTLINE(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(without_frames.Open(), "Check failed");
  // NOLINTNEXTLINE(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(without_frames.OpenFast(), "Check failed");
}

TEST(DoorTest, SerializeRoundTripsTheAnimation) {
  Door door(4, 2);
  door.Open();
  for (int call = 0; call < 3; ++call) {
    door.AI();
  }
  std::array<std::byte, 64> bytes{};
  SpanSink sink(bytes);
  ArchiveWriter writer(sink);
  door.Serialize(writer);
  ASSERT_TRUE(writer.ok());

  // Loaded into a door of another rate, it keeps the animation's.
  std::optional<Door> loaded = ReadDoor(bytes, 4);
  ASSERT_TRUE(loaded.has_value());
  EXPECT_TRUE(loaded->IsOpening());
  EXPECT_EQ(loaded->Frame(), 1);
  // The loaded door is half-way through its second stage.
  EXPECT_TRUE(loaded->AI());
  EXPECT_EQ(loaded->Frame(), 2);
  EXPECT_FALSE(loaded->AI());
  EXPECT_TRUE(loaded->AI());
  EXPECT_EQ(loaded->Frame(), 3);
}

TEST(DoorTest, ALoadedFastOpeningKeepsItsRate) {
  Door door(3, 4);
  door.OpenFast();
  door.AI();
  std::array<std::byte, 64> bytes{};
  SpanSink sink(bytes);
  ArchiveWriter writer(sink);
  door.Serialize(writer);
  ASSERT_TRUE(writer.ok());

  Door loaded(3, 4);
  SpanSource source(bytes);
  ArchiveReader reader(source);
  loaded.Serialize(reader);
  ASSERT_TRUE(reader.ok());
  EXPECT_EQ(loaded.Frame(), 1);
  EXPECT_TRUE(loaded.AI());
  EXPECT_EQ(loaded.Frame(), 2);
  EXPECT_TRUE(loaded.AI());
  EXPECT_TRUE(loaded.IsOpen());
}

// Writes the five numbers a saved game holds for a door, or returns nullopt
// if they cannot be written.
std::optional<std::array<std::byte, 64>> SaveDoor(int32_t stage,
                                                  int32_t countdown,
                                                  int32_t frames_per_stage,
                                                  int32_t frame_count,
                                                  int32_t state) {
  std::array<std::byte, 64> bytes{};
  SpanSink sink(bytes);
  ArchiveWriter writer(sink);
  writer(stage, countdown, frames_per_stage, frame_count, state);
  if (!writer.ok()) {
    return std::nullopt;
  }
  return bytes;
}

// Loads a door of three frames from the five numbers a saved game holds for
// one, or returns nullopt if they cannot be written or read.
std::optional<Door> LoadDoor(int32_t stage, int32_t countdown,
                             int32_t frames_per_stage, int32_t state) {
  const std::optional<std::array<std::byte, 64>> bytes =
      SaveDoor(stage, countdown, frames_per_stage, /*frame_count=*/3, state);
  if (!bytes.has_value()) {
    return std::nullopt;
  }
  return ReadDoor(*bytes, 3);
}

constexpr int32_t kClosed = 0;
constexpr int32_t kOpening = 1;
constexpr int32_t kOpen = 2;
constexpr int32_t kClosing = 3;

void ExpectClosedAndStill(std::optional<Door> door) {
  ASSERT_TRUE(door.has_value());
  EXPECT_TRUE(door->IsClosed());
  EXPECT_EQ(door->Frame(), 0);
  EXPECT_FALSE(door->AI());
  EXPECT_TRUE(door->IsClosed());
  // And it opens like a new door of three frames.
  ASSERT_TRUE(door->Open());
  EXPECT_TRUE(door->AI());
  EXPECT_EQ(door->Frame(), 1);
  EXPECT_TRUE(door->AI());
  EXPECT_EQ(door->Frame(), 2);
  EXPECT_FALSE(door->IsOpen());
}

TEST(DoorTest, LoadsTheStatesADoorCanHave) {
  std::optional<Door> closing = LoadDoor(1, 2, 2, kClosing);
  ASSERT_TRUE(closing.has_value());
  EXPECT_EQ(closing->Frame(), 1);
  EXPECT_FALSE(closing->AI());
  EXPECT_TRUE(closing->AI());
  EXPECT_EQ(closing->Frame(), 0);

  // What the last animation left in an open or closed door does not move it.
  std::optional<Door> open = LoadDoor(3, 2, 2, kOpen);
  ASSERT_TRUE(open.has_value());
  EXPECT_TRUE(open->IsOpen());
  EXPECT_EQ(open->Frame(), 2);
  EXPECT_FALSE(open->AI());
  EXPECT_FALSE(open->AI());
  EXPECT_TRUE(open->IsOpen());
  ExpectClosedAndStill(LoadDoor(3, 1, 1, kClosed));
}

TEST(DoorTest, ALoadedDoorKeepsItsOwnFrameCount) {
  // An older save holds 0 for a door that never moved; it still opens.
  std::optional<std::array<std::byte, 64>> bytes =
      SaveDoor(0, 0, 0, /*frame_count=*/0, kClosed);
  ASSERT_TRUE(bytes.has_value());
  ExpectClosedAndStill(ReadDoor(*bytes, 3));

  // An open door shows the last of its own frames, not of the saved count.
  bytes = SaveDoor(0, 0, 0, /*frame_count=*/17, kOpen);
  ASSERT_TRUE(bytes.has_value());
  const std::optional<Door> open = ReadDoor(*bytes, 3);
  ASSERT_TRUE(open.has_value());
  EXPECT_TRUE(open->IsOpen());
  EXPECT_EQ(open->Frame(), 2);
}

TEST(DoorTest, ADoorLoadedWithAnUnknownStateIsClosed) {
  ExpectClosedAndStill(LoadDoor(1, 2, 2, 4));
  ExpectClosedAndStill(LoadDoor(1, 2, 2, -1));
}

TEST(DoorTest, ADoorWithoutFramesLoadedOpenOrMovingIsClosed) {
  const std::optional<std::array<std::byte, 64>> open =
      SaveDoor(0, 0, 0, /*frame_count=*/3, kOpen);
  const std::optional<std::array<std::byte, 64>> opening =
      SaveDoor(0, 1, 1, /*frame_count=*/3, kOpening);
  ASSERT_TRUE(open.has_value());
  ASSERT_TRUE(opening.has_value());
  for (const std::array<std::byte, 64>& bytes : {*open, *opening}) {
    Door door;
    SpanSource source(bytes);
    ArchiveReader reader(source);
    door.Serialize(reader);
    ASSERT_TRUE(reader.ok());
    EXPECT_TRUE(door.IsClosed());
    EXPECT_EQ(door.Frame(), 0);
    EXPECT_FALSE(door.AI());
  }
}

TEST(DoorTest, AMovingDoorLoadedWithImpossibleCountersIsClosed) {
  ExpectClosedAndStill(LoadDoor(-1, 1, 1, kOpening));  // Before the first.
  ExpectClosedAndStill(LoadDoor(3, 1, 1, kClosing));   // Past the last.
  ExpectClosedAndStill(LoadDoor(1, 1, 0, kOpening));   // Would never end.
  ExpectClosedAndStill(LoadDoor(1, 0, 2, kClosing));   // Stage overdue.
  ExpectClosedAndStill(LoadDoor(1, 3, 2, kOpening));   // Stage too long.
}

}  // namespace

}  // namespace game
