/*
**	Command & Conquer Red Alert(tm)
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

/* $Header: /counterstrike/NULLDLG.CPP 14    3/17/97 1:05a Steve_tall $ */
/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D    S T U D I O S        **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : NULLDLG.CPP                              *
 *                                                                         *
 *                   Programmer : Bill R. Randolph                         *
 *                                                                         *
 *                   Start Date : 04/29/95                                 *
 *                                                                         *
 *                  Last Update : Jan. 21, 1997 [V.Grippi]                     *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 *   Build_InitString_Listbox -- [re]builds the initstring entry listbox   *
 *   Build_Phone_Listbox -- [re]builds the phone entry listbox             *
 *   Com_Scenario_Dialog -- Serial game scenario selection dialog
 ** Com_Settings_Dialog -- Lets user select serial port settings          *
 *   Destroy_Null_Connection -- destroys the given connection
 ** Edit_Phone_Dialog -- lets user edit a phone book entry                *
 *   Init_Null_Modem -- Initializes Null Modem communications              *
 ** Phone_Dialog -- Lets user edit phone directory & dial                 *
 *   Reconnect_Null_Modem -- allows user to reconnect
 ** Select_Serial_Dialog -- Serial Communications menu dialog             *
 *   Shutdown_Modem -- Shuts down modem/null-modem communications          *
 *   Test_Null_Modem -- Null-Modem test routine                            *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "ra/net/nulldlg.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/base/no_destructor.h"
#include "absl/log/log.h"
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/fixed.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/format.h"
#include "base/strings/number_parse.h"
#include "base/strings/safe_string.h"
#include "base/unaligned.h"
#include "engine/audio/audio_mixer.h"
#include "engine/file/game_file.h"
#include "engine/file/ini_file.h"
#include "engine/file/mix_archive.h"
#include "engine/file/search_paths.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/net/serial/modemreg.h"
#include "engine/net/serial/wincomm.h"
#include "engine/platform/platform.h"
#include "engine/platform/random_seed.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/game_clock.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/assets/audio.h"
#include "ra/assets/installation.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/assets/theme.h"
#include "ra/core/config.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/special_flags.h"
#include "ra/data/mission_id.h"
#include "ra/data/rules.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/event.h"
#include "ra/net/netdlg.h"
#include "ra/net/network.h"
#include "ra/net/nullmgr.h"
#include "ra/net/sendfile.h"
#include "ra/net/session.h"
#include "ra/objects/house.h"
#include "ra/objects/type.h"
#include "ra/saveload/saveload.h"
#include "ra/screens/expand.h"
#include "ra/screens/goptions.h"
#include "ra/startup/conquer.h"
#include "ra/startup/game_state.h"
#include "ra/startup/init.h"
#include "ra/startup/startup.h"
#include "ra/startup/version.h"
#include "ra/ui/cheklist.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/colrlist.h"
#include "ra/ui/dialog.h"
#include "ra/ui/drop.h"
#include "ra/ui/edit.h"
#include "ra/ui/gauge.h"
#include "ra/ui/list.h"
#include "ra/ui/msgbox.h"
#include "ra/ui/msglist.h"
#include "ra/ui/slider.h"
#include "ra/ui/statbtn.h"
#include "ra/ui/textbtn.h"
#include "ra/wol/wol_main.h"

namespace ra {

using enum engine::window::KeyNumber;

// #include "WolDebug.h"

//
// how much time (ticks) to go by before thinking other system
// is not responding.
//
#define PACKET_SENDING_TIMEOUT 1800
#define PACKET_CANCEL_TIMEOUT 900

// extern char const *ForMisStr[];

//
// how much time (ticks) to go by before sending another packet
// of game options or serial connect.
//
#define PACKET_RETRANS_TIME 30
#define PACKET_REDRAW_TIME 60

static int Reconnect_Null_Modem();
static int Com_Settings_Dialog(SerialSettingsType* settings);
static int Phone_Dialog();
static void Build_Init_String_Listbox(ListClass* list, EditClass* edit,
                                      std::span<char> buf, int* index);
static void Build_Phone_Listbox(ListClass* list, EditClass* edit,
                                std::span<char> buf);
static int Edit_Phone_Dialog(PhoneEntryClass* phone);
static bool Dial_Modem(SerialSettingsType* settings, bool reconnect);
static bool Answer_Modem(SerialSettingsType* settings, bool reconnect);
static void Modem_Echo(char c);

static SerialPacketType SendPacket;
static SerialPacketType ReceivePacket;
static char TheirName[MPLAYER_NAME_MAX];
static PlayerColorType TheirColor;
static HousesType TheirHouse;
// An empty string does not allocate, so this cannot throw.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
static absl::NoDestructor<std::string> DialString;
static SerialSettingsType* DialSettings;

#define PCOLOR_BROWN PCOLOR_GREY

/***************************************************************************
 * Init_Null_Modem -- Initializes Null Modem communications                *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		true = OK, false = error
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *   8/2/96      ST : Win32 support added                                  *
 *=========================================================================*/
bool Init_Null_Modem(SerialSettingsType* settings) {
  return TheNetwork().null_modem().Init(
             settings->Port, settings->IRQ, settings->ModemName, settings->Baud,
             0, 8, 1, settings->HardwareFlowControl ? 1 : 0) != 0;
}

/***************************************************************************
 * Shutdown_Modem -- Shuts down modem/null-modem communications            *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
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
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
void Shutdown_Modem() {
  if ((!TheSession().Play) && (TheSession().Type == GAME_MODEM)) {
    TheNetwork().null_modem().Hangup_Modem();
  }

  NullModemClass::Change_IRQ_Priority(0);  // reset priority of interrupts

  //
  // close port
  //
  TheNetwork().null_modem().Shutdown();
}

/***************************************************************************
 * Modem_Signoff -- sends EXIT event
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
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
 *   08/03/1995 DRD : Created.                                             *
 *=========================================================================*/
void Modem_Signoff() {
  EventClass event;

  if (!TheSession().Play) {
    /*
    ** Send a sign-off packet
    */
    event.Type = EventClass::EXIT;
    TheNetwork().null_modem().Send_Message(base::ObjectBytes(event),
                                           sizeof(EventClass), 0);
    TheNetwork().null_modem().Send_Message(base::ObjectBytes(event),
                                           sizeof(EventClass), 0);

    const int64_t starttime = engine::platform::SystemTicks();
    while (engine::platform::SystemTicks() - starttime < 30) {
      TheNetwork().null_modem().Service();
    }
  }
}

/***************************************************************************
 * Test_Null_Modem -- Null-Modem test routine                              *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      0 = failure to connect; 1 = I'm the game owner, 2 = I'm not        *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *   8/2/96      ST : Win32 support added                                  *
 *=========================================================================*/
int Test_Null_Modem() {
  /*
  ** Get the resolution factor
  */
  //	int factor			= (visible_view.width() == 320) ? 1
  //: 2;

  /*
  ** Button Enumerations
  */
  constexpr int kButtonCancel = 100;

  /*
  ** Dialog variables
  */
  bool process = true;  // process while true

  int retval = 0;
  int packetlen = 0;

  int width = 0;
  int height = 0;  // dialog dimensions
  char buffer[80 * 3];
  RemapControlType* scheme = Get_Color_Scheme();
  PixelView& view = TheScreen().visible_view();

  /*
  ** Buttons
  */

  /*
  **	Determine the dimensions of the text to be used for the dialog box.
  **	These dimensions will control how the dialog box looks.
  */
  base::SafeCopy(buffer, TextString(TXT_WAITING_CONNECT));
  const FontStyle font = TextFontStyle(FontType::k6PointGradient, TPF_NOSHADOW);
  Format_Window_String(font, buffer, TheScreen().visible_view().height(), width,
                       height);

  width = std::max(width, 100);
  width += 80;
  height += 120;

  const int x = (TheScreen().visible_view().width() - width) / 2;
  const int y = (TheScreen().visible_view().height() - height) / 2;

  TextButtonClass cancelbtn(
      kButtonCancel, TXT_CANCEL, kButtonFont, kButtonFlags,
      base::Point{
          x + ((width - (StringPixelWidth(font, TextString(TXT_CANCEL)) + 16)) /
               2),
          y + height - (FontLineHeight(font) + 4) - 20});

  process = true;

  /*
  ** Create the list
  */
  game::GadgetList commands;
  commands.Add(cancelbtn);  // button list

  commands.FlagToRedraw();

  /*
  ** Draw the dialog
  */
  game::TheMouse().Hide();
  Load_Title_Page(true);

  Dialog_Box(x, y, width, height);
  Draw_Caption(view, TXT_NONE, x, y, width);

  TextPrinter(view, {scheme, game::kTransparentBlack, kTextFont, kTextFlags})
      .Print(buffer, {x + 40, y + 50});

  commands.DrawAll(view);
  game::TheMouse().ForceShow();

  /*
  ** Check for a packet.  If we detect one, the other system has already been
  ** started.  Wait 1/2 sec for him to receive my ACK, then exit with success.
  ** Note: The initial time must be a little longer than the resend delay.
  ** 	Just in case we just missed the packet.
  */
  int64_t starttime = engine::platform::SystemTicks();
  while (engine::platform::SystemTicks() - starttime < 80) {
    TheNetwork().null_modem().Service();
    if ((TheNetwork().null_modem().Get_Message(base::ObjectBytes(ReceivePacket),
                                               &packetlen) > 0) &&
        (ReceivePacket.Command == SERIAL_CONNECT)) {
      starttime = engine::platform::SystemTicks();
      while (engine::platform::SystemTicks() - starttime < 30) {
        TheNetwork().null_modem().Service();
      }
      process = false;
      retval = 2;
      break;
    }
  }

  /*
  ** Send a packet across.  As long as Num_Send() is non-zero, the other system
  ** hasn't received it yet.
  */
  if (process) {
    base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SerialPacketType));
    SendPacket.Command = SERIAL_CONNECT;
    //
    // put time from start of game for determining the host in case of tie.
    //
    SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
        [&](SerialPacketType::ScenarioInfoData& d) {
          d.Seed = static_cast<int>(engine::platform::SystemTicks());
        });
    SendPacket.ID = static_cast<unsigned char>(std::bit_cast<uintptr_t>(
        &buffer[0]));  // address of buffer for more uniqueness.

    TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                           sizeof(SendPacket), 1);

    starttime = engine::platform::SystemTicks();
    while (engine::platform::SystemTicks() - starttime < 80) {
      TheNetwork().null_modem().Service();
      if ((TheNetwork().null_modem().Get_Message(
               base::ObjectBytes(ReceivePacket), &packetlen) > 0) &&
          (ReceivePacket.Command == SERIAL_CONNECT)) {
        starttime = engine::platform::SystemTicks();
        while (engine::platform::SystemTicks() - starttime < 30) {
          TheNetwork().null_modem().Service();
        }

        //
        // whoever has the highest time is the host
        //
        if (ReceivePacket.data<SerialPacketType::ScenarioInfoData>().Seed >
            SendPacket.data<SerialPacketType::ScenarioInfoData>().Seed) {
          process = false;
          retval = 2;
        } else if (ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                       .Seed ==
                   SendPacket.data<SerialPacketType::ScenarioInfoData>().Seed) {
          if (ReceivePacket.ID > SendPacket.ID) {
            process = false;
            retval = 2;
            //
            // if they are equal then it's a loopback cable or a modem
            //
          } else if (ReceivePacket.ID == SendPacket.ID) {
            process = false;
            retval = 3;
          }
        }

        break;
      }
    }
  }

  starttime = engine::platform::SystemTicks();

  /*
  ** Main Processing Loop
  */
  while (process) {
    /*
    ** Invoke game callback
    */
    ServiceRealTime();

    /*
    ** Get user input
    */
    const engine::window::KeyNumber input = commands.Input(view).key;

    /*
    ** Process input
    */
    switch (static_cast<int>(input)) {
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        retval = 0;
        process = false;
        break;

      default:
        break;
    }
    /*
    ** Service the connection.
    */
    TheNetwork().null_modem().Service();
    if (TheNetwork().null_modem().Num_Send() == 0) {
      if (TheNetwork().null_modem().Get_Message(
              base::ObjectBytes(ReceivePacket), &packetlen) > 0) {
        if (ReceivePacket.Command == SERIAL_CONNECT) {
          starttime = engine::platform::SystemTicks();
          while (engine::platform::SystemTicks() - starttime < 30) {
            TheNetwork().null_modem().Service();
          }

          //
          // whoever has the highest time is the host
          //
          if (ReceivePacket.data<SerialPacketType::ScenarioInfoData>().Seed >
              SendPacket.data<SerialPacketType::ScenarioInfoData>().Seed) {
            process = false;
            retval = 2;

          } else if (ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                         .Seed ==
                     SendPacket.data<SerialPacketType::ScenarioInfoData>()
                         .Seed) {
            if (ReceivePacket.ID > SendPacket.ID) {
              process = false;
              retval = 2;

              //
              // if they are equal then it's a loopback cable or a modem
              //
            } else if (ReceivePacket.ID == SendPacket.ID) {
              process = false;
              retval = 3;
            }
          }

        } else {
          retval = 0;
          process = false;
        }
      } else {
        retval = 1;
        process = false;
      }
    }

    if (engine::platform::SystemTicks() - starttime >
        3600) {  // only wait 1 minute
      retval = 0;
      process = false;
    }
  } /* end of while */

  return retval;
}

/***************************************************************************
 * Reconnect_Modem -- allows user to reconnect
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		0 = failure to connect; 1 = connect OK
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
int Reconnect_Modem() {
  int status = 0;
  uint32_t modemstatus = 0;

  switch (TheSession().ModemType) {
    case MODEM_NULL_HOST:
    case MODEM_NULL_JOIN:
      status = Reconnect_Null_Modem();
      break;

    case MODEM_DIALER:
      modemstatus = NullModemClass::Get_Modem_Status();
      if (modemstatus & kCdSet) {
        status = Reconnect_Null_Modem();
      } else {
        status = Dial_Modem(DialSettings, true) ? 1 : 0;
      }
      break;

    case MODEM_ANSWERER:
      modemstatus = NullModemClass::Get_Modem_Status();
      if (modemstatus & kCdSet) {
        status = Reconnect_Null_Modem();
      } else {
        status = Answer_Modem(DialSettings, true) ? 1 : 0;
      }
      break;
    default:
      break;
  }

  return status;
}

/***************************************************************************
 * Reconnect_Null_Modem -- allows user to reconnect
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		0 = failure to connect; 1 = connect OK
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
static int Reconnect_Null_Modem() {
  /*
  ** Button Enumerations
  */
  constexpr int kButtonCancel = 100;

  /*
  ** Dialog variables
  */
  bool process = true;  // process while true

  int retval = 0;
  int64_t lastmsgtime = 0;
  int packetlen = 0;
  RemapControlType* scheme = Get_Color_Scheme();

  int width = 0;
  int height = 0;  // dialog dimensions
  char buffer[80 * 3];
  PixelView& view = TheScreen().visible_view();

  /*
  ** Buttons
  */

  /*
  **	Determine the dimensions of the text to be used for the dialog box.
  **	These dimensions will control how the dialog box looks.
  */
  base::SafeCopy(buffer, TextString(TXT_NULL_CONNERR_CHECK_CABLES));
  const FontStyle font = TextFontStyle(FontType::k6PointGradient, TPF_NOSHADOW);
  Format_Window_String(font, buffer, TheScreen().visible_view().height(), width,
                       height);

  width = std::max(width, 100);
  width += 80;
  height += 120;

  const int x = (TheScreen().visible_view().width() - width) / 2;
  const int y = (TheScreen().visible_view().height() - height) / 2;

  TextButtonClass cancelbtn(
      kButtonCancel, TXT_CANCEL, kButtonFont, kButtonFlags,
      base::Point{
          x + ((width - (StringPixelWidth(font, TextString(TXT_CANCEL)) + 16)) /
               2),
          y + height - (FontLineHeight(font) + 4) - 20});

  process = true;

  /*
  ** Create the list
  */
  game::GadgetList commands;
  commands.Add(cancelbtn);  // button list

  commands.FlagToRedraw();

  /*
  ** Draw the dialog
  */
  game::TheMouse().Hide();

  Dialog_Box(x, y, width, height);
  Draw_Caption(view, TXT_NONE, x, y, width);

  TextPrinter(view, {scheme, game::kTransparentBlack, kTextFont, kTextFlags})
      .Print(buffer, {x + 40, y + 50});

  commands.DrawAll(view);
  game::TheMouse().Show();

  /*
  ** Main Processing Loop
  */
  int64_t starttime = lastmsgtime = engine::platform::SystemTicks();
  while (process) {
    /*
    ** Invoke game callback
    */
    ServiceRealTime();

    /*
    ** Get user input
    */
    const engine::window::KeyNumber input = commands.Input(view).key;

    /*
    ** Process input
    */
    switch (static_cast<int>(input)) {
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        retval = 0;
        process = false;
        break;

      default:
        break;
    }
    /*
    ** Service the connection.
    */
    TheNetwork().null_modem().Service();

    /*
    ** Resend our message if it's time
    */
    if (engine::platform::SystemTicks() - starttime > PACKET_RETRANS_TIME) {
      starttime = engine::platform::SystemTicks();
      base::FillBytes(base::ObjectBytes(SendPacket), 0,
                      sizeof(SerialPacketType));
      SendPacket.Command = SERIAL_CONNECT;
      SendPacket.ID = static_cast<unsigned char>(TheSession().ColorIdx);
      TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                             sizeof(SendPacket), 0);
    }

    /*
    ** Check for an incoming message
    */
    if (TheNetwork().null_modem().Get_Message(base::ObjectBytes(ReceivePacket),
                                              &packetlen) > 0) {
      lastmsgtime = engine::platform::SystemTicks();

      if (ReceivePacket.Command == SERIAL_CONNECT) {
        // are we getting our own packets back??

        if (ReceivePacket.ID ==
            static_cast<unsigned char>(TheSession().ColorIdx)) {
          WWMessageBox().Process(TXT_SYSTEM_NOT_RESPONDING);
          retval = 0;
          break;
        }

        /*
        ** OK, we got our message; now we have to make certain the other
        ** guy gets his, so send him one with an ACK required.
        */
        base::FillBytes(base::ObjectBytes(SendPacket), 0,
                        sizeof(SerialPacketType));
        SendPacket.Command = SERIAL_CONNECT;
        SendPacket.ID = static_cast<unsigned char>(TheSession().ColorIdx);
        TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                               sizeof(SendPacket), 1);
        starttime = engine::platform::SystemTicks();
        while (engine::platform::SystemTicks() - starttime < 60) {
          TheNetwork().null_modem().Service();
        }
        retval = 1;
        process = false;
      }
    }

    //
    // timeout if we do not get any packets
    //
    if (engine::platform::SystemTicks() - lastmsgtime > PACKET_CANCEL_TIMEOUT) {
      retval = 0;
      process = false;
    }

  } /* end of while */

  return retval;
}

/***********************************************************************************************
 * Destroy_Null_Connection -- destroys the given connection
 **
 *                                                                         						  *
 * Call this routine when a connection goes bad, or another player signs off.
 **
 *                                                                         						  *
 * INPUT: * id			connection ID to destroy; this should be the
 *HousesType of the player being	  * "destroyed".
 ** error		0 = user signed off; 1 = connection error
 **
 *                                                                         						  *
 * OUTPUT: * none.
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 07/31/1995 DRD : Created. *
 *=============================================================================================*/
void Destroy_Null_Connection(int id, int error) {
  if (TheSession().NumPlayers == 1) {
    return;
  }

  /*
  **	Do nothing if the house isn't human.
  */
  HouseClass* housep = HouseClass::As_Pointer(static_cast<HousesType>(id));
  if (!housep || !housep->IsHuman) {
    return;
  }

  /*
  **	Create a message to display to the user
  */
  std::string message;
  switch (error) {
    case 1:
      message =
          base::FormatRuntime(TextString(TXT_CONNECTION_LOST), housep->IniName);
      break;

    case 0:
      message = base::FormatRuntime(TextString(TXT_LEFT_GAME), housep->IniName);
      break;

    case -1:
      TheNetwork().null_modem().Delete_Connection();
      break;
    default:
      break;
  }

  if (!message.empty()) {
    TheSession().Messages.Add_Message(
        nullptr, 0, message.c_str(),
        housep->RemapColor == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                 : housep->RemapColor,
        kTextFont, kTextFlags, TheRules().MessageDelay * kTicksPerMinute);
    TheMap().Flag_To_Redraw(false);
  }

  /*
  ** Remove this player from the Players vector
  */
  for (int i = 0; i < TheSession().Players.Count(); i++) {
    if (absl::EqualsIgnoreCase(TheSession().Players.at(i)->Name,
                               housep->IniName)) {
      TheSession().Players.Delete(i);
      break;
    }
  }

  /*
  **	Turn the player's house over to the computer's AI
  */
  housep->IsHuman = false;
  //	housep->Smartness = IQ_MENSA;
  housep->IQ = TheRules().MaxIQ;
  base::SafeCopy(housep->IniName, TextString(TXT_COMPUTER));

  TheSession().NumPlayers--;

  /*
  **	If we're the last player left, tell the user.
  */
  if (TheSession().NumPlayers == 1) {
    TheSession().Messages.Add_Message(
        nullptr, 0, TextString(TXT_JUST_YOU_AND_ME),
        housep->RemapColor == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                 : housep->RemapColor,
        kTextFont, kTextFlags, TheRules().MessageDelay * kTicksPerMinute);
    TheMap().Flag_To_Redraw(false);
  }
}

/***************************************************************************
 * Select_Serial_Dialog -- Serial Communications menu dialog               *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		GAME_MODEM				user wants to play a
 *modem game						* GAME_NULL_MODEM
 *user wants to play a null-modem game				* GAME_NORMAL
 *user hit Cancel
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
GameType Select_Serial_Dialog() {

  /*
  ** Dialog & button dimensions
  */
  const int d_dialog_w = 320;                     // dialog width
  const int d_dialog_h = 188;                     // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;  // dialog x-coord
  const int d_dialog_y = 160;
  //	int d_dialog_y = ((136 * 2 - d_dialog_h) / 2);	// dialog
  // y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_txt6_h = 14;  // ht of 6-pt text
  const int d_margin = 14;  // margin width/height

  const int d_dial_w = 180;
  const int d_dial_h = 18;
  const int d_dial_x = d_dialog_cx - (d_dial_w / 2);
  const int d_dial_y = d_dialog_y + d_margin + d_txt6_h + d_margin;

  const int d_answer_w = 180;
  const int d_answer_h = 18;
  const int d_answer_x = d_dialog_cx - (d_answer_w / 2);
  const int d_answer_y = d_dial_y + d_dial_h + 2;

  const int d_nullmodem_w = 180;
  const int d_nullmodem_h = 18;
  const int d_nullmodem_x = d_dialog_cx - (d_nullmodem_w / 2);
  const int d_nullmodem_y = d_answer_y + d_answer_h + 2;

  const int d_settings_w = 180;
  const int d_settings_h = 18;
  const int d_settings_x = d_dialog_cx - (d_settings_w / 2);
  const int d_settings_y = d_nullmodem_y + d_nullmodem_h + 2;

  const int d_cancel_w = 100;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_settings_y + d_settings_h + d_margin;

  /*
  ** Button Enumerations
  */
  constexpr int kButtonDial = 100;
  constexpr int kButtonAnswer = 101;
  constexpr int kButtonNullmodem = 102;
  constexpr int kButtonSettings = 103;
  constexpr int kButtonCancel = 104;
  constexpr int kNumOfButtons = 5;

  /*
  ** Redraw values: in order from "top" to "bottom" layer of the dialog
  */
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_BUTTONS = 1,
    REDRAW_BACKGROUND = 2,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*
  ** Dialog variables
  */
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  GameType retval = GAME_NORMAL;  // return value

  int selection = 0;
  TextButtonClass* buttons[kNumOfButtons];

  SerialSettingsType* settings = nullptr;
  bool selectsettings = false;

  /*
  ** Buttons
  */

  TextButtonClass dialbtn(kButtonDial, TXT_DIAL_MODEM, kButtonFont,
                          kButtonFlags, base::Point{d_dial_x, d_dial_y},
                          d_dial_w, d_dial_h);
  TextButtonClass answerbtn(kButtonAnswer, TXT_ANSWER_MODEM, kButtonFont,
                            kButtonFlags, base::Point{d_answer_x, d_answer_y},
                            d_answer_w, d_answer_h);
  TextButtonClass nullmodembtn(
      kButtonNullmodem, TXT_NULL_MODEM, kButtonFont, kButtonFlags,
      base::Point{d_nullmodem_x, d_nullmodem_y}, d_nullmodem_w, d_nullmodem_h);
  TextButtonClass settingsbtn(
      kButtonSettings, TXT_SETTINGS, kButtonFont, kButtonFlags,
      base::Point{d_settings_x, d_settings_y}, d_settings_w, d_settings_h);
  TextButtonClass cancelbtn(kButtonCancel, TXT_CANCEL, kButtonFont,
                            kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                            d_cancel_w, d_cancel_h);

  PixelView& view = TheScreen().visible_view();

  if (TheSession().SerialDefaults.Port == 0 ||
      TheSession().SerialDefaults.IRQ == -1 ||
      TheSession().SerialDefaults.Baud == -1 ||
      NullModemClass::Detect_Port(&TheSession().SerialDefaults) != PORT_VALID) {
    selectsettings = true;
  }

  /*
  ** Create the list
  */
  game::GadgetList commands;
  commands.Add(dialbtn);  // button list
  commands.Add(answerbtn);
  commands.Add(nullmodembtn);
  commands.Add(settingsbtn);
  commands.Add(cancelbtn);

  /*
  ** Fill array of button ptrs
  */
  int curbutton = 0;
  buttons[0] = &dialbtn;
  buttons[1] = &answerbtn;
  buttons[2] = &nullmodembtn;
  buttons[3] = &settingsbtn;
  buttons[4] = &cancelbtn;
  base::At(buttons, curbutton)->Turn_On();

  game::TheKeyboard().Clear();

  /*
  ** Main Processing Loop
  */
  display = REDRAW_ALL;
  process = true;
  bool pressed = false;
  while (process) {
    /*
    ** Invoke game callback
    */
    ServiceRealTime();

    /*
    ** Refresh display if needed
    */

    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();
      if (display >= REDRAW_BACKGROUND) {
        /*
        ** Refresh the backdrop
        */
        Load_Title_Page(true);
        /*
        ** Draw the background
        */
        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);
        /*
        ** Draw the labels
        */
        Draw_Caption(view, TXT_SELECT_SERIAL_GAME, d_dialog_x, d_dialog_y,
                     d_dialog_w);
      }
      commands.DrawAll(view);
      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ** Get user input
    */
    const engine::window::KeyNumber input = commands.Input(view).key;

    /*
    ** Process input
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonDial):
        selection = kButtonDial;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonAnswer):
        selection = kButtonAnswer;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonNullmodem):
        selection = kButtonNullmodem;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonSettings):
        selection = kButtonSettings;
        pressed = true;
        break;

      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        selection = kButtonCancel;
        pressed = true;
        break;

      case KN_UP:
        base::At(buttons, curbutton)->Turn_Off();
        base::At(buttons, curbutton)->FlagToRedraw();
        curbutton--;
        if (curbutton < 0) {
          curbutton = kNumOfButtons - 1;
        }
        base::At(buttons, curbutton)->Turn_On();
        base::At(buttons, curbutton)->FlagToRedraw();
        break;

      case KN_DOWN:
        base::At(buttons, curbutton)->Turn_Off();
        base::At(buttons, curbutton)->FlagToRedraw();
        curbutton++;
        if (curbutton > kNumOfButtons - 1) {
          curbutton = 0;
        }
        base::At(buttons, curbutton)->Turn_On();
        base::At(buttons, curbutton)->FlagToRedraw();
        break;

      case KN_RETURN:
        selection = curbutton + kButtonDial;
        pressed = true;
        break;

      default:
        break;
    }

    if (pressed) {
      //
      // to make sure the selection is correct in case they used the mouse
      //
      base::At(buttons, curbutton)->Turn_Off();
      base::At(buttons, curbutton)->FlagToRedraw();
      curbutton = selection - kButtonDial;
      base::At(buttons, curbutton)->Turn_On();
      base::At(buttons, curbutton)->IsPressed = true;
      base::At(buttons, curbutton)->DrawIfNeeded(view, true);

      switch (selection) {
        case kButtonDial:

          if (selectsettings) {
            WWMessageBox().Process(TXT_SELECT_SETTINGS);

            /*
            ** Remote-connect
            */
          } else if (Phone_Dialog()) {
            if (TheSession()
                    .PhoneBook.at(TheSession().CurPhoneIdx)
                    ->Settings.Port == 0) {
              settings = &TheSession().SerialDefaults;
            } else {
              settings = &TheSession()
                              .PhoneBook.at(TheSession().CurPhoneIdx)
                              ->Settings;
            }

            SerialPort.reset();

            SerialPort = std::make_unique<WinModemClass>();
            if (Init_Null_Modem(settings)) {
              if (settings->CallWaitStringIndex == kCallWaitCustom) {
                *DialString = settings->CallWaitString;
              } else {
                *DialString = base::At(SessionClass::CallWaitStrings,
                                       settings->CallWaitStringIndex);
              }
              *DialString +=
                  TheSession().PhoneBook.at(TheSession().CurPhoneIdx)->Number;

              if (Dial_Modem(settings, false)) {
                TheSession().ModemType = MODEM_DIALER;
                if (Com_Scenario_Dialog()) {
                  retval = GAME_MODEM;
                  process = false;
                }
              }

              if (process) {  // restore to default
                NullModemClass::Change_IRQ_Priority(0);
              }
            } else {
              WWMessageBox().Process(TXT_SELECT_SETTINGS);
            }
          }

          if (process) {
            base::At(buttons, curbutton)->IsPressed = false;
            base::At(buttons, curbutton)->FlagToRedraw();
          }

          display = REDRAW_ALL;
          break;

        case kButtonAnswer:

          if (selectsettings) {
            WWMessageBox().Process(TXT_SELECT_SETTINGS);
          } else {
            /*
            ** Remote-connect
            */
            settings = &TheSession().SerialDefaults;
            SerialPort.reset();
            SerialPort = std::make_unique<WinModemClass>();
            if (Init_Null_Modem(settings)) {
              if (Answer_Modem(settings, false)) {
                TheSession().ModemType = MODEM_ANSWERER;
                if (Com_Show_Scenario_Dialog()) {
                  retval = GAME_MODEM;
                  process = false;
                }
              }

              if (process) {  // restore to default
                NullModemClass::Change_IRQ_Priority(0);
              }
            } else {
              WWMessageBox().Process(TXT_SELECT_SETTINGS);
            }
          }

          if (process) {
            base::At(buttons, curbutton)->IsPressed = false;
            base::At(buttons, curbutton)->FlagToRedraw();
          }

          display = REDRAW_ALL;
          break;

        case kButtonNullmodem:
          /*
          ** Remote-connect unless the settings still need selecting; save
          ** values if we're recording
          */
          if (!selectsettings &&
              Init_Null_Modem(&TheSession().SerialDefaults)) {
            const int rc = Test_Null_Modem();
            switch (rc) {
              case 1:
                TheSession().ModemType = MODEM_NULL_HOST;
                if (Com_Scenario_Dialog()) {
                  retval = GAME_NULL_MODEM;
                  process = false;
                }
                break;

              case 2:
                TheSession().ModemType = MODEM_NULL_JOIN;
                if (Com_Show_Scenario_Dialog()) {
                  retval = GAME_NULL_MODEM;
                  process = false;
                }
                break;

              case 3:
                WWMessageBox().Process(TXT_MODEM_OR_LOOPBACK);
                break;
              default:
                break;
            }

            if (process) {  // restore to default
              NullModemClass::Change_IRQ_Priority(0);
            }
          } else {
            WWMessageBox().Process(TXT_SELECT_SETTINGS);
          }

          if (process) {
            base::At(buttons, curbutton)->IsPressed = false;
            base::At(buttons, curbutton)->FlagToRedraw();
          }

          display = REDRAW_ALL;
          break;

        case kButtonSettings:
          if (Com_Settings_Dialog(&TheSession().SerialDefaults)) {
            TheSession().Write_MultiPlayer_Settings();

            selectsettings = true;

            if ((TheSession().SerialDefaults.Port != 0 &&
                 TheSession().SerialDefaults.IRQ != -1 &&
                 TheSession().SerialDefaults.Baud != -1) &&
                (NullModemClass::Detect_Port(&TheSession().SerialDefaults) ==
                 PORT_VALID)) {
              selectsettings = false;
            }
          }

          base::At(buttons, curbutton)->IsPressed = false;
          base::At(buttons, curbutton)->FlagToRedraw();
          display = REDRAW_ALL;
          break;

        case kButtonCancel:
          retval = GAME_NORMAL;
          process = false;
          break;
        default:
          break;
      }

      pressed = false;
    }
  } /* end of while */

  return retval;
}

/***********************************************************************************************
 * Advanced_Modem_Settings -- Allows to user to set additional modem settings *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    current settings *
 *                                                                                             *
 * OUTPUT:   modified settings *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 12/16/96 2:29PM ST : Created *
 *=============================================================================================*/
static void Advanced_Modem_Settings(SerialSettingsType* settings) {
  PixelView& view = TheScreen().visible_view();

  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  const int d_dialog_w = config::kIsEnglish ? 340 : 440;  // dialog width

  const int d_dialog_h = 200;                     // dialog height
  const int d_dialog_x = 320 - (d_dialog_w / 2);  // dialog x-coord
  const int d_dialog_y = 200 - (d_dialog_h / 4);  // dialog y-coord

  const int d_compression_w = 50;
  const int d_compression_h = 18;
  const int d_compression_x = d_dialog_x + (d_dialog_w / 2) + 40;
  const int d_compression_y = d_dialog_y + 40;

  const int d_errorcorrection_w = 50;
  const int d_errorcorrection_h = 18;
  const int d_errorcorrection_x = d_dialog_x + (d_dialog_w / 2) + 40;
  const int d_errorcorrection_y = d_dialog_y + 65;

  const int d_hardwareflowcontrol_w = 50;
  const int d_hardwareflowcontrol_h = 18;
  const int d_hardwareflowcontrol_x = d_dialog_x + (d_dialog_w / 2) + 40;
  const int d_hardwareflowcontrol_y = d_dialog_y + 90;

  const int d_default_w = 100;
  const int d_default_h = 18;
  const int d_default_x = d_dialog_x + (d_dialog_w / 2) - (d_default_w / 2);
  const int d_default_y = d_dialog_y + d_dialog_h - 70;

  const int d_ok_w = 100;
  const int d_ok_h = 18;
  const int d_ok_x = d_dialog_x + (d_dialog_w / 2) - (d_ok_w / 2);
  const int d_ok_y = d_dialog_y + d_dialog_h - 40;

  constexpr int kButtonCompression = 100;
  constexpr int kButtonErrorCorrection = 101;
  constexpr int kButtonHardwareFlowControl = 102;
  constexpr int kButtonDefault = 103;
  constexpr int kButtonOk = 104;

  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_BUTTONS = 1,
    REDRAW_BACKGROUND = 2,
    REDRAW_ALL = REDRAW_BACKGROUND,
  };
  using enum RedrawType;

  /*
  ** Yes/No strings
  */
  char compress_text[16];
  char correction_text[16];
  char flowcontrol_text[16];

  RemapControlType* scheme = Get_Color_Scheme();

  /*
  ** Initialise the button text
  */
  base::SafeCopy(compress_text, settings->Compression ? TextString(TXT_ON)
                                                      : TextString(TXT_OFF));
  base::SafeCopy(correction_text, settings->ErrorCorrection
                                      ? TextString(TXT_ON)
                                      : TextString(TXT_OFF));
  base::SafeCopy(flowcontrol_text, settings->HardwareFlowControl
                                       ? TextString(TXT_ON)
                                       : TextString(TXT_OFF));

  /*
  ** Create the buttons
  */
  TextButtonClass compressionbutton(
      kButtonCompression, compress_text, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_compression_x, d_compression_y}, d_compression_w,
      d_compression_h);

  TextButtonClass errorcorrectionbutton(
      kButtonErrorCorrection, correction_text, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_errorcorrection_x, d_errorcorrection_y},
      d_errorcorrection_w, d_errorcorrection_h);

  TextButtonClass hardwareflowcontrolbutton(
      kButtonHardwareFlowControl, flowcontrol_text, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_hardwareflowcontrol_x, d_hardwareflowcontrol_y},
      d_hardwareflowcontrol_w, d_hardwareflowcontrol_h);

  TextButtonClass defaultbutton(
      kButtonDefault, TXT_DEFAULT, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{d_default_x, d_default_y}, d_default_w, d_default_h);

  TextButtonClass okbutton(kButtonOk, TXT_OK, FontType::k6PointGradient,
                           TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                           base::Point{d_ok_x, d_ok_y}, d_ok_w, d_ok_h);

  /*
  ** Misc. variables.
  */
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true

  game::GadgetList commands;
  commands.Add(okbutton);  // button list
  commands.Add(defaultbutton);
  commands.Add(compressionbutton);
  commands.Add(errorcorrectionbutton);
  commands.Add(hardwareflowcontrolbutton);

  /*
  ** Main process loop
  */
  while (process) {

    /*
    ........................ Invoke game callback .........................
    */
    ServiceRealTime();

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
        ThePalettes().title_palette().Set();

        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        Draw_Caption(view, TXT_MODEM_INITIALISATION, d_dialog_x, d_dialog_y,
                     d_dialog_w);

        const TextPrinter right_label(
            view, {scheme, game::kTransparentBlack, kTextFont,
                   kTextFlags | TPF_RIGHT});
        right_label.Print(TXT_DATA_COMPRESSION,
                          {d_compression_x - 26, d_compression_y + 2});

        right_label.Print(TXT_ERROR_CORRECTION,
                          {d_errorcorrection_x - 26, d_errorcorrection_y + 2});

        right_label.Print(
            TXT_HARDWARE_FLOW_CONTROL,
            {d_hardwareflowcontrol_x - 26, d_hardwareflowcontrol_y + 2});
      }

      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        compressionbutton.FlagToRedraw();
        errorcorrectionbutton.FlagToRedraw();
        hardwareflowcontrolbutton.FlagToRedraw();
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    const engine::window::KeyNumber input = commands.Input(view).key;

    /*
    ---------------------------- Process input ----------------------------
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonCompression):
        settings->Compression = !settings->Compression;
        base::SafeCopy(compress_text, settings->Compression
                                          ? TextString(TXT_ON)
                                          : TextString(TXT_OFF));
        display = std::max(display, REDRAW_BUTTONS);
        break;

      case engine::window::ButtonKey(kButtonErrorCorrection):
        settings->ErrorCorrection = !settings->ErrorCorrection;
        base::SafeCopy(correction_text, settings->ErrorCorrection
                                            ? TextString(TXT_ON)
                                            : TextString(TXT_OFF));
        display = std::max(display, REDRAW_BUTTONS);
        break;

      case engine::window::ButtonKey(kButtonHardwareFlowControl):
        settings->HardwareFlowControl = !settings->HardwareFlowControl;
        base::SafeCopy(flowcontrol_text, settings->HardwareFlowControl
                                             ? TextString(TXT_ON)
                                             : TextString(TXT_OFF));
        display = std::max(display, REDRAW_BUTTONS);
        break;

      case engine::window::ButtonKey(kButtonDefault):
        settings->Compression = false;
        settings->ErrorCorrection = false;
        settings->HardwareFlowControl = true;

        base::SafeCopy(compress_text, settings->Compression
                                          ? TextString(TXT_ON)
                                          : TextString(TXT_OFF));

        base::SafeCopy(correction_text, settings->ErrorCorrection
                                            ? TextString(TXT_ON)
                                            : TextString(TXT_OFF));

        base::SafeCopy(flowcontrol_text, settings->HardwareFlowControl
                                             ? TextString(TXT_ON)
                                             : TextString(TXT_OFF));

        display = std::max(display, REDRAW_BUTTONS);
        break;

      case engine::window::ButtonKey(kButtonOk):
        process = false;
        break;
      default:
        break;
    }
  }
}

/***************************************************************************
 * Com_Settings_Dialog -- Lets user select serial port settings            *
 *                                                                         *
 *  ┌──────────────────────────────────────────────────────┐               *
 *  │                    Settings                          │               *
 *  │                                                      │               *
 *  │     Port:____       IRQ:__        Baud:______        │               *
 *  │  ┌────────────┐  ┌────────────┐  ┌────────────┐      │               *
 *  │  │            │  │            │  │            │      │               *
 *  │  │            │  │            │  │            │      │               *
 *  │  │            │  │            │  │            │      │               *
 *  │  │            │  │            │  │            │      │               *
 *  │  └────────────┘  └────────────┘  └────────────┘      │               *
 *  │                                                      │               *
 *  │   Initialization:        [Add]   [Delete]            │               *
 *  │    _____________________________                     │               *
 *  │   ┌────────────────────────────────────────────┐     │               *
 *  │   │                                            │     │               *
 *  │   │                                            │     │               *
 *  │   │                                            │     │               *
 *  │   └────────────────────────────────────────────┘     │               *
 *  │                                                      │               *
 *  │   Call Waiting:                                      │               *
 *  │    _______________                                   │               *
 *  │   ┌─────────────────┐          [Tone Dialing]        │               *
 *  │   │                 │                                │               *
 *  │   │                 │          [Pulse Dialing]       │               *
 *  │   │                 │                                │               *
 *  │   └─────────────────┘                                │               *
 *  │                                                      │               *
 *  │                   [OK]   [Cancel]                    │               *
 *  └──────────────────────────────────────────────────────┘               *
 *                                                                         *
 * INPUT:                                                                  *
 *		settings		ptr to SerialSettingsType structure
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		true = OK, false = Cancel
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
static int Com_Settings_Dialog(SerialSettingsType* settings) {
  PixelView& view = TheScreen().visible_view();

  /*
  ** Dialog & button dimensions
  */
  const int d_dialog_w = 640;                             // dialog width
  const int d_dialog_h = 400;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (400 - d_dialog_h) / 2;          // dialog y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_txt6_h = 14;  // ht of 6-pt text
  const int d_margin = 10;  // margin width/height

  const int d_portlist_w = 240;  // Port list wider in hires
  const int d_portlist_h = 66;
  const int d_portlist_x = 0x45;
  const int d_portlist_y =
      d_dialog_y + ((d_margin + d_txt6_h) * 2) + d_margin + 20;

  const int d_port_w = d_portlist_w;
  const int d_port_x = 0x45;
  const int d_port_h = 18;
  const int d_port_y = d_portlist_y - d_margin - d_txt6_h;

  const int d_irqlist_y = d_portlist_y;

  const int d_baudlist_w = 160;
  const int d_baudlist_h = 66;
  int d_baudlist_x = d_dialog_x + (d_dialog_w * 5 / 6) - (d_baudlist_w / 2);
  d_baudlist_x -= 32;
  const int d_baudlist_y = d_irqlist_y;

  const int d_baud_w = ((BAUDBUF_MAX - 1) * 12) + 6;
  const int d_baud_h = 18;
  const int d_baud_x = d_baudlist_x + 58;
  const int d_baud_y = d_baudlist_y - d_margin - d_txt6_h;

  const int d_initstrlist_w = ((INITSTRBUF_MAX - 1) * 12) + 16 + 6;
  const int d_initstrlist_h = 42;
  const int d_initstrlist_x = d_dialog_cx - (d_initstrlist_w / 2);
  const int d_initstrlist_y =
      d_portlist_y + d_portlist_h + ((d_margin + d_txt6_h) * 2) + d_margin + 4;

  const int d_initstr_w = ((INITSTRBUF_MAX - 1) * 12) + 6;
  const int d_initstr_h = 18;
  const int d_initstr_x = d_initstrlist_x;
  const int d_initstr_y = d_initstrlist_y - d_margin - d_txt6_h;

  const int d_add_w = 90;
  const int d_add_x =
      d_dialog_cx - (d_add_w / 2) + (config::kIsFrench ? 0 : 30);
  const int d_add_h = 18;
  const int d_add_y = d_initstr_y - d_add_h - 6;

  const int d_delete_w = 90;
  const int d_delete_x = d_dialog_x + (d_dialog_w * 3 / 4) - (d_delete_w / 2) +
                         (config::kIsFrench ? 10 : 0);
  const int d_delete_h = 18;
  const int d_delete_y = d_initstr_y - d_add_h - 6;

  const int d_cwaitstrlist_w = ((CWAITSTRBUF_MAX - 1 + 9) * 12) + 6;
  const int d_cwaitstrlist_h = 54;
  const int d_cwaitstrlist_x = d_initstrlist_x;
  const int d_cwaitstrlist_y =
      d_initstrlist_y + d_initstrlist_h + ((d_margin + d_txt6_h) * 2) + 2;

  const int d_cwaitstr_w = ((CWAITSTRBUF_MAX - 1) * 12) + 6;
  const int d_cwaitstr_h = 18;
  const int d_cwaitstr_x = d_cwaitstrlist_x;
  const int d_cwaitstr_y = d_cwaitstrlist_y - d_margin - d_txt6_h;

  const int d_tone_w = 160;
  const int d_tone_h = 18;
  const int d_tone_x = d_dialog_x + (d_dialog_w * 3 / 4) - (d_tone_w / 2);
  const int d_tone_y = d_cwaitstrlist_y;

  const int d_pulse_w = 160;
  const int d_pulse_h = 18;
  const int d_pulse_x = d_dialog_x + (d_dialog_w * 3 / 4) - (d_pulse_w / 2);
  const int d_pulse_y = d_tone_y + d_tone_h + d_margin;

  const int d_save_w = config::kIsFrench ? 160 : 80;
  const int d_save_h = 18;
  const int d_save_x = d_dialog_x + (d_dialog_w / 5) - (d_save_w / 2);
  const int d_save_y = d_dialog_y + d_dialog_h - d_save_h - d_margin - 8;

  const int d_cancel_w = 100;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_x + (d_dialog_w * 4 / 5) - (d_cancel_w / 2);
  const int d_cancel_y = d_dialog_y + d_dialog_h - d_cancel_h - d_margin - 8;

  const int d_advanced_w = config::kIsEnglish ? 80 : 100;
  const int d_advanced_h = 18;
  const int d_advanced_x = d_dialog_x + (d_dialog_w / 2) - (d_advanced_w / 2);
  const int d_advanced_y =
      d_dialog_y + d_dialog_h - d_advanced_h - d_margin - 8;

  /*
  ** Button Enumerations
  */
  constexpr int kButtonPort = 100;
  constexpr int kButtonPortlist = 101;
  constexpr int kButtonBaud = 104;
  constexpr int kButtonBaudlist = 105;
  constexpr int kButtonInitstr = 106;
  constexpr int kButtonInitstrlist = 107;
  constexpr int kButtonAdd = 108;
  constexpr int kButtonDelete = 109;
  constexpr int kButtonCwaitstr = 110;
  constexpr int kButtonCwaitstrlist = 111;
  constexpr int kButtonTone = 112;
  constexpr int kButtonPulse = 113;
  constexpr int kButtonSave = 114;
  constexpr int kButtonAdvanced = 115;
  constexpr int kButtonCancel = 116;

  /*
  ** Redraw values: in order from "top" to "bottom" layer of the dialog
  */
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_BUTTONS = 1,
    REDRAW_BACKGROUND = 2,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  static char custom_port[10 + MODEM_NAME_MAX] = {"CUSTOM - ????"};

  static const char* baudname[5] = {
      "14400", "19200", "28800", "38400", "57600",
  };

  static char modemnames[10][MODEM_NAME_MAX];

  /*
  ** Dialog variables
  */
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  size_t temp = 0;                  // general-purpose string
  RemapControlType* scheme = Get_Color_Scheme();

  char portbuf[PORTBUF_MAX] = {0};          // buffer for port
  char baudbuf[BAUDBUF_MAX] = {0};          // buffer for baud
  char initstrbuf[INITSTRBUF_MAX] = {0};    // buffer for init string
  char cwaitstrbuf[CWAITSTRBUF_MAX] = {0};  // buffer for call waiting string

  int port_index = 1;  // index of currently-selected port (default = com2)
  int port_custom_index = 4;  // index of custom entry in port list
  int baud_index = 1;  // index of currently-selected baud (default = 19200)
  int initstr_index =
      0;  // index of currently-selected modem init (default = "ATZ")
  int cwaitstr_index = kCallWaitCustom;   // index of currently-selected call
                                          // waiting (default = "")
  int rc = 0;                             // -1 = user cancelled, 1 = New
  int pos = 0;
  int len = 0;
  bool firsttime = true;
  SerialSettingsType tempsettings{};
  /*
  ** Buttons
  */

  EditClass port_edt(kButtonPort, portbuf, PORTBUF_MAX, kTextFont, kTextFlags,
                     base::Point{d_port_x, d_port_y}, d_port_w, d_port_h,
                     EditClass::kAlphanumeric);

  ListClass portlist(
      kButtonPortlist,
      base::Rect{d_portlist_x, d_portlist_y, d_portlist_w, d_portlist_h},
      kTextFont, kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));

  EditClass baud_edt(kButtonBaud, baudbuf, BAUDBUF_MAX, kTextFont, kTextFlags,
                     base::Point{d_baud_x, d_baud_y}, d_baud_w, d_baud_h,
                     EditClass::kNumeric);
  ListClass baudlist(
      kButtonBaudlist,
      base::Rect{d_baudlist_x, d_baudlist_y, d_baudlist_w, d_baudlist_h},
      kTextFont, kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));
  EditClass initstr_edt(kButtonInitstr, initstrbuf, INITSTRBUF_MAX, kTextFont,
                        kTextFlags, base::Point{d_initstr_x, d_initstr_y},
                        d_initstr_w, d_initstr_h, EditClass::kAlphanumeric);
  ListClass initstrlist(kButtonInitstrlist,
                        base::Rect{d_initstrlist_x, d_initstrlist_y,
                                   d_initstrlist_w, d_initstrlist_h},
                        kTextFont, kTextFlags,
                        MixArchive::RetrieveData("BTN-UP.SHP"),
                        MixArchive::RetrieveData("BTN-DN.SHP"));
  TextButtonClass addbtn(kButtonAdd, TXT_ADD, kButtonFont, kButtonFlags,
                         base::Point{d_add_x, d_add_y}, d_add_w, d_add_h);
  TextButtonClass deletebtn(kButtonDelete, TXT_DELETE_BUTTON, kButtonFont,
                            kButtonFlags, base::Point{d_delete_x, d_delete_y},
                            d_delete_w, d_delete_h);
  EditClass cwaitstr_edt(kButtonCwaitstr, cwaitstrbuf, CWAITSTRBUF_MAX,
                         kTextFont, kTextFlags,
                         base::Point{d_cwaitstr_x, d_cwaitstr_y}, d_cwaitstr_w,
                         d_cwaitstr_h, EditClass::kAlphanumeric);
  ListClass cwaitstrlist(kButtonCwaitstrlist,
                         base::Rect{d_cwaitstrlist_x, d_cwaitstrlist_y,
                                    d_cwaitstrlist_w, d_cwaitstrlist_h},
                         kTextFont, kTextFlags,
                         MixArchive::RetrieveData("BTN-UP.SHP"),
                         MixArchive::RetrieveData("BTN-DN.SHP"));
  TextButtonClass tonebtn(kButtonTone, TXT_TONE_BUTTON, kButtonFont,
                          kButtonFlags, base::Point{d_tone_x, d_tone_y},
                          d_tone_w, d_tone_h);
  TextButtonClass pulsebtn(kButtonPulse, TXT_PULSE_BUTTON, kButtonFont,
                           kButtonFlags, base::Point{d_pulse_x, d_pulse_y},
                           d_pulse_w, d_pulse_h);
  TextButtonClass savebtn(kButtonSave, TXT_SAVE_BUTTON, kButtonFont,
                          kButtonFlags, base::Point{d_save_x, d_save_y},
                          d_save_w, d_save_h);
  TextButtonClass cancelbtn(kButtonCancel, TXT_CANCEL, kButtonFont,
                            kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                            d_cancel_w, d_cancel_h);
  TextButtonClass advancedbutton(
      kButtonAdvanced, TXT_ADVANCED, kButtonFont, kButtonFlags,
      base::Point{d_advanced_x, d_advanced_y}, d_advanced_w, d_advanced_h);
  /*
  ** Various Inits
  */
  tempsettings = *settings;

  if (tempsettings.Port == 0) {
    tempsettings.Port = 0x2f8;
  }

  if (tempsettings.IRQ == -1) {
    tempsettings.IRQ = 3;
  }

  if (tempsettings.Baud == -1) {
    tempsettings.Baud = 19200;
  }

  /*
  ** Set the current indices
  */

  if (tempsettings.Baud == 14400) {
    baud_index = 0;
  } else if (tempsettings.Baud == 19200) {
    baud_index = 1;
  } else if (tempsettings.Baud == 28800) {
    baud_index = 2;
  } else if (tempsettings.Baud == 38400) {
    baud_index = 3;
  } else {
    baud_index = 4;
  }
  absl::SNPrintF(baudbuf, sizeof(baudbuf), "%d", tempsettings.Baud);

  /*
  ** Set up the port list box & edit box
  */

  /*
  ** Loop through the first 10 possible modem entries in the registry. Frankly,
  *its just
  ** tough luck if the user has more than 10 modems attached!
  */
  TheNetwork().modem_registry().reset();

  int modems_found = 0;
  for (int i = 0; i < 10; i++) {
    TheNetwork().modem_registry() =
        std::make_unique<ModemRegistryEntryClass>(i);
    if (TheNetwork().modem_registry()->Get_Modem_Name()) {
      base::SafeCopy(base::At(modemnames, modems_found),
                     TheNetwork().modem_registry()->Get_Modem_Name());
      portlist.Add_Item(base::At(modemnames, modems_found++));
      port_custom_index++;
    }
    TheNetwork().modem_registry().reset();
  }

  portlist.Add_Item(custom_port);

  /*
  ** Work out the current port index
  */
  port_index = -1;
  if (tempsettings.ModemName[0]) {
    for (int i = 0; i < port_custom_index; i++) {
      if (absl::EqualsIgnoreCase(portlist.Get_Item(i),
                                 tempsettings.ModemName)) {
        port_index = i;
        base::SafeCopy(portbuf, tempsettings.ModemName);
        break;
      }
    }
    /*
    ** The modem name specified wasnt in the registry so add it as a custom
    *entry
    */
    if (port_index == -1) {
      temp = std::string_view(custom_port).find('-');
      if (temp != std::string_view::npos) {
        pos = static_cast<int>(temp) + 2;
        len = static_cast<int>(std::string_view(tempsettings.ModemName).size());
        base::SafeCopy(std::span(custom_port).subspan(base::ToSize(pos)),
                       tempsettings.ModemName);
        base::At(custom_port, pos + len) = 0;
        base::SafeCopy(portbuf, tempsettings.ModemName);
        port_index = port_custom_index;
      }
    }
  }

  if (port_index == -1) {
    switch (tempsettings.Port) {
      case 0x3f8:
        port_index = 0;
        base::SafeCopy(portbuf, "COM1");
        break;

      case 0x2f8:
        port_index = 1;
        base::SafeCopy(portbuf, "COM2");
        break;

      case 0x3e8:
        port_index = 2;
        base::SafeCopy(portbuf, "COM3");
        break;

      case 0x2e8:
        port_index = 3;
        base::SafeCopy(portbuf, "COM4");
        break;

      default:
        port_index = port_custom_index;
        absl::SNPrintF(portbuf, sizeof(portbuf), "%x",
                       static_cast<unsigned int>(tempsettings.Port));
        temp = std::string_view(custom_port).find('-');
        if (temp != std::string_view::npos) {
          pos = static_cast<int>(temp) + 2;
          len = static_cast<int>(std::string_view(portbuf).size());
          base::SafeCopy(std::span(custom_port).subspan(base::ToSize(pos)),
                         portbuf);
          base::At(custom_port, pos + len) = 0;
        }
        break;
    }
  }

  // The list copied custom_port when it was added; show what the settings
  // wrote into it since.
  portlist.Set_Item(port_custom_index, custom_port);
  portlist.Set_Selected_Index(port_index);

  /*
  ** Set up the port edit box
  */
  port_edt.Set_Text(portbuf, PORTBUF_MAX);
  /*
  ** Set up the baud rate list box & edit box
  */
  for (auto& i : baudname) {
    baudlist.Add_Item(i);
  }

  baudlist.Set_Selected_Index(baud_index);
  baud_edt.Set_Text(baudbuf, BAUDBUF_MAX);

  initstr_index = tempsettings.InitStringIndex;
  Build_Init_String_Listbox(&initstrlist, &initstr_edt, initstrbuf,
                            &initstr_index);

  /*
  ** Set up the cwait rate list box & edit box
  */
  cwaitstr_index = tempsettings.CallWaitStringIndex;
  for (int i = 0; i < kCallWaitStringsNum; i++) {
    if (i == kCallWaitCustom) {
      std::string item_str = base::At(SessionClass::CallWaitStrings, i);
      const size_t dash_pos = item_str.find('-');
      if (dash_pos != std::string::npos) {
        pos = static_cast<int>(dash_pos) + 2;
        item_str.replace(base::ToSize(pos), std::string::npos, tempsettings.CallWaitString);
        if (i == cwaitstr_index) {
          base::SafeCopy(std::span(cwaitstrbuf).first(CWAITSTRBUF_MAX),
                         std::string_view(item_str).substr(base::ToSize(pos)));
        }
      }
      cwaitstrlist.Add_Item(item_str.c_str());
    } else {
      if (i == cwaitstr_index) {
        base::SafeCopy(std::span(cwaitstrbuf).first(CWAITSTRBUF_MAX),
                       base::At(SessionClass::CallWaitStrings, i));
      }
      cwaitstrlist.Add_Item(base::At(SessionClass::CallWaitStrings, i));
    }
  }

  cwaitstrlist.Set_Selected_Index(cwaitstr_index);
  cwaitstr_edt.Set_Text(cwaitstrbuf, CWAITSTRBUF_MAX);

  /*
  ** Build the button list
  */
  game::GadgetList commands;
  commands.Add(cancelbtn);  // button list
  commands.Add(port_edt);
  commands.Add(portlist);
  commands.Add(baud_edt);
  commands.Add(baudlist);
  commands.Add(initstr_edt);
  commands.Add(initstrlist);
  commands.Add(addbtn);
  commands.Add(deletebtn);
  commands.Add(cwaitstr_edt);
  commands.Add(cwaitstrlist);
  commands.Add(tonebtn);
  commands.Add(pulsebtn);
  commands.Add(savebtn);
  commands.Add(advancedbutton);

  if (tempsettings.DialMethod == DIAL_TOUCH_TONE) {
    tonebtn.Turn_On();
  } else {
    pulsebtn.Turn_On();
  }

  /*
  ** Processing loop
  */
  while (process) {
    /*
    ** Invoke game callback
    */
    ServiceRealTime();

    /*
    ** Dont allow editing of non-custom ports to fix the problem of the cursor
    *appearing
    ** outside the edit box.
    */
    if (port_index == port_custom_index) {
      port_edt.Set_Read_Only(false);
    } else {
      port_edt.Set_Read_Only(true);
    }

    /*
    ** Refresh display if needed
    */
    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();
      /*
      ** Redraw backgound & dialog box
      */
      if (display >= REDRAW_BACKGROUND) {
        Load_Title_Page(true);
        ThePalettes().title_palette().Set();

        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*
        ** Dialog & Field labels
        */
        Draw_Caption(view, TXT_SETTINGS, d_dialog_x, d_dialog_y, d_dialog_w);

        const TextPrinter label(
            view, {scheme, game::kTransparentBlack, kTextFont, kTextFlags});
        const TextPrinter right_label = label.With(TPF_RIGHT);
        right_label.Print(TXT_PORT_COLON, {d_port_x - 6, d_port_y + 2});
        right_label.Print(TXT_BAUD_COLON, {d_baud_x - 6, d_baud_y + 2});

        label.Print(TXT_INIT_STRING, {d_initstr_x, d_initstr_y - d_txt6_h - 6});

        label.Print(TXT_CWAIT_STRING,
                    {d_cwaitstr_x, d_cwaitstr_y - d_txt6_h - 6});
      }

      /*
      ** Redraw buttons
      */
      if (display >= REDRAW_BUTTONS) {
        cancelbtn.FlagToRedraw();
        port_edt.FlagToRedraw();
        portlist.FlagToRedraw();
        baud_edt.FlagToRedraw();
        baudlist.FlagToRedraw();
        advancedbutton.FlagToRedraw();
        initstr_edt.FlagToRedraw();
        initstrlist.FlagToRedraw();
        addbtn.FlagToRedraw();
        deletebtn.FlagToRedraw();
        cwaitstr_edt.FlagToRedraw();
        cwaitstrlist.FlagToRedraw();
        tonebtn.FlagToRedraw();
        pulsebtn.FlagToRedraw();
        savebtn.FlagToRedraw();
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ** Get user input
    */
    engine::window::KeyNumber input = commands.Input(view).key;

    if (firsttime) {
      //			port_edt.SetFocus();
      port_edt.FlagToRedraw();
      input = commands.Input(view).key;
      firsttime = false;
    }

    /*
    ** Process input
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonAdvanced):
        Advanced_Modem_Settings(&tempsettings);
        display = REDRAW_ALL;
        break;

      case engine::window::ButtonKey(kButtonPort):
        if (port_index < 4) {
          const char* const current = portlist.Current_Item();
          const auto space = std::string_view(current).find(' ');
          if (space == std::string_view::npos) {
            base::SafeCopy(std::span(portbuf).first(PORTBUF_MAX), current);
          } else {
            pos = static_cast<int>(space);
            base::SafeCopy(std::span(portbuf).first(base::ToSize(pos)),
                           current);
          }
          port_edt.Set_Text(portbuf, PORTBUF_MAX);
          port_edt.FlagToRedraw();
        } else {
          std::ranges::transform(base::MutableCString(portbuf), portbuf,
                                 absl::ascii_toupper);
          if (absl::EqualsIgnoreCase(portbuf, "3F8")) {
            port_index = 0;
            portlist.Set_Selected_Index(port_index);
            base::SafeCopy(portbuf, "COM1");
            display = REDRAW_BUTTONS;

          } else if (absl::EqualsIgnoreCase(portbuf, "2F8")) {
            port_index = 1;
            portlist.Set_Selected_Index(port_index);
            base::SafeCopy(portbuf, "COM2");
            display = REDRAW_BUTTONS;

          } else if (absl::EqualsIgnoreCase(portbuf, "3E8")) {
            port_index = 2;
            portlist.Set_Selected_Index(port_index);
            base::SafeCopy(portbuf, "COM3");
            display = REDRAW_BUTTONS;

          } else if (absl::EqualsIgnoreCase(portbuf, "2E8")) {
            port_index = 3;
            portlist.Set_Selected_Index(port_index);
            base::SafeCopy(portbuf, "COM4");
            display = REDRAW_BUTTONS;

          } else if (std::string_view(portbuf).starts_with("COM")) {
            display = REDRAW_BUTTONS;

            switch (portbuf[3] - '0') {
              case 1:
                port_index = 0;
                break;

              case 2:
                port_index = 1;
                break;

              case 3:
                port_index = 2;
                break;

              case 4:
                port_index = 3;
                break;

              default:
                if (portbuf[3] <= '9' && portbuf[3] > '0') {
                  portbuf[4] = 0;
                  port_index = port_custom_index;
                  temp = std::string_view(custom_port).find('-');
                  if (temp != std::string_view::npos) {
                    pos = static_cast<int>(temp) + 2;
                    base::SafeCopy(
                        std::span(custom_port)
                            .subspan(base::ToSize(pos))
                            .first(sizeof(custom_port) - base::ToSize(pos)),
                        portbuf);
                    portlist.Set_Item(port_custom_index, custom_port);
                    display = REDRAW_BUTTONS;
                  }
                  break;
                }
                WWMessageBox().Process(TXT_INVALID_PORT_ADDRESS);
                port_edt.SetFocus();
                display = REDRAW_ALL;
                break;
            }

            portlist.Set_Selected_Index(port_index);

          } else {
            temp = std::string_view(custom_port).find('-');
            if (temp != std::string_view::npos) {
              pos = static_cast<int>(temp) + 2;
              base::SafeCopy(
                  std::span(custom_port)
                      .subspan(base::ToSize(pos))
                      .first(sizeof(custom_port) - base::ToSize(pos)),
                  portbuf);
              portlist.Set_Item(port_custom_index, custom_port);
              display = REDRAW_BUTTONS;
            }
          }
        }
        break;

      case engine::window::ButtonKey(kButtonPortlist):
        if (portlist.Current_Index() != port_index) {
          port_index = portlist.Current_Index();
          const char* const current = portlist.Current_Item();
          {
            if (port_index == port_custom_index) {
              /*
              ** This is the custom entry
              */
              const auto sep = std::string_view(current).find('-');
              if (sep != std::string_view::npos) {
                pos = static_cast<int>(sep) + 2;
                if (std::string_view(current).at(base::ToSize(pos)) == '?') {
                  portbuf[0] = 0;
                } else {
                  base::SafeCopy(portbuf, std::string_view(current).substr(
                                              base::ToSize(pos)));
                }
              }
              port_edt.SetFocus();
            } else {
              /*
              ** Must be a modem name entry so just copy iy
              */
              base::SafeCopy(portbuf, current);
            }
          }
          port_edt.Set_Text(portbuf, PORTBUF_MAX);
        } else if (port_index < port_custom_index) {
          port_edt.ClearFocus();
        } else {
          port_edt.SetFocus();
        }
        display = REDRAW_BUTTONS;
        break;

      case engine::window::ButtonKey(kButtonBaud):
        base::SafeCopy(baudbuf, baudlist.Current_Item());
        baud_edt.Set_Text(baudbuf, BAUDBUF_MAX);
        initstr_edt.SetFocus();
        initstr_edt.FlagToRedraw();
        display = REDRAW_BUTTONS;
        break;

      case engine::window::ButtonKey(kButtonBaudlist):
        if (baudlist.Current_Index() != baud_index) {
          baud_index = baudlist.Current_Index();
          base::SafeCopy(std::span(baudbuf).first(BAUDBUF_MAX),
                         baudlist.Current_Item());
          baud_edt.Set_Text(baudbuf, BAUDBUF_MAX);
          baud_edt.ClearFocus();
          display = REDRAW_BUTTONS;
        }
        break;

      case engine::window::ButtonKey(kButtonInitstrlist):
        if (initstrlist.Current_Index() != initstr_index) {
          initstr_index = initstrlist.Current_Index();
          base::SafeCopy(initstrbuf, initstrlist.Current_Item());
          initstr_edt.Set_Text(initstrbuf, INITSTRBUF_MAX);
        }
        initstr_edt.SetFocus();
        initstr_edt.FlagToRedraw();
        display = REDRAW_BUTTONS;
        break;

      /*
      ** Add a new InitString entry
      */
      case engine::window::ButtonKey(kButtonAdd): {
        auto new_item = std::make_unique<InitString>();

        std::ranges::transform(base::MutableCString(initstrbuf), initstrbuf,
                               absl::ascii_toupper);
        base::SafeCopy(*new_item, initstrbuf);

        const InitString* const item =
            TheSession().InitStrings.Add(std::move(new_item));
        Build_Init_String_Listbox(&initstrlist, &initstr_edt, initstrbuf,
                                  &initstr_index);
        /*............................................................
        Set the current listbox index to the newly-added item.
        ............................................................*/
        for (int i = 0; i < TheSession().InitStrings.Count(); i++) {
          if (item == TheSession().InitStrings.at(i)) {
            initstr_index = i;
            base::SafeCopy(initstrbuf,
                           TheSession().InitStrings.at(initstr_index)->data());
            initstr_edt.Set_Text(initstrbuf, INITSTRBUF_MAX);
            initstrlist.Set_Selected_Index(initstr_index);
          }
        }
        initstr_edt.SetFocus();
        initstr_edt.FlagToRedraw();
        display = REDRAW_BUTTONS;
        break;
      }

      /*------------------------------------------------------------------
      Delete the current InitString entry
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonDelete):

        if (TheSession().InitStrings.Count() && initstr_index != -1) {
          TheSession().InitStrings.Delete(initstr_index);
          Build_Init_String_Listbox(&initstrlist, &initstr_edt, initstrbuf,
                                    &initstr_index);
        }
        break;

      case engine::window::ButtonKey(kButtonCwaitstr):
        if (cwaitstr_index >= kCallWaitCustom) {
          const char* const current = cwaitstrlist.Current_Item();
          const auto dash = std::string_view(current).find('-');
          if (dash != std::string_view::npos) {
            // Keep the "Custom - " prefix, replace what follows it.
            std::string custom(current, dash + 2);
            custom += cwaitstrbuf;
            cwaitstrlist.Set_Item(cwaitstr_index, custom);
            display = REDRAW_BUTTONS;
          }
        }
        break;

      case engine::window::ButtonKey(kButtonCwaitstrlist):
        if (cwaitstrlist.Current_Index() != cwaitstr_index) {
          cwaitstr_index = cwaitstrlist.Current_Index();
          const char* const current = cwaitstrlist.Current_Item();
          if (cwaitstr_index < 3) {
            base::SafeCopy(cwaitstrbuf, current);
            cwaitstr_edt.ClearFocus();
          } else {
            const auto sep = std::string_view(current).find('-');
            if (sep != std::string_view::npos) {
              pos = static_cast<int>(sep) + 2;
              base::SafeCopy(cwaitstrbuf, std::string_view(current).substr(
                                              base::ToSize(pos)));
            }
            cwaitstr_edt.SetFocus();
          }
          cwaitstr_edt.Set_Text(cwaitstrbuf, CWAITSTRBUF_MAX);
        } else if (cwaitstr_index < 3) {
          cwaitstr_edt.ClearFocus();
        } else {
          cwaitstr_edt.SetFocus();
        }
        display = REDRAW_BUTTONS;
        break;

      case engine::window::ButtonKey(kButtonTone):
        tempsettings.DialMethod = DIAL_TOUCH_TONE;
        tonebtn.Turn_On();
        pulsebtn.Turn_Off();
        break;

      case engine::window::ButtonKey(kButtonPulse):
        tempsettings.DialMethod = DIAL_PULSE;
        tonebtn.Turn_Off();
        pulsebtn.Turn_On();
        break;

      /*------------------------------------------------------------------
      SAVE: save the com settings
      ------------------------------------------------------------------*/
      case KN_RETURN:
      case engine::window::ButtonKey(kButtonSave): {
        if (port_index == port_custom_index) {
          base::SafeCopy(tempsettings.ModemName, portbuf);
          tempsettings.Port = 1;
        } else {
          /*
          ** Must be a modem name index
          */
          base::SafeCopy(tempsettings.ModemName, portlist.Current_Item());
          tempsettings.Port = 1;
        }
      }

        tempsettings.Baud =
            base::ParseIntegerOr<int>(baudbuf, tempsettings.Baud);

        tempsettings.InitStringIndex = initstr_index;
        tempsettings.CallWaitStringIndex = cwaitstr_index;

        {
          // The list item carries the string the user edited.
          const char* custom = cwaitstrlist.Get_Item(kCallWaitCustom);
          const auto dash = std::string_view(custom).find('-');
          if (dash != std::string_view::npos) {
            pos = static_cast<int>(dash) + 2;
            base::SafeCopy(cwaitstrbuf,
                           std::string_view(custom).substr(base::ToSize(pos)));
          } else {
            cwaitstrbuf[0] = 0;
          }
        }

        base::SafeCopy(tempsettings.CallWaitString, cwaitstrbuf);

        {
          const DetectPortType dpstatus =
              NullModemClass::Detect_Port(&tempsettings);
          if (dpstatus == PORT_VALID) {
            process = false;
            rc = 1;
          } else if (dpstatus == PORT_INVALID) {
            WWMessageBox().Process(TXT_UNABLE_TO_OPEN_PORT);
            firsttime = true;
            display = REDRAW_ALL;
          } else if (dpstatus == PORT_IRQ_INUSE) {
            WWMessageBox().Process(TXT_IRQ_ALREADY_IN_USE);
            firsttime = true;
            display = REDRAW_ALL;
          }
        }
        break;

      /*------------------------------------------------------------------
      CANCEL: send a SIGN_OFF, bail out with error code
      ------------------------------------------------------------------*/
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        process = false;
        rc = 0;
        break;
      default:
        break;
    }

  } /* end of while */

  /*------------------------------------------------------------------------
  Restore screen
  ------------------------------------------------------------------------*/
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  /*------------------------------------------------------------------------
  Save values into the Settings structure
  ------------------------------------------------------------------------*/
  if (rc) {
    *settings = tempsettings;
  }

  return rc;

} /* end of Com_Settings_Dialog */

/***************************************************************************
 * Build_Init_String_Listbox -- [re]builds the initstring listbox          *
 *                                                                         *
 * This routine rebuilds the initstring list box from scratch; it also * updates
 *the contents of the initstring edit field.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		list		ptr to list box
 ** edit		ptr to edit box
 ** buf		ptr to buffer for initstring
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
 *   06/08/1995 DRD : Created.                                             *
 *=========================================================================*/
static void Build_Init_String_Listbox(ListClass* list, EditClass* edit,
                                      std::span<char> buf, int* index) {
  int curidx = *index;

  /*........................................................................
  Clear the list
  ........................................................................*/
  list->Clear();

  /*
  ** Now sort the init string list by name then number
  */
  TheSession().InitStrings.Sort(
      [](const InitString& left, const InitString& right) {
        return std::string_view(left.data()) < std::string_view(right.data());
      });

  /*........................................................................
  Build the list
  ........................................................................*/
  for (int i = 0; i < TheSession().InitStrings.Count(); i++) {
    list->Add_Item(TheSession().InitStrings.at(i)->data());
  }
  list->FlagToRedraw();

  /*........................................................................
  Init the current phone book index
  ........................................................................*/
  if (list->Count() == 0 || curidx < -1) {
    curidx = -1;
  } else if (curidx >= list->Count()) {
    curidx = 0;
  }

  /*........................................................................
  Fill in initstring edit buffer
  ........................................................................*/
  if (curidx > -1) {
    base::SafeCopy(std::span(buf).first(INITSTRBUF_MAX),
                   TheSession().InitStrings.at(curidx)->data());
    edit->Set_Text(buf, INITSTRBUF_MAX);
    list->Set_Selected_Index(curidx);
  }

  *index = curidx;
}

/***********************************************************************************************
 * Com_Scenario_Dialog -- Serial game scenario selection dialog
 **
 *                                                                         						  *
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * true = success, false = cancel
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. 01/21/97 V.Grippi added check for CS
 *before sending scenario file *
 *=============================================================================================*/
// A single legacy dialog loop; splitting it is a refactor of its own.
// NOLINTNEXTLINE(readability-function-size)
int Com_Scenario_Dialog(bool skirmish) {
  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  const int d_dialog_w = 640;                             // dialog width
  const int d_dialog_h = 400;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (400 - d_dialog_h) / 2;          // dialog y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_txt6_h = 12 + 1;  // ht of 6-pt text
  const int d_margin1 = 10;     // margin width/height
  const int d_margin2 = 14;     // margin width/height

  const int d_name_w = 140;
  const int d_name_h = 18;
  const int d_name_x = d_dialog_x + (d_dialog_w / 4) - (d_name_w / 2);
  const int d_name_y = d_dialog_y + d_margin2 + d_txt6_h + 2;

#ifdef OLDWAY
  int d_gdi_w = 80;
  int d_gdi_h = 18;
  int d_gdi_x = d_dialog_cx - d_gdi_w;
  int d_gdi_y = d_name_y;

  int d_nod_w = 80;
  int d_nod_h = 18;
  int d_nod_x = d_dialog_cx;
  int d_nod_y = d_name_y;
#else
  const int d_house_w = 120;
  const int d_house_h = 8 * 10;
  const int d_house_x = d_dialog_cx - (d_house_w / 2);
  const int d_house_y = d_name_y;
#endif

  const int d_color_w = 20;
  const int d_color_h = 18;
  const int d_color_y = d_name_y;
  const int d_color_x = d_dialog_x + (d_dialog_w / 4 * 3) - (d_color_w * 3);

  const int d_playerlist_w = 236;
  const int d_playerlist_h = (6 * 12) + 6;  // 6 rows high
  const int d_playerlist_x = d_dialog_x + d_margin1 + d_margin1 + 10;
  const int d_playerlist_y =
      d_color_y + d_color_h + d_margin2 + 4 /*KO + d_txt6_h*/;

  const int d_scenariolist_w = 324;
  int d_scenariolist_h = (6 * 12) + 6;  // 6 rows high

  if (skirmish) {
    d_scenariolist_h *= 2;
  }

  int d_scenariolist_x = d_dialog_x + d_dialog_w - d_margin1 - d_margin1 -
                         d_scenariolist_w - 10;
  const int d_scenariolist_y = d_color_y + d_color_h + d_margin2 + 4;

  if (skirmish) {
    d_scenariolist_x = d_dialog_x + ((d_dialog_w - d_scenariolist_w) / 2);
  }

  const int d_count_w = 50;
  const int d_count_h = d_txt6_h;
  const int d_count_x = d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  int d_count_y = d_playerlist_y + d_playerlist_h + (d_margin1 * 2) - 4;

  if (skirmish) {
    d_count_y = d_scenariolist_y + d_scenariolist_h + d_margin1 - 4;
  }

  const int d_level_w = 50;
  const int d_level_h = d_txt6_h;
  const int d_level_x = d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  const int d_level_y = d_count_y + d_count_h;

  const int d_credits_w = 50;
  const int d_credits_h = d_txt6_h;
  const int d_credits_x =
      d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  const int d_credits_y = d_level_y + d_level_h;

  const int d_aiplayers_w = 50;
  const int d_aiplayers_h = d_txt6_h;
  const int d_aiplayers_x =
      d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  const int d_aiplayers_y = d_credits_y + d_credits_h;

  const int d_options_w = 212;
  const int d_options_h = (5 * 12) + 8;
  const int d_options_x = d_dialog_x + d_dialog_w - 298;
  const int d_options_y = d_scenariolist_y + d_scenariolist_h + d_margin1 - 4;

  const int d_message_w = d_dialog_w - (d_margin1 * 2) - 40;
  const int d_message_h = (8 * d_txt6_h) + 6;  // 4 rows high
  const int d_message_x = d_dialog_x + d_margin1 + 20;
  const int d_message_y = d_options_y + d_options_h + 4;

  const int d_send_w = d_dialog_w - (d_margin1 * 2) - 40;
  const int d_send_h = 18;
  const int d_send_x = d_dialog_x + d_margin1 + 20;
  const int d_send_y = d_message_y + d_message_h;

  const int d_ok_w = 90;
  const int d_ok_h = 18;
  const int d_ok_x = d_dialog_x + (d_dialog_w / 6) - (d_ok_w / 2);
  const int d_ok_y = d_dialog_y + d_dialog_h - d_ok_h - d_margin1 - 12;

  const int d_cancel_w = 90;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_dialog_y + d_dialog_h - d_cancel_h - d_margin1 - 12;

  const int d_load_w = 90;
  const int d_load_h = 18;
  const int d_load_x = d_dialog_x + (d_dialog_w * 5 / 6) - (d_load_w / 2);
  const int d_load_y = d_dialog_y + d_dialog_h - d_load_h - d_margin1 - 12;

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonName = 100;
#ifdef OLDWAY
  constexpr int kButtonGdi = 101;
  constexpr int kButtonNod = 102;
  constexpr int kButtonCredits = 103;
#else
  constexpr int kButtonHouse = 101;
  constexpr int kButtonCredits = 102;
#endif
  constexpr int kButtonAiplayers = kButtonCredits + 1;
  constexpr int kButtonOptions = kButtonAiplayers + 1;
  constexpr int kButtonPlayerlist = kButtonOptions + 1;
  constexpr int kButtonScenariolist = kButtonPlayerlist + 1;
  constexpr int kButtonCount = kButtonScenariolist + 1;
  constexpr int kButtonLevel = kButtonCount + 1;
  constexpr int kButtonOk = kButtonLevel + 1;
  constexpr int kButtonLoad = kButtonOk + 1;
  constexpr int kButtonCancel = kButtonLoad + 1;
  constexpr int kButtonDifficulty = kButtonCancel + 1;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_PARMS = 1,
    REDRAW_MESSAGE = 2,
    REDRAW_COLORS = 3,
    REDRAW_BUTTONS = 4,
    REDRAW_BACKGROUND = 5,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  engine::window::KeyNumber input = KN_NONE;

  const int playertabs[] = {77 * 2};     // tabs for player list box
  const int optiontabs[] = {8};          // tabs for player list box
  char namebuf[MPLAYER_NAME_MAX] = {0};  // buffer for player's name
  bool transmit = false;                 // 1 = re-transmit new game options
  const int cbox_x[] = {d_color_x,
                        d_color_x + d_color_w,
                        d_color_x + (d_color_w * 2),
                        d_color_x + (d_color_w * 3),
                        d_color_x + (d_color_w * 4),
                        d_color_x + (d_color_w * 5),
                        d_color_x + (d_color_w * 6),
                        d_color_x + (d_color_w * 7)};
  bool changed = false;  // 1 = user has changed an option

  int rc = 0;
  bool recsignedoff = false;
  int i = 0;
  uint32_t version = 0;
  int64_t starttime = 0;
  int64_t timingtime = 0;
  int64_t lastmsgtime = 0;
  int64_t lastredrawtime = 0;
  int64_t transmittime = 0;
  int32_t theirresponsetime = 0;
  int packetlen = 0;
  static bool first_time = true;
  bool gameoptions = TheSession().Type == GAME_SKIRMISH;
  // event ptr
  int64_t msg_timeout = 1200;  // init to 20 seconds

  bool load_game = false;  // 1 = load a saved game
  char item[MPLAYER_NAME_MAX + 64];  // for filling in lists
  RemapControlType* scheme = Get_Color_Scheme();
  bool messages_have_focus = true;  // Gadget focus starts on the message system

  PixelView& view = TheScreen().visible_view();

  engine::platform::Countdown<engine::platform::SystemTickSource>
      kludge_timer;  // Timer to allow a wait after client
                     // joins game before game can start
  bool ok_button_added = false;

  /*........................................................................
  Buttons
  ........................................................................*/
  game::GadgetList commands;  // button list

  EditClass name_edt(kButtonName, namebuf, MPLAYER_NAME_MAX, kTextFont,
                     kTextFlags, base::Point{d_name_x, d_name_y}, d_name_w,
                     d_name_h, EditClass::kAlphanumeric);

#ifdef OLDWAY
  TextButtonClass gdibtn(kButtonGdi, TXT_ALLIES, kButtonFont, kButtonFlags,
                         base::Point{d_gdi_x, d_gdi_y}, d_gdi_w, d_gdi_h);
  TextButtonClass nodbtn(kButtonNod, TXT_SOVIET, kButtonFont, kButtonFlags,
                         base::Point{d_nod_x, d_nod_y}, d_nod_w, d_nod_h);
#else
  char housetext[25] = "";
  DropListClass housebtn(kButtonHouse, housetext, sizeof(housetext), kTextFont,
                         kTextFlags,
                         base::Rect{d_house_x, d_house_y, d_house_w, d_house_h},
                         MixArchive::RetrieveData("BTN-UP.SHP"),
                         MixArchive::RetrieveData("BTN-DN.SHP"));
#endif
  ColorListClass playerlist(kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            kTextFont, kTextFlags,
                            MixArchive::RetrieveData("BTN-UP.SHP"),
                            MixArchive::RetrieveData("BTN-DN.SHP"));
  ListClass scenariolist(kButtonScenariolist,
                         base::Rect{d_scenariolist_x, d_scenariolist_y,
                                    d_scenariolist_w, d_scenariolist_h},
                         kTextFont, kTextFlags,
                         MixArchive::RetrieveData("BTN-UP.SHP"),
                         MixArchive::RetrieveData("BTN-DN.SHP"));
  GaugeClass countgauge(kButtonCount,
                        base::Rect{d_count_x, d_count_y, d_count_w, d_count_h});

  char staticcountbuff[35];
  StaticButtonClass staticcount(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_count_x + d_count_w + 6, d_count_y});

  GaugeClass levelgauge(kButtonLevel,
                        base::Rect{d_level_x, d_level_y, d_level_w, d_level_h});

  char staticlevelbuff[35];
  StaticButtonClass staticlevel(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_level_x + d_level_w + 6, d_level_y});

  GaugeClass creditsgauge(kButtonCredits, base::Rect{d_credits_x, d_credits_y,
                                                     d_credits_w, d_credits_h});

  char staticcreditsbuff[35];
  StaticButtonClass staticcredits(
      0, "         ", kTextFont, kTextFlags,
      base::Point{d_credits_x + d_credits_w + 6, d_credits_y});

  GaugeClass aiplayersgauge(
      kButtonAiplayers,
      base::Rect{d_aiplayers_x, d_aiplayers_y, d_aiplayers_w, d_aiplayers_h});

  char staticaibuff[35];
  StaticButtonClass staticai(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_aiplayers_x + d_aiplayers_w + 6, d_aiplayers_y});

  CheckListClass optionlist(
      kButtonOptions,
      base::Rect{d_options_x, d_options_y, d_options_w, d_options_h}, kTextFont,
      kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));
  TextButtonClass okbtn(kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
                        base::Point{d_ok_x, d_ok_y}, d_ok_w, d_ok_h);
  TextButtonClass loadbtn(kButtonLoad, TXT_LOAD_BUTTON, kButtonFont,
                          kButtonFlags, base::Point{d_load_x, d_load_y},
                          d_load_w, d_load_h);
  TextButtonClass cancelbtn(kButtonCancel, TXT_CANCEL, kButtonFont,
                            kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                            d_cancel_w, d_cancel_h);

  SliderClass difficulty(
      kButtonDifficulty,
      base::Rect{d_name_x,
                 optionlist.y() + optionlist.height() + d_margin1 + d_margin1,
                 d_dialog_w - ((d_name_x - d_dialog_x) * 2), 16},
      game::SliderStyle::kSunkenBar);
  if (TheRules().IsFineDifficulty) {
    difficulty.Set_Maximum(5);
    difficulty.Set_Value(2);
  } else {
    difficulty.Set_Maximum(3);
    difficulty.Set_Value(1);
  }

  /*
  ------------------------- Build the button list --------------------------
  */
  commands.Add(name_edt);
  commands.Add(staticcount);
  commands.Add(staticcredits);
  commands.Add(staticai);
  commands.Add(staticlevel);
  if (!skirmish) {
    commands.Add(playerlist);
  } else {
    commands.Add(difficulty);
  }
  commands.Add(scenariolist);
  commands.Add(countgauge);
  commands.Add(levelgauge);
  commands.Add(creditsgauge);
  commands.Add(aiplayersgauge);
  commands.Add(optionlist);
  if (TheSession().Type == GAME_SKIRMISH) {
    commands.Add(okbtn);
  }
  commands.Add(cancelbtn);
  if (!skirmish && GameFileExists("SAVEGAME.NET")) {
  } else {
    cancelbtn.SetPosition(base::Point{loadbtn.x(), cancelbtn.y()});
  }
#ifdef OLDWAY
  commands.Add(gdibtn);
  commands.Add(nodbtn);
#else
  commands.Add(housebtn);
#endif

  /*
  ----------------------------- Various Inits ------------------------------
  */
  /*........................................................................
  Init player name & house
  ........................................................................*/
  TheSession().ColorIdx = TheSession().PrefColor;  // init my preferred color
  base::SafeCopy(namebuf, TheSession().Handle);    // set my name
  name_edt.Set_Text(namebuf, MPLAYER_NAME_MAX);
  name_edt.Set_Color(&ThePalettes().color_remaps().at(
      TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                  : TheSession().ColorIdx));

#ifdef OLDWAY
  if (TheSession().House == HOUSE_GOOD) {
    gdibtn.Turn_On();
  } else {
    nodbtn.Turn_On();
  }
#else
  for (HousesType house = HOUSE_USSR; house <= HOUSE_FRANCE; house++) {
    housebtn.Add_Item(
        TextString(HouseTypeClass::As_Reference(house).Full_Name()));
  }
  housebtn.Set_Selected_Index(static_cast<int>(TheSession().House) -
                              static_cast<int>(HOUSE_USSR));
  housebtn.Set_Read_Only(true);
#endif

  /*........................................................................
  Init scenario values, only the first time through
  ........................................................................*/
  TheSpecialFlags().capture_the_flag = TheRules().IsMPCaptureTheFlag;
  if (first_time) {
    TheSession().Options.Credits =
        TheRules().MPDefaultMoney;  // init credits & credit buffer
    TheSession().Options.Bases =
        TheRules().IsMPBasesOn;  // init scenario parameters
    TheSession().Options.Tiberium = TheRules().IsMPTiberiumGrow;
    TheSession().Options.Goodies = TheRules().IsMPCrates;
    TheSession().Options.AIPlayers = 0;
    TheSpecialFlags().shadow_grows = TheRules().IsMPShadowGrow;
    TheSession().Options.UnitCount =
        (base::At(SessionClass::CountMax, TheSession().Options.Bases) +
         base::At(SessionClass::CountMin, TheSession().Options.Bases)) /
        2;
    first_time = false;
  }

  /*........................................................................
  Init button states
  ........................................................................*/
  playerlist.Set_Tabs(playertabs);
  playerlist.Set_Selected_Style(ColorListClass::SELECT_NORMAL);

  optionlist.Set_Tabs(optiontabs);
  optionlist.Set_Read_Only(false);

  optionlist.Add_Item(TextString(TXT_BASES));
  optionlist.Add_Item(TextString(TXT_ORE_SPREADS));
  optionlist.Add_Item(TextString(TXT_CRATES));
  optionlist.Add_Item(TextString(TXT_SHADOW_REGROWS));
  if (!skirmish) {
    optionlist.Add_Item(TextString(TXT_CAPTURE_THE_FLAG));
  }

  optionlist.Check_Item(0, TheSession().Options.Bases != 0);
  optionlist.Check_Item(1, TheSession().Options.Tiberium != 0);
  optionlist.Check_Item(2, TheSession().Options.Goodies != 0);
  optionlist.Check_Item(3, TheSpecialFlags().shadow_grows);
  if (!skirmish) {
    optionlist.Check_Item(4, TheSpecialFlags().capture_the_flag);
  }

  countgauge.Set_Maximum(
      base::At(SessionClass::CountMax, TheSession().Options.Bases) -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));
  countgauge.Set_Value(
      TheSession().Options.UnitCount -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));

  levelgauge.Set_Maximum(MPLAYER_BUILD_LEVEL_MAX - 1);
  levelgauge.Set_Value(TheWorld().build_level() - 1);

  creditsgauge.Set_Maximum(TheRules().MPMaxMoney);
  creditsgauge.Set_Value(TheSession().Options.Credits);

  const int maxp = TheRules().MaxPlayers - 2;
  //	int maxp = Rule.MaxPlayers - (skirmish ? 1 : 2);
  aiplayersgauge.Set_Maximum(maxp);

  if (skirmish) {
    TheSession().Options.AIPlayers =
        std::clamp(TheSession().Options.AIPlayers, 1, 7);
  } else {
    TheSession().Options.AIPlayers =
        std::min(TheSession().Options.AIPlayers, 6);
  }

  aiplayersgauge.Set_Value(TheSession().Options.AIPlayers - (skirmish ? 1 : 0));

  /*........................................................................
  Init other scenario parameters
  ........................................................................*/
  TheRules().IsTGrowth = TheRules().IsTSpread =
      TheSession().Options.Tiberium != 0;
  TheSpecialFlags().ore_grows = TheSpecialFlags().ore_spreads =
      TheRules().IsTGrowth ? 1 : 0;
  transmit = true;

  /*........................................................................
  Clear the Players vector
  ........................................................................*/
  TheSession().Players.Clear();

  /*........................................................................
  Init scenario description list box
  ........................................................................*/
  for (i = 0; i < TheSession().Scenarios.Count(); i++) {
    int j = 0;
    for (j = 0; base::At(EngMisStr, base::ToSize(j)) != nullptr; j++) {
      if (std::string_view(TheSession().Scenarios.at(i)->Description()) ==
          base::At(EngMisStr, base::ToSize(j))) {
        // ajw Added Aftermath installed checks (before, it was
        // assumed). Add mission if it's available to us.
        if ((!IsMissionCounterstrike(
                 TheSession().Scenarios.at(i)->Get_Filename()) ||
             Is_Counterstrike_Installed()) &&
            (!IsMissionAftermath(
                 TheSession().Scenarios.at(i)->Get_Filename()) ||
             Is_Aftermath_Installed())) {
          scenariolist.Add_Item(base::At(
              EngMisStr, base::ToSize(config::kIsEnglish ? j : j + 1)));
        }
        break;
      }
    }
    if ((base::At(EngMisStr, base::ToSize(j)) == nullptr) &&
        (!TheSession().Scenarios.at(i)->Get_Official() ||
         ((!IsMissionCounterstrike(
               TheSession().Scenarios.at(i)->Get_Filename()) ||
           Is_Counterstrike_Installed()) &&
          (!IsMissionAftermath(TheSession().Scenarios.at(i)->Get_Filename()) ||
           Is_Aftermath_Installed()))))
    // ajw Added Aftermath installed checks (before, it was
    // assumed). Added officialness check. Add mission if
    // it's available to us.
    {
      scenariolist.Add_Item(TheSession().Scenarios.at(i)->Description());
    }
  }

  TheSession().Options.ScenarioIndex = 0;  // 1st scenario is selected

  /*........................................................................
  Init random-number generator, & create a seed to be used for all random
  numbers from here on out
  ........................................................................*/
  TheWorld().seed() = engine::platform::RandomSeed();

  /*........................................................................
  Init the message display system
  ........................................................................*/
  if (!skirmish) {
    TheSession().Messages.Init(
        d_message_x + 1, d_message_y + 1, 8, MAX_MESSAGE_LENGTH, d_txt6_h,
        d_send_x + 1, d_send_y + 1, 1, 20, MAX_MESSAGE_LENGTH - 5, d_message_w);
    TheSession().Messages.Add_Edit(
        TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                    : TheSession().ColorIdx,
        kTextFont, kTextFlags, nullptr, '_', d_message_w);
  }

  /*........................................................................
  Init version number clipping system
  ........................................................................*/
  TheVersion().Init_Clipping();
  Load_Title_Page(true);
  ThePalettes().title_palette().Set();

  if (TheNetwork().modem_response().size() > 36) {
    TheNetwork().modem_response().resize(36);
  }

  if (!TheNetwork().modem_response().empty()) {
    TheSession().Messages.Add_Message(nullptr, 0,
                                      TheNetwork().modem_response().c_str(),
                                      PCOLOR_BROWN, kTextFont, kTextFlags, -1);
  }

  TheNetwork().modem_response().clear();

  /*
  ---------------------------- Processing loop -----------------------------
  */
  if (!skirmish) {
    TheNetwork().null_modem().Reset_Response_Time();  // clear response time
  }
  theirresponsetime = 10000;  // initialize to an invalid value
  timingtime = lastmsgtime = lastredrawtime = engine::platform::SystemTicks();

  bool retry_setup = true;
  while (retry_setup) {
    retry_setup = false;

    while (process) {

      if ((!skirmish) &&
          (!ok_button_added && gameoptions && kludge_timer.IsFinished())) {
        commands.Add(okbtn);
        ok_button_added = true;
        if (GameFileExists("SAVEGAME.NET")) {
          commands.Add(loadbtn);
        }
        display = std::max(display, REDRAW_BUTTONS);
      }

      /*
      ** Kludge to make sure we redraw the message input line when it loses
      * focus.
      ** If we dont do this then the cursor doesnt disappear.
      */
      if (!skirmish) {
        if (messages_have_focus) {
          if (name_edt.HasFocus()) {
            display = std::max(display, REDRAW_MESSAGE);
          }
        } else {
          if (!name_edt.HasFocus()) {
            display = std::max(display, REDRAW_MESSAGE);
            TheSession().Messages.Set_Edit_Focus();
          }
        }
      }

      /*
      ........................ Invoke game callback .........................
      */
      ServiceRealTime();

      /*
      ...................... Refresh display if needed ......................
      */
      if (display != REDRAW_NONE) {
        if (housebtn.IsDropped) {
          housebtn.Collapse();
          display = REDRAW_BACKGROUND;
        }
        game::TheMouse().Hide();

        /*
        .................. Redraw backgound & dialog box ...................
        */
        if (display >= REDRAW_BACKGROUND) {
          Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

          /*...............................................................
          Dialog & Field labels
          ...............................................................*/
          const TextPrinter label(
              view, {scheme, game::kTransparentBlack, kTextFont, kTextFlags});
          const TextPrinter heading = label.With(TPF_CENTER);
          const TextPrinter right_label = label.With(TPF_RIGHT);
          heading.Print(TXT_YOUR_NAME,
                        {d_name_x + (d_name_w / 2), d_name_y - d_txt6_h});
#ifdef OLDWAY
          heading.Print(TXT_SIDE_COLON,
                        {d_gdi_x + d_gdi_w, d_gdi_y - d_txt6_h});
#else
          heading.Print(TXT_SIDE_COLON,
                        {d_house_x + (d_house_w / 2), d_house_y - d_txt6_h});
#endif
          heading.Print(TXT_COLOR_COLON, {d_dialog_x + (d_dialog_w / 4 * 3),
                                          d_color_y - d_txt6_h});
          if (!skirmish) {
            heading.Print(TXT_PLAYERS, {d_playerlist_x + (d_playerlist_w / 2),
                                        d_playerlist_y - d_txt6_h});
          } else {
            label.Print(TXT_EASY, {difficulty.x(), difficulty.y() - 16});
            right_label.Print(TXT_HARD, {difficulty.x() + difficulty.width(),
                                         difficulty.y() - 16});
            heading.Print(TXT_NORMAL,
                          {difficulty.x() + (difficulty.width() / 2),
                           difficulty.y() - 16});
          }
          heading.Print(TXT_SCENARIOS,
                        {d_scenariolist_x + (d_scenariolist_w / 2),
                         d_scenariolist_y - d_txt6_h});
          right_label.Print(TXT_COUNT, {d_count_x - 2, d_count_y});
          right_label.Print(TXT_LEVEL, {d_level_x - 2, d_level_y});
          right_label.Print(TXT_CREDITS_COLON, {d_credits_x - 2, d_credits_y});
          right_label.Print(TXT_AI_PLAYERS_COLON,
                            {d_aiplayers_x - 4, d_aiplayers_y});
        }

        /*..................................................................
        Draw the color boxes
        ..................................................................*/
        if (display >= REDRAW_COLORS) {
          for (i = 0; i < MAX_MPLAYER_COLORS; i++) {
            const auto color = static_cast<PlayerColorType>(i);
            DrawColorBox(view,
                         base::Rect{base::At(cbox_x, i), d_color_y, d_color_w,
                                    d_color_h},
                         ThePalettes().color_remaps().at(color).Box,
                         color == TheSession().ColorIdx);
          }
        }

        /*..................................................................
        Draw the message system; erase old messages first
        ..................................................................*/
        if (display >= REDRAW_MESSAGE && !skirmish) {
          Draw_Box(view, d_message_x, d_message_y, d_message_w, d_message_h,
                   BOXSTYLE_BOX, true);
          Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h, BOXSTYLE_BOX,
                   true);
          TheSession().Messages.Draw(view);
        }

        //..................................................................
        // Update game parameter labels
        //..................................................................
        if (display >= REDRAW_PARMS) {
          absl::SNPrintF(staticcountbuff, sizeof(staticcountbuff), "%d",
                         TheSession().Options.UnitCount);
          staticcount.Set_Text(staticcountbuff);
          staticcount.DrawIfNeeded(view);
          //				Fancy_Text_Print("%d ", d_count_x +
          // d_count_w + 3 * 2, d_count_y, scheme, BLACK, kTpfText,
          // Session.Options.UnitCount);

          if (TheWorld().build_level() <= MPLAYER_BUILD_LEVEL_MAX) {
            absl::SNPrintF(staticlevelbuff, sizeof(staticlevelbuff), "%d ",
                           TheWorld().build_level());
          } else {
            absl::SNPrintF(staticlevelbuff, sizeof(staticlevelbuff), "**");
          }
          staticlevel.Set_Text(staticlevelbuff);
          staticlevel.DrawIfNeeded(view);
          //				Fancy_Text_Print(txt, d_level_x +
          // d_level_w + 3 * 2, d_level_y, scheme, BLACK, kTpfText);

          absl::SNPrintF(staticcreditsbuff, sizeof(staticcreditsbuff), "%d",
                         TheSession().Options.Credits);
          staticcredits.Set_Text(staticcreditsbuff);
          staticcredits.DrawIfNeeded(view);
          //				Fancy_Text_Print("%d", d_credits_x +
          // d_credits_w + 2 * 2, d_credits_y, scheme, BLACK, kTpfText,
          // Session.Options.Credits);

          absl::SNPrintF(staticaibuff, sizeof(staticaibuff), "%d",
                         TheSession().Options.AIPlayers);
          staticai.Set_Text(staticaibuff);
          staticai.DrawIfNeeded(view);
          //				Fancy_Text_Print("%d", d_aiplayers_x +
          // d_aiplayers_w + 2*2, d_aiplayers_y, scheme, BLACK,
          // kTpfText, Session.Options.AIPlayers);
        }

        /*
        .......................... Redraw buttons ..........................
        */
        if (display >= REDRAW_BUTTONS) {
          commands.FlagToRedraw();
          commands.DrawAll(view);
        }

        game::TheMouse().Show();
        display = REDRAW_NONE;
      }

      /*
      ........................... Get user input ............................
      */
      messages_have_focus = TheSession().Messages.Has_Edit_Focus();
      const bool droplist_is_dropped = housebtn.IsDropped;
      const engine::window::InputEvent input_event = commands.Input(view);
      input = input_event.key;

      /*
      ** Sort out the input focus between the name edit box and the message
      * system
      */
      if ((!skirmish) && messages_have_focus) {
        if (!name_edt.HasFocus()) {
          TheSession().Messages.Set_Edit_Focus();
        } else {
          messages_have_focus = false;
          display = REDRAW_MESSAGE;
        }
      }

      /*
      ** Redraw everything if the droplist collapsed
      */
      if (droplist_is_dropped && !housebtn.IsDropped) {
        display = REDRAW_BACKGROUND;
      }

      if ((input & KN_BUTTON) && housebtn.IsDropped) {
        housebtn.Collapse();
        display = REDRAW_BACKGROUND;
      }

      /*
      ---------------------------- Process input ----------------------------
      */
      // The player clicks on a color button.
      if (input_event.IsPress(engine::window::MouseButton::kLeft) &&
          (input_event.x > cbox_x[0] &&
           input_event.x < cbox_x[MAX_MPLAYER_COLORS - 1] + d_color_w &&
           input_event.y > d_color_y &&
           input_event.y < d_color_y + d_color_h)) {
        TheSession().PrefColor = static_cast<PlayerColorType>(
            (input_event.x - cbox_x[0]) / d_color_w);
        TheSession().ColorIdx = TheSession().PrefColor;
        display = std::max(display, REDRAW_COLORS);

        name_edt.Set_Color(&ThePalettes().color_remaps().at(
            TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                ? PCOLOR_REALLY_BLUE
                : TheSession().ColorIdx));
        name_edt.FlagToRedraw();
        TheSession().Messages.Set_Edit_Color(TheSession().ColorIdx ==
                                                     PCOLOR_DIALOG_BLUE
                                                 ? PCOLOR_REALLY_BLUE
                                                 : TheSession().ColorIdx);
        base::SafeCopy(TheSession().Handle, namebuf);
        transmit = true;
        changed = true;
        if (housebtn.IsDropped) {
          housebtn.Collapse();
          display = REDRAW_BACKGROUND;
        }
      }

      switch (static_cast<int>(input)) {
        /*------------------------------------------------------------------
        User edits the name field; retransmit new game options
        ------------------------------------------------------------------*/
        case engine::window::ButtonKey(kButtonName):
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          base::SafeCopy(TheSession().Handle, namebuf);
          transmit = true;
          changed = true;
          break;

#ifdef OLDWAY
        /*------------------------------------------------------------------
        House Buttons: set the player's desired House
        ------------------------------------------------------------------*/
        case engine::window::ButtonKey(kButtonGdi):
          TheSession().House = HOUSE_GOOD;
          gdibtn.Turn_On();
          nodbtn.Turn_Off();
          base::SafeCopy(TheSession().Handle, namebuf);
          transmit = true;
          break;

        case engine::window::ButtonKey(kButtonNod):
          TheSession().House = HOUSE_BAD;
          gdibtn.Turn_Off();
          nodbtn.Turn_On();
          base::SafeCopy(TheSession().Handle, namebuf);
          transmit = true;
          break;
#else
        case engine::window::ButtonKey(kButtonHouse):
          TheSession().House = static_cast<HousesType>(
              housebtn.Current_Index() + static_cast<int>(HOUSE_USSR));
          base::SafeCopy(TheSession().Handle, namebuf);
          display = REDRAW_BACKGROUND;
          transmit = true;
          break;
#endif

          /*------------------------------------------------------------------
          New Scenario selected.
          ------------------------------------------------------------------*/
          // All scenarios now allowable as downloads. ajw
        case engine::window::ButtonKey(kButtonScenariolist):
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          if (scenariolist.Current_Index() !=
              TheSession().Options.ScenarioIndex) {
            TheSession().Options.ScenarioIndex = scenariolist.Current_Index();
            base::SafeCopy(TheSession().Handle, namebuf);
            transmit = true;
          }
          break;

        /*------------------------------------------------------------------
        User adjusts max # units
        ------------------------------------------------------------------*/
        case engine::window::ButtonKey(kButtonCount):
          TheSession().Options.UnitCount =
              countgauge.Get_Value() +
              base::At(SessionClass::CountMin, TheSession().Options.Bases);
          display = std::max(display, REDRAW_PARMS);
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          transmit = true;
          break;

        /*------------------------------------------------------------------
        User adjusts build level
        ------------------------------------------------------------------*/
        case engine::window::ButtonKey(kButtonLevel):
          TheWorld().build_level() =
              std::min(levelgauge.Get_Value() + 1, MPLAYER_BUILD_LEVEL_MAX);
          display = std::max(display, REDRAW_PARMS);
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          transmit = true;
          break;

        /*------------------------------------------------------------------
        User adjusts max # units
        ------------------------------------------------------------------*/
        case engine::window::ButtonKey(kButtonCredits):
          TheSession().Options.Credits = creditsgauge.Get_Value();
          TheSession().Options.Credits =
              (TheSession().Options.Credits + 250) / 500 * 500;
          display = std::max(display, REDRAW_PARMS);
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          transmit = true;
          break;

        //..................................................................
        //	User adjusts # of AI players
        //..................................................................
        case engine::window::ButtonKey(kButtonAiplayers): {
          TheSession().Options.AIPlayers = aiplayersgauge.Get_Value();
          int humans = 2;  // Two humans.
          if (skirmish) {
            TheSession().Options.AIPlayers +=
                1;                           // Always one forced AI player.
            humans = 1;                      // One human.
                                             //						if
            //(Session.Options.AIPlayers == 0) {
            // Session.Options.AIPlayers = 1;
            // aiplayersgauge.Set_Value(0);
            //						}
          }
          if (TheSession().Options.AIPlayers + humans >=
              TheRules().MaxPlayers) {  // if it's pegged, max it out
            TheSession().Options.AIPlayers = TheRules().MaxPlayers - humans;
            aiplayersgauge.Set_Value(TheSession().Options.AIPlayers -
                                     (skirmish ? 1 : 0));
          }
          transmit = true;
          display = std::max(display, REDRAW_PARMS);

          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }

          break;
        }

        //------------------------------------------------------------------
        // Toggle-able options:
        // If 'Bases' gets toggled, we have to change the range of the
        // UnitCount slider.
        // Also, if Tiberium gets toggled, we have to set the flags
        // in SpecialFlags.
        //------------------------------------------------------------------
        case engine::window::ButtonKey(kButtonOptions):
          if (!skirmish &&
              (TheSpecialFlags().capture_the_flag != 0) !=
                  optionlist.Is_Checked(4) &&
              !TheSpecialFlags().capture_the_flag) {
            optionlist.Check_Item(0, true);
          }
          if ((TheSession().Options.Bases != 0) != optionlist.Is_Checked(0)) {
            TheSession().Options.Bases = optionlist.Is_Checked(0) ? 1 : 0;
            if (TheSession().Options.Bases) {
              TheSession().Options.UnitCount = static_cast<int>(
                  Rescale(static_cast<uint32_t>(TheSession().Options.UnitCount -
                                                SessionClass::CountMin[0]),
                          static_cast<uint32_t>(SessionClass::CountMax[0] -
                                                SessionClass::CountMin[0]),
                          static_cast<uint32_t>(SessionClass::CountMax[1] -
                                                SessionClass::CountMin[1])));
            } else {
              if (!skirmish) {
                optionlist.Check_Item(4, false);
              }
              TheSession().Options.UnitCount = static_cast<int>(
                  Rescale(static_cast<uint32_t>(TheSession().Options.UnitCount -
                                                SessionClass::CountMin[1]),
                          static_cast<uint32_t>(SessionClass::CountMax[1] -
                                                SessionClass::CountMin[1]),
                          static_cast<uint32_t>(SessionClass::CountMax[0] -
                                                SessionClass::CountMin[0])));
            }
            countgauge.Set_Maximum(
                base::At(SessionClass::CountMax, TheSession().Options.Bases) -
                base::At(SessionClass::CountMin, TheSession().Options.Bases));
            countgauge.Set_Value(
                TheSession().Options.UnitCount -
                base::At(SessionClass::CountMin, TheSession().Options.Bases));
          }
          TheSession().Options.Tiberium = optionlist.Is_Checked(1) ? 1 : 0;
          TheSpecialFlags().ore_grows =
              static_cast<unsigned>(TheSession().Options.Tiberium);
          TheRules().IsTGrowth = TheSession().Options.Tiberium != 0;
          TheSpecialFlags().ore_spreads =
              static_cast<unsigned>(TheSession().Options.Tiberium);
          TheRules().IsTSpread = TheSession().Options.Tiberium != 0;

          TheSession().Options.Goodies = optionlist.Is_Checked(2) ? 1 : 0;
          TheSpecialFlags().shadow_grows = optionlist.Is_Checked(3);
          if (!skirmish) {
            TheSpecialFlags().capture_the_flag = optionlist.Is_Checked(4);
          }

          transmit = true;
          display = std::max(display, REDRAW_PARMS);
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          break;

        /*------------------------------------------------------------------
        OK: exit loop with true status
        ------------------------------------------------------------------*/
        case engine::window::ButtonKey(kButtonLoad):
        case engine::window::ButtonKey(kButtonOk):
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          //
          // make sure we got a game options packet from the other player
          //
          if (gameoptions) {
            rc = 1;
            process = false;

            // force transmitting of game options packet one last time

            transmit = true;
            transmittime = 0;
          } else {
            WWMessageBox().Process(TXT_ONLY_ONE, TXT_OOPS, TXT_NONE);
            display = REDRAW_ALL;
          }
          if (input == engine::window::ButtonKey(kButtonLoad)) {
            load_game = true;
          }
          break;

        /*------------------------------------------------------------------
        CANCEL: send a SIGN_OFF, bail out with error code
        ------------------------------------------------------------------*/
        case KN_ESC:
        case engine::window::ButtonKey(kButtonCancel):
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
          process = false;
          rc = 0;
          break;

        /*------------------------------------------------------------------
        Default: manage the inter-player messages
        ------------------------------------------------------------------*/
        default:
          if (!skirmish) {
            if (TheSession().Messages.Manage()) {
              display = std::max(display, REDRAW_MESSAGE);
            }

            /*...............................................................
            Service keyboard input for any message being edited.
            ...............................................................*/
            i = TheSession().Messages.Input(input);

            /*...............................................................
            If 'Input' returned 1, it means refresh the message display; 2
            means redraw it. Rather than setting 'display', which would redraw
            all msgs, we only need to erase & redraw the edit box here (which
            also erases the cursor).
            ...............................................................*/
            if (i == 1 || i == 2) {
              game::TheMouse().Hide();
              Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h,
                       BOXSTYLE_BOX, true);
              TheSession().Messages.Draw(view);
              game::TheMouse().Show();
            } else if (i == 3 || i == 4) {
              /*...............................................................
              If 'input' returned 3, it means send the current message.
              ...............................................................*/
              base::FillBytes(base::ObjectBytes(SendPacket), 0,
                              sizeof(SendPacket));
              SendPacket.Command = SERIAL_MESSAGE;
              base::SafeCopy(SendPacket.Name, namebuf);
              SendPacket.ID = static_cast<unsigned char>(TheSession().ColorIdx);
              if (i == 3) {
                SendPacket.UpdateData<SerialPacketType::MessageData>(
                    [&](SerialPacketType::MessageData& d) {
                      base::SafeCopy(d.Message,
                                     TheSession().Messages.Get_Edit_Buf());
                    });
              } else {
                SendPacket.UpdateData<SerialPacketType::MessageData>(
                    [&](SerialPacketType::MessageData& d) {
                      base::SafeCopy(d.Message,
                                     TheSession().Messages.Get_Overflow_Buf());
                    });
                TheSession().Messages.Clear_Overflow_Buf();
              }

              /*..................................................................
              Send the message
              ..................................................................*/
              if (!skirmish) {
                TheNetwork().null_modem().Send_Message(
                    base::ObjectBytes(SendPacket), sizeof(SendPacket), 1);
                TheNetwork().null_modem().Service();
              }
              /*..................................................................
              Add the message to our own screen
              ..................................................................*/
              TheSession().Messages.Add_Message(
                  SendPacket.Name, SendPacket.ID,
                  SendPacket.data<SerialPacketType::MessageData>().Message,
                  TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                      ? PCOLOR_REALLY_BLUE
                      : TheSession().ColorIdx,
                  kTextFont, kTextFlags, -1);
              TheSession().Messages.Add_Edit(
                  TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                      ? PCOLOR_REALLY_BLUE
                      : TheSession().ColorIdx,
                  kTextFont, kTextFlags, nullptr, '_', d_message_w);

              display = std::max(display, REDRAW_MESSAGE);
            } /* end of send message */
          }
          break;
      }

      /*---------------------------------------------------------------------
      Detect editing of the name buffer, transmit new values to players
      ---------------------------------------------------------------------*/
      if (std::string_view(namebuf) != TheSession().Handle) {
        base::SafeCopy(TheSession().Handle, namebuf);
        transmit = true;
        changed = true;
      }

      /*---------------------------------------------------------------------
      If our Transmit flag is set, we need to send out a game option packet.
      This message requires an ACK.  The first time through the loop, transmit
      should be set, so we send out our default options; we'll then send
      any changes we make to the defaults.
      ---------------------------------------------------------------------*/
      if (skirmish) {
        transmit = false;
      }

      if (transmit && engine::platform::SystemTicks() - transmittime >
                          PACKET_RETRANS_TIME) {
        base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
        SendPacket.Command = SERIAL_GAME_OPTIONS;
        base::SafeCopy(SendPacket.Name, namebuf);
        SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
            [&](SerialPacketType::ScenarioInfoData& d) {
              d.CheatCheck = TheRules().rule_ini().UniqueId();
              d.MinVersion = VersionClass::Min_Version();
              d.MaxVersion = VersionClass::Max_Version();
              d.House = TheSession().House;
              d.Color = TheSession().ColorIdx;
              d.Credits = TheSession().Options.Credits;
              d.IsBases = static_cast<unsigned int>(TheSession().Options.Bases);
              d.IsTiberium =
                  static_cast<unsigned int>(TheSession().Options.Tiberium);
              d.IsGoodies =
                  static_cast<unsigned int>(TheSession().Options.Goodies);
              d.AIPlayers =
                  static_cast<unsigned char>(TheSession().Options.AIPlayers);
              d.BuildLevel =
                  static_cast<unsigned char>(TheWorld().build_level());
              d.UnitCount =
                  static_cast<unsigned char>(TheSession().Options.UnitCount);
              d.Seed = TheWorld().seed();
              d.Special = TheSpecialFlags();
              d.GameSpeed = TheOptions().GameSpeed;
            });
        SendPacket.ID = static_cast<unsigned char>(TheSession().ModemType);

        /*
        ** Set up the scenario info so the remote player can match the scenario
        * on his machine
        ** or request a download if it doesnt exist
        */
        SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
            [&](SerialPacketType::ScenarioInfoData& d) {
              base::SafeCopy(
                  d.Scenario,
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Description());
              d.FileLength = static_cast<unsigned int>(GameFileSize(
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Filename()));
            });

        SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
            [&](SerialPacketType::ScenarioInfoData& d) {
              base::SafeCopy(
                  d.ShortFileName,
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Filename());
              base::SafeCopy(
                  d.FileDigest,
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Digest());
              d.OfficialScenario =
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Official();
            });
        TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                               sizeof(SendPacket), 1);

        transmittime = engine::platform::SystemTicks();
        transmit = false;

        //..................................................................
        // Keep the player list up to date
        //..................................................................
        if (playerlist.Count()) {
#ifdef OLDWAY
          if (TheSession().House == HOUSE_GOOD) {
            absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                           TextString(TXT_ALLIES));
          } else {
            absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                           TextString(TXT_SOVIET));
          }
#else   // OLDWAY
          absl::SNPrintF(
              item, sizeof(item), "%s\t%s", namebuf,
              TextString(HouseTypeClass::As_Reference(TheSession().House)
                             .Full_Name()));
#endif  // OLDWAY
          playerlist.Set_Item(0, item);
          base::At(playerlist.Colors, 0) = &ThePalettes().color_remaps().at(
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx);
          playerlist.FlagToRedraw();
        }

        //..................................................................
        // Play a little sound effect
        //..................................................................
        PlaySoundEffect(VOC_OPTIONS_CHANGED);
      }

      //
      // send a timing packet if enough time has gone by.
      //
      if (!skirmish && engine::platform::SystemTicks() - timingtime >
                           PACKET_TIMING_TIMEOUT) {
        base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
        SendPacket.Command = SERIAL_TIMING;
        SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
            [&](SerialPacketType::ScenarioInfoData& d) {
              d.ResponseTime = TheNetwork().null_modem().Response_Time();
            });
        SendPacket.ID = static_cast<unsigned char>(TheSession().ModemType);

        TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                               sizeof(SendPacket), 0);
        timingtime = engine::platform::SystemTicks();
      }

      /*---------------------------------------------------------------------
      Check for an incoming message
      ---------------------------------------------------------------------*/
      if (!skirmish && TheNetwork().null_modem().Get_Message(
                           base::ObjectBytes(ReceivePacket), &packetlen) > 0) {
        lastmsgtime = engine::platform::SystemTicks();
        msg_timeout = 600;  // reset timeout value to 10 seconds
                            // (only the 1st time through is 20 seconds)

        // are we getting our own packets back??

        if (ReceivePacket.Command >= SERIAL_CONNECT &&
            ReceivePacket.Command < SERIAL_LAST_COMMAND &&
            ReceivePacket.Command != SERIAL_MESSAGE &&
            ReceivePacket.ID ==
                static_cast<unsigned char>(TheSession().ModemType)) {
          WWMessageBox().Process(TXT_SYSTEM_NOT_RESPONDING);

          // to skip the other system not responding msg
          lastmsgtime = engine::platform::SystemTicks();

          process = false;
          rc = 0;

          // say we did receive sign off to keep from sending one
          recsignedoff = true;
          break;
        }

        const auto event_type = base::ReadUnaligned<EventClass::EventType>(
            base::ObjectBytes(ReceivePacket));
        if (event_type <= EventClass::FRAMEINFO) {
          if (engine::platform::SystemTicks() - lastredrawtime >
              PACKET_REDRAW_TIME) {
            lastredrawtime = engine::platform::SystemTicks();
            display = std::max(display, REDRAW_MESSAGE);
          }
        } else {
          switch (ReceivePacket.Command) {
            /*..................................................................
            Sign-off: Give the other machine time to receive my ACK, display a
            message, and exit.
            ..................................................................*/
            case SERIAL_SIGN_OFF:
              starttime = engine::platform::SystemTicks();
              while (engine::platform::SystemTicks() - starttime < 60) {
                TheNetwork().null_modem().Service();
              }
              WWMessageBox().Process(TXT_USER_SIGNED_OFF);

              // to skip the other system not responding msg
              lastmsgtime = engine::platform::SystemTicks();

              process = false;
              rc = 0;
              recsignedoff = true;
              break;

            /*..................................................................
            Game Options:  Store the other machine's name, color & house;
            If they've picked the same color as myself, re-transmit my settings
            to force him to choose a different color.  (Com_Show_Scenario_Dialog
            is responsible for ensuring the colors are different.)
            ..................................................................*/
            case SERIAL_GAME_OPTIONS:
              gameoptions = true;
              kludge_timer.Set(static_cast<int64_t>(2) * 60);
              base::SafeCopy(TheirName, ReceivePacket.Name);
              TheirColor =
                  ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                      .Color;
              TheirHouse =
                  ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                      .House;
              transmit = true;

              display = std::max(display, REDRAW_MESSAGE);

              //.........................................................
              // "Clip" the other system's version range to our own
              // ........................................................
              version = TheVersion().Clip_Version(
                  ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                      .MinVersion,
                  ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                      .MaxVersion);
              // ........................................................
              // If the greatest-common-version comes back 0, the other
              // system's range is too low for ours
              // ........................................................
              if (version == 0) {
                WWMessageBox().Process(TXT_DESTGAME_OUTDATED);

                // to skip the other system not responding msg
                lastmsgtime = engine::platform::SystemTicks();

                process = false;
                rc = 0;
              } else if (version == 0xffffffff) {
                // ........................................................
                // If the greatest-common-version comes back 0xffffffff,
                // the other system's range is too high for ours
                // ........................................................
                WWMessageBox().Process(TXT_YOURGAME_OUTDATED);

                // to skip the other system not responding msg
                lastmsgtime = engine::platform::SystemTicks();

                process = false;
                rc = 0;
              } else {
                if (ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                        .CheatCheck != TheRules().rule_ini().UniqueId()) {
                  WWMessageBox().Process(TXT_MISMATCH);

                  // to skip the other system not responding msg
                  lastmsgtime = engine::platform::SystemTicks();

                  process = false;
                  rc = 0;

                } else {
                  // ........................................................
                  // Otherwise, 'version' is the highest version we have in
                  // common; look up the protocol that goes with this version.
                  // ........................................................
                  TheSession().CommProtocol =
                      VersionClass::Version_Protocol(version);
                }
              }
              /*.........................................................
              If this is the first game-options packet we've received,
              init the game & player lists
              .........................................................*/
              if (playerlist.Count() == 0) {
                //......................................................
                // Add two strings to the player list
                //......................................................
                playerlist.Add_Item("", &ThePalettes().color_remaps().at(
                                            TheSession().ColorIdx));
                playerlist.Add_Item(
                    "", &ThePalettes().color_remaps().at(TheirColor));
              }

              //.........................................................
              // Ensure the player list has the latest, greatest copy of
              // our names & colors.  Do this every time we receive an
              // options packet.
              //.........................................................
#ifdef OLDWAY
              if (TheSession().House == HOUSE_GOOD) {
                absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                               TextString(TXT_ALLIES));
              } else {
                absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                               TextString(TXT_SOVIET));
              }
#else   // OLDWAY
              absl::SNPrintF(
                  item, sizeof(item), "%s\t%s", namebuf,
                  TextString(HouseTypeClass::As_Reference(TheSession().House)
                                 .Full_Name()));
#endif  // OLDWAY
              playerlist.Set_Item(0, item);
              base::At(playerlist.Colors, 0) = &ThePalettes().color_remaps().at(
                  TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                      ? PCOLOR_REALLY_BLUE
                      : TheSession().ColorIdx);

#ifdef OLDWAY
              if (TheirHouse == HOUSE_GOOD) {
                absl::SNPrintF(item, sizeof(item), "%s\t%s", TheirName,
                               TextString(TXT_ALLIES));
              } else {
                absl::SNPrintF(item, sizeof(item), "%s\t%s", TheirName,
                               TextString(TXT_SOVIET));
              }
#else   // OLDWAY
              absl::SNPrintF(
                  item, sizeof(item), "%s\t%s", TheirName,
                  TextString(
                      HouseTypeClass::As_Reference(TheirHouse).Full_Name()));
#endif  // OLDWAY
              playerlist.Set_Item(1, item);
              base::At(playerlist.Colors, 1) = &ThePalettes().color_remaps().at(
                  TheirColor == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                   : TheirColor);

              playerlist.FlagToRedraw();

              //.........................................................
              // Play a little sound effect
              //.........................................................
              PlaySoundEffect(VOC_OPTIONS_CHANGED);

              break;

            /*..................................................................
            Incoming message: add to our list
            ..................................................................*/
            case SERIAL_MESSAGE:
              TheSession().Messages.Add_Message(
                  ReceivePacket.Name,
                  static_cast<int>(
                      static_cast<PlayerColorType>(ReceivePacket.ID) ==
                              PCOLOR_DIALOG_BLUE
                          ? PCOLOR_REALLY_BLUE
                          : static_cast<PlayerColorType>(ReceivePacket.ID)),
                  ReceivePacket.data<SerialPacketType::MessageData>().Message,
                  static_cast<PlayerColorType>(ReceivePacket.ID) ==
                          PCOLOR_DIALOG_BLUE
                      ? PCOLOR_REALLY_BLUE
                      : static_cast<PlayerColorType>(ReceivePacket.ID),
                  kTextFont, kTextFlags, -1);

              PlaySoundEffect(VOC_INCOMING_MESSAGE);
              display = std::max(display, REDRAW_MESSAGE);

              break;

            //
            // get their response time
            //
            case SERIAL_TIMING:
              theirresponsetime =
                  ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                      .ResponseTime;

              if (!gameoptions) {
                // retransmit of game options packet again
                transmit = true;
              }
              break;

            //
            // print msg waiting for opponent
            //
            case SERIAL_SCORE_SCREEN:
              display = std::max(display, REDRAW_MESSAGE);
              break;

            case SerialCommandType::SERIAL_CONNECT:
            case SerialCommandType::SERIAL_GO:
            case SerialCommandType::SERIAL_LOADGAME:
            case SerialCommandType::SERIAL_LAST_COMMAND:
            case SerialCommandType::SERIAL_REQ_SCENARIO:
            case SerialCommandType::SERIAL_FILE_INFO:
            case SerialCommandType::SERIAL_FILE_CHUNK:
            case SerialCommandType::SERIAL_READY_TO_GO:
            case SerialCommandType::SERIAL_NO_SCENARIO:
            default:
              break;
          }
        }
      }

      // if we haven't received a msg for 10 seconds exit

      if (!skirmish &&
          engine::platform::SystemTicks() - lastmsgtime > msg_timeout) {
        WWMessageBox().Process(TXT_SYSTEM_NOT_RESPONDING);
        process = false;
        rc = 0;

        // say we did receive sign off to keep from sending one
        recsignedoff = true;
      }

      /*---------------------------------------------------------------------
      Service the connection
      ---------------------------------------------------------------------*/
      if (!skirmish) {
        TheNetwork().null_modem().Service();
      }
    }

    /*------------------------------------------------------------------------
    Prepare to load the scenario
    ------------------------------------------------------------------------*/
    if (rc) {
      TheSession().NumPlayers = skirmish ? 1 : 2;

      TheScenario().Scenario = TheSession().Options.ScenarioIndex;
      base::SafeCopy(TheScenario().ScenarioName,
                     TheSession()
                         .Scenarios.at(TheSession().Options.ScenarioIndex)
                         ->Get_Filename());

      /*.....................................................................
      Add both players to the Players vector; the local system is always
      index 0.
      .....................................................................*/
      auto* const me = TheSession().Players.Add(std::make_unique<PlayerNode>());
      base::SafeCopy(me->Name, namebuf);
      me->House = TheSession().House;
      me->Color = TheSession().ColorIdx;
      me->ProcessTime = -1;

      /*
      **	Fetch the difficulty setting when in skirmish mode.
      */
      if (skirmish) {
        const int diff =
            difficulty.Get_Value() * (TheRules().IsFineDifficulty ? 1 : 2);
        switch (diff) {
          case 0:
            TheScenario().CDifficulty = DifficultyLevel::kHard;
            TheScenario().Difficulty = DifficultyLevel::kEasy;
            break;

          case 1:
            TheScenario().CDifficulty = DifficultyLevel::kHard;
            TheScenario().Difficulty = DifficultyLevel::kNormal;
            break;

          case 2:
            TheScenario().CDifficulty = DifficultyLevel::kNormal;
            TheScenario().Difficulty = DifficultyLevel::kNormal;
            break;

          case 3:
            TheScenario().CDifficulty = DifficultyLevel::kEasy;
            TheScenario().Difficulty = DifficultyLevel::kNormal;
            break;

          case 4:
            TheScenario().CDifficulty = DifficultyLevel::kEasy;
            TheScenario().Difficulty = DifficultyLevel::kHard;
            break;
          default:
            break;
        }
      } else {
        TheScenario().CDifficulty = DifficultyLevel::kNormal;
        TheScenario().Difficulty = DifficultyLevel::kNormal;
      }

      if (!skirmish) {
        auto* const them =
            TheSession().Players.Add(std::make_unique<PlayerNode>());

        /* If the names of the players are the same then we MUST force them
         * be be unique. This is necessary to prevent a crash after loading
         * a modem save game.
         */
        if (std::string_view(TheirName) == namebuf) {
          if (std::string_view(TheirName).size() == MPLAYER_NAME_MAX - 1) {
            TheirName[MPLAYER_NAME_MAX - 1] = '\0';
          } else {
            base::SafeAppend(TheirName, "2");
          }
        }

        base::SafeCopy(them->Name, TheirName);
        them->House = TheirHouse;
        them->Color = TheirColor;
        them->ProcessTime = -1;
      }

      /*.....................................................................
      Send all players a GO packet.
      .....................................................................*/
      base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
      if (load_game) {
        SendPacket.Command = SERIAL_LOADGAME;
      } else {
        SendPacket.Command = SERIAL_GO;
      }

      if (!skirmish) {
        SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
            [&](SerialPacketType::ScenarioInfoData& d) {
              d.ResponseTime = TheNetwork().null_modem().Response_Time();
            });
        if (theirresponsetime != 10000) {
          SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
              [&](SerialPacketType::ScenarioInfoData& d) {
                d.ResponseTime = std::max(d.ResponseTime, theirresponsetime);
              });
        }
      }

      //
      // calculated one way delay for a packet and overall delay to execute
      // a packet
      //
      if (!skirmish) {
        if (TheSession().CommProtocol == COMM_PROTOCOL_MULTI_E_COMP) {
          TheSession().MaxAhead = static_cast<int>(std::max<int64_t>(
              ((SendPacket.data<SerialPacketType::ScenarioInfoData>()
                    .ResponseTime /
                8) +
               (TheSession().FrameSendRate - 1)) /
                  TheSession().FrameSendRate * TheSession().FrameSendRate,
              TheSession().FrameSendRate * 2));
        } else {
          TheSession().MaxAhead =
              std::max(SendPacket.data<SerialPacketType::ScenarioInfoData>()
                               .ResponseTime /
                           8,
                       MODEM_MIN_MAX_AHEAD);
        }
      }
      SendPacket.ID = static_cast<unsigned char>(TheSession().ModemType);

      if (!skirmish) {
        TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                               sizeof(SendPacket), 1);
        starttime = engine::platform::SystemTicks();
        while ((TheNetwork().null_modem().Num_Send() &&
                engine::platform::SystemTicks() - starttime <
                    PACKET_SENDING_TIMEOUT) ||
               engine::platform::SystemTicks() - starttime < 60) {
          TheNetwork().null_modem().Service();
        }

        /*
        ** Wait for the go response. This will be either a 'GO' reply, a
        ** request for the scenario to be sent or a reply to say that the
        * scenario
        ** cant be played.
        */
        DLOG(INFO) << "About to wait for 'GO' response.";
        do {
          TheNetwork().null_modem().Service();

          if (TheNetwork().null_modem().Get_Message(
                  base::ObjectBytes(ReceivePacket), &packetlen) > 0) {
            if (ReceivePacket.Command == SERIAL_READY_TO_GO) {
              if (TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Official() &&
                  (!Force_Scenario_Available(TheScenario().ScenarioName))) {
                EmergencyExit(EXIT_FAILURE);
              }

              break;
            }

            if (ReceivePacket.Command == SERIAL_NO_SCENARIO) {
              WWMessageBox().Process(TXT_NO_EXPANSION_SCENARIO, TXT_CANCEL);
              /*
              ** We have to recover from this somehow so restart the session.
              */
              process = true;
              display = REDRAW_ALL;
              lastmsgtime = engine::platform::SystemTicks();
              retry_setup = true;
              break;
            }

            if (ReceivePacket.Command == SERIAL_REQ_SCENARIO) {
              DLOG(INFO) << "About to call 'Send_Remote_File'.";

              if (TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Official() &&
                  (!Force_Scenario_Available(TheScenario().ScenarioName))) {
                EmergencyExit(EXIT_FAILURE);
              }

              Send_Remote_File(TheScenario().ScenarioName, 0);

              break;
            }
          }

        } while (!game::TheKeyboard().Peek() && !retry_setup);

        // clear queue to keep from doing any resends
        TheNetwork().null_modem().Init_Send_Queue();
      }

      if (retry_setup) {
        continue;
      }

    } else {
      if ((!recsignedoff) && (!skirmish)) {
        /*.....................................................................
        Broadcast my sign-off over my network
        .....................................................................*/
        base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
        SendPacket.Command = SERIAL_SIGN_OFF;
        SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
            [&](SerialPacketType::ScenarioInfoData& d) {
              d.Color = TheSession().ColorIdx;  // use Color for ID
            });
        SendPacket.ID = static_cast<unsigned char>(TheSession().ModemType);
        TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                               sizeof(SendPacket), 1);

        starttime = engine::platform::SystemTicks();
        while ((TheNetwork().null_modem().Num_Send() &&
                engine::platform::SystemTicks() - starttime <
                    PACKET_CANCEL_TIMEOUT) ||
               engine::platform::SystemTicks() - starttime < 60) {
          if ((TheNetwork().null_modem().Get_Message(
                   base::ObjectBytes(ReceivePacket), &packetlen) > 0) &&
              (ReceivePacket.Command == SERIAL_SIGN_OFF &&
               ReceivePacket.ID ==
                   static_cast<unsigned char>(TheSession().ModemType)))
          // are we getting our own packets back??

          {
            // exit while
            break;
          }

          TheNetwork().null_modem().Service();
        }
      }

      if (!skirmish) {
        Shutdown_Modem();
      }
    }
  }

  /*------------------------------------------------------------------------
  Clear all lists
  ------------------------------------------------------------------------*/
  while (scenariolist.Count()) {
    scenariolist.Remove_Item(scenariolist.Get_Item(0));
  }

  /*------------------------------------------------------------------------
  Clean up the list boxes
  ------------------------------------------------------------------------*/
  playerlist.Clear();

  /*------------------------------------------------------------------------
  Remove the chat edit box
  ------------------------------------------------------------------------*/
  TheSession().Messages.Remove_Edit();

  /*------------------------------------------------------------------------
  Restore screen
  ------------------------------------------------------------------------*/
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  /*------------------------------------------------------------------------
  Save any changes made to our options
  ------------------------------------------------------------------------*/
  if (changed) {
    TheSession().Write_MultiPlayer_Settings();
  }

  if (load_game && !skirmish) {
    if (!Load_Game(-1)) {
      WWMessageBox().Process(TXT_ERROR_LOADING_GAME);
      rc = 0;
    }
    game::TheGameClock().Advance();
  }

  return rc;
}

/***********************************************************************************************
 * Find_Local_Scenario -- finds the file name of the scenario with matching
 *attributes         *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    ptr to Scenario description * ptr to Scenario filename to fix up *
 *           length of file for trivial rejection of scenario files * ptr to
 *digest. Digests must match.                                                *
 *                                                                                             *
 *                                                                                             *
 * OUTPUT:   true if scenario is available locally *
 *                                                                                             *
 * WARNINGS: We need to reject files that don't match exactly because scenarios
 *with the same  * description can exist on both machines but have different
 *contents. For example   * there will be lots of scenarios called 'my map' and
 *'crap' and 'aaaaaa'.          *
 *                                                                                             *
 * HISTORY: * 8/23/96 12:36PM ST : Created *
 *=============================================================================================*/
bool Find_Local_Scenario(const char* description, std::span<char> filename,
                         unsigned int length, const char* digest,
                         bool official) {
  // FILE *fp;
  // fp = fopen("findscen.txt","wt");
  // debugprint("looking for local scenario: description = %s, name=%s,
  // length=%d, digest=%s, official=%d\n", description, filename, length,
  // digest, official);

  std::string digest_buffer;
  /*
  ** Scan through the scenario list looking for scenarios with matching
  *descriptions.
  */
  for (int index = 0; index < TheSession().Scenarios.Count(); index++) {
    // debugprint( "Checking against scenario: %s\n",
    // Session.Scenarios[index]->Description());
    if (std::string_view(TheSession().Scenarios.at(index)->Description()) ==
        description) {
      // debugprint("found matching description.\n");
      /*
      ** Possible rejection on the basis of availability and size; opening the
      ** file once answers both.
      */
      if (const auto file =
              OpenGameFile(TheSession().Scenarios.at(index)->Get_Filename());
          file && std::cmp_equal(file->Size(), length)) {
        // debugprint("length matches.\n");
        /*
        ** We don't know the digest for 'official' scenarios so assume its
        *correct
        */
        if (!official) {
          // debugprint("!official.\n");
          /*
          ** Possible rejection on the basis of digest
          */
          engine::file::IniFile ini;
          ini.Load(*file);
          digest_buffer =
              ini.GetString("Digest", "1", "No digest here mate. Nope.");
        }
        // debugprint("digest = %s, digest_buffer = %s.\n", digest,
        // digest_buffer);
        // But don't know why this happens.
        // Because of autodownload?
        /*
        ** If this is an aftermath scenario then ignore the digest and return
        *success.
        */
        if (IsMissionAftermath(
                TheSession().Scenarios.at(index)->Get_Filename())) {
          // debugprint("a 1match!\n");
          base::SafeCopy(
              std::span(filename).first(engine::platform::kMaxFname +
                                        engine::platform::kMaxExt + 1),
              TheSession().Scenarios.at(index)->Get_Filename());
          return true;
        }

        /*
        ** This must be the same scenario. Copy the name and return true.
        */
        if (official || (std::string_view(digest) == digest_buffer)) {
          // debugprint("a match!\n");
          base::SafeCopy(
              std::span(filename).first(engine::platform::kMaxFname +
                                        engine::platform::kMaxExt + 1),
              TheSession().Scenarios.at(index)->Get_Filename());
          return true;
        }
      }

      //			else
      //				debugprint("file not available '%s'.\n",
      // Session.Scenarios[index]->Get_Filename());
    }
  }
  // debugprint("failed match.\n");
  /*
  ** Couldnt find the scenario locally. Return failure.
  */
  return false;
}

/***********************************************************************************************
 * Com_Show_Scenario_Dialog -- Serial game scenario selection dialog
 **
 *                                                                         						  *
 * The 'Players' vector is filled in by this routine, when the game starts; this
 ** is for the Assign_Houses routine, which expects this vector to contain all
 ** players' names & houses & colors.  Other than that, the Players vector,
 *Games					  * vector, and Chat vector aren't used
 *at all by this routine.  The Game & Players				  * list
 *boxes are filled in manually in the processing loop.
 **
 *                                                                         						  *
 *    ┌────────────────────────────────────────────────────────────┐ * │ Serial
 *Game                         │                       	  * │ │ * │ Your Name:
 *__________                    │ * │                       House: [GDI] [NOD]
 *│									  * │
 *Desired Color: [ ][ ][ ][ ]                  │
 ** │                                                            │ * │ Opponent:
 *Name                         │                    	 	  * │ Scenario:
 *Description                  │
 ** │                      Credits: xxxx                         │
 ** │                        Bases: ON                           │ * │ Crates:
 *ON                           │                   	 	  * │ Tiberium:
 *ON                           │                   	 	  * │ Ghosts: ON
 *│                   	 	  * │ │                   	 	  * │
 *[Cancel]                           │                    	 	  * │ │
 ** │   ┌────────────────────────────────────────────────────┐   │ * │   │ │   │
 ** │   │                                                    │   │ * │
 *└────────────────────────────────────────────────────┘   │ * │ [Send Message]
 *│                   	 	  *
 *    └────────────────────────────────────────────────────────────┘ *
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * true = success, false = cancel
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
int Com_Show_Scenario_Dialog() {
  PixelView& view = TheScreen().visible_view();

  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  const int d_dialog_w = 640;                             // dialog width
  const int d_dialog_h = 400;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (400 - d_dialog_h) / 2;          // dialog y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_txt6_h = 12 + 1;  // ht of 6-pt text
  const int d_margin1 = 10;     // margin width/height
  const int d_margin2 = 4;      // margin width/height

  const int d_name_w = 140;
  const int d_name_h = 18;
  const int d_name_x = d_dialog_x + (d_dialog_w / 4) - (d_name_w / 2);
  const int d_name_y = d_dialog_y + d_margin1 + d_margin2 + d_txt6_h + 2;

#ifdef OLDWAY
  int d_gdi_w = 80;
  int d_gdi_h = 18;
  int d_gdi_x = d_dialog_cx - d_gdi_w;
  int d_gdi_y = d_name_y;

  int d_nod_w = 80;
  int d_nod_h = 18;
  int d_nod_x = d_dialog_cx;
  int d_nod_y = d_name_y;

#else  // OLDWAY

  const int d_house_w = 120;
  const int d_house_h = 8 * 10;
  const int d_house_x = d_dialog_cx - (d_house_w / 2);
  const int d_house_y = d_name_y;

#endif  // OLDWAY

  const int d_color_w = 20;
  const int d_color_h = 18;
  const int d_color_x = d_dialog_x + (d_dialog_w / 4 * 3) - (d_color_w * 3);
  const int d_color_y = d_name_y;

  const int d_scenario_y = d_name_y + d_name_h + d_margin2;

  const int d_gamelist_w = 320;
  const int d_gamelist_h = (6 * 12) + 6;  // 6 rows high
  const int d_gamelist_x = d_dialog_x + d_margin1 + 20;
  const int d_gamelist_y =
      d_scenario_y + d_txt6_h + d_margin2 + d_txt6_h + d_margin2;

  // BG	int d_playerlist_w = 112 * 2;
  const int d_playerlist_w = 236;
  const int d_playerlist_h = (6 * 12) + 6;  // 6 rows high
  const int d_playerlist_x =
      d_dialog_x + d_dialog_w - d_margin1 - d_margin1 - d_playerlist_w - 10;
  const int d_playerlist_y = d_gamelist_y;

  const int d_count_w = 50;
  const int d_count_h = d_txt6_h;
  const int d_count_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_count_y =
      d_gamelist_y + d_gamelist_h + (d_margin1 * 2) - d_margin2;

  const int d_level_w = 50;
  const int d_level_h = d_txt6_h;
  const int d_level_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_level_y = d_count_y + d_count_h;

  const int d_credits_w = 50;
  const int d_credits_h = d_txt6_h;
  const int d_credits_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_credits_y = d_level_y + d_level_h;

  const int d_aiplayers_w = 50;
  const int d_aiplayers_h = d_txt6_h;
  const int d_aiplayers_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_aiplayers_y = d_credits_y + d_credits_h;

  const int d_options_w = 224;
  const int d_options_h = (5 * 12) + 8;
  const int d_options_x = d_playerlist_x;
  const int d_options_y =
      d_playerlist_y + d_playerlist_h + d_margin1 - d_margin2;

  const int d_message_w = d_dialog_w - (d_margin1 * 2) - 40;
  const int d_message_h = (7 * d_txt6_h) + 6;  // 7 rows high
  const int d_message_x = d_gamelist_x;        // d_dialog_x + d_margin1 + 20;
  const int d_message_y =
      d_options_y + d_options_h + d_margin2 /*KO + d_margin1*/;

  const int d_send_w = d_message_w;
  const int d_send_h = 18;
  const int d_send_x = d_message_x;
  const int d_send_y = d_message_y + d_message_h;

  const int d_cancel_w = 90;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_send_y + d_send_h /*KO + d_margin2*/;

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonName = 100;
#ifdef OLDWAY
  constexpr int kButtonGdi = 101;
  constexpr int kButtonNod = 102;
  constexpr int kButtonGamelist = 103;
#else   // OLDWAY
  constexpr int kButtonHouse = 101;
  constexpr int kButtonGamelist = 102;
#endif  // OLDWAY
  constexpr int kButtonPlayerlist = kButtonGamelist + 1;
  constexpr int kButtonCancel = kButtonPlayerlist + 1;
  constexpr int kButtonCount = kButtonCancel + 1;
  constexpr int kButtonLevel = kButtonCount + 1;
  constexpr int kButtonCredits = kButtonLevel + 1;
  constexpr int kButtonAiPlayers = kButtonCredits + 1;
  constexpr int kButtonOptions = kButtonAiPlayers + 1;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_PARMS = 1,
    REDRAW_MESSAGE = 2,
    REDRAW_COLORS = 3,
    REDRAW_BUTTONS = 4,
    REDRAW_BACKGROUND = 5,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level
  const int cbox_x[] = {d_color_x,
                        d_color_x + d_color_w,
                        d_color_x + (d_color_w * 2),
                        d_color_x + (d_color_w * 3),
                        d_color_x + (d_color_w * 4),
                        d_color_x + (d_color_w * 5),
                        d_color_x + (d_color_w * 6),
                        d_color_x + (d_color_w * 7)};

  char namebuf[MPLAYER_NAME_MAX] = {0};  // buffer for player's name
  // BG	const int playertabs[] = {77};				// tabs for
  // player list box
  const int playertabs[] = {71 * 2};    // tabs for player list box
  const int optiontabs[] = {8};         // tabs for options list box
  bool transmit = false;                // 1 = re-transmit new game options
  bool first = false;                   // 1 = no packets received yet
  bool parms_received = false;          // 1 = game options received
  bool changed = false;                 // 1 = user has changed an option

  int rc = 0;
  int recsignedoff = 0;
  int i = 0;
  uint32_t version = 0;
  char txt[80];
  int64_t starttime = 0;
  int64_t timingtime = 0;
  int64_t lastmsgtime = 0;
  int64_t lastredrawtime = 0;
  int64_t transmittime = 0;
  int packetlen = 0;
  bool oppscorescreen = false;
  // event ptr
  int64_t msg_timeout = 1200;  // init to 20 seconds
  bool load_game = false;            // 1 = load saved game
  char item[MPLAYER_NAME_MAX + 64];  // for filling in lists
  const char* p = nullptr;
  RemapControlType* scheme = Get_Color_Scheme();
  TheSession().Options.ScenarioDescription[0] =
      0;  // Flag that we dont know the scenario name yet
  bool messages_have_focus = true;
  bool ready_packet_was_sent = false;

  /*........................................................................
  Buttons
  ........................................................................*/
  game::GadgetList commands;  // button list

  EditClass name_edt(kButtonName, namebuf, MPLAYER_NAME_MAX, kTextFont,
                     kTextFlags, base::Point{d_name_x, d_name_y}, d_name_w,
                     d_name_h, EditClass::kAlphanumeric);
#ifdef OLDWAY
  TextButtonClass gdibtn(kButtonGdi, TXT_ALLIES, kButtonFont, kButtonFlags,
                         base::Point{d_gdi_x, d_gdi_y}, d_gdi_w, d_gdi_h);
  TextButtonClass nodbtn(kButtonNod, TXT_SOVIET, kButtonFont, kButtonFlags,
                         base::Point{d_nod_x, d_nod_y}, d_nod_w, d_nod_h);
#else   // OLDWAY
  char housetext[25] = "";
  DropListClass housebtn(kButtonHouse, housetext, sizeof(housetext), kTextFont,
                         kTextFlags,
                         base::Rect{d_house_x, d_house_y, d_house_w, d_house_h},
                         MixArchive::RetrieveData("BTN-UP.SHP"),
                         MixArchive::RetrieveData("BTN-DN.SHP"));
#endif  // OLDWAY
  TextButtonClass cancelbtn(kButtonCancel, TXT_CANCEL, kButtonFont,
                            kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                            d_cancel_w);
  ListClass gamelist(
      kButtonGamelist,
      base::Rect{d_gamelist_x, d_gamelist_y, d_gamelist_w, d_gamelist_h},
      kTextFont, kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));
  ColorListClass playerlist(kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            kTextFont, kTextFlags,
                            MixArchive::RetrieveData("BTN-UP.SHP"),
                            MixArchive::RetrieveData("BTN-DN.SHP"));

  GaugeClass countgauge(kButtonCount,
                        base::Rect{d_count_x, d_count_y, d_count_w, d_count_h});
  char staticcountbuff[35];
  StaticButtonClass staticcount(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_count_x + d_count_w + 6, d_count_y});

  GaugeClass levelgauge(kButtonLevel,
                        base::Rect{d_level_x, d_level_y, d_level_w, d_level_h});
  char staticlevelbuff[35];
  StaticButtonClass staticlevel(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_level_x + d_level_w + 6, d_level_y});

  GaugeClass creditsgauge(kButtonCredits, base::Rect{d_credits_x, d_credits_y,
                                                     d_credits_w, d_credits_h});
  char staticcreditsbuff[35];
  StaticButtonClass staticcredits(
      0, "         ", kTextFont, kTextFlags,
      base::Point{d_credits_x + d_credits_w + 6, d_credits_y});

  GaugeClass aiplayersgauge(
      kButtonAiPlayers,
      base::Rect{d_aiplayers_x, d_aiplayers_y, d_aiplayers_w, d_aiplayers_h});
  char staticaibuff[35];
  StaticButtonClass staticai(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_aiplayers_x + d_aiplayers_w + 6, d_aiplayers_y});

  CheckListClass optionlist(
      kButtonOptions,
      base::Rect{d_options_x, d_options_y, d_options_w, d_options_h}, kTextFont,
      kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));

  /*
  ------------------------- Build the button list --------------------------
  */
  commands.Add(name_edt);
  commands.Add(staticcount);
  commands.Add(staticcredits);
  commands.Add(staticai);
  commands.Add(staticlevel);
  commands.Add(cancelbtn);
  commands.Add(gamelist);
  commands.Add(playerlist);
  commands.Add(countgauge);
  commands.Add(levelgauge);
  commands.Add(creditsgauge);
  commands.Add(aiplayersgauge);
  commands.Add(optionlist);
#ifdef OLDWAY
  commands.Add(gdibtn);
  commands.Add(nodbtn);
#else   // OLDWAY
  commands.Add(housebtn);
#endif  // OLDWAY

  //------------------------------------------------------------------------
  //	Init the button states
  //------------------------------------------------------------------------
  //........................................................................
  // Name & Color
  //........................................................................
  TheSession().ColorIdx = TheSession().PrefColor;  // init my preferred color
  base::SafeCopy(namebuf, TheSession().Handle);    // set my name
  name_edt.Set_Text(namebuf, MPLAYER_NAME_MAX);
  name_edt.Set_Color(&ThePalettes().color_remaps().at(
      TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                  : TheSession().ColorIdx));

  //........................................................................
  // List boxes
  //........................................................................
  playerlist.Set_Tabs(playertabs);
  playerlist.Set_Selected_Style(ColorListClass::SELECT_NORMAL);

  optionlist.Set_Tabs(optiontabs);
  optionlist.Set_Read_Only(true);

  optionlist.Add_Item(TextString(TXT_BASES));
  optionlist.Add_Item(TextString(TXT_ORE_SPREADS));
  optionlist.Add_Item(TextString(TXT_CRATES));
  optionlist.Add_Item(TextString(TXT_CAPTURE_THE_FLAG));
  optionlist.Add_Item(TextString(TXT_SHADOW_REGROWS));

  optionlist.Check_Item(0, TheSession().Options.Bases != 0);
  optionlist.Check_Item(1, TheSession().Options.Tiberium != 0);
  optionlist.Check_Item(2, TheSession().Options.Goodies != 0);
  optionlist.Check_Item(3, TheSpecialFlags().capture_the_flag);
  optionlist.Check_Item(4, TheSpecialFlags().shadow_grows);

  //........................................................................
  // House buttons
  //........................................................................
#ifdef OLDWAY
  if (TheSession().House == HOUSE_GOOD) {
    gdibtn.Turn_On();
  } else {
    nodbtn.Turn_On();
  }
#else   // OLDWAY
  for (HousesType house = HOUSE_USSR; house <= HOUSE_FRANCE; house++) {
    housebtn.Add_Item(
        TextString(HouseTypeClass::As_Reference(house).Full_Name()));
  }
  housebtn.Set_Selected_Index(static_cast<int>(TheSession().House) -
                              static_cast<int>(HOUSE_USSR));
  housebtn.Set_Read_Only(true);
#endif  // OLDWAY

  //........................................................................
  // Option gauges
  //........................................................................
  countgauge.Use_Thumb(false);
  countgauge.Set_Maximum(
      base::At(SessionClass::CountMax, TheSession().Options.Bases) -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));
  countgauge.Set_Value(
      TheSession().Options.UnitCount -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));

  levelgauge.Use_Thumb(false);
  levelgauge.Set_Maximum(MPLAYER_BUILD_LEVEL_MAX - 1);
  levelgauge.Set_Value(TheWorld().build_level() - 1);

  creditsgauge.Use_Thumb(false);
  creditsgauge.Set_Maximum(TheRules().MPMaxMoney);
  creditsgauge.Set_Value(TheSession().Options.Credits);

  aiplayersgauge.Use_Thumb(false);
  aiplayersgauge.Set_Maximum(TheRules().MaxPlayers - 2);
  aiplayersgauge.Set_Value(TheSession().Options.AIPlayers);

  transmit = true;
  first = true;

  /*........................................................................
  Clear the Players vector
  ........................................................................*/
  TheSession().Players.Clear();

  /*........................................................................
  Init the message display system
  ........................................................................*/
  TheSession().Messages.Init(
      d_message_x + 1, d_message_y + 1, 7, MAX_MESSAGE_LENGTH, d_txt6_h,
      d_send_x + 2, d_send_y + 2, 1, 20, MAX_MESSAGE_LENGTH - 5, d_message_w);
  TheSession().Messages.Add_Edit(
      TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                  : TheSession().ColorIdx,
      kTextFont, kTextFlags, nullptr, '_', d_message_w);
  TheSession().WWChat = false;

  /*........................................................................
  Init version number clipping system
  ........................................................................*/
  TheVersion().Init_Clipping();
  Load_Title_Page(true);
  ThePalettes().title_palette().Set();

  // TODO(konove): This is ugly and just for printing a message.
  if (TheNetwork().modem_response().size() > 36) {
    TheNetwork().modem_response().resize(36);
  }

  if (!TheNetwork().modem_response().empty()) {
    TheSession().Messages.Add_Message(nullptr, 0,
                                      TheNetwork().modem_response().c_str(),
                                      PCOLOR_BROWN, kTextFont, kTextFlags, -1);
  }

  TheNetwork().modem_response().clear();

  /*
  ---------------------------- Processing loop -----------------------------
  */
  TheNetwork().null_modem().Reset_Response_Time();  // clear response time
  timingtime = lastmsgtime = lastredrawtime = engine::platform::SystemTicks();

  bool process = true;  // process while true
  while (process) {

    /*
    ** Kludge to make sure we redraw the message input line when it loses focus.
    ** If we dont do this then the cursor doesnt disappear.
    */
    if (messages_have_focus) {
      if (name_edt.HasFocus()) {
        display = std::max(display, REDRAW_MESSAGE);
      }
    } else {
      if (!name_edt.HasFocus()) {
        display = std::max(display, REDRAW_MESSAGE);
        TheSession().Messages.Set_Edit_Focus();
      }
    }

    /*
    ........................ Invoke game callback .........................
    */
    ServiceRealTime();

    /*
    ...................... Refresh display if needed ......................
    */
    if (display != REDRAW_NONE) {
      if (housebtn.IsDropped) {
        housebtn.Collapse();
        display = REDRAW_BACKGROUND;
      }
      game::TheMouse().Hide();
      /*
      .................. Redraw backgound & dialog box ...................
      */
      if (display >= REDRAW_BACKGROUND) {
        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        const TextPrinter heading(view, {scheme, game::kTransparentBlack,
                                         kTextFont, TPF_CENTER | kTextFlags});
        heading.Print(TXT_CHANNEL_GAMES, {d_gamelist_x + (d_gamelist_w / 2),
                                          d_gamelist_y - d_txt6_h});
        heading.Print(TXT_PLAYERS, {d_playerlist_x + (d_playerlist_w / 2),
                                    d_playerlist_y - d_txt6_h});
        heading.Print(TXT_YOUR_NAME,
                      {d_name_x + (d_name_w / 2), d_name_y - d_txt6_h});
#ifdef OLDWAY
        heading.Print(TXT_SIDE_COLON, {d_gdi_x + d_gdi_w, d_gdi_y - d_txt6_h});
#else
        heading.Print(TXT_SIDE_COLON,
                      {d_house_x + (d_house_w / 2), d_house_y - d_txt6_h});
#endif
        heading.Print(TXT_COLOR_COLON, {d_dialog_x + (d_dialog_w / 4 * 3),
                                        d_color_y - d_txt6_h});
        const TextPrinter right_label(
            view, {scheme, game::kTransparentBlack, kTextFont,
                   kTextFlags | TPF_RIGHT});
        right_label.Print(TXT_COUNT, {d_count_x - 4, d_count_y});
        right_label.Print(TXT_LEVEL, {d_level_x - 4, d_level_y});
        right_label.Print(TXT_CREDITS_COLON, {d_credits_x - 4, d_credits_y});
        right_label.Print(TXT_AI_PLAYERS_COLON,
                          {d_aiplayers_x - 4, d_aiplayers_y});
      }

      /*..................................................................
      Draw the color boxes
      ..................................................................*/
      if (display >= REDRAW_COLORS) {
        for (i = 0; i < MAX_MPLAYER_COLORS; i++) {
          const auto color = static_cast<PlayerColorType>(i);
          DrawColorBox(
              view,
              base::Rect{base::At(cbox_x, i), d_color_y, d_color_w, d_color_h},
              ThePalettes().color_remaps().at(color).Box,
              color == TheSession().ColorIdx);
        }
      }

      /*..................................................................
      Draw the message system; erase old messages first
      ..................................................................*/
      if (display >= REDRAW_MESSAGE) {
        Draw_Box(view, d_message_x, d_message_y, d_message_w, d_message_h,
                 BOXSTYLE_BOX, true);
        Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h, BOXSTYLE_BOX,
                 true);
        TheSession().Messages.Draw(view);

        //..................................................................
        // Redraw the game options
        //..................................................................
        if (display >= REDRAW_PARMS && parms_received) {
          const TextPrinter description(
              view, {scheme, game::kTransparentBlack, kTextFont,
                     TPF_CENTER | kTextFlags});
          if (oppscorescreen) {
            absl::SNPrintF(txt, sizeof(txt), "%s",
                           TextString(TXT_WAITING_FOR_OPPONENT));

            description.Print(txt, {d_dialog_cx, d_scenario_y});
          } else {
            /*............................................................
            Scenario description
            ............................................................*/
            p = TextString(TXT_SCENARIO_COLON);
            if (TheSession().Options.ScenarioDescription[0]) {
              //							sprintf(txt,"%s
              //%s",p, Session.Options.ScenarioDescription);
              // Fancy_Text_Print (txt, d_dialog_cx, d_scenario_y, scheme,
              // TBLACK, kTpfText | TPF_CENTER);

              // EW - Scenario language translation goes here!!!!!!!! VG
              for (i = 0; base::At(EngMisStr, base::ToSize(i)) != nullptr;
                   i++) {
                if (std::string_view(
                        TheSession().Options.ScenarioDescription) ==
                    base::At(EngMisStr, base::ToSize(i))) {
                  absl::SNPrintF(
                      txt, sizeof(txt), "%s %s", p,
                      config::kIsEnglish
                          ? TheSession().Options.ScenarioDescription
                          : base::At(EngMisStr, base::ToSize(i + 1)));
                  break;
                }
              }
              if (base::At(EngMisStr, base::ToSize(i)) == nullptr) {
                absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                               TheSession().Options.ScenarioDescription);
              }
              description.Print(txt, {d_dialog_cx, d_scenario_y});

            } else {
              absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                             TextString(TXT_NOT_FOUND));

              TextPrinter(view, {&ThePalettes().color_remaps().at(PCOLOR_RED),
                                 game::kTransparentBlack, kTextFont,
                                 kTextFlags | TPF_CENTER})
                  .Print(txt, {d_dialog_cx, d_scenario_y});
            }

            //.........................................................
            // Unit count, tech level, credits
            //.........................................................
            absl::SNPrintF(staticcountbuff, sizeof(staticcountbuff), "%d",
                           TheSession().Options.UnitCount);
            staticcount.Set_Text(staticcountbuff);
            staticcount.DrawIfNeeded(view);
            if (TheWorld().build_level() <= MPLAYER_BUILD_LEVEL_MAX) {
              absl::SNPrintF(staticlevelbuff, sizeof(staticlevelbuff), "%d ",
                             TheWorld().build_level());
            } else {
              absl::SNPrintF(staticlevelbuff, sizeof(staticlevelbuff), "**");
            }
            staticlevel.Set_Text(staticlevelbuff);
            staticlevel.DrawIfNeeded(view);

            absl::SNPrintF(staticcreditsbuff, sizeof(staticcreditsbuff), "%d",
                           TheSession().Options.Credits);
            staticcredits.Set_Text(staticcreditsbuff);
            staticcredits.DrawIfNeeded(view);

            absl::SNPrintF(staticaibuff, sizeof(staticaibuff), "%d",
                           TheSession().Options.AIPlayers);
            staticai.Set_Text(staticaibuff);
            staticai.DrawIfNeeded(view);
          }
        }
      }

      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        commands.FlagToRedraw();
      }
      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    messages_have_focus = TheSession().Messages.Has_Edit_Focus();
    const bool droplist_is_dropped = housebtn.IsDropped;
    const engine::window::InputEvent input_event = commands.Input(view);
    engine::window::KeyNumber input = input_event.key;

    /*
    ** Sort out the input focus between the name edit box and the message system
    */
    if (messages_have_focus) {
      if (!name_edt.HasFocus()) {
        TheSession().Messages.Set_Edit_Focus();
      } else {
        messages_have_focus = false;
        display = std::max(display, REDRAW_MESSAGE);
      }
    }

    /*
    ** Redraw everything if the droplist collapsed
    */
    if (droplist_is_dropped && !housebtn.IsDropped) {
      display = REDRAW_BACKGROUND;
    }

    /*
    ---------------------------- Process input ----------------------------
    */
    // The player clicks on a color button, or on a control only the host may
    // change.
    if (input_event.IsPress(engine::window::MouseButton::kLeft)) {
      if (input_event.x > cbox_x[0] &&
          input_event.x < cbox_x[MAX_MPLAYER_COLORS - 1] + d_color_w &&
          input_event.y > d_color_y && input_event.y < d_color_y + d_color_h) {
        /*.........................................................
        Compute my preferred color as the one I clicked on.
        .........................................................*/
        TheSession().PrefColor = static_cast<PlayerColorType>(
            (input_event.x - cbox_x[0]) / d_color_w);
        changed = true;

        /*.........................................................
        If 'TheirColor' is set to the other player's color, make
        sure we can't pick that color.
        .........................................................*/
        if (!parms_received || TheSession().PrefColor != TheirColor) {
          TheSession().ColorIdx = TheSession().PrefColor;

          name_edt.Set_Color(&ThePalettes().color_remaps().at(
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx));
          name_edt.FlagToRedraw();
          TheSession().Messages.Set_Edit_Color(TheSession().ColorIdx ==
                                                       PCOLOR_DIALOG_BLUE
                                                   ? PCOLOR_REALLY_BLUE
                                                   : TheSession().ColorIdx);
          display = std::max(display, REDRAW_COLORS);
          base::SafeCopy(TheSession().Handle, namebuf);
          transmit = true;
          if (housebtn.IsDropped) {
            housebtn.Collapse();
            display = REDRAW_BACKGROUND;
          }
        }
      } else if ((game::TheMouse().x() >= d_count_x &&
                  game::TheMouse().x() <= d_count_x + d_count_w &&
                  game::TheMouse().y() >= d_count_y &&
                  game::TheMouse().y() <= d_aiplayers_y + d_aiplayers_h) ||
                 (game::TheMouse().x() >= d_options_x &&
                  game::TheMouse().x() <= d_options_x + d_options_w &&
                  game::TheMouse().y() >= d_options_y &&
                  game::TheMouse().y() <= d_options_y + d_options_h)) {
        TheSession().Messages.Add_Message(
            nullptr, 0, TextString(TXT_ONLY_HOST_CAN_MODIFY), PCOLOR_BROWN,
            kTextFont, kTextFlags, 1200);
        PlaySoundEffect(VOC_SYS_ERROR);
        display = std::max(display, REDRAW_MESSAGE);
        if (housebtn.IsDropped) {
          housebtn.Collapse();
          display = REDRAW_BACKGROUND;
        }
      }
    }

    switch (static_cast<int>(input)) {
#ifdef OLDWAY
      /*------------------------------------------------------------------
      House Buttons: set the player's desired House
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonGdi):
        TheSession().House = HOUSE_GOOD;
        gdibtn.Turn_On();
        nodbtn.Turn_Off();
        base::SafeCopy(TheSession().Handle, namebuf);
        transmit = true;
        break;

      case engine::window::ButtonKey(kButtonNod):
        TheSession().House = HOUSE_BAD;
        gdibtn.Turn_Off();
        nodbtn.Turn_On();
        base::SafeCopy(TheSession().Handle, namebuf);
        transmit = true;
        break;
#else   // OLDWAY
      case engine::window::ButtonKey(kButtonHouse):
        TheSession().House = static_cast<HousesType>(
            housebtn.Current_Index() + static_cast<int>(HOUSE_USSR));
        base::SafeCopy(TheSession().Handle, namebuf);
        transmit = true;
        // display = REDRAW_BACKGROUND;
        break;
#endif  // OLDWAY

      /*------------------------------------------------------------------
      User edits the name value; retransmit
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonName):
        if (housebtn.IsDropped) {
          housebtn.Collapse();
          display = REDRAW_BACKGROUND;
        }
        base::SafeCopy(TheSession().Handle, namebuf);
        transmit = true;
        changed = true;
        break;

      /*------------------------------------------------------------------
      CANCEL: send a SIGN_OFF, bail out with error code
      ------------------------------------------------------------------*/
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        process = false;
        rc = 0;
        break;

      /*------------------------------------------------------------------
      Default: manage the inter-player messages
      ------------------------------------------------------------------*/
      default:
        if (TheSession().Messages.Manage()) {
          display = std::max(display, REDRAW_MESSAGE);
        }

        /*...............................................................
        Service keyboard input for any message being edited.
        ...............................................................*/
        i = TheSession().Messages.Input(input);

        /*...............................................................
        If 'Input' returned 1, it means refresh the message display; 2
        means redraw it. Rather than setting 'display', which would redraw
        all msgs, we only need to erase & redraw the edit box here (which
        also erases the cursor).
        ...............................................................*/
        if (i == 1 || i == 2) {
          game::TheMouse().Hide();
          Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h, BOXSTYLE_BOX,
                   true);
          TheSession().Messages.Draw(view);
          game::TheMouse().Show();
        } else if (i == 3 || i == 4) {
          /*...............................................................
          If 'input' returned 3, it means send the current message.
          ...............................................................*/
          base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
          SendPacket.Command = SERIAL_MESSAGE;
          base::SafeCopy(SendPacket.Name, namebuf);
          SendPacket.ID = static_cast<unsigned char>(TheSession().ColorIdx);
          if (i == 3) {
            SendPacket.UpdateData<SerialPacketType::MessageData>(
                [&](SerialPacketType::MessageData& d) {
                  base::SafeCopy(d.Message,
                                 TheSession().Messages.Get_Edit_Buf());
                });
          } else {
            SendPacket.UpdateData<SerialPacketType::MessageData>(
                [&](SerialPacketType::MessageData& d) {
                  base::SafeCopy(d.Message,
                                 TheSession().Messages.Get_Overflow_Buf());
                });
            TheSession().Messages.Clear_Overflow_Buf();
          }

          /*..................................................................
          Send the message
          ..................................................................*/
          TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                                 sizeof(SendPacket), 1);
          TheNetwork().null_modem().Service();

          /*..................................................................
          Add the message to our own screen
          ..................................................................*/
          TheSession().Messages.Add_Message(
              SendPacket.Name, SendPacket.ID,
              SendPacket.data<SerialPacketType::MessageData>().Message,
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx,
              kTextFont, kTextFlags, -1);
          TheSession().Messages.Add_Edit(
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx,
              kTextFont, kTextFlags, nullptr, '_', d_message_w);
          display = std::max(display, REDRAW_MESSAGE);
        }
        break;
    }

    /*---------------------------------------------------------------------
    Detect editing of the name buffer, transmit new values to players
    ---------------------------------------------------------------------*/
    if (std::string_view(namebuf) != TheSession().Handle) {
      base::SafeCopy(TheSession().Handle, namebuf);
      transmit = true;
      changed = true;
    }

    /*---------------------------------------------------------------------
    If our Transmit flag is set, we need to send out a game option packet
    ---------------------------------------------------------------------*/
    if (transmit &&
        engine::platform::SystemTicks() - transmittime > PACKET_RETRANS_TIME) {
      base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
      SendPacket.Command = SERIAL_GAME_OPTIONS;
      base::SafeCopy(SendPacket.Name, namebuf);
      SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
          [&](SerialPacketType::ScenarioInfoData& d) {
            d.CheatCheck = TheRules().rule_ini().UniqueId();
            d.MinVersion = VersionClass::Min_Version();
            d.MaxVersion = VersionClass::Max_Version();
            d.House = TheSession().House;
            d.Color = TheSession().ColorIdx;
          });
      SendPacket.ID = static_cast<unsigned char>(TheSession().ModemType);

      TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                             sizeof(SendPacket), 1);

      transmittime = engine::platform::SystemTicks();
      transmit = false;

      //..................................................................
      // Keep the player list up to date
      //..................................................................
      if (playerlist.Count()) {
#ifdef OLDWAY
        if (TheSession().House == HOUSE_GOOD) {
          absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                         TextString(TXT_ALLIES));
        } else {
          absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                         TextString(TXT_SOVIET));
        }
#else   // OLDWAY
        absl::SNPrintF(
            item, sizeof(item), "%s\t%s", namebuf,
            TextString(
                HouseTypeClass::As_Reference(TheSession().House).Full_Name()));
#endif  // OLDWAY
        playerlist.Set_Item(0, item);
        base::At(playerlist.Colors, 0) = &ThePalettes().color_remaps().at(
            TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                ? PCOLOR_REALLY_BLUE
                : TheSession().ColorIdx);
        playerlist.FlagToRedraw();
      }

      //..................................................................
      // Play a little sound effect
      //..................................................................
      PlaySoundEffect(VOC_OPTIONS_CHANGED);
    }

    //
    // send a timing packet if enough time has gone by.
    //
    if (engine::platform::SystemTicks() - timingtime > PACKET_TIMING_TIMEOUT) {
      base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
      SendPacket.Command = SERIAL_TIMING;
      SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
          [&](SerialPacketType::ScenarioInfoData& d) {
            d.ResponseTime = TheNetwork().null_modem().Response_Time();
          });
      SendPacket.ID = static_cast<unsigned char>(TheSession().ModemType);

      TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                             sizeof(SendPacket), 0);
      timingtime = engine::platform::SystemTicks();
    }

    /*---------------------------------------------------------------------
    Check for an incoming message
    ---------------------------------------------------------------------*/
    if (TheNetwork().null_modem().Get_Message(base::ObjectBytes(ReceivePacket),
                                              &packetlen) > 0) {
      lastmsgtime = engine::platform::SystemTicks();

      msg_timeout = 600;

      // are we getting our own packets back??

      if (ReceivePacket.Command >= SERIAL_CONNECT &&
          ReceivePacket.Command < SERIAL_LAST_COMMAND &&
          ReceivePacket.Command != SERIAL_MESSAGE &&
          ReceivePacket.ID ==
              static_cast<unsigned char>(TheSession().ModemType)) {
        WWMessageBox().Process(TXT_SYSTEM_NOT_RESPONDING);

        // to skip the other system not responding msg
        rc = 0;

        // say we did receive sign off to keep from sending one
        recsignedoff = 1;
        break;
      }

      const auto event_type = base::ReadUnaligned<EventClass::EventType>(
          base::ObjectBytes(ReceivePacket));
      if (event_type <= EventClass::FRAMEINFO) {
        if (engine::platform::SystemTicks() - lastredrawtime >
            PACKET_REDRAW_TIME) {
          lastredrawtime = engine::platform::SystemTicks();
          oppscorescreen = true;
          display = std::max(display, REDRAW_MESSAGE);
          parms_received = true;
        }
      } else {
        switch (ReceivePacket.Command) {
          /*..................................................................
          Other system signs off:  Give it time to receive my ACK, then show
          a message.
          ..................................................................*/
          case SERIAL_SIGN_OFF:
            starttime = engine::platform::SystemTicks();
            while (engine::platform::SystemTicks() - starttime < 60) {
              TheNetwork().null_modem().Service();
            }
            WWMessageBox().Process(TXT_USER_SIGNED_OFF);

            // to skip the other system not responding msg
            lastmsgtime = engine::platform::SystemTicks();

            process = false;
            rc = 0;
            recsignedoff = 1;
            break;

          /*..................................................................
          Game Options: Store all options; check my color & game version.
          ..................................................................*/
          case SERIAL_GAME_OPTIONS:
            oppscorescreen = false;
            display = std::max(display, REDRAW_MESSAGE);
            parms_received = true;

            base::SafeCopy(TheirName, ReceivePacket.Name);
            TheirColor =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>().Color;
            TheirHouse =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>().House;

            /*...............................................................
            Make sure I don't have the same color as the other guy.
            ...............................................................*/
            if (TheSession().ColorIdx == TheirColor) {
              // force transmitting of game options packet

              transmit = true;
              transmittime = 0;

              TheSession().ColorIdx = static_cast<PlayerColorType>(
                  static_cast<int>(TheirColor) + 1);
              if (static_cast<int>(TheSession().ColorIdx) >= 6) {
                TheSession().ColorIdx =
                    magic_enum::enum_values<PlayerColorType>().front();
              }
              name_edt.Set_Color(&ThePalettes().color_remaps().at(
                  TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                      ? PCOLOR_REALLY_BLUE
                      : TheSession().ColorIdx));
              name_edt.FlagToRedraw();
              display = std::max(display, REDRAW_COLORS);
              if (housebtn.IsDropped) {
                housebtn.Collapse();
                display = REDRAW_BACKGROUND;
              }
            }

            /*...............................................................
            Save scenario settings.
            ...............................................................*/
            TheSession().Options.Credits =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .Credits;
            TheSession().Options.Bases =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .IsBases;
            TheSession().Options.Tiberium =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .IsTiberium;
            TheSession().Options.Goodies =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .IsGoodies;
            TheSession().Options.AIPlayers =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .AIPlayers;
            TheWorld().build_level() =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .BuildLevel;
            TheSession().Options.UnitCount =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .UnitCount;
            TheWorld().seed() =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>().Seed;
            TheSpecialFlags() =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .Special;
            TheOptions().GameSpeed =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .GameSpeed;

            if (TheSession().Options.Tiberium) {
              TheSpecialFlags().ore_grows = true;
              TheRules().IsTGrowth = true;
              TheSpecialFlags().ore_spreads = true;
              TheRules().IsTSpread = true;
            } else {
              TheSpecialFlags().ore_grows = false;
              TheRules().IsTGrowth = false;
              TheSpecialFlags().ore_spreads = false;
              TheRules().IsTSpread = false;
            }

            //.........................................................
            // Adjust the gauges
            //.........................................................
            countgauge.Set_Maximum(
                base::At(SessionClass::CountMax, TheSession().Options.Bases) -
                base::At(SessionClass::CountMin, TheSession().Options.Bases));
            countgauge.Set_Value(
                TheSession().Options.UnitCount -
                base::At(SessionClass::CountMin, TheSession().Options.Bases));
            levelgauge.Set_Value(TheWorld().build_level() - 1);
            creditsgauge.Set_Value(TheSession().Options.Credits);
            aiplayersgauge.Set_Value(TheSession().Options.AIPlayers);

            //.........................................................
            // Update the options list box
            //.........................................................
            optionlist.Check_Item(0, TheSession().Options.Bases != 0);
            optionlist.Check_Item(1, TheSession().Options.Tiberium != 0);
            optionlist.Check_Item(2, TheSession().Options.Goodies != 0);
            optionlist.Check_Item(3, TheSpecialFlags().capture_the_flag);
            optionlist.Check_Item(4, TheSpecialFlags().shadow_grows);
            optionlist.FlagToRedraw();

            /*
            ** If the scenario name changed then we need to redraw the whole
            *lot.
            */
            if (std::string_view(TheSession().Options.ScenarioDescription) !=
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .Scenario) {
              display = std::max(display, REDRAW_BACKGROUND);
            }

            /*...............................................................
            Copy the information about the scenario that the host wants to
            play so ee can request this scenario from the host if we don't
            have it locally.
            ...............................................................*/
            base::SafeCopy(
                TheSession().Options.ScenarioDescription,
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .Scenario);
            base::SafeCopy(
                TheSession().ScenarioFileName,
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .ShortFileName);
            base::SafeCopy(
                TheSession().ScenarioDigest,
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .FileDigest);
            TheSession().ScenarioIsOfficial =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .OfficialScenario;
            TheSession().ScenarioFileLength =
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .FileLength;

            //.........................................................
            // "Clip" the other system's version range to our own
            // ........................................................
            version = TheVersion().Clip_Version(
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .MinVersion,
                ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                    .MaxVersion);
            // ........................................................
            // If the greatest-common-version comes back 0, the other
            // system's range is too low for ours
            // ........................................................
            if (version == 0) {
              WWMessageBox().Process(TXT_DESTGAME_OUTDATED);

              // to skip the other system not responding msg
              lastmsgtime = engine::platform::SystemTicks();

              process = false;
              rc = 0;
            } else if (version == 0xffffffff) {
              // ........................................................
              // If the greatest-common-version comes back 0xffffffff,
              // the other system's range is too high for ours
              // ........................................................
              WWMessageBox().Process(TXT_YOURGAME_OUTDATED);

              // to skip the other system not responding msg
              lastmsgtime = engine::platform::SystemTicks();

              process = false;
              rc = 0;
            }
            // ........................................................
            // Otherwise, 'version' is the highest version we have in
            // common; look up the protocol that goes with this version.
            // ........................................................
            else {
              if (ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                      .CheatCheck != TheRules().rule_ini().UniqueId()) {
                WWMessageBox().Process(TXT_MISMATCH);

                // to skip the other system not responding msg
                lastmsgtime = engine::platform::SystemTicks();

                process = false;
                rc = 0;
              } else {
                TheSession().CommProtocol =
                    VersionClass::Version_Protocol(version);
              }
            }

            /*.........................................................
            If this is the first game-options packet we've received,
            init the game & player lists, then transmit our options
            to him.
            .........................................................*/
            if (first) {
              //......................................................
              // Add a string to the game list, and two to the player
              // list
              //......................................................
              gamelist.Add_Item("");
              playerlist.Add_Item(
                  "", &ThePalettes().color_remaps().at(
                          TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                              ? PCOLOR_REALLY_BLUE
                              : TheSession().ColorIdx));
              playerlist.Add_Item(
                  "", &ThePalettes().color_remaps().at(
                          TheirColor == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                           : TheirColor));

              first = false;
              transmit = true;
              transmittime = 0;
            }

            //.........................................................
            // Ensure the game list & player list have the latest,
            // greatest copy of our names & colors.  Do this every time
            // we receive an options packet.
            //.........................................................
            gamelist.Set_Item(0, base::FormatRuntime(
                                     TextString(TXT_THATGUYS_GAME), TheirName));
#ifdef OLDWAY
            if (TheSession().House == HOUSE_GOOD) {
              absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                             TextString(TXT_ALLIES));
            } else {
              absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                             TextString(TXT_SOVIET));
            }
#else  // OLDWAY
            absl::SNPrintF(
                item, sizeof(item), "%s\t%s", namebuf,
                TextString(HouseTypeClass::As_Reference(TheSession().House)
                               .Full_Name()));

#endif  // OLDWAY
            playerlist.Set_Item(0, item);
            base::At(playerlist.Colors, 0) = &ThePalettes().color_remaps().at(
                TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                    ? PCOLOR_REALLY_BLUE
                    : TheSession().ColorIdx);

#ifdef OLDWAY
            if (TheirHouse == HOUSE_GOOD) {
              absl::SNPrintF(item, sizeof(item), "%s\t%s", TheirName,
                             TextString(TXT_ALLIES));
            } else {
              absl::SNPrintF(item, sizeof(item), "%s\t%s", TheirName,
                             TextString(TXT_SOVIET));
            }
#else   // OLDWAY
            absl::SNPrintF(
                item, sizeof(item), "%s\t%s", TheirName,
                TextString(
                    HouseTypeClass::As_Reference(TheirHouse).Full_Name()));
#endif  // OLDWAY
            playerlist.Set_Item(1, item);
            base::At(playerlist.Colors, 1) = &ThePalettes().color_remaps().at(
                TheirColor == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                 : TheirColor);

            gamelist.FlagToRedraw();
            playerlist.FlagToRedraw();

            //.........................................................
            // Play a little sound effect
            //.........................................................
            PlaySoundEffect(VOC_OPTIONS_CHANGED);

            break;

          /*..................................................................
          GO: Exit this routine with a success code.
          ..................................................................*/
          case SERIAL_LOADGAME:
            load_game = true;
            [[fallthrough]];
          case SERIAL_GO:

            ready_packet_was_sent = false;

            if (!load_game) {
              /*
              ** Special new kludge for counterstrike.
              **
              ** Find local scenario will fail to match a counterstrike mission
              ** unless the CS CD is in the drive. So....
              **
              ** If Counterstrike is installed and this is an official map and
              ** the file name matches a counterstrike map then tell the host
              ** that I have the scenario so he can continue while we make
              ** sure the local user has the Counterstrike CD in the drive.
              **
              */
              //	This is duplicated for Aftermath scenarios. ajw

              if (TheSession().ScenarioIsOfficial &&
                  ((Expansion_CS_Present() &&
                    IsMissionCounterstrike(TheSession().ScenarioFileName)) ||
                   (Expansion_AM_Present() &&
                    IsMissionAftermath(TheSession().ScenarioFileName))) &&
                  !GameFileExists(TheSession().ScenarioFileName)) {
                const int current_drive = SearchPaths::current_cd_drive();
                const int index = Get_CD_Index(current_drive, 1 * 60);
                bool needcd = false;
                if (IsMissionCounterstrike(TheSession().ScenarioFileName) &&
                    (index != 2 && index != 3)) {
                  TheGameState().required_cd() = 2;
                  needcd = true;
                }

                if (IsMissionAftermath(TheSession().ScenarioFileName) &&
                    (index != 3)) {
                  TheGameState().required_cd() = 3;
                  needcd = true;
                }

                if (needcd) {
                  DLOG(INFO) << "Counterstrike CD is not in drive";

                  /*
                  ** We should have the scenario but the wrong disk is in.
                  ** Tell the host that I am ready to go anyway.
                  */
                  base::FillBytes(base::ObjectBytes(SendPacket), 0,
                                  sizeof(SendPacket));
                  SendPacket.Command = SERIAL_READY_TO_GO;
                  TheNetwork().null_modem().Send_Message(
                      base::ObjectBytes(SendPacket), sizeof(SendPacket), 1);

                  starttime = engine::platform::SystemTicks();
                  while ((TheNetwork().null_modem().Num_Send() &&
                          engine::platform::SystemTicks() - starttime <
                              PACKET_SENDING_TIMEOUT) ||
                         engine::platform::SystemTicks() - starttime < 60) {
                    TheNetwork().null_modem().Service();
                  }
                  ready_packet_was_sent = true;

                  if (!Force_CD_Available(TheGameState().required_cd())) {
                    EmergencyExit(EXIT_FAILURE);
                  }

                  /*
                  ** Update the internal list of scenarios to include the
                  *counterstrike
                  ** list.
                  */
                  TheSession().Read_Scenario_Descriptions();

                  /*
                  ** Make sure we dont time out because of the disk swap
                  */
                  lastmsgtime = engine::platform::SystemTicks();
                }
              }

              /*
              ** If the scenario that the host wants to play doesnt exist
              *locally then we *	need to request that it is sent. If we
              *can identify the scenario locally then *	we need to fix up the
              *file name so we load the right one.
              */
              if (Find_Local_Scenario(TheSession().Options.ScenarioDescription,
                                      TheSession().ScenarioFileName,
                                      TheSession().ScenarioFileLength,
                                      TheSession().ScenarioDigest,
                                      TheSession().ScenarioIsOfficial)) {
                /*
                ** We have the scenario. Tell the host that I am ready to go.
                */
                if (!ready_packet_was_sent) {
                  base::FillBytes(base::ObjectBytes(SendPacket), 0,
                                  sizeof(SendPacket));
                  SendPacket.Command = SERIAL_READY_TO_GO;
                  TheNetwork().null_modem().Send_Message(
                      base::ObjectBytes(SendPacket), sizeof(SendPacket), 1);
                  starttime = engine::platform::SystemTicks();

                  while ((TheNetwork().null_modem().Num_Send() &&
                          engine::platform::SystemTicks() - starttime <
                              PACKET_SENDING_TIMEOUT) ||
                         engine::platform::SystemTicks() - starttime < 60) {
                    TheNetwork().null_modem().Service();
                  }
                }
              } else {
                if (bSpecialAftermathScenario(
                        TheSession().Options.ScenarioDescription)) {
                  break;
                }
                if (!Get_Scenario_File_From_Host(
                        TheSession().ScenarioFileName,
                        sizeof(TheSession().ScenarioFileName), 0)) {
                  rc = 0;
                  break;
                }
                /*
                 ** Make sure we dont time-out because of the download
                 */
                lastmsgtime = engine::platform::SystemTicks();
              }
            } else {
              /*
              ** Make sure we respond to the host in a load game
              */
              base::FillBytes(base::ObjectBytes(SendPacket), 0,
                              sizeof(SendPacket));
              SendPacket.Command = SERIAL_READY_TO_GO;
              TheNetwork().null_modem().Send_Message(
                  base::ObjectBytes(SendPacket), sizeof(SendPacket), 1);
              starttime = engine::platform::SystemTicks();

              while ((TheNetwork().null_modem().Num_Send() &&
                      engine::platform::SystemTicks() - starttime <
                          PACKET_SENDING_TIMEOUT) ||
                     engine::platform::SystemTicks() - starttime < 60) {
                TheNetwork().null_modem().Service();
              }
            }

            /*
            ** Fall through here...
            */
            base::SafeCopy(TheScenario().ScenarioName,
                           TheSession().ScenarioFileName);
            //
            // calculated one way delay for a packet and overall delay
            // to execute a packet
            //
            if (TheSession().CommProtocol == COMM_PROTOCOL_MULTI_E_COMP) {
              TheSession().MaxAhead = static_cast<int>(std::max<int64_t>(
                  ((ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                        .ResponseTime /
                    8) +
                   (TheSession().FrameSendRate - 1)) /
                      TheSession().FrameSendRate * TheSession().FrameSendRate,
                  TheSession().FrameSendRate * 2));
            } else {
              TheSession().MaxAhead = std::max(
                  ReceivePacket.data<SerialPacketType::ScenarioInfoData>()
                          .ResponseTime /
                      8,
                  MODEM_MIN_MAX_AHEAD);
            }

            process = false;
            rc = 1;
            if (ReceivePacket.Command == SERIAL_LOADGAME) {
              load_game = true;
            }
            break;

          /*..................................................................
          Incoming message: add to our list
          ..................................................................*/
          case SERIAL_MESSAGE:
            oppscorescreen = false;

            TheSession().Messages.Add_Message(
                ReceivePacket.Name,
                static_cast<int>(
                    static_cast<PlayerColorType>(ReceivePacket.ID) ==
                            PCOLOR_DIALOG_BLUE
                        ? PCOLOR_REALLY_BLUE
                        : static_cast<PlayerColorType>(ReceivePacket.ID)),
                ReceivePacket.data<SerialPacketType::MessageData>().Message,
                static_cast<PlayerColorType>(ReceivePacket.ID) ==
                        PCOLOR_DIALOG_BLUE
                    ? PCOLOR_REALLY_BLUE
                    : static_cast<PlayerColorType>(ReceivePacket.ID),
                kTextFont, kTextFlags, -1);

            PlaySoundEffect(VOC_INCOMING_MESSAGE);
            display = std::max(display, REDRAW_MESSAGE);
            break;

          //
          // throw away timing packet
          //
          case SERIAL_TIMING:
            oppscorescreen = false;
            break;

          //
          // print msg waiting for opponent
          //
          case SERIAL_SCORE_SCREEN:
            oppscorescreen = true;
            display = std::max(display, REDRAW_MESSAGE);
            parms_received = true;
            break;

          case SerialCommandType::SERIAL_CONNECT:
          case SerialCommandType::SERIAL_LAST_COMMAND:
          case SerialCommandType::SERIAL_REQ_SCENARIO:
          case SerialCommandType::SERIAL_FILE_INFO:
          case SerialCommandType::SERIAL_FILE_CHUNK:
          case SerialCommandType::SERIAL_READY_TO_GO:
          case SerialCommandType::SERIAL_NO_SCENARIO:
          default:
            break;
        }
      }
    }

    // if we haven't received a msg for 10 seconds exit

    if (engine::platform::SystemTicks() - lastmsgtime > msg_timeout) {
      WWMessageBox().Process(TXT_SYSTEM_NOT_RESPONDING);
      process = false;
      rc = 0;

      // say we did receive sign off to keep from sending one
      recsignedoff = 1;
    }

    /*---------------------------------------------------------------------
    Service the connection
    ---------------------------------------------------------------------*/
    TheNetwork().null_modem().Service();
  }

  /*------------------------------------------------------------------------
  Prepare to load the scenario
  ------------------------------------------------------------------------*/
  if (rc) {
    TheSession().NumPlayers = 2;

    /*.....................................................................
    Add both players to the Players vector; the local system is always
    index 0.
    .....................................................................*/
    auto* const me = TheSession().Players.Add(std::make_unique<PlayerNode>());

    /* If the names of the players are the same then we MUST force them
     * to be unique. This is necessary to prevent a crash after loading
     * a modem save game.
     */
    if (std::string_view(TheirName) == namebuf) {
      if (std::string_view(TheirName).size() == MPLAYER_NAME_MAX - 1) {
        namebuf[MPLAYER_NAME_MAX - 1] = '\0';
      } else {
        base::SafeAppend(namebuf, "2");
      }
    }

    base::SafeCopy(me->Name, namebuf);
    me->House = TheSession().House;
    me->Color = TheSession().ColorIdx;
    me->ProcessTime = -1;

    auto* const them = TheSession().Players.Add(std::make_unique<PlayerNode>());
    base::SafeCopy(them->Name, TheirName);
    them->House = TheirHouse;
    them->Color = TheirColor;
    them->ProcessTime = -1;

    starttime = engine::platform::SystemTicks();
    while ((TheNetwork().null_modem().Num_Send() &&
            engine::platform::SystemTicks() - starttime <
                PACKET_SENDING_TIMEOUT) ||
           engine::platform::SystemTicks() - starttime < 60) {
      TheNetwork().null_modem().Service();
    }

    // clear queue to keep from doing any resends
    TheNetwork().null_modem().Init_Send_Queue();

  } else {
    if (!recsignedoff) {
      /*.....................................................................
      Broadcast my sign-off over my network
      .....................................................................*/
      base::FillBytes(base::ObjectBytes(SendPacket), 0, sizeof(SendPacket));
      SendPacket.Command = SERIAL_SIGN_OFF;
      SendPacket.UpdateData<SerialPacketType::ScenarioInfoData>(
          [&](SerialPacketType::ScenarioInfoData& d) {
            d.Color = TheSession().ColorIdx;  // use Color for ID
          });
      SendPacket.ID = static_cast<unsigned char>(TheSession().ModemType);
      TheNetwork().null_modem().Send_Message(base::ObjectBytes(SendPacket),
                                             sizeof(SendPacket), 1);

      starttime = engine::platform::SystemTicks();
      while ((TheNetwork().null_modem().Num_Send() &&
              engine::platform::SystemTicks() - starttime <
                  PACKET_CANCEL_TIMEOUT) ||
             engine::platform::SystemTicks() - starttime < 60) {
        if ((TheNetwork().null_modem().Get_Message(
                 base::ObjectBytes(ReceivePacket), &packetlen) > 0) &&
            (ReceivePacket.Command == SERIAL_SIGN_OFF &&
             ReceivePacket.ID ==
                 static_cast<unsigned char>(TheSession().ModemType)))
        // are we getting our own packets back??

        {
          // exit while
          break;
        }

        TheNetwork().null_modem().Service();
      }
    }

    Shutdown_Modem();
  }

  /*------------------------------------------------------------------------
  Clean up the list boxes
  ------------------------------------------------------------------------*/
  //	while (optionlist.Count()>0) {
  //		item = (char *)optionlist.Get_Item(0);
  //		delete [] item;
  //		optionlist.Remove_Item(item);
  //	}
  gamelist.Clear();
  playerlist.Clear();

  /*------------------------------------------------------------------------
  Remove the chat edit box
  ------------------------------------------------------------------------*/
  TheSession().Messages.Remove_Edit();

  /*------------------------------------------------------------------------
  Restore screen
  ------------------------------------------------------------------------*/
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  /*------------------------------------------------------------------------
  Save any changes made to our options
  ------------------------------------------------------------------------*/
  if (changed) {
    TheSession().Write_MultiPlayer_Settings();
  }

  if (load_game) {
    if (!Load_Game(-1)) {
      WWMessageBox().Process(TXT_ERROR_LOADING_GAME);
      rc = 0;
    }
    game::TheGameClock().Advance();
  }

  return rc;

} /* end of Com_Show_Scenario_Dialog */

/***************************************************************************
 * Phone_Dialog -- Lets user edit phone directory & dial                   *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		true = dial the current phone book entry, false = cancel.
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		Serial options must have been read from CC.INI.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
static int Phone_Dialog() {
  PixelView& view = TheScreen().visible_view();

  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  const int d_dialog_w = 560;                             // dialog width
  const int d_dialog_h = 320;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (400 - d_dialog_h) / 2;          // dialog y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_txt6_h = 14;  // ht of 6-pt text
  const int d_margin = 14;  // margin width/height

  const int d_phonelist_w = 496;
  const int d_phonelist_h = 174;
  const int d_phonelist_x = d_dialog_cx - (d_phonelist_w / 2);
  const int d_phonelist_y = d_dialog_y + d_margin + d_txt6_h + 22;

  const int d_add_w = 90;
  const int d_add_h = 18;
  const int d_add_x = d_dialog_cx - (d_add_w / 2) - d_margin - d_add_w;
  const int d_add_y = d_phonelist_y + d_phonelist_h + d_margin;

  const int d_edit_w = 90;
  const int d_edit_h = 18;
  const int d_edit_x = d_dialog_cx - (d_edit_w / 2);
  const int d_edit_y = d_phonelist_y + d_phonelist_h + d_margin;

  const int d_delete_w = 90;
  const int d_delete_h = 18;
  const int d_delete_x = d_dialog_cx + (d_delete_w / 2) + d_margin;
  const int d_delete_y = d_phonelist_y + d_phonelist_h + d_margin;

  const int d_numedit_w = ((PhoneEntryClass::PHONE_MAX_NUM - 1) * 12) + 6;
  const int d_numedit_h = 18;
  const int d_numedit_x = d_dialog_cx - (d_numedit_w / 2);
  const int d_numedit_y = d_add_y + d_add_h + d_margin;

  const int d_dial_w = 90;
  const int d_dial_h = 18;
  const int d_dial_x = d_dialog_cx - (d_numedit_w / 2) - d_margin - d_dial_w;
  const int d_dial_y = d_add_y + d_add_h + d_margin;

  const int d_cancel_w = 90;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_cx + (d_numedit_w / 2) + d_margin;
  const int d_cancel_y = d_add_y + d_add_h + d_margin;

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonPhonelist = 100;
  constexpr int kButtonAdd = 101;
  constexpr int kButtonEdit = 102;
  constexpr int kButtonDelete = 103;
  constexpr int kButtonDial = 104;
  constexpr int kButtonCancel = 105;
  constexpr int kButtonNumedit = 106;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_BUTTONS = 1,
    REDRAW_BACKGROUND = 2,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true

  char phone_num[PhoneEntryClass::PHONE_MAX_NUM] = {
      0};  // buffer for editing phone #
  int rc = 0;
  const int tabs[] = {123 * 2, 414};  // tabs for list box
  PhoneEntryClass* p_entry =
      nullptr;               // for creating / editing phonebook entries
  bool changed = false;      // 1 = save changes to INI file
  bool firsttime = false;

  /*........................................................................
  Buttons
  ........................................................................*/

  ListClass phonelist(
      kButtonPhonelist,
      base::Rect{d_phonelist_x, d_phonelist_y, d_phonelist_w, d_phonelist_h},
      kTextFont, kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));
  TextButtonClass addbtn(kButtonAdd, TXT_ADD, kButtonFont, kButtonFlags,
                         base::Point{d_add_x, d_add_y}, d_add_w, d_add_h);
  TextButtonClass editbtn(kButtonEdit, TXT_EDIT, kButtonFont, kButtonFlags,
                          base::Point{d_edit_x, d_edit_y}, d_edit_w, d_edit_h);
  TextButtonClass deletebtn(kButtonDelete, TXT_DELETE_BUTTON, kButtonFont,
                            kButtonFlags, base::Point{d_delete_x, d_delete_y},
                            d_delete_w, d_delete_h);
  TextButtonClass dialbtn(kButtonDial, TXT_DIAL, kButtonFont, kButtonFlags,
                          base::Point{d_dial_x, d_dial_y}, d_dial_w, d_dial_h);
  TextButtonClass cancelbtn(kButtonCancel, TXT_CANCEL, kButtonFont,
                            kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                            d_cancel_w, d_cancel_h);
  EditClass numedit(kButtonNumedit, phone_num, PhoneEntryClass::PHONE_MAX_NUM,
                    kTextFont, kTextFlags,
                    base::Point{d_numedit_x, d_numedit_y}, d_numedit_w,
                    d_numedit_h, EditClass::kAlphanumeric);

  /*
  ------------------------- Build the button list --------------------------
  */
  game::GadgetList commands;
  commands.Add(phonelist);  // button list
  commands.Add(addbtn);
  commands.Add(editbtn);
  commands.Add(deletebtn);
  commands.Add(dialbtn);
  commands.Add(cancelbtn);
  commands.Add(numedit);
  dialbtn.Turn_On();

  /*
  ----------------------------- Various Inits ------------------------------
  */
  /*........................................................................
  Fill in the phone directory list box
  ........................................................................*/
  phonelist.Set_Tabs(tabs);
  Build_Phone_Listbox(&phonelist, &numedit, phone_num);

  if (TheSession().CurPhoneIdx == -1) {
    firsttime = true;
  }

  /*
  ---------------------------- Processing loop -----------------------------
  */
  while (process) {
    /*
    ........................ Invoke game callback .........................
    */
    ServiceRealTime();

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
        ThePalettes().title_palette().Set();

        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        Draw_Caption(view, TXT_PHONE_LIST, d_dialog_x, d_dialog_y, d_dialog_w);
        phonelist.DrawIfNeeded(view, true);
      }
      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        addbtn.FlagToRedraw();
        editbtn.FlagToRedraw();
        deletebtn.FlagToRedraw();
        dialbtn.FlagToRedraw();
        cancelbtn.FlagToRedraw();
        numedit.FlagToRedraw();
      }
      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    engine::window::KeyNumber input = commands.Input(view).key;

    if (firsttime) {
      numedit.SetFocus();
      numedit.FlagToRedraw();
      input = commands.Input(view).key;
      firsttime = false;
    }

    /*
    ---------------------------- Process input ----------------------------
    */
    switch (static_cast<int>(input)) {
      /*------------------------------------------------------------------
      New phone listing selected.
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonPhonelist):
        /*...............................................................
        Detect a change in the selected item; update CurPhoneIdx, and
        the edit box buffer.
        ...............................................................*/
        if ((TheSession().CurPhoneIdx != -1) &&
            (phonelist.Current_Index() != TheSession().CurPhoneIdx)) {
          TheSession().CurPhoneIdx = phonelist.Current_Index();
          base::SafeCopy(
              phone_num,
              TheSession().PhoneBook.at(TheSession().CurPhoneIdx)->Number);
          numedit.Set_Text(phone_num, PhoneEntryClass::PHONE_MAX_NUM);
          changed = true;
        }

        break;

      /*------------------------------------------------------------------
      Add a new entry
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonAdd): {
        /*...............................................................
        Allocate a new phone book entry
        ...............................................................*/
        auto new_entry = std::make_unique<PhoneEntryClass>();
        new_entry->Name[0] = 0;
        new_entry->Number[0] = 0;
        new_entry->Settings.Port = 0;
        new_entry->Settings.IRQ = -1;
        new_entry->Settings.Baud = -1;
        new_entry->Settings.DialMethod = DIAL_TOUCH_TONE;
        new_entry->Settings.InitStringIndex = 0;
        new_entry->Settings.CallWaitStringIndex = kCallWaitCustom;
        new_entry->Settings.CallWaitString[0] = 0;

        /*...............................................................
        Invoke the entry editor; if user clicks Save, add the new entry
        to the list, and rebuild the list box.
        ...............................................................*/
        if (Edit_Phone_Dialog(new_entry.get())) {
          p_entry = TheSession().PhoneBook.Add(std::move(new_entry));
          Build_Phone_Listbox(&phonelist, &numedit, phone_num);
          /*............................................................
          Set the current listbox index to the newly-added item.
          ............................................................*/
          for (int i = 0; i < TheSession().PhoneBook.Count(); i++) {
            if (p_entry == TheSession().PhoneBook.at(i)) {
              TheSession().CurPhoneIdx = i;
              base::SafeCopy(
                  phone_num,
                  TheSession().PhoneBook.at(TheSession().CurPhoneIdx)->Number);
              numedit.Set_Text(phone_num, PhoneEntryClass::PHONE_MAX_NUM);
              phonelist.Set_Selected_Index(TheSession().CurPhoneIdx);
            }
          }
          changed = true;
        }
        // On Cancel the entry is discarded and the loop keeps going.
        display = REDRAW_ALL;
        break;
      }

      /*------------------------------------------------------------------
      Edit the current entry
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonEdit): {
        /*...............................................................
        Do nothing if no entry is selected.
        ...............................................................*/
        if (TheSession().CurPhoneIdx == -1) {
          break;
        }

        /*...............................................................
        Copy the currently-selected entry for the editor to change
        ...............................................................*/
        PhoneEntryClass edited =
            *TheSession().PhoneBook.at(TheSession().CurPhoneIdx);

        /*...............................................................
        Pass the new entry to the entry editor; if the user selects OK,
        copy the data back into our phone book.  Rebuild the list so
        the changes show up in the list box.
        ...............................................................*/
        if (Edit_Phone_Dialog(&edited)) {
          *TheSession().PhoneBook.at(TheSession().CurPhoneIdx) = edited;
          Build_Phone_Listbox(&phonelist, &numedit, phone_num);
          /*............................................................
          Set the current listbox index to the newly-added item.
          ............................................................*/
          for (int i = 0; i < TheSession().PhoneBook.Count(); i++) {
            if (TheSession().PhoneBook.at(TheSession().CurPhoneIdx) ==
                TheSession().PhoneBook.at(i)) {
              TheSession().CurPhoneIdx = i;
              base::SafeCopy(
                  phone_num,
                  TheSession().PhoneBook.at(TheSession().CurPhoneIdx)->Number);
              numedit.Set_Text(phone_num, PhoneEntryClass::PHONE_MAX_NUM);
              phonelist.Set_Selected_Index(TheSession().CurPhoneIdx);
            }
          }
          changed = true;
        }
        display = REDRAW_ALL;
        break;
      }

      /*------------------------------------------------------------------
      Delete the current entry
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonDelete):

        /*...............................................................
        Do nothing if no entry is selected.
        ...............................................................*/
        if (TheSession().CurPhoneIdx == -1) {
          break;
        }

        /*...............................................................
        Delete the current item & rebuild the phone listbox
        ...............................................................*/
        TheSession().PhoneBook.Delete(TheSession().CurPhoneIdx);
        Build_Phone_Listbox(&phonelist, &numedit, phone_num);

        if (TheSession().CurPhoneIdx == -1) {
          *phone_num = 0;
          numedit.Set_Text(phone_num, PhoneEntryClass::PHONE_MAX_NUM);
        }
        changed = true;
        break;

      /*------------------------------------------------------------------
      Dial the current number
      ------------------------------------------------------------------*/
      case KN_RETURN:
        dialbtn.IsPressed = true;
        dialbtn.DrawIfNeeded(view, true);
        [[fallthrough]];

      case engine::window::ButtonKey(kButtonDial):

        /*...............................................................
        If no item is selected, just dial the number in the phone #
        edit box:
        - Create a new phone entry
        - Copy the phone number into it
        - Set settings to defaults
        ...............................................................*/
        if (TheSession().CurPhoneIdx == -1 ||
            std::string_view(
                TheSession().PhoneBook.at(TheSession().CurPhoneIdx)->Number) !=
                phone_num) {
          if (std::string_view(phone_num).empty()) {  // do not dial
            dialbtn.IsPressed = true;
            dialbtn.FlagToRedraw();
            break;
          }

          p_entry =
              TheSession().PhoneBook.Add(std::make_unique<PhoneEntryClass>());
          base::SafeCopy(p_entry->Name, "NONAME");
          base::SafeCopy(p_entry->Number, phone_num);
          p_entry->Settings.Port = 0;
          p_entry->Settings.IRQ = -1;
          p_entry->Settings.Baud = -1;
          p_entry->Settings.DialMethod = DIAL_TOUCH_TONE;
          p_entry->Settings.InitStringIndex = 0;
          p_entry->Settings.CallWaitStringIndex = kCallWaitCustom;
          p_entry->Settings.CallWaitString[0] = 0;

          Build_Phone_Listbox(&phonelist, &numedit, phone_num);
          /*............................................................
          Set the current listbox index to the newly-added item.
          ............................................................*/
          for (int i = 0; i < TheSession().PhoneBook.Count(); i++) {
            if (p_entry == TheSession().PhoneBook.at(i)) {
              TheSession().CurPhoneIdx = i;
            }
          }
          changed = true;
        }

        process = false;
        rc = 1;
        break;

      /*------------------------------------------------------------------
      CANCEL: bail out
      ------------------------------------------------------------------*/
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        process = false;
        rc = 0;
        break;
      default:
        break;
    }

  } /* end of while */

  /*------------------------------------------------------------------------
  Save any changes we've made to the phone list or settings
  ------------------------------------------------------------------------*/
  if (changed) {
    TheSession().Write_MultiPlayer_Settings();
  }

  /*------------------------------------------------------------------------
  Clear the list box
  ------------------------------------------------------------------------*/
  phonelist.Clear();

  return rc;

} /* end of Phone_Dialog */

/***************************************************************************
 * Build_Phone_Listbox -- [re]builds the phone entry listbox               *
 *                                                                         *
 * This routine rebuilds the phone list box from scratch; it also updates
 ** the contents of the phone # edit field.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		list		ptr to list box
 ** edit		ptr to edit box
 ** buf		ptr to buffer for phone #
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
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
static void Build_Phone_Listbox(ListClass* list, EditClass* edit,
                                std::span<char> buf) {
  char item[80];
  char phonename[21];
  char phonenum[15];

  /*........................................................................
  Clear the list
  ........................................................................*/
  list->Clear();

  /*
  ** Now sort the phone list by name then number
  */
  TheSession().PhoneBook.Sort(
      [](const PhoneEntryClass& left, const PhoneEntryClass& right) {
        int result = std::string_view(left.Name).compare(right.Name);
        if (result == 0) {
          // Same name, so order by the phone number instead.
          result = std::string_view(left.Number).compare(right.Number);
        }
        return result < 0;
      });

  /*........................................................................
  Build the list
  ........................................................................*/
  for (int i = 0; i < TheSession().PhoneBook.Count(); i++) {
    if (std::string_view(TheSession().PhoneBook.at(i)->Name).empty()) {
      base::SafeCopy(phonename, " ");
    } else {
      base::SafeCopy(phonename, TheSession().PhoneBook.at(i)->Name);
    }

    if (std::string_view(TheSession().PhoneBook.at(i)->Number).empty()) {
      base::SafeCopy(phonenum, " ");
    } else {
      if (std::string_view(TheSession().PhoneBook.at(i)->Number).size() < 14) {
        base::SafeCopy(phonenum, TheSession().PhoneBook.at(i)->Number);
      } else {
        base::SafeCopy(phonenum, TheSession().PhoneBook.at(i)->Number);
        base::SafeAppend(phonenum, "...");
      }
    }

    if (TheSession().PhoneBook.at(i)->Settings.Baud != -1) {
      absl::SNPrintF(item, sizeof(item), "%s\t%s\t%d", phonename, phonenum,
                     TheSession().PhoneBook.at(i)->Settings.Baud);
    } else {
      absl::SNPrintF(item, sizeof(item), "%s\t%s\t[%s]", phonename, phonenum,
                     TextString(TXT_DEFAULT));
    }
    list->Add_Item(item);
  }
  list->FlagToRedraw();

  /*........................................................................
  Init the current phone book index
  ........................................................................*/
  if (list->Count() == 0 || TheSession().CurPhoneIdx < -1) {
    TheSession().CurPhoneIdx = -1;
  } else {
    if (TheSession().CurPhoneIdx >= list->Count()) {
      TheSession().CurPhoneIdx = 0;
    }
  }

  /*........................................................................
  Fill in phone number edit buffer
  ........................................................................*/
  if (TheSession().CurPhoneIdx > -1) {
    base::SafeCopy(std::span(buf).first(PhoneEntryClass::PHONE_MAX_NUM),
                   TheSession().PhoneBook.at(TheSession().CurPhoneIdx)->Number);
    edit->Set_Text(buf, PhoneEntryClass::PHONE_MAX_NUM);
    list->Set_Selected_Index(TheSession().CurPhoneIdx);
  }
}

/***************************************************************************
 * Edit_Phone_Dialog -- lets user edit a phone book entry                  *
 *                                                                         *
 * INPUT:                                                                  *
 *		phone		entry to edit
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		true = OK, false = cancel
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/29/1995 BRR : Created.                                             *
 *=========================================================================*/
static int Edit_Phone_Dialog(PhoneEntryClass* phone) {
  PixelView& view = TheScreen().visible_view();

  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  const int d_dialog_w = 460;                             // dialog width
  const int d_dialog_h = 220;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (272 - d_dialog_h) / 2;          // dialog y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_margin = 14;  // margin width/height

  const int d_name_w = ((PhoneEntryClass::PHONE_MAX_NAME - 1) * 12) + 6;
  const int d_name_h = 18;
  const int d_name_x = d_dialog_x + ((d_dialog_w - d_name_w) * 3 / 4) - 10;
  const int d_name_y = d_dialog_y + 50;

  const int d_number_w = ((PhoneEntryClass::PHONE_MAX_NUM - 1) * 12) + 6;
  const int d_number_h = 18;
  const int d_number_x = d_dialog_x + ((d_dialog_w - d_number_w) * 3 / 4) - 10;
  const int d_number_y = d_name_y + d_name_h + d_margin;

  const int d_default_w = 260;
  const int d_default_h = 18;
  const int d_default_x = d_dialog_cx - (d_default_w / 2);
  const int d_default_y = d_number_y + d_number_h + d_margin;

  const int d_custom_w = 260;
  const int d_custom_h = 18;
  const int d_custom_x = d_dialog_cx - (d_default_w / 2);
  const int d_custom_y = d_default_y + d_default_h + d_margin;

  const int d_save_w = 110;
  const int d_save_h = 18;
  const int d_save_x = d_dialog_cx - d_margin - d_save_w;
  const int d_save_y = d_dialog_y + d_dialog_h - d_margin - d_save_h - 10;

  const int d_cancel_w = 110;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_cx + d_margin;
  const int d_cancel_y = d_dialog_y + d_dialog_h - d_margin - d_cancel_h - 10;

  /*........................................................................
  Button Enumerations
  ........................................................................*/
  constexpr int kButtonName = 100;
  constexpr int kButtonNumber = 101;
  constexpr int kButtonDefault = 102;
  constexpr int kButtonCustom = 103;
  constexpr int kButtonSave = 104;
  constexpr int kButtonCancel = 105;

  /*........................................................................
  Redraw values: in order from "top" to "bottom" layer of the dialog
  ........................................................................*/
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_BUTTONS = 1,
    REDRAW_BACKGROUND = 2,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*........................................................................
  Dialog variables
  ........................................................................*/
  RedrawType display = REDRAW_ALL;  // redraw level

  char namebuf[PhoneEntryClass::PHONE_MAX_NAME] = {
      0};  // buffer for editing name
  char numbuf[PhoneEntryClass::PHONE_MAX_NUM] = {
      0};  // buffer for editing phone #
  int rc = 0;
  SerialSettingsType settings{};
  bool custom = false;
  bool firsttime = true;
  RemapControlType* scheme = Get_Color_Scheme();

  /*........................................................................
  Buttons
  ........................................................................*/

  EditClass nameedit(kButtonName, namebuf, PhoneEntryClass::PHONE_MAX_NAME,
                     kTextFont, kTextFlags, base::Point{d_name_x, d_name_y},
                     d_name_w, d_name_h, EditClass::kAlphanumeric);
  EditClass numedit(kButtonNumber, numbuf, PhoneEntryClass::PHONE_MAX_NUM,
                    kTextFont, kTextFlags, base::Point{d_number_x, d_number_y},
                    d_number_w, d_number_h, EditClass::kAlphanumeric);
  TextButtonClass defaultbtn(
      kButtonDefault, TXT_DEFAULT_SETTINGS, kButtonFont, kButtonFlags,
      base::Point{d_default_x, d_default_y}, d_default_w, d_default_h);
  TextButtonClass custombtn(kButtonCustom, TXT_CUSTOM_SETTINGS, kButtonFont,
                            kButtonFlags, base::Point{d_custom_x, d_custom_y},
                            d_custom_w, d_custom_h);
  TextButtonClass savebtn(kButtonSave, TXT_SAVE_BUTTON, kButtonFont,
                          kButtonFlags, base::Point{d_save_x, d_save_y},
                          d_save_w, d_save_h);
  TextButtonClass cancelbtn(kButtonCancel, TXT_CANCEL, kButtonFont,
                            kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                            d_cancel_w, d_cancel_h);

  /*
  ------------------------- Build the button list --------------------------
  */
  game::GadgetList commands;
  commands.Add(nameedit);  // button list
  commands.Add(numedit);
  commands.Add(defaultbtn);
  commands.Add(custombtn);
  commands.Add(savebtn);
  commands.Add(cancelbtn);

  /*
  ----------------------------- Various Inits ------------------------------
  */
  /*........................................................................
  Init the settings; if the phone entry is set to use defaults, init our
  settings to sensible values (in case we invoke the setting editor);
  otherwise, copy the entry's settings.
  ........................................................................*/
  if (phone->Settings.Port == 0 || phone->Settings.IRQ == -1 ||
      phone->Settings.Baud == -1) {
    settings = TheSession().SerialDefaults;
    defaultbtn.Turn_On();
    custom = false;
  } else {
    settings = phone->Settings;
    custombtn.Turn_On();
    custom = true;
  }

  base::SafeCopy(namebuf, phone->Name);
  nameedit.Set_Text(namebuf, PhoneEntryClass::PHONE_MAX_NAME);

  base::SafeCopy(numbuf, phone->Number);
  numedit.Set_Text(numbuf, PhoneEntryClass::PHONE_MAX_NUM);

  /*
  ---------------------------- Processing loop -----------------------------
  */
  bool process = true;  // process while true
  while (process) {
    /*
    ........................ Invoke game callback .........................
    */
    ServiceRealTime();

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
        ThePalettes().title_palette().Set();

        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);
        Draw_Caption(view, TXT_PHONE_LISTING, d_dialog_x, d_dialog_y,
                     d_dialog_w);

        /*...............................................................
        Dialog & Field labels
        ...............................................................*/
        const TextPrinter right_label(
            view, {scheme, game::kTransparentBlack, kTextFont,
                   kTextFlags | TPF_RIGHT});
        right_label.Print(TXT_NAME_COLON, {d_name_x - 10, d_name_y + 2});
        right_label.Print(TXT_NUMBER_COLON, {d_number_x - 10, d_number_y + 2});
      }
      /*
      .......................... Redraw buttons ..........................
      */
      if (display >= REDRAW_BUTTONS) {
        commands.FlagToRedraw();
      }
      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    ........................... Get user input ............................
    */
    engine::window::KeyNumber input = commands.Input(view).key;

    if (firsttime) {
      nameedit.SetFocus();
      nameedit.FlagToRedraw();
      input = commands.Input(view).key;
      firsttime = false;
    }

    /*
    ---------------------------- Process input ----------------------------
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonName):
        numedit.SetFocus();
        numedit.FlagToRedraw();
        break;

        //			case (kButtonNumber | KN_BUTTON):
        //				nameedit.ClearFocus();
        //				nameedit.FlagToRedraw();
        //				break;

      /*------------------------------------------------------------------
      Use Default Serial Settings
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonDefault):
        custombtn.Turn_Off();
        defaultbtn.Turn_On();
        custom = false;
        break;

      /*------------------------------------------------------------------
      Use Custom Serial Settings
      ------------------------------------------------------------------*/
      case engine::window::ButtonKey(kButtonCustom):
        if (Com_Settings_Dialog(&settings)) {
          custombtn.Turn_On();
          defaultbtn.Turn_Off();
        }
        custom = true;
        display = REDRAW_ALL;
        break;

      /*------------------------------------------------------------------
      CANCEL: bail out
      ------------------------------------------------------------------*/
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        process = false;
        rc = 0;
        break;

      /*------------------------------------------------------------------
      Save: save changes
      ------------------------------------------------------------------*/
      case KN_RETURN:
      case engine::window::ButtonKey(kButtonSave):
        process = false;
        rc = 1;
        break;
      default:
        break;
    }

  } /* end of while */

  /*------------------------------------------------------------------------
  If 'Save', save all current settings
  ------------------------------------------------------------------------*/
  if (rc) {
    base::SafeCopy(phone->Name, absl::AsciiStrToUpper(namebuf));

    // if nothing was entered then make if NONAME

    if (!phone->Name[0]) {
      base::SafeCopy(phone->Name, "NONAME");
    }

    base::SafeCopy(phone->Number, absl::AsciiStrToUpper(numbuf));

    if (custom) {
      phone->Settings = settings;
    } else {
      phone->Settings.Port = 0;
      phone->Settings.IRQ = -1;
      phone->Settings.Baud = -1;
      phone->Settings.DialMethod = DIAL_TOUCH_TONE;
      phone->Settings.InitStringIndex = 0;
      phone->Settings.CallWaitStringIndex = kCallWaitCustom;
      phone->Settings.CallWaitString[0] = 0;
    }
  }

  return rc;

} /* end of Edit_Phone_Dialog */

static bool Dial_Modem(SerialSettingsType* settings, bool reconnect) {
  bool connected = false;

  /*
  **	Turn modem servicing off in the callback routine.
  */
  TheSession().ModemService = false;

  // save for later to reconnect

  DialSettings = settings;

  const auto carrier = NullModemClass::Get_Modem_Status();
  if (reconnect) {
    if (carrier & kCdSet) {
      connected = true;
      TheSession().ModemService = true;
      return connected;
    }
  } else if (carrier & kCdSet) {
    TheNetwork().null_modem().Hangup_Modem();
    TheSession().ModemService = false;
  }

  NullModemClass::Setup_Modem_Echo(Modem_Echo);

  int modemstatus = TheNetwork().null_modem().Detect_Modem(settings, reconnect);
  if (!modemstatus) {
    NullModemClass::Remove_Modem_Echo();
    NullModemClass::Print_EchoBuf();
    TheNetwork().null_modem().Reset_EchoBuf();
    /*
    ** If our first attempt to detect the modem failed, and we're at
    ** 14400 or 28800, bump up to the next baud rate & try again.
    */
    switch (settings->Baud) {
      case 14400:
        settings->Baud = 19200;
        Shutdown_Modem();
        Init_Null_Modem(settings);
        NullModemClass::Setup_Modem_Echo(Modem_Echo);
        modemstatus =
            TheNetwork().null_modem().Detect_Modem(settings, reconnect);
        if (!modemstatus) {
          NullModemClass::Remove_Modem_Echo();
          NullModemClass::Print_EchoBuf();
          TheNetwork().null_modem().Reset_EchoBuf();
          WWMessageBox().Process(TXT_UNABLE_FIND_MODEM);
          TheSession().ModemService = true;
          return connected;
        }
        break;

      case 28800:
        settings->Baud = 38400;
        Shutdown_Modem();
        Init_Null_Modem(settings);
        NullModemClass::Setup_Modem_Echo(Modem_Echo);
        modemstatus =
            TheNetwork().null_modem().Detect_Modem(settings, reconnect);
        if (!modemstatus) {
          NullModemClass::Remove_Modem_Echo();
          NullModemClass::Print_EchoBuf();
          TheNetwork().null_modem().Reset_EchoBuf();
          WWMessageBox().Process(TXT_UNABLE_FIND_MODEM);
          TheSession().ModemService = true;
          return connected;
        }
        break;

      default:
        WWMessageBox().Process(TXT_UNABLE_FIND_MODEM);
        TheSession().ModemService = true;
        return connected;
    }

  } else if (modemstatus == -1) {
    NullModemClass::Remove_Modem_Echo();
    NullModemClass::Print_EchoBuf();
    TheNetwork().null_modem().Reset_EchoBuf();
    WWMessageBox().Process(TXT_ERROR_IN_INITSTRING);
    //		WWMessageBox().Process( "Error in the InitString." );
    TheSession().ModemService = true;
    return connected;
  }

  /*
  ** Completely disable audio. This is required for MWave devices like those
  ** found in the IBM Aptiva.
  */
  ThemeType old_theme = THEME_NONE;
  if (TheGameState().sound_on()) {
    old_theme = TheTheme().What_Is_Playing();
    TheTheme().Stop();
    engine::platform::Countdown<engine::platform::SystemTickSource> wait;
    ServiceRealTime();
    wait.Set(60);
    while (wait.Remaining()) {
      ServiceRealTime();
    }
    engine::audio::TheAudio().Close();
    ServiceRealTime();
    wait.Set(60);
    while (wait.Remaining()) {
      ServiceRealTime();
    }
    TheGameState().sound_on() = false;
  }

  const DialStatusType dialstatus = TheNetwork().null_modem().Dial_Modem(
      DialString->c_str(), settings->DialMethod, reconnect);

  if (reconnect) {
    /*
    --------------------------- Redraw the display ---------------------------
    */
    TheScreen().hidden_view().Clear();
    TheMap().Flag_To_Redraw(true);
    TheMap().Render();
  }

  switch (dialstatus) {
    case DIAL_CONNECTED:
      connected = true;
      break;

    case DIAL_NO_CARRIER:
      WWMessageBox().Process(TXT_NO_CARRIER);
      connected = false;
      break;

    case DIAL_BUSY:
      WWMessageBox().Process(TXT_LINE_BUSY);
      connected = false;
      break;

    case DIAL_ERROR:
      WWMessageBox().Process(TXT_NUMBER_INVALID);
      connected = false;
      break;

    case DIAL_NO_DIAL_TONE:
      WWMessageBox().Process(TXT_NO_DIAL_TONE);
      connected = false;
      break;

    case DIAL_CANCELED:
      TheNetwork().null_modem().Hangup_Modem();
      TheSession().ModemService = false;
      WWMessageBox().Process(TXT_DIALING_CANCELED);
      connected = false;
      break;
    default:
      break;
  }

  NullModemClass::Remove_Modem_Echo();
  NullModemClass::Print_EchoBuf();
  TheNetwork().null_modem().Reset_EchoBuf();

  /*
  ** Restore audio capability
  */
  TheGameState().sound_on() =
      engine::audio::TheAudio().Open(11025 * 2, /*stereo=*/false);
  if (TheGameState().sound_on()) {
    TheTheme().Play_Song(old_theme);
  }

  TheSession().ModemService = true;
  return connected;

} /* end of Dial_Modem */

static bool Answer_Modem(SerialSettingsType* settings, bool reconnect) {
  bool connected = false;

  /*
  **	Turn modem servicing off in the callback routine.
  */
  TheSession().ModemService = false;

  // save for later to reconnect

  DialSettings = settings;

  const auto carrier = NullModemClass::Get_Modem_Status();
  if (reconnect) {
    if (carrier & kCdSet) {
      connected = true;
      TheSession().ModemService = true;
      return connected;
    }
  } else if (carrier & kCdSet) {
    TheNetwork().null_modem().Hangup_Modem();
    TheSession().ModemService = false;
  }

  NullModemClass::Setup_Modem_Echo(Modem_Echo);

  int modemstatus = TheNetwork().null_modem().Detect_Modem(settings, reconnect);
  if (!modemstatus) {
    NullModemClass::Remove_Modem_Echo();
    NullModemClass::Print_EchoBuf();
    TheNetwork().null_modem().Reset_EchoBuf();
    /*
    ** If our first attempt to detect the modem failed, and we're at
    ** 14400 or 28800, bump up to the next baud rate & try again.
    */
    switch (settings->Baud) {
      case 14400:
        settings->Baud = 19200;
        Shutdown_Modem();
        Init_Null_Modem(settings);
        NullModemClass::Setup_Modem_Echo(Modem_Echo);
        modemstatus =
            TheNetwork().null_modem().Detect_Modem(settings, reconnect);
        if (!modemstatus) {
          NullModemClass::Remove_Modem_Echo();
          NullModemClass::Print_EchoBuf();
          TheNetwork().null_modem().Reset_EchoBuf();
          WWMessageBox().Process(TXT_UNABLE_FIND_MODEM);
          TheSession().ModemService = true;
          return connected;
        }
        break;

      case 28800:
        settings->Baud = 38400;
        Shutdown_Modem();
        Init_Null_Modem(settings);
        NullModemClass::Setup_Modem_Echo(Modem_Echo);
        modemstatus =
            TheNetwork().null_modem().Detect_Modem(settings, reconnect);
        if (!modemstatus) {
          NullModemClass::Remove_Modem_Echo();
          NullModemClass::Print_EchoBuf();
          TheNetwork().null_modem().Reset_EchoBuf();
          WWMessageBox().Process(TXT_UNABLE_FIND_MODEM);
          TheSession().ModemService = true;
          return connected;
        }
        break;

      default:
        WWMessageBox().Process(TXT_UNABLE_FIND_MODEM);
        TheSession().ModemService = true;
        return connected;
    }
  } else if (modemstatus == -1) {
    NullModemClass::Remove_Modem_Echo();
    NullModemClass::Print_EchoBuf();
    TheNetwork().null_modem().Reset_EchoBuf();
    WWMessageBox().Process(TXT_ERROR_IN_INITSTRING);
    TheSession().ModemService = true;
    return connected;
  }

  /*
  ** Completely disable audio. This is required for some MWave devices like
  *those
  ** found in the IBM Aptiva.
  */
  ThemeType old_theme = THEME_NONE;
  if (TheGameState().sound_on()) {
    old_theme = TheTheme().What_Is_Playing();
    TheTheme().Stop();
    engine::platform::Countdown<engine::platform::SystemTickSource> wait;
    ServiceRealTime();
    wait.Set(60);
    while (wait.Remaining()) {
      ServiceRealTime();
    }
    engine::audio::TheAudio().Close();
    ServiceRealTime();
    wait.Set(60);
    while (wait.Remaining()) {
      ServiceRealTime();
    }
    TheGameState().sound_on() = false;
  }

  const DialStatusType dialstatus =
      TheNetwork().null_modem().Answer_Modem(reconnect);

  switch (dialstatus) {
    case DIAL_CONNECTED:
      connected = true;
      break;

    case DIAL_NO_CARRIER:
      WWMessageBox().Process(TXT_NO_CARRIER);
      connected = false;
      break;

      //		case DIAL_BUSY:
      //			WWMessageBox().Process(TXT_LINE_BUSY);
      //			connected = false;
      //			break;

    case DIAL_ERROR:
      WWMessageBox().Process(TXT_NUMBER_INVALID);
      connected = false;
      break;

    case DIAL_CANCELED:
      WWMessageBox().Process(TXT_ANSWERING_CANCELED);
      connected = false;
      break;
    case DialStatusType::DIAL_BUSY:
    case DialStatusType::DIAL_NO_DIAL_TONE:
    default:
      break;
  }

  NullModemClass::Remove_Modem_Echo();
  NullModemClass::Print_EchoBuf();
  TheNetwork().null_modem().Reset_EchoBuf();

  /*
  ** Restore audio capability
  */
  TheGameState().sound_on() =
      engine::audio::TheAudio().Open(11025 * 2, /*stereo=*/false);
  if (TheGameState().sound_on()) {
    TheTheme().Play_Song(old_theme);
  }

  TheSession().ModemService = true;
  return connected;

} /* end of Answer_Modem */

static void Modem_Echo(char c) {
  if (TheNetwork().null_modem().EchoCount <
      TheNetwork().null_modem().EchoSize - 1) {
    TheNetwork().null_modem().EchoBuf.at(
        base::ToSize(TheNetwork().null_modem().EchoCount)) = c;
    TheNetwork().null_modem().EchoBuf.at(
        base::ToSize(TheNetwork().null_modem().EchoCount + 1)) = 0;
    TheNetwork().null_modem().EchoCount++;
  }

} /* end of Modem_Echo */

}  // namespace ra
