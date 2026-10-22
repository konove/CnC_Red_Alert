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

/***************************************************************************
 * IconListClass -- Exactly like ListBox, but displays an icon as well
 *                  (actually a 'shape' image), left-aligned, covering
 *                  any text that happens to be there...
 *                  Also, I've added the option of making this class
 *                  responsible for the mem alloc. of the strings, and
 *					an automatic limiting of entries to a
 *set maximum.
 *                                                                         *
 * HISTORY:    07/07/1998 ajw : Created, largely in hack mode.             *
 *=========================================================================*/

#ifndef CNC_RED_ALERT_RA_UI_ICONLIST_H_
#define CNC_RED_ALERT_RA_UI_ICONLIST_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "absl/base/attributes.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/list_box.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"

namespace ra {

enum class ICONKIND {
  ICON_SHAPE = 0,  //	pIcon points to a shape.
  ICON_DIB         //	pIcon points to DIBitmap data.
};
using enum ICONKIND;

// A shape retains its complete resource extent; a DIB is a single image object.
struct IconListIcon {
  IconListIcon() = default;
  // These conversions preserve Add_Item's optional icon arguments.
  // NOLINTNEXTLINE(misc-explicit-constructor)
  IconListIcon(std::nullptr_t) {}
  // NOLINTNEXTLINE(misc-explicit-constructor)
  IconListIcon(void* image_value ABSL_ATTRIBUTE_LIFETIME_BOUND)
      : image(image_value) {}
  // The span owns no storage; the resource allocation, not the temporary view,
  // supplies the lifetime.
  // NOLINTNEXTLINE(misc-explicit-constructor,clang-diagnostic-lifetime-safety-intra-tu-constructor-suggestions)
  IconListIcon(std::span<const std::byte> shape_value) : shape(shape_value) {}
  explicit operator bool() const { return image != nullptr || !shape.empty(); }
  void* image = nullptr;
  std::span<const std::byte> shape;
};

struct FIXEDICON  //	For putting icons in list entries at a specific fixed
                  // offset.
{
  IconListIcon pIcon;
  ICONKIND IconKind;
  int xOffset;
  int yOffset;
  int iWidth;
};

// Everything an IconListClass remembers about one line beyond its text.
//
// Owned by the list, one per item, in the same order as the items.
struct IconList_ItemExtras {
  bool bMultiSelected =
      false;  //	True if selected when bMultiSelect is on.

  IconListIcon pIcon[3] = {nullptr, nullptr,
                           nullptr};  //	Icons before the text.
  //	Says what kind of image data each pIcon points to.
  ICONKIND IconKind[3] = {ICON_SHAPE, ICON_SHAPE, ICON_SHAPE};

  //	Tooltip help for the item. Empty means the item has no tooltip.
  std::string szHelp;
  //	Extra string carried along with the item. Empty means none was given.
  std::string szExtraData;

  void* pvExtraData = nullptr;  //	Hidden pointer associated with the item.
  //	Color remap for the item's text, or null for the default color.
  RemapControlType* pColorRemap = nullptr;

  FIXEDICON FixedIcon = {};
};

// Each item carries one type-erased pointer for the caller's own use. Some
// callers keep a small integer there rather than an object. Round tripping an
// int through a void* needs a cast the guidelines would rather nobody wrote,
// so it is written once, here, instead of at every such call site.
inline void* AsItemExtraData(int value) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
  return reinterpret_cast<void*>(static_cast<std::intptr_t>(value));
}

inline int ItemExtraDataAsInt(const void* data) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return static_cast<int>(reinterpret_cast<std::intptr_t>(data));
}

// A list box whose lines carry icons, tooltips, colors and extra data next
// to their text (see IconList_ItemExtras).
//
// With `bWrapText` set, Add_Item word-wraps its text to the list width and
// adds one line per resulting row, an icon-only item gets a blank line so
// the icon still shows, and `iMaxItemsSaved` (0: unlimited) caps the line
// count by dropping the oldest line. Without it each Add_Item is one line.
class IconListClass : public game::ListBox {
 public:
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  IconListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                int id, const base::Rect& region, FontType font,
                TextPrintType flags, std::span<const std::byte> up,
                std::span<const std::byte> down, bool wrap_text = false,
                int iSelectionType = 1, int iMaxItemsSaved = 0);
  //		IconListClass( const IconListClass& list );
  ~IconListClass() override;
  IconListClass(const IconListClass&) = delete;
  IconListClass& operator=(const IconListClass&) = delete;
  IconListClass(IconListClass&&) = delete;
  IconListClass& operator=(IconListClass&&) = delete;

  int AddItem(const char* text) override;
  virtual int Add_Item(
      const char* text, const char* szHelp, IconListIcon pIcon0,
      ICONKIND IconKind0, const char* szExtraDataString = nullptr,
      void* pvExtraDataPtr = nullptr, RemapControlType* pColorRemap = nullptr,
      IconListIcon pIcon1 = nullptr, ICONKIND IconKind1 = ICON_SHAPE,
      IconListIcon pIcon2 = nullptr, ICONKIND IconKind2 = ICON_SHAPE,
      IconListIcon pFixedIcon = nullptr, ICONKIND FixedIconKind = ICON_SHAPE,
      int iXFixedIcon = 0, int iYFixedIcon = 0, int iFixedIconWidth = -1);

  int AddItem(int text) override;
  virtual int Add_Item(
      int text, const char* szHelp, IconListIcon pIcon0, ICONKIND IconKind0,
      const char* szExtraDataString = nullptr, void* pvExtraDataPtr = nullptr,
      RemapControlType* pColorRemap = nullptr, IconListIcon pIcon1 = nullptr,
      ICONKIND IconKind1 = ICON_SHAPE, IconListIcon pIcon2 = nullptr,
      ICONKIND IconKind2 = ICON_SHAPE, IconListIcon pFixedIcon = nullptr,
      ICONKIND FixedIconKind = ICON_SHAPE, int iXFixedIcon = 0,
      int iYFixedIcon = 0, int iFixedIconWidth = -1);

  //		virtual int Add_Scroll_Bar();
  //		virtual void Bump(bool up);
  //		virtual int Count() const {return List.Count();};
  //		virtual int Current_Index() const;
  //		virtual char const * Current_Item() const;
  //		virtual bool Draw(int forced);
  //		virtual char const * Get_Item(int index) const;
  //		virtual int Step_Selected_Index(int forward);
  //		virtual void FlagToRedraw();

  //		virtual void OnPeerAction(InputFlags flags, KeyNumber & key,
  // Control & whom);
  void RemoveItem(const char* text) override;
  void RemoveItem(int /*index*/ /*unused*/) override;
  //		virtual int  Remove_Scroll_Bar();
  //		virtual void Set_Selected_Index(int index);
  //		virtual void Set_Selected_Index(char const * text);
  //		virtual void Set_Tabs(int const * tabs);
  //		virtual int  Set_View_Index(int index);
  //		virtual void Step(bool up);
  //		virtual void SetPosition(base::Point position);

  /*
  ** These overloaded list routines handle adding/removing the scroll bar
  ** automatically when the list box is added or removed.
  */
  //		virtual Link & Add(Link & object);
  //		virtual Link & AppendTo(Link & object);
  //		virtual Link & PrependTo(Link & object);
  //		virtual Gadget * Remove();

  virtual void Show_Last_Item();
  [[nodiscard]] virtual bool bItemIsMultiSelected(int index) const;
  virtual void MultiSelect(int index, bool bSelect);
  //	The extra string stored with an item, or nullptr when the item has
  //	none and when the index is out of range.
  [[nodiscard]] virtual const char* Get_Item_ExtraDataString(int index) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND;
  virtual void Set_Item_ExtraDataString(int index, const char* szNewString);
  [[nodiscard]] virtual void* Get_Item_ExtraDataPtr(int index) const;
  virtual void Set_Item_ExtraDataPtr(int index, void* pNewValue);
  //	The item's tooltip text, or nullptr when it has none and when the
  //	index is out of range.
  [[nodiscard]] const char* Get_Item_Help(int index) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND;
  virtual RemapControlType* Get_Item_Color(int index);
  virtual void Set_Item_Color(int index, RemapControlType* pColorRemap);
  [[nodiscard]] virtual const IconList_ItemExtras* Get_ItemExtras(
      int index) const ABSL_ATTRIBUTE_LIFETIME_BOUND;
  void Clear() override;
  virtual int Get_View_Index() { return top_index(); }
  bool bScrollBeingDragged() {
    //	Returns true if the scroll bar of the list is being dragged by the user.
    return slider().HoldsMouse();
  }

  virtual int Find(const char* szItemToFind);
  virtual int FindColor(RemapControlType* pColorRemap);

  // Replaces an item's text; false when `index` is out of range.
  virtual bool Set_Item(unsigned int index, const char* szText);
  virtual bool Set_Icon(unsigned int index, unsigned int iIconNumber,
                        IconListIcon pIcon, ICONKIND IconKind);

  virtual int GetRealWidth();
  virtual void Resize(int x, int y, int w, int h);
  virtual int IndexUnderMouse();
  virtual int OffsetToIndex(int iIndex, int y);

  virtual int SetSelectType(int iSelectTypeNew) {
    //	Provided to enable horrible hacks, mainly involved with dealing with
    // ListBox's inability 	to have no item selected...
    const int iSelectTypeOld = iSelectType;
    iSelectType = iSelectTypeNew;
    return iSelectTypeOld;
  }

 protected:
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;
  void DrawItem(PixelView& view, int index, int x, int y, int width,
                bool selected) override;

  virtual int Add_Item_Detail(const char* szToken, const char* szHelp,
                              IconListIcon pIcon0, ICONKIND IconKind0,
                              const char* szExtraDataString, void* pvExtraData,
                              RemapControlType* pColorRemap,
                              IconListIcon pIcon1, ICONKIND IconKind1,
                              IconListIcon pIcon2, ICONKIND IconKind2,
                              IconListIcon pFixedIcon, ICONKIND FixedIconKind,
                              int iXFixedIcon, int iYFixedIcon,
                              int iFixedIconWidth);

  //	The extras for each item, in the same order as the list's text.
  std::vector<std::unique_ptr<IconList_ItemExtras>> ExtrasList;

  bool bWrapText;   //	True to word-wrap added text into several lines.
  int iSelectType;  //	0 for no selection shown, 1 for normal ListBox
                    // selection, 2 for n multiple selections
  int iMaxItems;    //	Number of items to limit list to, if bWrapText is true.
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_ICONLIST_H_
