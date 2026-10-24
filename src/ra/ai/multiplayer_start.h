// Setting up a multiplayer game's houses on a freshly read map: who plays
// which house, which computer houses go, and where each house starts with
// which units.

#ifndef CNC_RED_ALERT_RA_AI_MULTIPLAYER_START_H_
#define CNC_RED_ALERT_RA_AI_MULTIPLAYER_START_H_

namespace ra {

// Gives each human player a multiplayer house in order of their colours, the
// computer players the houses after them with a random free colour, and marks
// the houses left over as defeated. Sets ThePlayer() to the local player's
// house (player 0). Expects the session's player list and every house to
// exist.
void AssignHouses();

// Removes the computer houses beyond the number of computer players the game
// was set up with, and everything they own.
void RemoveUnusedComputerHouses();

// Gives every multiplayer house its starting position and units, and an MCV
// when bases are on. The units come from tables by tech level, the Allied or
// the Soviet list by the side the house acts like. `is_official_map` keeps the
// start
// positions to the first four waypoints when there are four players or fewer;
// an unofficial map picks among the first eight.
void CreateStartingUnits(bool is_official_map);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_AI_MULTIPLAYER_START_H_
