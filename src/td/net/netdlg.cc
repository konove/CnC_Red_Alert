/*
**	Command & Conquer(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/* $Header:   F:\projects\c&c\vcs\code\netdlg.cpv   2.17   16 Oct 1995 16:52:26
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                         						  *
 *                 Project Name : Command & Conquer
 **
 *                                                                         						  *
 *                    File Name : NETDLG.CPP
 **
 *                                                                         						  *
 *                   Programmer : Bill Randolph
 **
 *                                                                         						  *
 *                   Start Date : January 23, 1995
 **
 *                                                                         						  *
 *                  Last Update : July 8, 1995 [BRR]
 **
 *                                                                         						  *
 *---------------------------------------------------------------------------------------------*
 *                                                                         						  *
 * These routines establish & maintain peer-to-peer connections between this
 *system				  * and all others in the game.  Each
 *system finds out the IPX address of the others,			  * and
 *forms a direct connection (IPXConnectionClass) to that system.  Systems are
 ** found out via broadcast queries.  Every system broadcasts its queries, and
 *every				  * system replies to queries it receives.  At
 *the point when the game owner signals				  * 'OK', every
 *system must know about all the other systems in the game.
 **
 *                                                                         						  *
 * How Bridges are handled:
 ** Currently, bridges are handled by specifying the destination IPX address of
 *the				  * "server" (game owner's system) on the
 *command-line.  This address is used to * derive a broadcast address to that
 *destination network, and this system's queries			  * are
 * broadcast over its network & the server's network; replies to the queries
 * come			  * with each system's IPX address attached, so once we
 * have the address, we can form			  * a connection with
 * any system on the bridged net.
 **
 *                                                                         						  *
 * The flaw in this plan is that we can only cross one bridge.  If there are 3
 *nets				  * bridged (A, B, & C), and the server is on
 *net B, and we're on net A, our broadcasts			  * will reach
 *nets A & B, but not C.  The way to circumvent this (if it becomes a problem)
 ** would be to have the server tell us what other systems are in its game, not
 *each				  * individual player's system.  Thus, each
 *system would find out about all the other systems	  * by interacting with
 *the game's owner system (this would be more involved than what
 ** I'm doing here).
 **
 *                                                                         						  *
 * Here's a list of all the different packets sent over the Global Channel:
 **
 *																															  *
 *	NET_QUERY_GAME
 ** (no other data)
 ** NET_ANSWER_GAME
 ** Name:					game owner's name
 ** GameInfo:			game's version & open state
 ** NET_QUERY_PLAYER
 ** Name:					name of game we want players to
 *respond for				  * NET_ANSWER_PLAYER
 ** Name:					player's name
 ** PlayerInfo:			info about player
 ** NET_QUERY_JOIN
 ** Name:					name of player wanting to join
 ** PlayerInfo:			player's requested house & color
 ** NET_CONFIRM_JOIN
 ** PlayerInfo:			approves player's house & color
 ** NET_REJECT_JOIN
 ** (no other data)
 ** NET_GAME_OPTIONS
 ** ScenarioInfo:		info about scenario
 ** NET_SIGN_OFF
 ** Name:					name of player signing off
 ** NET_PING
 ** (no other data)
 ** NET_GO
 ** Delay:            value of one-way response time, in frames               *
 * 																														  *
 *---------------------------------------------------------------------------------------------*
 * Functions: * Clear_Game_List -- Clears the game-name listbox & 'Games' Vector
 ** Clear_Player_List -- Clears the player-name listbox & Vector
 ** Destroy_Connection -- destroys the given connection
 ** Get_Join_Responses -- sends queries for the Join Dialog
 ** Get_NewGame_Responses -- processes packets for New Game dialog *
 *   Init_Network -- initializes network stuff
 ** Net_Join_Dialog -- lets user join an existing game, or start a new one
 ** Net_New_Dialog -- lets user start a new game
 ** Process_Global_Packet -- responds to remote queries
 ** Remote_Connect -- handles connecting this user to others
 ** Request_To_Join -- Sends a JOIN request packet to game owner
 ** Send_Join_Queries -- sends queries for the Join Dialog
 ** Shutdown_Network -- shuts down network stuff
 ** Compute_Name_CRC -- computes CRC from char string * Net_Reconnect_Dialog --
 *Draws/updates the network reconnect dialog                        *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/net/netdlg.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/cardinal.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/format.h"
#include "base/strings/number_parse.h"
#include "base/strings/safe_string.h"
#include "base/unaligned.h"
#include "engine/crypto/crc.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/net/ipxaddr.h"
#include "engine/net/ipxmgr.h"
#include "engine/platform/random_seed.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/edit_field.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/gauge.h"
#include "game/ui/input.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "td/assets/palette.h"
#include "td/assets/palettes.h"
#include "td/assets/screen.h"
#include "td/core/defines.h"
#include "td/core/special_flags.h"
#include "td/data/text.h"
#include "td/editor/mapedit.h"
#include "td/map/world.h"
#include "td/net/event.h"
#include "td/net/internet.h"
#include "td/net/ipxgconn.h"
#include "td/net/mplayer.h"
#include "td/net/network.h"
#include "td/net/nodename.h"
#include "td/net/queue.h"
#include "td/net/session.h"
#include "td/net/tcpip.h"
#include "td/objects/house.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"
#include "td/startup/init.h"
#include "td/startup/winstub.h"
#include "td/ui/colrlist.h"
#include "td/ui/dialog.h"
#include "td/ui/msgbox.h"
#include "td/ui/msglist.h"
#include "td/ui/ui_skin.h"

#ifdef _WIN32
#include "td/startup/ccdde.h"
#endif

namespace td {

using enum engine::window::KeyNumber;

// Which multiplayer colors the players in the game dialog have taken; nonzero
// means taken.
static int color_used[MAX_MPLAYER_COLORS];

#ifndef DEMO

/*---------------------------------------------------------------------------
The possible states of the join-game dialog
---------------------------------------------------------------------------*/
enum class JoinStateType {
  JOIN_REJECTED = -1,  // we've been rejected
  JOIN_NOTHING,        // we're not trying to join a game
  JOIN_WAIT_CONFIRM,   // we're asking to join, & waiting for confirmation
  JOIN_CONFIRMED,      // we've been confirmed
  JOIN_GAME_START,     // the game we've joined is starting
};
using enum JoinStateType;

/*---------------------------------------------------------------------------
The possible return codes from Get_Join_Responses()
---------------------------------------------------------------------------*/
enum class JoinEventType {
  EV_NONE,            // nothing happened
  EV_STATE_CHANGE,    // Join dialog is in a new state
  EV_NEW_GAME,        // a new game was detected
  EV_NEW_PLAYER,      // a new player was detected
  EV_PLAYER_SIGNOFF,  // a player has signed off
  EV_GAME_SIGNOFF,    // a gamed owner has signed off
  EV_GAME_OPTIONS,    // a game options packet was received
  EV_MESSAGE,         // a message was received
};
using enum JoinEventType;

// Size of the heap buffers holding the "xxx's Game" entries of the game list:
// a player name plus room for the surrounding text and brackets.
constexpr size_t kGameListItemSize = MPLAYER_NAME_MAX + 9;

/*
******************************** Prototypes *********************************
*/
static int Net_Join_Dialog();
static void Clear_Game_List(game::ListBox* gamelist);
static void Clear_Player_List(game::ListBox* playerlist);
static bool Request_To_Join(const char* playername, int join_index,
                            game::ListBox* playerlist, HousesType house,
                            int color);
static void Send_Join_Queries(int curgame, int gamenow, int playernow);
static JoinEventType Get_Join_Responses(JoinStateType* joinstate,
                                        game::ListBox* gamelist,
                                        ColorListClass* playerlist,
                                        int join_index);
static int Net_New_Dialog();
static JoinEventType Get_NewGame_Responses(ColorListClass* playerlist);
static int Net_Fake_New_Dialog();
static int Net_Fake_Join_Dialog();

/***********************************************************************************************
 * Init_Network -- initializes network stuff
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * true = Initialization OK, false = error
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
bool Init_Network() {
  /*------------------------------------------------------------------------
  This call allocates all necessary queue buffers and commands IPX to start
  listening on the Global Channel.
  ------------------------------------------------------------------------*/
  if (!TheNetwork().ipx().Init(TheSession().type() == GAME_INTERNET)) {
    return false;
  }

  /*------------------------------------------------------------------------
  Allocate our "meta-packet" buffer
  ------------------------------------------------------------------------*/
  if (TheNetwork().meta_packet().empty()) {
    TheNetwork().meta_packet().resize(sizeof(EventClass) * MAX_EVENTS);
  }

  // A bridge (TheNetwork().is_bridge()) needs no setup: the TCP transport
  // routes on its own.

  return true;

} /* end of Init_Network */

/***********************************************************************************************
 * Shutdown_Network -- shuts down network stuff
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * none.
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
void Shutdown_Network() {
//
// Note: The thought behind this section of code was that if the program
// terminates early, without an EventClass::EXIT event, it still needs to
// tell the other systems that it's gone, so it would send a SIGN_OFF packet.
// BUT, this causes a sync bug if the systems are running slow and this system
// is running ahead of the others; it will send the NET_SIGN_OFF >>before<<
// the other system execute their EventClass::EXIT event, and the other systems
// will kill the connection at some random Frame # & turn my stuff over to
// the computer possibly at different times.
// BRR, 10/29/96
//

  /*------------------------------------------------------------------------
  Delete our "meta-packet"
  ------------------------------------------------------------------------*/
TheNetwork().meta_packet().clear();
TheNetwork().meta_packet().shrink_to_fit();

/*------------------------------------------------------------------------
If I was in a game, I'm not now, so clear the game name
------------------------------------------------------------------------*/
base::At(TheSession().game_name(), 0) = 0;
}

/***********************************************************************************************
 * Process_Global_Packet -- responds to remote queries
 **
 *                                                                         						  *
 * The only commands from other systems this routine responds to are
 *NET_QUERY_GAME				  * and NET_QUERY_PLAYER.  The
 *other commands are too context-specific to be able
 ** to handle here, such as joining the game or signing off; but this routine
 *handles			  * the majority of the program's needs.
 **
 *                                                                         						  *
 * INPUT: * packet		ptr to packet to process
 ** address		source address of sender
 **
 *                                                                         						  *
 * OUTPUT: * true = packet was processed, false = wasn't
 **
 *                                                                         						  *
 * WARNINGS: * MPlayerName & MPlayerGameName must have been filled in before
 *this function				  * can be called.
 **
 *                                                                         						  *
 * HISTORY: * 02/15/1995 BR : Created. *
 *=============================================================================================*/
bool Process_Global_Packet(GlobalPacketType* packet,
                           engine::net::IPXAddressClass* address) {
  GlobalPacketType mypacket{};

  /*
  ---------------- Another system asking what game this is -----------------
  */
  if (packet->Command == NET_QUERY_GAME && !TheNetwork().stealth()) {
    /*.....................................................................
    If the game is closed, let every player respond, and let the sender of
    the query sort it all out.  This way, if the game's host exits the game,
    the game still shows up on other players' dialogs.
    If the game is open, only the game owner may respond.
    .....................................................................*/
    if (!std::string_view(TheSession().player_name()).empty() &&
        !std::string_view(TheSession().game_name()).empty() &&
        (!TheNetwork().is_open() ||
         (TheNetwork().is_open() &&
          (std::string_view(TheSession().player_name()) ==
           TheSession().game_name())))) {
      base::FillBytes(base::ObjectBytes(*packet), 0, sizeof(GlobalPacketType));

      mypacket.Command = NET_ANSWER_GAME;
      base::SafeCopy(mypacket.Name, TheSession().game_name());
#ifdef PATCH
      if (TheGameState().compatibility_v107()) {
        mypacket.UpdateData<GlobalPacketType::GameInfoData>(
            [&](GlobalPacketType::GameInfoData& d) { d.Version = 1; });
      } else {
        mypacket.UpdateData<GlobalPacketType::GameInfoData>(
            [&](GlobalPacketType::GameInfoData& d) { d.Version = 2; });
      }
#else
      mypacket.UpdateData<GlobalPacketType::GameInfoData>(
          [&](GlobalPacketType::GameInfoData& d) {
            d.Version = Version_Number();
          });
#endif
      mypacket.UpdateData<GlobalPacketType::GameInfoData>(
          [&](GlobalPacketType::GameInfoData& d) {
            d.IsOpen = TheNetwork().is_open();
          });

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(mypacket), sizeof(GlobalPacketType), 1, address);
    }
    return true;
  }
  /*
      ----------------- Another system asking what player I am -----------------
      */
  if (packet->Command == NET_QUERY_PLAYER &&
      (std::string_view(packet->Name) == TheSession().game_name()) &&
      !std::string_view(TheSession().game_name()).empty() &&
      !TheNetwork().stealth()) {
    base::FillBytes(base::ObjectBytes(*packet), 0, sizeof(GlobalPacketType));

    mypacket.Command = NET_ANSWER_PLAYER;
    base::SafeCopy(mypacket.Name, TheSession().player_name());
    mypacket.UpdateData<GlobalPacketType::PlayerInfoData>(
        [&](GlobalPacketType::PlayerInfoData& d) {
          d.House = TheSession().house();
          d.Color = static_cast<unsigned int>(TheSession().color_index());
          d.NameCRC = Compute_Name_CRC(TheSession().game_name());
        });

    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(mypacket), sizeof(GlobalPacketType), 1, address);
    return true;
  }
  return false;
}

/***********************************************************************************************
 * Destroy_Connection -- destroys the given connection
 **
 *                                                                         						  *
 * Call this routine when a connection goes bad, or another player signs off.
 **
 *                                                                         						  *
 * INPUT: * id			connection ID to destroy
 ** error		0 = user signed off; 1 = connection error; otherwise, no
 *error is shown.		  *
 *                                                                         						  *
 * OUTPUT: * none.
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 04/22/1995 BR : Created. *
 *=============================================================================================*/
void Destroy_Connection(int id, int error) {
  /*------------------------------------------------------------------------
  Create a message to display to the user
  ------------------------------------------------------------------------*/
  std::string message;
  if (error == 1) {
    message = base::FormatRuntime(Text_String(TXT_CONNECTION_LOST),
                                  TheNetwork().ipx().Connection_Name(id));
  } else if (error == 0) {
    message = base::FormatRuntime(Text_String(TXT_LEFT_GAME),
                                  TheNetwork().ipx().Connection_Name(id));
  }

  if (!message.empty()) {
    TheSession().messages().Add_Message(
        message.data(),
        base::At(TheSession().text_colors(),
                 static_cast<int>(
                     MPlayerID_To_ColorIndex(static_cast<unsigned char>(id)))),
        FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_FULLSHADOW, 600, 0,
        0);
    TheMap().Flag_To_Redraw(false);
  }

  /*------------------------------------------------------------------------
  Delete the IPX connection, shift the MPlayerID's & MPlayerHouses' back one.
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Delete_Connection(id);

  for (int i = 0; i < TheSession().player_count(); i++) {
    if (base::At(TheSession().player_ids(), i) ==
        static_cast<unsigned char>(id)) {
      /*..................................................................
      Turn the player's house over to the computer's AI
      ..................................................................*/
      const HousesType house = base::At(TheSession().player_houses(), i);
      HouseClass* housep = HouseClass::As_Pointer(house);
      housep->IsHuman = false;
      housep->IsStarted = true;

      /*..................................................................
      Move arrays back by one
      ..................................................................*/
      for (int j = i; j < TheSession().player_count() - 1; j++) {
        base::At(TheSession().player_ids(), j) =
            base::At(TheSession().player_ids(), j + 1);
        base::At(TheSession().player_houses(), j) =
            base::At(TheSession().player_houses(), j + 1);
        base::SafeCopy(base::At(TheSession().player_names(), j),
                       base::At(TheSession().player_names(), j + 1));
        base::At(TheSession().their_process_time(), j) =
            base::At(TheSession().their_process_time(), j + 1);
      }
    }
  }

  TheSession().player_count()--;

  /*------------------------------------------------------------------------
  If we're the last player left, tell the user.
  ------------------------------------------------------------------------*/
  if (TheSession().player_count() == 1) {
    message = Text_String(TXT_JUST_YOU_AND_ME);
    TheSession().messages().Add_Message(
        message.data(),
        base::At(TheSession().text_colors(),
                 static_cast<int>(
                     MPlayerID_To_ColorIndex(static_cast<unsigned char>(id)))),
        FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_FULLSHADOW, 600, 0,
        0);
    TheMap().Flag_To_Redraw(false);
  }

} /* end of Destroy_Connection */

/***********************************************************************************************
 * Remote_Connect -- handles connecting this user to others
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * true = connections established; false = not
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
bool Remote_Connect() {

  /*------------------------------------------------------------------------
  Init network timing parameters; these values should work for both a "real"
  network, and a simulated modem network (ie Kali)
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Set_Timing(30,    // retry 2 times per second
                                -1,    // ignore max retries
                                600);  // give up after 10 seconds

  /*------------------------------------------------------------------------
  Save the original value of the NetStealth flag, so we can turn stealth
  off for now (during this portion of the dialogs, we must show ourselves)
  ------------------------------------------------------------------------*/
  const bool stealth =
      TheNetwork().stealth();  // original state of NetStealth flag
  TheNetwork().stealth() = false;

  /*------------------------------------------------------------------------
  Init my game name to 0-length, since I haven't joined any game yet.
  ------------------------------------------------------------------------*/
  base::At(TheSession().game_name(), 0) = 0;

  /*------------------------------------------------------------------------
  The game is now "open" for joining.  Close it as soon as we exit this
  routine.
  ------------------------------------------------------------------------*/
  TheNetwork().is_open() = true;

  /*------------------------------------------------------------------------
  Read the default values from the INI file
  ------------------------------------------------------------------------*/
  Read_MultiPlayer_Settings();

  /*------------------------------------------------------------------------
  Keep looping until something useful happens.
  ------------------------------------------------------------------------*/
  while (true) {
    /*---------------------------------------------------------------------
    Pop up the network Join/New dialog
    ---------------------------------------------------------------------*/
    const int rc = Net_Join_Dialog();

    /*---------------------------------------------------------------------
    -1 = user selected Cancel
    ---------------------------------------------------------------------*/
    if (rc == -1) {
      TheNetwork().stealth() = stealth;
      TheNetwork().is_open() = false;
      return false;
    }
    /*---------------------------------------------------------------------
          0 = user has joined an existing game; save values & return
          ---------------------------------------------------------------------*/
    if (rc == 0) {
      Write_MultiPlayer_Settings();
      TheNetwork().stealth() = stealth;
      TheNetwork().is_open() = false;

      return true;
    }
    /*---------------------------------------------------------------------
          1 = user requests New Network Game
          ---------------------------------------------------------------------*/
    if ((rc == 1) && Net_New_Dialog()) {
      /*..................................................................
      Pop up the New Network Game dialog; if user selects OK, return
      'true'; otherwise, return to the Join Dialog.
      ..................................................................*/
      Write_MultiPlayer_Settings();
      TheNetwork().is_open() = false;
      TheNetwork().stealth() = stealth;
      TheNetwork().is_open() = false;

      return true;
    }
  }
}

/***********************************************************************************************
 * Remote_Connect -- handles connecting this host to the server in an internet
 *game 			    *
 *                                                                         						    *
 * INPUT: * none.
 **
 *                                                                         						    *
 * OUTPUT: * true = connections established; false = not
 **
 *                                                                         						    *
 * WARNINGS: * none.
 **
 *                                                                         						    *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
bool Server_Remote_Connect() {

  /*------------------------------------------------------------------------
  Init network timing parameters; these values should work for both a "real"
  network, and a simulated modem network (ie Kali)
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Set_Timing(30,    // retry 2 times per second
                                -1,    // ignore max retries
                                600);  // give up after 10 seconds

  /*------------------------------------------------------------------------
  Save the original value of the NetStealth flag, so we can turn stealth
  off for now (during this portion of the dialogs, we must show ourselves)
  ------------------------------------------------------------------------*/
  const bool stealth =
      TheNetwork().stealth();  // original state of NetStealth flag
  TheNetwork().stealth() = false;

  /*------------------------------------------------------------------------
  The game is now "open" for joining.  Close it as soon as we exit this
  routine.
  ------------------------------------------------------------------------*/
  TheNetwork().is_open() = true;

  /*------------------------------------------------------------------------
  Read the default values from the INI file
  ------------------------------------------------------------------------*/
  Read_MultiPlayer_Settings();

  if (!Net_Fake_New_Dialog()) {
    Write_MultiPlayer_Settings();
    return false;
  }

  TheNetwork().is_open() = false;
  TheNetwork().stealth() = stealth;
  Write_MultiPlayer_Settings();
  return true;
}

/***********************************************************************************************
 * Client_Remote_Connect -- handles connecting this client to the server in an
 *internet game   *
 *                                                                         						    *
 * INPUT: * none.
 **
 *                                                                         						    *
 * OUTPUT: * true = connections established; false = not
 **
 *                                                                         						    *
 * WARNINGS: * none.
 **
 *                                                                         						    *
 * HISTORY: * 02/14/1995 ST : Created. *
 *=============================================================================================*/
bool Client_Remote_Connect() {

  /*------------------------------------------------------------------------
  Init network timing parameters; these values should work for both a "real"
  network, and a simulated modem network (ie Kali)
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Set_Timing(30,    // retry 2 times per second
                                -1,    // ignore max retries
                                600);  // give up after 10 seconds

  /*------------------------------------------------------------------------
  Save the original value of the NetStealth flag, so we can turn stealth
  off for now (during this portion of the dialogs, we must show ourselves)
  ------------------------------------------------------------------------*/
  const bool stealth =
      TheNetwork().stealth();  // original state of NetStealth flag
  TheNetwork().stealth() = false;

  /*------------------------------------------------------------------------
  The game is now "open" for joining.  Close it as soon as we exit this
  routine.
  ------------------------------------------------------------------------*/
  TheNetwork().is_open() = true;

  /*------------------------------------------------------------------------
  Read the default values from the INI file
  ------------------------------------------------------------------------*/
  Read_MultiPlayer_Settings();

  /*---------------------------------------------------------------------
  Pop up the network Join/New dialog
  ---------------------------------------------------------------------*/
  const int rc = Net_Fake_Join_Dialog();
  Write_MultiPlayer_Settings();

  TheNetwork().stealth() = stealth;
  TheNetwork().is_open() = false;

  return rc != -1;
}

/***********************************************************************************************
 * Net_Join_Dialog -- lets user join an existing game or start a new one
 **
 *                                                                         						  *
 * This dialog displays an edit field for the player's name, and a list of all
 *non-stealth-	  * mode games.  Clicking once on a game name displays a list of
 *who's in that game.  Clicking  * "New" takes the user to the Net_New dialog,
 *where he waits for other users to join his		  * game.  All other
 *input is done through this dialog.
 **
 *                                                                         						  *
 * The dialog has several "states":
 **
 *                                                                         						  *
 * 1) Initially, it waits for the user to fill in his/her name and then to
 *select Join or New; * if New is selected, this dialog is exited.
 **
 *                                                                         						  *
 *	2) If Join is selected, the Join & New buttons are removed, but the
 *Cancel button remains.  * The join request is transmitted to the game's owner,
 *and the message "Waiting for		  * Confirmation" is displayed, until a
 *confirmation or denial is received from the game's	  * owner.  The user may
 *click Cancel at this point to cancel the join request.
 ** (Once Join is selected, the name editing field is disabled, and becomes a
 *display-only	  * field.  If cancel is selected, it reappears as an edit
 *field.) The user can still click  * around & see who's in which games.
 **
 *                                                                         						  *
 *	3) If the join request is denied, the dialog re-initializes to its
 *pre-join state; the		  * Join & New buttons reappear, & the Name
 *field is available again.
 **
 *                                                                         						  *
 * 4) If join confirmation is obtained, the message just changes to "Confirmed.
 *Waiting for	  * Entry Signal." or some such nonsense.  The user can still
 *click around & see who's		  * in which games.
 **
 *                                                                         						  *
 * Any game running in Stealth mode won't show up on this dialog.
 **
 *                                                                         						  *
 *    ┌───────────────────────────────────────────────────┐
 ** │                 Network Games                     │
 ** │                                                   │
 ** │              Your Name: ____________              │
 ** │                  House: [GDI] [NOD]               │
 ** │          Desired Color: [ ][ ][ ][ ]              │
 ** │                                                   │
 ** │            Games                 Players          │
 ** │ ┌──────────────────────┬─┐ ┌──────────────────┬─┐ │
 ** │ │(Bill's Game         )│↑│ │ Peter Parker GDI │↑│ │
 ** │ │ Peter Parker's Game  ├─┤ │ Mary Jane    GDI ├─┤ │
 ** │ │(Magnum PI's Game    )│ │ │ JJ Jameson   NOD │ │ │
 ** │ │                      ├─┤ │                  ├─┤ │
 ** │ │                      │↓│ │                  │↓│ │
 ** │ └──────────────────────┴─┘ └──────────────────┴─┘ │
 ** │           Scenario: Big Long Description          │
 ** │                Starting Credits: xxxx             │
 ** │          Count: ---          Level: ---           │
 ** │          Bases: ON          Crates: ON            │
 ** │       Tiberium: ON      AI Players: ON            │
 ** │                                                   │
 ** │            [Join]  [Cancel]    [New]              │
 ** │  ┌─────────────────────────────────────────────┐  │
 ** │  │                                             │  │
 ** │  │                                             │  │
 ** │  └─────────────────────────────────────────────┘  │
 ** │                  [Send Message]                   │
 ** └───────────────────────────────────────────────────┘
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * -1 = cancel, 0 = OK, 1 = New net game requested
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
static int Net_Join_Dialog() {
  PixelView& view = TheScreen().visible_view();
  const int factor = view.width() == 320 ? 1 : 2;
  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  /* ###Change collision detected! C:\PROJECTS\CODE\NETDLG.CPP... */
  const int d_dialog_w = 287 * factor;                       // dialog width
  const int d_dialog_h = 198 * factor;                       // dialog height
  const int d_dialog_x = ((320 * factor) - d_dialog_w) / 2;  // dialog x-coord
  const int d_dialog_y = ((200 * factor) - d_dialog_h) / 2;  // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);     // center x-coord

  const int d_txt6_h = (6 * factor) + 1;  // ht of 6-pt text
  const int d_margin1 = 5 * factor;       // large margin
  const int d_margin2 = 2 * factor;       // small margin

  const int d_name_w = 70 * factor;
  const int d_name_h = 9 * factor;
  const int d_name_x = d_dialog_cx - (10 * factor);
  const int d_name_y = d_dialog_y + d_margin1 + d_txt6_h + d_txt6_h;

  const int d_gdi_w = 30 * factor;
  const int d_gdi_h = 9 * factor;
  const int d_gdi_x = d_dialog_cx - (10 * factor);
  const int d_gdi_y = d_name_y + d_name_h + d_margin2;

  const int d_nod_w = 30 * factor;
  const int d_nod_h = 9 * factor;
  const int d_nod_x = d_gdi_x + d_gdi_w;
  const int d_nod_y = d_name_y + d_name_h + d_margin2;

  const int d_color_w = 10 * factor;
  const int d_color_h = 9 * factor;
  const int d_color_y = d_nod_y + d_nod_h + d_margin2;

  const int d_gamelist_w = 160 * factor;
  const int d_gamelist_h = 27 * factor;
  const int d_gamelist_x = d_dialog_x + d_margin1;
  const int d_gamelist_y = d_color_y + d_color_h + d_margin1 + d_txt6_h;

  const int d_playerlist_w = 106 * factor;
  const int d_playerlist_h = 27 * factor;
  const int d_playerlist_x =
      d_dialog_x + d_dialog_w - d_margin1 - d_playerlist_w;
  const int d_playerlist_y = d_color_y + d_color_h + d_margin1 + d_txt6_h;

  const int d_msg1_y = d_gamelist_y + d_gamelist_h + d_margin1;
  const int d_msg2_y = d_msg1_y + d_txt6_h;
  const int d_msg3_y = d_msg2_y + d_txt6_h;
  const int d_msg4_y = d_msg3_y + d_txt6_h;
  const int d_msg5_y = d_msg4_y + d_txt6_h;

  const int d_join_w = 40 * factor;
  const int d_join_h = 9 * factor;
  const int d_join_x = d_dialog_x + (d_dialog_w / 6) - (d_join_w / 2);
  const int d_join_y = d_msg5_y + d_txt6_h + d_margin1;

#if (defined(GERMAN) || defined(FRENCH))
  int d_cancel_w = 50 * factor;
#else
  const int d_cancel_w = 40 * factor;
#endif
  const int d_cancel_h = 9 * factor;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_msg5_y + d_txt6_h + d_margin1;

  const int d_new_w = 40 * factor;
  const int d_new_h = 9 * factor;
  const int d_new_x = d_dialog_x + (d_dialog_w * 5 / 6) - (d_new_w / 2);
  const int d_new_y = d_msg5_y + d_txt6_h + d_margin1;

  const int d_message_w = d_dialog_w - (d_margin1 * 2);
  const int d_message_h = 34 * factor;
  const int d_message_x = d_dialog_x + d_margin1;
  const int d_message_y = d_cancel_y + d_cancel_h + d_margin1;

  const int d_send_w = 80 * factor;
  const int d_send_h = 9 * factor;
  const int d_send_x = d_dialog_cx - (d_send_w / 2);
  const int d_send_y = d_message_y + d_message_h + d_margin2;

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonName = 100;
  constexpr int kButtonGdi = 101;
  constexpr int kButtonNod = 102;
  constexpr int kButtonGamelist = 103;
  constexpr int kButtonPlayerlist = 104;
  constexpr int kButtonJoin = 105;
  constexpr int kButtonCancel = 106;
  constexpr int kButtonNew = 107;
  constexpr int kButtonSend = 108;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_MESSAGE = 1,
    REDRAW_COLORS = 2,
    REDRAW_BUTTONS = 3,
    REDRAW_BACKGROUND = 4,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  engine::window::KeyNumber input = KN_NONE;
  const int cbox_x[] = {d_gdi_x,
                        d_gdi_x + d_color_w,
                        d_gdi_x + (d_color_w * 2),
                        d_gdi_x + (d_color_w * 3),
                        d_gdi_x + (d_color_w * 4),
                        d_gdi_x + (d_color_w * 5)};

  JoinStateType joinstate = JOIN_NOTHING;  // current "state" of this dialog
  char namebuf[MPLAYER_NAME_MAX] = {0};    // buffer for player's name
  const int tabs[] = {77 * factor};        // tabs for player list box
  int game_index = -1;                     // index of currently-selected game
  int join_index = -1;                     // index of game we're joining
  int rc = 0;                              // -1 = user cancelled, 1 = New
  int i = 0;
  int j = 0;  // loop counter
  char txt[80];
  const char* p = nullptr;
  int parms_received = 0;  // 1 = game options received
  int found = 0;

  unsigned char tmp_id[MAX_PLAYERS] =
      {};                    // temp storage for sorting player ID's
  int min_index = 0;         // for sorting player ID's
  unsigned char min_id = 0;  // for sorting player ID's
  unsigned char id = 0;      // connection ID
  char item[kGameListItemSize];
  int64_t starttime = 0;


  int message_length = 0;
  int sent_so_far = 0;
  uint16_t magic_number = 0;
  uint16_t crc = 0;

  std::span<const std::byte> up_button;
  std::span<const std::byte> down_button;

  if (TheGameState().in_main_loop()) {
    up_button = Hires_Retrieve("BTN-UP.SHP");
    down_button = Hires_Retrieve("BTN-DN.SHP");
  } else {
    up_button = Hires_Retrieve("BTN-UP2.SHP");
    down_button = Hires_Retrieve("BTN-DN2.SHP");
  }

  /*........................................................................
  Buttons
  ........................................................................*/
  game::GadgetList commands;  // button list

  game::EditField name_edt(kUiSkin, kButtonName, namebuf, MPLAYER_NAME_MAX,
                           FontType::k6PointGradient,
                           TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                           base::Point{d_name_x, d_name_y}, d_name_w, d_name_h,
                           game::EditField::kAlphanumeric);

  game::TextButton gdibtn(kUiSkin, kButtonGdi, TXT_G_D_I,
                          FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{d_gdi_x, d_gdi_y}, d_gdi_w, d_gdi_h);

  game::TextButton nodbtn(kUiSkin, kButtonNod, TXT_N_O_D,
                          FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{d_nod_x, d_nod_y}, d_nod_w, d_nod_h);

  game::ListBox gamelist(
      kUiSkin, kButtonGamelist,
      base::Rect{d_gamelist_x, d_gamelist_y, d_gamelist_w, d_gamelist_h},
      FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW, up_button,
      down_button);

  ColorListClass playerlist(kUiSkin, kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            FontType::k6PointGradient,
                            TPF_USE_GRAD_PAL | TPF_NOSHADOW, up_button,
                            down_button);

  game::TextButton joinbtn(kUiSkin, kButtonJoin, TXT_JOIN,
                           FontType::k6PointGradient,
                           TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
#ifdef FRENCH
                           base::Point{d_join_x, d_join_y});
#else
                           base::Point{d_join_x, d_join_y}, d_join_w, d_join_h);
#endif

  game::TextButton cancelbtn(
      kUiSkin, kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      // #if (GERMAN | FRENCH)
      //		d_cancel_x, d_cancel_y);
      // #else
      base::Point{d_cancel_x, d_cancel_y}, d_cancel_w, d_cancel_h);
  // #endif

  game::TextButton newbtn(kUiSkin, kButtonNew, TXT_NEW,
                          FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{d_new_x, d_new_y}, d_new_w, d_new_h);

  game::TextButton sendbtn(kUiSkin, kButtonSend, TXT_SEND_MESSAGE,
                           FontType::k6PointGradient,
                           TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                           // #if (GERMAN | FRENCH)
                           //		d_send_x, d_send_y);
                           // #else
                           base::Point{d_send_x, d_send_y}, d_send_w, d_send_h);
  // #endif

  playerlist.set_tabs(tabs);

  /*
  ----------------------------- Various Inits ------------------------------
  */
  TheSession().color_index() =
      TheSession().preferred_color();  // init my preferred color
  base::SafeCopy(namebuf, TheSession().player_name());  // set my name
  name_edt.SetBuffer(namebuf, MPLAYER_NAME_MAX);
  name_edt.set_color(
      base::At(TheSession().text_colors(), TheSession().color_index()));

  playerlist.Set_Selected_Style(ColorListClass::SELECT_NONE);

  if (TheSession().house() == HOUSE_GOOD) {
    gdibtn.TurnOn();
  } else {
    nodbtn.TurnOn();
  }

  TheSession().messages().Init(d_message_x + 2, d_message_y + 2, 4,
                               MAX_MESSAGE_LENGTH, d_txt6_h);

  /*
  --------------------------- Send network query ---------------------------
  */
  Send_Join_Queries(game_index, 1, 0);

  Load_Title_Page(true);
  Set_Palette(ThePalettes().title_palette());

  game::TheMouse().ForceShow();

  /*
  ---------------------------- Processing loop -----------------------------
  */
  while (process) {

    /*
    ...................... Refresh display if needed ......................
    */
    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();
      const TextPrinter label(
          view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                 TPF_USE_GRAD_PAL | TPF_NOSHADOW});
      const TextPrinter right_label = label.With(TPF_RIGHT);
      const TextPrinter centered = label.With(TPF_CENTER);
      /*
      .................. Redraw backgound & dialog box ...................
      */
      if (display >= REDRAW_BACKGROUND) {
        Load_Title_Page(true);
        Set_Palette(ThePalettes().title_palette());

        Dialog_Box(view, d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        Draw_Caption(view, TXT_JOIN_NETWORK_GAME, d_dialog_x, d_dialog_y,
                     d_dialog_w);

        right_label.Print(TXT_YOUR_NAME, {d_name_x - 5, d_name_y + 1});

        right_label.Print(TXT_SIDE_COLON, {d_gdi_x - 5, d_gdi_y + 1});

        right_label.Print(TXT_COLOR_COLON,
                          {base::At(cbox_x, 0) - 5, d_color_y + 1});

        centered.Print(TXT_GAMES, {d_gamelist_x + (d_gamelist_w / 2),
                                   d_gamelist_y - d_txt6_h});

        centered.Print(TXT_PLAYERS, {d_playerlist_x + (d_playerlist_w / 2),
                                     d_playerlist_y - d_txt6_h});

        /*...............................................................
        Join-state-specific labels:
        ...............................................................*/
        if (joinstate > JOIN_NOTHING) {
          label.Print(namebuf, {d_name_x, d_name_y + 1});
          if (TheSession().house() == HOUSE_GOOD) {
            label.Print(TXT_G_D_I, {d_gdi_x, d_gdi_y + 1});
          } else {
            label.Print(TXT_N_O_D, {d_gdi_x, d_gdi_y + 1});
          }
        }

        /*
        .................... Rebuild the button list ....................
        */
        commands.Clear();

        commands.Add(cancelbtn);
        commands.Add(gamelist);
        commands.Add(playerlist);
        /*...............................................................
        Only add the name edit field, the House, Join & New buttons if
        we're doing nothing, or we've just been rejected.
        ...............................................................*/
        if (joinstate <= JOIN_NOTHING) {
          commands.Add(gdibtn);
          commands.Add(nodbtn);
          commands.Add(name_edt);
          commands.Add(joinbtn);
          commands.Add(newbtn);
        }
        if (joinstate == JOIN_CONFIRMED) {
          commands.Add(sendbtn);
        }
      }
      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        commands.DrawAll(view);
      }

      /*..................................................................
      Draw the color boxes
      ..................................................................*/
      if (display >= REDRAW_COLORS) {
        for (i = 0; i < MAX_MPLAYER_COLORS; i++) {
          view.FillRect(
              base::Rect::FromCorners(base::At(cbox_x, i) + 1, d_color_y + 1,
                                      base::At(cbox_x, i) + 1 + d_color_w - 2,
                                      d_color_y + 1 + d_color_h - 2),
              base::At(TheSession().graphic_colors(), i));

          if (i == TheSession().color_index()) {
            Draw_Box(view, base::At(cbox_x, i), d_color_y, d_color_w, d_color_h,
                     BOXSTYLE_GREEN_DOWN, false);
          } else {
            Draw_Box(view, base::At(cbox_x, i), d_color_y, d_color_w, d_color_h,
                     BOXSTYLE_GREEN_RAISED, false);
          }
        }
      }

      /*..................................................................
      Draw the message:
      - Erase an old message first
      - If we're in a game, print the game options (if they've been
        received)
      - If we've been rejected from a game, print that message
      ..................................................................*/
      if (display >= REDRAW_MESSAGE) {
        Draw_Box(view, d_message_x, d_message_y, d_message_w, d_message_h,
                 BOXSTYLE_GREEN_BORDER, true);
        TheSession().messages().Draw(view);

        view.FillRect(base::Rect{d_dialog_x + 2, d_msg1_y, d_dialog_w - 6,
                                 d_msg5_y + d_txt6_h - d_msg1_y},
                      game::kBlack);

        if (joinstate == JOIN_CONFIRMED && parms_received) {
          /*............................................................
          Scenario title
          ............................................................*/
          p = Text_String(TXT_SCENARIO_COLON);
          if (TheSession().scenario_index() != -1) {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                           base::At(TheSession().scenarios(),
                                    TheSession().scenario_index()));

            centered.Print(txt, {d_dialog_cx, d_msg1_y});
          } else {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                           Text_String(TXT_NOT_FOUND));

            TextPrinter(view, {kCcNodColor, game::kTransparentBlack,
                               FontType::k6PointGradient,
                               TPF_USE_GRAD_PAL | TPF_NOSHADOW | TPF_CENTER})
                .Print(txt, {d_dialog_cx, d_msg1_y});
          }

          /*............................................................
          # of credits
          ............................................................*/
          p = Text_String(TXT_START_CREDITS_COLON);
          absl::SNPrintF(txt, sizeof(txt), "%s %d", p, TheSession().credits());
          centered.Print(txt, {d_dialog_cx, d_msg2_y});

          // The labels below are measured in the font they print in.
          const FontStyle label_font = TextFontStyle(
              FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW);

          /*............................................................
          Count & Level values
          ............................................................*/
          p = Text_String(TXT_COUNT);
          absl::SNPrintF(txt, sizeof(txt), "%s %d", p,
                         TheSession().unit_count());
          label.Print(txt, {d_dialog_x + (d_dialog_w / 4) -
                                StringPixelWidth(label_font, p),
                            d_msg3_y});

          p = Text_String(TXT_LEVEL);
          if (TheWorld().build_level() <= MPLAYER_BUILD_LEVEL_MAX) {
            absl::SNPrintF(txt, sizeof(txt), "%s %d", p,
                           TheWorld().build_level());
          } else {
            absl::SNPrintF(txt, sizeof(txt), "%s **", p);
          }
          label.Print(txt, {d_dialog_x + d_dialog_w - (d_dialog_w / 4) -
                                StringPixelWidth(label_font, p),
                            d_msg3_y});

          /*............................................................
          Bases
          ............................................................*/
          p = Text_String(TXT_BASES_COLON);
          if (TheSession().bases()) {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_ON));
          } else {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_OFF));
          }
          label.Print(txt, {d_dialog_x + (d_dialog_w / 4) -
                                StringPixelWidth(label_font, p),
                            d_msg4_y});

          /*............................................................
          Tiberium
          ............................................................*/
          p = Text_String(TXT_TIBERIUM_COLON);
          if (TheSession().tiberium()) {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_ON));
          } else {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_OFF));
          }

          label.Print(txt, {d_dialog_x + (d_dialog_w / 4) -
                                StringPixelWidth(label_font, p),
                            d_msg5_y});

          /*............................................................
          Goody boxes
          ............................................................*/
          p = Text_String(TXT_CRATES_COLON);
          if (TheSession().crates()) {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_ON));
          } else {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_OFF));
          }

          label.Print(txt, {d_dialog_x + d_dialog_w - (d_dialog_w / 4) -
                                StringPixelWidth(label_font, p),
                            d_msg4_y});

          /*............................................................
          Computer AI players
          ............................................................*/
          if (TheSpecialFlags().capture_the_flag) {
            p = Text_String(TXT_CAPTURE_THE_FLAG_COLON);
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_ON));
          } else {
            p = Text_String(TXT_AI_PLAYERS_COLON);
            if (TheSession().ghosts()) {
              absl::SNPrintF(txt, sizeof(txt), "%s %s", p, Text_String(TXT_ON));
            } else {
              absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                             Text_String(TXT_OFF));
            }
          }
          label.Print(txt, {d_dialog_x + d_dialog_w - (d_dialog_w / 4) -
                                StringPixelWidth(label_font, p),
                            d_msg5_y});

        } else {
          /*...............................................................
          Rejection notice
          ...............................................................*/
          if (joinstate == JOIN_REJECTED) {
            centered.Print(TXT_REQUEST_DENIED, {d_dialog_cx, d_msg3_y});
          }
        }
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    const engine::window::InputEvent input_event = commands.Input(view);
    input = input_event.key;

    /*
    ---------------------------- Process input ----------------------------
    */
    // The player clicks on a color button; once joined to a game, the color is
    // fixed.
    if (input_event.IsPress(engine::window::MouseButton::kLeft) &&
        (joinstate <= JOIN_NOTHING && input_event.x > base::At(cbox_x, 0) &&
         input_event.x < base::At(cbox_x, MAX_MPLAYER_COLORS - 1) + d_color_w &&
         input_event.y > d_color_y && input_event.y < d_color_y + d_color_h)) {
      TheSession().preferred_color() =
          (input_event.x - base::At(cbox_x, 0)) / d_color_w;
      TheSession().color_index() = TheSession().preferred_color();

      name_edt.set_color(
          base::At(TheSession().text_colors(), TheSession().color_index()));
      name_edt.FlagToRedraw();

      display = REDRAW_COLORS;
    }

    switch (static_cast<int>(input)) {
      /*------------------------------------------------------------------
      User clicks on the game list:
      - If we've joined a game, don't allow the selected item to change;
      otherwise:
      - Clear the player list
      - Send an immediate player query
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonGamelist):
        if (joinstate == JOIN_CONFIRMED) {
          gamelist.SelectItem(game_index);
        } else {
          if (gamelist.selected_index() != game_index) {
            Clear_Player_List(&playerlist);
            game_index = gamelist.selected_index();
            Send_Join_Queries(game_index, 0, 1);
          }
        }
        break;

      /*------------------------------------------------------------------
      House Buttons: set the player's desired House
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonGdi):
        TheSession().house() = HOUSE_GOOD;
        gdibtn.TurnOn();
        nodbtn.TurnOff();
        break;

      case engine::window::ButtonKey(kButtonNod):
        TheSession().house() = HOUSE_BAD;
        gdibtn.TurnOff();
        nodbtn.TurnOn();
        break;

      /*------------------------------------------------------------------
      JOIN: send a join request packet & switch to waiting-for-confirmation
      mode.  (Request_To_Join fills in MPlayerName with my namebuf.)
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonJoin):
        name_edt.ClearFocus();
        name_edt.FlagToRedraw();

        join_index = gamelist.selected_index();
        parms_received = 0;
        if (Request_To_Join(namebuf, join_index, &playerlist,
                            TheSession().house(), TheSession().color_index())) {
          joinstate = JOIN_WAIT_CONFIRM;
        } else {
          display = REDRAW_ALL;
        }
        break;

      /*------------------------------------------------------------------
      CANCEL: send a SIGN_OFF
      - If we're part of a game, stay in this dialog; otherwise, exit
      ------------------------------------------------------------------*/
      case KN_ESC:
        if (TheSession().messages().Get_Edit_Buf() != nullptr) {
          TheSession().messages().Input(input);
          display = REDRAW_MESSAGE;
          break;
        }
        [[fallthrough]];
      case engine::window::ButtonKey(kButtonCancel):
        base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                        sizeof(GlobalPacketType));

        TheNetwork().global_packet().Command = NET_SIGN_OFF;
        base::SafeCopy(TheNetwork().global_packet().Name,
                       TheSession().player_name());

        /*...............................................................
        If we're joined to a game, make extra sure the other players in
        that game know I'm exiting; send my SIGN_OFF as an ack-required
        packet.  Do not send this packet to myself (index 0).
        ...............................................................*/
        if (joinstate == JOIN_CONFIRMED) {
          //
          // Remove myself from the player list box
          //
          if (playerlist.Count()) {  // added: BRR 6/14/96
            playerlist.RemoveItem(0);
            playerlist.FlagToRedraw();
          }

          //
          // Remove myself from the Players list
          //
          if (std::ssize(TheNetwork().players())) {  // added: BRR 6/14/96
            TheNetwork().players().erase(TheNetwork().players().begin());
          }

          for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
            TheNetwork().ipx().Send_Global_Message(
                base::ObjectBytes(TheNetwork().global_packet()),
                sizeof(GlobalPacketType), 1,
                &TheNetwork().players().at(base::ToSize(i))->Address);
            TheNetwork().ipx().Service();
          }
        }

        /*...............................................................
        Now broadcast my SIGN_OFF so other players looking at this game
        know I'm leaving.
        ...............................................................*/
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);

        if (TheNetwork().is_bridge()) {
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
        }

        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

        if (joinstate != JOIN_CONFIRMED) {
          process = false;
          rc = -1;
        } else {
          base::At(TheSession().game_name(), 0) = 0;
          joinstate = JOIN_NOTHING;
          display = REDRAW_ALL;
        }
        break;

      /*------------------------------------------------------------------
      NEW: bail out with return code 1
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonNew):
        /*
        .................. Force user to enter a name ...................
        */
        if (std::string_view(namebuf).empty()) {
          MessageDialog().Process(TXT_NAME_ERROR);
          display = REDRAW_ALL;
          break;
        }
        /*
        ..................... Ensure name is unique .....................
        */
        found = 0;
        for (i = 0; i < std::ssize(TheNetwork().games()); i++) {
          if (absl::EqualsIgnoreCase(
                  TheNetwork().games().at(base::ToSize(i))->Name, namebuf)) {
            found = 1;
            MessageDialog().Process(TXT_GAMENAME_MUSTBE_UNIQUE);
            display = REDRAW_ALL;
            break;
          }
        }
        if (found) {
          break;
        }
        /*
        .................... Save player & game name ....................
        */
        base::SafeCopy(TheSession().player_name(), namebuf);
        base::SafeCopy(TheSession().game_name(), namebuf);

        name_edt.ClearFocus();
        name_edt.FlagToRedraw();

        rc = 1;
        process = false;
        break;

      /*------------------------------------------------------------------
      Default: manage the inter-player messages
      ------------------------------------------------------------------*/
      default:
        /*...............................................................
        F4/SEND/'M' = edit a message
        ...............................................................*/
        if (TheSession().messages().Get_Edit_Buf() == nullptr) {
          if ((input == KN_M && joinstate == JOIN_CONFIRMED) ||
              input == engine::window::ButtonKey(kButtonSend) ||
              input == KN_F4) {
            base::FillBytes(base::ObjectBytes(txt), 0, 80);

            base::SafeCopy(txt, Text_String(TXT_TO_ALL));  // "To All:"

            TheSession().messages().Add_Edit(
                base::At(TheSession().text_colors(),
                         TheSession().color_index()),
                FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_FULLSHADOW,
                txt, d_message_w - (70 * factor));

            if (joinstate <= JOIN_NOTHING) {
              name_edt.ClearFocus();
              name_edt.FlagToRedraw();
            }

            display = REDRAW_MESSAGE;

            break;
          }
        } else if (input == engine::window::ButtonKey(kButtonSend)) {
          /*...............................................................
          If we're already editing a message and the user clicks on
          'Send', translate our input to a Return so Messages.Input()
          will work properly.
          ...............................................................*/
            input = KN_RETURN;
        }

        /*...............................................................
        Manage the message system (get rid of old messages)
        ...............................................................*/
        if (TheSession().messages().Manage()) {
          display = REDRAW_MESSAGE;
        }

        /*...............................................................
        Service keyboard input for any message being edited.
        ...............................................................*/
        i = TheSession().messages().Input(input);

        /*...............................................................
        If 'Input' returned 1, it means refresh the message display.
        ...............................................................*/
        if (i == 1) {
          TheSession().messages().Draw(view);
        } else {
          /*...............................................................
          If 'Input' returned 2, it means redraw the message display.
          ...............................................................*/
          if (i == 2) {
            display = REDRAW_MESSAGE;
          } else {
            /*...............................................................
            If 'input' returned 3, it means send the current message.
            ...............................................................*/
            if (i == 3) {

              sent_so_far = 0;
              magic_number = MESSAGE_HEAD_MAGIC_NUMBER;
              message_length = static_cast<int>(
                  std::string_view(TheSession().messages().Get_Edit_Buf())
                      .size());
              crc = static_cast<uint16_t>(
                  CrcEngine::Compute(TheSession().messages().Get_Edit_Buf()) &
                  0xffff);

              while (sent_so_far < message_length) {
                TheNetwork().global_packet().Command = NET_MESSAGE;
                base::SafeCopy(TheNetwork().global_packet().Name, namebuf);
                int32_t actual_message_size = COMPAT_MESSAGE_LENGTH - 5;
                TheNetwork()
                    .global_packet()
                    .UpdateData<GlobalPacketType::MessageData>(
                        [&](GlobalPacketType::MessageData& d) {
                          base::SafeCopy(
                              std::span(d.Buf).first(COMPAT_MESSAGE_LENGTH - 4),
                              std::string_view(
                                  TheSession().messages().Get_Edit_Buf())
                                  .substr(base::ToSize(sent_so_far)));

                          /*
                          ** Steve I's stuff for splitting message on word
                          * boundries
                          */

                          /* Start at the end of the message and find a space
                           * with 10 chars. */
                          const auto the_string = std::span(d.Buf);
                          while (COMPAT_MESSAGE_LENGTH - 5 -
                                         actual_message_size <
                                     10 &&
                                 base::At(the_string,
                                          base::ToSize(actual_message_size)) !=
                                     ' ') {
                            --actual_message_size;
                          }
                          if (base::At(the_string,
                                       base::ToSize(actual_message_size)) ==
                              ' ') {
                            /* Now delete the extra characters after the space
                             * (they musnt print) */
                            for (int k = 0; k < COMPAT_MESSAGE_LENGTH - 5 -
                                                    actual_message_size;
                                 k++) {
                              base::At(the_string,
                                       base::ToSize(k + actual_message_size)) =
                                  static_cast<char>(0xff);
                            }
                          } else {
                            actual_message_size = COMPAT_MESSAGE_LENGTH - 5;
                          }

                          base::At(d.Buf, COMPAT_MESSAGE_LENGTH - 5) = 0;
                          base::WriteUnaligned(base::ObjectBytes(d.Buf).subspan(
                                                   COMPAT_MESSAGE_LENGTH - 4),
                                               magic_number);
                          base::WriteUnaligned(base::ObjectBytes(d.Buf).subspan(
                                                   COMPAT_MESSAGE_LENGTH - 2),
                                               crc);

                          d.ID = static_cast<unsigned char>(
                              Build_MPlayerID(TheSession().color_index(),
                                              TheSession().house()));
                          d.NameCRC =
                              Compute_Name_CRC(TheSession().game_name());
                        });

                /*..................................................................
                Send the message to every player in our player list.  The local
                system will also receive this message, since it's in the Player
                list.
                ..................................................................*/
                if (joinstate == JOIN_CONFIRMED) {
                  for (i = 1; i < std::ssize(TheNetwork().players()); i++) {
                    TheNetwork().ipx().Send_Global_Message(
                        base::ObjectBytes(TheNetwork().global_packet()),
                        sizeof(GlobalPacketType), 1,
                        &TheNetwork().players().at(base::ToSize(i))->Address);
                    TheNetwork().ipx().Service();
                  }

                  std::string message = base::FormatRuntime(
                      Text_String(TXT_FROM), TheSession().player_name(),
                      TheNetwork()
                          .global_packet()
                          .data<GlobalPacketType::MessageData>()
                          .Buf);
                  TheSession().messages().Add_Message(
                      message.data(),
                      base::At(TheSession().text_colors(),
                               TheSession().color_index()),
                      FontType::k6PointGradient,
                      TPF_USE_GRAD_PAL | TPF_FULLSHADOW, 600, magic_number,
                      crc);
                } else {
                  for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
                    TheNetwork().ipx().Send_Global_Message(
                        base::ObjectBytes(TheNetwork().global_packet()),
                        sizeof(GlobalPacketType), 1,
                        &TheNetwork().players().at(base::ToSize(i))->Address);
                    TheNetwork().ipx().Service();
                  }
                }
                magic_number++;
                sent_so_far += static_cast<int>(actual_message_size);  // COMPAT_MESSAGE_LENGTH-5;
              }
            }
          }
        }
        break;
    }

    /*---------------------------------------------------------------------
    Resend our query packets
    ---------------------------------------------------------------------*/
    Send_Join_Queries(game_index, 0, 0);

    /*---------------------------------------------------------------------
    Process incoming packets
    ---------------------------------------------------------------------*/
    const JoinEventType event =
        Get_Join_Responses(&joinstate, &gamelist, &playerlist, join_index);
    /*.....................................................................
    If we've changed state, redraw everything; if we're starting the game,
    break out of the loop.  If we've just joined, send out a player query
    so I'll get added to the list instantly.
    .....................................................................*/
    if (event == EV_STATE_CHANGE) {
      display = REDRAW_ALL;
      if (joinstate == JOIN_GAME_START) {
        rc = 0;
        process = false;
      } else {
        /*..................................................................
        If we're newly-confirmed, immediately send out a player query
        ..................................................................*/
        if (joinstate == JOIN_CONFIRMED) {
          Clear_Player_List(&playerlist);

          if (TheSession().house() == HOUSE_GOOD) {
            absl::SNPrintF(item, sizeof(item), "%s\t%s",
                           TheSession().player_name(), Text_String(TXT_G_D_I));
          } else {
            absl::SNPrintF(item, sizeof(item), "%s\t%s",
                           TheSession().player_name(), Text_String(TXT_N_O_D));
          }
          playerlist.Add_Item(item, base::At(TheSession().text_colors(),
                                             TheSession().color_index()));

          auto* const who = TheNetwork()
                                .players()
                                .emplace_back(std::make_unique<PlayerNode>())
                                .get();
          base::SafeCopy(who->Name, TheSession().player_name());
          who->Address = engine::net::IPXAddressClass();
          who->House = TheSession().house();
          who->Color = static_cast<unsigned char>(TheSession().color_index());

          Send_Join_Queries(game_index, 0, 1);
        } else {
          /*..................................................................
          If we've been rejected, clear any messages we may have been typing.
          ..................................................................*/
          if (joinstate == JOIN_REJECTED) {
            //
            // Remove myself from the player list box
            //
            if (playerlist.Count()) {  // added: BRR 6/14/96
              playerlist.RemoveItem(0);
              playerlist.FlagToRedraw();
            }

            //
            // Remove myself from the Players list
            //
            if (std::ssize(TheNetwork().players())) {
              TheNetwork().players().erase(TheNetwork().players().begin());
            }

            TheSession().messages().Init(d_message_x + 2, d_message_y + 2, 4,
                                         MAX_MESSAGE_LENGTH, d_txt6_h);
          }
        }
      }
    } else if (event == EV_NEW_GAME && gamelist.Count() == 1) {
      /*.....................................................................
      If a new game is detected, and it's the first game on our list,
      automatically send out a player query for that game.
      .....................................................................*/
      gamelist.SelectItem(0);
      game_index = gamelist.selected_index();
      Send_Join_Queries(game_index, 0, 1);
    } else if (event == EV_GAME_OPTIONS) {
      /*.....................................................................
      If the game options have changed, print them.
      .....................................................................*/
      parms_received = 1;
      display = REDRAW_MESSAGE;
    } else if (event == EV_MESSAGE) {
      /*.....................................................................
      Draw an incoming message
      .....................................................................*/
      display = REDRAW_MESSAGE;
    } else if (event == EV_GAME_SIGNOFF) {
      /*.....................................................................
      A game before the one I've selected is gone, so we have a new index
      now. 'game_index' must be kept set to the currently-selected list
      item, so we send out queries for the currently-selected game.  It's
      therefore imperative that we detect any changes to the game list. If
      we're joined in a game, we must decrement our game_index to keep it
      aligned with the game we're joined to.
      .....................................................................*/
      if (joinstate == JOIN_CONFIRMED) {
        game_index--;
        join_index--;
        gamelist.SelectItem(join_index);
      } else {
        gamelist.FlagToRedraw();
        Clear_Player_List(&playerlist);
        game_index = gamelist.selected_index();
        Send_Join_Queries(game_index, 0, 1);
      }
    }

    /*---------------------------------------------------------------------
    Service the Ipx connections
    ---------------------------------------------------------------------*/
    TheNetwork().ipx().Service();

    /*---------------------------------------------------------------------
    Clean out the Game List; if an old entry is found:
    - Remove it
    - Clear the player list
    - Send queries for the new selected game, if there is one
    ---------------------------------------------------------------------*/
    for (i = 0; i < std::ssize(TheNetwork().games()); i++) {
      if (engine::platform::SystemTicks() -
              TheNetwork().games().at(base::ToSize(i))->LastTime >
          400) {
        TheNetwork().games().erase(TheNetwork().games().begin() + i);
        gamelist.RemoveItem(i);
        if (i <= game_index) {
          gamelist.FlagToRedraw();
          Clear_Player_List(&playerlist);
          game_index = gamelist.selected_index();
          Send_Join_Queries(game_index, 0, 1);
        }
      }
    }

    /*---------------------------------------------------------------------
    Service the sounds & score; GameActive must be false at this point,
    so Call_Back() doesn't intercept global messages from me!
    ---------------------------------------------------------------------*/
    Call_Back();
  }

  /*------------------------------------------------------------------------
  Establish connections with all other players.
  ------------------------------------------------------------------------*/
  if (rc == 0) {
    /*.....................................................................
    If the other guys are playing a scenario I don't have (sniff), I can't
    play.  Try to bail gracefully.
    .....................................................................*/
    if (TheSession().scenario_index() == -1) {
      MessageDialog().Process(TXT_UNABLE_PLAY_WAAUGH);

      //
      // Remove myself from the player list box
      //
      if (playerlist.Count()) {  // added: BRR 6/14/96
        playerlist.RemoveItem(0);
        playerlist.FlagToRedraw();
      }

      //
      // Remove myself from the Players list
      //
      if (std::ssize(TheNetwork().players())) {  // added: BRR 6/14/96
        TheNetwork().players().erase(TheNetwork().players().begin());
      }

      base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                      sizeof(GlobalPacketType));

      TheNetwork().global_packet().Command = NET_SIGN_OFF;
      base::SafeCopy(TheNetwork().global_packet().Name,
                     TheSession().player_name());

      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 1,
            &TheNetwork().players().at(base::ToSize(i))->Address);
        TheNetwork().ipx().Service();
      }

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, nullptr);
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, nullptr);

      if (TheNetwork().is_bridge()) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
      }

      while (TheNetwork().ipx().Global_Num_Send() > 0 &&
             TheNetwork().ipx().Service() != 0) {
      }

      rc = -1;

    } else {
      /*..................................................................
      Set the number of players in this game, and my ID
      ..................................................................*/
      TheSession().player_count() =
          static_cast<int>(std::ssize(TheNetwork().players()));
      TheSession().local_id() = static_cast<unsigned char>(
          Build_MPlayerID(TheSession().color_index(), TheSession().house()));

      /*..................................................................
      Get the scenario number
      ..................................................................*/
      TheWorld().scenario() = base::At(TheSession().scenario_files(),
                                       TheSession().scenario_index());

      /*..................................................................
      Form connections with all other players.  Form the IPX Connection ID
      from the player's Color and House.  This will let us extract any
      player's color & house at any time.  Fill in 'tmp_id' while we're
      doing this.
      ..................................................................*/
      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        /*...............................................................
        Only create the connection if it's not myself!
        ...............................................................*/
        if (std::string_view(TheSession().player_name()) !=
            TheNetwork().players().at(base::ToSize(i))->Name) {
          id = static_cast<unsigned char>(Build_MPlayerID(
              TheNetwork().players().at(base::ToSize(i))->Color,
              TheNetwork().players().at(base::ToSize(i))->House));

          base::At(tmp_id, i) = id;

          TheNetwork().ipx().Create_Connection(
              id, TheNetwork().players().at(base::ToSize(i))->Name,
              &TheNetwork().players().at(base::ToSize(i))->Address);
        } else {
          base::At(tmp_id, i) = TheSession().local_id();
        }
      }

      /*..................................................................
      Store every player's ID in the MPlayerID[] array.  This array will
      determine the order of event execution, so the ID's must be stored
      in the same order on all systems.
      ..................................................................*/
      for (i = 0; i < TheSession().player_count(); i++) {
        min_index = 0;
        min_id = 0xff;
        for (j = 0; j < TheSession().player_count(); j++) {
          if (base::At(tmp_id, j) < min_id) {
            min_id = base::At(tmp_id, j);
            min_index = j;
          }
        }
        base::At(TheSession().player_ids(), i) = base::At(tmp_id, min_index);
        base::At(tmp_id, min_index) = 0xff;
      }
      /*..................................................................
      Fill in the array of player names, including my own.
      ..................................................................*/
      for (i = 0; i < TheSession().player_count(); i++) {
        if (base::At(TheSession().player_ids(), i) == TheSession().local_id()) {
          base::SafeCopy(base::At(TheSession().player_names(), i),
                         TheSession().player_name());
        } else {
          base::SafeCopy(base::At(TheSession().player_names(), i),
                         TheNetwork().ipx().Connection_Name(
                             base::At(TheSession().player_ids(), i)));
        }
      }
    }
    /*---------------------------------------------------------------------
    Wait a while, polling the IPX service routines, to give our ACK
    a chance to get to the other system.  If he doesn't get our ACK, he'll
    be waiting the whole time we load MIX files.
    ---------------------------------------------------------------------*/
    i = std::max<int>(
        static_cast<int>(TheNetwork().ipx().Global_Response_Time()) * 2, 60);
    starttime = engine::platform::SystemTicks();
    while (engine::platform::SystemTicks() - starttime <
           static_cast<int64_t>(i)) {
      TheNetwork().ipx().Service();
    }
  }

  /*------------------------------------------------------------------------
  Init network timing values, using previous response times as a measure
  of what our retry delta & timeout should be.
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Set_Timing(TheNetwork().ipx().Global_Response_Time() + 2,
                                -1,
                                TheNetwork().ipx().Global_Response_Time() * 4);

  /*------------------------------------------------------------------------
  Clear all lists
  ------------------------------------------------------------------------*/
  Clear_Game_List(&gamelist);
  Clear_Player_List(&playerlist);

  /*------------------------------------------------------------------------
  Restore screen
  ------------------------------------------------------------------------*/
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  return rc;
}

/***************************************************************************
 * Clear_Game_List -- Clears the game-name listbox & 'Games' Vector        *
 *                                                                         *
 * Assumes each entry in 'Games' & the list box have been allocated *
 * separately.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		gamelist		ptr to list box
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none
 **
 *                                                                         *
 * HISTORY:                                                                *
 *=========================================================================*/
static void Clear_Game_List(game::ListBox* gamelist) {
  /*------------------------------------------------------------------------
  Clear the list box
  ------------------------------------------------------------------------*/
  gamelist->Clear();

  /*------------------------------------------------------------------------
  Clear the 'Games' Vector
  ------------------------------------------------------------------------*/
  TheNetwork().games().clear();

} /* end of Clear_Game_List */

/***************************************************************************
 * Clear_Player_List -- Clears the player-name listbox & Vector *
 *                                                                         *
 * Assumes each entry in 'Players' & the list box have been allocated *
 * separately.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		playerlist		ptr to list box
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none
 **
 *                                                                         *
 * HISTORY:                                                                *
 *=========================================================================*/
static void Clear_Player_List(game::ListBox* playerlist) {
  /*------------------------------------------------------------------------
  Clear the list box
  ------------------------------------------------------------------------*/
  playerlist->Clear();

  /*------------------------------------------------------------------------
  Clear the 'Players' Vector
  ------------------------------------------------------------------------*/
  TheNetwork().players().clear();

} /* end of Clear_Player_List */

/***************************************************************************
 * Request_To_Join -- Sends a JOIN request packet to game owner            *
 *                                                                         *
 * Regardless of the return code, the Join Dialog will need to be redrawn
 ** after calling this routine.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		playername		player's name
 ** join_index		index of game we're joining
 ** playerlist		listbox containing other players' names
 ** house				requested house
 ** color				requested color
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		1 = Packet sent, 0 = wasn't
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *=========================================================================*/
static bool Request_To_Join(const char* playername, int join_index,
                            game::ListBox* /*playerlist*/, HousesType house,
                            int color) {
  /*
  --------------------------- Validate join_index --------------------------
  */
  if (std::ssize(TheNetwork().games()) == 0 ||
      join_index > std::ssize(TheNetwork().games()) || join_index < 0) {
    MessageDialog().Process(TXT_NOTHING_TO_JOIN);
    return false;
  }

  /*
  ----------------------- Force user to enter a name -----------------------
  */
  if (std::string_view(playername).empty()) {
    MessageDialog().Process(TXT_NAME_ERROR);
    return false;
  }

  /*
  ------------------------- The game must be open --------------------------
  */
  if (!TheNetwork().games().at(base::ToSize(join_index))->IsOpen) {
    MessageDialog().Process(TXT_GAME_IS_CLOSED);
    return false;
  }

  /*
  ------------------------ Make sure name is unique ------------------------
  */
  for (int i = 0; i < std::ssize(TheNetwork().players()); i++) {
    if (absl::EqualsIgnoreCase(
            playername, TheNetwork().players().at(base::ToSize(i))->Name)) {
      MessageDialog().Process(TXT_NAME_MUSTBE_UNIQUE);
      return false;
    }
  }

  /*
  ----------------------------- Check version #'s --------------------------
  */
  int v = 0;
#ifdef PATCH
  if (TheGameState().compatibility_v107()) {
    v = 1;
  } else {
    v = 2;
  }
#else
  v = Version_Number();
#endif
  if (TheNetwork().games().at(base::ToSize(join_index))->Version > v) {
    MessageDialog().Process(TXT_YOURGAME_OUTDATED);
    return false;
  }
  if (TheNetwork().games().at(base::ToSize(join_index))->Version < v) {
    MessageDialog().Process(TXT_DESTGAME_OUTDATED);
    return false;
  }

  /*
  ----------------------------- Save game name -----------------------------
  */
  base::SafeCopy(TheSession().player_name(), playername);

  /*
  ----------------------- Send packet to game's owner ----------------------
  */
  base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                  sizeof(GlobalPacketType));

  TheNetwork().global_packet().Command = NET_QUERY_JOIN;
  base::SafeCopy(TheNetwork().global_packet().Name, TheSession().player_name());
  TheNetwork().global_packet().UpdateData<GlobalPacketType::PlayerInfoData>(
      [&](GlobalPacketType::PlayerInfoData& d) {
        d.House = house;
        d.Color = static_cast<unsigned int>(color);
      });

  TheNetwork().ipx().Send_Global_Message(
      base::ObjectBytes(TheNetwork().global_packet()), sizeof(GlobalPacketType),
      1, &TheNetwork().games().at(base::ToSize(join_index))->Address);

  return true;
}

/***********************************************************************************************
 * Send_Join_Queries -- sends queries for the Join Dialog
 **
 *                                                                         						  *
 * This routine [re]sends the queries related to the Join Dialog:
 **
 * - NET_QUERY_GAME
 **
 * - NET_QUERY_PLAYER for the game currently selected (if there is one)
 **
 *																															  *
 * The queries are "staggered" in time so they aren't all sent at once;
 *otherwise, we'd		  * be inundated with reply packets & we'd miss
 *some (even though the replies will require		  * ACK's).
 **
 *                                                                         						  *
 * INPUT: * curgame		index of currently-selected game; -1 = none
 ** gamenow		if 1, will immediately send the game query
 ** playernow	if 1, will immediately send the player query for
 *currently-selected game	  *
 *                                                                         						  *
 * OUTPUT: * none.
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. * 04/15/1995 BRR : Created. *
 *=============================================================================================*/
static void Send_Join_Queries(int curgame, int gamenow, int playernow) {
  static int lasttime1 = 0;  // time since last Game query sent out
  static int lasttime2 = 0;  // time since last Player query sent out

  /*------------------------------------------------------------------------
  Send the game-name query if the time has expired, or we're told to do
  it right now
  ------------------------------------------------------------------------*/
  if (engine::platform::SystemTicks() - lasttime1 > 120 || gamenow) {
    lasttime1 = static_cast<int>(engine::platform::SystemTicks());

    base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                    sizeof(GlobalPacketType));

    TheNetwork().global_packet().Command = NET_QUERY_GAME;

    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(TheNetwork().global_packet()),
        sizeof(GlobalPacketType), 0, nullptr);

    /*.....................................................................
    If the user specified a remote server address, broadcast over that
    network, too.
    .....................................................................*/
    if (TheNetwork().is_bridge()) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
    }
  }

  /*------------------------------------------------------------------------
  Send the player query for the game currently clicked on, if the time has
  expired and there is a currently-selected game, or we're told to do it
  right now
  ------------------------------------------------------------------------*/
  if (curgame != -1 && curgame < std::ssize(TheNetwork().games()) &&
      (engine::platform::SystemTicks() - lasttime2 > 35 || playernow)) {
    lasttime2 = static_cast<int>(engine::platform::SystemTicks());

    base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                    sizeof(GlobalPacketType));

    TheNetwork().global_packet().Command = NET_QUERY_PLAYER;
    base::SafeCopy(TheNetwork().global_packet().Name,
                   TheNetwork().games().at(base::ToSize(curgame))->Name);

    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(TheNetwork().global_packet()),
        sizeof(GlobalPacketType), 0, nullptr);

    /*.....................................................................
    If the user specified a remote server address, broadcast over that
    network, too.
    .....................................................................*/
    if (TheNetwork().is_bridge()) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
    }
  }

} /* end of Send_Join_Queries */

/***********************************************************************************************
 * Get_Join_Responses -- sends queries for the Join Dialog
 **
 *                                                                         						  *
 * This routine polls the Global Channel to see if there are any incoming
 *packets;				  * if so, it processes them.  This
 *routine can change the state of the Join Dialog, or			  * the
 *contents of the list boxes, based on what the packet is.
 **
 *                                                                         						  *
 * The list boxes are passed in as pointers; they can't be made globals, because
 *they			  * can't be constructed, because they require shape
 *pointers to the arrow buttons, and			  * the mix files won't
 *have been initialized when the global variables' constructors are * called.
 **
 *                                                                         						  *
 * This routine sets the globals
 ** MPlayerHouse			(from NET_CONFIRM_JOIN)
 ** MPlayerColorIdx		(from NET_CONFIRM_JOIN)
 ** MPlayerBases			(from NET_GAME_OPTIONS)
 ** MPlayerTiberium		(from NET_GAME_OPTIONS)
 ** MPlayerGoodies			(from NET_GAME_OPTIONS)
 ** MPlayerGhosts			(from NET_GAME_OPTIONS)
 ** ScenarioIdx				(from NET_GAME_OPTIONS; -1 = scenario
 *not found)						  *
 *                                                                         						  *
 * INPUT: * joinstate		current state of Join Dialog
 ** gamelist			list box containing game names
 ** playerlist		list box containing player names for the
 *currently-selected game			  * join_index		index of
 *the game we've joined or are asking to join
 **
 *                                                                         						  *
 * OUTPUT: * Event that occurred
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. * 04/15/1995 BRR : Created. *
 *=============================================================================================*/
static JoinEventType Get_Join_Responses(JoinStateType* joinstate,
                                        game::ListBox* gamelist,
                                        ColorListClass* playerlist,
                                        int join_index) {
  char item[kGameListItemSize];  // general-purpose string
  int i = 0;
  int found = 0;
  JoinEventType retcode = EV_NONE;

  /*------------------------------------------------------------------------
  If there is no incoming packet, just return
  ------------------------------------------------------------------------*/
  const int rc = TheNetwork().ipx().Get_Global_Message(
      base::ObjectBytes(TheNetwork().global_packet()),
      &TheNetwork().global_packet_length(), &TheNetwork().global_address(),
      &TheNetwork().product_id());
  if (!rc ||
      TheNetwork().product_id() != IPXGlobalConnClass::kCommandAndConquer) {
    return EV_NONE;
  }

  /*------------------------------------------------------------------------
  If we're joined in a game, handle the packet in a standard way; otherwise,
  don't answer standard queries.
  ------------------------------------------------------------------------*/
  if (*joinstate == JOIN_CONFIRMED &&
      Process_Global_Packet(&TheNetwork().global_packet(),
                            &TheNetwork().global_address())) {
    return EV_NONE;
  }

  /*------------------------------------------------------------------------
  NET_ANSWER_GAME:  Another system is answering our GAME query, so add that
  system to our list box if it's new.
  ------------------------------------------------------------------------*/
  if (TheNetwork().global_packet().Command == NET_ANSWER_GAME) {
    /*.....................................................................
    See if this name is unique
    .....................................................................*/
    retcode = EV_NONE;
    found = 0;
    for (i = 0; i < std::ssize(TheNetwork().games()); i++) {
      if ((std::string_view(TheNetwork().games().at(base::ToSize(i))->Name) ==
           TheNetwork().global_packet().Name)) {
        found = 1;
        /*...............................................................
        If name was found, update the node's time stamp & IsOpen flag.
        ...............................................................*/
        TheNetwork().games().at(base::ToSize(i))->LastTime =
            engine::platform::SystemTicks();
        if (TheNetwork().games().at(base::ToSize(i))->IsOpen !=
            TheNetwork()
                .global_packet()
                .data<GlobalPacketType::GameInfoData>()
                .IsOpen) {
          gamelist->SetItem(
              i, base::FormatRuntime(
                     Text_String(TheNetwork()
                                         .global_packet()
                                         .data<GlobalPacketType::GameInfoData>()
                                         .IsOpen
                                     ? TXT_THATGUYS_GAME
                                     : TXT_THATGUYS_GAME_BRACKET),
                     TheNetwork().global_packet().Name));
          TheNetwork().games().at(base::ToSize(i))->IsOpen =
              TheNetwork()
                  .global_packet()
                  .data<GlobalPacketType::GameInfoData>()
                  .IsOpen;
          gamelist->FlagToRedraw();
          /*............................................................
          If this game has gone from closed to open, copy the responder's
          address into our Game slot, since the guy responding to this
          must be game owner.
          ............................................................*/
          if (TheNetwork().games().at(base::ToSize(i))->IsOpen) {
            TheNetwork().games().at(base::ToSize(i))->Address =
                TheNetwork().global_address();
          }
        }
        break;
      }
    }
    /*.....................................................................
    name not found (or addresses are different); add it to 'Games'
    .....................................................................*/
    if (found == 0) {
      /*..................................................................
      Create a new node structure, fill it in, add it to 'Games'
      ..................................................................*/
      auto* const who =
          TheNetwork().games().emplace_back(std::make_unique<GameNode>()).get();
      base::SafeCopy(who->Name, TheNetwork().global_packet().Name);
      who->Address = TheNetwork().global_address();
      who->Version = TheNetwork()
                         .global_packet()
                         .data<GlobalPacketType::GameInfoData>()
                         .Version;
      who->IsOpen = TheNetwork()
                        .global_packet()
                        .data<GlobalPacketType::GameInfoData>()
                        .IsOpen;
      who->LastTime = engine::platform::SystemTicks();

      /*..................................................................
      Create a string for "xxx's Game", leaving room for brackets around
      the string if it's a closed game
      ..................................................................*/
      const std::string game_name = base::FormatRuntime(
          Text_String(TheNetwork()
                              .global_packet()
                              .data<GlobalPacketType::GameInfoData>()
                              .IsOpen
                          ? TXT_THATGUYS_GAME
                          : TXT_THATGUYS_GAME_BRACKET),
          TheNetwork().global_packet().Name);
      gamelist->AddItem(game_name.c_str());

      retcode = EV_NEW_GAME;
    }
  } else if (TheNetwork().global_packet().Command == NET_ANSWER_PLAYER) {
    /*------------------------------------------------------------------------
    NET_ANSWER_PLAYER: Another system is answering our PLAYER query, so add it
    to our player list box & the Player Vector if it's new
    ------------------------------------------------------------------------*/
    /*.....................................................................
    See if this name is unique
    .....................................................................*/
    retcode = EV_NONE;
    found = 0;
    for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
      /*..................................................................
      If the address is already present, re-copy their name, color &
      house into the existing entry, in case they've changed it without
      our knowledge; set the 'found' flag so we won't create a new entry.
      ..................................................................*/
      if (TheNetwork().players().at(base::ToSize(i))->Address ==
          TheNetwork().global_address()) {
        base::SafeCopy(TheNetwork().players().at(base::ToSize(i))->Name,
                       TheNetwork().global_packet().Name);
        TheNetwork().players().at(base::ToSize(i))->House =
            TheNetwork()
                .global_packet()
                .data<GlobalPacketType::PlayerInfoData>()
                .House;
        TheNetwork().players().at(base::ToSize(i))->Color =
            static_cast<unsigned char>(
                TheNetwork()
                    .global_packet()
                    .data<GlobalPacketType::PlayerInfoData>()
                    .Color);
        base::At(playerlist->Colors, i) =
            base::At(TheSession().text_colors(),
                     TheNetwork()
                         .global_packet()
                         .data<GlobalPacketType::PlayerInfoData>()
                         .Color);
        found = 1;
        break;
      }
    }
    /*.....................................................................
    Don't add this player if he's not part of the game that's selected.
    .....................................................................*/
    i = gamelist->selected_index();
    if (std::ssize(TheNetwork().games()) &&
        TheNetwork()
                .global_packet()
                .data<GlobalPacketType::PlayerInfoData>()
                .NameCRC !=
            Compute_Name_CRC(TheNetwork().games().at(base::ToSize(i))->Name)) {
      found = 1;
    }

    /*
    ** Dont add this player if its really me! (hack, hack)
    */
    if ((std::string_view(TheNetwork().global_packet().Name) ==
         TheSession().player_name())) {
      found = 1;
    }

    /*.....................................................................
    name not found (or address didn't match); add to player list box & Vector
    .....................................................................*/
    if (found == 0) {
      /*..................................................................
      Create & add a node to the Vector
      ..................................................................*/
      auto* const who = TheNetwork()
                            .players()
                            .emplace_back(std::make_unique<PlayerNode>())
                            .get();
      base::SafeCopy(who->Name, TheNetwork().global_packet().Name);
      who->Address = TheNetwork().global_address();
      who->House = TheNetwork()
                       .global_packet()
                       .data<GlobalPacketType::PlayerInfoData>()
                       .House;
      who->Color = static_cast<unsigned char>(
          TheNetwork()
              .global_packet()
              .data<GlobalPacketType::PlayerInfoData>()
              .Color);

      /*..................................................................
      Create & add a string to the list box
      ..................................................................*/
      if (TheNetwork()
              .global_packet()
              .data<GlobalPacketType::PlayerInfoData>()
              .House == HOUSE_GOOD) {
        absl::SNPrintF(item, sizeof(item), "%s\t%s",
                       TheNetwork().global_packet().Name,
                       Text_String(TXT_G_D_I));
      } else {
        absl::SNPrintF(item, sizeof(item), "%s\t%s",
                       TheNetwork().global_packet().Name,
                       Text_String(TXT_N_O_D));
      }
      playerlist->Add_Item(item,
                           base::At(TheSession().text_colors(), who->Color));

      retcode = EV_NEW_PLAYER;
    }
  } else if (TheNetwork().global_packet().Command == NET_CONFIRM_JOIN) {
    /*------------------------------------------------------------------------
    NET_CONFIRM_JOIN: The game owner has confirmed our JOIN query; mark us as
    being confirmed, and start answering queries from other systems
    ------------------------------------------------------------------------*/
    if (*joinstate != JOIN_CONFIRMED) {
      base::SafeCopy(TheSession().game_name(),
                     TheNetwork().global_packet().Name);
      TheSession().house() = TheNetwork()
                                 .global_packet()
                                 .data<GlobalPacketType::PlayerInfoData>()
                                 .House;
      TheSession().color_index() =
          static_cast<int>(TheNetwork()
                               .global_packet()
                               .data<GlobalPacketType::PlayerInfoData>()
                               .Color);

      *joinstate = JOIN_CONFIRMED;
      retcode = EV_STATE_CHANGE;
    }
  } else if (TheNetwork().global_packet().Command == NET_REJECT_JOIN) {
    /*------------------------------------------------------------------------
    NET_REJECT_JOIN: The game owner has turned down our JOIN query; restore
    the dialog state to its first pop-up state.  Broadcast a sign-off to
    tell all other systems that I'm no longer a part of any game; this way,
    I'll be properly removed from their dialogs.
    ------------------------------------------------------------------------*/
    if (*joinstate != JOIN_REJECTED) {
      base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                      sizeof(GlobalPacketType));

      TheNetwork().global_packet().Command = NET_SIGN_OFF;
      base::SafeCopy(TheNetwork().global_packet().Name,
                     TheSession().player_name());

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, nullptr);
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, nullptr);

      if (TheNetwork().is_bridge()) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
      }

      while (TheNetwork().ipx().Global_Num_Send() > 0 &&
             TheNetwork().ipx().Service() != 0) {
      }

      base::At(TheSession().game_name(), 0) = 0;

      *joinstate = JOIN_REJECTED;
      retcode = EV_STATE_CHANGE;
    }
  } else if (TheNetwork().global_packet().Command == NET_GAME_OPTIONS) {
    /*------------------------------------------------------------------------
    NET_GAME_OPTIONS: The game owner has changed the game options & is sending
    us the new values.
    ------------------------------------------------------------------------*/
    if (*joinstate == JOIN_CONFIRMED) {
      TheSession().credits() =
          static_cast<int>(TheNetwork()
                               .global_packet()
                               .data<GlobalPacketType::ScenarioInfoData>()
                               .Credits);
      TheSession().bases() = TheNetwork()
                                 .global_packet()
                                 .data<GlobalPacketType::ScenarioInfoData>()
                                 .IsBases;
      TheSession().tiberium() = TheNetwork()
                                    .global_packet()
                                    .data<GlobalPacketType::ScenarioInfoData>()
                                    .IsTiberium;
      TheSession().crates() = TheNetwork()
                                  .global_packet()
                                  .data<GlobalPacketType::ScenarioInfoData>()
                                  .IsGoodies;
      TheSession().ghosts() = TheNetwork()
                                  .global_packet()
                                  .data<GlobalPacketType::ScenarioInfoData>()
                                  .IsGhosties;
      TheWorld().build_level() = TheNetwork()
                                     .global_packet()
                                     .data<GlobalPacketType::ScenarioInfoData>()
                                     .BuildLevel;
      TheSession().unit_count() =
          TheNetwork()
              .global_packet()
              .data<GlobalPacketType::ScenarioInfoData>()
              .UnitCount;
      TheWorld().seed() = TheNetwork()
                              .global_packet()
                              .data<GlobalPacketType::ScenarioInfoData>()
                              .Seed;
      TheSpecialFlags() = TheNetwork()
                              .global_packet()
                              .data<GlobalPacketType::ScenarioInfoData>()
                              .Special;
      TheOptions().GameSpeed = TheNetwork()
                                   .global_packet()
                                   .data<GlobalPacketType::ScenarioInfoData>()
                                   .GameSpeed;

      if (TheSession().tiberium()) {
        TheSpecialFlags().tiberium_grows = 1;
        TheSpecialFlags().tiberium_spreads = 1;
      } else {
        TheSpecialFlags().tiberium_grows = 0;
        TheSpecialFlags().tiberium_spreads = 0;
      }

      if (TheNetwork().winsock().Get_Connected()) {
        TheSession().scenario_index() =
            TheNetwork()
                .global_packet()
                .data<GlobalPacketType::ScenarioInfoData>()
                .Scenario;
      } else {
        TheSession().scenario_index() = -1;
        for (i = 0; i < std::ssize(TheSession().scenario_files()); i++) {
          if (std::cmp_equal(TheNetwork()
                                 .global_packet()
                                 .data<GlobalPacketType::ScenarioInfoData>()
                                 .Scenario,
                             base::At(TheSession().scenario_files(), i))) {
            TheSession().scenario_index() = i;
          }
        }
      }

      retcode = EV_GAME_OPTIONS;
    }
  } else if (TheNetwork().global_packet().Command == NET_SIGN_OFF) {
    /*------------------------------------------------------------------------
    NET_SIGN_OFF: Another system is signing off: search for that system in
    both the game list & player list, & remove it if found
    ------------------------------------------------------------------------*/
    /*.....................................................................
    Remove this name from the list of games
    .....................................................................*/
    for (i = 0; i < std::ssize(TheNetwork().games()); i++) {
      if ((std::string_view(TheNetwork().games().at(base::ToSize(i))->Name) ==
           TheNetwork().global_packet().Name) &&
          TheNetwork().games().at(base::ToSize(i))->Address ==
              TheNetwork().global_address()) {
        /*...............................................................
        If the system signing off is the currently-selected list
        item, clear the player list since that game is no longer
        forming.
        ...............................................................*/
        if (i == gamelist->selected_index()) {
          Clear_Player_List(playerlist);
        }

        /*...............................................................
        If the system signing off was the owner of our game, mark
        ourselves as rejected
        ...............................................................*/
        if (*joinstate > JOIN_NOTHING && i == join_index) {
          *joinstate = JOIN_REJECTED;
          retcode = EV_STATE_CHANGE;
        }

        /*
        ....................... Set my return code ......................
        */
        if (retcode == EV_NONE) {
          if (i <= gamelist->selected_index()) {
            retcode = EV_GAME_SIGNOFF;
          } else {
            retcode = EV_PLAYER_SIGNOFF;
          }
        }

        /*
        ................. Remove game name from game list ...............
        */
        TheNetwork().games().erase(TheNetwork().games().begin() + i);
        gamelist->RemoveItem(i);
        gamelist->FlagToRedraw();
      }
    }
    /*.....................................................................
    Remove this name from the list of players
    .....................................................................*/
    for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
      /*
      ..................... Name found; remove it .....................
      */
      if (TheNetwork().players().at(base::ToSize(i))->Address ==
          TheNetwork().global_address()) {
        playerlist->RemoveItem(i);
        TheNetwork().players().erase(TheNetwork().players().begin() + i);
        playerlist->FlagToRedraw();

        if (retcode == EV_NONE) {
          retcode = EV_PLAYER_SIGNOFF;
        }
      }
    }
  } else if (TheNetwork().global_packet().Command == NET_GO) {
    /*------------------------------------------------------------------------
    NET_GO: The game's owner is signalling us to start playing.
    ------------------------------------------------------------------------*/
    if (*joinstate == JOIN_CONFIRMED) {
      TheSession().max_ahead() = TheNetwork()
                                     .global_packet()
                                     .data<GlobalPacketType::ResponseTimeData>()
                                     .OneWay;
      *joinstate = JOIN_GAME_START;
      retcode = EV_STATE_CHANGE;
      CCDebugString("C&C95 - Received the 'GO' packet\n");
    }
  } else if (TheNetwork().global_packet().Command == NET_MESSAGE) {
    /*------------------------------------------------------------------------
    NET_MESSAGE: Someone is sending us a message
    ------------------------------------------------------------------------*/
    const auto received =
        TheNetwork().global_packet().data<GlobalPacketType::MessageData>();
    std::string message = base::FormatRuntime(
        Text_String(TXT_FROM), TheNetwork().global_packet().Name, received.Buf);
    const auto magic_number = base::ReadUnaligned<uint16_t>(
        base::ObjectBytes(received.Buf).subspan(COMPAT_MESSAGE_LENGTH - 4));
    const auto crc = base::ReadUnaligned<uint16_t>(
        base::ObjectBytes(received.Buf).subspan(COMPAT_MESSAGE_LENGTH - 2));
    const int color = static_cast<int>(MPlayerID_To_ColorIndex(received.ID));
    TheSession().messages().Add_Message(
        message.data(), base::At(TheSession().text_colors(), color),
        FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_FULLSHADOW, 1200,
        magic_number, crc);
    retcode = EV_MESSAGE;
  }

  /*------------------------------------------------------------------------
  Default case: nothing happened.  (This case will be hit every time I
  receive my own NET_QUERY_GAME or NET_QUERY_PLAYER packets.)  It also covers
  NET_PING: someone pinging me to get a response time measure (will only
  happen after I've joined a game); the IPX Manager will handle sending an
  ACK, and updating the response time measurements.
  ------------------------------------------------------------------------*/
  else {
    retcode = EV_NONE;
  }

  return retcode;
}

/***********************************************************************************************
 * Net_New_Dialog -- lets user start a new game
 **
 *                                                                         						  *
 * This dialog shows a list of who's requesting to join this game, and lets
 ** the game initiator selectively approve each user.
 **
 *                                                                         						  *
 *    ┌────────────────────────────────────────────┐
 ** │              New Network Game              │
 ** │                                            │
 ** │     Players               Scenario         │
 ** │ ┌─────────────┬─┐   ┌──────────────────┬─┐ │
 ** │ │ Boffo       │↑│   │ Hell's Kitchen   │↑│ │
 ** │ │ Bozo        ├─┤   │ Heaven's Gate    ├─┤ │
 ** │ │ Bonzo       │ │   │      ...         │ │ │
 ** │ │             ├─┤   │                  ├─┤ │
 ** │ │             │↓│   │                  │↓│ │
 ** │ └─────────────┴─┘   └──────────────────┴─┘ │
 ** │     [Reject]             Count:--- ##      │
 ** │                          Level:--- ##      │
 ** │                                            │
 ** │               Credits: _____               │ * │       [  Bases   ]   [
 *Crates   ]        │ * │       [ Tiberium ]   [ AI Players ]        │
 ** │                                            │
 ** │              [OK]    [Cancel]              │
 ** │  ┌─────────────────────────────────────┐   │
 ** │  │                                     │   │
 ** │  │                                     │   │
 ** │  └─────────────────────────────────────┘   │
 ** │               [Send Message]               │
 ** └────────────────────────────────────────────┘
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * true = success, false = cancel
 **
 *                                                                         						  *
 * WARNINGS: * MPlayerName & MPlayerGameName must contain this player's name.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
static int Net_New_Dialog() {
  PixelView& view = TheScreen().visible_view();
  /* ###Change collision detected! C:\PROJECTS\CODE\NETDLG.CPP... */
  const int factor = view.width() == 320 ? 1 : 2;
  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  // D_DIALOG_W = 281;
  // // dialog width
  const int d_dialog_w = 287 * factor;                       // dialog width
  const int d_dialog_h = 177 * factor;                       // dialog height
  const int d_dialog_x = ((320 * factor) - d_dialog_w) / 2;  // dialog x-coord
  const int d_dialog_y = ((200 * factor) - d_dialog_h) / 2;  // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);     // center x-coord

  const int d_txt6_h = (6 * factor) + 1;  // ht of 6-pt text
  const int d_margin1 = 5 * factor;       // margin width/height
  const int d_margin2 = 2 * factor;       // margin width/height

  // d_playerlist_w = 100;
  const int d_playerlist_w = 106 * factor;
  const int d_playerlist_h = 27 * factor;
  const int d_playerlist_x = d_dialog_x + d_margin1;
  const int d_playerlist_y = d_dialog_y + d_margin1 + (d_txt6_h * 3);

  const int d_scenariolist_w = 162 * factor;
  const int d_scenariolist_h = 27 * factor;
  const int d_scenariolist_x =
      d_dialog_x + d_dialog_w - d_margin1 - d_scenariolist_w;
  const int d_scenariolist_y = d_dialog_y + d_margin1 + (d_txt6_h * 3);

#if (defined(GERMAN) || defined(FRENCH))
  int d_reject_w = 55 * factor;
#else
  const int d_reject_w = 45 * factor;
#endif
  const int d_reject_h = 9 * factor;
  const int d_reject_x =
      d_playerlist_x + (d_playerlist_w / 2) - (d_reject_w / 2);
  const int d_reject_y = d_playerlist_y + d_playerlist_h + d_margin2;

  const int d_count_w = 25 * factor;
  const int d_count_h = d_txt6_h;
  const int d_count_x = d_scenariolist_x + (d_scenariolist_w / 2);
  const int d_count_y = d_scenariolist_y + d_scenariolist_h + d_margin2;

  const int d_level_w = 25 * factor;
  const int d_level_h = d_txt6_h;
  const int d_level_x = d_scenariolist_x + (d_scenariolist_w / 2);
  const int d_level_y = d_count_y + d_count_h;

  const int d_credits_w = ((CREDITSBUF_MAX - 1) * 7 * factor) + (4 * factor);
  // int d_credits_w = ((CREDITSBUF_MAX - 1) * 6*factor) + 3*factor;
  const int d_credits_h = 9 * factor;
  const int d_credits_x = d_dialog_cx + (2 * factor);
  const int d_credits_y = d_level_y + d_level_h + d_margin1;

#if (defined(GERMAN) || defined(FRENCH))
  int d_bases_w = 120 * factor;  // bga:100;
#else
  const int d_bases_w = 100 * factor;
#endif
  const int d_bases_h = 9 * factor;
  const int d_bases_x = d_dialog_cx - d_bases_w - d_margin2;
  const int d_bases_y = d_credits_y + d_credits_h + d_margin2;

#if (defined(GERMAN) || defined(FRENCH))
  int d_tiberium_w = 120 * factor;
#else
  const int d_tiberium_w = 100 * factor;
#endif
  const int d_tiberium_h = 9 * factor;
  const int d_tiberium_x = d_dialog_cx - d_bases_w - d_margin2;
  const int d_tiberium_y = d_bases_y + d_bases_h + d_margin2;

#if (defined(GERMAN) || defined(FRENCH))
  int d_goodies_w = 120 * factor;
#else
  const int d_goodies_w = 100 * factor;
#endif
  const int d_goodies_h = 9 * factor;
  const int d_goodies_x = d_dialog_cx + d_margin2;
  const int d_goodies_y = d_credits_y + d_credits_h + d_margin2;

#if (defined(GERMAN) || defined(FRENCH))
  int d_ghosts_w = 120 * factor;
#else
  const int d_ghosts_w = 100 * factor;
#endif
  const int d_ghosts_h = 9 * factor;
  const int d_ghosts_x = d_dialog_cx + d_margin2;
  const int d_ghosts_y = d_goodies_y + d_goodies_h + d_margin2;

  const int d_ok_w = 45 * factor;
  const int d_ok_h = 9 * factor;
  const int d_ok_x = d_dialog_cx - d_margin2 - (d_bases_w / 2) - (d_ok_w / 2);
  const int d_ok_y = d_ghosts_y + d_ghosts_h + d_margin1;

#if (defined(GERMAN) || defined(FRENCH))
  int d_cancel_w = 50 * factor;
#else
  const int d_cancel_w = 45 * factor;
#endif
  const int d_cancel_h = 9 * factor;
  const int d_cancel_x =
      d_dialog_cx + d_margin2 + (d_goodies_w / 2) - (d_cancel_w / 2);
  const int d_cancel_y = d_ghosts_y + d_ghosts_h + d_margin1;

  const int d_message_w = d_dialog_w - (d_margin1 * 2);
  const int d_message_h = 34 * factor;
  const int d_message_x = d_dialog_x + d_margin1;
  const int d_message_y = d_cancel_y + d_cancel_h + d_margin1;

  const int d_send_w = 80 * factor;
  const int d_send_h = 9 * factor;
  const int d_send_x = d_dialog_cx - (d_send_w / 2);
  const int d_send_y = d_message_y + d_message_h + d_margin2;

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonPlayerlist = 100;
  constexpr int kButtonScenariolist = 101;
  constexpr int kButtonReject = 102;
  constexpr int kButtonCount = 103;
  constexpr int kButtonLevel = 104;
  constexpr int kButtonCredits = 105;
  constexpr int kButtonBases = 106;
  constexpr int kButtonTiberium = 107;
  constexpr int kButtonGoodies = 108;
  constexpr int kButtonGhosts = 109;
  constexpr int kButtonOk = 110;
  constexpr int kButtonCancel = 111;
  constexpr int kButtonSend = 112;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_UNIT_COUNT = 1,
    REDRAW_MESSAGE = 2,
    REDRAW_BUTTONS = 3,
    REDRAW_BACKGROUND = 4,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  engine::window::KeyNumber input = KN_NONE;

  char credbuf[CREDITSBUF_MAX];  // for credit edit box

  int64_t ok_timer = 0;  // for timing OK button
  int index = 0;         // index for rejecting a player
  int rc = 0;
  int i = 0;
  int j = 0;
  char item[kGameListItemSize];
  const int tabs[] = {77 * factor};  // tabs for player list box

  int64_t ping_timer = 0;  // for sending Ping packets

  unsigned char tmp_id[MAX_PLAYERS] =
      {};                    // temp storage for sorting player ID's
  int min_index = 0;         // for sorting player ID's
  unsigned char min_id = 0;  // for sorting player ID's
  unsigned char id = 0;      // connection ID
  char txt[80];
  static int first_time = 1;  // 1 = 1st time this dialog is run

  int message_length = 0;
  int sent_so_far = 0;
  uint16_t magic_number = 0;
  uint16_t crc = 0;

  /*........................................................................
  Buttons
  ........................................................................*/

  std::span<const std::byte> up_button;
  std::span<const std::byte> down_button;

  if (TheGameState().in_main_loop()) {
    up_button = Hires_Retrieve("BTN-UP.SHP");
    down_button = Hires_Retrieve("BTN-DN.SHP");
  } else {
    up_button = Hires_Retrieve("BTN-UP2.SHP");
    down_button = Hires_Retrieve("BTN-DN2.SHP");
  }

  ColorListClass playerlist(kUiSkin, kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            FontType::k6PointGradient,
                            TPF_USE_GRAD_PAL | TPF_NOSHADOW, up_button,
                            down_button);

  game::ListBox scenariolist(kUiSkin, kButtonScenariolist,
                             base::Rect{d_scenariolist_x, d_scenariolist_y,
                                        d_scenariolist_w, d_scenariolist_h},
                             FontType::k6PointGradient,
                             TPF_USE_GRAD_PAL | TPF_NOSHADOW, up_button,
                             down_button);

  game::EditField credit_edt(kUiSkin, kButtonCredits, credbuf, CREDITSBUF_MAX,
                             FontType::k6PointGradient,
                             TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                             base::Point{d_credits_x, d_credits_y}, d_credits_w,
                             d_credits_h, game::EditField::kAlphanumeric);

  game::TextButton rejectbtn(
      kUiSkin, kButtonReject, TXT_REJECT, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      // #if (GERMAN | FRENCH)
      //		d_reject_x, d_reject_y);
      // #else
      base::Point{d_reject_x, d_reject_y}, d_reject_w, d_reject_h);
  // #endif

  game::Gauge countgauge(
      kUiSkin, kButtonCount,
      base::Rect{d_count_x, d_count_y, d_count_w, d_count_h});

  game::Gauge levelgauge(
      kUiSkin, kButtonLevel,
      base::Rect{d_level_x, d_level_y, d_level_w, d_level_h});

  game::TextButton basesbtn(
      kUiSkin, kButtonBases, TXT_BASES_OFF, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_bases_x, d_bases_y}, d_bases_w, d_bases_h);

  game::TextButton tiberiumbtn(
      kUiSkin, kButtonTiberium, TXT_TIBERIUM_OFF, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_tiberium_x, d_tiberium_y}, d_tiberium_w, d_tiberium_h);

  game::TextButton goodiesbtn(
      kUiSkin, kButtonGoodies, TXT_CRATES_OFF, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_goodies_x, d_goodies_y}, d_goodies_w, d_goodies_h);

  game::TextButton ghostsbtn(
      kUiSkin, kButtonGhosts, TXT_AI_PLAYERS_OFF, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_ghosts_x, d_ghosts_y}, d_ghosts_w, d_ghosts_h);

  game::TextButton okbtn(kUiSkin, kButtonOk, TXT_OK, FontType::k6PointGradient,
                         TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                         base::Point{d_ok_x, d_ok_y}, d_ok_w, d_ok_h);

  game::TextButton cancelbtn(
      kUiSkin, kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      // #if (GERMAN | FRENCH)
      //		d_cancel_x, d_cancel_y);
      // #else
      base::Point{d_cancel_x, d_cancel_y}, d_cancel_w, d_cancel_h);
  // #endif

  game::TextButton sendbtn(kUiSkin, kButtonSend, TXT_SEND_MESSAGE,
                           FontType::k6PointGradient,
                           TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                           // #if (GERMAN | FRENCH)
                           //		d_send_x, d_send_y);
                           // #else
                           base::Point{d_send_x, d_send_y}, d_send_w, d_send_h);
  // #endif

  /*
  ------------------------- Build the button list --------------------------
  */
  game::GadgetList commands;
  commands.Add(playerlist);  // button list
  commands.Add(scenariolist);
  commands.Add(credit_edt);
  commands.Add(rejectbtn);
  commands.Add(countgauge);
  commands.Add(levelgauge);
  commands.Add(basesbtn);
  commands.Add(tiberiumbtn);
  commands.Add(goodiesbtn);
  commands.Add(ghostsbtn);
  commands.Add(okbtn);
  commands.Add(cancelbtn);
  commands.Add(sendbtn);

  playerlist.set_tabs(tabs);

  /*
  ----------------------------- Various Inits ------------------------------
  */
  /*........................................................................
  Init dialog values, only the first time through
  ........................................................................*/
  if (first_time) {
    TheSession().credits() = 3000;  // init credits & credit buffer
    TheSession().bases() = 1;       // init scenario parameters
    TheSession().tiberium() = 0;
    TheSession().crates() = 0;
    TheSession().ghosts() = 0;
    TheSpecialFlags().capture_the_flag = 0;
    TheSession().unit_count() =
        (base::At(TheSession().unit_count_max(), TheSession().bases()) +
         base::At(TheSession().unit_count_min(), TheSession().bases())) /
        2;
    first_time = 0;
  }

  /*........................................................................
  Init button states
  ........................................................................*/
  if (TheSession().bases()) {
    basesbtn.TurnOn();
    basesbtn.SetText(TXT_BASES_ON);
  }
  if (TheSession().tiberium()) {
    tiberiumbtn.TurnOn();
    tiberiumbtn.SetText(TXT_TIBERIUM_ON);
  }
  if (TheSession().crates()) {
    goodiesbtn.TurnOn();
    goodiesbtn.SetText(TXT_CRATES_ON);
  }
  if (TheSession().ghosts()) {
    ghostsbtn.TurnOn();
    ghostsbtn.SetText(TXT_AI_PLAYERS_ON);
  }
  if (TheSpecialFlags().capture_the_flag) {
    TheSession().ghosts() = 0;
    ghostsbtn.TurnOn();
    ghostsbtn.SetText(TXT_CAPTURE_THE_FLAG);
  }

  absl::SNPrintF(credbuf, sizeof(credbuf), "%d", TheSession().credits());
  credit_edt.SetBuffer(credbuf, CREDITSBUF_MAX);
  int old_cred = TheSession().credits();  // old value in credits buffer

  levelgauge.SetMaximum(MPLAYER_BUILD_LEVEL_MAX - 1);
  levelgauge.SetValue(TheWorld().build_level() - 1);

  countgauge.SetMaximum(
      base::At(TheSession().unit_count_max(), TheSession().bases()) -
      base::At(TheSession().unit_count_min(), TheSession().bases()));
  countgauge.SetValue(
      TheSession().unit_count() -
      base::At(TheSession().unit_count_min(), TheSession().bases()));

  /*........................................................................
  Init other scenario parameters
  ........................................................................*/
  TheSpecialFlags().tiberium_grows =
      static_cast<unsigned>(TheSession().tiberium());
  TheSpecialFlags().tiberium_spreads =
      static_cast<unsigned>(TheSession().tiberium());
  int transmit = 0;  // 1 = re-transmit new game options

  /*........................................................................
  Init scenario description list box
  ........................................................................*/
  for (i = 0; i < std::ssize(TheSession().scenarios()); i++) {
    char* const scenario = base::At(TheSession().scenarios(), i);
    std::ranges::transform(base::MutableCString(scenario), scenario,
                           absl::ascii_toupper);
    scenariolist.AddItem(scenario);
  }
  TheSession().scenario_index() = 0;  // 1st scenario is selected

  /*........................................................................
  Init player color-used flags
  ........................................................................*/
  for (i = 0; i < MAX_MPLAYER_COLORS; i++) {
    base::At(color_used, i) = 0;  // init all colors to available
  }
  base::At(color_used, TheSession().color_index()) = 1;  // set my color to used
  playerlist.Set_Selected_Style(ColorListClass::SELECT_BAR, kCcGreenShadow);

  /*........................................................................
  Init random-number generator, & create a seed to be used for all random
  numbers from here on out
  ........................................................................*/
  TheWorld().seed() = engine::platform::RandomSeed();

  /*........................................................................
  Init the message display system
  ........................................................................*/
  TheSession().messages().Init(d_message_x + (2 * factor),
                               d_message_y + (2 * factor), 4,
                               MAX_MESSAGE_LENGTH, d_txt6_h);

  /*------------------------------------------------------------------------
  Add myself to the list.  Note that since I'm not in the Players Vector,
  the Vector & listbox are now 1 out of sync.
  ------------------------------------------------------------------------*/
  if (TheSession().house() == HOUSE_GOOD) {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().player_name(),
                   Text_String(TXT_G_D_I));
  } else {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().player_name(),
                   Text_String(TXT_N_O_D));
  }
  playerlist.Add_Item(
      item, base::At(TheSession().text_colors(), TheSession().color_index()));

  Load_Title_Page(true);
  Set_Palette(ThePalettes().title_palette());
  game::TheMouse().ForceShow();

  /*
  ---------------------------- Processing loop -----------------------------
  */
  while (process) {
    const TextPrinter label(
        view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
               TPF_NOSHADOW | TPF_USE_GRAD_PAL});

    /*
    ...................... Refresh display if needed ......................
    */
    if (display == REDRAW_UNIT_COUNT) {
      /*
      ** Wipe the background behind the unit count then reprint it
      */
      view.FillRect(
          base::Rect{d_count_x + d_count_w + (2 * factor), d_count_y, 20, 12},
          game::kTransparentBlack);
      absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().unit_count());
      label.Print(txt, {d_count_x + d_count_w + (2 * factor), d_count_y});
      display = REDRAW_NONE;
    }

    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();
      /*
      .................. Redraw backgound & dialog box ...................
      */
      if (display >= REDRAW_BACKGROUND) {
        /*
        ** Reload and draw the title page
        */
        Load_Title_Page(true);
        Set_Palette(ThePalettes().title_palette());

        Dialog_Box(view, d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        Draw_Caption(view, TXT_NETGAME_SETUP, d_dialog_x, d_dialog_y,
                     d_dialog_w);

        label.With(TPF_CENTER)
            .Print(TXT_PLAYERS, {d_playerlist_x + (d_playerlist_w / 2),
                                 d_playerlist_y - d_txt6_h});

        label.With(TPF_CENTER)
            .Print(TXT_SCENARIOS, {d_scenariolist_x + (d_scenariolist_w / 2),
                                   d_scenariolist_y - d_txt6_h});

        label.With(TPF_RIGHT).Print(TXT_COUNT,
                                    {d_count_x - (2 * factor), d_count_y});

        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().unit_count());
        label.Print(txt, {d_count_x + d_count_w + (2 * factor), d_count_y});

        label.With(TPF_RIGHT).Print(TXT_LEVEL,
                                    {d_level_x - (2 * factor), d_level_y});

        if (TheWorld().build_level() <= MPLAYER_BUILD_LEVEL_MAX) {
          absl::SNPrintF(txt, sizeof(txt), "%d", TheWorld().build_level());
        } else {
          absl::SNPrintF(txt, sizeof(txt), "**");
        }
        label.Print(txt, {d_level_x + d_level_w + (2 * factor), d_level_y});

        label.With(TPF_RIGHT).Print(
            TXT_START_CREDITS_COLON,
            {d_credits_x - (5 * factor), d_credits_y + (1 * factor)});
      }

      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        commands.DrawAll(view);
      }

      /*..................................................................
      Draw the messages:
      - Erase an old message first
      - If we're in a game, print the game options (if they've been
        received)
      - If we've been rejected from a game, print that message
      ..................................................................*/
      if (display >= REDRAW_MESSAGE) {
        Draw_Box(view, d_message_x, d_message_y, d_message_w, d_message_h,
                 BOXSTYLE_GREEN_BORDER, true);
        TheSession().messages().Draw(view);
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    input = commands.Input(view).key;

    /*
    ---------------------------- Process input ----------------------------
    */
    switch (static_cast<int>(input)) {
      /*------------------------------------------------------------------
      New Scenario selected.
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonScenariolist):
        if (scenariolist.selected_index() != TheSession().scenario_index()) {
          TheSession().scenario_index() = scenariolist.selected_index();
          TheSession().credits() = base::ParseIntegerOr<int>(credbuf, 0);
          transmit = 1;
        }
        break;

      /*------------------------------------------------------------------
      Reject the currently-selected player (don't allow rejecting myself,
      who will be the first entry in the list)
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonReject):
        index = playerlist.selected_index();
        if (index == 0) {
          MessageDialog().Process(TXT_CANT_REJECT_SELF, TXT_OOPS);
          display = REDRAW_ALL;
          break;
        }
        if (index < 0 || index >= playerlist.Count()) {
          MessageDialog().Process(TXT_SELECT_PLAYER_REJECT, TXT_OOPS);
          display = REDRAW_ALL;
          break;
        }
        base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                        sizeof(GlobalPacketType));

        TheNetwork().global_packet().Command = NET_REJECT_JOIN;

        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 1,
            &TheNetwork().players().at(base::ToSize(index - 1))->Address);
        break;

      /*------------------------------------------------------------------
      User adjusts max # units
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonCount):
        TheSession().unit_count() =
            countgauge.value() +
            base::At(TheSession().unit_count_min(), TheSession().bases());

        game::TheMouse().Hide();
        view.FillRect(base::Rect{d_count_x + d_count_w + (2 * factor),
                                 d_count_y, 12 * factor, (6 * factor)},
                      game::kBlack);

        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().unit_count());
        label.Print(txt, {d_count_x + d_count_w + (2 * factor), d_count_y});
        game::TheMouse().Show();

        transmit = 1;
        break;

      /*------------------------------------------------------------------
      User adjusts build level
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonLevel):
        TheWorld().build_level() =
            std::min(levelgauge.value() + 1, MPLAYER_BUILD_LEVEL_MAX);

        game::TheMouse().Hide();
        view.FillRect(base::Rect{d_level_x + d_level_w + (2 * factor),
                                 d_level_y, 12 * factor, (6 * factor)},
                      game::kBlack);

        if (TheWorld().build_level() <= MPLAYER_BUILD_LEVEL_MAX) {
          absl::SNPrintF(txt, sizeof(txt), "%d", TheWorld().build_level());
        } else {
          absl::SNPrintF(txt, sizeof(txt), "**");
        }
        label.Print(txt, {d_level_x + d_level_w + (2 * factor), d_level_y});
        game::TheMouse().Show();

        transmit = 1;
        break;

      /*------------------------------------------------------------------
      User edits the credits value; retransmit new game options
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonCredits):
        TheSession().credits() = base::ParseIntegerOr<int>(credbuf, 0);
        transmit = 1;
        break;

      /*------------------------------------------------------------------
      Toggle bases:
      - Clear scenario list & rebuild it with new names
      - toggle bases button, change its text
      - adjust the MPlayerUnitCount to reflect the new allowed range,
        using the current gauge setting
      - Change the unit count gauge limit & value
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonBases):
        if (TheSession().bases()) {
          TheSession().bases() = 0;
          basesbtn.TurnOff();
          basesbtn.SetText(TXT_BASES_OFF);
          TheSession().unit_count() =
              base::FixedToCardinal(
                  base::At(TheSession().unit_count_max(), 0) -
                      base::At(TheSession().unit_count_min(), 0),
                  base::CardinalToFixed(
                      base::At(TheSession().unit_count_max(), 1) -
                          base::At(TheSession().unit_count_min(), 1),
                      TheSession().unit_count() -
                          base::At(TheSession().unit_count_min(), 1))) +
              base::At(TheSession().unit_count_min(), 0);
        } else {
          TheSession().bases() = 1;
          basesbtn.TurnOn();
          basesbtn.SetText(TXT_BASES_ON);
          TheSession().unit_count() =
              base::FixedToCardinal(
                  base::At(TheSession().unit_count_max(), 1) -
                      base::At(TheSession().unit_count_min(), 1),
                  base::CardinalToFixed(
                      base::At(TheSession().unit_count_max(), 0) -
                          base::At(TheSession().unit_count_min(), 0),
                      TheSession().unit_count() -
                          base::At(TheSession().unit_count_min(), 0))) +
              base::At(TheSession().unit_count_min(), 1);
        }
        TheSession().credits() = base::ParseIntegerOr<int>(credbuf, 0);
        countgauge.SetMaximum(
            base::At(TheSession().unit_count_max(), TheSession().bases()) -
            base::At(TheSession().unit_count_min(), TheSession().bases()));
        countgauge.SetValue(
            TheSession().unit_count() -
            base::At(TheSession().unit_count_min(), TheSession().bases()));
        transmit = 1;
        countgauge.FlagToRedraw();
        display = REDRAW_UNIT_COUNT;
        break;

      /*------------------------------------------------------------------
      Toggle tiberium
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonTiberium):
        if (TheSession().tiberium()) {
          TheSession().tiberium() = 0;
          TheSpecialFlags().tiberium_grows = 0;
          TheSpecialFlags().tiberium_spreads = 0;
          tiberiumbtn.TurnOff();
          tiberiumbtn.SetText(TXT_TIBERIUM_OFF);
        } else {
          TheSession().tiberium() = 1;
          TheSpecialFlags().tiberium_grows = 1;
          TheSpecialFlags().tiberium_spreads = 1;
          tiberiumbtn.TurnOn();
          tiberiumbtn.SetText(TXT_TIBERIUM_ON);
        }
        TheSession().credits() = base::ParseIntegerOr<int>(credbuf, 0);
        transmit = 1;
        break;

      /*------------------------------------------------------------------
      Toggle goodies
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonGoodies):
        if (TheSession().crates()) {
          TheSession().crates() = 0;
          goodiesbtn.TurnOff();
          goodiesbtn.SetText(TXT_CRATES_OFF);
        } else {
          TheSession().crates() = 1;
          goodiesbtn.TurnOn();
          goodiesbtn.SetText(TXT_CRATES_ON);
        }
        TheSession().credits() = base::ParseIntegerOr<int>(credbuf, 0);
        transmit = 1;
        break;

      /*------------------------------------------------------------------
      Toggle ghosts/capture-the-flag
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonGhosts):
        if (!TheSession().ghosts() &&
            !TheSpecialFlags().capture_the_flag) {  // ghosts OFF => ghosts ON
          TheSession().ghosts() = 1;
          TheSpecialFlags().capture_the_flag = 0;
          ghostsbtn.TurnOn();
          ghostsbtn.SetText(TXT_AI_PLAYERS_ON);
        } else {
          if (TheSession().ghosts()) {  // ghosts ON => capture-flag
            TheSession().ghosts() = 0;
            TheSpecialFlags().capture_the_flag = 1;
            ghostsbtn.TurnOn();
            ghostsbtn.SetText(TXT_CAPTURE_THE_FLAG);
          } else {
            if (TheSpecialFlags().capture_the_flag) {  // capture-flag => AI OFF
              TheSession().ghosts() = 0;
              TheSpecialFlags().capture_the_flag = 0;
              ghostsbtn.TurnOff();
              ghostsbtn.SetText(TXT_AI_PLAYERS_OFF);
            }
          }
        }

        TheSession().credits() = base::ParseIntegerOr<int>(credbuf, 0);
        transmit = 1;
        break;

      /*------------------------------------------------------------------
      OK: exit loop with true status
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonOk):
        /*...............................................................
        If a new player has joined in the last second, don't allow
        an OK; force a wait longer than 1 second (to give all players
        a chance to know about this new guy)
        ...............................................................*/
        i = std::max<int>(
            static_cast<int>(TheNetwork().ipx().Global_Response_Time()) * 2,
            60);
        while (engine::platform::SystemTicks() - ok_timer < i) {
          TheNetwork().ipx().Service();
        }

        /*...............................................................
        If there are at least 2 players, go ahead & play; error otherwise
        ...............................................................*/
        if (TheSession().solo() || std::ssize(TheNetwork().players()) > 0) {
          rc = 1;
          process = false;
        } else {
          MessageDialog().Process(TXT_ONLY_ONE, TXT_OOPS, TXT_NONE);
          display = REDRAW_ALL;
        }
        break;

      /*------------------------------------------------------------------
      CANCEL: send a SIGN_OFF, bail out with error code
      ------------------------------------------------------------------*/
      case KN_ESC:
        if (TheSession().messages().Get_Edit_Buf() != nullptr) {
          TheSession().messages().Input(input);
          display = std::max(display, REDRAW_MESSAGE);
          break;
        }
        [[fallthrough]];
      case engine::window::ButtonKey(kButtonCancel):
        base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                        sizeof(GlobalPacketType));

        TheNetwork().global_packet().Command = NET_SIGN_OFF;
        base::SafeCopy(TheNetwork().global_packet().Name,
                       TheSession().player_name());

        /*...............................................................
        Broadcast my sign-off over my network
        ...............................................................*/
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

        /*...............................................................
        Broadcast my sign-off over a bridged network if there is one
        ...............................................................*/
        if (TheNetwork().is_bridge()) {
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
        }
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

        /*...............................................................
        And now, just be absolutely sure, send my sign-off to each
        player in my game.  (If there's a bridge between us, the other
        player will have specified my address, so he can cross the
        bridge; but I may not have specified a bridge address, so the
        only way I have of crossing the bridge is to send a packet
        directly to him.)
        ...............................................................*/
        for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 1,
              &TheNetwork().players().at(base::ToSize(i))->Address);
          TheNetwork().ipx().Service();
        }
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }
        base::At(TheSession().game_name(), 0) = 0;
        process = false;
        rc = 0;
        break;

      /*------------------------------------------------------------------
      Default: manage the inter-player messages
      ------------------------------------------------------------------*/
      default:
        /*...............................................................
        F4/SEND/'M' = send a message
        ...............................................................*/
        if (TheSession().messages().Get_Edit_Buf() == nullptr) {
          if (input == KN_M ||
              input == engine::window::ButtonKey(kButtonSend) ||
              input == KN_F4) {
            base::FillBytes(base::ObjectBytes(txt), 0, 80);

            base::SafeCopy(txt, Text_String(TXT_TO_ALL));  // "To All:"

            TheSession().messages().Add_Edit(
                base::At(TheSession().text_colors(),
                         TheSession().color_index()),
                FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_FULLSHADOW,
                txt, d_message_w - (70 * factor));

            credit_edt.ClearFocus();
            credit_edt.FlagToRedraw();
            display = std::max(display, REDRAW_MESSAGE);

            break;
          }
        } else {
          /*...............................................................
          If we're already editing a message and the user clicks on
          'Send', translate our input to a Return so Messages.Input()
          will work properly.
          ...............................................................*/
          if (input == engine::window::ButtonKey(kButtonSend)) {
            input = KN_RETURN;
          }
        }

        /*...............................................................
        Manage the message system (get rid of old messages)
        ...............................................................*/
        if (TheSession().messages().Manage()) {
          display = std::max(display, REDRAW_MESSAGE);
        }

        /*...............................................................
        Re-draw the messages & service keyboard input for any message
        being edited.
        ...............................................................*/
        i = TheSession().messages().Input(input);

        /*...............................................................
        If 'Input' returned 1, it means refresh the message display.
        ...............................................................*/
        if (i == 1) {
          TheSession().messages().Draw(view);
        } else if (i == 2) {
          /*...............................................................
          If 'Input' returned 2, it means redraw the message display.
          ...............................................................*/
          display = std::max(display, REDRAW_MESSAGE);
        } else if (i == 3) {
          /*...............................................................
          If 'input' returned 3, it means send the current message.
          ...............................................................*/

          sent_so_far = 0;
          magic_number = MESSAGE_HEAD_MAGIC_NUMBER;
          message_length = static_cast<int>(
              std::string_view(TheSession().messages().Get_Edit_Buf()).size());
          crc = static_cast<uint16_t>(
              CrcEngine::Compute(TheSession().messages().Get_Edit_Buf()) &
              0xffff);
          while (sent_so_far < message_length) {
            base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                            sizeof(GlobalPacketType));
            TheNetwork().global_packet().Command = NET_MESSAGE;
            base::SafeCopy(TheNetwork().global_packet().Name,
                           TheSession().player_name());
            int32_t actual_message_size = COMPAT_MESSAGE_LENGTH - 5;
            TheNetwork()
                .global_packet()
                .UpdateData<GlobalPacketType::MessageData>(
                    [&](GlobalPacketType::MessageData& d) {
                      base::SafeCopy(
                          std::span(d.Buf).first(COMPAT_MESSAGE_LENGTH - 4),
                          std::string_view(
                              TheSession().messages().Get_Edit_Buf())
                              .substr(base::ToSize(sent_so_far)));

                      /*
                      ** Steve I's stuff for splitting message on word boundries
                      */

                      /* Start at the end of the message and find a space with
                       * 10 chars.
                       */
                      const auto the_string = std::span(d.Buf);
                      while (COMPAT_MESSAGE_LENGTH - 5 - actual_message_size <
                                 10 &&
                             base::At(the_string,
                                      base::ToSize(actual_message_size)) !=
                                 ' ') {
                        --actual_message_size;
                      }
                      if (base::At(the_string,
                                   base::ToSize(actual_message_size)) == ' ') {
                        /* Now delete the extra characters after the space (they
                         * musnt print) */
                        for (int k = 0; k < COMPAT_MESSAGE_LENGTH - 5 -
                                                actual_message_size;
                             k++) {
                          base::At(the_string,
                                   base::ToSize(k + actual_message_size)) =
                              static_cast<char>(0xff);
                        }
                      } else {
                        actual_message_size = COMPAT_MESSAGE_LENGTH - 5;
                      }

                      base::At(d.Buf, COMPAT_MESSAGE_LENGTH - 5) = 0;
                      base::WriteUnaligned(base::ObjectBytes(d.Buf).subspan(
                                               COMPAT_MESSAGE_LENGTH - 4),
                                           magic_number);
                      base::WriteUnaligned(base::ObjectBytes(d.Buf).subspan(
                                               COMPAT_MESSAGE_LENGTH - 2),
                                           crc);

                      d.ID = static_cast<unsigned char>(Build_MPlayerID(
                          TheSession().color_index(), TheSession().house()));
                      d.NameCRC = Compute_Name_CRC(TheSession().game_name());
                    });

            /*..................................................................
            Send the message to every player in our player list.
            ..................................................................*/
            for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
              TheNetwork().ipx().Send_Global_Message(
                  base::ObjectBytes(TheNetwork().global_packet()),
                  sizeof(GlobalPacketType), 1,
                  &TheNetwork().players().at(base::ToSize(i))->Address);
              TheNetwork().ipx().Service();
            }
            /*..................................................................
            Add the message to our own list, since we're not in the player list
            on this dialog.
            ..................................................................*/
            std::string message = base::FormatRuntime(
                Text_String(TXT_FROM), TheSession().player_name(),
                TheNetwork()
                    .global_packet()
                    .data<GlobalPacketType::MessageData>()
                    .Buf);
            TheSession().messages().Add_Message(
                message.data(),
                base::At(TheSession().text_colors(),
                         TheSession().color_index()),
                FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_FULLSHADOW,
                1200, magic_number, crc);

            magic_number++;
            sent_so_far =
                sent_so_far + actual_message_size;  // COMPAT_MESSAGE_LENGTH-5;
          }
          display = std::max(display, REDRAW_MESSAGE);
        }
    }

    /*---------------------------------------------------------------------
    Detect editing of the credits buffer, transmit new values to players
    ---------------------------------------------------------------------*/
    if (base::ParseIntegerOr<int>(credbuf, 0) != old_cred) {
      old_cred = std::clamp(base::ParseIntegerOr<int>(credbuf, 0), 0, 9999);
      TheSession().credits() = old_cred;
      transmit = 1;
      absl::SNPrintF(credbuf, sizeof(credbuf), "%d", TheSession().credits());
      credit_edt.SetBuffer(credbuf, CREDITSBUF_MAX);
    }

    /*---------------------------------------------------------------------
    Process incoming packets
    ---------------------------------------------------------------------*/
    const JoinEventType whahoppa = Get_NewGame_Responses(&playerlist);
    if (whahoppa == EV_NEW_PLAYER) {
      ok_timer = engine::platform::SystemTicks();
      transmit = 1;
    } else {
      if (whahoppa == EV_MESSAGE) {
        display = std::max(display, REDRAW_MESSAGE);
      }
    }

    /*---------------------------------------------------------------------
    If our Transmit flag is set, we need to send out a game option packet
    ---------------------------------------------------------------------*/
    if (transmit) {
      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                        sizeof(GlobalPacketType));

        TheNetwork().global_packet().Command = NET_GAME_OPTIONS;
        TheNetwork()
            .global_packet()
            .UpdateData<GlobalPacketType::ScenarioInfoData>(
                [&](GlobalPacketType::ScenarioInfoData& d) {
                  d.Scenario = static_cast<unsigned char>(
                      base::At(TheSession().scenario_files(),
                               TheSession().scenario_index()));
                  d.Credits = static_cast<unsigned int>(TheSession().credits());
                  d.IsBases = static_cast<unsigned int>(TheSession().bases());
                  d.IsTiberium =
                      static_cast<unsigned int>(TheSession().tiberium());
                  d.IsGoodies =
                      static_cast<unsigned int>(TheSession().crates());
                  d.IsGhosties =
                      static_cast<unsigned int>(TheSession().ghosts());
                  d.BuildLevel =
                      static_cast<unsigned char>(TheWorld().build_level());
                  d.UnitCount =
                      static_cast<unsigned char>(TheSession().unit_count());
                  d.Seed = TheWorld().seed();
                  d.Special = TheSpecialFlags();
                  d.GameSpeed = TheOptions().GameSpeed;
                });

        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 1,
            &TheNetwork().players().at(base::ToSize(i))->Address);
      }
      transmit = 0;
    }

    /*---------------------------------------------------------------------
    Ping every player in my game, to force the Global Channel to measure
    the connection response time.
    ---------------------------------------------------------------------*/
    if (engine::platform::SystemTicks() - ping_timer > 15) {
      base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                      sizeof(GlobalPacketType));
      TheNetwork().global_packet().Command = NET_PING;
      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 1,
            &TheNetwork().players().at(base::ToSize(i))->Address);
      }
      ping_timer = engine::platform::SystemTicks();
    }

    /*---------------------------------------------------------------------
    Service the Ipx connections
    ---------------------------------------------------------------------*/
    TheNetwork().ipx().Service();

    /*---------------------------------------------------------------------
    Service the sounds & score; GameActive must be false at this point,
    so Call_Back() doesn't intercept global messages from me!
    ---------------------------------------------------------------------*/
    Call_Back();

  } /* end of while */

  /*------------------------------------------------------------------------
  Establish connections with all other players.
  ------------------------------------------------------------------------*/
  if (rc) {
    /*.....................................................................
    Set the number of players in this game, and my ID
    .....................................................................*/
    TheSession().player_count() =
        static_cast<int>(std::ssize(TheNetwork().players())) + 1;
    TheSession().local_id() = static_cast<unsigned char>(
        Build_MPlayerID(TheSession().color_index(), TheSession().house()));

    /*.....................................................................
    Get the scenario filename
    .....................................................................*/
    TheWorld().scenario() =
        base::At(TheSession().scenario_files(), TheSession().scenario_index());

    /*.....................................................................
    Compute frame delay value for packet transmissions:
    - Divide global channel's response time by 8 (2 to convert to 1-way
      value, 4 more to convert from ticks to frames)
    .....................................................................*/
    TheSession().max_ahead() = std::max<int>(
        static_cast<int>(TheNetwork().ipx().Global_Response_Time()) / 8, 2);

    /*.....................................................................
    Send all players the NET_GO packet.  Wait until all ACK's have been
    received.
    .....................................................................*/
    base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                    sizeof(GlobalPacketType));
    TheNetwork().global_packet().Command = NET_GO;
    TheNetwork().global_packet().UpdateData<GlobalPacketType::ResponseTimeData>(
        [&](GlobalPacketType::ResponseTimeData& d) {
          d.OneWay = TheSession().max_ahead();
        });
    for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 1,
          &TheNetwork().players().at(base::ToSize(i))->Address);
      /*..................................................................
      Wait for all the ACK's to come in.
      ..................................................................*/
      while (TheNetwork().ipx().Global_Num_Send() > 0) {
        TheNetwork().ipx().Service();
      }
    }

    /*.....................................................................
    Form connections with all other players.  Form the IPX Connection ID
    from the player's Color (high byte) and House (low byte).  This
    will let us extract any player's color & house at any time.
    Fill in 'tmp_id' while we're doing this.
    .....................................................................*/
    for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
      id = static_cast<unsigned char>(
          Build_MPlayerID(TheNetwork().players().at(base::ToSize(i))->Color,
                          TheNetwork().players().at(base::ToSize(i))->House));

      base::At(tmp_id, i) = id;

      TheNetwork().ipx().Create_Connection(
          id, TheNetwork().players().at(base::ToSize(i))->Name,
          &TheNetwork().players().at(base::ToSize(i))->Address);
    }
    base::At(tmp_id, i) = TheSession().local_id();

    /*.....................................................................
    Store every player's ID in the MPlayerID[] array.  This array will
    determine the order of event execution, so the ID's must be stored
    in the same order on all systems.
    .....................................................................*/
    for (i = 0; i < TheSession().player_count(); i++) {
      min_index = 0;
      min_id = 0xff;
      for (j = 0; j < TheSession().player_count(); j++) {
        if (base::At(tmp_id, j) < min_id) {
          min_id = base::At(tmp_id, j);
          min_index = j;
        }
      }
      base::At(TheSession().player_ids(), i) = base::At(tmp_id, min_index);
      base::At(tmp_id, min_index) = 0xff;
    }
    /*.....................................................................
    Fill in the array of player names, including my own.
    .....................................................................*/
    for (i = 0; i < TheSession().player_count(); i++) {
      if (base::At(TheSession().player_ids(), i) == TheSession().local_id()) {
        base::SafeCopy(base::At(TheSession().player_names(), i),
                       TheSession().player_name());
      } else {
        base::SafeCopy(base::At(TheSession().player_names(), i),
                       TheNetwork().ipx().Connection_Name(
                           base::At(TheSession().player_ids(), i)));
      }
    }
  }

  /*------------------------------------------------------------------------
  Init network timing values, using previous response times as a measure
  of what our retry delta & timeout should be.
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Set_Timing(TheNetwork().ipx().Global_Response_Time() + 2,
                                -1,
                                TheNetwork().ipx().Global_Response_Time() * 4);

  /*------------------------------------------------------------------------
  Clear all lists
  ------------------------------------------------------------------------*/
  while (scenariolist.Count()) {
    scenariolist.RemoveItem(scenariolist.Item(0));
  }
  Clear_Player_List(&playerlist);

  /*------------------------------------------------------------------------
  Restore screen
  ------------------------------------------------------------------------*/
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  return rc;
}

/***************************************************************************
 * Get_NewGame_Responses -- processes packets for New Game dialog          *
 *                                                                         *
 * This routine can modify the contents of the given list box, as well * as the
 *contents of the Players Vector global.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		playerlist		list of players in this game
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		EV_NONE = nothing happened
 ** EV_NEW_PLAYER = a new player has joined; false otherwise
 ** EV_MESSAGE = a message was received
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/18/1995 BRR : Created.                                             *
 *=========================================================================*/
static JoinEventType Get_NewGame_Responses(ColorListClass* playerlist) {
  char item[kGameListItemSize];  // general-purpose string
  JoinEventType retval = EV_NONE;

  /*------------------------------------------------------------------------
  If there is no incoming packet, just return
  ------------------------------------------------------------------------*/
  const int rc = TheNetwork().ipx().Get_Global_Message(
      base::ObjectBytes(TheNetwork().global_packet()),
      &TheNetwork().global_packet_length(), &TheNetwork().global_address(),
      &TheNetwork().product_id());
  if (!rc ||
      TheNetwork().product_id() != IPXGlobalConnClass::kCommandAndConquer) {
    return EV_NONE;
  }

  /*------------------------------------------------------------------------
  Try to handle the packet in a standard way
  ------------------------------------------------------------------------*/
  if (Process_Global_Packet(&TheNetwork().global_packet(),
                            &TheNetwork().global_address())) {
    return EV_NONE;
  }

  /*------------------------------------------------------------------------
  NET_QUERY_JOIN:
  ------------------------------------------------------------------------*/
  if (TheNetwork().global_packet().Command == NET_QUERY_JOIN) {
    /*.....................................................................
    See if this name is unique:
    - If the name matches, but the address is different, reject this player
    - If the name & address match, this packet must be a re-send of a
      prevous request; in this case, do nothing.  The other player must have
      received my CONFIRM_JOIN packet (since it was sent with an ACK
      required), so we can ignore this resend.
    .....................................................................*/
    int found = 0;
    int resend = 0;
    for (int i = 0; i < std::ssize(TheNetwork().players()); i++) {
      if ((std::string_view(TheNetwork().players().at(base::ToSize(i))->Name) ==
           TheNetwork().global_packet().Name)) {
        if (TheNetwork().players().at(base::ToSize(i))->Address !=
            TheNetwork().global_address()) {
          found = 1;
        } else {
          resend = 1;
        }
        break;
      }
    }
    if ((std::string_view(TheSession().player_name()) ==
         TheNetwork().global_packet().Name)) {
      found = 1;
    }

    /*.....................................................................
    Reject if name is a duplicate, or if there are too many players:
    .....................................................................*/
    if (found ||
        (std::ssize(TheNetwork().players()) >= TheSession().max_players() - 1 &&
         !resend)) {
      base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                      sizeof(GlobalPacketType));

      TheNetwork().global_packet().Command = NET_REJECT_JOIN;

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 1, &TheNetwork().global_address());
    } else if (!resend) {
      /*.....................................................................
      If this packet is NOT a resend, accept the player.  Grant him the
      requested color if possible.
      .....................................................................*/
      /*..................................................................
      Add node to the Vector list
      ..................................................................*/
      auto* who = TheNetwork()
                      .players()
                      .emplace_back(std::make_unique<PlayerNode>())
                      .get();  // node to add to Players Vector
      base::SafeCopy(who->Name, TheNetwork().global_packet().Name);
      who->Address = TheNetwork().global_address();
      who->House = TheNetwork()
                       .global_packet()
                       .data<GlobalPacketType::PlayerInfoData>()
                       .House;

      /*..................................................................
      Set player's color; if requested color isn't used, give it to him;
      otherwise, give him the 1st available color.  Mark the color we
      give him as used.
      ..................................................................*/
      if (TheNetwork()
                  .global_packet()
                  .data<GlobalPacketType::PlayerInfoData>()
                  .Color < MAX_MPLAYER_COLORS &&
          base::At(color_used, TheNetwork()
                                   .global_packet()
                                   .data<GlobalPacketType::PlayerInfoData>()
                                   .Color) == 0) {
        who->Color = static_cast<unsigned char>(
            TheNetwork()
                .global_packet()
                .data<GlobalPacketType::PlayerInfoData>()
                .Color);
      } else {
        for (int i = 0; i < MAX_MPLAYER_COLORS; i++) {
          if (base::At(color_used, i) == 0) {
            who->Color = static_cast<unsigned char>(i);
            break;
          }
        }
      }
      base::At(color_used, who->Color) = 1;

      /*..................................................................
      Add player name to the list box
      ..................................................................*/
      if (TheNetwork()
              .global_packet()
              .data<GlobalPacketType::PlayerInfoData>()
              .House == HOUSE_GOOD) {
        absl::SNPrintF(item, sizeof(item), "%s\t%s",
                       TheNetwork().global_packet().Name,
                       Text_String(TXT_G_D_I));
      } else {
        absl::SNPrintF(item, sizeof(item), "%s\t%s",
                       TheNetwork().global_packet().Name,
                       Text_String(TXT_N_O_D));
      }
      playerlist->Add_Item(item,
                           base::At(TheSession().text_colors(), who->Color));

      /*..................................................................
      Send a confirmation packet
      ..................................................................*/
      base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                      sizeof(GlobalPacketType));

      TheNetwork().global_packet().Command = NET_CONFIRM_JOIN;
      base::SafeCopy(TheNetwork().global_packet().Name,
                     TheSession().player_name());
      TheNetwork().global_packet().UpdateData<GlobalPacketType::PlayerInfoData>(
          [&](GlobalPacketType::PlayerInfoData& d) {
            d.House = who->House;
            d.Color = who->Color;
          });

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 1, &TheNetwork().global_address());

      retval = EV_NEW_PLAYER;
    }
  } else if (TheNetwork().global_packet().Command == NET_SIGN_OFF) {
    /*------------------------------------------------------------------------
    NET_SIGN_OFF: Another system is signing off: search for that system in
    the player list, & remove it if found
    ------------------------------------------------------------------------*/
    for (int i = 0; i < std::ssize(TheNetwork().players()); i++) {
      /*
      ....................... Name found; remove it ......................
      */
      if ((std::string_view(TheNetwork().players().at(base::ToSize(i))->Name) ==
           TheNetwork().global_packet().Name) &&
          TheNetwork().players().at(base::ToSize(i))->Address ==
              TheNetwork().global_address()) {
        /*...............................................................
        Remove from the list box
        ...............................................................*/
        playerlist->RemoveItem(i + 1);
        playerlist->FlagToRedraw();
        /*...............................................................
        Mark his color as available
        ...............................................................*/
        base::At(color_used,
                 TheNetwork().players().at(base::ToSize(i))->Color) = 0;
        /*...............................................................
        Delete from the Vector list
        ...............................................................*/
        TheNetwork().players().erase(TheNetwork().players().begin() + i);
        break;
      }
    }
  } else if (TheNetwork().global_packet().Command == NET_MESSAGE) {
    /*------------------------------------------------------------------------
    NET_MESSAGE: Someone is sending us a message
    ------------------------------------------------------------------------*/
    const auto received =
        TheNetwork().global_packet().data<GlobalPacketType::MessageData>();
    std::string message = base::FormatRuntime(
        Text_String(TXT_FROM), TheNetwork().global_packet().Name, received.Buf);
    const auto magic_number = base::ReadUnaligned<uint16_t>(
        base::ObjectBytes(received.Buf).subspan(COMPAT_MESSAGE_LENGTH - 4));
    const auto crc = base::ReadUnaligned<uint16_t>(
        base::ObjectBytes(received.Buf).subspan(COMPAT_MESSAGE_LENGTH - 2));
    const int color = static_cast<int>(MPlayerID_To_ColorIndex(received.ID));
    TheSession().messages().Add_Message(
        message.data(), base::At(TheSession().text_colors(), color),
        FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_FULLSHADOW, 1200,
        magic_number, crc);
    retval = EV_MESSAGE;
  }

  return retval;
}

/***************************************************************************
 * Compute_Name_CRC -- computes CRC from char string                       *
 *                                                                         *
 * INPUT:                                                                  *
 *		name		string to create CRC for
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		CRC
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   06/29/1995 BRR : Created.                                             *
 *=========================================================================*/
uint32_t Compute_Name_CRC(const char* name) {
  char buf[80];
  uint32_t crc = 0L;

  base::SafeCopy(buf, name);
  std::ranges::transform(base::MutableCString(buf), buf, absl::ascii_toupper);

  for (int i = 0; std::cmp_less(i, std::string_view(buf).size()); i++) {
    Add_CRC(&crc, static_cast<uint32_t>(base::At(buf, i)));
  }

  return crc;
}

/***************************************************************************
 * Net_Reconnect_Dialog -- Draws/updates the network reconnect dialog      *
 *                                                                         *
 * INPUT:                                                                  *
 *		reconn			1 = reconnect, 0 = waiting for
 *first-time connection	* fresh				1 = draw from scratch, 0
 *= only update time counter	* oldest_index	IPX connection index of oldest
 *connection 				* (only used for reconnection)
 ** timeval			value to print in the countdown field
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none.
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   07/08/1995 BRR : Created.                                             *
 *=========================================================================*/
void Net_Reconnect_Dialog(bool reconn, bool fresh, int oldest_index,
                          int timeval) {
  static int x;
  static int y;
  static int w;
  static int h;

  PixelView& view = TheScreen().visible_view();
  const int factor = view.width() == 320 ? 1 : 2;

  const int d_txt6_h = (6 * factor) + 1;
  const int d_margin = 5 * factor;

  // The font the dialog's lines print in, for measuring them.
  const FontStyle font = TextFontStyle(
      FontType::k6PointGradient, TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW);
  const TextPrinter centered(view,
                             {kCcGreen, game::kBlack, FontType::k6PointGradient,
                              TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW});

  /*------------------------------------------------------------------------
  Draw the dialog from scratch
  ------------------------------------------------------------------------*/
  if (fresh) {
    std::string status;
    if (reconn) {
      const int id = TheNetwork().ipx().Connection_ID(oldest_index);
      status = base::FormatRuntime(Text_String(TXT_RECONNECTING_TO),
                                   TheNetwork().ipx().Connection_Name(id));
    } else {
      status = Text_String(TXT_WAITING_FOR_CONNECTIONS);
    }
    const std::string time_allowed =
        base::FormatRuntime(Text_String(TXT_TIME_ALLOWED), timeval + 1);
    const char* buf3 = Text_String(TXT_PRESS_ESC);

    w = std::max<int>(StringPixelWidth(font, status.c_str()),
                      StringPixelWidth(font, time_allowed.c_str()));
    w = std::max<int>(StringPixelWidth(font, buf3), w);
    w += d_margin * 4;
    h = (d_txt6_h * 3) + (d_margin * 6);
    x = (160 * factor) - (w / 2);
    y = (100 * factor) - (h / 2);

    game::TheMouse().Hide();
    Dialog_Box(view, x, y, w, h);

    centered.Print(status.c_str(), {160 * factor, y + (d_margin * 2)});

    centered.Print(time_allowed.c_str(),
                   {160 * factor, y + (d_margin * 2) + d_txt6_h + d_margin});

    centered.Print(
        buf3, {160 * factor, y + (d_margin * 2) + ((d_txt6_h + d_margin) * 2)});

    game::TheMouse().Show();

  } else {
    /*------------------------------------------------------------------------
    Just update the timeout value on the dialog
    ------------------------------------------------------------------------*/
    game::TheMouse().Hide();

    const std::string time_allowed =
        base::FormatRuntime(Text_String(TXT_TIME_ALLOWED), timeval + 1);
    const int pixwidth = StringPixelWidth(font, time_allowed.c_str());
    view.FillRect(base::Rect{(160 * factor) - (pixwidth / 2) - 12,
                             y + (d_margin * 2) + d_txt6_h + d_margin,
                             pixwidth + 24, d_txt6_h},
                  game::kTransparentBlack);
    centered.Print(time_allowed.c_str(),
                   {160 * factor, y + (d_margin * 2) + d_txt6_h + d_margin});

    game::TheMouse().Show();
  }
}

/***********************************************************************************************
 * Wait_For_Focus -- Wait for game to be in focus before proceeding *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing *
 *                                                                                             *
 * OUTPUT:   Nothing *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 1/6/97 3:23PM ST : Created *
 *=============================================================================================*/
static void Wait_For_Focus() {
  engine::platform::Countdown<engine::platform::SystemTickSource> focus_timer;
  focus_timer.Set(int64_t{5} * 60);
  /*
  ** Process the message loop until we are in focus.
  */
  if (!TheGameState().in_focus()) {
    CCDebugString("C&C95 - Waiting for game to come into focus.");
    do {
      CCDebugString(".");
      game::TheKeyboard().Peek();
      if (!focus_timer.Remaining()) {
        focus_timer.Set(int64_t{5} * 60);
      }

    } while (!TheGameState().in_focus());
    CCDebugString("\n");
  }
}

/***********************************************************************************************
 * Net_Fake_New_Dialog -- Just like Net_New_Dialog but without the Dialog. For
 *internet play   *
 *                                                                                             *
 *  This 'dialog' does all the non-dialog game set up stuff that is done in the
 *normal         * network game set up dialog. The only visible button is
 *'cancel'                             *
 *                                                                                             *
 * INPUT:    Nothing *
 *                                                                                             *
 * OUTPUT:   true if successfully connected *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 5/24/96 10:34AM ST : Created *
 *=============================================================================================*/
static int Net_Fake_New_Dialog() {
  PixelView& view = TheScreen().visible_view();
  const int factor = view.width() == 320 ? 1 : 2;

  const int d_dialog_w = 120 * factor;                       // dialog width
  const int d_dialog_h = 80 * factor;                        // dialog height
  const int d_dialog_x = ((320 * factor) - d_dialog_w) / 2;  // dialog x-coord
  const int d_dialog_y = ((200 * factor) - d_dialog_h) / 2;  // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);     // center x-coord

  // d_playerlist_w = 100;
  const int d_playerlist_w = 106 * factor;
  const int d_playerlist_h = 27 * factor;
  // int d_playerlist_x = 10 * factor;	//off screen
  const int d_playerlist_x = 500 * factor;  // 10 * factor;	//off screen
  const int d_playerlist_y = d_dialog_y + 20;

#if (defined(GERMAN) || defined(FRENCH))
  int d_cancel_w = 50 * factor;
#else
  const int d_cancel_w = 45 * factor;
#endif
  const int d_cancel_h = 9 * factor;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_dialog_y + d_dialog_h - (20 * factor);

#if (defined(GERMAN) || defined(FRENCH))
  int width = 160 * factor;
  int height = 80 * factor;
#else
  int width = 120 * factor;
  int height = 80 * factor;
#endif  // GERMAN | FRENCH

  bool player_joined = false;
  engine::platform::Countdown<engine::platform::SystemTickSource> join_timer;

  // Format_Window_String inserts line breaks in place, so format a copy rather
  // than the shared string table.
  char buffer[80 * 3];
  base::SafeCopy(buffer, Text_String(TXT_CONNECTING));
  Format_Window_String(TextFontStyle(FontType::k6PointGradient, TPF_NOSHADOW),
                       buffer, view.height(), width, height);

#if (defined(GERMAN) || defined(FRENCH))
  d_dialog_w = width + 25 * factor;
  d_dialog_x = ((320 * factor - d_dialog_w) / 2);  // dialog x-coord
  d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
#endif

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonCancel = 100;
  constexpr int kButtonPlayerlist = 101;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_MESSAGE = 1,
    REDRAW_BUTTONS = 2,
    REDRAW_BACKGROUND = 3,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  engine::window::KeyNumber input = KN_NONE;

  char credbuf[CREDITSBUF_MAX];  // for credit edit box

  int64_t ok_timer = 0;  // for timing OK button
  int rc = 0;
  int i = 0;
  int j = 0;
  char item[kGameListItemSize];
  const int tabs[] = {77 * factor};  // tabs for player list box

  int64_t ping_timer = 0;  // for sending Ping packets

  unsigned char tmp_id[MAX_PLAYERS] =
      {};                    // temp storage for sorting player ID's
  int min_index = 0;         // for sorting player ID's
  unsigned char min_id = 0;  // for sorting player ID's
  unsigned char id = 0;      // connection ID
  JoinEventType whahoppa = EV_NONE;  // event generated by received packets

  std::span<const std::byte> up_button;
  std::span<const std::byte> down_button;

  if (TheGameState().in_main_loop()) {
    up_button = Hires_Retrieve("BTN-UP.SHP");
    down_button = Hires_Retrieve("BTN-DN.SHP");
  } else {
    up_button = Hires_Retrieve("BTN-UP2.SHP");
    down_button = Hires_Retrieve("BTN-DN2.SHP");
  }

  /*........................................................................
  Buttons
  ........................................................................*/

  ColorListClass playerlist(kUiSkin, kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            FontType::k6PointGradient,
                            TPF_USE_GRAD_PAL | TPF_NOSHADOW, up_button,
                            down_button);

  game::TextButton cancelbtn(
      kUiSkin, kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      // #if (GERMAN | FRENCH)
      //		d_cancel_x, d_cancel_y);
      // #else
      base::Point{d_cancel_x, d_cancel_y}, d_cancel_w, d_cancel_h);
  // #endif

  CCDebugString("C&C95 - In new game dialog - initialising lists.\n");
  /*
  ------------------------- Build the button list --------------------------
  */
  game::GadgetList commands;
  commands.Add(playerlist);  // button list
  commands.Add(cancelbtn);

  playerlist.set_tabs(tabs);

  /*
  ----------------------------- Various Inits ------------------------------
  */

  absl::SNPrintF(credbuf, sizeof(credbuf), "%d", TheSession().credits());

  /*........................................................................
  Init other scenario parameters
  ........................................................................*/
  TheSpecialFlags().tiberium_grows =
      static_cast<unsigned>(TheSession().tiberium());
  TheSpecialFlags().tiberium_spreads =
      static_cast<unsigned>(TheSession().tiberium());
  int transmit = 0;  // 1 = re-transmit new game options

  /*........................................................................
  Init player color-used flags
  ........................................................................*/
  for (i = 0; i < MAX_MPLAYER_COLORS; i++) {
    base::At(color_used, i) = 0;  // init all colors to available
  }
  base::At(color_used, TheSession().color_index()) = 1;  // set my color to used
  playerlist.Set_Selected_Style(ColorListClass::SELECT_BAR, kCcGreenShadow);

  /*........................................................................
  Init random-number generator, & create a seed to be used for all random
  numbers from here on out
  ........................................................................*/
  TheWorld().seed() = engine::platform::RandomSeed();

  /*------------------------------------------------------------------------
  Add myself to the list.  Note that since I'm not in the Players Vector,
  the Vector & listbox are now 1 out of sync.
  ------------------------------------------------------------------------*/
  if (TheSession().house() == HOUSE_GOOD) {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().player_name(),
                   Text_String(TXT_G_D_I));
  } else {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().player_name(),
                   Text_String(TXT_N_O_D));
  }
  playerlist.Add_Item(
      item, base::At(TheSession().text_colors(), TheSession().color_index()));

  Wait_For_Focus();

  CCDebugString("C&C95 - About to uncompress title page.\n");
  Load_Title_Page(true);
  CCDebugString("C&C95 - About to set the palette.\n");
  Set_Palette(ThePalettes().title_palette());
  CCDebugString("C&C95 - Palette was set OK.\n");

  char a_buffer[128];
  absl::SNPrintF(a_buffer, sizeof(a_buffer), "Number of players:%d",
                 static_cast<int>(std::ssize(TheNetwork().players())));
  CCDebugString(a_buffer);

  CCDebugString("C&C95 - About to reveal mouse\n");
  game::TheMouse().ForceShow();

  /*
  ---------------------------- Processing loop -----------------------------
  */
  CCDebugString("C&C95 - Entering join dialogue loop\n");
  while (process) {

    /*
    ...................... Refresh display if needed ......................
    */
    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();
      /*
      .................. Redraw backgound & dialog box ...................
      */
      if (display >= REDRAW_BACKGROUND) {
        Load_Title_Page(true);
        Set_Palette(ThePalettes().title_palette());

        Dialog_Box(view, d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        Draw_Caption(view, TXT_NONE, d_dialog_x, d_dialog_y, d_dialog_w);

        TextPrinter(
            view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                   TPF_USE_GRAD_PAL | TPF_NOSHADOW})
            .Print(buffer,
                   {d_dialog_cx - (width / 2), d_dialog_y + (25 * factor)});
      }

      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        commands.DrawAll(view);
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    input = commands.Input(view).key;

    /*
    ---------------------------- Process input ----------------------------
    */
    switch (static_cast<int>(input)) {
      /*------------------------------------------------------------------
      CANCEL: send a SIGN_OFF, bail out with error code
      ------------------------------------------------------------------*/
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                        sizeof(GlobalPacketType));

        TheNetwork().global_packet().Command = NET_SIGN_OFF;
        base::SafeCopy(TheNetwork().global_packet().Name,
                       TheSession().player_name());

        /*...............................................................
        Broadcast my sign-off over my network
        ...............................................................*/
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

        /*...............................................................
        Broadcast my sign-off over a bridged network if there is one
        ...............................................................*/
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

        /*...............................................................
        And now, just be absolutely sure, send my sign-off to each
        player in my game.  (If there's a bridge between us, the other
        player will have specified my address, so he can cross the
        bridge; but I may not have specified a bridge address, so the
        only way I have of crossing the bridge is to send a packet
        directly to him.)
        ...............................................................*/
        for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 1,
              &TheNetwork().players().at(base::ToSize(i))->Address);
          TheNetwork().ipx().Service();
        }
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }
        base::At(TheSession().game_name(), 0) = 0;
        process = false;
        rc = 0;
#ifdef _WIN32
        Send_Data_To_DDE_Server("Hello", strlen("Hello"),
                                DDEServerClass::DDE_CONNECTION_FAILED);
#endif
        TheNetwork().statistics_sent() = false;
        Spawn_WChat(false);
        break;

      /*------------------------------------------------------------------
      default: exit loop with true status
      ------------------------------------------------------------------*/
      default:
        if (std::ssize(TheNetwork().players()) > 0) {

          // char ddkks[128];
          // sprintf (ddkks, "C&C95 - Players.Count() = %d\n", Players.Count());
          // CCDebugString (ddkks);

          /*
          ** Wait for several secs after receiving request to join before
          *sending
          ** start game packet
          */
          if (!player_joined) {
            player_joined = true;
            join_timer.Set(int64_t{3} * 60);
            break;
          }
          if (join_timer.Remaining()) {
            break;
          }

          CCDebugString("C&C95 - Join timer expired\n");

          /*...............................................................
          If a new player has joined in the last second, don't allow
          an OK; force a wait longer than 2 seconds (to give all players
          a chance to know about this new guy)
          ...............................................................*/
          i = std::max<int>(
              static_cast<int>(TheNetwork().ipx().Global_Response_Time()) * 2,
              120);
          while (engine::platform::SystemTicks() - ok_timer < i) {
            TheNetwork().ipx().Service();
          }

          /*...............................................................
          If there are at least 2 players, go ahead & play; error otherwise
          ...............................................................*/
          if (TheSession().solo() || std::ssize(TheNetwork().players()) > 0) {
            rc = 1;
            process = false;
          } else {
            MessageDialog().Process(TXT_ONLY_ONE, TXT_OOPS, TXT_NONE);
            display = REDRAW_ALL;
          }
        }
        break;
    }

    /*---------------------------------------------------------------------
    Process incoming packets
    ---------------------------------------------------------------------*/
    whahoppa = Get_NewGame_Responses(&playerlist);
    if (whahoppa == EV_NEW_PLAYER) {
      ok_timer = engine::platform::SystemTicks();
      transmit = 1;
    } else {
      if (whahoppa == EV_MESSAGE) {
        display = REDRAW_MESSAGE;
      }
    }

    /*---------------------------------------------------------------------
    If our Transmit flag is set, we need to send out a game option packet
    ---------------------------------------------------------------------*/
    if (transmit) {
      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                        sizeof(GlobalPacketType));

        TheNetwork().global_packet().Command = NET_GAME_OPTIONS;
        TheNetwork()
            .global_packet()
            .UpdateData<GlobalPacketType::ScenarioInfoData>(
                [&](GlobalPacketType::ScenarioInfoData& d) {
                  d.Scenario = static_cast<unsigned char>(
                      TheSession()
                          .scenario_index());  // MPlayerFilenum[ScenarioIdx];
                  d.Credits = static_cast<unsigned int>(TheSession().credits());
                  d.IsBases = static_cast<unsigned int>(TheSession().bases());
                  d.IsTiberium =
                      static_cast<unsigned int>(TheSession().tiberium());
                  d.IsGoodies =
                      static_cast<unsigned int>(TheSession().crates());
                  d.IsGhosties =
                      static_cast<unsigned int>(TheSession().ghosts());
                  d.BuildLevel =
                      static_cast<unsigned char>(TheWorld().build_level());
                  d.UnitCount =
                      static_cast<unsigned char>(TheSession().unit_count());
                  d.Seed = TheWorld().seed();
                  d.Special = TheSpecialFlags();
                  d.GameSpeed = TheOptions().GameSpeed;
                });

        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 1,
            &TheNetwork().players().at(base::ToSize(i))->Address);
      }
      transmit = 0;
    }

    /*---------------------------------------------------------------------
    Ping every player in my game, to force the Global Channel to measure
    the connection response time.
    ---------------------------------------------------------------------*/
    if (engine::platform::SystemTicks() - ping_timer > 15) {
      base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                      sizeof(GlobalPacketType));
      TheNetwork().global_packet().Command = NET_PING;
      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 1,
            &TheNetwork().players().at(base::ToSize(i))->Address);
      }
      ping_timer = engine::platform::SystemTicks();
    }

    /*---------------------------------------------------------------------
    Service the Ipx connections
    ---------------------------------------------------------------------*/
    TheNetwork().ipx().Service();

    /*---------------------------------------------------------------------
    Service the sounds & score; GameActive must be false at this point,
    so Call_Back() doesn't intercept global messages from me!
    ---------------------------------------------------------------------*/
    Call_Back();

  } /* end of while */

  CCDebugString("C&C95 - Exited process loop\n");

  /*------------------------------------------------------------------------
  Establish connections with all other players.
  ------------------------------------------------------------------------*/
  if (rc) {
    /*.....................................................................
    Set the number of players in this game, and my ID
    .....................................................................*/
    TheSession().player_count() =
        static_cast<int>(std::ssize(TheNetwork().players())) + 1;
    TheSession().local_id() = static_cast<unsigned char>(
        Build_MPlayerID(TheSession().color_index(), TheSession().house()));

    /*.....................................................................
    Get the scenario filename
    .....................................................................*/
    TheWorld().scenario() =
        TheSession()
            .scenario_index();  // PlayerFilenum[ScenarioIdx]; We are passed
                                // actual number now from wchat not index from
    // Scenario = MPlayerFilenum[ScenarioIdx];

    /*.....................................................................
    Compute frame delay value for packet transmissions:
    - Divide global channel's response time by 8 (2 to convert to 1-way
      value, 4 more to convert from ticks to frames)
    .....................................................................*/
    TheSession().max_ahead() = std::max<int>(
        static_cast<int>(TheNetwork().ipx().Global_Response_Time()) / 8, 2);

    /*.....................................................................
    Send all players the NET_GO packet.  Wait until all ACK's have been
    received.
    .....................................................................*/
    CCDebugString("C&C95 - Sending the 'GO' packet\n");
    base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                    sizeof(GlobalPacketType));
    TheNetwork().global_packet().Command = NET_GO;
    TheNetwork().global_packet().UpdateData<GlobalPacketType::ResponseTimeData>(
        [&](GlobalPacketType::ResponseTimeData& d) {
          d.OneWay = TheSession().max_ahead();
        });
    for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
      char flopbuf[128];
      absl::SNPrintF(flopbuf, sizeof(flopbuf),
                     "Sending 'GO' packet to address %d\n",
                     base::ReadUnaligned<uint16_t>(base::ObjectBytes(
                         TheNetwork().players().at(base::ToSize(i))->Address)));
      CCDebugString(flopbuf);

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 1,
          &TheNetwork().players().at(base::ToSize(i))->Address);
      /*..................................................................
      Wait for all the ACK's to come in.
      ..................................................................*/
      while (TheNetwork().ipx().Global_Num_Send() > 0) {
        TheNetwork().ipx().Service();
      }
    }

    /*.....................................................................
    Form connections with all other players.  Form the IPX Connection ID
    from the player's Color (high byte) and House (low byte).  This
    will let us extract any player's color & house at any time.
    Fill in 'tmp_id' while we're doing this.
    .....................................................................*/
    for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
      id = static_cast<unsigned char>(
          Build_MPlayerID(TheNetwork().players().at(base::ToSize(i))->Color,
                          TheNetwork().players().at(base::ToSize(i))->House));

      base::At(tmp_id, i) = id;

      TheNetwork().ipx().Create_Connection(
          id, TheNetwork().players().at(base::ToSize(i))->Name,
          &TheNetwork().players().at(base::ToSize(i))->Address);
    }

    base::At(tmp_id, i) = TheSession().local_id();

    /*.....................................................................
    Store every player's ID in the MPlayerID[] array.  This array will
    determine the order of event execution, so the ID's must be stored
    in the same order on all systems.
    .....................................................................*/
    for (i = 0; i < TheSession().player_count(); i++) {
      min_index = 0;
      min_id = 0xff;
      for (j = 0; j < TheSession().player_count(); j++) {
        if (base::At(tmp_id, j) < min_id) {
          min_id = base::At(tmp_id, j);
          min_index = j;
        }
      }
      base::At(TheSession().player_ids(), i) = base::At(tmp_id, min_index);
      base::At(tmp_id, min_index) = 0xff;
    }
    /*.....................................................................
    Fill in the array of player names, including my own.
    .....................................................................*/
    for (i = 0; i < TheSession().player_count(); i++) {
      if (base::At(TheSession().player_ids(), i) == TheSession().local_id()) {
        base::SafeCopy(base::At(TheSession().player_names(), i),
                       TheSession().player_name());
      } else {
        base::SafeCopy(base::At(TheSession().player_names(), i),
                       TheNetwork().ipx().Connection_Name(
                           base::At(TheSession().player_ids(), i)));
      }
    }
  }

  /*------------------------------------------------------------------------
  Init network timing values, using previous response times as a measure
  of what our retry delta & timeout should be.
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Set_Timing(TheNetwork().ipx().Global_Response_Time() + 2,
                                -1,
                                TheNetwork().ipx().Global_Response_Time() * 4);

  /*------------------------------------------------------------------------
  Clear all lists
  ------------------------------------------------------------------------*/
  Clear_Player_List(&playerlist);

  /*------------------------------------------------------------------------
  Restore screen
  ------------------------------------------------------------------------*/
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  if (rc) {
    Wait_For_Focus();
  }

  return rc;
}

/***********************************************************************************************
 * Net_Fake_Join_Dialog -- Like Net_Join_Dialog but with no dialogs. For
 *Internet Play.        *
 *                                                                                             *
 *  This 'dialog' does all the non-dialog game set up stuff that is done in the
 *normal         * network game set up dialog. The only visible button is
 *'cancel'                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing *
 *                                                                                             *
 * OUTPUT:   0 = good, -1 = bad *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 5/24/96 11:07AM ST : Created *
 *=============================================================================================*/

static int Net_Fake_Join_Dialog() {
  PixelView& view = TheScreen().visible_view();
  const int factor = view.width() == 320 ? 1 : 2;
  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  /* ###Change collision detected! C:\PROJECTS\CODE\NETDLG.CPP... */
  const int d_dialog_w = 120 * factor;                       // dialog width
  const int d_dialog_h = 80 * factor;                        // dialog height
  const int d_dialog_x = ((320 * factor) - d_dialog_w) / 2;  // dialog x-coord
  const int d_dialog_y = ((200 * factor) - d_dialog_h) / 2;  // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);     // center x-coord

  const int d_gamelist_w = 160 * factor;
  const int d_gamelist_h = 27 * factor;
  const int d_gamelist_x = 500 * factor;  // Off screen
  const int d_gamelist_y = d_dialog_y + 20;

  const int d_playerlist_w = 106 * factor;
  const int d_playerlist_h = 27 * factor;
  const int d_playerlist_x = 500 * factor;  // Off screen
  const int d_playerlist_y = d_gamelist_y + 20;

#if (defined(GERMAN) || defined(FRENCH))
  int d_cancel_w = 50 * factor;
#else
  const int d_cancel_w = 45 * factor;
#endif
  const int d_cancel_h = 9 * factor;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_dialog_y + d_dialog_h - (20 * factor);

  bool ready_to_go = false;

#if (defined(GERMAN) || defined(FRENCH))
  int width = 160 * factor;
  int height = 80 * factor;
#else
  int width = 120 * factor;
  int height = 80 * factor;
#endif  // GERMAN | FRENCH

  // Format_Window_String inserts line breaks in place, so format a copy rather
  // than the shared string table.
  char buffer[80 * 3];
  base::SafeCopy(buffer, Text_String(TXT_CONNECTING));
  Format_Window_String(TextFontStyle(FontType::k6PointGradient, TPF_NOSHADOW),
                       buffer, view.height(), width, height);

#if (defined(GERMAN) || defined(FRENCH))
  d_dialog_w = width + 25 * factor;
  d_dialog_x = ((320 * factor - d_dialog_w) / 2);  // dialog x-coord
  d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
#endif

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonCancel = 100;
  constexpr int kButtonGamelist = 101;
  constexpr int kButtonPlayerlist = 102;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_MESSAGE = 1,
    REDRAW_COLORS = 2,
    REDRAW_BUTTONS = 3,
    REDRAW_BACKGROUND = 4,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  engine::window::KeyNumber input = KN_NONE;

  JoinStateType joinstate = JOIN_NOTHING;  // current "state" of this dialog
  int game_index = -1;                     // index of currently-selected game
  int join_index = -1;                     // index of game we're joining
  int rc = 0;                              // -1 = user cancelled, 1 = New
  JoinEventType event = EV_NONE;           // event from incoming packet
  int i = 0;
  int j = 0;  // loop counter

  unsigned char tmp_id[MAX_PLAYERS] =
      {};                    // temp storage for sorting player ID's
  int min_index = 0;         // for sorting player ID's
  unsigned char min_id = 0;  // for sorting player ID's
  unsigned char id = 0;      // connection ID
  char item[kGameListItemSize];
  int64_t starttime = 0;


  std::span<const std::byte> up_button;
  std::span<const std::byte> down_button;

  if (TheGameState().in_main_loop()) {
    up_button = Hires_Retrieve("BTN-UP.SHP");
    down_button = Hires_Retrieve("BTN-DN.SHP");
  } else {
    up_button = Hires_Retrieve("BTN-UP2.SHP");
    down_button = Hires_Retrieve("BTN-DN2.SHP");
  }

  /*........................................................................
  Buttons
  ........................................................................*/
  game::GadgetList commands;  // button list

  ColorListClass playerlist(kUiSkin, kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            FontType::k6PointGradient,
                            TPF_USE_GRAD_PAL | TPF_NOSHADOW, up_button,
                            down_button);

  game::ListBox gamelist(
      kUiSkin, kButtonGamelist,
      base::Rect{d_gamelist_x, d_gamelist_y, d_gamelist_w, d_gamelist_h},
      FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW, up_button,
      down_button);

  game::TextButton cancelbtn(
      kUiSkin, kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      // #if (GERMAN | FRENCH)
      //		d_cancel_x, d_cancel_y);
      // #else
      base::Point{d_cancel_x, d_cancel_y}, d_cancel_w, d_cancel_h);
  // #endif

  /*
  ----------------------------- Various Inits ------------------------------
  */
  // MPlayerColorIdx = MPlayerPrefColor;			// init my
  // preferred color

  playerlist.Set_Selected_Style(ColorListClass::SELECT_NONE);

  /*
  --------------------------- Send network query ---------------------------
  */
  CCDebugString("C&C95 - About to call Send_Join_Queries.\n");
  Send_Join_Queries(game_index, 1, 0);

  Wait_For_Focus();

  CCDebugString("C&C95 - About to uncompress title page.\n");
  Load_Title_Page(true);
  CCDebugString("C&C95 - About to set the palette.\n");
  Set_Palette(ThePalettes().title_palette());
  CCDebugString("C&C95 - Palette was set OK.\n");

  char a_buffer[128];
  absl::SNPrintF(a_buffer, sizeof(a_buffer), "C&C95 - Number of players:%d\n",
                 static_cast<int>(std::ssize(TheNetwork().players())));
  CCDebugString(a_buffer);

  CCDebugString("C&C95 - About to reveal mouse\n");
  game::TheMouse().ForceShow();

  /*
  ---------------------------- Processing loop -----------------------------
  */
  CCDebugString("C&C95 - Entering join dialogue loop\n");
  while (process) {

    /*
    ...................... Refresh display if needed ......................
    */
    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();
      /*
      .................. Redraw backgound & dialog box ...................
      */
      if (display >= REDRAW_BACKGROUND) {
        Load_Title_Page(true);
        Set_Palette(ThePalettes().title_palette());

        Dialog_Box(view, d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        Draw_Caption(view, TXT_NONE, d_dialog_x, d_dialog_y, d_dialog_w);

        TextPrinter(
            view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                   TPF_USE_GRAD_PAL | TPF_NOSHADOW})
            .Print(buffer,
                   {d_dialog_cx - (width / 2), d_dialog_y + (25 * factor)});

        /*
        .................... Rebuild the button list ....................
        */
        commands.Clear();

        commands.Add(cancelbtn);
        commands.Add(gamelist);
        commands.Add(playerlist);
      }
      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        commands.DrawAll(view);
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    input = commands.Input(view).key;

    /*
    ---------------------------- Process input ----------------------------
    */
    switch (static_cast<int>(input)) {
      /*------------------------------------------------------------------
      CANCEL: send a SIGN_OFF
      - If we're part of a game, stay in this dialog; otherwise, exit
      ------------------------------------------------------------------*/
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                        sizeof(GlobalPacketType));

        TheNetwork().global_packet().Command = NET_SIGN_OFF;
        base::SafeCopy(TheNetwork().global_packet().Name,
                       TheSession().player_name());

        /*...............................................................
        If we're joined to a game, make extra sure the other players in
        that game know I'm exiting; send my SIGN_OFF as an ack-required
        packet.  Do not send this packet to myself (index 0).
        ...............................................................*/
        if (joinstate == JOIN_CONFIRMED) {
          //
          // Remove myself from the player list box
          //
          playerlist.RemoveItem(0);
          playerlist.FlagToRedraw();

          //
          // Remove myself from the Players list
          //
          TheNetwork().players().erase(TheNetwork().players().begin());

          for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
            TheNetwork().ipx().Send_Global_Message(
                base::ObjectBytes(TheNetwork().global_packet()),
                sizeof(GlobalPacketType), 1,
                &TheNetwork().players().at(base::ToSize(i))->Address);
            TheNetwork().ipx().Service();
          }
        }

        /*...............................................................
        Now broadcast my SIGN_OFF so other players looking at this game
        know I'm leaving.
        ...............................................................*/
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, nullptr);

        if (TheNetwork().is_bridge()) {
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheNetwork().global_packet()),
              sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
        }

        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

#ifdef _WIN32
        Send_Data_To_DDE_Server("Hello", strlen("Hello"),
                                DDEServerClass::DDE_CONNECTION_FAILED);
#endif
        TheNetwork().statistics_sent() = false;
        Spawn_WChat(false);
        process = false;
        rc = -1;
        break;

      /*------------------------------------------------------------------
      JOIN: send a join request packet & switch to waiting-for-confirmation
      mode.  (Request_To_Join fills in MPlayerName with my namebuf.)
      ------------------------------------------------------------------*/
      default:
        if (joinstate == JOIN_NOTHING &&
            std::ssize(TheNetwork().games()) != 0) {
          gamelist.SelectItem(0);
          join_index = gamelist.selected_index();
          if (Request_To_Join(TheSession().player_name(), join_index,
                              &playerlist, TheSession().house(),
                              TheSession().color_index())) {
            joinstate = JOIN_WAIT_CONFIRM;
          } else {
            display = REDRAW_ALL;
          }
        }
        break;
    }

    /*---------------------------------------------------------------------
    Resend our query packets
    ---------------------------------------------------------------------*/
    Send_Join_Queries(game_index, 0, 0);

    /*---------------------------------------------------------------------
    Process incoming packets
    ---------------------------------------------------------------------*/
    event = Get_Join_Responses(&joinstate, &gamelist, &playerlist, join_index);
    /*.....................................................................
    If we've changed state, redraw everything; if we're starting the game,
    break out of the loop.  If we've just joined, send out a player query
    so I'll get added to the list instantly.
    .....................................................................*/
    if (event == EV_STATE_CHANGE) {
      display = REDRAW_ALL;
      if (joinstate == JOIN_GAME_START) {
        CCDebugString("C&C95 - Received 'GO' packet\n");

        ready_to_go = true;
      } else {
        /*..................................................................
        If we're newly-confirmed, immediately send out a player query
        ..................................................................*/
        if (joinstate == JOIN_CONFIRMED) {
          Clear_Player_List(&playerlist);

          if (TheSession().house() == HOUSE_GOOD) {
            absl::SNPrintF(item, sizeof(item), "%s\t%s",
                           TheSession().player_name(), Text_String(TXT_G_D_I));
          } else {
            absl::SNPrintF(item, sizeof(item), "%s\t%s",
                           TheSession().player_name(), Text_String(TXT_N_O_D));
          }
          playerlist.Add_Item(item, base::At(TheSession().text_colors(),
                                             TheSession().color_index()));

          auto* const who = TheNetwork()
                                .players()
                                .emplace_back(std::make_unique<PlayerNode>())
                                .get();
          base::SafeCopy(who->Name, TheSession().player_name());
          who->Address = engine::net::IPXAddressClass();
          who->House = TheSession().house();
          who->Color = static_cast<unsigned char>(TheSession().color_index());

          Send_Join_Queries(game_index, 0, 1);
        } else {
          /*..................................................................
          If we've been rejected, clear any messages we may have been typing.
          ..................................................................*/
          if (joinstate == JOIN_REJECTED) {
            //
            // Remove myself from the player list box
            //
            playerlist.RemoveItem(0);
            playerlist.FlagToRedraw();

            //
            // Remove myself from the Players list
            //
            if (std::ssize(TheNetwork().players())) {
              TheNetwork().players().erase(TheNetwork().players().begin());
            }
          }
        }
      }
    } else if (event == EV_NEW_GAME && gamelist.Count() == 1) {
      /*.....................................................................
      If a new game is detected, and it's the first game on our list,
      automatically send out a player query for that game.
      .....................................................................*/
      gamelist.SelectItem(0);
      game_index = gamelist.selected_index();
      Send_Join_Queries(game_index, 0, 1);
    } else if (event == EV_GAME_OPTIONS || event == EV_MESSAGE) {
      /*.....................................................................
      If the game options have changed, print them; likewise draw an
      incoming message.
      .....................................................................*/
      display = REDRAW_MESSAGE;
    } else if (event == EV_GAME_SIGNOFF) {
      /*.....................................................................
      A game before the one I've selected is gone, so we have a new index
      now. 'game_index' must be kept set to the currently-selected list
      item, so we send out queries for the currently-selected game.  It's
      therefore imperative that we detect any changes to the game list. If
      we're joined in a game, we must decrement our game_index to keep it
      aligned with the game we're joined to.
      .....................................................................*/
      if (joinstate == JOIN_CONFIRMED) {
        game_index--;
        join_index--;
        gamelist.SelectItem(join_index);
      } else {
        gamelist.FlagToRedraw();
        Clear_Player_List(&playerlist);
        game_index = gamelist.selected_index();
        Send_Join_Queries(game_index, 0, 1);
      }
    }

    /*---------------------------------------------------------------------
    Service the Ipx connections
    ---------------------------------------------------------------------*/
    TheNetwork().ipx().Service();

    /*---------------------------------------------------------------------
    Clean out the Game List; if an old entry is found:
    - Remove it
    - Clear the player list
    - Send queries for the new selected game, if there is one
    ---------------------------------------------------------------------*/
    for (i = 0; i < std::ssize(TheNetwork().games()); i++) {
      if (engine::platform::SystemTicks() -
              TheNetwork().games().at(base::ToSize(i))->LastTime >
          400) {
        TheNetwork().games().erase(TheNetwork().games().begin() + i);
        gamelist.RemoveItem(i);
        if (i <= game_index) {
          gamelist.FlagToRedraw();
          Clear_Player_List(&playerlist);
          game_index = gamelist.selected_index();
          Send_Join_Queries(game_index, 0, 1);
        }
      }
    }

    /*
    ** If we were flagged to start the game and we recognise both players then
    *quit the loop
    */

    // char ddkks[128];
    // sprintf (ddkks, "C&C95 - Players.Count() = %d\n", Players.Count());
    // CCDebugString (ddkks);
    if (ready_to_go) {  // && Players.Count() == InternetMaxPlayers){
      rc = 0;
      process = false;
    }

    /*---------------------------------------------------------------------
    Service the sounds & score; GameActive must be false at this point,
    so Call_Back() doesn't intercept global messages from me!
    ---------------------------------------------------------------------*/
    Call_Back();
  }

  /*------------------------------------------------------------------------
  Establish connections with all other players.
  ------------------------------------------------------------------------*/
  if (rc == 0) {
    /*.....................................................................
    If the other guys are playing a scenario I don't have (sniff), I can't
    play.  Try to bail gracefully.
    .....................................................................*/
    if (TheSession().scenario_index() == -1) {
      MessageDialog().Process(TXT_UNABLE_PLAY_WAAUGH);

      //
      // Remove myself from the player list box
      //
      playerlist.RemoveItem(0);
      playerlist.FlagToRedraw();

      //
      // Remove myself from the Players list
      //
      TheNetwork().players().erase(TheNetwork().players().begin());

      base::FillBytes(base::ObjectBytes(TheNetwork().global_packet()), 0,
                      sizeof(GlobalPacketType));

      TheNetwork().global_packet().Command = NET_SIGN_OFF;
      base::SafeCopy(TheNetwork().global_packet().Name,
                     TheSession().player_name());

      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 1,
            &TheNetwork().players().at(base::ToSize(i))->Address);
        TheNetwork().ipx().Service();
      }

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, nullptr);
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheNetwork().global_packet()),
          sizeof(GlobalPacketType), 0, nullptr);

      if (TheNetwork().is_bridge()) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheNetwork().global_packet()),
            sizeof(GlobalPacketType), 0, &TheNetwork().bridge_net());
      }

      while (TheNetwork().ipx().Global_Num_Send() > 0 &&
             TheNetwork().ipx().Service() != 0) {
      }

      rc = -1;

    } else {
      /*..................................................................
      Set the number of players in this game, and my ID
      ..................................................................*/
      TheSession().player_count() =
          static_cast<int>(std::ssize(TheNetwork().players()));
      TheSession().local_id() = static_cast<unsigned char>(
          Build_MPlayerID(TheSession().color_index(), TheSession().house()));

      /*..................................................................
      Get the scenario number
      ..................................................................*/
      TheWorld().scenario() =
          TheSession()
              .scenario_index();  // PlayerFilenum[ScenarioIdx]; We are passed
                                  // actual number now from wchat not index from

      /*..................................................................
      Form connections with all other players.  Form the IPX Connection ID
      from the player's Color and House.  This will let us extract any
      player's color & house at any time.  Fill in 'tmp_id' while we're
      doing this.
      ..................................................................*/
      for (i = 0; i < std::ssize(TheNetwork().players()); i++) {
        /*...............................................................
        Only create the connection if it's not myself!
        ...............................................................*/
        if (std::string_view(TheSession().player_name()) !=
            TheNetwork().players().at(base::ToSize(i))->Name) {
          id = static_cast<unsigned char>(Build_MPlayerID(
              TheNetwork().players().at(base::ToSize(i))->Color,
              TheNetwork().players().at(base::ToSize(i))->House));

          base::At(tmp_id, i) = id;

          TheNetwork().ipx().Create_Connection(
              id, TheNetwork().players().at(base::ToSize(i))->Name,
              &TheNetwork().players().at(base::ToSize(i))->Address);
        } else {
          base::At(tmp_id, i) = TheSession().local_id();
        }
      }

      /*..................................................................
      Store every player's ID in the MPlayerID[] array.  This array will
      determine the order of event execution, so the ID's must be stored
      in the same order on all systems.
      ..................................................................*/
      for (i = 0; i < TheSession().player_count(); i++) {
        min_index = 0;
        min_id = 0xff;
        for (j = 0; j < TheSession().player_count(); j++) {
          if (base::At(tmp_id, j) < min_id) {
            min_id = base::At(tmp_id, j);
            min_index = j;
          }
        }
        base::At(TheSession().player_ids(), i) = base::At(tmp_id, min_index);
        base::At(tmp_id, min_index) = 0xff;
      }
      /*..................................................................
      Fill in the array of player names, including my own.
      ..................................................................*/
      for (i = 0; i < TheSession().player_count(); i++) {
        if (base::At(TheSession().player_ids(), i) == TheSession().local_id()) {
          base::SafeCopy(base::At(TheSession().player_names(), i),
                         TheSession().player_name());
        } else {
          base::SafeCopy(base::At(TheSession().player_names(), i),
                         TheNetwork().ipx().Connection_Name(
                             base::At(TheSession().player_ids(), i)));
        }
      }
    }
    /*---------------------------------------------------------------------
    Wait a while, polling the IPX service routines, to give our ACK
    a chance to get to the other system.  If he doesn't get our ACK, he'll
    be waiting the whole time we load MIX files.
    ---------------------------------------------------------------------*/
    i = std::max<int>(
        static_cast<int>(TheNetwork().ipx().Global_Response_Time()) * 2, 120);
    starttime = engine::platform::SystemTicks();
    while (engine::platform::SystemTicks() - starttime <
           static_cast<int64_t>(i)) {
      TheNetwork().ipx().Service();
    }
  }

  /*------------------------------------------------------------------------
  Init network timing values, using previous response times as a measure
  of what our retry delta & timeout should be.
  ------------------------------------------------------------------------*/
  TheNetwork().ipx().Set_Timing(TheNetwork().ipx().Global_Response_Time() + 2,
                                -1,
                                TheNetwork().ipx().Global_Response_Time() * 4);

  /*------------------------------------------------------------------------
  Clear all lists
  ------------------------------------------------------------------------*/
  Clear_Game_List(&gamelist);
  Clear_Player_List(&playerlist);

  /*------------------------------------------------------------------------
  Restore screen
  ------------------------------------------------------------------------*/
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  if (rc != -1) {
    Wait_For_Focus();
  }

  return rc;
}

#endif

}  // namespace td
