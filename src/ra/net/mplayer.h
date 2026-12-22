#ifndef CNC_RED_ALERT_RA_NET_MPLAYER_H_
#define CNC_RED_ALERT_RA_NET_MPLAYER_H_

#include "game/ui/gauge.h"
#include "game/ui/list_box.h"
#include "ra/core/defines.h"
#include "ra/net/session.h"

namespace ra {

GameType Select_MPlayer_Game();
void Clear_Listbox(game::ListBox* list);
// Gives a dialog's unit count gauge the range of counts that the Bases option
// allows, and sets it to the UnitCount option. The gauge runs from 0, so its
// value is the count less SessionClass::CountMin.
void ShowUnitCount(game::Gauge& gauge);
void Computer_Message();
int Surrender_Dialog(int text);
// Stalemate games.
int Surrender_Dialog(const char* text);
bool Determine_If_Using_DVD();
bool Using_DVD();
int Abort_Dialog();

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_NET_MPLAYER_H_
