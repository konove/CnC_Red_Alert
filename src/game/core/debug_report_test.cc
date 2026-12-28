// Tests for the shared pieces of the games' debug reports.

#include "game/core/debug_report.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "engine/net/connmgr.h"
#include "engine/window/debug_source.h"
#include "gtest/gtest.h"

namespace game {
namespace {

// A manager of `count` connections with ids from 5 up, whose queues hold as
// many packets to send as the id and one packet received.
class FakeConnections final : public engine::net::ConnManClass {
 public:
  explicit FakeConnections(const int count) : count_(count) {}

  int Service() override { return 1; }
  int Send_Private_Message(std::span<const std::byte> /*buf*/, int /*buflen*/,
                           int /*ack_req*/, int /*conn_id*/) override {
    return 0;
  }
  int Get_Private_Message(std::span<std::byte> /*buf*/, int* /*buflen*/,
                          int* /*conn_id*/) override {
    return 0;
  }
  int Num_Connections() override { return count_; }
  int Connection_ID(const int index) override { return index + 5; }
  int Connection_Index(const int id) override { return id - 5; }
  int Global_Num_Send() override { return 0; }
  int Global_Num_Receive() override { return 0; }
  int Private_Num_Send(const int id) override { return id; }
  int Private_Num_Receive(int /*id*/) override { return 1; }
  void Reset_Response_Time() override {}
  int32_t Response_Time() override { return 12; }
  void Set_Timing(int32_t /*retrydelta*/, int32_t /*maxretries*/,
                  int32_t /*timeout*/) override {}

 private:
  int count_;
};

TEST(FrameRateMeterTest, MeasuresOverFullSeconds) {
  FrameRateMeter meter;

  EXPECT_EQ(meter.Sample(100, 5000), 0);
  EXPECT_EQ(meter.Sample(110, 5500), 0);
  EXPECT_EQ(meter.Sample(115, 6000), 15);
  // Until the next second is over the last one stands.
  EXPECT_EQ(meter.Sample(145, 6999), 15);
  EXPECT_EQ(meter.Sample(175, 8000), 30);
}

TEST(FrameRateMeterTest, AFrameCounterSetBackStartsANewSecond) {
  FrameRateMeter meter;
  meter.Sample(100, 0);
  ASSERT_EQ(meter.Sample(115, 1000), 15);

  EXPECT_EQ(meter.Sample(0, 2500), 15);
  EXPECT_EQ(meter.Sample(20, 3500), 20);
}

TEST(DebugReportTest, NamesTheFlagsThatAreSet) {
  EXPECT_EQ(SetFlagNames({{"down", true}, {"limbo", false}, {"new", true}}),
            "down, new");
  EXPECT_EQ(SetFlagNames({{"down", false}}), "-");
}

TEST(DebugReportTest, CutsTheEnumPrefixOnly) {
  EXPECT_EQ(WithoutEnumPrefix("STATE_BUILDUP"), "BUILDUP");
  EXPECT_EQ(WithoutEnumPrefix("GAME_NULL_MODEM"), "NULL_MODEM");
  EXPECT_EQ(WithoutEnumPrefix("kEasy"), "kEasy");
  EXPECT_EQ(WithoutEnumPrefix(""), "");
}

TEST(DebugReportTest, WritesFramesAsTime) {
  EXPECT_EQ(FrameTime(14, 15), "0:00:00");
  EXPECT_EQ(FrameTime(7384 * int64_t{15}, 15), "2:03:04");
}

TEST(DebugReportTest, ListsEveryConnection) {
  FakeConnections connections(2);

  const std::vector<engine::window::DebugField> fields =
      ConnectionFields("IPX", connections);

  ASSERT_EQ(fields.size(), 3);
  EXPECT_EQ(fields.at(0).name, "IPX 5");
  EXPECT_EQ(fields.at(0).value, "send 5, receive 1");
  EXPECT_EQ(fields.at(1).name, "IPX 6");
  EXPECT_EQ(fields.at(1).value, "send 6, receive 1");
  EXPECT_EQ(fields.at(2).name, "IPX response");
  EXPECT_EQ(fields.at(2).value, "12 ticks");
}

TEST(DebugReportTest, ListsNothingForAManagerWithoutConnections) {
  FakeConnections connections(0);

  EXPECT_TRUE(ConnectionFields("IPX", connections).empty());
}

}  // namespace
}  // namespace game
