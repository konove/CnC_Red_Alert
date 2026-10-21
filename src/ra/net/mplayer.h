#ifndef CNC_RED_ALERT_RA_NET_MPLAYER_H_
#define CNC_RED_ALERT_RA_NET_MPLAYER_H_

#include "ra/core/defines.h"
#include "ra/net/session.h"
#include "ra/ui/list_box.h"

namespace ra {

GameType Select_MPlayer_Game();
void Clear_Listbox(ListBox* list);
void Computer_Message();
int Surrender_Dialog(int text);
// Stalemate games.
int Surrender_Dialog(const char* text);
bool Determine_If_Using_DVD();
bool Using_DVD();
int Abort_Dialog();

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_NET_MPLAYER_H_
