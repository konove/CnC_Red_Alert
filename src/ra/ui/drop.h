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

/* $Header: /CounterStrike/DROP.H 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : DROP.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 07/05/96 *
 *                                                                                             *
 *                  Last Update : July 5, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_RA_UI_DROP_H_
#define CNC_RED_ALERT_RA_UI_DROP_H_

#include <cstddef>
#include <cstring>
#include <span>

#include "absl/base/attributes.h"
#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/keyframe.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/edit_field.h"
#include "game/ui/gadget_list.h"
#include "game/ui/list_box.h"
#include "game/ui/shape_button.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"
#include "ra/ui/tlist.h"

namespace ra {

class DropListClass : public game::EditField {
 public:
  // An edit field across the top of `region` with the drop button at its
  // right; the list drops down below it, as high as `region`.
  DropListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                int id, std::span<char> text, int max_len, FontType font,
                TextPrintType flags, const base::Rect& region,
                std::span<const std::byte> up, std::span<const std::byte> down);
  ~DropListClass() override = default;
  DropListClass(DropListClass&&) = delete;
  DropListClass& operator=(DropListClass&&) = delete;

  virtual int Add_Item(const char* text);
  virtual const char* Current_Item() ABSL_ATTRIBUTE_LIFETIME_BOUND;
  virtual int Current_Index();
  virtual void Set_Selected_Index(int index);
  virtual void Set_Selected_Index(const char* text);
  void OnPeerAction(InputFlags flags,
                    engine::window::KeyNumber& /*key*/ /*unused*/,
                    const game::Gadget& sender) override;
  void ClearFocus() override;
  [[nodiscard]] virtual int Count() const { return List.Count(); }
  [[nodiscard]] virtual const char* Get_Item(int index) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return List.Item(index);
  }

  void FlagToRedraw() override;

  // Opens the list under the field, in the gadget list the field is in. Does
  // nothing when it is open already or the field is in no gadget list.
  void Expand();
  // Closes the list and takes it out of its gadget list.
  void Collapse();

  void SetPosition(base::Point position) override;

 protected:
  // The drop button follows the edit field into a list and out of it, and
  // leaving a list closes the dropped list.
  void OnAdded(game::GadgetList& list) override;
  void OnRemoved(game::GadgetList& list) override;

 public:
  // Not copyable -- see Gadget.
  DropListClass(const DropListClass&) = delete;
  DropListClass& operator=(const DropListClass&) = delete;

  /*
  **	Indicates whether the list box has dropped down or not.
  */
  bool IsDropped : 1 {false};

  /*
  **	Height of list box when it is expanded.
  */
  int ListHeight;

  /*
  **	Drop down button.
  */
  game::ShapeButton DropButton;

  /*
  **	List object when it is expanded.
  */
  game::ListBox List;
};

template <class T>
class TDropListClass : public game::EditField {
 public:
  // Laid out as DropListClass is.
  TDropListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                 int id, std::span<char> text, int max_len, FontType font,
                 TextPrintType flags, const base::Rect& region,
                 std::span<const std::byte> up,
                 std::span<const std::byte> down);
  TDropListClass(const TDropListClass<T>&) = delete;
  ~TDropListClass() override = default;
  TDropListClass(TDropListClass&&) = delete;
  TDropListClass& operator=(TDropListClass&&) = delete;

  // Returns the indexed list entry through the checked backing vector.
  [[nodiscard]] T at(int index) const { return List.at(index); }
  T operator[](int index) const { return at(index); }
  T& at(int index) ABSL_ATTRIBUTE_LIFETIME_BOUND { return List.at(index); }
  T& operator[](int index) ABSL_ATTRIBUTE_LIFETIME_BOUND { return at(index); }
  // Orders the entries by `less`, as TListClass::Sort.
  template <class Compare>
  void Sort(Compare less) {
    List.Sort(less);
  }

  virtual int Add_Item(T item);
  virtual T Current_Item();
  virtual int Current_Index();
  virtual void Set_Selected_Index(int index);
  virtual void Set_Selected_Index(T text);
  void OnPeerAction(InputFlags flags, engine::window::KeyNumber& /*key*/,
                    const game::Gadget& sender) override;
  void ClearFocus() override;
  [[nodiscard]] virtual int Count() const { return List.Count(); }
  [[nodiscard]] virtual T Get_Item(int index) const {
    return List.Get_Item(index);
  }

  // Opens the list under the field, in the gadget list the field is in. Does
  // nothing when it is open already or the field is in no gadget list.
  void Expand();
  // Closes the list and takes it out of its gadget list.
  void Collapse();

  void SetPosition(base::Point position) override;

 protected:
  // The drop button follows the edit field into a list and out of it, and
  // leaving a list closes the dropped list.
  void OnAdded(game::GadgetList& list) override;
  void OnRemoved(game::GadgetList& list) override;

 public:
  TDropListClass& operator=(const TDropListClass<T>&) = delete;

  /*
  **	Indicates whether the list box has dropped down or not.
  */
  bool IsDropped : 1 {false};

  /*
  **	Height of list box when it is expanded.
  */
  int ListHeight;

  /*
  **	Drop down button.
  */
  game::ShapeButton DropButton;

  /*
  **	List object when it is expanded.
  */
  TListClass<T> List;
};

template <class T>
TDropListClass<T>::TDropListClass(
    const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND, int id,
    std::span<char> text, int max_len, FontType font, TextPrintType flags,
    const base::Rect& region, std::span<const std::byte> up,
    std::span<const std::byte> down)
    : game::EditField(skin, id, text, max_len, font, flags,
                      base::Point{region.x(), region.y()}, region.width(), 9,
                      kAlphanumeric),

      ListHeight(region.height()),
      DropButton(skin, 0, down, base::Point{region.right(), region.y()}),
      List(
          0,
          base::Rect{region.x(), region.y() + engine::gfx::KeyframeHeight(down),
                     region.width() + engine::gfx::KeyframeWidth(down),
                     region.height()},
          font, flags, up, down) {
  List.SetPeer(*this);
  DropButton.SetPeer(*this);
}

template <class T>
int TDropListClass<T>::Add_Item(T item) {
  base::SafeCopy(buffer().first(base::ToSize(max_length())),
                 item->Description());
  FlagToRedraw();
  return List.Add_Item(item);
}

template <class T>
T TDropListClass<T>::Current_Item() {
  return List.Current_Item();
}

template <class T>
int TDropListClass<T>::Current_Index() {
  return List.Current_Index();
}

template <class T>
void TDropListClass<T>::Set_Selected_Index(int index) {
  if (static_cast<unsigned>(index) < static_cast<unsigned>(List.Count())) {
    List.Set_Selected_Index(index);
    base::SafeCopy(buffer().first(base::ToSize(max_length())),
                   List.Get_Item(Current_Index())->Description());
  } else {
    base::At(buffer(), 0) = '\0';
  }
}

template <class T>
void TDropListClass<T>::ClearFocus() {
  // As DropListClass::ClearFocus().
  if (HasFocus()) {
    Collapse();
  }
  game::EditField::ClearFocus();
}

template <class T>
void TDropListClass<T>::OnPeerAction(InputFlags flags,
                                     engine::window::KeyNumber& key,
                                     const game::Gadget& sender) {
  if ((&sender == &DropButton) && base::Any(flags & InputFlags::kLeftRelease)) {
    if (IsDropped) {
      Collapse();
      key = engine::window::ButtonKey(id());
    } else {
      Expand();
    }
  }

  if (&sender == &List) {
    base::SafeCopy(buffer().first(base::ToSize(max_length())),
                   List.Current_Item()->Description());
    FlagToRedraw();
    key = engine::window::ButtonKey(id());
  }
}

template <class T>
void TDropListClass<T>::Expand() {
  // In no gadget list there is nowhere to put the list, and OnAdded() would
  // not add a dropped one later.
  if (IsDropped || list() == nullptr) {
    return;
  }
  List.set_region(base::Rect{x(), y() + 9, width(), ListHeight});
  // Second in the list: ahead of what it covers, whatever was added first
  // aside.
  list()->AddAfter(List, *list()->gadgets().front());
  List.FlagToRedraw();
  IsDropped = true;
}

template <class T>
void TDropListClass<T>::OnAdded(game::GadgetList& list) {
  list.AddAfter(DropButton, *this);
}

template <class T>
void TDropListClass<T>::OnRemoved(game::GadgetList& list) {
  Collapse();
  list.Remove(DropButton);
}

template <class T>
void TDropListClass<T>::Collapse() {
  if (IsDropped) {
    if (List.list() != nullptr) {
      List.list()->Remove(List);
    }
    IsDropped = false;
  }
}

template <class T>
void TDropListClass<T>::SetPosition(const base::Point position) {
  game::EditField::SetPosition(position);
  List.SetPosition(
      base::Point{position.x(), position.y() + DropButton.height()});
  DropButton.SetPosition(base::Point{position.x() + width(), position.y()});
}

template <class T>
void TDropListClass<T>::Set_Selected_Index(T text) {
  for (int index = 0; index < Count(); index++) {
    if (text == List.Get_Item(index)) {
      Set_Selected_Index(index);
      break;
    }
  }
}

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_DROP_H_
