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

/* $Header: /CounterStrike/LOADDLG.H 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                         						  *
 *                 Project Name : Command & Conquer
 **
 *                                                                         						  *
 *                    File Name : LOADDLG.H
 **
 *                                                                         						  *
 *                   Programmer : Maria Legg, Joe Bostic, Bill Randolph
 **
 *                                                                         						  *
 *                   Start Date : March 19, 1995
 **
 *                                                                         						  *
 *                  Last Update : March 19, 1995
 **
 *                                                                         						  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_RA_SCREENS_LOADDLG_H_
#define CNC_RED_ALERT_RA_SCREENS_LOADDLG_H_

#include <cstdint>
#include <vector>

#include "game/ui/list_box.h"
#include "ra/core/defines.h"

namespace ra {

class FileEntryClass {
 public:
  char Descr[80];          // save-game description
  int Scenario;            // scenario #
  HousesType House;        // house
  int Num;                 // save file number (from the extension)
  int64_t DateTime;  // date/time stamp of file
  bool Valid;              // Is the scenario valid?
};

class LoadOptionsClass {
 public:
  /*
  ** This defines the style of the dialog
  */
  enum class LoadStyleType { NONE = 0, LOAD, SAVE, WWDELETE };
  using enum LoadStyleType;

  explicit LoadOptionsClass(LoadStyleType style = NONE);
  ~LoadOptionsClass();
  LoadOptionsClass(const LoadOptionsClass&) = delete;
  LoadOptionsClass& operator=(const LoadOptionsClass&) = delete;
  LoadOptionsClass(LoadOptionsClass&&) = delete;
  LoadOptionsClass& operator=(LoadOptionsClass&&) = delete;
  bool Process();

 protected:
  /*
  ** Internal routines
  */
  void Clear_List(game::ListBox* list);        // clears the list & game # array
  void Fill_List(game::ListBox* list);         // fills the list & game # array
  static int Num_From_Ext(const char* fname);  // translates filename to file #

  /*
  ** This is the requested style of the dialog
  */
  LoadStyleType Style;

  // The saved games the list box shows, newest first, in the list's order.
  // The list box points into their descriptions, so Clear_List empties it
  // before this.
  std::vector<FileEntryClass> Files;
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_SCREENS_LOADDLG_H_
