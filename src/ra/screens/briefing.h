// The mission briefing box: the briefing text typed out on the side's paper,
// a page at a time, with buttons to resume or to watch the briefing movie.

#ifndef CNC_RED_ALERT_RA_SCREENS_BRIEFING_H_
#define CNC_RED_ALERT_RA_SCREENS_BRIEFING_H_

#include <string_view>

namespace ra {

// Returns whether the scenario names a briefing movie and its file is there.
bool HasBriefingMovie();

// Result of displaying the mission briefing dialog.
enum class BriefingAction {
  kPlayVideo,  // User requested to watch the briefing video.
  kResume,     // User chose to resume/continue without video.
};

// Displays the mission briefing text and optionally offers to replay the
// briefing video.
//
// If a briefing video is available, shows "Video" and "Resume" buttons.
// If no video exists, shows only an "OK" button.
BriefingAction RestateMission();

// The first page of a briefing and the text that follows it.
struct BriefingPage {
  std::string_view page;
  // Empty when the text fits on the page, or when nothing but the space it
  // was cut at follows.
  std::string_view rest;
};

// Splits `text` into its first page and the rest. A page holds up to 511
// characters; text that runs on is cut at the last space of those, which
// neither part keeps, or at 511 when there is none. Both parts point into
// `text`.
BriefingPage SplitBriefingPage(std::string_view text);

// Shows a briefing message box with up to two buttons. Long text is
// automatically paginated with a "MORE" button. Fades to black on first page.
// Returns the text ID of the button that was clicked (left_text_id or
// right_text_id).
int ShowBriefingMessageBox(std::string_view text, int left_text_id,
                           int right_text_id, bool fade_to_black = true);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_SCREENS_BRIEFING_H_
