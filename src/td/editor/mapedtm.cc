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

/* $Header:   F:\projects\c&c\vcs\code\mapedtm.cpv   2.18   16 Oct 1995 16:52:16
 * JOE_BOSTIC  $ */
/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D    S T U D I O S        **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : MAPEDTM.CPP                              *
 *                                                                         *
 *                   Programmer : Bill Randolph                            *
 *                                                                         *
 *                   Start Date : December 7, 1994                         *
 *                                                                         *
 *                  Last Update : April 9, 1996 [BRR]                      *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 *   MapEditClass::Handle_Teams -- main team-dialog-handling function      *
 *   MapEditClass::Select_Team -- user selects a team from a list          *
 *   MapEditClass::Edit_Team -- user edits a team's options                *
 *   MapEditClass::Team_Members -- user picks makeup of a team             *
 *   MapEditClass::Build_Mission_list -- fills in mission list box         *
 *   MapEditClass::Draw_Member -- Draws a member of the team dialog box.   *
 *   MapEditClass::Team_Members -- Team members dialog                     *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/pooled.h"
#include "base/rect.h"
#include "base/strings/number_parse.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/text_window.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/object_heap.h"
#include "game/ui/edit_field.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "magic_enum/magic_enum.hpp"
#include "td/ai/team_type.h"
#include "td/assets/screen.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/editor/mapedit.h"
#include "td/map/world.h"
#include "td/objects/type.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/ui/dialog.h"
#include "td/ui/message_dialog.h"
#include "td/ui/ui_skin.h"

namespace td {

using enum engine::window::KeyNumber;

/***************************************************************************
 * MapEditClass::Handle_Teams -- main team-dialog-handling function        *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   12/08/1994 BR : Created.                                              *
 *=========================================================================*/
void MapEditClass::Handle_Teams(const char* caption) {
  /*------------------------------------------------------------------------
  Team dialog processing loop:
  - Invoke the team selection dialog. If a team's selected, break
    & return
  - If user wants to edit the current team, do so
  - If user wants to create new team, new a TeamType & edit it
  - If user wants to delete team, delete the current team
  - Keep looping until 'OK'
  ------------------------------------------------------------------------*/
  for (;;) {
    /*
    ............................. Select team .............................
    */
    const int rc = Select_Team(caption);

    /*
    ............................. 'OK'; break .............................
    */
    if (rc == 0) {
      break;
    }
    /*
          ............................... 'Edit'
       ................................
          */
    if (rc == 1 && CurTeam) {
      if (Edit_Team() == 0) {
        Changed = true;
      }
    } else {
      /*
      ................................ 'New' ................................
      */
      if (rc == 2) {
        /*
        ........................ Create a new team .........................
        */
        CurTeam = base::NewPooled<TeamType>();
        if (CurTeam) {
          /*
          ................... delete it if user cancels ...................
          */
          if (Edit_Team() == -1) {
            base::DeletePooled(CurTeam);
            CurTeam = nullptr;
          } else {
            Changed = true;
          }
        } else {
          /*
          ................. Unable to create; issue warning ..................
          */
          MessageDialog().Show("No more teams available.");
          TheScreen().hidden_page().view().Clear();
          Flag_To_Redraw(true);
          Render();
        }
      } else {
        /*
        .............................. 'Delete'
        ...............................
        */
        if ((rc == 3) && CurTeam) {
          CurTeam->Delete();
          CurTeam = nullptr;
        }
      }
    }
  }
}

/***************************************************************************
 * MapEditClass::Select_Team -- user selects a team from a list            *
 *                                                                         *
 *    Ŀ           *
 *                             Teams                                     *
 *        Ŀ               *
 *         Name     House    Class:Count,Class:Count                 *
 *         Name     House    Class:Count,Class:Count  Ĵ               *
 *         Name     House    Class:Count,Class:Count                  *
 *         Name     House    Class:Count,Class:Count                  *
 *                                                                    *
 *                                                                    *
 *                                                    Ĵ               *
 *                                                                   *
 *                       *
 *                                                                       *
 *          [Edit]        [New]        [Delete]      [OK]                *
 *                                                                       *
 *               *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      0 = OK, 1 = Edit, 2 = New, 3 = Delete                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      Uses HIDBUFF.                                                      *
 *                                                                         *
 * HISTORY:                                                                *
 *   12/08/1994 BR : Created.                                              *
 *=========================================================================*/
int MapEditClass::Select_Team(const char* caption) {
  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  constexpr base::Rect kDialog =
      base::Rect::CenteredIn(528, 290, Screen::kWidth, Screen::kHeight);
  constexpr int kDialogCx =
      kDialog.x() + (kDialog.width() / 2);  // coord of x-center

  constexpr int kTxt8H = 22;   // ht of 8-pt text
  constexpr int kMargin = 14;  // margin width/height

  constexpr int kListW = 500;
  constexpr int kListH = 208;
  constexpr int kListX = kDialog.x() + kMargin;
  constexpr int kListY = kDialog.y() + kMargin + kTxt8H;

  constexpr int kEditW = 90;
  constexpr int kEditH = 18;
  constexpr int kEditX = kDialog.x() + (kDialog.width() / 8) - (kEditW / 2);
  constexpr int kEditY = kDialog.bottom() - kMargin - kEditH;

  constexpr int kNewW = 90;
  constexpr int kNewH = 18;
  constexpr int kNewX = kDialog.x() + ((kDialog.width() / 8) * 3) - (kNewW / 2);
  constexpr int kNewY = kDialog.bottom() - kMargin - kNewH;

  constexpr int kDeleteW = 90;
  constexpr int kDeleteH = 18;
  constexpr int kDeleteX =
      kDialog.x() + ((kDialog.width() / 8) * 5) - (kDeleteW / 2);
  constexpr int kDeleteY = kDialog.bottom() - kMargin - kDeleteH;

  constexpr int kOkW = 90;
  constexpr int kOkH = 18;
  constexpr int kOkX = kDialog.x() + ((kDialog.width() / 8) * 7) - (kOkW / 2);
  constexpr int kOkY = kDialog.bottom() - kMargin - kOkH;

  constexpr int kTeamtxtLen = 43;  // max length of a team entry

  /*........................................................................
  Button enumerations:
  ........................................................................*/
  constexpr int kTeamList = 100;
  constexpr int kButtonEdit = 101;
  constexpr int kButtonNew = 102;
  constexpr int kButtonDelete = 103;
  constexpr int kButtonOk = 104;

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
  constexpr int kTeamNameSize = 255;
  // Text for each defined team; the list box points into it.
  std::vector<std::array<char, kTeamNameSize>> teamtext(
      base::ToSize(kTeamTypeMax + 1));
  bool edit_team = false;            // true = user wants to edit
  bool new_team = false;             // true = user wants to new
  bool del_team = false;             // true = user wants to new
  static const int tabs[] = {120, 180};  // list box tab stops
  char txt[10];
  //	int housetxt;

  /*........................................................................
  Buttons
  ........................................................................*/
  game::GadgetList commands;  // the button list

  game::ListBox teamlist(
      kUiSkin, kTeamList, base::Rect{kListX, kListY, kListW, kListH},
      FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      Hires_Retrieve("BTN-UP.SHP"), Hires_Retrieve("BTN-DN.SHP"));

  game::TextButton editbtn(kUiSkin, kButtonEdit, "Edit",
                           FontType::k6PointGradient,
                           TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                           base::Point{kEditX, kEditY}, kEditW, kEditH);

  game::TextButton newbtn(kUiSkin, kButtonNew, "New", FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{kNewX, kNewY}, kNewW, kNewH);

  game::TextButton deletebtn(
      kUiSkin, kButtonDelete, "Delete", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kDeleteX, kDeleteY}, kDeleteW, kDeleteH);

  game::TextButton okbtn(kUiSkin, kButtonOk, TXT_OK, FontType::k6PointGradient,
                         TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                         base::Point{kOkX, kOkY}, kOkW, kOkH);

  PixelView& view = TheScreen().visible_view();

  /*
  ........................... Fill in team names ...........................
  */
  int def_idx = 0;  // default list index
  for (int i = 0; i < TheObjectHeaps().team_type().Count(); i++) {
    /*
    ................... Generate string for this team .....................
    */
    // teamtext[i] = (char *)HidPage.buffer()->Get_Buffer() +
    // TEAMTXT_LEN * i;
    const std::span<char> team_name(teamtext.at(base::ToSize(i)));

    /*
    ........................ Fill in name & house .........................
    */
    base::SafeCopy(team_name,
                   TheObjectHeaps().team_type().ActiveAt(i)->IniName);
    base::SafeAppend(team_name, "\t");
    base::SafeAppend(team_name,
                     HouseTypeClass::As_Reference(
                         TheObjectHeaps().team_type().ActiveAt(i)->house())
                         .Suffix);
    base::SafeAppend(team_name, "\t");

    /*
    ................ Fill in class & count for all classes ................
    */
    for (int j = 0; std::cmp_less(
             j, TheObjectHeaps().team_type().ActiveAt(i)->member_count());
         j++) {
      absl::SNPrintF(
          txt, sizeof(txt), "%s:%d",
          base::At(TheObjectHeaps().team_type().ActiveAt(i)->members(), j)
              .type->IniName,
          base::At(TheObjectHeaps().team_type().ActiveAt(i)->members(), j)
              .quantity);

      /*..................................................................
      Add entry if there's room; break otherwise
      (+ 3 for the ", " and the NULL; +3 again for the "..." for the next
      entry)
      ..................................................................*/
      if (std::string_view(txt).size() +
              std::string_view(team_name.data()).size() + 6 <
          kTeamtxtLen) {
        if (j > 0) {
          base::SafeAppend(team_name, ", ");
        }
        base::SafeAppend(team_name, txt);
      } else {
        base::SafeAppend(team_name, "...");
        break;
      }
    }

    /*
    .................. Set def_idx if this is CurTeam .....................
    */
    if (TheObjectHeaps().team_type().ActiveAt(i) == CurTeam) {
      def_idx = i;
    }

    /*
    ........................... Add to list box ...........................
    */
    teamlist.AddItem(team_name.data());
  }

  /*
  ....................... Set CurTeam if it isn't ..........................
  */
  if (TheObjectHeaps().team_type().Count() == 0) {
    CurTeam = nullptr;
  } else {
    if (!CurTeam) {
      CurTeam = TheObjectHeaps().team_type().ActiveAt(def_idx);
    }
  }

  /*
  ............................ Create the list .............................
  */
  commands.Add(teamlist);
  commands.Add(editbtn);
  commands.Add(newbtn);
  commands.Add(deletebtn);
  commands.Add(okbtn);

  /*
  ------------------------ Init tab stops for list -------------------------
  */
  teamlist.set_tabs(tabs);

  /*
  -------------------------- Main Processing Loop --------------------------
  */
  RedrawType display = REDRAW_ALL;  // requested redraw level
  bool process = true;              // loop while true
  while (process) {

    /*
    ........................ Invoke game callback .........................
    */
    Call_Back();

    /*
    ...................... Refresh display if needed ......................
    */
    if (display != REDRAW_NONE) {
      /*
      ...................... Display the dialog box ......................
      */
      game::TheMouse().Hide();
      if (display >= REDRAW_BACKGROUND) {
        Dialog_Box(view, kDialog.x(), kDialog.y(), kDialog.width(),
                   kDialog.height());
        Draw_Caption(view, TXT_NONE, kDialog.x(), kDialog.y(), kDialog.width());

        /*
        ....................... Draw the captions .......................
        */
        TextPrinter(
            view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                   TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW})
            .Print(caption, {kDialogCx, kDialog.y() + kMargin});
      }
      /*
      ........................ Redraw the buttons ........................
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
    const engine::window::KeyNumber input =
        commands.Input(view).key;  // user input

    /*
    ............................ Process input ............................
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kTeamList):
        def_idx = teamlist.selected_index();
        if (def_idx < TheObjectHeaps().team_type().Count()) {
          CurTeam = TheObjectHeaps().team_type().ActiveAt(def_idx);
        }
        break;

      case engine::window::ButtonKey(kButtonEdit):
        if (CurTeam) {  // only allow if there's one selected
          process = false;
          edit_team = true;
        }
        break;

      case engine::window::ButtonKey(kButtonNew):
        process = false;
        new_team = true;
        break;

      case engine::window::ButtonKey(kButtonDelete):
        process = false;
        del_team = true;
        break;

      case KN_RETURN:
      case engine::window::ButtonKey(kButtonOk):
        process = false;
        break;
      default:
        break;
    }
  }

  /*
  --------------------------- Redraw the display ---------------------------
  */
  TheScreen().hidden_page().view().Clear();
  Flag_To_Redraw(true);
  Render();

  if (edit_team) {
    return 1;
  }
  if (new_team) {
    return 2;
  }
  if (del_team) {
    return 3;
  }
  return 0;
}

/***************************************************************************
 * MapEditClass::Edit_Team -- user edits a team's options                  *
 *                                                                         *
 *  Ŀ      *
 *                           Team Editor                                 *
 *                                                                       *
 *              Name ______               [Roundabout]                   *
 *          Priority ______  [   GDI   ]  [Learning  ]                   *
 *           Max Num ______  [   NOD   ]  [Suicide   ]                   *
 *          Init Num ______               [Autocreate]                   *
 *              Fear ______               [Mercenary ]                   *
 *                                        [Prebuild  ]                   *
 *                                        [Reinforce ]                   *
 *                                                                       *
 *    Ŀ             Ŀ        *
 *                       ^                                ^        *
 *                       Ĵ  [Add >>]                      Ĵ        *
 *                          [Insert]                               *
 *                          [Delete]                               *
 *                       Ĵ    ____                        Ĵ        *
 *                       v                                v        *
 *                         *
 *                                                                       *
 *          [Members]          [Cancel]           [OK]                   *
 *                                                                       *
 *        *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      0 = OK, -1 = cancel                                                *
 *                                                                         *
 * WARNINGS:                                                               *
 *      CurTeam must NOT be NULL when this function is called.             *
 *      This routine invokes the Members dialog, which uses HIDBUFF.       *
 *                                                                         *
 * HISTORY:                                                                *
 *   12/08/1994 BR : Created.                                              *
 *=========================================================================*/
int MapEditClass::Edit_Team() {
  /*........................................................................
  Dialog & button dimensions
  ........................................................................*/
  constexpr base::Rect kDialog =
      base::Rect::CenteredIn(516, 376, Screen::kWidth, Screen::kHeight);
  constexpr int kDialogCx = kDialog.x() + (kDialog.width() / 2);

  constexpr int kTxt8H = 22;
  constexpr int kMargin = 14;

  constexpr int kNameW = 120;
  constexpr int kNameH = 18;
  constexpr int kNameX = kDialog.x() + kMargin + 100;
  constexpr int kNameY = kDialog.y() + kMargin + kTxt8H;

  constexpr int kPriorityW = 120;
  constexpr int kPriorityH = 18;
  constexpr int kPriorityX = kDialog.x() + kMargin + 100;
  constexpr int kPriorityY = kNameY + kNameH;

  constexpr int kMaxnumW = 120;
  constexpr int kMaxnumH = 18;
  constexpr int kMaxnumX = kDialog.x() + kMargin + 100;
  constexpr int kMaxnumY = kPriorityY + kPriorityH;

  constexpr int kInitnumW = 120;
  constexpr int kInitnumH = 18;
  constexpr int kInitnumX = kDialog.x() + kMargin + 100;
  constexpr int kInitnumY = kMaxnumY + kMaxnumH;

  constexpr int kFearW = 120;
  constexpr int kFearH = 18;
  constexpr int kFearX = kDialog.x() + kMargin + 100;
  constexpr int kFearY = kInitnumY + kInitnumH;

  constexpr int kGdiW = 100;
  constexpr int kGdiH = 18;
  constexpr int kGdiX = kNameX + kNameW + kMargin;
  constexpr int kGdiY = kNameY + kNameH + (kNameH / 2);

  constexpr int kNodW = 100;
  constexpr int kNodH = 18;
  constexpr int kNodX = kNameX + kNameW + kMargin;
  constexpr int kNodY = kGdiY + kGdiH;

  constexpr int kNeuW = 100;
  constexpr int kNeuH = 18;
  constexpr int kNeuX = kNameX + kNameW + kMargin;
  constexpr int kNeuY = kNodY + kNodH;

  constexpr int kMulti1W = 50;
  constexpr int kMulti1H = 18;
  constexpr int kMulti1X = kGdiX;
  constexpr int kMulti1Y = kGdiY;

  constexpr int kMulti2W = 50;
  constexpr int kMulti2H = 18;
  constexpr int kMulti2X = kGdiX + kMulti2W;
  constexpr int kMulti2Y = kGdiY;

  constexpr int kMulti3W = 50;
  constexpr int kMulti3H = 18;
  constexpr int kMulti3X = kNodX;
  constexpr int kMulti3Y = kNodY;

  constexpr int kMulti4W = 50;
  constexpr int kMulti4H = 18;
  constexpr int kMulti4X = kNodX + kMulti4W;
  constexpr int kMulti4Y = kNodY;

  constexpr int kRoundaboutW = 130;
  constexpr int kRoundaboutH = 18;
  constexpr int kRoundaboutX = kDialog.right() - kMargin - kRoundaboutW;
  constexpr int kRoundaboutY = kDialog.y() + kMargin + kTxt8H - 10;

  constexpr int kLearningW = kRoundaboutW;
  constexpr int kLearningH = 18;
  constexpr int kLearningX = kRoundaboutX;
  constexpr int kLearningY = kRoundaboutY + kRoundaboutH;

  constexpr int kSuicideW = kRoundaboutW;
  constexpr int kSuicideH = 18;
  constexpr int kSuicideX = kRoundaboutX;
  constexpr int kSuicideY = kLearningY + kLearningH;

  constexpr int kAutocreateW = kRoundaboutW;
  constexpr int kAutocreateH = 18;
  constexpr int kAutocreateX = kRoundaboutX;
  constexpr int kAutocreateY = kSuicideY + kSuicideH;

  constexpr int kMercenaryW = kRoundaboutW;
  constexpr int kMercenaryH = 18;
  constexpr int kMercenaryX = kRoundaboutX;
  constexpr int kMercenaryY = kAutocreateY + kAutocreateH;

  constexpr int kPrebuiltW = kRoundaboutW;
  constexpr int kPrebuiltH = 18;
  constexpr int kPrebuiltX = kRoundaboutX;
  constexpr int kPrebuiltY = kMercenaryY + kMercenaryH;

  constexpr int kReinforceW = kRoundaboutW;
  constexpr int kReinforceH = 18;
  constexpr int kReinforceX = kRoundaboutX;
  constexpr int kReinforceY = kPrebuiltY + kPrebuiltH;

  constexpr int kMission1W = 180;
  constexpr int kMission1H = 128;
  constexpr int kMission1X = kDialog.x() + kMargin;
  constexpr int kMission1Y = kReinforceY + kReinforceH + kMargin;

  constexpr int kMission2W = 180;
  constexpr int kMission2H = 128;
  constexpr int kMission2X = kDialog.right() - kMargin - kMission2W;
  constexpr int kMission2Y = kMission1Y;

  constexpr int kAddW = 100;
  constexpr int kAddH = 18;
  constexpr int kAddX = kMission1X + kMission1W + kMargin;
  constexpr int kAddY = kMission1Y + kAddH;

  constexpr int kInsertW = 100;
  constexpr int kInsertH = 18;
  constexpr int kInsertX = kMission1X + kMission1W + kMargin;
  constexpr int kInsertY = kAddY + kAddH;

  constexpr int kDelW = 100;
  constexpr int kDelH = 18;
  constexpr int kDelX = kMission1X + kMission1W + kMargin;
  constexpr int kDelY = kInsertY + kInsertH;

  constexpr int kArgW = 100;
  constexpr int kArgH = 18;
  constexpr int kArgX = kMission1X + kMission1W + kMargin;
  constexpr int kArgY = kDelY + kDelH;

  constexpr int kMembersW = 100;
  constexpr int kMembersH = 18;
  constexpr int kMembersX =
      kDialog.x() + (kDialog.width() / 6) - (kMembersW / 2);
  constexpr int kMembersY = kDialog.bottom() - kMargin - kMembersH;

  constexpr int kCancelW = 100;
  constexpr int kCancelH = 18;
  constexpr int kCancelX =
      kDialog.x() + ((kDialog.width() / 6) * 3) - (kCancelW / 2);
  constexpr int kCancelY = kDialog.bottom() - kMargin - kCancelH;

  constexpr int kOkW = 100;
  constexpr int kOkH = 18;
  constexpr int kOkX = kDialog.x() + ((kDialog.width() / 6) * 5) - (kOkW / 2);
  constexpr int kOkY = kDialog.bottom() - kMargin - kOkH;

  /*........................................................................
  Button enumerations:
  ........................................................................*/
  constexpr int kButtonName = 100;
  constexpr int kButtonRecruit = 101;
  constexpr int kButtonMaxnum = 102;
  constexpr int kButtonInitnum = 103;
  constexpr int kButtonFear = 104;
  constexpr int kButtonGdi = 105;
  constexpr int kButtonNod = 106;
  constexpr int kButtonNeu = 107;
  [[maybe_unused]] constexpr int kButtonJp = 108;  // placeholder
  constexpr int kButtonMulti1 = 109;
  constexpr int kButtonMulti2 = 110;
  constexpr int kButtonMulti3 = 111;
  constexpr int kButtonMulti4 = 112;
  [[maybe_unused]] constexpr int kButtonMulti5 = 113;
  [[maybe_unused]] constexpr int kButtonMulti6 = 114;
  constexpr int kButtonRoundabout = 115;
  constexpr int kButtonLearning = 116;
  constexpr int kButtonSuicide = 117;
  constexpr int kButtonAuto = 118;
  constexpr int kButtonMercenary = 119;
  constexpr int kButtonPrebuilt = 120;
  constexpr int kButtonReinforce = 121;
  constexpr int kButtonMission1 = 122;
  constexpr int kButtonMission2 = 123;
  constexpr int kButtonAdd = 124;
  constexpr int kButtonInsert = 125;
  constexpr int kButtonDel = 126;
  constexpr int kButtonArg = 127;
  constexpr int kButtonMembers = 128;
  constexpr int kButtonOk = 129;
  constexpr int kButtonCancel = 130;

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
  Dialog variables:
  ........................................................................*/
  bool cancel = false;  // true = user cancels
  char name_buf[12];
  char recr_buf[4];
  char maxnum_buf[4];
  char initnum_buf[4];
  char fear_buf[4];
  TeamMission missions[TeamType::kMaxMissions];
  char missionbuf[TeamType::kMaxMissions][20];

  char arg_buf[4] = {0};
  static const int tabs[] = {130, 180};  // list box tab stops
  int i = 0;

  /*........................................................................
  Buttons:
  ........................................................................*/
  game::EditField name_edt(
      kUiSkin, kButtonName, name_buf, 8, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW, base::Point{kNameX, kNameY}, kNameW,
      kNameH, game::EditField::kAlphanumeric);

  game::EditField recr_edt(
      kUiSkin, kButtonRecruit, recr_buf, 3, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW, base::Point{kPriorityX, kPriorityY},
      kPriorityW, kPriorityH, game::EditField::kNumeric);

  game::EditField maxnum_edt(
      kUiSkin, kButtonMaxnum, maxnum_buf, 3, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW, base::Point{kMaxnumX, kMaxnumY},
      kMaxnumW, kMaxnumH, game::EditField::kNumeric);

  game::EditField initnum_edt(
      kUiSkin, kButtonInitnum, initnum_buf, 3, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW, base::Point{kInitnumX, kInitnumY},
      kInitnumW, kInitnumH, game::EditField::kNumeric);

  game::EditField fear_edt(
      kUiSkin, kButtonFear, fear_buf, 3, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW, base::Point{kFearX, kFearY}, kFearW,
      kFearH, game::EditField::kNumeric);

  game::TextButton gdibtn(kUiSkin, kButtonGdi, "GDI", FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{kGdiX, kGdiY}, kGdiW, kGdiH);

  game::TextButton nodbtn(kUiSkin, kButtonNod, "NOD", FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{kNodX, kNodY}, kNodW, kNodH);

  game::TextButton neubtn(kUiSkin, kButtonNeu, "NEUTRAL",
                          FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{kNeuX, kNeuY}, kNeuW, kNeuH);

  const game::TextButton multi1btn(
      kUiSkin, kButtonMulti1, "M1", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kMulti1X, kMulti1Y}, kMulti1W, kMulti1H);

  const game::TextButton multi2btn(
      kUiSkin, kButtonMulti2, "M2", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kMulti2X, kMulti2Y}, kMulti2W, kMulti2H);

  const game::TextButton multi3btn(
      kUiSkin, kButtonMulti3, "M3", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kMulti3X, kMulti3Y}, kMulti3W, kMulti3H);

  const game::TextButton multi4btn(
      kUiSkin, kButtonMulti4, "M4", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kMulti4X, kMulti4Y}, kMulti4W, kMulti4H);

  game::TextButton roundbtn(
      kUiSkin, kButtonRoundabout, "Roundabout", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kRoundaboutX, kRoundaboutY}, kRoundaboutW, kRoundaboutH);

  game::TextButton learnbtn(
      kUiSkin, kButtonLearning, "Learning", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kLearningX, kLearningY}, kLearningW, kLearningH);

  game::TextButton suicidebtn(
      kUiSkin, kButtonSuicide, "Suicide", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kSuicideX, kSuicideY}, kSuicideW, kSuicideH);

  game::TextButton autocreatebtn(
      kUiSkin, kButtonAuto, "Autocreate", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kAutocreateX, kAutocreateY}, kAutocreateW, kAutocreateH);

  game::TextButton mercbtn(
      kUiSkin, kButtonMercenary, "Mercenary", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kMercenaryX, kMercenaryY}, kMercenaryW, kMercenaryH);

  game::TextButton prebuiltbtn(
      kUiSkin, kButtonPrebuilt, "Prebuild", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kPrebuiltX, kPrebuiltY}, kPrebuiltW, kPrebuiltH);

  game::TextButton reinforcebtn(
      kUiSkin, kButtonReinforce, "Reinforce", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kReinforceX, kReinforceY}, kReinforceW, kReinforceH);

  game::ListBox missionlist1(
      kUiSkin, kButtonMission1,
      base::Rect{kMission1X, kMission1Y, kMission1W, kMission1H},
      FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      Hires_Retrieve("BTN-UP.SHP"), Hires_Retrieve("BTN-DN.SHP"));

  game::ListBox missionlist2(
      kUiSkin, kButtonMission2,
      base::Rect{kMission2X, kMission2Y, kMission2W, kMission2H},
      FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      Hires_Retrieve("BTN-UP.SHP"), Hires_Retrieve("BTN-DN.SHP"));

  game::TextButton addbtn(kUiSkin, kButtonAdd, "Add >>",
                          FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{kAddX, kAddY}, kAddW, kAddH);

  game::TextButton insertbtn(
      kUiSkin, kButtonInsert, "Insert", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kInsertX, kInsertY}, kInsertW, kInsertH);

  game::TextButton delbtn(kUiSkin, kButtonDel, "Delete",
                          FontType::k6PointGradient,
                          TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{kDelX, kDelY}, kDelW, kDelH);

  game::EditField arg_edt(
      kUiSkin, kButtonArg, arg_buf, 4, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW, base::Point{kArgX, kArgY}, kArgW, kArgH,
      game::EditField::kAlphanumeric);

  game::TextButton membersbtn(
      kUiSkin, kButtonMembers, "Members", FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kMembersX, kMembersY}, kMembersW, kMembersH);

  game::TextButton okbtn(kUiSkin, kButtonOk, TXT_OK, FontType::k6PointGradient,
                         TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                         base::Point{kOkX, kOkY}, kOkW, kOkH);

  game::TextButton cancelbtn(
      kUiSkin, kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kCancelX, kCancelY}, kCancelW, kCancelH);

  PixelView& view = TheScreen().visible_view();

  /*
  ........................... Copy team's state ............................
  */
  base::SafeCopy(name_buf, CurTeam->IniName);
  absl::SNPrintF(recr_buf, sizeof(recr_buf), "%d", CurTeam->recruit_priority());
  absl::SNPrintF(maxnum_buf, sizeof(maxnum_buf), "%d", CurTeam->max_teams());
  absl::SNPrintF(initnum_buf, sizeof(initnum_buf), "%d",
                 CurTeam->initial_count());
  absl::SNPrintF(fear_buf, sizeof(fear_buf), "%d", CurTeam->fear());
  int roundabout = CurTeam->is_roundabout() ? 1 : 0;
  int learning = CurTeam->is_learning() ? 1 : 0;
  int suicide = CurTeam->is_suicide() ? 1 : 0;
  HousesType house = CurTeam->house();
  int autocreate = CurTeam->is_autocreate() ? 1 : 0;
  int mercenary = CurTeam->is_mercenary() ? 1 : 0;
  int prebuilt = CurTeam->is_prebuilt() ? 1 : 0;
  int reinforce = CurTeam->is_reinforceable() ? 1 : 0;

  /*
  ......................... Fill in mission lists ..........................
  */
  for (const TeamMissionType mission :
       magic_enum::enum_values<TeamMissionType>()) {
    missionlist1.AddItem(TeamType::MissionName(mission));
  }

  int missioncount = CurTeam->mission_count();
  for (i = 0; i < missioncount; i++) {
    base::At(missions, i) = base::At(CurTeam->missions(), i);
  }
  Build_Mission_List(missioncount, missions, missionbuf, &missionlist2);

  int curmission = 0;  // currently-selected mission index
  if (missioncount) {
    if (base::At(missions, curmission).mission == TeamMissionType::kMove ||
        base::At(missions, curmission).mission == TeamMissionType::kUnload) {
      absl::SNPrintF(arg_buf, sizeof(arg_buf), "%c",
                     base::At(missions, curmission).argument + 'A');
    } else {
      absl::SNPrintF(arg_buf, sizeof(arg_buf), "%d",
                     base::At(missions, curmission).argument);
    }
  }
  missionlist2.set_tabs(tabs);

  /*
  ......................... Init the button states .........................
  */
  name_edt.SetBuffer(name_buf, 8);
  recr_edt.SetBuffer(recr_buf, 3);
  maxnum_edt.SetBuffer(maxnum_buf, 3);
  initnum_edt.SetBuffer(initnum_buf, 3);
  fear_edt.SetBuffer(fear_buf, 3);
  arg_edt.SetBuffer(arg_buf, 3);

  if (roundabout) {
    roundbtn.TurnOn();
  }
  if (learning) {
    learnbtn.TurnOn();
  }
  if (suicide) {
    suicidebtn.TurnOn();
  }
  if (autocreate) {
    autocreatebtn.TurnOn();
  }
  if (mercenary) {
    mercbtn.TurnOn();
  }
  if (reinforce) {
    reinforcebtn.TurnOn();
  }
  if (prebuilt) {
    prebuiltbtn.TurnOn();
  }

  /*
  ............................ Create the list .............................
  */
  game::GadgetList commands;
  commands.Add(okbtn);
  commands.Add(cancelbtn);
  commands.Add(membersbtn);

  commands.Add(name_edt);
  commands.Add(recr_edt);
  commands.Add(maxnum_edt);
  commands.Add(initnum_edt);
  commands.Add(fear_edt);

  commands.Add(gdibtn);
  commands.Add(nodbtn);
  commands.Add(neubtn);

  commands.Add(roundbtn);
  commands.Add(learnbtn);
  commands.Add(suicidebtn);
  commands.Add(autocreatebtn);
  commands.Add(mercbtn);
  commands.Add(prebuiltbtn);
  commands.Add(reinforcebtn);

  commands.Add(missionlist1);
  commands.Add(missionlist2);
  commands.Add(addbtn);
  commands.Add(insertbtn);
  commands.Add(delbtn);
  commands.Add(arg_edt);

  Set_House_Buttons(house, commands, kButtonGdi);

  /*
  -------------------------- Main Processing Loop --------------------------
  */
  RedrawType display = REDRAW_ALL;  // requested redraw level
  bool process = true;              // loop while true
  while (process) {

    /*
    ........................ Invoke game callback .........................
    */
    Call_Back();

    /*
    ...................... Refresh display if needed ......................
    */
    if (display != REDRAW_NONE) {
      /*
      ...................... Display the dialog box ......................
      */
      game::TheMouse().Hide();
      if (display >= REDRAW_BACKGROUND) {
        Dialog_Box(view, kDialog.x(), kDialog.y(), kDialog.width(),
                   kDialog.height());

        Draw_Caption(view, TXT_NONE, kDialog.x(), kDialog.y(), kDialog.width());
        /*
        ....................... Draw the captions .......................
        */
        const TextPrinter label(
            view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                   TPF_USE_GRAD_PAL | TPF_NOSHADOW});
        const TextPrinter right_label = label.With(TPF_RIGHT);
        label.With(TPF_CENTER)
            .Print("Team Edit", {kDialogCx, kDialog.y() + kMargin});

        right_label.Print("Name", {kNameX - 5, kNameY});

        right_label.Print("Priority", {kPriorityX - 5, kPriorityY});

        right_label.Print("Max Num", {kMaxnumX - 5, kMaxnumY});

        right_label.Print("Init Num", {kInitnumX - 5, kInitnumY});

        right_label.Print("Fear", {kFearX - 5, kFearY});
      }
      /*
      ........................ Redraw the buttons ........................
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
    const engine::window::KeyNumber input = commands.Input(view).key;

    /*
    ............................ Process input ............................
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonName):
      case engine::window::ButtonKey(kButtonRecruit):
      case engine::window::ButtonKey(kButtonMaxnum):
      case engine::window::ButtonKey(kButtonInitnum):
      case engine::window::ButtonKey(kButtonFear):
        break;

      /*..................................................................
      Toggle RoundAbout
      ..................................................................*/
      case engine::window::ButtonKey(kButtonRoundabout):
        if (roundabout) {
          roundabout = 0;
          roundbtn.TurnOff();
        } else {
          roundabout = 1;
          roundbtn.TurnOn();
        }
        break;

      /*..................................................................
      Toggle Learning
      ..................................................................*/
      case engine::window::ButtonKey(kButtonLearning):
        if (learning) {
          learning = 0;
          learnbtn.TurnOff();
        } else {
          learning = 1;
          learnbtn.TurnOn();
        }
        break;

      /*..................................................................
      Toggle Suicide
      ..................................................................*/
      case engine::window::ButtonKey(kButtonSuicide):
        if (suicide) {
          suicide = 0;
          suicidebtn.TurnOff();
        } else {
          suicide = 1;
          suicidebtn.TurnOn();
        }
        break;

      /*..................................................................
      Toggle Spy
      ..................................................................*/
      case engine::window::ButtonKey(kButtonAuto):
        if (autocreate) {
          autocreate = 0;
          autocreatebtn.TurnOff();
        } else {
          autocreate = 1;
          autocreatebtn.TurnOn();
        }
        break;

      /*..................................................................
      Toggle Mercenary
      ..................................................................*/
      case engine::window::ButtonKey(kButtonMercenary):
        if (mercenary) {
          mercenary = 0;
          mercbtn.TurnOff();
        } else {
          mercenary = 1;
          mercbtn.TurnOn();
        }
        break;

      case engine::window::ButtonKey(kButtonPrebuilt):
        if (prebuilt) {
          prebuilt = 0;
          prebuiltbtn.TurnOff();
        } else {
          prebuilt = 1;
          prebuiltbtn.TurnOn();
        }
        break;

      case engine::window::ButtonKey(kButtonReinforce):
        if (reinforce) {
          reinforce = 0;
          reinforcebtn.TurnOff();
        } else {
          reinforce = 1;
          reinforcebtn.TurnOn();
        }
        break;

      /*..................................................................
      Select a Mission on the left-hand mission list
      ..................................................................*/
      case engine::window::ButtonKey(kButtonMission1):
        break;

      /*..................................................................
      Select a Mission on the right-hand mission list; update the Argument
      field to reflect the current value
      ..................................................................*/
      case engine::window::ButtonKey(kButtonMission2):
        if (missionlist2.Count() > 0 &&
            missionlist2.selected_index() != curmission) {
          curmission = missionlist2.selected_index();
          if (base::At(missions, curmission).mission ==
                  TeamMissionType::kMove ||
              base::At(missions, curmission).mission ==
                  TeamMissionType::kUnload) {
            absl::SNPrintF(arg_buf, sizeof(arg_buf), "%c",
                           base::At(missions, curmission).argument + 'A');
          } else {
            absl::SNPrintF(arg_buf, sizeof(arg_buf), "%d",
                           base::At(missions, curmission).argument);
          }
          arg_edt.SetBuffer(arg_buf, 3);
        }
        break;

      /*..................................................................
      Copy mission from left list box to right list box
      ..................................................................*/
      case engine::window::ButtonKey(kButtonAdd):
      case engine::window::ButtonKey(kButtonInsert):
        if (missioncount < TeamType::kMaxMissions) {
          /*
          ** Set 'i' to the position we're going to add into; this will
          ** be just AFTER the current item if we're adding, and it will
          ** be the current item if we're inserting.
          */
          if (input == engine::window::ButtonKey(kButtonAdd)) {
            i = missionlist2.selected_index() + 1;
            i = std::max(i, 0);
            i = std::min(i, missioncount);
          } else {
            i = missionlist2.selected_index();
            i = std::max(i, 0);
            if (i >= missioncount && missioncount > 0) {
              i = missioncount - 1;
            }
          }

          /*
          ** Move all other missions forward in the array
          */
          for (int j = missioncount; j > i; j--) {
            base::At(missions, j) = base::At(missions, j - 1);
          }

          /*
          ** Set the Mission value based on 1st list box's index
          */
          base::At(missions, i).mission = static_cast<TeamMissionType>(
              static_cast<int>(TeamMissionType::kAttackBase) +
              missionlist1.selected_index());

          /*
          ** Set the missions argument field
          */
          if (base::At(missions, i).mission == TeamMissionType::kMove ||
              base::At(missions, i).mission == TeamMissionType::kUnload) {
            base::At(missions, i).argument =
                toupper(base::At(arg_buf, 0)) - 'A';
          } else {
            base::At(missions, i).argument =
                base::ParseIntegerOr<int>(arg_buf, 0);
          }
          missioncount++;

          /*
          ** Rebuild the list box from scratch
          */
          Build_Mission_List(missioncount, missions, missionbuf, &missionlist2);

          /*
          ** Update the list's current item index
          */
          missionlist2.SelectItem(i);
        }
        break;

      /*..................................................................
      Delete mission from right-hand list box
      ..................................................................*/
      case engine::window::ButtonKey(kButtonDel):
        if (missioncount > 0) {
          i = missionlist2.selected_index();
          if (i < 0 || i >= missioncount) {
            break;
          }

          /*
          ** Move all missions back in the array
          */
          for (int j = i; j < missioncount - 1; j++) {
            base::At(missions, j) = base::At(missions, j + 1);
          }
          missioncount--;

          /*
          ** Rebuild the list box from scratch
          */
          Build_Mission_List(missioncount, missions, missionbuf, &missionlist2);

          /*
          ** Update the list's current item index
          */
          if (i >= missioncount) {
            i--;
            i = std::max(i, 0);
            missionlist2.SelectItem(i);
          }
        }
        break;

      /*..................................................................
      Set house
      ..................................................................*/
      case engine::window::ButtonKey(kButtonGdi):
      case engine::window::ButtonKey(kButtonNod):
      case engine::window::ButtonKey(kButtonNeu):
      case engine::window::ButtonKey(kButtonMulti1):
      case engine::window::ButtonKey(kButtonMulti2):
      case engine::window::ButtonKey(kButtonMulti3):
      case engine::window::ButtonKey(kButtonMulti4):
        house = static_cast<HousesType>(ButtonId(input) - kButtonGdi);
        Set_House_Buttons(house, commands, kButtonGdi);
        break;

      /*..................................................................
      Invoke the members dialog
      ..................................................................*/
      case engine::window::ButtonKey(kButtonMembers):
        /*
        .................... Take editor focus away .....................
        */
        membersbtn.TurnOff();

        /*
        ....................... Invoke the dialog .......................
        */
        Team_Members(house);

        /*
        ............................ Redraw .............................
        */
        display = REDRAW_ALL;
        break;

      /*..................................................................
      OK: return
      ..................................................................*/
      case engine::window::ButtonKey(kButtonOk):
        cancel = false;
        process = false;
        break;

      /*..................................................................
      Cancel: return
      ..................................................................*/
      case engine::window::ButtonKey(kButtonCancel):
        cancel = true;
        process = false;
        break;

      /*..................................................................
      Pass all other events to the currently-active text editor
      ..................................................................*/
      default:
        break;
    }
  }

  /*
  --------------------------- Redraw the display ---------------------------
  */
  TheScreen().hidden_page().view().Clear();
  Flag_To_Redraw(true);
  Render();

  /*
  ------------------------- If cancel, just return -------------------------
  */
  if (cancel) {
    return (-1);
  }

  /*
  ------------------------ Save selections & return ------------------------
  */
  CurTeam->Set_Name(name_buf);
  CurTeam->set_recruit_priority(base::ParseIntegerOr<int>(recr_buf, 0));
  CurTeam->set_max_teams(base::ParseIntegerOr<int>(maxnum_buf, 0));
  CurTeam->set_initial_count(base::ParseIntegerOr<int>(initnum_buf, 0));
  CurTeam->set_is_roundabout(roundabout != 0);
  CurTeam->set_is_learning(learning != 0);
  CurTeam->set_is_suicide(suicide != 0);
  CurTeam->set_is_autocreate(autocreate != 0);
  CurTeam->set_is_prebuilt(prebuilt != 0);
  CurTeam->set_is_reinforceable(reinforce != 0);
  CurTeam->set_is_mercenary(mercenary != 0);
  CurTeam->set_house(house);
  CurTeam->ClearMissions();
  for (i = 0; i < missioncount; i++) {
    CurTeam->AddMission(base::At(missions, i));
  }

  return 0;
}

/***************************************************************************
 * MapEditClass::Team_Members -- user picks makeup of a team               *
 *                                                                         *
 * Team members are rendered in a 24 x 24 area; the Window coordinates     *
 * have to be set to this area when the object's 'Display()' routine is    *
 * called. Thus, the dialog's window coords have to be divisible by        *
 * 24. The height of the dialog is computed based on how many objects      *
 * there are in it.                                                        *
 *                                                                         *
 * 10 pixels are left between rows of objects, so the # of that type of    *
 * object can be displayed underneath the object.                          *
 *                                                                         *
 *  Ŀ                    *
 *                   Team Members                                        *
 *                                                                       *
 *    Ŀ                      *
 *                                                           *
 *    Ĵ                      *
 *                                                           *
 *    Ĵ                      *
 *                                                           *
 *    Ĵ                      *
 *                                                           *
 *    Ĵ                      *
 *                                                           *
 *    Ĵ                      *
 *                                                           *
 *                          *
 *                 [OK]      [Cancel]                                    *
 *                      *
 *                                                                         *
 * INPUT:                                                                  *
 *      house      house to display objects for                            *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      0 = OK, -1 = cancel                                                *
 *                                                                         *
 * WARNINGS:                                                               *
 *      CurTeam must NOT be NULL when this function is called.             *
 *      This routine uses HIDBUFF for data storage.                        *
 *                                                                         *
 * HISTORY:                                                                *
 *   12/07/1994 BR : Created.                                              *
 *=========================================================================*/
#define TEENSY_WEENSY
/*
**	Dialog & button dimensions
*/
constexpr int kDialogWidth = 608;
constexpr int kDialogCx = Screen::kWidth / 2;  // The dialog is centred.

constexpr int kTxt6H = 14;
constexpr int kMargin = 14;

#ifdef TEENSY_WEENSY
  // D_PICTURE_W = 32,
  // D_PICTURE_H = 24,
constexpr int kPictureW = 64;  // 9 pictures / row, 16 pixel margin on each side
constexpr int kPictureH = 48;
#else
  // D_PICTURE_W = 32,
  // D_PICTURE_H = 30,
constexpr int kPictureW = 64;
constexpr int kPictureH = 60;
#endif
constexpr int kRowH = (kPictureH + 6);

constexpr int kOkW = 100;
constexpr int kOkH = 18;
constexpr int kOkX = kDialogCx - 10 - kOkW;
constexpr int kOkY = 0;

constexpr int kCancelW = 100;
constexpr int kCancelH = 18;
constexpr int kCancelX = kDialogCx + 10;
constexpr int kCancelY = 0;

/***************************************************************************
 * MapEditClass::Team_Members -- Team members dialog                       *
 *                                                                         *
 * INPUT:                                                                  *
 *		house			house to show members for
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		0 = OK, -1 = cancel
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/09/1996 BRR : Created.                                             *
 *=========================================================================*/
int MapEditClass::Team_Members(HousesType house) {
  /*
  **	Button enumerations:
  */
  constexpr int kButtonOk = 100;
  constexpr int kButtonCancel = 101;

  /*
  **	Redraw values: in order from "top" to "bottom" layer of the dialog
  **	(highest enum is the lowest layer). Each section of the map checks
  **	the requested redraw level to see if it's supposed to draw; if it's
  **	>= its level, it redraws.
  */
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_BUTTONS = 1,
    REDRAW_BACKGROUND = 2,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  /*
  ............................ Dialog variables ............................
  */
  bool cancel = false;  // true = user cancels

  /*
  ......................... Team display variables .........................
  */
                                      //	int col;
  //// horizontal picture index 	int row;
  //// vertical picture index 	int x,y;

  /*
  **	Dialog dimensions.
  */

  /*
  **	Values for parsing the classes.
  */
  int curclass = -1;  // current index into 'teamclass'; can be invalid!
                      // (is based on current mouse position)

  /*
  **	Values for timing when mouse held down.
  */
  int lheld = 0;
  int rheld = 0;
  const int64_t tdelay[3] = {5, 20, 0};
  int tindex = 0;
  int64_t heldtime = 0;

  /*
  **	Buttons.
  */

  game::TextButton okbtn(kUiSkin, kButtonOk, TXT_OK, FontType::k6PointGradient,
                         TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                         base::Point{kOkX, kOkY}, kOkW, kOkH);

  game::TextButton cancelbtn(
      kUiSkin, kButtonCancel, TXT_CANCEL, FontType::k6PointGradient,
      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{kCancelX, kCancelY}, kCancelW, kCancelH);

  /*
  **	Set up the team data arrays (ObjectTypeClass pointers & count)
  */
  std::array<const TechnoTypeClass*, kMaxTeamClasses>
      teamclass{};                               // array of team classes
  std::array<int, kMaxTeamClasses> teamcount{};  // array of class counts

  /*
  **	Fill in the ObjectTypeClass array with all available object type ptrs,
  **	checking to be sure this house can own the object
  */
  int i = 0;
  for (const InfantryType i_id : magic_enum::enum_values<InfantryType>()) {
    if (Verify_House(house, &InfantryTypeClass::As_Reference(i_id))) {
      teamclass.at(base::ToSize(i)) = &InfantryTypeClass::As_Reference(i_id);
      i++;
    }
  }

  for (const AircraftType a_id : magic_enum::enum_values<AircraftType>()) {
    if (Verify_House(house, &AircraftTypeClass::As_Reference(a_id))) {
      teamclass.at(base::ToSize(i)) = &AircraftTypeClass::As_Reference(a_id);
      i++;
    }
  }

  for (const UnitType u_id : magic_enum::enum_values<UnitType>()) {
    if (Verify_House(house, &UnitTypeClass::As_Reference(u_id))) {
      teamclass.at(base::ToSize(i)) = &UnitTypeClass::As_Reference(u_id);
      i++;
    }
  }

  /*
  **	Save max # classes.
  */
  const int maxclasses = i;  // max # classes available

  /*
  **	Fill in the 'count' array with data from the current team:
  **	- For every class in the current team, find that class type in the
  **	  'teamclass' array & set its count value
  */
  for (int j = 0; j < maxclasses; j++) {
    teamcount.at(base::ToSize(j)) = 0;
  }

  /*
  **	Loop through all classes in the team.
  */
  for (i = 0; std::cmp_less(i, CurTeam->member_count()); i++) {
    /*
    **	Find this class in our array.
    */
    for (int j = 0; j < maxclasses; j++) {
      /*
      **	Set the count; detect a match between the team's class & the
      **	'teamclass' array entry by comparing the actual pointers; typeid
      **	won't work because E1 & E2 are the same type class.
      */
      if (base::At(CurTeam->members(), i).type ==
          teamclass.at(base::ToSize(j))) {
        teamcount.at(base::ToSize(j)) =
            base::At(CurTeam->members(), i).quantity;
        break;
      }
    }
  }
  int numclasses =
      CurTeam
          ->member_count();  // current # classes in the team (limited to <=5)

  /*
  **	Set up the dialog dimensions based on number of classes we have to draw
  **
  **	Compute picture rows & cols.
  */
  const int numcols =
      (kDialogWidth - 16) / kPictureW;  // # units displayed horizontally
  const int numrows =
      (maxclasses + numcols - 1) / numcols;  // # units displayed vertically

  //
  //	Dialog's height = top margin + label + picture rows +
  // margin + label + margin + btn
  //
  const int dialog_height =
      std::min(kMargin + kTxt6H + kMargin + (numrows * kRowH) + kMargin +
                   kTxt6H + kMargin + kOkH + kMargin,
               Screen::kHeight);
  const base::Rect dialog = base::Rect::CenteredIn(
      kDialogWidth, dialog_height, Screen::kWidth, Screen::kHeight);
  const int dlg_picture_top =
      dialog.y() + kMargin + kTxt6H + kMargin;  // coord of top of pictures
  const int msg_y = dialog.y() + kMargin + kTxt6H + kMargin +
                    (numrows * kRowH) + kMargin;  // y-coord for object names

  okbtn.SetPosition(base::Point{okbtn.x(), dialog.bottom() - kMargin - kOkH});
  cancelbtn.SetPosition(
      base::Point{cancelbtn.x(), dialog.bottom() - kMargin - kCancelH});

  /*
  **	Draw to SeenBuff.
  */
  PixelView& view = TheScreen().visible_view();

  /*
  **	Make sure 'house' is valid.
  */
  if (house != HOUSE_GOOD && house != HOUSE_BAD && house != HOUSE_MULTI1 &&
      house != HOUSE_MULTI2 && house != HOUSE_MULTI3 && house != HOUSE_MULTI4) {
    if (TheWorld().scen_player() == SCEN_PLAYER_MPLAYER) {
      house = HOUSE_MULTI1;
    } else {
      house = HOUSE_GOOD;
    }
  }

  /*
  **	Create the list.
  */
  game::GadgetList commands;
  commands.Add(okbtn);
  commands.Add(cancelbtn);

  /*
  **	Main Processing Loop.
  */
  RedrawType display = REDRAW_ALL;  // requested redraw level
  bool process = true;              // loop while true
  while (process) {

    /*
    **	Invoke game callback.
    */
    Call_Back();

    /*
    **	Refresh display if needed.
    */
    if (display != REDRAW_NONE) {
      /*
      **	Display the dialog box.
      */
      game::TheMouse().Hide();
      if (display >= REDRAW_BACKGROUND) {
        /*
        **	Display the constant background of this dialog.
        */
        Dialog_Box(view, dialog.x(), dialog.y(), dialog.width(),
                   dialog.height());
        Draw_Caption(view, TXT_NONE, dialog.x(), dialog.y(), dialog.width());
        TextPrinter(
            view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                   TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW})
            .Print("Team Members", {kDialogCx, dialog.y() + kMargin});

        //
        //	Draw the objects.
        //
        for (i = 0; i < maxclasses; i++) {
          //
          //	Display the object along with any count value for it.
          //
          Draw_Member(view, teamclass.at(base::ToSize(i)), i,
                      teamcount.at(base::ToSize(i)), house, dialog.x() + 16,
                      dlg_picture_top);
        }

        if (static_cast<unsigned>(curclass) < static_cast<unsigned>(maxclasses)) {
          TextPrinter(view, {game::kBrown, game::kTransparentBlack,
                             FontType::k6PointGradient,
                             TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW})
              .Print(teamclass.at(base::ToSize(curclass))->Full_Name(),
                     {dialog.x() + (dialog.width() / 2), msg_y});
        }
      }

      /*
      **	Redraw the buttons.
      */
      if (display >= REDRAW_BUTTONS) {
        commands.DrawAll(view);
      }
      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    /*
    **	Get user input.
    */
    const engine::window::InputEvent input_event = commands.Input(view);
    const engine::window::KeyNumber input = input_event.key;

    // The mouse buttons set or clear the 'held' values that step the member
    // count while a button is down.
    using engine::window::MouseButton;
    if (input_event.IsPress(MouseButton::kLeft) ||
        input_event.IsPress(MouseButton::kRight)) {
      if (curclass >= 0 && curclass < maxclasses) {
        (input_event.button == MouseButton::kLeft ? lheld : rheld) = 1;
        tindex = 2;
        heldtime = 0;
      }
    } else if (input_event.IsRelease(MouseButton::kLeft)) {
      lheld = 0;
    } else if (input_event.IsRelease(MouseButton::kRight)) {
      rheld = 0;
    }

    /*
    **	Process input.
    */
    switch (static_cast<int>(input)) {
      /*
      **	OK: save values & return.
      */
      case engine::window::ButtonKey(kButtonOk):
        process = false;
        break;

      /*
      **	Cancel: abort & return.
      */
      case engine::window::ButtonKey(kButtonCancel):
        cancel = true;
        process = false;
        break;

      default:
        /*
        **	Compute new 'curclass' based on mouse position.
        */
        i = ((game::TheMouse().x() - 16 - dialog.x()) / kPictureW) +
            (((game::TheMouse().y() - dlg_picture_top) / kRowH) * numcols);

        /*
        **	If it's changed, update class label.
        */
        if (i != curclass) {
          curclass = i;

          /*
          **	Clear out the previously printed name of the item.
          */
          game::TheMouse().Hide();
          view.FillRect(
              base::Rect{dialog.x() + 8, msg_y, dialog.width() - 16, kTxt6H},
              game::kBlack);

          if (static_cast<unsigned>(curclass) < static_cast<unsigned>(maxclasses)) {
            TextPrinter(view, {kCcGreen, game::kTransparentBlack,
                               FontType::k6PointGradient,
                               TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW})
                .Print(teamclass.at(base::ToSize(curclass))->Full_Name(),
                       {dialog.x() + (dialog.width() / 2), msg_y});
          }

          /*
          **	Force buttons to not be held.
          */
          lheld = 0;
          rheld = 0;
          game::TheMouse().Show();
        }
        break;
    }

    /*
    **	Check for a 'held' mouse button; if it's down, and the correct
    **	amount of time has gone by, increment/decrement the count for the
    **	current class.
    */
    if (lheld) {
      /*
      **	The first time in, the elapsed time will be larger than
      **	tdelay[2], so we increment the count immediately; then, we
      *decrement *	tindex to go to the next time delay, which is longer;
      *then, decr. *	again to go to the 1st time delay which is the shortest.
      */
      if (engine::platform::SystemTicks() - heldtime >
          base::At(tdelay, tindex)) {
        heldtime = engine::platform::SystemTicks();
        if (tindex) {
          tindex--;
        }

        /*
        **	Detect addition of a new class.
        */
        if (teamcount.at(base::ToSize(curclass)) == 0) {
          /*
          **	Don't allow more classes than we can handle.
          */
          if (numclasses == TeamType::kMaxMemberTypes) {
            continue;
          }
          numclasses++;
        }
        teamcount.at(base::ToSize(curclass))++;

        /*
        **	Update number label.
        */
        Draw_Member(view, teamclass.at(base::ToSize(curclass)), curclass,
                    teamcount.at(base::ToSize(curclass)), house,
                    dialog.x() + 16, dlg_picture_top);
      }

    } else {
      /*
      **	The first time in, the elapsed time will be larger than
      **	tdelay[2], so we increment the count immediately; then, we
      *decrement *	tindex to go to the next time delay, which is longer;
      *then, decr. *	again to go to the 1st time delay which is the shortest.
      */
      if (rheld && (engine::platform::SystemTicks() - heldtime >
                    base::At(tdelay, tindex))) {
        if (tindex) {
          tindex--;
        }
        heldtime = engine::platform::SystemTicks();

        if (teamcount.at(base::ToSize(curclass)) > 0) {
          teamcount.at(base::ToSize(curclass))--;

          /*
          **	Detect removal of a class.
          */
          if (teamcount.at(base::ToSize(curclass)) == 0) {
            numclasses--;
          }
        }

        /*
        **	Update number label.
        */
        Draw_Member(view, teamclass.at(base::ToSize(curclass)), curclass,
                    teamcount.at(base::ToSize(curclass)), house,
                    dialog.x() + 16, dlg_picture_top);
      }
    }
  }

  /*
  **	Copy data into team.
  */
  if (!cancel) {
    CurTeam->ClearMembers();
    for (int j = 0; j < maxclasses; j++) {
      if (teamcount.at(base::ToSize(j)) > 0) {
        CurTeam->AddMember(
            {.quantity = static_cast<uint8_t>(teamcount.at(base::ToSize(j))),
             .type = teamclass.at(base::ToSize(j))});
      }
    }
  }

  /*
  **	Redraw the display.
  */
  TheScreen().hidden_page().view().Clear();
  Flag_To_Redraw(true);
  Render();

  if (cancel) {
    return (-1);
  }
  return 0;
}

/***********************************************************************************************
 * MapEditClass::Draw_Member -- Draws a member of the team dialog box. *
 *                                                                                             *
 *    This routine will display the cameo image of the potential team member. In
 *the corner,   * it will show the current quantity of this member for the
 *current team being edited.      *
 *                                                                                             *
 * INPUT:   ptr   -- Pointer to the member object type. *
 *                                                                                             *
 *          index -- The index into the team dialog box array of selectable
 *objects. This is   * used to determine the correct X and Y offsets to draw. *
 *                                                                                             *
 *          quant -- The quantity number to display in the corner of the image.
 **
 *                                                                                             *
 *          house -- The owner of this object. * pic_x, pic_y -- x,y coords of
 *upper-left corner to start drawing at
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/02/1995 JLB : Created. *
 *=============================================================================================*/
void MapEditClass::Draw_Member(PixelView& view, const TechnoTypeClass* ptr,
                               int index, int quant, HousesType house,
                               int pic_x, int pic_y) {
  const int numcols = (kDialogWidth - 32) / kPictureW;
  const int col = index % numcols;
  const int row = index / numcols;
  const int x = pic_x + (col * kPictureW);
  const int y = pic_y + (row * kRowH);

  base::At(base::At(WindowList, static_cast<int>(WINDOW_EDITOR)), kWindowX) = 0;
  base::At(base::At(WindowList, static_cast<int>(WINDOW_EDITOR)), kWindowY) = 0;
  base::At(base::At(WindowList, static_cast<int>(WINDOW_EDITOR)),
           kWindowWidth) = 640 / 8;
  base::At(base::At(WindowList, static_cast<int>(WINDOW_EDITOR)),
           kWindowHeight) = 400;

  game::TheMouse().Hide();
  Draw_Box(view, x, y, kPictureW, kPictureH, BOXSTYLE_GREEN_DOWN, true);

  ptr->Display(view, x + (kPictureW / 2), y + (kPictureH / 2), WINDOW_EDITOR,
               house);

  if (quant > 0) {
    TextPrinter(view,
                {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                 TPF_USE_GRAD_PAL | TPF_DROPSHADOW})
        .Print(absl::StrFormat("%d", quant), {x + 1, y + kPictureH - 16});
  }

  game::TheMouse().Show();
}

/***************************************************************************
 * MapEditClass::Build_Mission_list -- fills in mission list box           *
 *                                                                         *
 * INPUT:                                                                  *
 *      missioncount      # of missions to add to the list                 *
 *      missions            array of TeamMission's                   *
 *      missionbuf         character arrays to store strings in            *
 *      list               list box to add strings to                      *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      0 = OK, -1 = cancel                                                *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   12/07/1994 BR : Created.                                              *
 *=========================================================================*/
void MapEditClass::Build_Mission_List(
    int missioncount, const TeamMission (&missions)[TeamType::kMaxMissions],
    char (&missionbuf)[TeamType::kMaxMissions][20], game::ListBox* list) {
  /*
  ** Start with an empty list
  */
  while (list->Count()) {
    list->RemoveItem(list->Item(0));
  }

  for (int i = 0; i < missioncount; i++) {
    /*
    ** generate the string for a MOVE mission; the argument is the
    ** letter-designation of the cell to move to.
    */
    if (base::At(missions, i).mission == TeamMissionType::kMove ||
        base::At(missions, i).mission == TeamMissionType::kUnload) {
      absl::SNPrintF(base::At(missionbuf, i), sizeof(base::At(missionbuf, i)),
                     "%s\t%c",
                     TeamType::MissionName(base::At(missions, i).mission),
                     base::At(missions, i).argument + 'A');
    } else {
      /*
      ** All other missions take a numeric argument.
      */
      absl::SNPrintF(base::At(missionbuf, i), sizeof(base::At(missionbuf, i)),
                     "%s\t%d",
                     TeamType::MissionName(base::At(missions, i).mission),
                     base::At(missions, i).argument);
    }

    /*
    ** Add the string to the list box
    */
    list->AddItem(base::At(missionbuf, i));
  }
}

}  // namespace td
