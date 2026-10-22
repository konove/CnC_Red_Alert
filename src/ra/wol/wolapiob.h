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

//	WolapiOb.h
//	ajw 07/10/98

//	Class WolapiObject is mainly a container so I can avoid globals and keep
// things clean. 	All WOLAPI interfacing will be done through this object.
// It's lifetime will begin when 	API functions are first needed and end
// when we are finished with the API - this will 	presumably parallel the
// duration of the user's connection to WOL.

#ifndef CNC_RED_ALERT_RA_WOL_WOLAPIOB_H_
#define CNC_RED_ALERT_RA_WOL_WOLAPIOB_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/platform.h"
#include "game/ui/shape_button.h"
#include "ra/assets/dib.h"
#include "ra/assets/winbits.h"
#include "ra/ui/iconlist.h"
#include "ra/wol/rawolapi.h"

namespace ra {

//***********************************************************************************************
class IconListClass;
class WOL_GameSetupDialog;
class StaticButtonClass;
class ToolTipClass;

#define PUMPSLEEPDURATION \
  300  //	Milliseconds between PumpMessages() calls.
#define EMERGENCY_TIMEOUT \
  40000  //	Longest we wait for a wolapi response before terminating
         // everything.

//	Milliseconds between automatic behaviors.
#define WOLAPIPUMPWAIT 300
#define CHANNELUPDATEWAIT 45000

#define WOL_NAME_LEN_MAX 10      //	Includes null-terminator.
#define WOL_PASSWORD_LEN 9       //	Includes null-terminator.
#define WOL_CHANNAME_LEN_MAX 17  //	Includes null-terminator.
#define WOL_CHANKEY_LEN_MAX 9    //	Includes null-terminator.

#define CHAT_USER_SQUELCHED \
  0x0004  //	Will theoretically be added to the api and implemented.

#define LOBBYPASSWORD \
  "not_a_valid_password"  // Password removed per Security review - LFeenanEA,
                          // 26th February 2025

#define USERCANCELLED 1
#define PATCHDOWNLOADED 2
#define PATCHAVOIDED 3

//	Special hidden descriptors added to channel list items.
//	These serve double-duty as tooltip help text.
#define CHANNELTYPE_TOP TXT_WOL_CHANNELTYPE_TOP
#define CHANNELTYPE_OFFICIALCHAT TXT_WOL_CHANNELTYPE_OFFICIALCHAT
#define CHANNELTYPE_USERCHAT TXT_WOL_CHANNELTYPE_USERCHAT
#define CHANNELTYPE_GAMES TXT_WOL_CHANNELTYPE_GAMES
#define CHANNELTYPE_GAMESOFTYPE "GamesOfType"  //	Not seen.
#define CHANNELTYPE_CHATCHANNEL "ChatChannel"  //	Not seen.
#define CHANNELTYPE_GAMECHANNEL "GameChannel"  //	Not seen.
#define CHANNELTYPE_LOADING TXT_WOL_CHANNELTYPE_LOADING
#define CHANNELTYPE_LOBBIES TXT_WOL_CHANNELTYPE_LOBBIES
#define CHANNELTYPE_LOBBYCHANNEL "LobbyChannel"  //	Not seen.

enum class WOL_LEVEL {
  WOL_LEVEL_TOP,            //	Viewing top level menu choices.
  WOL_LEVEL_OFFICIALCHAT,   //	Viewing official chat channels.
  WOL_LEVEL_USERCHAT,       //	Viewing user chat channels.
  WOL_LEVEL_INCHATCHANNEL,  //	In a chat channel.
  WOL_LEVEL_GAMES,          //	Viewing types (skus) of games.
  WOL_LEVEL_GAMESOFTYPE,    //	Viewing game channels of a type.
  WOL_LEVEL_INGAMECHANNEL,  //	In a game channel.
  WOL_LEVEL_LOBBIES,        //	Viewing the game lobbies.
  WOL_LEVEL_INLOBBY,        //	In a "lobby" chat channel.
  WOL_LEVEL_INVALID
};
using enum WOL_LEVEL;

struct WOL_GAMETYPEINFO {
  int iGameType = 0;
  char szName[128]{};
  char szURL[256]{};
  //	The icon for this game type, once downloaded. Was a GlobalAlloc handle
  //	plus the pointer you got by locking it; the image owns its own memory
  //	now, and empty means the download has not happened or did not work.
  std::optional<dib::Image> Icon;
};

//	Header values for game options messages. Note that 0 is not used!
enum class WOL_GAMEOPT {
  WOL_GAMEOPT_REQCOLOR = 1,  //	REQuest = guest asks game host for a color
  WOL_GAMEOPT_INFCOLOR,      //	INForm = game host tells guests color of a
                             // single player (not "accept-canceling")
  WOL_GAMEOPT_INFPARAMS,     //	host tells guests all common game params
  WOL_GAMEOPT_REQHOUSE,      //	guest tells host he's changed house (REQ because
                             // it's guest->host)
  WOL_GAMEOPT_INFHOUSE,      //	host tells guests about new house of a single
                             // player
  WOL_GAMEOPT_REQACCEPT,     //	guest tells host he accepts current params
  WOL_GAMEOPT_INFACCEPT,     //	host tells guests that a player accepted
  WOL_GAMEOPT_INFSTART,      //	host tell guests to go into wait for start mode
  WOL_GAMEOPT_REQSTART,      //	guest acknowledges WOL_GAMEOPT_INFSTART
  WOL_GAMEOPT_REQSTART_BUTNEEDSCENARIO,  //	guests acks WOL_GAMEOPT_INFSTART
                                         // and asks for scenario download
  WOL_GAMEOPT_INFCANCELSTART,  //	host tells guests to cancel game start,
                               // as a change arrived or player joined/left
  WOL_GAMEOPT_INFGO,           //	host tells everyone to start
  WOL_GAMEOPT_INFNEWGUESTPLAYERINFO,  //	host tells new guest a lot of
                                      // stuff about everyone that's in the game
};
using enum WOL_GAMEOPT;
inline constexpr int kDibiconOwner = 0;
inline constexpr int kDibiconSquelch = kDibiconOwner + 1;
inline constexpr int kDibiconLatency = kDibiconSquelch + 1;
inline constexpr int kDibiconAccept = kDibiconLatency + 1;
inline constexpr int kDibiconNotaccept = kDibiconAccept + 1;
inline constexpr int kDibiconUser = kDibiconNotaccept + 1;
inline constexpr int kDibiconPrivate = kDibiconUser + 1;
inline constexpr int kDibiconTournament = kDibiconPrivate + 1;
inline constexpr int kDibiconVoice = kDibiconTournament + 1;
#define NUMDIBICONS 9

struct DIBICONINFO {
  char szFile[50]{};
  std::optional<dib::Image> Icon;
};

//	See SaveChat()...
#define SAVECHATWIDTH \
  150            //	Wider than text that will fit in the chat list window.
struct CHATSAVE  //	What we save about each individual list item.
{
  char szText[SAVECHATWIDTH + 1]{};
  IconList_ItemExtras ItemExtras;  //	Only color is used.
};

struct CREATEGAMEINFO {
  enum class GAMEKIND  //	Gets or'ed with lobby number in channel
                       //'reserved'
                       // field.
  {
    RAGAME = 0x01000000,
    CSGAME = 0x02000000,
    AMGAME = 0x04000000,
  };
  using enum GAMEKIND;

  bool bCreateGame = false;  //	True if user confirms game creation.
  int iPlayerMax = 0;    //	NOT number of players, but maximum number allowed into
                     // game channel.
  int iPlayerCount = 0;  //	Number of initial human players in game. Set at game
                     // launch, used for stats.
  bool bTournament = false;
  bool bPrivate = false;
  GAMEKIND GameKind = RAGAME;
  char szPassword[WOL_CHANKEY_LEN_MAX]{};  //	If not blank, key for private
                                         // game.
};

// The icon held by one of the structs above, in the type-erased form
// IconListClass and DrawDib take, or null when there is none. The matching
// ICONKIND is always ICON_DIB.
template <typename IconInfo>
void* IconPointer(IconInfo& Info ABSL_ATTRIBUTE_LIFETIME_BOUND) {
  return Info.Icon.has_value() ? &*Info.Icon : nullptr;
}

// The same icon, typed, for the drawing code that does not go through
// IconListClass.
template <typename IconInfo>
const dib::Image* IconImage(
    const IconInfo& Info ABSL_ATTRIBUTE_LIFETIME_BOUND) {
  return Info.Icon.has_value() ? &*Info.Icon : nullptr;
}

// Draws the icon held by one of the structs above, if it loaded at all. The
// artwork comes down from the server, so a missing icon is a state the lobby
// has to survive rather than an error.
template <typename IconInfo>
void DrawDibIfLoaded(PixelView& view, const IconInfo& Info, int xDest,
                     int yDest, int iWidth, WindowNumberType window) {
  if (Info.Icon.has_value()) {
    DrawDib(view, *Info.Icon, xDest, yDest, iWidth, window);
  }
}

//***********************************************************************************************
// The palette the screen is showing, in the form dib::RemapToPalette wants.
// This replaces GetCurrentScreenPalette(), which asked DirectDraw for the
// surface palette and built a GDI HPALETTE from it -- the only DirectDraw call
// left anywhere in the tree.
std::array<dib::Color, dib::kPaletteSize> CurrentScreenPalette();
// char*		LoadFileIntoMemory( const char* szFileName, int& iLength
// );

//***********************************************************************************************
// The fields below are grouped by what they are for -- the three interfaces
// and their sinks, the server addresses, the chat dialog's gadgets -- rather
// than by size, which costs 37 bytes of padding. Exactly one of these exists
// while the player is connected, so reordering ~100 fields to save those bytes
// would trade a readable class for nothing measurable.
// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding)
class WolapiObject {
 public:
  WolapiObject();
  virtual ~WolapiObject();
  WolapiObject(const WolapiObject&) = delete;
  WolapiObject& operator=(const WolapiObject&) = delete;
  WolapiObject(WolapiObject&&) = delete;
  WolapiObject& operator=(WolapiObject&&) = delete;

  IChat* pChat{nullptr};
  IDownload* pDownload{nullptr};
  INetUtil* pNetUtil = nullptr;
  DWORD dwChatAdvise{0};  //	Value that identifies the "connection" from chat
                          // to chatsink.
  DWORD dwDownloadAdvise{0};
  DWORD dwNetUtilAdvise = 0;

  RAChatEventSink* pChatSink{nullptr};
  RADownloadEventSink* pDownloadSink{nullptr};
  RANetUtilEventSink* pNetUtilSink = nullptr;

  bool bChatShownBefore{false};

  char szLadderServerHost[150]{};
  int iLadderServerPort = 0;
  char szGameResServerHost1[150]{};
  int iGameResServerPort1 = 0;
  char szGameResServerHost2[150]{};
  int iGameResServerPort2 = 0;

  bool bFindEnabled{true};  //	I have to maintain these, though wolapi should
                            // do it for me...
  bool bPageEnabled{true};  //	Note they are initialized true, as is currently
                            // the case in wol.
  bool bLangFilter{true};   //
  bool bAllGamesShown{true};

  bool bEggSounds{
      true};  //	Easter egg related. True = user actions trigger sounds.
  bool bEgg8Player{
      false};  //	True = 8 player games can be created. This is hidden so
               // that we don't really have to support the feature...

  WOL_LEVEL CurrentLevel{WOL_LEVEL_TOP};
  WOL_LEVEL LastUpdateChannelCallLevel = WOL_LEVEL_INVALID;
  char szMyName[WOL_NAME_LEN_MAX]{};  //	Local user's name, valid while
                                    // connected.
  char szMyRecord[WOL_NAME_LEN_MAX + 80]{};
  char szMyRecordAM[WOL_NAME_LEN_MAX + 80]{};
  bool bMyRecordUpdated{
      false};  //	True when szMyRecord has changed and not yet
               // recognized by chat dialog.
  char szChannelListTitle[100]{};
  bool bChannelListTitleUpdated{false};
  char szChannelNameCurrent[WOL_CHANNAME_LEN_MAX]{};
  bool bChannelOwner{false};
  char szChannelReturnOnGameEnterFail[WOL_CHANNAME_LEN_MAX]{};

  int iLobbyReturnAfterGame{-1};  //	When in game channel, part of the value
                                  // of the channel's 'reserved' field.

  bool bReturningAfterGame{false};

  int iLobbyLast{-1};  //	Number of last lobby we personally were in.

  //	CREATEGAMEINFO::GAMEKIND GameKindCurrent;	//	Kind of game
  //(Red Alert, CS, AM) we are in game setup for.
  CREATEGAMEINFO GameInfoCurrent{};  //	Kind of game (Red Alert, CS, AM, tournament,
                    // private) we are in game setup for.
  bool bEnableNewAftermathUnits = false;  //	Used to pass game parameter back to init
                                  // only.

  int64_t dwTimeNextWolapiPump;
  int64_t dwTimeNextChannelUpdate{0};

  DIBICONINFO DibIconInfos[NUMDIBICONS];

  HRESULT hresPatchResults = 0;  //	Used when a patch has been downloaded or
                             // cancelled.

  WOL_GameSetupDialog* pGSupDlg{
      nullptr};  //	When in a game channel, setting up a
                 // game; ptr to the dialog.

  bool bInGame{false};           //	True while playing a game.
  bool bConnectionDown = false;  //	Flag used while in a game, set to true if
                         // connection goes down.
  bool bGameServer = false;  //	Flag used while in a game, true if game server (host).

  uint32_t TournamentOpponentIP = 0;  //	Valid while playing a tournament
                                      // game. IP address of opponent.

  bool bPump_In_Call_Back{
      false};  //	Used to enable PumpMessages during ServiceRealTime(),
               // for when we're in a modal dialog.

  bool bSelfDestruct{
      false};  //	If set true, causes logout and deletion of
               // wolapi object.

  char szWebBrowser[engine::platform::kMaxPath + 1]{};

  //	For "disconnect pinging".
  bool bDoingDisconnectPinging{false};
  bool bDisconnectPingingCompleted = false;
  int iDisconnectPingCurrent = 0;
  DISCONNECT_PING_STATUS DisconnectPingResult_Server[DISCONNECT_PING_COUNT]{};
  DISCONNECT_PING_STATUS DisconnectPingResult_Opponent[DISCONNECT_PING_COUNT]{};

  //	Used for in-game paging and responding.
  char szExternalPager[WOL_NAME_LEN_MAX]{};  //	Last person to page me from
                                           // outside the game, or blank for
                                           // none.
  bool bFreezeExternalPager{false};

  bool bShowRankRA{
      true};  //	true = view RA rankings, false = view AM rankings
  bool bShowRankUpdated{false};  //	set true when bShowRankRA value changes

  //	Standard wol buttons.
  std::span<const std::byte> pShpDiscon;
  std::span<const std::byte> pShpLeave;
  std::span<const std::byte> pShpRefresh;
  std::span<const std::byte> pShpSquelch;
  std::span<const std::byte> pShpBan;
  std::span<const std::byte> pShpKick;
  std::span<const std::byte> pShpFindpage;
  std::span<const std::byte> pShpOptions;
  std::span<const std::byte> pShpLadder;
  std::span<const std::byte> pShpHelp;
  std::unique_ptr<game::ShapeButton> pShpBtnDiscon;
  std::unique_ptr<game::ShapeButton> pShpBtnLeave;
  std::unique_ptr<game::ShapeButton> pShpBtnRefresh;
  std::unique_ptr<game::ShapeButton> pShpBtnSquelch;
  std::unique_ptr<game::ShapeButton> pShpBtnBan;
  std::unique_ptr<game::ShapeButton> pShpBtnKick;
  std::unique_ptr<game::ShapeButton> pShpBtnFindpage;
  std::unique_ptr<game::ShapeButton> pShpBtnOptions;
  std::unique_ptr<game::ShapeButton> pShpBtnLadder;
  std::unique_ptr<game::ShapeButton> pShpBtnHelp;
  std::unique_ptr<ToolTipClass> pTTipDiscon;
  std::unique_ptr<ToolTipClass> pTTipLeave;
  std::unique_ptr<ToolTipClass> pTTipRefresh;
  std::unique_ptr<ToolTipClass> pTTipSquelch;
  std::unique_ptr<ToolTipClass> pTTipBan;
  std::unique_ptr<ToolTipClass> pTTipKick;
  std::unique_ptr<ToolTipClass> pTTipFindpage;
  std::unique_ptr<ToolTipClass> pTTipOptions;
  std::unique_ptr<ToolTipClass> pTTipLadder;
  std::unique_ptr<ToolTipClass> pTTipHelp;

  WOL_GAMETYPEINFO OldRAGameTypeInfos[3];  //	Used for storing old red alert
                                           // icons only.

  [[nodiscard]] bool bLoggedIn() const;

  void LinkToChatDlg(IconListClass* chat_list, IconListClass* channels_list,
                     IconListClass* users_list, StaticButtonClass* static_users);
  void ClearListPtrs();
  void LinkToGameDlg(IconListClass* pILDisc, IconListClass* players_list);

  void PrepareButtonsAndIcons();

  bool bSetupCOMStuff();
  void UnsetupCOMStuff();

  void PrintMessage(const char* szText,
                    PlayerColorType iColorRemap = PCOLOR_NONE);
  void PrintMessage(const char* szText, RemapControlType* pColorRemap);

  HRESULT GetChatServer();
  HRESULT AttemptLogin(const char* szName, const char* szPass,
                       bool bPassIsMangled);
  void Logout();
  bool UpdateChannels(int iChannelType, CHANNELFILTER ChannelFilter,
                      bool bAutoping);
  void OnChannelList();
  void ListChannels();
  HRESULT ChannelJoin(const char* szChannelName, const char* szKey);
  HRESULT ChannelJoin(Channel* pChannelToJoin);
  bool ChannelLeave();
  //	bool		UserList();
  bool ListChannelUsers();

  bool bItemMarkedAccepted(int iIndex);
  bool MarkItemAccepted(int iIndex, bool bAccept);
  bool bItemMarkedReadyToGo(int iIndex);
  void MarkItemReadyToGo(int iIndex, const char* szReadyState);
  bool bItemMarkedNeedScenario(int iIndex);
  //	Copies the player name out of a game-channel list item into szDest,
  //	truncating to iSize rather than overflowing.
  static void PullPlayerName_Into_From(std::span<char> szDest,
                                       const char* szSource);
  static HousesType PullPlayerHouse_From(const char* szSource);
  //	Writes a game-channel player list item into szDest, truncating
  //	rather than overflowing.
  void WritePlayerListItem(std::span<char> szDest, const char* szName,
                           HousesType House) const;

  void RequestPlayerPings();

  void SendMessage(const char* szMessage, IconListClass& ILUsers, bool bAction);
  bool ChannelCreate(
      const char* szChannelName, const char* szKey, bool bGame = false,
      int iMaxPlayers = 0, bool bTournament = false, int iLobby = 0,
      CREATEGAMEINFO::GAMEKIND GameKind = CREATEGAMEINFO::RAGAME);
  void DoFindPage();
  HRESULT Locate(const char* szUser);
  HRESULT Page(const char* szUser, const char* szSend, bool bWaitForResult);
  void DoKick(IconListClass* pILUsersOrPlayers, bool bAndBan);
  bool Kick(User* pUserToKick);
  bool Ban(User* pUserToKick);
  void DoSquelch(IconListClass* pILUsersOrPlayers);
  bool Squelch(User* pUserToSquelch);
  void DoOptions();
  bool DoLadder();
  bool DoHelp();
  bool DoWebRegistration();
  bool DoGameAdvertising(const Channel* pChannel);
  bool SpawnBrowser(const char* szURL);

  void ChannelListTitle(const char* szTitle);
  bool EnterLevel_Top();
  bool EnterLevel_OfficialChat();
  bool EnterLevel_UserChat();
  bool EnterLevel_Games();
  bool EnterLevel_GamesOfType(WOL_GAMETYPEINFO* pGameTypeInfo);
  bool EnterLevel_Lobbies();
  bool OnEnteringChatChannel(const char* szChannelName, bool bICreatedChannel,
                             int iLobby);
  void OnExitingChatChannel();
  bool ExitChatChannelForGameChannel();
  bool OnEnteringGameChannel(const char* szChannelName, bool bICreatedChannel,
                             const CREATEGAMEINFO& CreateGameInfo);
  bool OnEnteringGameSetup();
  void OnFailedToEnterGameChannel();
  void OnExitingGameChannel();
  // Takes the buttons the chat dialog and the game setup dialog share out of
  // the gadget list of the dialog that is being left.
  void RemoveSharedButtons();
  void RejoinLobbyAfterGame();

  bool RequestLadders(const char* szName);
  bool RequestIPs(const char* szName);

  void SaveChat();
  void RestoreChat();
  void AddHostLeftMessageToSavedChat(const char* szName);
  void AddMessageToSavedChat(const char* szMessage);
  void DeleteSavedChat();
  void GenericErrorMessage();

  //	Picks a lobby to drop the player into and writes its name into
  //	szNameToSet, truncating to iSize rather than overflowing. False if
  //	there are no lobbies.
  bool GetNameOfBeginningLobby(std::span<char> szNameToSet);
  bool GetLobbyChannels();

  const char* pGameHostName();
  User* pGameHost();
  bool SendGameOpt(const char* szSend, User* pUserPriv);
  bool RequestGameStart();
  bool SendGo(const char* szSend);

  void Init_DisconnectPinging();
  bool Pump_DisconnectPinging();
  void DisconnectPingResultsString(char* szStringToSet);

  void SetOptionDefaults();
  void SetOptions(bool bEnableFind, bool bEnablePage, bool bLangFilterOn,
                  bool bShowAllGames);

 protected:
  void GetGameTypeInfo(int iGameType, WOL_GAMETYPEINFO& GameTypeInfo,
                       std::span<const dib::Color> palette) const;
  void* IconForGameType(int iGameType) ABSL_ATTRIBUTE_LIFETIME_BOUND;
  [[nodiscard]] const char* NameOfGameType(int iGameType) const ABSL_ATTRIBUTE_LIFETIME_BOUND;
  [[nodiscard]] const char* URLForGameType(int iGameType) const ABSL_ATTRIBUTE_LIFETIME_BOUND;

  //	Used by the general chat dialog.
  IconListClass* pILChat{nullptr};       //	Main messages list.
  IconListClass* pILChannels = nullptr;  //	Channels list.
  IconListClass* pILUsers{nullptr};      //	Users list.

  //	IconListClass*			pILDisc;			//
  // Main messages list.		(pILChat is used.)
  IconListClass* pILPlayers{nullptr};  //	Players list.

  StaticButtonClass* pStaticUsers{
      nullptr};  //	Title for a users list. Used by main
                 // chat dialog only, not by game setup.

  std::vector<WOL_GAMETYPEINFO> GameTypeInfos;
  unsigned int nGameTypeInfos{0};

  float fLatencyToIconWidth = 0.0F;
  //	Width in pixels of the latency bar icon, or 0 if it did not load. Kept
  //	beside fLatencyToIconWidth so the list code does not have to reach into
  //	an optional it cannot check from where it stands.
  int iLatencyIconWidth = 0;

  std::vector<CHATSAVE> SavedChat;  //	See SaveChat().
};

// The one Westwood Online session, or nullptr when the game is not logged in.
// WOL_Main creates it and leaves it around after logout so the game results
// can still be sent.

// Set when the player dismisses the waiting-to-reconnect dialog during an
// Internet game. Cancelling counts as a forfeit, so the game results the
// stats code sends afterwards report this player as the one who quit.

// Appends a line of chat text to `ILTarget`, colored by player color or remap.
void WOL_PrintMessage(IconListClass& ILTarget, const char* szText,
                      PlayerColorType iColorRemap = PCOLOR_NONE);
void WOL_PrintMessage(IconListClass& ILTarget, const char* szText,
                      RemapControlType* pColorRemap);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_WOL_WOLAPIOB_H_
