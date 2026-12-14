// Reads and edits the fields packed into scenario file names.
//
// A campaign scenario is named "SC<side><NN><dir><variant>.INI", e.g.
// "SCG05EA.INI": NN is the two-character number and the variant letter
// (A, B, ...) picks one of the alternative maps for that scenario.
//
// Multiplayer scenarios are named "SCM<id><house>.INI". Scenarios numbered
// above 24 belong to Counterstrike; scenarios with an alphabetical name
// (e.g. "SCMJGEA.INI") belong to Aftermath.

#ifndef CNC_RED_ALERT_RA_DATA_MISSION_ID_H_
#define CNC_RED_ALERT_RA_DATA_MISSION_ID_H_

#include <string>
#include <string_view>

namespace ra {

// Returns true if `file_name` names a Counterstrike multiplayer scenario:
// an uppercase "SCM" followed by a two- or three-digit scenario number greater
// than 24, e.g. "SCM25EA.INI" or "SCM100.INI". The prefix match is
// case-sensitive here but not in IsMissionAftermath(); both preserve the
// original game's behavior.
bool IsMissionCounterstrike(std::string_view file_name);

// Returns true if `file_name` names an Aftermath multiplayer scenario: "scm"
// (case-insensitive) followed by either a non-digit ("SCMJGEA.INI") or two
// digits and a non-digit. Note that a name like "SCM25EA.INI" matches both
// this and IsMissionCounterstrike(); callers that need an exclusive
// classification check IsMissionCounterstrike() first.
bool IsMissionAftermath(std::string_view file_name);

// Returns the campaign scenario name `file_name` with its number replaced by
// EncodeScenarioNumber(`scenario`). ("SCG05EA.INI", 6) gives "SCG06EA.INI".
// Returns `file_name` unchanged if it is too short to hold a number.
std::string MissionWithNumber(std::string_view file_name, int scenario);

// Returns the campaign scenario name `file_name` with its variant letter
// replaced by `variant`: ("SCG05EA.INI", 'B') gives "SCG05EB.INI". Returns
// `file_name` unchanged if it is too short to hold a variant.
std::string MissionWithVariant(std::string_view file_name, char variant);

// Writes the two-character scenario number field. Numbers 0-99 use two
// decimal digits. Numbers 100-935 use base 36 with a leading letter
// ('A' counts as zero), so 100 is "CS" and 935 is "ZZ".
std::string EncodeScenarioNumber(int number);

// Reads an encoded scenario number in either case. The editor accepts
// decimal input of any length and ignores text after a base-36 pair.
int ParseScenarioNumber(std::string_view digits);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_DATA_MISSION_ID_H_
