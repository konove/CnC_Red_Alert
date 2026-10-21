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

/*************************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D    S T U D I O S **
 *************************************************************************************
 *                                                                                   *
 *                 Project Name : Command & Conquer - Red Alert *
 *                                                                                   *
 *                    File Name : SENDFILE.CPP *
 *                                                                                   *
 *                   Programmer : Steve Tall *
 *                                                                                   *
 *                   Start Date : Audust 20th, 1996 *
 *                                                                                   *
 *                  Last Update : August 20th, 1996 [ST] *
 *                                                                                   *
 *-----------------------------------------------------------------------------------*
 * Overview: *
 *                                                                                   *
 *  Functions for scenario file transfer between machines *
 *                                                                                   *
 *-----------------------------------------------------------------------------------*
 * Functions: *
 *                                                                         				*
 *                                                                         				*
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - */

#include "ra/net/sendfile.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <system_error>

#include "base/array.h"
#include "base/buffer.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/file/disk_file.h"
#include "engine/file/file_access.h"
#include "engine/file/game_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/net/ipxaddr.h"
#include "engine/net/ipxmgr.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/data/mission_id.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/net/network.h"
#include "ra/net/nullmgr.h"
#include "ra/net/session.h"
#include "ra/startup/init.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/gauge.h"
#include "ra/ui/text_button.h"
#include "ra/wol/wolapiob.h"

#define RESPONSE_TIMEOUT (int64_t{60} * 60)

namespace ra {

static bool Receive_Remote_File(const char* file_name, int file_length,
                                int gametype);

namespace {

//	A scenario transfer can take a while, and the chat server drops a client
//	that stops answering. Keep pumping it while we wait.
void PumpWolapi() {
  if constexpr (config::kWolapiEnabled) {
    if (TheSession().Type == GAME_INTERNET &&
        TheNetwork().wolapi() != nullptr &&
        engine::platform::SystemMilliseconds() >
            TheNetwork().wolapi()->dwTimeNextWolapiPump) {
      TheNetwork().wolapi()->pChat->PumpMessages();
      TheNetwork().wolapi()->dwTimeNextWolapiPump =
          engine::platform::SystemMilliseconds() + WOLAPIPUMPWAIT;
    }
  }
}

}  // namespace

/***********************************************************************************************
 * Get_Scenario_File_From_Host -- Initiates download of scenario file from game
 *host           *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    ptr to buffer to copy file name into * game type - 0 for modem/null
 *modem, 1 otherwise                                   *
 *                                                                                             *
 * OUTPUT:   true if file successfully downloaded *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 8/22/96 3:06PM ST : Created *
 *=============================================================================================*/
bool Get_Scenario_File_From_Host(std::span<char> return_name, size_t dest_size,
                                 int gametype) {
  // WWDebugString ("RA95 - In Get_Scenario_From_Host\n");

  int file_length = 0;

  SerialPacketType send_packet{};

  send_packet.Command = SERIAL_REQ_SCENARIO;
  SerialPacketType receive_packet{};
  receive_packet.Command = SERIAL_LAST_COMMAND;
  GlobalPacketType net_send_packet{};
  GlobalPacketType net_receive_packet{};
  int packet_len = 0;
  uint16_t product_id = 0;

  engine::net::IPXAddressClass sender_address;

  engine::platform::Countdown<engine::platform::SystemTickSource>
      response_timer;  // timeout timer for waiting for responses

  /*
  ** Send the scenario request using guaranteed delivery.
  */
  if (!gametype) {
    base::FillBytes(base::ObjectBytes(send_packet), 0, sizeof(send_packet));
    send_packet.Command = SERIAL_REQ_SCENARIO;
    TheNetwork().null_modem().Send_Message(base::ObjectBytes(send_packet),
                                           sizeof(send_packet), 1);
  } else {
    base::FillBytes(base::ObjectBytes(net_send_packet), 0,
                    sizeof(net_send_packet));
    net_send_packet.Command = NET_REQ_SCENARIO;
    TheNetwork().ipx().Send_Global_Message(base::ObjectBytes(net_send_packet),
                                           sizeof(net_send_packet), 1,
                                           &TheSession().HostAddress);
  }

  // WWDebugString ("RA95 - Waiting for response from host\n");

  /*
  ** Wait for host to respond with a file info packet
  */
  response_timer.Set(RESPONSE_TIMEOUT);
  if (!gametype) {
    do {
      TheNetwork().null_modem().Service();

      if ((TheNetwork().null_modem().Get_Message(
               base::ObjectBytes(receive_packet), &packet_len) > 0) &&
          (receive_packet.Command == SERIAL_FILE_INFO)) {
        base::SafeCopy(
            return_name.first(std::min(return_name.size(), dest_size)),
            receive_packet.data<SerialPacketType::ScenarioInfoData>()
                .ShortFileName);
        file_length = static_cast<int>(
            receive_packet.data<SerialPacketType::ScenarioInfoData>()
                .FileLength);
        break;
      }

    } while (response_timer.HasTimeLeft());
  } else {
    do {
      TheNetwork().ipx().Service();
      int receive_packet_length = sizeof(net_receive_packet);
      if (TheNetwork().ipx().Get_Global_Message(
              base::ObjectBytes(net_receive_packet), &receive_packet_length,
              &sender_address, &product_id) &&
          (net_receive_packet.Command == NET_FILE_INFO &&
           sender_address == TheSession().HostAddress)) {
        // WWDebugString ("RA95 - Got packet from host\n");
        base::SafeCopy(
            return_name.first(std::min(return_name.size(), dest_size)),
            net_receive_packet.data<GlobalPacketType::ScenarioInfoData>()
                .ShortFileName);
        file_length = static_cast<int>(
            net_receive_packet.data<GlobalPacketType::ScenarioInfoData>()
                .FileLength);
        // WWDebugString ("RA95 - Got file info packet from host\n");
        break;
      }

      PumpWolapi();
    } while (response_timer.HasTimeLeft());
  }

  // char rt[80];
  // sprintf (rt, "RA95 - response_timer = %d\n", response_timer );
  // WWDebugString (rt);

  /*
  ** If we timed out then something horrible has happened to the other player so
  *just
  ** return failure.
  */
  if (response_timer.IsFinished()) {
    return false;
  }

  //	debugprint( "about to download '%s'\n", return_name );

  /*
  ** Receive the file from the host
  */
  return Receive_Remote_File(return_name.data(), file_length, gametype);
}

/***********************************************************************************************
 * Receive_Remote_File -- Handles incoming file download packets from the game
 *host            *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    file name to save as * length of file to expect * game type - 0 for
 *modem/null modem, 1 otherwise                                   *
 *                                                                                             *
 * OUTPUT:   true if file downloaded was completed *
 *                                                                                             *
 * WARNINGS: This fuction can modify the file name passed in *
 *                                                                                             *
 * HISTORY: * 8/22/96 3:07PM ST : Created *
 *=============================================================================================*/
bool Receive_Remote_File(const char* file_name, int file_length, int gametype) {
  // WWDebugString ("RA95 - In Receive_Remote_File\n");
  PixelView& view = TheScreen().visible_view();
  uint16_t product_id = 0;
  engine::net::IPXAddressClass sender_address;

  /*
  ** Dialog & button dimensions
  */
  const int d_dialog_w = 400;                             // dialog width
  const int d_dialog_h = 180;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (400 - d_dialog_h) / 2;          // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_cancel_w = config::kIsEnglish ? 80 : 100;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_dialog_y + d_dialog_h - 40;

  const int d_progress_w = 200;
  const int d_progress_h = 20;
  const int d_progress_x = (view.width() / 2) - (d_progress_w / 2);
  const int d_progress_y = d_dialog_y + 90;

  int width = 0;
  int height = 0;

  // Format_Window_String inserts line breaks in place, so format a copy
  // rather than the shared string table.
  std::string info_string(TextString(TXT_RECEIVING_SCENARIO));

  Format_Window_String(
      TextFontStyle(FontType::k6PointGradient,
                    TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW),
      std::span(info_string), view.height(), width, height);

  /*
  ** Button Enumerations
  */
  constexpr int kButtonCancel = 100;
  constexpr int kButtonProgress = 101;

  /*
  ** Buttons
  */
  // TextButton *buttons;
  // // button list

  TextButton cancelbtn(kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
                       TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                       // The German and French captions outgrow the button, so
                       // those builds let it size itself to the text.
                       base::Point{d_cancel_x, d_cancel_y},
                       config::kIsEnglish ? d_cancel_w : -1,
                       config::kIsEnglish ? d_cancel_h : -1);

  Gauge progress_meter(kButtonProgress, base::Rect{d_progress_x, d_progress_y,
                                                   d_progress_w, d_progress_h});

  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_PROGRESS = 1,
    REDRAW_BUTTONS = 2,
    REDRAW_BACKGROUND = 3,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  bool process = true;
  RedrawType display = REDRAW_ALL;  // redraw level
  bool return_code = false;
  int update_time = 0;

  RemoteFileTransferType receive_packet{.Command = SERIAL_LAST_COMMAND,
                                        .BlockNumber = 0,
                                        .BlockLength = 0,
                                        .RawData = {}};

  int last_received_block = -1;  // No blocks received yet
  int total_length = 0;
  int packet_len = 0;

  /*
  ** If the file name is already in use, use the temp file name
  */
  std::string save_file_name;
  if (GameFileExists(file_name)) {
    save_file_name = "DOWNLOAD.TMP";
  } else {
    save_file_name = std::string(file_name);
  }

  /*
  ** If the file already exists then delete it and re-create it.
  */
  std::error_code remove_error;
  std::filesystem::remove(save_file_name, remove_error);

  /*
  ** Open the file for write
  */
  const auto save_file = OpenDiskFile(save_file_name, FileAccess::kWrite);
  if (!save_file) {
    // The open failed (a full disk, a read-only directory, ...); there is
    // no stream to receive the incoming blocks into, so bail out rather
    // than run the rest of the transfer as a no-op.
    return false;
  }

  game::GadgetList commands;
  commands.Add(cancelbtn);  // button list

  progress_meter.SetMaximum(100);  // Max is 100%
  progress_meter.SetValue(0);      // Current is 0%

  /*
  ** Wait for all the blocks to arrive
  */

  do {

    PumpWolapi();

    if (display != REDRAW_NONE) {
      if (display >= REDRAW_BACKGROUND) {
        game::TheMouse().Hide();
        /*
        ** Redraw backgound & dialog box
        */
        Load_Title_Page(true);
        Set_Palette(ThePalettes().title_palette());

        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*
        ** Dialog & Field labels
        */
        Draw_Caption(view, TXT_NONE, d_dialog_x, d_dialog_y, d_dialog_w);

        TextPrinter(
            view, {Get_Color_Scheme(), game::kTransparentBlack,
                   FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW})
            .Print(info_string.c_str(),
                   {d_dialog_cx - (width / 2), d_dialog_y + 50});

        game::TheMouse().Show();
      }

      if (display >= REDRAW_BUTTONS) {
        commands.DrawAll(view);
      }

      if (display >= REDRAW_PROGRESS) {
        progress_meter.DrawIfNeeded(view, true);
      }

      display = REDRAW_NONE;
    }

    if (!gametype) {
      TheNetwork().null_modem().Service();

      if ((TheNetwork().null_modem().Get_Message(
               base::ObjectBytes(receive_packet), &packet_len) > 0) &&
          (receive_packet.Command == SERIAL_FILE_CHUNK) &&
          (receive_packet.BlockNumber == last_received_block + 1)) {
        save_file->Write(receive_packet.RawData, receive_packet.BlockLength);
        total_length += receive_packet.BlockLength;
        last_received_block++;

        update_time++;
        if (update_time > 7) {
          progress_meter.SetValue(total_length * 100 / file_length);
          display = REDRAW_PROGRESS;
          update_time = 0;
        }

        if (total_length >= file_length) {
          process = false;
          return_code = true;
          progress_meter.SetValue(100);
          progress_meter.DrawIfNeeded(view, true);
        }
      }

    } else {
      TheNetwork().ipx().Service();

      int receive_packet_len = sizeof(receive_packet);
      if (TheNetwork().ipx().Get_Global_Message(
              base::ObjectBytes(receive_packet), &receive_packet_len,
              &sender_address, &product_id) &&
          (receive_packet.Command == SERIAL_FILE_CHUNK &&
           sender_address == TheSession().HostAddress) &&
          (receive_packet.BlockNumber == last_received_block + 1)) {
        save_file->Write(receive_packet.RawData, receive_packet.BlockLength);
        total_length += receive_packet.BlockLength;
        last_received_block++;

        update_time++;
        if (update_time > 7) {
          progress_meter.SetValue(total_length * 100 / file_length);
          display = REDRAW_PROGRESS;
          update_time = 0;
        }

        if (total_length >= file_length) {
          process = false;
          return_code = true;
          progress_meter.SetValue(100);
          progress_meter.DrawIfNeeded(view, true);
        }
      }
    }

    if (process) {
      const engine::window::KeyNumber input = commands.Input(view).key;

      /*
      ---------------------------- Process input ----------------------------
      */
      switch (static_cast<int>(input)) {
        /*
        ** Cancel. Just return to the main menu
        */
        case engine::window::KN_ESC:
        case engine::window::ButtonKey(kButtonCancel):
          process = false;
          return_code = false;
          break;
        default:
          break;
      }
    }

  } while (process);

  save_file->Flush();

  /*
  ** Update the internal list of scenarios to include the downloaded one so we
  *know about it
  **  for the next game.
  */
  TheSession().Read_Scenario_Descriptions();

  return return_code;
}

/***********************************************************************************************
 * Send_Remote_File -- Sends a file to game clients *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    File name *
 *                                                                                             *
 * OUTPUT:   true if file transfer was successfully completed * game type - 0
 *for modem/null modem, 1 otherwise                                   *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 8/22/96 3:09PM ST : Created *
 *=============================================================================================*/
bool Send_Remote_File(const char* file_name, int gametype) {
  // WWDebugString ("RA95 - In Send_Remote_File\n");
  PixelView& view = TheScreen().visible_view();

  /*
  ** Dialog & button dimensions
  */
  const int factor = view.width() == 320 ? 1 : 2;

  const int d_dialog_w = 240 * factor;                       // dialog width
  const int d_dialog_h = 90 * factor;                        // dialog height
  const int d_dialog_x = ((320 * factor) - d_dialog_w) / 2;  // dialog x-coord
  const int d_dialog_y = ((200 * factor) - d_dialog_h) / 2;  // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);     // center x-coord

  const int d_cancel_w = (config::kIsEnglish ? 40 : 50) * factor;
  const int d_cancel_h = 9 * factor;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_dialog_y + d_dialog_h - (20 * factor);

  const int d_progress_w = 100 * factor;
  const int d_progress_h = 10 * factor;
  const int d_progress_x = (view.width() / 2) - (d_progress_w / 2);
  const int d_progress_y = d_dialog_y + (45 * factor);

  int width = 0;
  int height = 0;

  // Format_Window_String inserts line breaks in place, so format a copy
  // rather than the shared string table.
  std::string info_string(TextString(TXT_SENDING_SCENARIO));

  engine::platform::Countdown<engine::platform::SystemTickSource>
      response_timer;  // timeout timer for waiting for responses

  Format_Window_String(
      TextFontStyle(FontType::k6PointGradient,
                    TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW),
      std::span(info_string), view.height(), width, height);

  /*
  ** Button Enumerations
  */
  constexpr int kButtonCancel = 100;
  constexpr int kButtonProgress = 101;

  /*
  ** Buttons
  */
  // TextButton *buttons;
  // // button list

  TextButton cancelbtn(kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
                       TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                       // The German and French captions outgrow the button, so
                       // those builds let it size itself to the text.
                       base::Point{d_cancel_x, d_cancel_y},
                       config::kIsEnglish ? d_cancel_w : -1,
                       config::kIsEnglish ? d_cancel_h : -1);

  Gauge progress_meter(kButtonProgress, base::Rect{d_progress_x, d_progress_y,
                                                   d_progress_w, d_progress_h});

  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_PROGRESS = 1,
    REDRAW_BUTTONS = 2,
    REDRAW_BACKGROUND = 3,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  bool process = true;
  RedrawType display = REDRAW_ALL;  // redraw level
  bool return_code = false;
  int update_time = 0;

  RemoteFileTransferType send_packet{.Command = SERIAL_FILE_CHUNK,
                                     .BlockNumber = 0,
                                     .BlockLength = 0,
                                     .RawData = {}};
  SerialPacketType file_info{};
  file_info.Command = SERIAL_FILE_INFO;
  GlobalPacketType net_file_info{};

  if (!GameFileExists(file_name)) {
    // WWDebugString ("RA95 - Error - could not find file to send to client\n");
    //		debugprint("RA95 - Error - could not find file to send to
    // client\n");
    return false;
  }
  int file_length = static_cast<int>(GameFileSize(file_name));

  response_timer.Set(RESPONSE_TIMEOUT);

  /*
  ** Send the file info to the remote machine(s)
  */
  if (!gametype) {
    file_info.Command = SERIAL_FILE_INFO;
    file_info.UpdateData<SerialPacketType::ScenarioInfoData>(
        [&](SerialPacketType::ScenarioInfoData& d) {
          base::SafeCopy(d.ShortFileName, file_name);
        });
    //	If we're sending an official map, always send it to 'download.tmp'.
    if (IsMissionCounterstrike(file_name) || IsMissionAftermath(file_name)) {
      file_info.UpdateData<SerialPacketType::ScenarioInfoData>(
          [&](SerialPacketType::ScenarioInfoData& d) {
            base::SafeCopy(d.ShortFileName, "DOWNLOAD.TMP");
          });
    }
    file_info.UpdateData<SerialPacketType::ScenarioInfoData>(
        [&](SerialPacketType::ScenarioInfoData& d) {
          d.FileLength = static_cast<unsigned>(file_length);
        });
    TheNetwork().null_modem().Send_Message(base::ObjectBytes(file_info),
                                           sizeof(file_info), 1);
    while (TheNetwork().null_modem().Num_Send() > 0 &&
           response_timer.HasTimeLeft()) {
      TheNetwork().null_modem().Service();
    }
  } else {
    net_file_info.Command = NET_FILE_INFO;
    net_file_info.UpdateData<GlobalPacketType::ScenarioInfoData>(
        [&](GlobalPacketType::ScenarioInfoData& d) {
          base::SafeCopy(d.ShortFileName, file_name);
        });
    //		debugprint( "Uploading '%s'\n", file_name );
    //	If we're sending an official map, always send it to 'download.tmp'.
    if (IsMissionCounterstrike(file_name) || IsMissionAftermath(file_name)) {
      net_file_info.UpdateData<GlobalPacketType::ScenarioInfoData>(
          [&](GlobalPacketType::ScenarioInfoData& d) {
            base::SafeCopy(d.ShortFileName, "DOWNLOAD.TMP");
          });
    }
    //		debugprint( "ShortFileName is '%s'\n",
    // net_file_info.data<GlobalPacketType::ScenarioInfoData>().ShortFileName );
    net_file_info.UpdateData<GlobalPacketType::ScenarioInfoData>(
        [&](GlobalPacketType::ScenarioInfoData& d) {
          d.FileLength = static_cast<unsigned>(file_length);
        });

    for (int i = 0; i < TheSession().RequestCount; i++) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(net_file_info), sizeof(GlobalPacketType), 1,
          &TheSession()
               .Players.at(base::At(TheSession().ScenarioRequests, i))
               ->Address);
    }

    while (TheNetwork().ipx().Global_Num_Send() > 0 &&
           response_timer.HasTimeLeft()) {
      TheNetwork().ipx().Service();
    }
  }

  const int max_chunk_size = MAX_SEND_FILE_PACKET_SIZE;
  const int total_blocks = (file_length + max_chunk_size - 1) / max_chunk_size;

  const auto send_file = OpenGameFile(file_name);
  if (!send_file) {
    // The open failed; there is nothing to read the blocks from, so bail
    // out here (see the matching comment in Receive_Remote_File) even
    // though the FILE_INFO packet announcing this transfer already went
    // out above.
    return false;
  }

  game::GadgetList commands;
  commands.Add(cancelbtn);  // button list

  progress_meter.SetMaximum(100);  // Max is 100%
  progress_meter.SetValue(0);      // Current is 0%

  int block_number = 0;

  while (process) {

    PumpWolapi();

    if (display != REDRAW_NONE) {
      if (display >= REDRAW_BACKGROUND) {
        game::TheMouse().Hide();
        /*
        ** Redraw backgound & dialog box
        */
        Load_Title_Page(true);
        Set_Palette(ThePalettes().title_palette());

        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        /*
        ** Dialog & Field labels
        */
        Draw_Caption(view, TXT_NONE, d_dialog_x, d_dialog_y, d_dialog_w);

        TextPrinter(
            view, {Get_Color_Scheme(), game::kTransparentBlack,
                   FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW})
            .Print(info_string.c_str(),
                   {d_dialog_cx - (width / 2), d_dialog_y + (25 * factor)});

        game::TheMouse().Show();
      }

      if (display >= REDRAW_BUTTONS) {
        commands.DrawAll(view);
      }

      if (display >= REDRAW_PROGRESS) {
        progress_meter.DrawIfNeeded(view, true);
      }

      display = REDRAW_NONE;
    }

    if (!gametype) {
      TheNetwork().null_modem().Service();

      if (block_number < total_blocks) {
        if (TheNetwork().null_modem().Num_Send() < 2) {
          send_packet.Command = SERIAL_FILE_CHUNK;
          send_packet.BlockNumber = static_cast<uint16_t>(block_number);
          send_packet.BlockLength =
              static_cast<uint16_t>(std::min(file_length, max_chunk_size));

          file_length -= send_packet.BlockLength;

          if (send_file->Read(send_packet.RawData, send_packet.BlockLength) ==
              send_packet.BlockLength) {
            TheNetwork().null_modem().Send_Message(
                base::ObjectBytes(send_packet), sizeof(send_packet), 1);
          }

          block_number++;

          update_time++;
          if (update_time > 7) {
            progress_meter.SetValue(block_number * 100 / total_blocks);
            display = REDRAW_PROGRESS;
            update_time = 0;
          }
        }
      } else {
        if (TheNetwork().null_modem().Num_Send() == 0) {
          process = false;
          return_code = true;
          progress_meter.SetValue(100);
          progress_meter.DrawIfNeeded(view, true);
        }
      }

    } else {
      TheNetwork().ipx().Service();

      if (block_number < total_blocks) {
        if (TheNetwork().ipx().Global_Num_Send() == 0) {
          send_packet.Command = SERIAL_FILE_CHUNK;
          send_packet.BlockNumber = static_cast<uint16_t>(block_number);
          send_packet.BlockLength =
              static_cast<uint16_t>(std::min(file_length, max_chunk_size));

          file_length -= send_packet.BlockLength;

          if (send_file->Read(send_packet.RawData, send_packet.BlockLength) ==
              send_packet.BlockLength) {
            for (int i = 0; i < TheSession().RequestCount; i++) {
              TheNetwork().ipx().Send_Global_Message(
                  base::ObjectBytes(send_packet), sizeof(send_packet), 1,
                  &TheSession()
                       .Players.at(base::At(TheSession().ScenarioRequests, i))
                       ->Address);
            }
          }

          block_number++;

          update_time++;
          if (update_time > 7) {
            progress_meter.SetValue(block_number * 100 / total_blocks);
            display = REDRAW_PROGRESS;
            update_time = 0;
          }
        }
      } else {
        if (TheNetwork().ipx().Global_Num_Send() == 0) {
          process = false;
          return_code = true;
          progress_meter.SetValue(100);
          progress_meter.DrawIfNeeded(view, true);
        }
      }
    }

    if (process) {
      const engine::window::KeyNumber input = commands.Input(view).key;

      /*
      ---------------------------- Process input ----------------------------
      */
      switch (static_cast<int>(input)) {
        /*
        ** Cancel. Just return to the main menu
        */
        case engine::window::KN_ESC:
        case engine::window::ButtonKey(kButtonCancel):
          process = false;
          return_code = false;
          break;
        default:
          break;
      }
    }
  }

  return return_code;
}

}  // namespace ra
