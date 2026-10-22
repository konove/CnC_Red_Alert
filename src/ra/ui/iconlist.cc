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

//	Iconlist.cpp - created by ajw 07/07/98

//	IconListClass is ListBox plus the option to include an icon on each
// line entry, 	the option to have the class maintain its own copies of strings
// passed to it 	for display, and the option to limit the maximum number
// of these strings that are 	kept (entries are removed from the top when this
// maximum is reached). 	Also added: multiple item selection capability.
// Note that the old selection code 	runs as normal, but it simply not used
// when it comes time to display. 	Also added: if mem. allocation is being
// done by this, the ability to break new items 	into multiple lines of
// text is enabled. 	Also added: extra data can be invisibly stored with each
// item, if memory allocation is 	being done by this. 	Extra data
// included 3 item preceding icons, 1 fixed position icon, an extra string,
// an extra void pointer, and a color remapping value.

#include "ra/ui/iconlist.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/log/check.h"
#include "base/array.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "base/strings/tokenizer.h"
#include "base/types.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/input.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/widget_skin.h"
#include "ra/assets/dib.h"
#include "ra/assets/shape_draw.h"
#include "ra/assets/winbits.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/ui/dialog.h"

namespace ra {

namespace {

// DrawDib() clips each row to this many pixels; anything wider than an icon
// could ever be means "draw the whole thing".
constexpr int kNoIconWidthLimit = 9999;

// The icon behind one of IconList_ItemExtras' type-erased `pIcon` slots, for
// the slots whose ICONKIND says ICON_DIB.
const dib::Image& AsImage(const void* icon ABSL_ATTRIBUTE_LIFETIME_BOUND) {
  return *static_cast<const dib::Image*>(icon);
}

// Packs the tail of Add_Item's argument list into the struct the list keeps
// alongside each line, and hands it to `list`, which takes ownership.
// Add_Item takes these seventeen arguments in three different places; this is
// the part all three share.
//
void AddItemExtras(std::vector<std::unique_ptr<IconList_ItemExtras>>& list,
                   const char* szHelp, IconListIcon pIcon0, ICONKIND IconKind0,
                   const char* szExtraDataString, void* pvExtraData,
                   RemapControlType* pColorRemap, IconListIcon pIcon1,
                   ICONKIND IconKind1, IconListIcon pIcon2, ICONKIND IconKind2,
                   IconListIcon pFixedIcon, ICONKIND FixedIconKind,
                   int iXFixedIcon, int iYFixedIcon, int iFixedIconWidth) {
  auto extras = std::make_unique<IconList_ItemExtras>();
  extras->pIcon[0] = pIcon0;
  extras->IconKind[0] = IconKind0;
  extras->pIcon[1] = pIcon1;
  extras->IconKind[1] = IconKind1;
  extras->pIcon[2] = pIcon2;
  extras->IconKind[2] = IconKind2;
  extras->FixedIcon.pIcon = pFixedIcon;
  extras->FixedIcon.IconKind = FixedIconKind;
  extras->FixedIcon.xOffset = iXFixedIcon;
  extras->FixedIcon.yOffset = iYFixedIcon;
  extras->FixedIcon.iWidth = iFixedIconWidth;
  extras->pvExtraData = pvExtraData;
  extras->pColorRemap = pColorRemap;
  if (szHelp != nullptr) {
    extras->szHelp = szHelp;
  }
  if (szExtraDataString != nullptr) {
    extras->szExtraData = szExtraDataString;
  }
  list.push_back(std::move(extras));
}

}  // namespace

static int Format_Window_String_New(const FontStyle& font, const char* string,
                                    int maxlinelen, int& width, int& height,
                                    std::span<char> output, int iExtraChars);

//***********************************************************************************************
IconListClass::IconListClass(const game::WidgetSkin& skin, int id,
                             const base::Rect& region, FontType font,
                             TextPrintType flags, std::span<const std::byte> up,
                             std::span<const std::byte> down, bool wrap_text,
                             int iSelectionType, int iMaxItemsSaved)
    : game::ListBox(skin, id, region, font, flags, up, down),
      bWrapText(wrap_text) {
  //	Icons are the caller's: the list never owns what's on the other end of
  //	the pointer.

  //	iSelectionType = 0 for no selection shown, 1 for normal ListBox
  // selection, 2 for n multiple selections
  if (iSelectionType < 0 || iSelectionType > 2) {
    iSelectionType = 1;
  }
  iSelectType = iSelectionType;
  //	If iMaxItemsSaved is 0, there is no limit to the number of text lines.
  // The list can grow forever. 	Otherwise items are deleted from the
  // head of the list when the maximum is passed. 	iMaxItemsSaved only
  // applies when bWrapText.
  iMaxItems = iMaxItemsSaved;
}

//***********************************************************************************************
IconListClass::~IconListClass() = default;

/***********************************************************************************************
 * IconListClass::Add_Item -- Adds an item to the list box. *
 *                                                                                             *
 *    This will add the specified string to the list box. The string is added to
 *the end       * of the list. *
 *                                                                                             *
 * INPUT:      text  -- Pointer to the string to add to the list box. * pIcon --
 *Pointer to the shape to add. IconKind -- Indicates what type of image pIcon
 *points to. szExtraDataString -- Extra string data that gets copied and stored
 *along with item. szExtraDataPtr -- Extra data that gets stored along with
 *item. pColorRemap -- Points to a color remapping used when drawing the item.
 *
 * OUTPUT:     Returns new item index. * WARNINGS:   none * HISTORY: 07/07/1998
 *ajw : Created.                                                       *
 *=============================================================================================*/
int IconListClass::AddItem(const char* text) {
  return Add_Item(text, nullptr, nullptr, ICON_SHAPE);
}

int IconListClass::Add_Item(
    const char* text, const char* szHelp, IconListIcon pIcon0,
    ICONKIND IconKind0, const char* szExtraDataString /* = NULL */,
    void* pvExtraDataPtr /* = NULL */,
    RemapControlType* pColorRemap /* = NULL */,
    IconListIcon pIcon1 /* = NULL */, ICONKIND IconKind1 /* = ICON_SHAPE */,
    IconListIcon pIcon2 /* = NULL */, ICONKIND IconKind2 /* = ICON_SHAPE */,
    IconListIcon pFixedIcon /* = NULL */,
    ICONKIND FixedIconKind /* = ICON_SHAPE */, int iXFixedIcon /* = 0 */,
    int iYFixedIcon /* = 0 */, int iFixedIconWidth /* = -1 */) {
  if (text) {
    if (bWrapText) {
      //	The index of the last line added, or -1 if the text broke down
      //	into no lines at all, which happens when it is entirely break
      //	characters.
      int iRetVal = -1;

      //	50 extra chars added for line breaks later, by
      //	Format_Window_String_New.
      const std::size_t iTextSize = std::string_view(text).size() + 51;
      std::vector<char> szText(iTextSize);
      base::SafeCopy(szText, text);

      int iWidthMax = 0;
      int iHeight = 0;
      if (font() == FontType::kType && print_flags() == TPF_NONE) {
        // The typewriter font wraps with its letters two pixels closer.
        FontStyle font = TextFontStyle(FontType::kType, TPF_NONE);
        font.x_spacing = -2;

        const int iWidthToClipAt =
            scroll_bar_shown() ? width() : width() - up_button().width();
        //	This call will place '\r's in the string where line breaks
        // should occur.
        Format_Window_String_New(font, text, iWidthToClipAt, iWidthMax, iHeight,
                                 szText, 50);
      } else {
        // Currently never called: every icon list prints in the typewriter
        // font.
        const int iWidthToClipAt =
            scroll_bar_shown() ? width() : width() - up_button().width();
        //	This call will place '\r's in the string where line breaks
        // should occur.
        Format_Window_String_New(
            TextFontStyle(font().As<FontType>(), print_flags()), text,
            iWidthToClipAt, iWidthMax, iHeight, szText, 50);
      }

      //	Each break character causes a line to be added to list.
      base::Tokenizer tokens(szText.data(), "\r\n\v\f");
      std::size_t next_char = 0;
      for (std::string_view szToken = tokens.Next(); !szToken.empty();
           szToken = tokens.Next()) {
        while (std::cmp_less(next_char, szToken.data() - szText.data())) {
          //	We expected szToken to begin at szNextChar. Since it doesn't,
          // extra break 	characters must have been removed by the tokenizer as
          // they were adjacent. We want 	a line break for every break
          // character, so add lines for each space that 	szNextChar is
          // off by.
          next_char++;
          Add_Item_Detail(" ", szHelp, pIcon0, IconKind0, szExtraDataString,
                          pvExtraDataPtr, pColorRemap, pIcon1, IconKind1,
                          pIcon2, IconKind2, pFixedIcon, FixedIconKind,
                          iXFixedIcon, iYFixedIcon, iFixedIconWidth);
        }
        iRetVal = Add_Item_Detail(std::string(szToken).c_str(), szHelp, pIcon0,
                                  IconKind0, szExtraDataString, pvExtraDataPtr,
                                  pColorRemap, pIcon1, IconKind1, pIcon2,
                                  IconKind2, pFixedIcon, FixedIconKind,
                                  iXFixedIcon, iYFixedIcon, iFixedIconWidth);

        //	Expect next token two chars after the end of this one.
        next_char = static_cast<std::size_t>(szToken.data() - szText.data()) +
                    szToken.size() + 1;
      }
      return iRetVal;  //	Last value returned by ListBox::AddItem
    }  //	Add one item to list.
    AddItemExtras(ExtrasList, szHelp, pIcon0, IconKind0, szExtraDataString,
                  pvExtraDataPtr, pColorRemap, pIcon1, IconKind1, pIcon2,
                  IconKind2, pFixedIcon, FixedIconKind, iXFixedIcon,
                  iYFixedIcon, iFixedIconWidth);
    return game::ListBox::AddItem(text);
  }

  //	(no text for new item)
  if (!pIcon0 && !pIcon1 && !pIcon2) {
    return game::ListBox::AddItem(text);
  }

  //	Because we want the icon to show up, create a blank entry for the
  //	ListBox.
  AddItemExtras(ExtrasList, szHelp, pIcon0, IconKind0, szExtraDataString,
                pvExtraDataPtr, pColorRemap, pIcon1, IconKind1, pIcon2,
                IconKind2, pFixedIcon, FixedIconKind, iXFixedIcon, iYFixedIcon,
                iFixedIconWidth);

  if (iMaxItems && Count() == iMaxItems) {
    //	Delete head of list.
    RemoveItem(0);
  }
  //	Create new string, essentially blank.
  return game::ListBox::AddItem(" ");
}

//***********************************************************************************************
int IconListClass::Add_Item_Detail(
    const char* szToken, const char* szHelp, IconListIcon pIcon0,
    ICONKIND IconKind0, const char* szExtraDataString, void* pvExtraData,
    RemapControlType* pColorRemap, IconListIcon pIcon1, ICONKIND IconKind1,
    IconListIcon pIcon2, ICONKIND IconKind2, IconListIcon pFixedIcon,
    ICONKIND FixedIconKind, int iXFixedIcon, int iYFixedIcon,
    int iFixedIconWidth) {
  //	Broken out of above function as it is repeated.

  //	Add one item to list.
  //	Too many entries?
  if (iMaxItems && Count() == iMaxItems) {
    //	Delete head of list.
    RemoveItem(0);
  }
  //	Create icon entry.
  //	ajw - Question: repeat the icon for each entry? make it optional?
  AddItemExtras(ExtrasList, szHelp, pIcon0, IconKind0, szExtraDataString,
                pvExtraData, pColorRemap, pIcon1, IconKind1, pIcon2, IconKind2,
                pFixedIcon, FixedIconKind, iXFixedIcon, iYFixedIcon,
                iFixedIconWidth);
  //	Create text entry.
  return game::ListBox::AddItem(szToken);
}

//***********************************************************************************************
int IconListClass::AddItem(int text) {
  return Add_Item(TextString(text), nullptr, nullptr, ICON_SHAPE);
}

//***********************************************************************************************
int IconListClass::Add_Item(
    int text, const char* szHelp, IconListIcon pIcon0, ICONKIND IconKind0,
    const char* szExtraDataString /* = NULL */,
    void* pvExtraDataPtr /* = NULL */,
    RemapControlType* pColorRemap /* = NULL */,
    IconListIcon pIcon1 /* = NULL */, ICONKIND IconKind1 /* = ICON_SHAPE */,
    IconListIcon pIcon2 /* = NULL */, ICONKIND IconKind2 /* = ICON_SHAPE */,
    IconListIcon pFixedIcon /* = NULL */,
    ICONKIND FixedIconKind /* = ICON_SHAPE */, int iXFixedIcon /* = 0 */,
    int iYFixedIcon /* = 0 */, int iFixedIconWidth /* = -1 */) {
  return Add_Item(TextString(text), szHelp, pIcon0, IconKind0,
                  szExtraDataString, pvExtraDataPtr, pColorRemap, pIcon1,
                  IconKind1, pIcon2, IconKind2, pFixedIcon, FixedIconKind,
                  iXFixedIcon, iYFixedIcon, iFixedIconWidth);
}

//***********************************************************************************************
void IconListClass::RemoveItem(const char* text) {
  game::ListBox::RemoveItem(text);
}

//***********************************************************************************************
void IconListClass::RemoveItem(int index) {
  if (index >= 0 && index < Count()) {
    ExtrasList.erase(std::next(ExtrasList.begin(), index));
    game::ListBox::RemoveItem(index);

    //	I should probably put this in ListBox::RemoveItem(), as it seems
    // clearly to be 	missing, but I want to only affect my own new code, to
    // not introduce possible bugs. 	Shift the selected index if
    // appropriate...
    if (selected_index() >= index) {
      set_selected_index(std::max(selected_index() - 1, 0));
    }
  }
}

/***********************************************************************************************
 * IconListClass::DrawItem -- Calls ListBox::DrawItem, then adds icon. *
 *                                                                                             *
 *    This routine is called by the Draw function when it desired to redraw a
 *particular    * text line in the list box. *
 *                                                                                             *
 * INPUT:   index    -- The index of the list entry to draw. This index is based
 *on the        * total list and NOT the current visible view page. *
 *                                                                                             *
 *          x,y      -- Pixel coordinates for the upper left corner of the text
 *entry.         *
 *                                                                                             *
 *          width    -- The maximum width that the text may draw over. It is
 *expected that     * this drawing routine entirely fills this length. *
 *                                                                                             *
 *          selected -- bool; Is this a selected (highlighted) listbox entry? *
 *                                                                                             *
 * OUTPUT:  none * WARNINGS:   none * HISTORY: * 07/07/1998  ajw: Created. *
 *=============================================================================================*/

#define PREICONGAP 1
#define ICONTEXTGAP 2

void IconListClass::DrawItem(PixelView& view, int index, int x, int y,
                             int width, bool selected) {
  const IconList_ItemExtras* pExtras = ExtrasList.at(base::ToSize(index)).get();

  int xText = x;
  //	ajw If I end up needing to use SHAPEs for icons, figure out shape width
  // here and offset x.
  bool bIconsPresent = false;
  for (int iIcon = 0; iIcon != 3; iIcon++) {
    if (base::At(pExtras->pIcon, iIcon) &&
        base::At(pExtras->IconKind, iIcon) == ICON_DIB) {
      //	Push text over to accommodate icon.
      const int iWidthIcon =
          PREICONGAP + AsImage(base::At(pExtras->pIcon, iIcon).image).Width();
      xText += iWidthIcon;
      width -= iWidthIcon;
      bIconsPresent = true;
    }
  }
  if (bIconsPresent) {
    xText += ICONTEXTGAP;
    width -= ICONTEXTGAP;
  }

  RemapControlType* pRemap = pExtras->pColorRemap;
  if (!pRemap) {
    //	Tabs hack. If there are icons, and a tab, push back the FIRST tab
    // appropriately. 	(Ignore others. This is a hack because having more than
    // one tab will now break this.) 	See local version of this same hack,
    // below.
    const auto TabsSave = tabs();
    int TempTabs[1] = {};
    if (!TabsSave.empty()) {
      TempTabs[0] = TabsSave.front() - (xText - x);
      set_tabs(TempTabs);
    }
    switch (iSelectType) {
      case 0:
        //	Don't draw any items selected (even if they are, really, in
        // ListBox).
        game::ListBox::DrawItem(view, index, xText, y, width, false);
        break;
      case 1:
        game::ListBox::DrawItem(view, index, xText, y, width, selected);
        break;
      case 2:
        //	Ignore 'selected' parameter. We use our own records.
        game::ListBox::DrawItem(view, index, xText, y, width,
                                pExtras->bMultiSelected);
        break;
      default:
        break;
    }
    //	Restore Tabs before TempTabs goes out of scope.
    set_tabs(TabsSave);
  } else {
    //	Use different color remapping.
    //	This is largely copied straight from ListBox::DrawItem()...

    TextPrintType flags = print_flags();

    //	iSelectType 0 means never show a selection.
    bool bShowSelected = false;

    switch (iSelectType) {
      case 1:
        bShowSelected = selected;
        break;
      case 2:
        bShowSelected = pExtras->bMultiSelected;
        break;
      default:
        break;
    }

    if (bShowSelected) {
      flags = flags | TPF_BRIGHT_COLOR;
      view.FillRect(base::Rect{xText, y, width, line_height()}, pRemap->Shadow);
    } else {
      if (!base::Any(flags & TPF_USE_GRAD_PAL)) {
        flags = flags | TPF_MEDIUM_COLOR;
      }
    }
    //	Tabs hack. If there are icons, and a tab, push back the FIRST tab
    // appropriately. 	(Ignore others. This is a hack because having more than
    // one tab will now break this.)
    const TextPrinter item(
        view, {pRemap, game::kTransparentBlack, font().As<FontType>(), flags});
    if (!tabs().empty()) {
      const int tab[] = {tabs().front() - (xText - x)};
      item.PrintClipped(Item(index), {xText, y}, width, tab);
    } else {
      item.PrintClipped(Item(index), {xText, y}, width, {});
    }
  }

  //	Draw fixed position icon.
  if (pExtras->FixedIcon.pIcon) {
    if (pExtras->FixedIcon.IconKind == ICON_SHAPE) {
      CC_Draw_Shape(view, pExtras->FixedIcon.pIcon.shape, 0,
                    x + pExtras->FixedIcon.xOffset,
                    y + pExtras->FixedIcon.yOffset, WINDOW_MAIN,
                    engine::gfx::ShapeFlags::kNone);
    }
    //	Put similar code in here for shapes if used...
    else {
      DrawDib(view, AsImage(pExtras->FixedIcon.pIcon.image),
              x + pExtras->FixedIcon.xOffset, y + pExtras->FixedIcon.yOffset,
              pExtras->FixedIcon.iWidth, WINDOW_MAIN);
    }
  }

  //	Draw variable position left-of-text icons.
  for (int iIcon = 0; iIcon != 3; iIcon++) {
    if (base::At(pExtras->pIcon, iIcon)) {
      x += PREICONGAP;
      if (base::At(pExtras->IconKind, iIcon) == ICON_SHAPE) {
        CC_Draw_Shape(view, base::At(pExtras->pIcon, iIcon).shape, 0, x, y,
                      WINDOW_MAIN, engine::gfx::ShapeFlags::kNone);
      }
      //	Put similar code in here for shapes if used...
      else {
        const dib::Image& icon = AsImage(base::At(pExtras->pIcon, iIcon).image);
        DrawDib(view, icon, x, y, kNoIconWidthLimit, WINDOW_MAIN);
        x += icon.Width();
      }
    }
  }
}

//***********************************************************************************************
bool IconListClass::Action(InputFlags flags, engine::window::KeyNumber& key,
                           base::Point event_position) {
  //	Overriding of function is for the sake of MultiSelecting only.
  if ((iSelectType == 2) && (!base::Any(flags & InputFlags::kLeftRelease)) &&
      (!base::Any(flags & InputFlags::kKeyboard))) {
    int index = game::TheMouse().y() - (y() + 1);
    index = index / line_height();
    base::ssize iSelected = top_index() + index;
    iSelected = std::min<base::ssize>(iSelected, Count() - 1);
    if (iSelected >= 0) {
      ExtrasList.at(base::ToSize(iSelected))->bMultiSelected =
          !ExtrasList.at(base::ToSize(iSelected))->bMultiSelected;
    }
  }

  return game::ListBox::Action(flags, key, event_position);
}

//***********************************************************************************************
// * IconListClass::Show_Last_Item -- Scrolls listbox down to ensure that last
// entry is visible.
//	ajw 07/09/98
void IconListClass::Show_Last_Item() {
  const base::ssize iItemLast = Count() - 1;
  if (iItemLast - visible_line_count() + 1 != top_index()) {
    FlagToRedraw();
    ScrollTo(static_cast<int>(iItemLast - visible_line_count() + 1));
  }
}

//***********************************************************************************************
bool IconListClass::bItemIsMultiSelected(int index) const {
  if (index < std::ssize(ExtrasList) && index > -1) {
    return ExtrasList.at(base::ToSize(index))->bMultiSelected;
  }
  return false;
}

//***********************************************************************************************
void IconListClass::MultiSelect(int index, bool bSelect) {
  if (index < std::ssize(ExtrasList) && index > -1) {
    ExtrasList.at(base::ToSize(index))->bMultiSelected = bSelect;
  }
}

//***********************************************************************************************
const char* IconListClass::Get_Item_ExtraDataString(int index) const {
  if (index < std::ssize(ExtrasList) && index > -1) {
    const std::string& data = ExtrasList.at(base::ToSize(index))->szExtraData;
    return data.empty() ? nullptr : data.c_str();
  }
  return nullptr;
}

//***********************************************************************************************
void IconListClass::Set_Item_ExtraDataString(int index,
                                             const char* szNewString) {
  if (index < std::ssize(ExtrasList) && index > -1) {
    IconList_ItemExtras* pItemExtra = ExtrasList.at(base::ToSize(index)).get();
    pItemExtra->szExtraData = szNewString != nullptr ? szNewString : "";
  }
}

//***********************************************************************************************
void* IconListClass::Get_Item_ExtraDataPtr(int index) const {
  //	Returns the hidden "extra data" void pointer that can be associated with
  // each item. 	This is NULL if no value was assigned.
  if (index < std::ssize(ExtrasList) && index > -1) {
    return ExtrasList.at(base::ToSize(index))->pvExtraData;
  }
  return nullptr;
}

//***********************************************************************************************
void IconListClass::Set_Item_ExtraDataPtr(int index, void* pNewValue) {
  //	Sets the hidden "extra data" void pointer that can be associated with
  // each item.
  if (index < std::ssize(ExtrasList) && index > -1) {
    ExtrasList.at(base::ToSize(index))->pvExtraData = pNewValue;
  }
}

//***********************************************************************************************
const IconList_ItemExtras* IconListClass::Get_ItemExtras(int index) const {
  if (index < std::ssize(ExtrasList) && index > -1) {
    return ExtrasList.at(base::ToSize(index)).get();
  }
  return nullptr;
}

//***********************************************************************************************
const char* IconListClass::Get_Item_Help(int index) const {
  if (index < std::ssize(ExtrasList) && index > -1) {
    const std::string& help = ExtrasList.at(base::ToSize(index))->szHelp;
    return help.empty() ? nullptr : help.c_str();
  }
  return nullptr;
}

//***********************************************************************************************
void IconListClass::Clear() {
  //	Removes all items from list.

  ExtrasList.clear();

  mutable_items().clear();
  HideScrollBar();
  set_top_index(0);
  FlagToRedraw();
}

//***********************************************************************************************
RemapControlType* IconListClass::Get_Item_Color(int index) {
  if (index < std::ssize(ExtrasList) && index > -1) {
    return ExtrasList.at(base::ToSize(index))->pColorRemap;
  }
  return nullptr;
}

//***********************************************************************************************
void IconListClass::Set_Item_Color(int index, RemapControlType* pColorRemap) {
  if (index < std::ssize(ExtrasList) && index > -1) {
    ExtrasList.at(base::ToSize(index))->pColorRemap = pColorRemap;
  }
}

//***********************************************************************************************
int IconListClass::Find(const char* szItemToFind) {
  //	Returns -1 if szItemToFind is not found as the text BEGINNING one of the
  // list entries, else index of item. 	Compare is case-sensitive.
  for (int i = 0; i < Count(); i++) {
    if (std::string_view(Item(i)).starts_with(szItemToFind)) {
      return i;
    }
  }
  return -1;
}

//***********************************************************************************************
int IconListClass::FindColor(RemapControlType* pColorRemap) {
  //	Returns -1 if no items of specified color are found, else first index.
  // Assumes colorptr == colorptr is a valid equality test.
  for (int i = 0; i < Count(); i++) {
    if (Get_Item_Color(i) == pColorRemap) {
      return i;
    }
  }
  return -1;
}

//***********************************************************************************************
bool IconListClass::Set_Item(unsigned int index, const char* szText) {
  if (index >= items().size()) {
    return false;
  }
  game::ListBox::SetItem(static_cast<int>(index), szText);
  return true;
}

//***********************************************************************************************
bool IconListClass::Set_Icon(unsigned int index, unsigned int iIconNumber,
                             IconListIcon pIcon, ICONKIND IconKind) {
  if (index >= items().size()) {
    return false;
  }

  //	Sets one of the left-aligned icons.
  base::At(ExtrasList.at(base::ToSize(index))->pIcon, iIconNumber) = pIcon;
  base::At(ExtrasList.at(base::ToSize(index))->IconKind, iIconNumber) =
      IconKind;
  return true;
}

//***********************************************************************************************
int IconListClass::GetRealWidth()  //	sigh
{
  if (scroll_bar_shown()) {
    return width() + slider().width();
  }
  return width();
}

//***********************************************************************************************
void IconListClass::Resize(int x, int y, int w, int h) {
  HideScrollBar();  //	If there is one.

  set_region(base::Rect{x, y, w, h});

  SetPosition(base::Point{x, y});

  set_visible_line_count((h - 1) / line_height());

  if (Count() > visible_line_count()) {
    ShowScrollBar();
  }

  FlagToRedraw();
}

//***********************************************************************************************
int IconListClass::IndexUnderMouse() {
  //	Returns index of line that mouse is currently over, or -1 for mouse not
  // hitting valid index. 	Assumes that x position of mouse is already
  // known to be over the iconlist.
  int index = game::TheMouse().y() - (y() + 1);
  index = (index / line_height()) + top_index();
  if (index > Count() - 1 || index < 0) {
    return -1;
  }
  return index;
}

//***********************************************************************************************
int IconListClass::OffsetToIndex(int iIndex, int y) {
  //	Finds the current offset of item iIndex from the current top view index,
  // in pixels, and add it to y.
  return y + ((iIndex - top_index()) * line_height());
}

//***********************************************************************************************
//***********************************************************************************************
//	* Format_Window_String_New
//	Functions like Format_Window_String except it fixes an infinite loop bug
// that occurred when strings 	lacked suitable break points, eliminates the '@'
// as an escape character, and operates differently 	in that it leaves the
// original string along, writing results instead to a second string parameter,
// that is iExtraChars longer than the original string. This is all a big hack
// so that I can insert 	extra break characters when a break in a long
// single word has to be made. 	Hey - it's better than an infinite loop that
// forces you to reset your machine, as in the original code...

int Format_Window_String_New(const FontStyle& font, const char* string,
                             int maxlinelen, int& width, int& height,
                             std::span<char> output, int iExtraChars) {
  std::size_t source = 0;
  std::size_t dest = 0;
  int lines = 0;
  width = 0;
  height = 0;

  // In no string was passed in, then there are no lines.
  if (!string) {
    return 0;
  }

  const std::string_view input(string);
  const auto character = [&input](std::size_t offset) {
    return offset < input.size() ? input.at(offset) : '\0';
  };
  CHECK_GE(output.size(), input.size() + base::ToSize(iExtraChars) + 1);

  // While there are more letters left divide the line up.
  while (character(source)) {
    int linelen = 0;
    height += FontLineHeight(font);
    lines++;

    // While the current line is less then the max length...
    base::At(output, dest) = character(source);
    linelen += CharPixelWidth(font, character(source));
    // A glyph wider than the whole line must still consume input. The old
    // backward search could revisit it forever (or move before the input).
    if (linelen >= maxlinelen && character(source) != '\r') {
      ++source;
      ++dest;
      width = std::max(width, linelen);
      if (source < input.size() && iExtraChars > 0) {
        base::At(output, dest++) = '\r';
        --iExtraChars;
      }
      continue;
    }
    while (linelen < maxlinelen && character(source) != '\r' &&
           character(source) != '\0') {
      base::At(output, ++dest) = character(++source);
      linelen += CharPixelWidth(font, character(source));
    }

    // if the line is too long...
    if (linelen >= maxlinelen) {
      /*
      **	Back up to an appropriate location to break.
      */
      const std::size_t stringOverEnd = source;
      while (linelen > 0 && character(source) != ' ' &&
             character(source) != '\r' && character(source) != '\0') {
        linelen -= CharPixelWidth(font, character(source));
        if (source == 0) {
          break;
        }
        --source;
      }
      if (linelen <= 0) {
        //	We could not find a nice break point.
        //	Go back one char from over-the-end point and add in a break
        // there.
        source = stringOverEnd == 0 ? 0 : stringOverEnd - 1;
        if (iExtraChars > 0) {
          iExtraChars--;  //	One less to make use of later.
        } else if (dest > 0) {
          //	We've used up all our extras characters.
          //	Put in a break below by wiping out a valid char here.
          --dest;
        }
      } else {
        //	Back up szReturn to same location. The back-up loop above stops
        //	once linelen reaches zero, so it can never walk further than the
        //	characters of this line -- but say so out loud rather than leave
        //	the pointer's lower bound resting on that argument.
        const std::size_t iBackUp = stringOverEnd - source;
        dest -= std::min(iBackUp, dest);
      }
    }

    /*
    **	Record the largest width of the worst case string.
    */
    width = std::max(linelen, width);

    /*
    **	Force a break at the end of the line.
    */
    if (character(source)) {
      base::At(output, dest++) = '\r';
      ++source;
    }
  }
  base::At(output, dest) = '\0';
  return lines;
}

}  // namespace ra
