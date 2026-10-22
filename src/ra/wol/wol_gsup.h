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

#ifndef CNC_RED_ALERT_RA_WOL_WOL_GSUP_H_
#define CNC_RED_ALERT_RA_WOL_WOL_GSUP_H_

//	wol_gsup.h			"WOL Game Setup Dialog"
//	ajw 08/06/98

//	Class WOL_GameSetupDialog is a move away from doing dialogs purely in C,
// a format that I've maintained in the login and 	chat dialogs, mimicking
// how dialogs are done elsewhere in the code, but became frustrated with.
// Though I'll follow the same pattern as before, things will be centralized a
// little cleaner through the use of this object. 	Why a standard dialog
// class that would handle common input behavior and so forth (one that this
// class could derive from) 	wasn't written 5 years ago, I don't know...

#include <cstdint>
#include <memory>
#include <vector>

#include "absl/base/attributes.h"
#include "game/ui/edit_field.h"
#include "game/ui/gadget_list.h"
#include "game/ui/gauge.h"
#include "game/ui/shape_button.h"
#include "game/ui/slider.h"
#include "game/ui/text_button.h"
#include "ra/net/session.h"
#include "ra/wol/wolapiob.h"

class PixelView;

namespace ra {

// class WolapiObject;
class IconListClass;
class CheckListClass;
class StaticButtonClass;
class DropListClass;
class BigCheckBoxClass;
class ToolTipClass;

//***********************************************************************************************
enum class RESULT_WOLGSUP {
  RESULT_WOLGSUP_BACKTOCHAT,
  RESULT_WOLGSUP_FATALERROR,
  RESULT_WOLGSUP_HOSTLEFT,
  RESULT_WOLGSUP_STARTGAMEHOST,
  RESULT_WOLGSUP_STARTGAME,
  RESULT_WOLGSUP_RULESMISMATCH,
  RESULT_WOLGSUP_LOGOUT,
};
using enum RESULT_WOLGSUP;

struct GAMEPARAMS {
  GlobalPacketType::ScenarioInfoData Scenario;  // the settings the host sends
  //	My additions to game params. - ajw
  bool bAftermathUnits;
  bool bSlowUnitBuildRate;
};

//***********************************************************************************************
class WOL_GameSetupDialog {
 public:
  WOL_GameSetupDialog(WolapiObject* wolapi ABSL_ATTRIBUTE_LIFETIME_BOUND,
                      bool bIsHost);
  ~WOL_GameSetupDialog();
  WOL_GameSetupDialog(const WOL_GameSetupDialog&) = delete;
  WOL_GameSetupDialog& operator=(const WOL_GameSetupDialog&) = delete;
  WOL_GameSetupDialog(WOL_GameSetupDialog&&) = delete;
  WOL_GameSetupDialog& operator=(WOL_GameSetupDialog&&) = delete;

  RESULT_WOLGSUP Run();

  bool bHost;  //	True when I created the game channel and am the host.

  bool bHostSayGo{
      false};  //	Trigger host instructing all to start game immediately.
  bool bHostWaitingForGoTrigger{
      false};                       //	True while host is waiting for go
                                    // message to bounce back to him and trigger
                                    // start.
  bool bExitForGameTrigger{false};  //	Trigger exiting dialog for game.

  void ProcessGuestRequest(User* pUser, const char* request_data);
  void ProcessInform(char* inform_data);
  void OnGuestJoin(User* pUser);
  void OnGuestLeave(User* pUser);

 protected:
  void Initialize();
  RESULT_WOLGSUP Show();
  void SetSpecialControlStates();
  void BindControls(bool bBind);
  bool ExitGameChannel();
  void DrawScenarioDescripIcon(PixelView& view, const dib::Image* pIcon) const;
  void SetPlayerColor(const char* szName, PlayerColorType Color);
  PlayerColorType GetPlayerColor(const char* szName);
  void SetPlayerHouse(const char* szName, HousesType House);
  HousesType GetPlayerHouse(const char* szName);
  bool SetPlayerAccepted(const char* szName, bool bAccepted);
  bool IveAccepted();
  bool SetPlayerReadyToGo(const char* szName, const char* szReadyState);
  void ResetReadyToGo();
  bool bPlayerReadyToGo(const char* szName);
  bool bAllPlayersReadyToGo();

  bool bParamsUnfresh();
  void SendParams();
  bool AcceptParams(const char* szParams);
  void SetGParamsToCurrent(GAMEPARAMS& GParams) const;

  void AcceptNewGuestPlayerInfo(const char* szMsg);

  bool RequestPlayerColor(PlayerColorType Color);
  bool InformAboutPlayerColor(const char* szName, PlayerColorType Color,
                              User* pUserPriv);
  bool InformAboutPlayerHouse(const char* szName, HousesType House,
                              User* pUserPriv);
  bool InformAboutPlayerAccept(const char* szName, User* pUserPriv);
  bool InformAboutStart();
  bool InformAboutCancelStart();

  void ClearAllAccepts();
  bool bAllGuestsAccept();

  PlayerColorType ColorNextAvailable();

  void GuestIsReadyToPlay(const char* szName, const char* szReadyState);
  bool bNeedScenarioDownload();
  void HostSaysGo();
  void TriggerGameStart(const char* szGoMessage);

  enum class SCENARIO_GAMEKIND {
    SCENARIO_RA = 0,
    SCENARIO_CS,
    SCENARIO_AM,
    SCENARIO_USER,
    SCENARIO_UNINITIALIZED,
  };
  using enum SCENARIO_GAMEKIND;
  void ScenarioDisplayMode(SCENARIO_GAMEKIND ScenKind);

  //	bool	bSpecialAftermathScenario( const char* szScenarioDescription );

 public:
  int d_dialog_w = 0;
  int d_dialog_h = 0;
  int d_dialog_x = 0;
  int d_dialog_y = 0;
  int d_dialog_cx = 0;

  int d_txt6_h = 0;
  int d_margin1 = 0;

  int d_house_w = 0;
  int d_house_h = 0;
  int d_house_x = 0;
  int d_house_y = 0;

  int d_color_w = 0;
  int d_color_h = 0;
  int d_color_x = 0;
  int d_color_y = 0;

  int d_playerlist_w = 0;
  int d_playerlist_h = 0;
  int d_playerlist_x = 0;
  int d_playerlist_y = 0;

  int d_scenariolist_w = 0;
  int d_scenariolist_h = 0;
  int d_scenariolist_x = 0;
  int d_scenariolist_y = 0;

  int d_gamekind_w = 0;
  int d_gamekind_h = 0;
  int d_gamekind_x = 0;
  int d_gamekind_y = 0;

  int d_count_w = 0;
  int d_count_h = 0;
  int d_count_x = 0;
  int d_count_y = 0;

  int d_level_w = 0;
  int d_level_h = 0;
  int d_level_x = 0;
  int d_level_y = 0;

  int d_credits_w = 0;
  int d_credits_h = 0;
  int d_credits_x = 0;
  int d_credits_y = 0;

  int d_aiplayers_w = 0;
  int d_aiplayers_h = 0;
  int d_aiplayers_x = 0;
  int d_aiplayers_y = 0;

  int d_options_w = 0;
  int d_options_h = 0;
  int d_options_x = 0;
  int d_options_y = 0;

  int d_disc_w = 0;
  int d_disc_h = 0;
  int d_disc_x = 0;
  int d_disc_y = 0;

  int d_send_w = 0;
  int d_send_h = 0;
  int d_send_x = 0;
  int d_send_y = 0;

  int d_ok_w = 0;
  int d_ok_h = 0;
  int d_ok_x = 0;
  int d_ok_y = 0;

  int d_cancel_w = 0;
  int d_cancel_h = 0;
  int d_cancel_x = 0;
  int d_cancel_y = 0;

  int d_accept_w = 0;
  int d_accept_h = 0;
  int d_accept_x = 0;
  int d_accept_y = 0;

  int d_amunits_w = 0;
  int d_amunits_h = 0;
  int d_amunits_x = 0;
  int d_amunits_y = 0;

  int d_action_w = 0;
  int d_action_h = 0;
  int d_action_x = 0;
  int d_action_y = 0;

 protected:
  game::GadgetList commands;  //	The controls list.

  std::unique_ptr<IconListClass> pILPlayers;
  std::unique_ptr<IconListClass> pILScens;
  std::unique_ptr<IconListClass> pILDisc;
  char szSendBuffer[MAXCHATSENDLENGTH]{};
  std::unique_ptr<game::EditField> pEditSend;
  std::unique_ptr<game::Gauge> pGaugeCount;
  std::unique_ptr<game::Gauge> pGaugeLevel;
  std::unique_ptr<game::Gauge> pGaugeCredits;
  std::unique_ptr<game::Gauge> pGaugeAIPlayers;
  std::unique_ptr<CheckListClass> pCheckListOptions;
  game::TextButton* pTextBtnOk = nullptr;
  std::unique_ptr<game::TextButton> pTextBtnCancel;
  std::unique_ptr<game::TextButton> pTextBtnAcceptStart;
  std::unique_ptr<game::TextButton> pTextBtnAction;
  StaticButtonClass* pStaticDescrip{nullptr};
  std::unique_ptr<StaticButtonClass> pStaticUnit;
  std::unique_ptr<StaticButtonClass> pStaticLevel;
  std::unique_ptr<StaticButtonClass> pStaticCredits;
  std::unique_ptr<StaticButtonClass> pStaticAIPlayers;
  char szHouseBuffer[25]{};  // buffer for house droplist
  std::unique_ptr<DropListClass> pDropListHouse;
  std::unique_ptr<BigCheckBoxClass> pCheckAftermathUnits;
  std::unique_ptr<game::ShapeButton> pShpBtnScenarioRA;
  std::unique_ptr<game::ShapeButton> pShpBtnScenarioCS;
  std::unique_ptr<game::ShapeButton> pShpBtnScenarioAM;
  std::unique_ptr<game::ShapeButton> pShpBtnScenarioUser;

  std::unique_ptr<ToolTipClass> pTTipAcceptStart;
  std::unique_ptr<ToolTipClass> pTTipCancel;
  std::unique_ptr<ToolTipClass> pTTipAction;

  WolapiObject* pWO;

  GAMEPARAMS GParamsLastSent{};  //	Used merely as a handy container for the
                               // vars I need to set.

  // Param changes are sent by the host at a fixed interval.
  int64_t dwTimeNextParamRefresh = 0;

  HousesType HousePrevious{HOUSE_NONE};

  int nHostLastParamID{0};  //	Host's send update tracking packet ID.
  int nGuestLastParamID{
      0};  //	Guest's record of last ID received from host.

  bool bWaitingToStart{false};

  bool bProcess = false;        //	True means continue doing input loop.
  RESULT_WOLGSUP ResultReturn = RESULT_WOLGSUP_BACKTOCHAT;  //	Value that will be returned from Show().
  char szNameOfHostWhoJustBailedOnUs[WOL_NAME_LEN_MAX]{};  //	If set, triggers
                                                         // setup cancellation.

  bool bParamsReceived{
      false};  //	True after any WOL_GAMEOPT_INFPARAMS messages
               // have been received from a host.

  bool bLeaveDueToRulesMismatchTrigger{false};

  bool bRequestedScenarioDownload = false;

  char szTriggerGameStartInfo[((WOL_NAME_LEN_MAX + 10) * 4) + 60]{};

  //	Tooltips...
  int64_t timeToolTipAppear = 0;
  ToolTipClass* pToolTipHead{
      nullptr};  //	Head of list of ToolTips that parallels gadget list.
  ToolTipClass* pToolTipHitLast{
      nullptr};  //	ToolTip the mouse was last over, or null.

  //	Extra game params...
  bool bAftermathUnits = false;  //	True if aftermath units are to be used in the
                         // game.
  bool bSlowUnitBuildRate = false;

  SCENARIO_GAMEKIND ScenKindCurrent{
      SCENARIO_UNINITIALIZED};  //	Describes what gamekind of
                                // scenarios we are viewing, if host.
  std::vector<const char*>
      ar_szScenarios[4];  //	Lists of scenarios, by SCENARIO_GAMEKIND.
  //	ar_szScenIndexes parallels ar_szScenarios, holds ScenarioIndex. It's
  // actually an int, but I'm using void* to avoid 	template instantiation
  // problems and the need to change defines.h.
  std::vector<int> ar_szScenIndexes[4];

  //------------------------------------------------------------------------
  static constexpr int kButtonDisconnect = 100;
  static constexpr int kButtonLeave =
      101;  //	Note: standard WOL button IDs must match values in
  static constexpr int kButtonRefresh = 102;
  static constexpr int kButtonSquelch = 103;
  static constexpr int kButtonBan = 104;
  static constexpr int kButtonKick = 105;
  static constexpr int kButtonFindpage = 106;
  static constexpr int kButtonOptions = 107;
  static constexpr int kButtonLadder = 108;
  static constexpr int kButtonHelp = 109;
  static constexpr int kButtonPlayerlist = 110;
  static constexpr int kButtonHouse = 111;
  static constexpr int kButtonScenariolist = 112;
  static constexpr int kButtonDisclist = 113;
  static constexpr int kButtonSendedit = 114;
  static constexpr int kButtonCount = 115;
  static constexpr int kButtonLevel = 116;
  static constexpr int kButtonCredits = 117;
  static constexpr int kButtonAiplayers = 118;
  static constexpr int kButtonParams = 119;
  static constexpr int kButtonCancel = 120;
  static constexpr int kButtonAcceptstart = 121;
  static constexpr int kButtonAction = 122;
  static constexpr int kButtonAftermathunits = 123;
  static constexpr int kButtonScenarioRa = 124;
  static constexpr int kButtonScenarioCs = 125;
  static constexpr int kButtonScenarioAm = 126;
  static constexpr int kButtonScenarioUser = 127;

  //------------------------------------------------------------------------
  //	Redraw values: in order from "top" to "bottom" layer of the dialog
  //------------------------------------------------------------------------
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

  RedrawType display = REDRAW_NONE;
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_WOL_WOL_GSUP_H_
