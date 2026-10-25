#ifndef CNC_RED_ALERT_TD_DATA_TEXT_H_
#define CNC_RED_ALERT_TD_DATA_TEXT_H_

#include <string_view>

#include "engine/file/string_table.h"
#include "td/assets/assets.h"
#include "td/startup/conquer.h"

namespace td {

// Returns the text for the text number `index`, or an empty view when the
// table has no such entry. The view is followed by a null character and stays
// valid while the text table is loaded.
inline std::string_view TextStringView(const int index) {
  // can't find a conquer.eng that contains these
  switch (index) {
    case TXT_READING_IMAGE_DATA:
      return "READING IMAGE DATA";
    case TXT_ANALYZING:
      return "ANALYZING";
    case TXT_ENHANCING_IMAGE_DATA:
      return "ENHANCING IMAGE DATA";
    case TXT_ISOLATING_OPERATIONAL_THEATER:
      return "ISOLATING OPERATIONAL THEATER";
    case TXT_ESTABLISHING_TRADITIONAL_BOUNDARIES:
      return "ESTABLISHING TRADITIONAL BOUNDARIES";
    case TXT_FOR_VISUAL_REFERENCE:
      return "FOR VISUAL REFERENCE";
    case TXT_ENHANCING_IMAGE:
      return "ENHANCING IMAGE";
    case TXT_BONUS_MISSIONS:
      return "Bonus Missions";
    case TXT_BONUS_MISSION_1:
      return "Bonus Mission 1";
    case TXT_BONUS_MISSION_2:
      return "Bonus Mission 2";
    case TXT_BONUS_MISSION_3:
      return "Bonus Mission 3";
    case TXT_BONUS_MISSION_4:
      return "Bonus Mission 4";
    case TXT_BONUS_MISSION_5:
      return "Bonus Mission 5";
    default:
      break;
  }
  return Extract_String(TheAssets().system_strings(), index);
}

// The same as a C string, or nullptr when the table has no such entry.
inline const char* Text_String(const int index) {
  return TextStringView(index).data();
}

}  // namespace td

#endif  // CNC_RED_ALERT_TD_DATA_TEXT_H_
