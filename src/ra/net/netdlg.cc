/*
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

/* $Header: /CounterStrike/NETDLG.CPP 13    10/13/97 2:20p Steve_t $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                         						  *
 *                 Project Name : Command & Conquer
 **
 *                                                                         						  *
 *                    File Name : NETDLG.CPP
 **
 *                                                                         						  *
 *                   Programmer : Bill Randolph
 **
 *                                                                         						  *
 *                   Start Date : January 23, 1995
 **
 *                                                                         						  *
 *                  Last Update : December 12, 1995 [BRR]
 **
 *                                                                         						  *
 *---------------------------------------------------------------------------------------------*
 *                                                                         						  *
 * These routines establish & maintain peer-to-peer connections between this
 *system				  * and all others in the game.  Each
 *system finds out the IPX address of the others,			  * and
 *forms a direct connection (IPXConnectionClass) to that system.  Systems are
 ** found out via broadcast queries.  Every system broadcasts its queries, and
 *every				  * system replies to queries it receives.  At
 *the point when the game owner signals				  * 'OK', every
 *system must know about all the other systems in the game.
 **
 *                                                                         						  *
 * How Bridges are handled:
 ** Currently, bridges are handled by specifying the destination IPX address of
 *the				  * "server" (game owner's system) on the
 *command-line.  This address is used to * derive a broadcast address to that
 *destination network, and this system's queries			  * are
 * broadcast over its network & the server's network; replies to the queries
 * come			  * with each system's IPX address attached, so once we
 * have the address, we can form			  * a connection with
 * any system on the bridged net.
 **
 *                                                                         						  *
 * The flaw in this plan is that we can only cross one bridge.  If there are 3
 *nets				  * bridged (A, B, & C), and the server is on
 *net B, and we're on net A, our broadcasts			  * will reach
 *nets A & B, but not C.  The way to circumvent this (if it becomes a problem)
 ** would be to have the server tell us what other systems are in its game, not
 *each				  * individual player's system.  Thus, each
 *system would find out about all the other systems	  * by interacting with
 *the game's owner system (this would be more involved than what
 ** I'm doing here).
 **
 *                                                                         						  *
 * Here's a list of all the different packets sent over the Global Channel:
 **
 *																															  *
 *	NET_QUERY_GAME
 ** (no other data)
 ** NET_ANSWER_GAME
 ** Name:					game owner's name
 ** GameInfo:			game's version & open state
 ** NET_QUERY_PLAYER
 ** Name:					name of game we want players to
 *respond for				  * NET_ANSWER_PLAYER
 ** Name:					player's name
 ** PlayerInfo:			info about player
 ** NET_CHAT_ANNOUNCE
 ** Chat:					unique id of the local node, so
 *I can tell				  * if this chat announcement is from
 *myself					  * NET_QUERY_JOIN
 ** Name:					name of player wanting to join
 ** PlayerInfo:			player's requested house, color, & version range
 ** NET_CONFIRM_JOIN
 ** PlayerInfo:			approves player's house & color
 ** NET_REJECT_JOIN
 ** Reject.Why:			tells why we got rejected
 ** NET_GAME_OPTIONS
 ** ScenarioInfo:		info about scenario
 ** NET_SIGN_OFF
 ** Name:					name of player signing off
 ** NET_PING
 ** (no other data)
 ** NET_GO
 ** Delay:            value of one-way response time, in frames               *
 * 																														  *
 *---------------------------------------------------------------------------------------------*
 * Functions: * Init_Network -- initializes network stuff
 ** Shutdown_Network -- shuts down network stuff
 ** Process_Global_Packet -- responds to remote queries
 ** Destroy_Connection -- destroys the given connection
 ** Remote_Connect -- handles connecting this user to others
 ** Net_Join_Dialog -- lets user join an existing game, or start a new one
 ** Request_To_Join -- Sends a JOIN request packet to game owner
 ** Unjoin_Game -- Cancels joining a game * Send_Join_Queries -- sends queries
 *for the Join Dialog
 ** Get_Join_Responses -- sends queries for the Join Dialog
 ** Net_New_Dialog -- lets user start a new game
 ** Get_NewGame_Responses -- processes packets for New Game dialog *
 *   Compute_Name_CRC -- computes CRC from char string * Net_Reconnect_Dialog --
 *Draws/updates the network reconnect dialog                        *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */
//	Warning - Most disgusting cpp file of all time. ajw

#include "ra/net/netdlg.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/enum_array.h"
#include "base/fixed.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/random.h"
#include "base/rect.h"
#include "base/strings/format.h"
#include "base/strings/safe_string.h"
#include "engine/crypto/key_phrase_hash.h"
#include "engine/file/game_file.h"
#include "engine/file/mix_archive.h"
#include "engine/file/search_paths.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/net/ipxaddr.h"
#include "engine/net/ipxmgr.h"
#include "engine/platform/random_seed.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/game_clock.h"
#include "game/ui/edit_field.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/gauge.h"
#include "game/ui/input.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/assets/audio.h"
#include "ra/assets/installation.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/config.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/random_pick.h"
#include "ra/core/special_flags.h"
#include "ra/data/mission_id.h"
#include "ra/data/rules.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug_state.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/ipxgconn.h"
#include "ra/net/mplayer.h"
#include "ra/net/network.h"
#include "ra/net/nulldlg.h"
#include "ra/net/queue.h"
#include "ra/net/sendfile.h"
#include "ra/net/session.h"
#include "ra/objects/house.h"
#include "ra/objects/type.h"
#include "ra/saveload/saveload.h"
#include "ra/screens/expand.h"
#include "ra/screens/goptions.h"
#include "ra/startup/conquer.h"
#include "ra/startup/game_state.h"
#include "ra/startup/init.h"
#include "ra/startup/startup.h"
#include "ra/startup/version.h"
#include "ra/ui/cheklist.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/colrlist.h"
#include "ra/ui/dialog.h"
#include "ra/ui/drop.h"
#include "ra/ui/msgbox.h"
#include "ra/ui/msglist.h"
#include "ra/ui/statbtn.h"
#include "ra/ui/ui_skin.h"
#include "ra/wol/wol_main.h"
#include "ra/wol/wolapiob.h"
#include "ra/wol/wolstrng.h"

namespace ra {

using enum engine::window::KeyNumber;

// #define OLDWAY			1

// Size of the heap buffers holding the "xxx's Game" entries of the game list:
// a player name plus room for the surrounding text and brackets.
constexpr size_t kGameListItemSize = MPLAYER_NAME_MAX + 64;

// HashKeyPhrase() code of the chat message that, sent from the network join
// dialog, fills the player list with scripted Westwood staff who chat among
// themselves. The original phrase is unknown and the hash collides freely;
// "HAPPY WITS" is one of many phrases that produce this code.
constexpr uint32_t kWestwoodChatCode = 0x72A47EF6;  // "HAPPY WITS"

//---------------------------------------------------------------------------
//	The possible states of the join-game dialog
//---------------------------------------------------------------------------
enum class JoinStateType {
  JOIN_REJECTED = -1,    // we've been rejected
  JOIN_NOTHING,          // we're not trying to join a game
  JOIN_WAIT_CONFIRM,     // we're asking to join, & waiting for confirmation
  JOIN_CONFIRMED,        // we've been confirmed
  JOIN_GAME_START,       // the game we've joined is starting
  JOIN_GAME_START_LOAD,  // the game we've joined is starting; load saved game
};
using enum JoinStateType;

//---------------------------------------------------------------------------
//	The possible return codes from Get_Join_Responses()
//---------------------------------------------------------------------------
enum class JoinEventType {
  EV_NONE,            // nothing happened
  EV_STATE_CHANGE,    // Join dialog is in a new state
  EV_NEW_GAME,        // a new game formed, or is now open
  EV_NEW_PLAYER,      // a new player was detected
  EV_PLAYER_SIGNOFF,  // a player has signed off
  EV_GAME_SIGNOFF,    // a gamed owner has signed off
  EV_GAME_OPTIONS,    // a game options packet was received
  EV_MESSAGE,         // a message was received
};
using enum JoinEventType;

//---------------------------------------------------------------------------
//	The possible reasons we're rejected from joining a game
//---------------------------------------------------------------------------
enum class RejectType {
  REJECT_NONE = -1,        // no rejection received
  REJECT_DUPLICATE_NAME,   // player's name is a duplicate
  REJECT_GAME_FULL,        // game is full
  REJECT_VERSION_TOO_OLD,  // joiner's version is too old
  REJECT_VERSION_TOO_NEW,  // joiner's version is too new
  REJECT_BY_OWNER,         // game owner clicked "reject"
  REJECT_DISBANDED,        // game was disbanded
  REJECT_MISMATCH,         // "rules.ini" file mismatch.
};
using enum RejectType;

// Official multiplayer mission names. The English table lists the names the
// list boxes accept; the German and French tables pair each English name
// with its translation.
static const char* const kEnglishMissionNames[] = {
    "Coastal Influence (Med)",
    "Middle Mayhem (Sm)",
    "Equal Opportunity (Sm)",
    "Marooned II (Med)",
    "Keep off the Grass (Sm)",
    "Isle of Fury (Lg)",
    "Ivory Wastelands (Sm)",
    "Shallow Grave (Med)",
    "North By Northwest (Lg)",
    "First Come, First Serve (Sm)",
    "Island Hoppers (Sm)",
    "Raraku (Lg)",
    "Central Conflict (Lg)",
    "Combat Alley (Med)",
    "Island Wars (Lg)",
    "Desolation (Lg)",
    "No Escape (Med)",
    "No Man's Land (Med)",
    "Normandy (Med)",
    "Pond Skirmish (Med)",
    "Ridge War (Med)",
    "A Path Beyond (Lg)",
    "Dugout Isle (Med)",
    "Treasure Isle (Med)",

    "Africa (Lg)",
    "Alaska Anarchy (Lg)",
    "All that Glitters... (Lg)",
    "Apre's Peace (Lg)",
    "Antartica (Lg)",
    "Armourgarden (Lg)",
    "Austraila (Med)",
    "Barrier to Entry (Lg)",
    "Bavarian Blast (Med)",
    "Be Shore (Med)",
    "Bearing Straits (Med)",
    "Blow Holes (Lg)",
    "Bonsai (Sm)",
    "Brother Stalin (Lg)",
    "Bullseye (Lg)",
    "C&C (Med)",
    "Camos Canyon (Med)",
    "Camos Coves (Lg)",
    "Camos Cross (Lg)",
    "Camos Crossing (Sm)",
    "Central Arena (Lg)",
    "Canyon River (Med)",
    "Crossroads (Sm)",
    "Czech Mate (Lg)",
    "Dday (Med)",
    "Disaster Central (Lg)",
    "Docklands (Med)",
    "East Coast (Med)",
    "Eastern Seaboard (Lg)",
    "Finger Lake (Lg)",
    "Fjords (Med)",
    "Floodlands (Lg)",
    "Forest under fire (Lg)",
    "Four Corners (Lg)",
    "Frostbit Fjords (Lg)",
    "Glenboig (Sm)",
    "Hell Frozen Over (Lg)",
    "India (Lg)",
    "Indirect Fire (Lg)",
    "Island Wars II (Lg)",
    "Italy (Lg)",
    "Kabalo (Lg)",
    "King of the Hills (Lg)",
    "Lake Divide (Med)",
    "Lakelands (Lg)",
    "Land Ladder (Lg)",
    "Lotsa Lakes (Lg)",
    "Lunar Battlefield (Lg Special)",
    "Malibu Fields (Med)",
    "Marshland (Med)",
    "MyLai Delta (Med)",
    "Natural Harbor (Med)",
    "No Way Out (Lg)",
    "Normandy Landing (Lg)",
    "Ore Wars (Med)",
    "Oz (Lg)",
    "Pilgrim Fathers II (Lg)",
    "Pip's Ice Tea (Med)",
    "Polar Panic (Lg)",
    "Ponds (Med)",
    "Putney (Lg)",
    "Return to Zion (Lg)",
    "Ring of Land (Lg)",
    "River Basin (Lg)",
    "River Delta (Med)",
    "River Islands (Med)",
    "River Maze (Sm)",
    "Rivers (Sm)",
    "Run the Gauntlet (Med)",
    "Scappa Flow (Lg)",
    "Siberian Slaughter (Lg)",
    "Sleepy Valley (Sm)",
    "Snake River (Lg)",
    "Snow Wars (Lg)",
    "Snowball fight (Lg)",
    "Snowy Island (Lg)",
    "So Near So Far (Sm)",
    "South America (Lg)",
    "Spring Line (Lg)",
    "Star (Lg)",
    "Straighter & Narrower (Sm)",
    "TerrainSpotting (Sm)",
    "The Bay (Lg)",
    "The Garden (Lg)",
    "The Great Lakes (Med)",
    "The Ice Arena (Lg)",
    "The Lake District (Lg)",
    "The Linked lands (Lg)",
    "The Mississippi (Med)",
    "The Sticky Bit (Lg)",
    "The Valley (Med)",
    "The Woods Today (Lg)",
    "Things to Come (Lg)",
    "Tiger Core (Sm)",
    "To the Core (Sm)",
    "Tournament Hills (Lg)",
    "Tropical Storm (Med)",
    "Tundra Trouble (Lg)",
    "Uk (Med)",
    "Undiscovered Country (Sm)",
    "United States (Med)",
    "Volcano (Sm)",
    "Wastelands (Lg)",
    "Water Works (Sm)",
    "World Map (Med)",
    "Zambezi (Lg)",

    "A Pattern of Islands (Lg 8 players)",
    "Arena Valley Extreme (Mega 8 players)",
    "Around the Rim (Sm 4 players)",
    "Ashes to Ashes (Lg 6 players)",
    "Artic Wasteland (Mega 8 players)",
    "Badajoz (Med 4 players)",
    "Baptism of Fire (Lg 6 players)",
    "Big Fish, Small Pond (Lg 6 players)",
    "Blue Lakes (Lg 8 players)",
    "Booby Traps (Mega 8 players)",
    "Bridgehead (Lg 6 players)",
    "Butterfly Bay (Lg 6 players)",
    "Central Conflict Extreme (Mega 8 players)",
    "Circles of Death (Mega 8 players)",
    "Cold Front (Med 6 players)",
    "Cold Pass (Med 4 players)",
    "Combat Zones (Mega 8 players)",
    "Conflict Cove (Sm 4 players)",
    "Culloden Moor (Med 8 players)",
    "Damnation Alley (Mega 8 players)",
    "Death Valley (Mega 8 players)",
    "Deep Six (Mega 8 players)",
    "Destruction Derby (Mega 8 players)",
    "Diamonds Aren't Forever (Mega 8 players)",
    "Elysium (Sm 4 players)",
    "Equal Shares (Lg 4 players)",
    "Frost Bitten (Mega 8 players)",
    "Frozen Valley (Med 6 players)",
    "Gettysburg (Sm 4 players)",
    "Glacial Valley (Sm 4 players)",
    "Gold Coast (Med 6 players)",
    "Gold Rush (Lg 4 players)",
    "Habitat (Lg 4 players)",
    "Hades Frozen Over (Sm 4 players)",
    "Hamburger Hill (Mega 8 players)",
    "Hastings (Sm 4 players)",
    "Hell's Pass (Med 6 players)",
    "Holy Grounds (Mega 8 players)",
    "Ice Bergs (Med 6 players)",
    "Ice Station (Lg 6 players)",
    "Ice Queen (Lg 4 players)",
    "In the Sun (Med 6 players)",
    "Innocents? (Mega 8 players)",
    "Islands (Med 8 players)",
    "Island Plateau (Lg 4 players)",
    "Island Wars Extreme (Mega 8 players)",
    "Kananga (Med 6 players)",
    "King of the Hills Extreme (Mega 8 players)",
    "Lake Land (Lg 8 players)",
    "Land Locked (Lg 8 players)",
    "Lanes (Med 8 players)",
    "Leipzip (Sm 4 players)",
    "Meander (Lg 8 players)",
    "Mekong (Med 8 players)",
    "Middle Ground (Med 8 players)",
    "Naval Conquests (Mega 8 players)",
    "On your Marks (Med 4 players)",
    "Open Warfare (Mega 8 players)",
    "Ore Gardens (Lg 8 players)",
    "Potholes (Mega 8 players)",
    "Puddles (Med 4 players)",
    "Random Violence (Mega 8 players)",
    "Revenge (Med 8 players)",
    "Rias (Med 8 players)",
    "River Crossing (Sm 4 players)",
    "River Rampage (Mega 8 players)",
    "River Rapids (Lg 6 players)",
    "Rivers Wild (Mega 8 players)",
    "Rorkes Drift (Lg 4 players)",
    "Seaside (Med 4 players)",
    "Shades (Med 8 players)",
    "Smuggler's Cove (Lg 6 players)",
    "Snow Garden (Sm 2 players)",
    "Stalingrad (Sm 4 players)",
    "Sticks & Stones (Med 4 players)",
    "Strathearn Valley (Lg 6 players)",
    "Super Bridgehead (Mega 8 players)",
    "Super Mekong (Mega 8 players)",
    "Super Ore Gardens (Mega 8 players)",
    "Switch (Med 4 players)",
    "The Berg (Mega 8 players)",
    "The Boyne (Med 4 players)",
    "The Bulge (Sm 4 players)",
    "The Cauldron (Lg 6 players)",
    "The Finger (Lg 6 players)",
    "The Hills Have Eyes (Mega 8 players)",
    "The Keyes (Med 6 players)",
    "The Lakes (Med 8 players)",
    "The Neck (Med 6 players)",
    "The Web (Lg 6 players)",
    "To the Core (Lg 4 players)",
    "Trafalgar (Lg 4 players)",
    "Twin Rivers (Sm 4 players)",
    "Umtumbo Gorge (Lg 4 players)",
    "Watch Your Step Extreme (Mega 8 players)",
    "Waterfalls (Lg 8 players)",
    "Waterloo Revisited (Lg 6 players)",
    "Water Werks (Mega 8 players)",
    "Warlord's Lake (Sm 4 players)",
    "Zama (Sm 4 players)",

    nullptr};

static const char* const kGermanMissionNames[] = {

    "A Path Beyond (Lg)", "Weg ins Jenseits (Gr)", "Central Conflict (Lg)",
    "Der zentrale Konflikt (Gr)", "Coastal Influence (Med)",
    "Sturm an der Küste (Mit)", "Combat Alley (Med)",
    "Boulevard der Schlachten (Mit)", "Desolation (Lg)", "Verwüstung (Gr)",
    "Dugout Isle (Med)", "Buddelschiff (Mit)", "Equal Opportunity (Sm)",
    "Gleiche Chancen (Kl)", "First Come, First Serve (Sm)",
    "Wer zuerst kommt... (Kl)", "Island Hoppers (Sm)", "Inselspringen (Kl)",
    "Island Wars (Lg)", "Der Krieg der Eilande (Gr)", "Isle of Fury (Lg)",
    "Insel des Zorns (Gr)", "Ivory Wastelands (Sm)", "Elfenbeinwüste (Kl)",
    "Keep off the Grass (Sm)", "Rasen betreten verboten (Kl)",
    "Marooned II (Med)", "Gestrandet (Mit)", "Middle Mayhem (Sm)",
    "Mittelsmann (Kl)", "No Escape (Med)", "Kein Entrinnen (Mit)",
    "No Man's Land (Med)", "Niemandsland (Mit)", "Normandy (Med)",
    "Normandie (Mit)", "North By Northwest (Lg)", "Nord auf Nordwest (Gr)",
    "Pond Skirmish (Med)", "Teichgeplänkel (Mit)", "Raraku (Lg)", "Raraku (Gr)",
    "Ridge War (Med)", "Das Tal der Cyborgs (Mit)", "Shallow Grave (Med)",
    "Ein enges Grab (Mit)", "Treasure Isle (Med)", "Die Schatzinsel (Mit)",

    "Africa (Lg)", "Afrika (Gr)", "Alaska Anarchy (Lg)",
    "Anarchie in Alaska (Gr)", "All that Glitters... (Lg)",
    "Alles was glänzt... (Gr)", "Apre's Peace (Lg)", "Apres Frieden (Gr)",
    "Antartica (Lg)", "Antarktica (Gr)", "Armourgarden (Lg)",
    "Garten der Panzer (Gr)", "Austraila (Med)", "Koalaland (Mit)",
    "Barrier to Entry (Lg)", "Zutritt verboten (Gr)", "Bavarian Blast (Med)",
    "Bayrische Blasmusik (Mit)", "Be Shore (Med)", "Strandläufer (Mit)",
    "Bearing Straits (Med)", "Die Heringstrasse (Mit)", "Blow Holes (Lg)",
    "Löcheriger Käse (Gr)", "Bonsai (Sm)", "Bonsai (Kl)", "Brother Stalin (Lg)",
    "Brüderchen Stalin (Gr)", "Bullseye (Lg)", "Bullseye (Gr)", "C&C (Med)",
    "C&C (Mit)", "Camos Canyon (Med)", "Camos-Canyon (Mit)", "Camos Coves (Lg)",
    "Camos-Grotte (Gr)", "Camos Cross (Lg)", "Camos-Kreuz (Gr)",
    "Camos Crossing (Sm)", "Camos-Kreuzweg (Kl)", "Central Arena (Lg)",
    "Spielplatz des Teufels (Gr)", "Canyon River (Med)", "Canyonfluss (Mit)",
    "Crossroads (Sm)", "Kreuzung (Kl)", "Czech Mate (Lg)",
    "Tschechische Eröffnung (Gr)", "Dday (Med)", "D-Day (Mit)",
    "Disaster Central (Lg)", "Endstation Schweinebucht (Gr)", "Docklands (Med)",
    "Docklands (Mit)", "East Coast (Med)", "Ostküste (Mit)",
    "Eastern Seaboard (Lg)", "Die Passage nach Osten (Gr)", "Finger Lake (Lg)",
    "Fingersee (Gr)", "Fjords (Med)", "Fjorde (Mit)", "Floodlands (Lg)",
    "Land unter! (Gr)", "Forest under fire (Lg)", "Waldsterben im Feuer (Gr)",
    "Four Corners (Lg)", "Viereck (Gr)", "Frostbit Fjords (Lg)",
    "Frostbeulenfjord (Gr)", "Glenboig (Sm)", "Glenboig (Kl)",
    "Hell Frozen Over (Lg)", "Winter in der Hölle (Gr)", "India (Lg)",
    "Indien (Gr)", "Indirect Fire (Lg)", "Indirekter Beschuss (Gr)",
    "Island Wars II (Lg)", "Krieg der Inseln (Gr)", "Italy (Lg)",
    "Italien (Gr)", "Kabalo (Lg)", "Kabalo (Gr)", "King of the Hills (Lg)",
    "König des Maulwurfshügels (Gr)", "Lake Divide (Med)",
    "Wasserscheide (Mit)", "Lakelands (Lg)", "Seenplatte (Gr)",
    "Land Ladder (Lg)", "Das Leiterspiel (Gr)", "Lotsa Lakes (Lg)",
    "Mehr Seen (Gr)", "Lunar Battlefield (Lg Special)",
    "Schlachtfeld Mond (Gr Spezial)", "Malibu Fields (Med)", "Malibu (Mit)",
    "Marshland (Med)", "Schlammschlacht (Mit)", "MyLai Delta (Med)",
    "Das Delta von My Lai (Mit)", "Natural Harbor (Med)",
    "Natürlicher Hafen (Mit)", "No Way Out (Lg)", "Kein Entkommen (Gr)",
    "Normandy Landing (Lg)", "Landung in der Normandie (Gr)", "Ore Wars (Med)",
    "Die Erz-Kriege (Mit)", "Oz (Lg)", "Das Land Oz (Gr)",
    "Pilgrim Fathers II (Lg)", "Die Gründerväter (Gr)", "Pip's Ice Tea (Med)",
    "Pips Eistee (Mit)", "Polar Panic (Lg)", "Panik am Pol (Gr)", "Ponds (Med)",
    "Tümpelspringer (Mit)", "Putney (Lg)", "Putney (Gr)", "Return to Zion (Lg)",
    "Rückkehr nach Zion (Gr)", "Ring of Land (Lg)", "Der Landring (Gr)",
    "River Basin (Lg)", "Flusslauf (Gr)", "River Delta (Med)",
    "Flussdelta (Mit)", "River Islands (Med)", "Flussinsel (Mit)",
    "River Maze (Sm)", "Flussgewirr (Kl)", "Rivers (Sm)", "Flüsse (Kl)",
    "Run the Gauntlet (Med)", "Spiessrutenlauf (Mit)", "Scappa Flow (Lg)",
    "Scapa Flow (Gr)", "Siberian Slaughter (Lg)", "Sibirisches Gemetzel (Gr)",
    "Sleepy Valley (Sm)", "Tal der Ahnungslosen (Kl)", "Snake River (Lg)",
    "Am Schlangenfluss (Gr)", "Snow Wars (Lg)", "Krieg der Flocken (Gr)",
    "Snowball fight (Lg)", "Schneeballschlacht (Gr)", "Snowy Island (Lg)",
    "Schneeinsel (Gr)", "So Near So Far (Sm)", "So nah und doch so fern (Kl)",
    "South America (Lg)", "Südamerika (Gr)", "Spring Line (Lg)",
    "Frühlingsgefühle (Gr)", "Star (Lg)", "Stern (Gr)",
    "Straighter & Narrower (Sm)", "Enger & schmaler (Kl)",
    "TerrainSpotting (Sm)", "TerrainSpotting (Kl)", "The Bay (Lg)",
    "Die Bucht (Gr)", "The Garden (Lg)", "Der Garten (Gr)",
    "The Great Lakes (Med)", "Die Grossen Seen (Mit)", "The Ice Arena (Lg)",
    "Eisarena (Gr)", "The Lake District (Lg)", "Kalte Seenplatte (Gr)",
    "The Linked lands (Lg)", "Die verbundenen Länder (Gr)",
    "The Mississippi (Med)", "Grüsse von Tom Sawyer (Mit)",
    "The Sticky Bit (Lg)", "Der klebrige Teil (Gr)", "The Valley (Med)",
    "Das Tal (Mit)", "The Woods Today (Lg)", "Waldläufer (Gr)",
    "Things to Come (Lg)", "Was die Zukunft bringt (Gr)", "Tiger Core (Sm)",
    "Das Herz des Tigers (Kl)", "To the Core (Sm)", "Mitten ins Herz (Kl)",
    "Tournament Hills (Lg)", "Hügel der Entscheidung (Gr)",
    "Tropical Storm (Med)", "Tropenstürme (Mit)", "Tundra Trouble (Lg)",
    "Tauziehen in der Tundra (Gr)", "Uk (Med)", "GB (Mit)",
    "Undiscovered Country (Sm)", "Unentdecktes Land (Kl)",
    "United States (Med)", "US (Mit)", "Volcano (Sm)", "Vulkan (Kl)",
    "Wastelands (Lg)", "Wüstenei (Gr)", "Water Works (Sm)", "Wasserwerke (Kl)",
    "World Map (Med)", "Weltkarte (Kl)", "Zambezi (Lg)", "Sambesi (Gr)",

    // #if 0
    "A Pattern of Islands (Lg 8 players)", "Inselmuster (gross, 8 Spieler)",
    "Arena Valley Extreme (Mega 8 players)", "Arenatal (sehr gross, 8 Spieler)",
    "Around the Rim (Sm 4 players)", "Um die Kante (klein, 4 Spieler)",
    "Ashes to Ashes (Lg 6 players)", "Asche zu Asche (gross, 6 Spieler)",
    "Artic Wasteland (Mega 8 players)",
    "Arktische Wüste (sehr gross, 8 Spieler)", "Badajoz (Med 4 players)",
    "Badjoz (mittelgross, 4 Spieler)", "Baptism of Fire (Lg 6 players)",
    "Feuertaufe (gross, 6 Spieler)", "Big Fish, Small Pond (Lg 6 players)",
    "Grosser Fisch im kleinen Teich (gross, 6 Spieler)",
    "Blue Lakes (Lg 8 players)", "Die blauen Seen (gross, 8 Spieler)",
    "Booby Traps (Mega 8 players)", "Vorsicht, Falle! (sehr gross, 8 Spieler)",
    "Bridgehead (Lg 6 players)",
    "Brückenkopf im Niemandsland (gross, 6 Spieler)",
    "Butterfly Bay (Lg 6 players)", "Schmetterlingsbucht (gross, 6 Spieler)",
    "Central Conflict Extreme (Mega 8 players)",
    "Zentraler Konflikt für Könner (sehr gross, 8 Spieler)",
    "Circles of Death (Mega 8 players)", "Todeskreise (sehr gross, 8 Spieler)",
    "Cold Front (Med 6 players)", "Kaltfront ( mittelgross, 6 Spieler)",
    "Cold Pass (Med 4 players)", "Cooler Pass (mittelgross, 4 Spieler)",
    "Combat Zones (Mega 8 players)", "Kampfgebiete (sehr gross, 8 Spieler)",
    "Conflict Cove (Sm 4 players)", "Höhlenkonflikt (klein, 4 Spieler)",
    "Culloden Moor (Med 8 players)", "Culloden-Moor (mittelgross, 8 Spieler)",
    "Damnation Alley (Mega 8 players)",
    "Strasse der Verdammten (sehr gross, 8 Spieler)",
    "Death Valley (Mega 8 players)", "Tal des Todes (sehr gross, 8 Spieler)",
    "Deep Six (Mega 8 players)", "Tiefe Sechs (sehr gross, 8 Spieler)",
    "Destruction Derby (Mega 8 players)",
    "Destruction Derby (sehr gross, 8 Spieler)",
    "Diamonds Aren't Forever (Mega 8 players)",
    "Vergängliche Diamanten (sehr gross, 8 Spieler)", "Elysium (Sm 4 players)",
    "Elysium (klein, 4 Spieler)", "Equal Shares (Lg 4 players)",
    "Gleiche Anteile (gross, 4 Spieler)", "Frost Bitten (Mega 8 players)",
    "Frostbrand (sehr gross, 8 Spieler)", "Frozen Valley (Med 6 players)",
    "Eisiges Tal (mittelgross, 6 Spieler)", "Gettysburg (Sm 4 players)",
    "Gettysburg (klein, 4 Spieler)", "Glacial Valley (Sm 4 players)",
    "Gletschertal (klein, 4 Spieler)", "Gold Coast (Med 6 players)",
    "Goldküste (mittelgross, 6 Spieler)", "Gold Rush (Lg 4 players)",
    "Goldrausch (gross, 4 Spieler)", "Habitat (Lg 4 players)",
    "Habitat (gross, 4 Spieler)", "Hades Frozen Over (Sm 4 players)",
    "Frostschutz für die Hölle (klein, 4 Spieler)",
    "Hamburger Hill (Mega 8 players)", "Hamburger Hill (sehr gross, 8 Spieler)",
    "Hastings (Sm 4 players)", "Hastings (klein, 4 Spieler)",
    "Hell's Pass (Med 6 players)", "Höllenpass (mittelgross, 6 Spieler)",
    "Holy Grounds (Mega 8 players)", "Heiliger Boden (sehr gross, 8 Spieler)",
    "Ice Bergs (Med 6 players)", "Eisberge (mittelgross, 6 Spieler)",
    "Ice Station (Lg 6 players)", "Eisstation  (gross, 6 Spieler)",
    "Ice Queen (Lg 4 players)", "Eiskönigin (gross, 4 Spieler)",
    "In the Sun (Med 6 players)", "Unter der Sonne (mittelgross, 6 Spieler)",
    "Innocents? (Mega 8 players)", "Unschuldig? Wer? (sehr gross, 8 Spieler)",
    "Islands (Med 8 players)", "Inseln im Nebel (mittelgross, 8 Spieler)",
    "Island Plateau (Lg 4 players)", "Inselplateau (gross, 4 Spieler)",
    "Island Wars Extreme (Mega 8 players)",
    "Extremes Inselspringen (sehr gross, 8 Spieler)", "Kananga (Med 6 players)",
    "Kananga (mittelgross, 6 Spieler)",
    "King of the Hills Extreme (Mega 8 players)",
    "König des Maulwurfshügels (sehr gross, 8 Spieler)",
    "Lake Land (Lg 8 players)", "Seenland (gross, 8 Spieler)",
    "Land Locked (Lg 8 players)", "Das Verschlossene Land (gross, 8 Spieler)",
    "Lanes (Med 8 players)", "Gassenjungen (mittelgross, 8 Spieler)",
    "Leipzip (Sm 4 players)", "Leipzig (klein, 4 Spieler)",
    "Meander (Lg 8 players)", "Mäander (gross, 8 Spieler)",
    "Mekong (Med 8 players)", "Mekong (mittelgross, 8 Spieler)",
    "Middle Ground (Med 8 players)", "Mittelsmann (mittelgross, 8 Spieler)",
    "Naval Conquests (Mega 8 players)",
    "Kommt zur Marine, haben sie gesagt (sehr gross, 8 Spieler)",
    "On your Marks (Med 4 players)", "Auf die Plätze (mittelgross, 4 Spieler)",
    "Open Warfare (Mega 8 players)",
    "Offener Schlagabtausch (sehr gross, 8 Spieler)",
    "Ore Gardens (Lg 8 players)", "Erzparadies (gross, 8 Spieler)",
    "Potholes (Mega 8 players)", "Schlaglöcher (sehr gross, 8 Spieler)",
    "Puddles (Med 4 players)", "Pfützen (mittelgross, 4 Spieler)",
    "Random Violence (Mega 8 players)",
    "Unberechenbare Gewalt (sehr gross, 8 Spieler)", "Revenge (Med 8 players)",
    "Rache (mittelgross, 8 Spieler)", "Rias (Med 8 players)",
    "Kabul (mittelgross, 8 Spieler)", "River Crossing (Sm 4 players)",
    "Die Furt (klein, 4 Spieler)", "River Rampage (Mega 8 players)",
    "Flussfahrt (sehr gross, 8 Spieler)", "River Rapids (Lg 6 players)",
    "Stromschnellen (gross, 6 Spieler)", "Rivers Wild (Mega 8 players)",
    "Wildwasser (sehr gross, 8 Spieler)", "Rorkes Drift (Lg 4 players)",
    "Rorkes Drift (gross, 4 Spieler)", "Seaside (Med 4 players)",
    "Strandleben (mittelgross, 4 Spieler)", "Shades (Med 8 players)",
    "Schattenreich (mittelgross, 8 Spieler)", "Smuggler's Cove (Lg 6 players)",
    "Schmugglerhöhle (gross, 6 Spieler)", "Snow Garden (Sm 2 players)",
    "Schneegestöber (klein, 2 Spieler)", "Stalingrad (Sm 4 players)",
    "Stalingrad (klein, 4 Spieler)", "Sticks & Stones (Med 4 players)",
    "Holz und Steine (mittelgross, 4 Spieler)",
    "Strathearn Valley (Lg 6 players)",
    "Das Tal von Strathearn (gross, 6 Spieler)",
    "Super Bridgehead (Mega 8 players)",
    "Super-Brückenkopf (sehr gross, 8 Spieler)",
    "Super Mekong (Mega 8 players)", "Super-Mekong (sehr gross, 8 Spieler)",
    "Super Ore Gardens (Mega 8 players)",
    "Super-Erzparadies (sehr gross, 8 Spieler)", "Switch (Med 4 players)",
    "Schalter (mittelgross, 4 Spieler)", "The Berg (Mega 8 players)",
    "Der Berg (sehr gross, 8 Spieler)", "The Boyne (Med 4 players)",
    "Boyne (mittelgross, 4 Spieler)", "The Bulge (Sm 4 players)",
    "Die Wölbung (klein, 4 Spieler)", "The Cauldron (Lg 6 players)",
    "Der Kessel (gross, 6 Spieler)", "The Finger (Lg 6 players)",
    "Der Finger (gross, 6 Spieler)", "The Hills Have Eyes (Mega 8 players)",
    "Die Hügel haben Augen (sehr gross, 8 Spieler)",
    "The Keyes (Med 6 players)", "Ein Sumpf (mittelgross, 6 Spieler)",
    "The Lakes (Med 8 players)", "Die Seen (mittelgross, 8 Spieler)",
    "The Neck (Med 6 players)", "Der Hals (mittelgross, 6 Spieler)",
    "The Web (Lg 6 players)", "Das Netz (gross, 6 Spieler)",
    "To the Core (Lg 4 players)", "Mitten ins Herz (gross, 4 Spieler)",
    "Trafalgar (Lg 4 players)", "Trafalgar (gross, 4 Spieler)",
    "Twin Rivers (Sm 4 players)", "Zwillingsströme (klein, 4 Spieler)",
    "Umtumbo Gorge (Lg 4 players)", "Die Umtumbo-Schlucht (gross, 4 Spieler)",
    "Watch Your Step Extreme (Mega 8 players)",
    "Vorsicht, Lebensgefahr (sehr gross, 8 Spieler)",
    "Waterfalls (Lg 8 players)", "Wasserfall (gross, 8 Spieler)",
    "Waterloo Revisited (Lg 6 players)",
    "Zu Besuch in Waterloo (gross, 6 Spieler)", "Water Werks (Mega 8 players)",
    "Wasserwerk (sehr gross, 8 Spieler)", "Warlord's Lake (Sm 4 players)",
    "Der See des Kriegsgottes (klein, 4 Spieler)", "Zama (Sm 4 players)",
    "Zama (klein, 4 Spieler)",
    // #endif
    nullptr};

static const char* const kFrenchMissionNames[] = {

    "A Path Beyond (Lg)", "Le Passage (Max)", "Central Conflict (Lg)",
    "Conflit Central (Max)", "Coastal Influence (Med)",
    "Le Chant des Canons (Moy)", "Combat Alley (Med)", "Aux Armes! (Moy)",
    "Desolation (Lg)", "Désolation (Max)", "Dugout Isle (Med)",
    "L'Ile Maudite (Moy)", "Equal Opportunity (Sm)", "A Chances Egales (Min)",
    "First Come, First Serve (Sm)", "La Loi du Plus Fort (Min)",
    "Island Hoppers (Sm)", "D'une Ile à l'autre (Min)", "Island Wars (Lg)",
    "Guerres Insulaires (Max)", "Isle of Fury (Lg)", "L'Ile de la Furie(Max)",
    "Ivory Wastelands (Sm)", "Terres d'Ivoire (Min)", "Keep off the Grass (Sm)",
    "Hors de mon Chemin (Min)", "Marooned II (Med)", "Isolement II (Moy)",
    "Middle Mayhem (Sm)", "Chaos Interne (Min)", "No Escape (Med)",
    "Le Piège (Moy)", "No Man's Land (Med)", "No Man's Land (Moy)",
    "Normandy (Med)", "Normandie (Moy)", "North By Northwest (Lg)",
    "Nord, Nord-Ouest (Max)", "Pond Skirmish (Med)", "Bain de Sang (Moy)",
    "Raraku (Lg)", "Raraku (Max)", "Ridge War (Med)", "Guerre au Sommet (Moy)",
    "Shallow Grave (Med)", "La Saveur de la Mort (Moy)", "Treasure Isle (Med)",
    "L'Ile au Trésor (Moy)",

    "Africa (Lg)", "Afrique (Max)", "Alaska Anarchy (Lg)",
    "Anarchie en Alaska (Max)", "All that Glitters... (Lg)",
    "Tout ce qui brille... (Max)", "Apre's Peace (Lg)",
    "Une Paix Durement Négociée... (Max)", "Antartica (Lg)",
    "Antarctique (Max)", "Armourgarden (Lg)", "La Guerre des Blindés (Max)",
    "Austraila (Med)", "Australie (Moy)", "Barrier to Entry (Lg)",
    "Barrière à l'Entrée (Max)", "Bavarian Blast (Med)",
    "Tonnerre Bavarois (Moy)", "Be Shore (Med)", "Plages Menacées (Moy)",
    "Bearing Straits (Med)", "Droit Devant ! (Moy)", "Blow Holes (Lg)",
    "Cratères (Max)", "Bonsai (Sm)", "Bonsaï (Min)", "Brother Stalin (Lg)",
    "Frère Staline (Max)", "Bullseye (Lg)", "L'oeil du Taureau (Max)",
    "C&C (Med)", "C&C (Moy)", "Camos Canyon (Med)", "Le Canyon (Moy)",
    "Camos Coves (Lg)", "Criques (Max)", "Camos Cross (Lg)",
    "La Croix de Guerre (Max)", "Camos Crossing (Sm)",
    "La Croisée des Chemins (Min)", "Central Arena (Lg)",
    "L'Arène Diabolique (Max)", "Canyon River (Med)",
    "Au Milieu Coule Une Rivière (Moy)", "Crossroads (Sm)", "Carrefours (Min)",
    "Czech Mate (Lg)", "Tchèque et Mat (Max)", "Dday (Med)", "Le Jour J (Moy)",
    "Disaster Central (Lg)", "Désastre Central (Max)", "Docklands (Med)",
    "L'Enfer des Docks (Moy)", "East Coast (Med)", "Côte Est (Moy)",
    "Eastern Seaboard (Lg)", "Rivages de l'Est (Max)", "Finger Lake (Lg)",
    "Le Lac de tous les Dangers (Max)", "Fjords (Med)", "Fjords (Moy)",
    "Floodlands (Lg)", "Campagne Lacustre (Max)", "Forest under fire (Lg)",
    "Forêt en flammes (Max)", "Four Corners (Lg)", "4 Coins (Max)",
    "Frostbit Fjords (Lg)", "Fjords Gelés (Max)", "Glenboig (Sm)",
    "Glenboig (Min)", "Hell Frozen Over (Lg)", "Enfer de Glace Max)",
    "India (Lg)", "Inde (Max)", "Indirect Fire (Lg)", "Attaque Indirecte (Max)",
    "Island Wars II (Lg)", "Guerres Insulaires II (Max)", "Italy (Lg)",
    "Italie (Max)", "Kabalo (Lg)", "Kabalo (Max)", "King of the Hills (Lg)",
    "Le Roi des Montagnes (Max)", "Lake Divide (Med)", "La Guerre du Lac (Moy)",
    "Lakelands (Lg)", "Terres Submergées (Max)", "Land Ladder (Lg)",
    "Jusqu'au Sommet (Max)", "Lotsa Lakes (Lg)", "Terres de Lacs (Max)",
    "Lunar Battlefield (Lg Special)", "Combat Lunaire (Max Spécial)",
    "Malibu Fields (Med)", "Les Champs de Malibu (Moy)", "Marshland (Med)",
    "Marécages (Moy)", "MyLai Delta (Med)", "Le Delta Mylai (Moy)",
    "Natural Harbor (Med)", "Port Naturel (Moy)", "No Way Out (Lg)",
    "Sans Issue (Max)", "Normandy Landing (Lg)", "Le Débarquement (Max)",
    "Ore Wars (Med)", "La Guerre du Minerai (Moy)", "Oz (Lg)", "Oz (Max)",
    "Pilgrim Fathers II (Lg)", "Les Pèlerins 2 (Max)", "Pip's Ice Tea (Med)",
    "Les Tranchées de Glace (Moy)", "Polar Panic (Lg)", "Panique Polaire (Max)",
    "Ponds (Med)", "Les Etangs (Moy)", "Putney (Lg)",
    "La Meilleure Défense... (Max)", "Return to Zion (Lg)",
    "Retour à Sion (Max)", "Ring of Land (Lg)", "Le Cycle Infernal (Max)",
    "River Basin (Lg)", "Confrontation Navale (Max)", "River Delta (Med)",
    "Le Delta (Moy)", "River Islands (Med)", "Côtes à Surveiller de Près (Moy)",
    "River Maze (Sm)", "Labyrinthe Fluvial (Min)", "Rivers (Sm)",
    "Rivières (Min)", "Run the Gauntlet (Med)", "Relevons le Défi ! (Moy)",
    "Scappa Flow (Lg)", "Combats Sanglants (Max)", "Siberian Slaughter (Lg)",
    "Carnage Sibérien (Max)", "Sleepy Valley (Sm)", "La Vallée Endormie (Min)",
    "Snake River (Lg)", "La Rivière aux Serpents (Max)", "Snow Wars (Lg)",
    "Guerres de Neige (Max)", "Snowball fight (Lg)",
    "Bataille de Boules de Neige (Max)", "Snowy Island (Lg)",
    "L'Ile sous la Neige (Max)", "So Near So Far (Sm)",
    "Si Loin, Si Proche (Min)", "South America (Lg)", "Amérique du Sud (Max)",
    "Spring Line (Lg)", "Ligne de Front (Max)", "Star (Lg)", "Etoile (Max)",
    "Straighter & Narrower (Sm)", "L'Entonnoir (Min)", "TerrainSpotting (Sm)",
    "TerrainSpotting (Min)", "The Bay (Lg)", "La Baie (Max)", "The Garden (Lg)",
    "Le Jardin (Max)", "The Great Lakes (Med)", "Les Grands Lacs (Moy)",
    "The Ice Arena (Lg)", "L'Arène de Glace (Max)", "The Lake District (Lg)",
    "Un Lac Imprenable (Max)", "The Linked lands (Lg)", "Passages à Gué (Max)",
    "The Mississippi (Med)", "Mississippi (Moy)", "The Sticky Bit (Lg)",
    "Marasme (Max)", "The Valley (Med)", "La Vallée (Moy)",
    "The Woods Today (Lg)", "Aujoud'hui: la Mort ! (Max)",
    "Things to Come (Lg)", "Dénouement Incertain (Max)", "Tiger Core (Sm)",
    "Le Coeur du Tigre (Min)", "To the Core (Sm)", "Le Coeur du Conflit (Min)",
    "Tournament Hills (Lg)", "Combat en Altitude (Max)", "Tropical Storm (Med)",
    "Ouragan Tropical (Moy)", "Tundra Trouble (Lg)", "La Toundra (Max)",
    "Uk (Med)", "Royaume Uni (Moy)", "Undiscovered Country (Sm)",
    "Terre Inconnue (Min)", "United States (Med)", "Etats Unis (Moy)",
    "Volcano (Sm)", "Le Volcan (Min)", "Wastelands (Lg)",
    "Terres Désolées (Max)", "Water Works (Sm)", "Jeux d'Eau (Min)",
    "World Map (Med)", "Carte du Monde (Moy)", "Zambezi (Lg)", "Zambèze (Max)",
    // #if 0
    "A Pattern of Islands (Lg 8 players)", "Archipel (Max. 8 joueurs)",
    "Arena Valley Extreme (Mega 8 players)",
    "La Vallée de l'arène (XL 8 joueurs)", "Around the Rim (Sm 4 players)",
    "Autour de la crête (Min. 4 joueurs)", "Ashes to Ashes (Lg 6 players)",
    "Réduit en cendres (Max. 6 joueurs)", "Artic Wasteland (Mega 8 players)",
    "Désolation arctique (XL 8 joueurs)", "Badajoz (Med 4 players)",
    "Badjoz (Moy. 4 joueurs)", "Baptism of Fire (Lg 6 players)",
    "Baptême du feu (Max. 6 joueurs)", "Big Fish, Small Pond (Lg 6 players)",
    "Gros poisson, Min. Mare (Max. 6 joueurs)", "Blue Lakes (Lg 8 players)",
    "Lacs bleus (Max. 8 joueurs)", "Booby Traps (Mega 8 players)",
    "Pièges (XL 8 joueurs)", "Bridgehead (Lg 6 players)",
    "Tête de pont (Max. 6 joueurs)", "Butterfly Bay (Lg 6 players)",
    "La baie du papillon (Max. 6 joueurs)",
    "Central Conflict Extreme (Mega 8 players)",
    "Conflit central extrême (XL 8 joueurs)",
    "Circles of Death (Mega 8 players)",
    "Les cercles de la mort (XL 8 joueurs)", "Cold Front (Med 6 players)",
    "Front froid ( Moy. 6 joueurs)", "Cold Pass (Med 4 players)",
    "La Passe Glacée (Moy. 4 joueurs)", "Combat Zones (Mega 8 players)",
    "Zones de combat (XL 8 joueurs)", "Conflict Cove (Sm 4 players)",
    "La Crique du conflit (Min. 4 joueurs)", "Culloden Moor (Med 8 players)",
    "La Lande de Culloden (Moy. 8 joueurs)", "Damnation Alley (Mega 8 players)",
    "Le chemin de la damnation (XL 8 joueurs)", "Death Valley (Mega 8 players)",
    "La vallée de la mort (XL 8 joueurs)", "Deep Six (Mega 8 players)",
    "Six de profondeur (XL 8 joueurs)", "Destruction Derby (Mega 8 players)",
    "Stock car (XL 8 joueurs)", "Diamonds Aren't Forever (Mega 8 players)",
    "Les diamants ne sont pas éternels (XL 8 joueurs)",
    "Elysium (Sm 4 players)", "Elysée (Min. 4 joueurs)",
    "Equal Shares (Lg 4 players)", "Parts égales (Max. 4 joueurs)",
    "Frost Bitten (Mega 8 players)", "Engelures (XL 8 joueurs)",
    "Frozen Valley (Med 6 players)", "La Vallée glacée (Moy. 6 joueurs)",
    "Gettysburg (Sm 4 players)", "Gettysburg (Min. 4 joueurs)",
    "Glacial Valley (Sm 4 players)", "Vallée de glace (Min. 4 joueurs)",
    "Gold Coast (Med 6 players)", "La côte dorée (Moy. 6 joueurs)",
    "Gold Rush (Lg 4 players)", "La ruée vers l'or (Max. 4 joueurs)",
    "Habitat (Lg 4 players)", "Habitat (Max. 4 joueurs)",
    "Hades Frozen Over (Sm 4 players)", "Les enfers glacés (Min. 4 joueurs)",
    "Hamburger Hill (Mega 8 players)", "Hamburger Hill (XL 8 joueurs)",
    "Hastings (Sm 4 players)", "Hastings (Min. 4 joueurs)",
    "Hell's Pass (Med 6 players)", "La route de l'enfer (Moy. 6 joueurs)",
    "Holy Grounds (Mega 8 players)", "Terres saintes (XL 8 joueurs)",
    "Ice Bergs (Med 6 players)", "Icebergs (Moy. 6 joueurs)",
    "Ice Station (Lg 6 players)", "Station glacée (Max. 6 joueurs)",
    "Ice Queen (Lg 4 players)", "Reine des glaces (Max. 4 joueurs)",
    "In the Sun (Med 6 players)", "Sous le soleil (Moy. 6 joueurs)",
    "Innocents? (Mega 8 players)", "Innocents ? (XL 8 joueurs)",
    "Islands (Med 8 players)", "Iles (Moy. 8 joueurs)",
    "Island Plateau (Lg 4 players)", "Plateau des îles (Max. 4 joueurs)",
    "Island Wars Extreme (Mega 8 players)",
    "Guerres insulaires extrême (XL 8 joueurs)", "Kananga (Med 6 players)",
    "Kananga (Moy. 6 joueurs)", "King of the Hills Extreme (Mega 8 players)",
    "Roi des collines extrême (XL 8 joueurs)", "Lake Land (Lg 8 players)",
    "Paysage lacustre (Max. 8 joueurs)", "Land Locked (Lg 8 players)",
    "Enclave (Max. 8 joueurs)", "Lanes (Med 8 players)",
    "Le parcours du combattant (Moy. 8 joueurs)", "Leipzip (Sm 4 players)",
    "Leipzig (Min. 4 joueurs)", "Meander (Lg 8 players)",
    "Méandre (Max. 8 joueurs)", "Mekong (Med 8 players)",
    "Mékong (Moy. 8 joueurs)", "Middle Ground (Med 8 players)",
    "Plateau médian (Moy. 8 joueurs)", "Naval Conquests (Mega 8 players)",
    "Conquêtes navales (XL 8 joueurs)", "On your Marks (Med 4 players)",
    "A vos marques (Moy. 4 joueurs)", "Open Warfare (Mega 8 players)",
    "Guerre ouverte (XL 8 joueurs)", "Ore Gardens (Lg 8 players)",
    "Jardins de minerai (Max. 8 joueurs)", "Potholes (Mega 8 players)",
    "Nids de poules (XL 8 joueurs)", "Puddles (Med 4 players)",
    "Flaques (Moy. 4 joueurs)", "Random Violence (Mega 8 players)",
    "Violence aléatoire (XL 8 joueurs)", "Revenge (Med 8 players)",
    "Vengeance (Moy. 8 joueurs)", "Rias (Med 8 players)",
    "Rias (Moy. 8 joueurs)", "River Crossing (Sm 4 players)",
    "Passage à gué (Min. 4 joueurs)", "River Rampage (Mega 8 players)",
    "Rivière déchaînée (XL 8 joueurs)", "River Rapids (Lg 6 players)",
    "Rapides (Max. 6 joueurs)", "Rivers Wild (Mega 8 players)",
    "Rivières sauvages (XL 8 joueurs)", "Rorkes Drift (Lg 4 players)",
    "L'Exode de Rorkes (Max. 4 joueurs)", "Seaside (Med 4 players)",
    "Côte (Moy. 4 joueurs)", "Shades (Med 8 players)",
    "Ombres (Moy. 8 joueurs)", "Smuggler's Cove (Lg 6 players)",
    "La Crique du contrebandier (Max. 6 joueurs)", "Snow Garden (Sm 2 players)",
    "Jardin de neige (Min. 2 joueurs)", "Stalingrad (Sm 4 players)",
    "Stalingrad (Min. 4 joueurs)", "Sticks & Stones (Med 4 players)",
    "Bâton & Roches (Moy. 4 joueurs)", "Strathearn Valley (Lg 6 players)",
    "La Vallée de Strathearn (Max. 6 joueurs)",
    "Super Bridgehead (Mega 8 players)", "Super tête de pont (XL 8 joueurs)",
    "Super Mekong (Mega 8 players)", "Super Mékong (XL 8 joueurs)",
    "Super Ore Gardens (Mega 8 players)",
    "Super jardin de minerai (XL 8 joueurs)", "Switch (Med 4 players)",
    "Permutation (Moy. 4 joueurs)", "The Berg (Mega 8 players)",
    "Le Berg (XL 8 joueurs)", "The Boyne (Med 4 players)",
    "Le Boyne (Moy. 4 joueurs)", "The Bulge (Sm 4 players)",
    "Le bombement (Min. 4 joueurs)", "The Cauldron (Lg 6 players)",
    "Le chaudron (Max. 6 joueurs)", "The Finger (Lg 6 players)",
    "Le doigt (Max. 6 joueurs)", "The Hills Have Eyes (Mega 8 players)",
    "Les collines ont des yeux (XL 8 joueurs)", "The Keyes (Med 6 players)",
    "Les Keyes (Moy. 6 joueurs)", "The Lakes (Med 8 players)",
    "Les lacs (Moy. 8 joueurs)", "The Neck (Med 6 players)",
    "Le goulot (Moy. 6 joueurs)", "The Web (Lg 6 players)",
    "La toile (Max. 6 joueurs)", "To the Core (Lg 4 players)",
    "Jusqu'au cour (Max. 4 joueurs)", "Trafalgar (Lg 4 players)",
    "Trafalgar (Max. 4 joueurs)", "Twin Rivers (Sm 4 players)",
    "Les deux rivières (Min. 4 joueurs)", "Umtumbo Gorge (Lg 4 players)",
    "La Gorge de Umtumbo (Max. 4 joueurs)",
    "Watch Your Step Extreme (Mega 8 players)",
    "Pas-à-pas extrême (XL 8 joueurs)", "Waterfalls (Lg 8 players)",
    "Chutes d'eau (Max. 8 joueurs)", "Waterloo Revisited (Lg 6 players)",
    "Waterloo II (Max. 6 joueurs)", "Water Werks (Mega 8 players)",
    "Jeux d'eau (XL 8 joueurs)", "Warlord's Lake (Sm 4 players)",
    "Le lac du guerrier (Min. 4 joueurs)", "Zama (Sm 4 players)",
    "Zama (Min. 4 joueurs)",
    // #endif
    nullptr};

const std::span<const char* const> EngMisStr =
    [] noexcept -> std::span<const char* const> {
  if (config::kIsGerman) {
    return kGermanMissionNames;
  }
  if (config::kIsFrench) {
    return kFrenchMissionNames;
  }
  return kEnglishMissionNames;
}();

/*
******************************** Prototypes *********************************
*/
static int Net_Join_Dialog();
static bool Request_To_Join(const char* playername, int join_index,
                            HousesType house, PlayerColorType color);
static void Unjoin_Game(char* namebuf, JoinStateType joinstate,
                        game::ListBox* gamelist, ColorListClass* playerlist,
                        int game_index, int goto_lobby, int msg_x, int msg_y,
                        int msg_h, int send_x, int send_y, int msg_len);
static void Send_Join_Queries(int curgame, JoinStateType joinstate, int gamenow,
                              int playernow, int chatnow, const char* myname,
                              int init = 0);
static JoinEventType Get_Join_Responses(JoinStateType* joinstate,
                                        game::ListBox* gamelist,
                                        ColorListClass* playerlist,
                                        int join_index, const char* my_name,
                                        RejectType* why);
static int Net_New_Dialog();
// 1 for each player color that a player already holds.
using ColorUsedArray =
    base::EnumArray<PlayerColorType, int, MAX_MPLAYER_COLORS>;
static JoinEventType Get_NewGame_Responses(ColorListClass* playerlist,
                                           ColorUsedArray& color_used);
static void Start_WWChat(ColorListClass* playerlist);
static int Update_WWChat();

#define PCOLOR_BROWN PCOLOR_GREY

/***********************************************************************************************
 * Init_Network -- initializes network stuff
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * true = Initialization OK, false = error
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
bool Init_Network() {
  DCHECK(TheNetwork().packet_transport() != nullptr);

  //------------------------------------------------------------------------
  //	This call allocates all necessary queue buffers and commands IPX to
  //	start listening on the Global Channel. A bridge (TheSession().IsBridge)
  //	needs no setup: the UDP transport routes on its own.
  //------------------------------------------------------------------------
  return TheNetwork().ipx().Init(TheSession().Type == GAME_INTERNET) != 0;

} /* end of Init_Network */

/***********************************************************************************************
 * Shutdown_Network -- shuts down network stuff
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * none.
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
void Shutdown_Network() {
//
// Note: The thought behind this section of code was that if the program
// terminates early, without an EventClass::EXIT event, it still needs to
// tell the other systems that it's gone, so it would send a SIGN_OFF packet.
// BUT, this causes a sync bug if the systems are running slow and this system
// is running ahead of the others; it will send the NET_SIGN_OFF >>before<<
// the other system execute their EventClass::EXIT event, and the other systems
// will kill the connection at some random Frame # & turn my stuff over to
// the computer possibly at different times.
// BRR, 10/29/96
//

  //------------------------------------------------------------------------
  //	If I was in a game, I'm not now, so clear the game name
  //------------------------------------------------------------------------
TheSession().GameName[0] = 0;

} /* end of Shutdown_Network */

/***********************************************************************************************
 * Process_Global_Packet -- responds to remote queries
 **
 *                                                                         						  *
 * The only commands from other systems this routine responds to are
 *NET_QUERY_GAME				  * and NET_QUERY_PLAYER.  The
 *other commands are too context-specific to be able
 ** to handle here, such as joining the game or signing off; but this routine
 *handles			  * the majority of the program's needs.
 **
 *                                                                         						  *
 * INPUT: * packet		ptr to packet to process
 ** address		source address of sender
 **
 *                                                                         						  *
 * OUTPUT: * true = packet was processed, false = wasn't
 **
 *                                                                         						  *
 * WARNINGS: * Session.GameName must have been filled in before this
 * function can be called.				  *
 *                                                                         						  *
 * HISTORY: * 02/15/1995 BR : Created. *
 *=============================================================================================*/
bool Process_Global_Packet(GlobalPacketType* packet,
                           engine::net::IPXAddressClass* address) {
  GlobalPacketType mypacket{};

  //------------------------------------------------------------------------
  // If our Players vector is empty, just return.
  //------------------------------------------------------------------------
  if (TheSession().Players.Count() == 0) {
    return true;
  }

  //------------------------------------------------------------------------
  //	Another system asking what game this is
  //------------------------------------------------------------------------
  if (packet->Command == NET_QUERY_GAME && !TheSession().NetStealth) {
    //.....................................................................
    //	If the game is closed, let every player respond, and let the sender of
    //	the query sort it all out.  This way, if the game's host exits the game,
    //	the game still shows up on other players' dialogs.
    //	If the game is open, only the game owner may respond.
    //.....................................................................
    if (!std::string_view(TheSession().GameName).empty() &&
        (!TheSession().NetOpen ||
         (TheSession().NetOpen &&
          std::string_view(TheSession().Players.at(0)->Name) ==
              TheSession().GameName))) {
      base::FillBytes(base::ObjectBytes(mypacket), 0, sizeof(mypacket));

      mypacket.Command = NET_ANSWER_GAME;
      base::SafeCopy(mypacket.Name, TheSession().GameName);
      mypacket.UpdateData<GlobalPacketType::GameInfoData>(
          [&](GlobalPacketType::GameInfoData& d) {
            d.IsOpen = TheSession().NetOpen;
          });

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(mypacket), sizeof(GlobalPacketType), 1, address);
    }
    return true;
  }

  //------------------------------------------------------------------------
  //	Another system asking what player I am
  //------------------------------------------------------------------------
  if (packet->Command == NET_QUERY_PLAYER &&
      (std::string_view(packet->Name) == TheSession().GameName) &&
      !std::string_view(TheSession().GameName).empty() &&
      !TheSession().NetStealth) {
    base::FillBytes(base::ObjectBytes(mypacket), 0,
                    sizeof(mypacket));  // changed DRD 9/26

    mypacket.Command = NET_ANSWER_PLAYER;
    base::SafeCopy(mypacket.Name, TheSession().Players.at(0)->Name);
    mypacket.UpdateData<GlobalPacketType::PlayerInfoData>(
        [&](GlobalPacketType::PlayerInfoData& d) {
          d.House = TheSession().House;
          d.Color = TheSession().ColorIdx;
          d.NameCRC = Compute_Name_CRC(TheSession().GameName);
        });

    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(mypacket), sizeof(GlobalPacketType), 1, address);
    return true;
  }

  return false;

} /* end of Process_Global_Packet */

/***********************************************************************************************
 * Destroy_Connection -- destroys the given connection
 **
 *                                                                         						  *
 * Call this routine when a connection goes bad, or another player signs off.
 **
 *                                                                         						  *
 * INPUT: * id			connection ID to destroy; this should be the
 *HousesType of the player			  * on this connection
 ** error		0 = user signed off; 1 = connection error; otherwise, no
 *error is shown.		  *
 *                                                                         						  *
 * OUTPUT: * none.
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 04/22/1995 BR : Created. *
 *=============================================================================================*/
void Destroy_Connection(int id, int error) {
  if (TheDebugState().print_events()) {
    absl::PrintF("Destroying connection for house %d (%s)\n", id,
                 HouseClass::As_Pointer(static_cast<HousesType>(id))->IniName);
  }

  //------------------------------------------------------------------------
  //	Do nothing if the house isn't human.
  //------------------------------------------------------------------------
  HouseClass* housep = HouseClass::As_Pointer(static_cast<HousesType>(id));
  if (!housep || !housep->IsHuman) {
    return;
  }

  //------------------------------------------------------------------------
  //	Create a message to display to the user
  //------------------------------------------------------------------------
  std::string message;
  if (error == 1) {
    message =
        base::FormatRuntime(TextString(TXT_CONNECTION_LOST), housep->IniName);
  } else if (error == 0) {
    message = base::FormatRuntime(TextString(TXT_LEFT_GAME), housep->IniName);
  }

  if (!message.empty()) {
    TheSession().Messages.Add_Message(
        nullptr, 0, message.c_str(), housep->RemapColor, kTextFont, kTextFlags,
        TheRules().MessageDelay * kTicksPerMinute);
    TheMap().Flag_To_Redraw(false);
  }

  //------------------------------------------------------------------------
  // Remove this player from the Players vector
  //------------------------------------------------------------------------
  for (int i = 0; i < TheSession().Players.Count(); i++) {
    if (absl::EqualsIgnoreCase(TheSession().Players.at(i)->Name,
                               housep->IniName)) {
      TheSession().Players.Delete(i);
      break;
    }
  }

  //------------------------------------------------------------------------
  //	Delete the IPX connection
  //------------------------------------------------------------------------
  TheNetwork().ipx().Delete_Connection(id);

  //------------------------------------------------------------------------
  //	Turn the player's house over to the computer's AI
  //------------------------------------------------------------------------
  housep->IsHuman = false;
  housep->IQ = TheRules().MaxIQ;
  base::SafeCopy(housep->IniName, TextString(TXT_COMPUTER));

  TheSession().NumPlayers--;

  //------------------------------------------------------------------------
  //	If we're the last player left, tell the user.
  //------------------------------------------------------------------------
  if (TheSession().NumPlayers == 1) {
    TheSession().Messages.Add_Message(
        nullptr, 0, TextString(TXT_JUST_YOU_AND_ME), housep->RemapColor,
        kTextFont, kTextFlags, TheRules().MessageDelay * kTicksPerMinute);
    TheMap().Flag_To_Redraw(false);
  }

} /* end of Destroy_Connection */

/***********************************************************************************************
 * Remote_Connect -- handles connecting this user to others
 **
 *                                                                         						  *
 * INPUT: * none.
 **
 *                                                                         						  *
 * OUTPUT: * true = connections established; false = not
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
bool Remote_Connect() {

  //------------------------------------------------------------------------
  //	Init network timing parameters; these values should work for both a
  // "real" network, and a simulated modem network (ie Kali)
  //------------------------------------------------------------------------
  TheNetwork().ipx().Set_Timing(30,    // retry 2 times per second
                                -1,    // ignore max retries
                                600);  // give up after 10 seconds

  //------------------------------------------------------------------------
  //	Save the original value of the NetStealth flag, so we can turn stealth
  //	off for now (during this portion of the dialogs, we must show ourselves)
  //------------------------------------------------------------------------
  const bool stealth =
      TheSession().NetStealth;  // original state of Session.NetStealth flag
  TheSession().NetStealth = false;

  //------------------------------------------------------------------------
  //	Init my game name to 0-length, since I haven't joined any game yet.
  //------------------------------------------------------------------------
  TheSession().GameName[0] = 0;

  //------------------------------------------------------------------------
  //	The game is now "open" for joining.  Close it as soon as we exit this
  //	routine.
  //------------------------------------------------------------------------
  TheSession().NetOpen = true;

  //------------------------------------------------------------------------
  //	Keep looping until something useful happens.
  //------------------------------------------------------------------------
  while (true) {
    //.....................................................................
    //	Pop up the network Join/New dialog
    //.....................................................................
    const int rc = Net_Join_Dialog();

    //.....................................................................
    //	-1 = user selected Cancel
    //.....................................................................
    if (rc == -1) {
      TheSession().NetStealth = stealth;
      TheSession().NetOpen = false;
      return false;
    }

    //.....................................................................
    //	0 = user has joined an existing game; save values & return
    //.....................................................................
    if (rc == 0) {
      TheSession().Write_MultiPlayer_Settings();
      TheSession().NetStealth = stealth;
      TheSession().NetOpen = false;

      return true;
    }

    //.....................................................................
    //	1 = user requests New Network Game
    //.....................................................................
    //..................................................................
    //	Pop up the New Network Game dialog; if user selects OK, return
    //	'true'; otherwise, return to the Join Dialog.
    //..................................................................
    if ((rc == 1) && Net_New_Dialog()) {
      TheSession().Write_MultiPlayer_Settings();
      TheSession().NetStealth = stealth;
      TheSession().NetOpen = false;

      return true;
    }
  }

} /* end of Remote_Connect */

/***********************************************************************************************
 * Net_Join_Dialog -- lets user join an existing game or start a new one *
 *                                                                                             *
 * This dialog displays an edit field for the player's name, and a list of all
 *non-stealth-    * mode games.  Clicking once on a game name displays a list of
 *who's in that game.  Clicking  * "New" takes the user to the Net_New dialog,
 *where he waits for other users to join his      * game.  All other input is
 *done through this dialog.                                         *
 *                                                                                             *
 * The dialog has several "states": *
 *                                                                                             *
 *   1) Initially, it waits for the user to fill in his/her name and then to
 *select Join or    * New; if New is selected, this dialog is exited. *
 *                                                                                             *
 *   2) If Join is selected, the Join & New buttons are removed, but the Cancel
 *button remains.* The join request is transmitted to the game's owner, and the
 *message "Waiting for      * Confirmation" is displayed, until a confirmation
 *or denial is received from the game's * owner.  The user may click Cancel at
 *this point to cancel the join request.            * (Once Join is selected,
 *the name editing field is disabled, and becomes a display-only * field.  If
 *cancel is selected, it reappears as an edit field.) The user can still click*
 *      around & see who's in which games. *
 *                                                                                             *
 *   3) If the join request is denied, the dialog re-initializes to its pre-join
 *state; the    * Join & New buttons reappear, & the Name field is available
 *again.                      *
 *                                                                                             *
 *   4) If join confirmation is obtained, the message changes to show all the
 *current game	  * settings.  The user cannot click around & look at other
 *games any more.					  *
 *                                                                                             *
 * Any game running in Stealth mode won't show up on this dialog. *
 *                                                                                             *
 * The 'Players' vector matches one-for-one the contents of the list box.  The
 *local system	  * is always listed first; the IPX Address of the local system
 *will NOT be valid in the		  * Players vector.  The Games & Players
 *vectors should be left filled in even after this		  * routine is
 *exited; their contents are used to form connections to the other players,
 ** after the scenario has been loaded.
 **
 *                                                                                             *
 * The 'Chat' vector contains the address of everyone who sends me a chat
 *announcement.		  * The address field is used to send everyone my
 *outgoing messages.  The LastTime				  * field is
 *used as a timeout; if enough time goes by & we don't hear from this node,
 ** we ping him, requesting a CHAT_ANNOUNCE if he's still in chat.  If we don't
 *hear				  * from him after that, we remove him from our
 *list.
 **
 *                                                                                             *
 * INPUT: * none. *
 *                                                                                             *
 * OUTPUT: * -1 = cancel, 0 = OK, 1 = New net game requested *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
static int Net_Join_Dialog() {
  PixelView& view = TheScreen().visible_view();
  //------------------------------------------------------------------------
  //	Dialog & button dimensions
  //------------------------------------------------------------------------
  const int d_dialog_w = 640;                             // dialog width
  const int d_dialog_h = 400;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (400 - d_dialog_h) / 2;          // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_txt6_h = 12 + 1;  // ht of 6-pt text
  const int d_margin1 = 34;     // large margin
  const int d_margin2 = 14;     // small margin

  const int d_name_w = 140;
  const int d_name_h = 18;
  const int d_name_x = d_dialog_x + (d_dialog_w / 4) - (d_name_w / 2);
  const int d_name_y = d_dialog_y + d_margin2 + d_txt6_h + 4;

#ifdef OLDWAY
  int d_gdi_w = 80;
  int d_gdi_h = 18;
  int d_gdi_x = d_dialog_cx - d_gdi_w;
  int d_gdi_y = d_name_y;

  int d_nod_w = 80;
  int d_nod_h = 18;
  int d_nod_x = d_dialog_cx;
  int d_nod_y = d_name_y;
#else
  const int d_house_w = 120;
  const int d_house_h = 8 * 10;
  const int d_house_x = d_dialog_cx - (d_house_w / 2);
  const int d_house_y = d_name_y;
#endif

  const int d_color_w = 20;
  const int d_color_h = 18;
  const int d_color_y = d_name_y;
  const int d_color_x = d_dialog_x + (d_dialog_w / 4 * 3) - (d_color_w * 3);

  const int d_gamelist_w = 310;
  const int d_gamelist_h = ((6 * 6) + 3) * 2;  // 6 rows high
  const int d_gamelist_x = d_dialog_x + d_margin1 - 4;
  const int d_gamelist_y =
      d_color_y + d_color_h + d_margin2 + 4 /*KO + d_txt6_h + d_margin2*/;

  // BG		int d_playerlist_w = 113 *2;
  const int d_playerlist_w = 236;
  const int d_playerlist_h = ((6 * 6) + 3) * 2;  // 6 rows high
  const int d_playerlist_x =
      d_dialog_x + d_dialog_w - (d_margin1 + d_playerlist_w - 4);
  const int d_playerlist_y =
      d_color_y + d_color_h + d_margin2 + 4 /*KO + d_txt6_h + d_margin2*/;

  const int d_count_w = 50;
  const int d_count_h = d_txt6_h;
  const int d_count_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_count_y = d_gamelist_y + d_gamelist_h + d_margin2;

  const int d_level_w = 50;
  const int d_level_h = d_txt6_h;
  const int d_level_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_level_y = d_count_y + d_count_h;

  const int d_credits_w = 50;
  const int d_credits_h = d_txt6_h;
  const int d_credits_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_credits_y = d_level_y + d_level_h;

  const int d_aiplayers_w = 50;
  const int d_aiplayers_h = d_txt6_h;
  const int d_aiplayers_x = d_gamelist_x + (d_gamelist_w / 2);
  const int d_aiplayers_y = d_credits_y + d_level_h;

  const int d_options_w = d_playerlist_w;
  const int d_options_h = ((5 * 6) + 4) * 2;
  const int d_options_x = d_playerlist_x;
  const int d_options_y = d_playerlist_y + d_playerlist_h + d_margin2 - 4;

  const int d_message1_w = d_dialog_w - (d_margin1 * 2) + 8;
  const int d_message1_h = (14 * d_txt6_h) + 6;
  const int d_message1_x = d_dialog_x + ((d_dialog_w - d_message1_w) / 2);
  const int d_message1_y = d_dialog_y + d_dialog_h - (54 + d_message1_h);

  const int d_message2_w = d_message1_w;
  const int d_message2_h = (8 * d_txt6_h) + 6;
  const int d_message2_x = d_message1_x;
  const int d_message2_y = d_dialog_y + d_dialog_h - (54 + d_message2_h);

  const int d_join_w = config::kIsFrench ? 120 : 80;
  const int d_join_h = 18;
  const int d_join_x = d_dialog_x + (d_dialog_w / 6) - (d_join_w / 2);
  const int d_join_y = d_dialog_y + d_dialog_h - d_join_h - 16;

  const int d_cancel_w = 100;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_join_y;

  const int d_new_w = config::kIsFrench ? 120 : 80;
  const int d_new_x = d_dialog_x + (d_dialog_w * 5 / 6) - (d_new_w / 2);
  const int d_new_y = d_join_y;

  const int d_send_w = d_message1_w;
  const int d_send_h = 18;
  const int d_send_x = d_message1_x;
  const int d_send_y = d_message1_y + d_message1_h;

  //------------------------------------------------------------------------
  //	Button Enumerations
  //------------------------------------------------------------------------
  constexpr int kButtonName = 100;
#ifdef OLDWAY
  constexpr int kButtonGdi = kButtonName + 1;
  constexpr int kButtonNod = kButtonGdi + 1;
  constexpr int kButtonGamelist = kButtonNod + 1;
#else
  constexpr int kButtonHouse = kButtonName + 1;
  constexpr int kButtonGamelist = kButtonHouse + 1;
#endif
  constexpr int kButtonPlayerlist = kButtonGamelist + 1;
  constexpr int kButtonJoin = kButtonPlayerlist + 1;
  constexpr int kButtonCancel = kButtonJoin + 1;
  constexpr int kButtonNew = kButtonCancel + 1;
  constexpr int kButtonCount = kButtonNew + 1;
  constexpr int kButtonLevel = kButtonCount + 1;
  constexpr int kButtonCredits = kButtonLevel + 1;
  constexpr int kButtonAiPlayers = kButtonCredits + 1;
  constexpr int kButtonOptions = kButtonAiPlayers + 1;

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

  //------------------------------------------------------------------------
  //	Dialog variables
  //------------------------------------------------------------------------
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  engine::window::KeyNumber input = KN_NONE;
  const int cbox_x[] = {
      d_color_x,
      d_color_x + d_color_w,
      d_color_x + (d_color_w * 2),
      d_color_x + (d_color_w * 3),
      d_color_x + (d_color_w * 4),
      d_color_x + (d_color_w * 5),
      d_color_x + (d_color_w * 6),
      d_color_x + (d_color_w * 7),
  };
  char housetext[25] = "";  // buffer for house droplist

  JoinStateType joinstate = JOIN_NOTHING;  // current "state" of this dialog
  char namebuf[MPLAYER_NAME_MAX] = {0};    // buffer for player's name
  const int playertabs[] = {71 * 2};       // tabs for player list box
  const int optiontabs[] = {8};            // tabs for player list box
  int game_index = -1;                     // index of currently-selected game
  int join_index = -1;                     // index of game we're joining
  int rc = 0;                              // -1 = user cancelled, 1 = New
  JoinEventType event = EV_NONE;           // event from incoming packet
  int i = 0;                               // loop counter
  char txt[128];
  const char* p = nullptr;
  int parms_received = 0;  // 1 = game options received
  int found = 0;
  RejectType why = REJECT_NONE;                 // reason for rejection
  engine::platform::Stopwatch<engine::platform::SystemTickSource>
      lastclick_timer;                          // time b/w send periods
  int lastclick_idx = 0;                        // index of item last clicked on
  RemapControlType* scheme = Get_Color_Scheme();
  TheSession().Options.ScenarioDescription[0] =
      0;  // Flag that we dont know the scenario name yet

  char item[kGameListItemSize];
  int64_t starttime = 0;
  int load_game = 0;  // 1 = load saved game
  int goto_lobby = 0;
  bool messages_have_focus = true;  // Gadget focus starts on the message system

  //------------------------------------------------------------------------
  //	Buttons
  //------------------------------------------------------------------------
  game::GadgetList commands;  // button list

  game::EditField name_edt(kUiSkin, kButtonName, namebuf, MPLAYER_NAME_MAX,
                           kTextFont, kTextFlags,
                           base::Point{d_name_x, d_name_y}, d_name_w, d_name_h,
                           game::EditField::kAlphanumeric);

#ifdef OLDWAY
  game::TextButton gdibtn(kUiSkin, kButtonGdi, TXT_ALLIES, kButtonFont,
                          kButtonFlags, base::Point{d_gdi_x, d_gdi_y}, d_gdi_w);
  game::TextButton nodbtn(kUiSkin, kButtonNod, TXT_SOVIET, kButtonFont,
                          kButtonFlags, base::Point{d_nod_x, d_nod_y}, d_nod_w);
#else
  DropListClass housebtn(kUiSkin, kButtonHouse, housetext, sizeof(housetext),
                         kTextFont, kTextFlags,
                         base::Rect{d_house_x, d_house_y, d_house_w, d_house_h},
                         MixArchive::RetrieveData("BTN-UP.SHP"),
                         MixArchive::RetrieveData("BTN-DN.SHP"));
#endif

  game::ListBox gamelist(
      kUiSkin, kButtonGamelist,
      base::Rect{d_gamelist_x, d_gamelist_y, d_gamelist_w, d_gamelist_h},
      kTextFont, kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));
  ColorListClass playerlist(kUiSkin, kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            kTextFont, kTextFlags,
                            MixArchive::RetrieveData("BTN-UP.SHP"),
                            MixArchive::RetrieveData("BTN-DN.SHP"));
  game::TextButton joinbtn(kUiSkin, kButtonJoin, TXT_JOIN, kButtonFont,
                           kButtonFlags, base::Point{d_join_x, d_join_y},
                           d_join_w);
  game::TextButton cancelbtn(kUiSkin, kButtonCancel, TXT_CANCEL, kButtonFont,
                             kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                             d_cancel_w);
  game::TextButton newbtn(kUiSkin, kButtonNew, TXT_NEW, kButtonFont,
                          kButtonFlags, base::Point{d_new_x, d_new_y}, d_new_w);
  game::Gauge countgauge(
      kUiSkin, kButtonCount,
      base::Rect{d_count_x, d_count_y, d_count_w, d_count_h});
  game::Gauge levelgauge(
      kUiSkin, kButtonLevel,
      base::Rect{d_level_x, d_level_y, d_level_w, d_level_h});
  game::Gauge creditsgauge(
      kUiSkin, kButtonCredits,
      base::Rect{d_credits_x, d_credits_y, d_credits_w, d_credits_h});
  game::Gauge aiplayersgauge(
      kUiSkin, kButtonAiPlayers,
      base::Rect{d_aiplayers_x, d_aiplayers_y, d_aiplayers_w, d_aiplayers_h});
  CheckListClass optionlist(
      kUiSkin, kButtonOptions,
      base::Rect{d_options_x, d_options_y, d_options_w, d_options_h}, kTextFont,
      kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));
  StaticButtonClass descrip(0, "", kTextFont, TPF_CENTER | kTextFlags,
                            base::Point{d_dialog_x + 32, d_name_y},
                            d_dialog_w - 64, d_txt6_h + 1);
  StaticButtonClass staticcount(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_count_x + d_count_w + 4, d_count_y});
  StaticButtonClass staticlevel(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_level_x + d_level_w + 4, d_level_y});
  StaticButtonClass staticcredits(
      0, "          ", kTextFont, kTextFlags,
      base::Point{d_credits_x + d_credits_w + 4, d_credits_y});
  StaticButtonClass staticaiplayers(
      0, "     ", kTextFont, kTextFlags,
      base::Point{d_aiplayers_x + d_aiplayers_w + 4, d_aiplayers_y});

  //------------------------------------------------------------------------
  //	Init the button states
  //------------------------------------------------------------------------
  //........................................................................
  // Name & Color
  //........................................................................
  TheSession().ColorIdx = TheSession().PrefColor;  // init my preferred color
  base::SafeCopy(namebuf, TheSession().Handle);    // set my name
  name_edt.SetBuffer(namebuf, MPLAYER_NAME_MAX);
  if (TheSession().ColorIdx == PCOLOR_DIALOG_BLUE) {
    name_edt.set_color(&ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE));
  } else {
    name_edt.set_color(&ThePalettes().color_remaps().at(TheSession().ColorIdx));
  }

  //........................................................................
  // List boxes
  //........................................................................
  playerlist.set_tabs(playertabs);
  playerlist.Set_Selected_Style(ColorListClass::SELECT_NORMAL);

  optionlist.set_tabs(optiontabs);
  optionlist.Set_Read_Only(true);

  optionlist.AddItem(TextString(TXT_BASES));
  optionlist.AddItem(TextString(TXT_ORE_SPREADS));
  optionlist.AddItem(TextString(TXT_CRATES));
  optionlist.AddItem(TextString(TXT_CAPTURE_THE_FLAG));
  optionlist.AddItem(TextString(TXT_SHADOW_REGROWS));

  optionlist.Check_Item(0, TheRules().IsMPBasesOn);
  optionlist.Check_Item(1, TheRules().IsMPTiberiumGrow);
  optionlist.Check_Item(2, TheRules().IsMPCrates);
  optionlist.Check_Item(3, TheRules().IsMPCaptureTheFlag);
  optionlist.Check_Item(4, TheRules().IsMPShadowGrow);

  //........................................................................
  // House buttons
  //........................................................................
#ifdef OLDWAY
  if (TheSession().House == HOUSE_GOOD) {
    gdibtn.TurnOn();
  } else {
    nodbtn.TurnOn();
  }
#else
  for (HousesType house = HOUSE_USSR; house <= HOUSE_FRANCE; house++) {
    housebtn.Add_Item(
        TextString(HouseTypeClass::As_Reference(house).Full_Name()));
  }
  housebtn.Set_Selected_Index(static_cast<int>(TheSession().House) -
                              static_cast<int>(HOUSE_USSR));
  housebtn.set_read_only(true);
#endif

  //........................................................................
  // Option gauges
  //........................................................................
  countgauge.set_has_thumb(false);
  countgauge.SetMaximum(
      base::At(SessionClass::CountMax, TheSession().Options.Bases) -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));
  countgauge.SetValue(
      TheSession().Options.UnitCount -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));

  levelgauge.set_has_thumb(false);
  levelgauge.SetMaximum(MPLAYER_BUILD_LEVEL_MAX - 1);
  levelgauge.SetValue(TheWorld().build_level() - 1);

  creditsgauge.set_has_thumb(false);
  creditsgauge.SetMaximum(TheRules().MPMaxMoney);
  creditsgauge.SetValue(TheSession().Options.Credits);

  aiplayersgauge.set_has_thumb(false);
  aiplayersgauge.SetMaximum(TheSession().Options.AIPlayers);
  aiplayersgauge.SetValue(TheSession().Options.AIPlayers);

  TheSession().Messages.Init(
      d_message1_x + 2, d_message1_y + 2, 14, MAX_MESSAGE_LENGTH, d_txt6_h,
      d_send_x + 2, d_send_y + 2, 1, 20, MAX_MESSAGE_LENGTH - 5, d_message2_w);
  TheSession().Messages.Add_Edit(
      TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                  : TheSession().ColorIdx,
      kTextFont, kTextFlags, nullptr, '_', d_message2_w);
  TheSession().WWChat = false;

  lastclick_timer.Reset();

  //------------------------------------------------------------------------
  //	Clear the list of games, players, and the chat list
  //------------------------------------------------------------------------
  TheSession().Games.Clear();
  TheSession().Players.Clear();
  TheSession().Chat.Clear();

  //------------------------------------------------------------------------
  // Add myself to the Chat vector
  //------------------------------------------------------------------------
  auto* const me = TheSession().Chat.Add(std::make_unique<ChatNode>());
  base::SafeCopy(me->Name, namebuf);
  me->LastTime = 0;
  me->LastChance = 0;
  me->Color = TheSession().ColorIdx;

  //------------------------------------------------------------------------
  // Create the "Lobby" game name on the games list, and create a bogus
  // node for the gamelist, so Games[i] will always match gamelist[i]
  //------------------------------------------------------------------------
  auto* const lobby = TheSession().Games.Add(std::make_unique<GameNode>());
  lobby->Name[0] = '\0';
  lobby->IsOpen = 0;
  lobby->LastTime = 0;
  gamelist.AddItem(TextString(TXT_LOBBY));
  gamelist.SelectItem(0);
  game_index = 0;

  //------------------------------------------------------------------------
  //	Send game-name query & chat announcement; also, initialize timers.
  //------------------------------------------------------------------------
  Send_Join_Queries(game_index, joinstate, 1, 0, 1, namebuf, 1);
  Load_Title_Page(true);
  ThePalettes().title_palette().Set();  // GamePalette.Set();
  //------------------------------------------------------------------------
  //	Processing loop
  //------------------------------------------------------------------------
  while (process) {

    /*
    ** Kludge to make sure we redraw the message input line when it loses focus.
    ** If we dont do this then the cursor doesnt disappear.
    */
    if (messages_have_focus) {
      if (name_edt.HasFocus()) {
        display = std::max(display, REDRAW_MESSAGE);
        messages_have_focus = false;
      }
    } else {
      if (!name_edt.HasFocus()) {
        messages_have_focus = true;
      }
    }

    /*
    ** Collapse the country list if we are going to redraw the game list
    */
    if (gamelist.IsToRedraw() && housebtn.IsDropped) {
      housebtn.Collapse();
      display = std::max(display, REDRAW_BACKGROUND);
    }

    //.....................................................................
    //	Refresh display if needed
    //.....................................................................
    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();

      //..................................................................
      //	Redraw backgound & dialog box
      //..................................................................
      if (display >= REDRAW_BACKGROUND) {
        housebtn.Collapse();
        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        //...............................................................
        //	Dialog & Field labels
        //...............................................................
        const TextPrinter heading(view, {scheme, game::kTransparentBlack,
                                         kTextFont, TPF_CENTER | kTextFlags});
        heading.Print(TXT_CHANNEL_GAMES, {d_gamelist_x + (d_gamelist_w / 2),
                                          d_gamelist_y - d_txt6_h});
        heading.Print(TXT_PLAYERS, {d_playerlist_x + (d_playerlist_w / 2),
                                    d_playerlist_y - d_txt6_h});

        //...............................................................
        // For game-browsing, label the name, side, & color buttons:
        //...............................................................
        if (joinstate < JOIN_CONFIRMED) {
          heading.Print(TXT_YOUR_NAME,
                        {d_name_x + (d_name_w / 2), d_name_y - d_txt6_h});

#ifdef OLDWAY
          heading.Print(TXT_SIDE_COLON,
                        {d_gdi_x + d_gdi_w, d_gdi_y - d_txt6_h});
#else
          heading.Print(TXT_SIDE_COLON,
                        {d_house_x + (d_house_w / 2), d_house_y - d_txt6_h});
#endif

          heading.Print(TXT_COLOR_COLON, {d_dialog_x + (d_dialog_w / 4 * 3),
                                          d_color_y - d_txt6_h});
        } else {
          //...............................................................
          // If we're joined to a game, just print the player's name & side.
          //...............................................................
#ifdef OLDWAY
          const std::string playing = base::FormatRuntime(
              TextString(TXT_S_PLAYING_S), namebuf,
              TextString(TheSession().House == HOUSE_GOOD ? TXT_ALLIES
                                                          : TXT_SOVIET));
#else   // OLDWAY
          const std::string playing = base::FormatRuntime(
              TextString(TXT_S_PLAYING_S), namebuf,
              TextString(HouseTypeClass::As_Reference(TheSession().House)
                             .Full_Name()));
#endif  // OLDWAY
          TextPrinter(
              view,
              {TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                   ? &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE)
                   : &ThePalettes().color_remaps().at(TheSession().ColorIdx),
               game::kTransparentBlack, kTextFont, TPF_CENTER | kTextFlags})
              .Print(playing.c_str(),
                     {d_dialog_cx, d_dialog_y + d_margin2 + 2});
        }

        //...............................................................
        //	Rebuild the button list
        //...............................................................
        commands.Clear();

        commands.Add(cancelbtn);
        commands.Add(gamelist);
        commands.Add(playerlist);

        //...............................................................
        //	Only add the name edit field, the House, Join & New buttons if
        //	we're doing nothing, or we've just been rejected.
        //...............................................................
        if (joinstate < JOIN_CONFIRMED) {
#ifdef OLDWAY
          commands.Add(gdibtn);
          commands.Add(nodbtn);
#else
          commands.Add(housebtn);
#endif
          commands.Add(name_edt);
          commands.Add(joinbtn);
          commands.Add(newbtn);
        } else {
          commands.Add(countgauge);
          commands.Add(levelgauge);
          commands.Add(creditsgauge);
          commands.Add(aiplayersgauge);
          commands.Add(staticcount);
          commands.Add(staticlevel);
          commands.Add(staticcredits);
          commands.Add(staticaiplayers);
          commands.Add(optionlist);
          commands.Add(descrip);
        }
      }

      //..................................................................
      //	Redraw buttons
      //..................................................................
      if (display >= REDRAW_BUTTONS) {
        aiplayersgauge.SetMaximum(
            TheRules().MaxPlayers -
            static_cast<int>(TheSession().Players.Count()));
        if (TheSession().Options.AIPlayers >
            TheRules().MaxPlayers - TheSession().Players.Count()) {
          aiplayersgauge.SetValue(
              TheRules().MaxPlayers -
              static_cast<int>(TheSession().Players.Count()));
        }
        commands.DrawAll(view);
      }

      //..................................................................
      //	Draw the color boxes
      //..................................................................
      if (display >= REDRAW_COLORS && joinstate < JOIN_CONFIRMED) {
        for (i = 0; i < MAX_MPLAYER_COLORS; i++) {
          const auto color = static_cast<PlayerColorType>(i);
          DrawColorBox(
              view,
              base::Rect{base::At(cbox_x, i), d_color_y, d_color_w, d_color_h},
              ThePalettes().color_remaps().at(color).Box,
              color == TheSession().ColorIdx);
        }
      }

      //..................................................................
      // Draw the message system; erase old messages first
      //..................................................................
      if (display >= REDRAW_MESSAGE) {
        if (joinstate == JOIN_CONFIRMED) {
          Draw_Box(view, d_message2_x, d_message2_y, d_message2_w, d_message2_h,
                   BOXSTYLE_BOX, true);
        } else {
          Draw_Box(view, d_message1_x, d_message1_y, d_message1_w, d_message1_h,
                   BOXSTYLE_BOX, true);
        }
        Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h, BOXSTYLE_BOX,
                 true);
        TheSession().Messages.Draw(view);
      }

      //..................................................................
      // Redraw the game options
      //..................................................................
      if (display >= REDRAW_PARMS && parms_received &&
          joinstate >= JOIN_CONFIRMED) {
        //...............................................................
        // Scenario title
        //...............................................................
        p = TextString(TXT_SCENARIO_COLON);
        if (TheSession().Options.ScenarioDescription[0]) {
          // EW - Scenario language translation goes here!!!!!!!! VG
          int ii = 0;
          for (ii = 0; base::At(EngMisStr, base::ToSize(ii)) != nullptr; ii++) {
            if (std::string_view(TheSession().Options.ScenarioDescription) ==
                base::At(EngMisStr, base::ToSize(ii))) {
              absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                             config::kIsEnglish
                                 ? TheSession().Options.ScenarioDescription
                                 : base::At(EngMisStr, base::ToSize(ii + 1)));
              break;
            }
          }
          if (base::At(EngMisStr, base::ToSize(ii)) == nullptr) {
            absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                           TheSession().Options.ScenarioDescription);
          }
          descrip.Set_Text(txt);

          //					absl::SNPrintF(txt, sizeof(txt),
          //"%s %s", p,
          // Session.Options.ScenarioDescription);
          // descrip.Set_Text(txt);
          // Fancy_Text_Print("%s %s", d_dialog_cx, d_name_y, scheme, BLACK,
          // kTpfText | TPF_CENTER, p,
          // Session.Options.ScenarioDescription);
        } else {
          absl::SNPrintF(txt, sizeof(txt), "%s %s", p,
                         TextString(TXT_NOT_FOUND));
          descrip.Set_Text(txt);
          //					Fancy_Text_Print("%s %s",
          // d_dialog_cx, d_name_y, &ColorRemaps[PCOLOR_RED], TBLACK, kTpfText |
          // TPF_CENTER, p, TextString(TXT_NOT_FOUND));
        }
        //...............................................................
        // Unit count, tech level, credits, ai players
        //...............................................................
        const TextPrinter right_label(
            view, {scheme, game::kTransparentBlack, kTextFont,
                   kTextFlags | TPF_RIGHT});
        right_label.Print(TXT_COUNT, {d_count_x - 4, d_count_y});

        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().Options.UnitCount);
        staticcount.Set_Text(txt);
        staticcount.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_count_x +
        // d_count_w + 2 *2, d_count_y, scheme, BLACK, kTpfText);

        right_label.Print(TXT_LEVEL, {d_level_x - 4, d_level_y});
        if (TheWorld().build_level() <= MPLAYER_BUILD_LEVEL_MAX) {
          absl::SNPrintF(txt, sizeof(txt), "%d", TheWorld().build_level());
        } else {
          absl::SNPrintF(txt, sizeof(txt), "**");
        }
        staticlevel.Set_Text(txt);
        staticlevel.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_level_x +
        // d_level_w + 2 *2, d_level_y, scheme, BLACK, kTpfText);

        right_label.Print(TXT_CREDITS_COLON, {d_credits_x - 4, d_credits_y});
        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().Options.Credits);
        staticcredits.Set_Text(txt);
        staticcredits.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_credits_x +
        // d_credits_w + 2 *2, d_credits_y, scheme, BLACK, kTpfText);

        right_label.Print(TXT_AI_PLAYERS_COLON,
                          {d_aiplayers_x - 4, d_aiplayers_y});
        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().Options.AIPlayers);
        staticaiplayers.Set_Text(txt);
        staticaiplayers.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_aiplayers_x +
        // d_aiplayers_w + 2 *2, d_aiplayers_y, scheme, BLACK,
        // kTpfText);
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    //.....................................................................
    //	Get user input
    //.....................................................................
    const engine::window::InputEvent input_event = commands.Input(view);
    input = input_event.key;

    if (input & KN_BUTTON) {
      housebtn.Collapse();
      display = REDRAW_BACKGROUND;
    }

    //.....................................................................
    //	Process input
    //.....................................................................
    // A click on a control only the host may change, once joined to a game, is
    // refused; a click on a color button otherwise picks that color for the
    // player's name and messages.
    if (input_event.IsPress(engine::window::MouseButton::kLeft)) {
      if (joinstate > JOIN_NOTHING) {
        if ((game::TheMouse().x() >= d_count_x &&
             game::TheMouse().x() <= d_count_x + d_count_w &&
             game::TheMouse().y() >= d_count_y &&
             game::TheMouse().y() <= d_aiplayers_y + d_aiplayers_h) ||
            (game::TheMouse().x() >= d_options_x &&
             game::TheMouse().x() <= d_options_x + d_options_w &&
             game::TheMouse().y() >= d_options_y &&
             game::TheMouse().y() <= d_options_y + d_options_h)) {
          TheSession().Messages.Add_Message(
              nullptr, 0, TextString(TXT_ONLY_HOST_CAN_MODIFY), PCOLOR_BROWN,
              kTextFont, kTextFlags, 1200);
          PlaySoundEffect(VOC_SYS_ERROR);
          display = REDRAW_MESSAGE;
        }
      } else if (input_event.x > cbox_x[0] &&
                 input_event.x < cbox_x[MAX_MPLAYER_COLORS - 1] + d_color_w &&
                 input_event.y > d_color_y &&
                 input_event.y < d_color_y + d_color_h) {
        TheSession().PrefColor = static_cast<PlayerColorType>(
            (input_event.x - cbox_x[0]) / d_color_w);
        TheSession().ColorIdx = TheSession().PrefColor;

        if (TheSession().ColorIdx == PCOLOR_DIALOG_BLUE) {
          name_edt.set_color(
              &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE));
        } else {
          name_edt.set_color(&ThePalettes().color_remaps().at(
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx));
        }
        name_edt.FlagToRedraw();

        TheSession().Messages.Set_Edit_Color(TheSession().ColorIdx ==
                                                     PCOLOR_DIALOG_BLUE
                                                 ? PCOLOR_REALLY_BLUE
                                                 : TheSession().ColorIdx);

        display = REDRAW_COLORS;
      }
    }

    switch (static_cast<int>(input)) {
      //..................................................................
      //	User clicks on the game list:
      //..................................................................
      case engine::window::ButtonKey(kButtonGamelist):
        //...............................................................
        // Handle a double-click
        //...............................................................
        if (lastclick_timer.Elapsed() < 30 &&
            gamelist.selected_index() == lastclick_idx) {
          //............................................................
          // If we're in a game, & the item clicked on is a different
          // game, un-join the game we're in.
          //............................................................
          if ((joinstate == JOIN_CONFIRMED || joinstate == JOIN_WAIT_CONFIRM) &&
              lastclick_idx != game_index) {
            if (gamelist.selected_index() == 0) {
              goto_lobby = 1;
            } else {
              goto_lobby = 0;
            }
            Unjoin_Game(namebuf, joinstate, &gamelist, &playerlist, game_index,
                        goto_lobby, d_message1_x, d_message1_y, d_txt6_h,
                        d_send_x, d_send_y, MAX_MESSAGE_LENGTH);
            joinstate = JOIN_NOTHING;
            display = REDRAW_ALL;

            //.........................................................
            // Clear the Player vector & the player list box, since
            // our game_index has changed.
            //.........................................................
            Clear_Listbox(&playerlist);
            TheSession().Players.Clear();
            game_index = gamelist.selected_index();
          }
          //............................................................
          // If we clicked on another game, join that game.
          //............................................................
          if (joinstate != JOIN_CONFIRMED && joinstate != JOIN_WAIT_CONFIRM &&
              lastclick_idx > 0) {
            gamelist.SelectItem(lastclick_idx);
            game_index = lastclick_idx;
            name_edt.ClearFocus();
            name_edt.FlagToRedraw();
            base::SafeCopy(TheSession().Handle, namebuf);
#ifndef OLDWAY
            TheSession().House = static_cast<HousesType>(
                housebtn.Current_Index() + static_cast<int>(HOUSE_USSR));
#endif
            join_index = gamelist.selected_index();
            parms_received = 0;
            if (Request_To_Join(namebuf, join_index, TheSession().House,
                                TheSession().ColorIdx)) {
              joinstate = JOIN_WAIT_CONFIRM;
            } else {
              display = REDRAW_ALL;
            }
          }
          //............................................................
          // Otherwise, we must have joined the lobby
          //............................................................
          if (game_index == 0) {
            Clear_Listbox(&playerlist);
            TheSession().Messages.Init(d_message1_x + 2, d_message1_y + 2, 14,
                                       MAX_MESSAGE_LENGTH, d_txt6_h,
                                       d_send_x + 2, d_send_y + 2, 1, 20,
                                       MAX_MESSAGE_LENGTH - 5, d_message2_w);
            TheSession().Messages.Add_Edit(
                TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                    ? PCOLOR_REALLY_BLUE
                    : TheSession().ColorIdx,
                kTextFont, kTextFlags, nullptr, '_', d_message2_w);
            TheSession().WWChat = false;
            display = REDRAW_ALL;
          }
        } else {
          //...............................................................
          // Handle a single-click
          //...............................................................
          //............................................................
          // If no double-click occurred, set the last-clicked index
          // & double-click timer.
          //............................................................
          lastclick_timer.Reset();
          lastclick_idx = gamelist.selected_index();

          //............................................................
          //	If we've joined a game, don't allow the selected item to
          // change
          //............................................................
          if (joinstate == JOIN_CONFIRMED || joinstate == JOIN_WAIT_CONFIRM) {
            gamelist.SelectItem(game_index);
          } else if (gamelist.selected_index() != game_index) {
            //............................................................
            // If we're not in a game, and the user clicks on a different
            // entry, clear the player list & send a player query;
            // init the click timer, to detect a double-click of this item.
            //............................................................
            Clear_Listbox(&playerlist);
            TheSession().Players.Clear();
            game_index = gamelist.selected_index();
            Send_Join_Queries(game_index, joinstate, 0, 1, 0, namebuf);
          }
        }
        break;

#ifdef OLDWAY
      //..................................................................
      //	House Buttons: set the player's desired House
      //..................................................................
      case engine::window::ButtonKey(kButtonGdi):
        TheSession().House = HOUSE_GOOD;
        gdibtn.TurnOn();
        nodbtn.TurnOff();
        break;

      case engine::window::ButtonKey(kButtonNod):
        TheSession().House = HOUSE_BAD;
        gdibtn.TurnOff();
        nodbtn.TurnOn();
        break;
#else
#endif

      //..................................................................
      //	JOIN: send a join request packet & switch to waiting-for-
      // confirmation mode.
      //..................................................................
      case engine::window::ButtonKey(kButtonJoin):
        name_edt.ClearFocus();
        name_edt.FlagToRedraw();
        base::SafeCopy(TheSession().Handle, namebuf);
#ifndef OLDWAY
        TheSession().House = static_cast<HousesType>(
            housebtn.Current_Index() + static_cast<int>(HOUSE_USSR));
#endif
        join_index = gamelist.selected_index();
        parms_received = 0;
        if (Request_To_Join(namebuf, join_index, TheSession().House,
                            TheSession().ColorIdx)) {
          joinstate = JOIN_WAIT_CONFIRM;
        } else {
          display = REDRAW_MESSAGE;
        }
        break;

      //..................................................................
      // ESC / CANCEL: send a SIGN_OFF
      // - If we're part of a game, stay in this dialog; otherwise, exit
      //..................................................................
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        if (housebtn.IsDropped) {
          housebtn.Collapse();
        }
        //...............................................................
        //	If we're joined to a game, make extra sure the other players in
        //	that game know I'm exiting; send my SIGN_OFF as an ack-required
        //	packet.  Don't send this to myself (index 0).
        //...............................................................
        if (joinstate == JOIN_CONFIRMED) {
          Unjoin_Game(namebuf, joinstate, &gamelist, &playerlist, game_index, 1,
                      d_message1_x, d_message1_y, d_txt6_h, d_send_x, d_send_y,
                      MAX_MESSAGE_LENGTH);
          joinstate = JOIN_NOTHING;
          display = REDRAW_ALL;
        } else {
          //...............................................................
          // If I'm not joined to a game, send a SIGN_OFF to all players
          // in my Chat vector (but not to myself, index 0)
          //...............................................................
          base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                          sizeof(TheSession().GPacket));
          TheSession().GPacket.Command = NET_SIGN_OFF;
          base::SafeCopy(TheSession().GPacket.Name, namebuf);
          for (i = 1; i < TheSession().Chat.Count(); i++) {
            TheNetwork().ipx().Send_Global_Message(
                base::ObjectBytes(TheSession().GPacket),
                sizeof(GlobalPacketType), 1, &TheSession().Chat.at(i)->Address);
            TheNetwork().ipx().Service();
          }

          //............................................................
          //	Now broadcast a SIGN_OFF just to be thorough
          //............................................................
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
              0, nullptr);
          if (TheSession().IsBridge) {
            TheNetwork().ipx().Send_Global_Message(
                base::ObjectBytes(TheSession().GPacket),
                sizeof(GlobalPacketType), 0, &TheSession().BridgeNet);
          }

          while (TheNetwork().ipx().Global_Num_Send() > 0 &&
                 TheNetwork().ipx().Service() != 0) {
          }

          //............................................................
          // exit the dialog
          //............................................................
          process = false;
          rc = -1;
        }
        break;

      //..................................................................
      //	NEW: bail out with return code 1
      //..................................................................
      case engine::window::ButtonKey(kButtonNew):
        //...............................................................
        //	Force user to enter a name
        //...............................................................
        if (std::string_view(namebuf).empty()) {
          TheSession().Messages.Add_Message(
              nullptr, 0, TextString(TXT_NAME_ERROR), PCOLOR_BROWN, kTextFont,
              kTextFlags, 1200);
          PlaySoundEffect(VOC_SYS_ERROR);
          display = REDRAW_MESSAGE;
          break;
        }

        //...............................................................
        //	Ensure name is unique
        //...............................................................
        found = 0;
        for (i = 1; i < TheSession().Games.Count(); i++) {
          if (absl::EqualsIgnoreCase(TheSession().Games.at(i)->Name, namebuf)) {
            found = 1;
            TheSession().Messages.Add_Message(
                nullptr, 0, TextString(TXT_GAMENAME_MUSTBE_UNIQUE),
                PCOLOR_BROWN, kTextFont, kTextFlags, 1200);
            PlaySoundEffect(VOC_SYS_ERROR);
            display = REDRAW_MESSAGE;
            break;
          }
        }

        if (found) {
          break;
        }

        //...............................................................
        //	Save player & game name
        //...............................................................
        base::SafeCopy(TheSession().Handle, namebuf);
        base::SafeCopy(TheSession().GameName, namebuf);
#ifndef OLDWAY
        TheSession().House = static_cast<HousesType>(
            housebtn.Current_Index() + static_cast<int>(HOUSE_USSR));
#endif

        name_edt.ClearFocus();
        name_edt.FlagToRedraw();

        rc = 1;
        process = false;
        break;

      //..................................................................
      //	Default: manage the inter-player messages
      //..................................................................
      default:
        if (TheSession().Messages.Manage()) {
          display = REDRAW_MESSAGE;
        }

        //...............................................................
        //	Service keyboard input for any message being edited.
        //...............................................................
        i = TheSession().Messages.Input(input);

        //...............................................................
        //	If 'Input' returned 1, it means refresh the message display; 2
        // means redraw it. Rather than setting 'display', which would redraw
        // all msgs, we only need to erase & redraw the edit box here (which
        // also erases the cursor).
        //...............................................................
        if (i == 1 || i == 2) {
          game::TheMouse().Hide();
          Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h, BOXSTYLE_BOX,
                   true);
          TheSession().Messages.Draw(view);
          game::TheMouse().Show();
        } else if (i == 3 || i == 4) {
          //...............................................................
          //	If 'Input' returned 3, it means send the current message.
          //...............................................................
          base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                          sizeof(TheSession().GPacket));
          TheSession().GPacket.Command = NET_MESSAGE;
          base::SafeCopy(TheSession().GPacket.Name, namebuf);
          if (i == 3) {
            TheSession().GPacket.UpdateData<GlobalPacketType::MessageData>(
                [&](GlobalPacketType::MessageData& d) {
                  base::SafeCopy(d.Buf, TheSession().Messages.Get_Edit_Buf());
                });
          } else {
            TheSession().GPacket.UpdateData<GlobalPacketType::MessageData>(
                [&](GlobalPacketType::MessageData& d) {
                  base::SafeCopy(d.Buf,
                                 TheSession().Messages.Get_Overflow_Buf());
                });
            TheSession().Messages.Clear_Overflow_Buf();
          }
          TheSession().GPacket.UpdateData<GlobalPacketType::MessageData>(
              [&](GlobalPacketType::MessageData& d) {
                d.Color = TheSession().ColorIdx;
                d.NameCRC = Compute_Name_CRC(TheSession().GameName);
              });

          //............................................................
          //	If we're joined in a game, send the message to every player
          // in our player list.  Skip the local system (index 0).
          //............................................................
          if (joinstate == JOIN_CONFIRMED) {
            for (i = 1; i < TheSession().Players.Count(); i++) {
              TheNetwork().ipx().Send_Global_Message(
                  base::ObjectBytes(TheSession().GPacket),
                  sizeof(GlobalPacketType), 1,
                  &TheSession().Players.at(i)->Address);
              TheNetwork().ipx().Service();
            }
          } else {
            //............................................................
            // Otherwise, send the message to all players in our chat list.
            //............................................................
            for (i = 1; i < TheSession().Chat.Count(); i++) {
              TheNetwork().ipx().Send_Global_Message(
                  base::ObjectBytes(TheSession().GPacket),
                  sizeof(GlobalPacketType), 1,
                  &TheSession().Chat.at(i)->Address);
              TheNetwork().ipx().Service();
            }
            if (HashKeyPhrase(TheSession()
                                  .GPacket.data<GlobalPacketType::MessageData>()
                                  .Buf) == kWestwoodChatCode) {
              TheSession().WWChat = true;
              Clear_Listbox(&playerlist);
              Start_WWChat(&playerlist);
            }
          }

          //............................................................
          //	Add the message to our own list, since we're not in the
          // player list on this dialog.
          //............................................................
          TheSession().Messages.Add_Message(
              TheSession().GPacket.Name,
              static_cast<int>(
                  TheSession().GPacket.data<GlobalPacketType::MessageData>()
                              .Color == PCOLOR_DIALOG_BLUE
                      ? PCOLOR_REALLY_BLUE
                      : TheSession()
                            .GPacket.data<GlobalPacketType::MessageData>()
                            .Color),
              TheSession().GPacket.data<GlobalPacketType::MessageData>().Buf,
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx,
              kTextFont, kTextFlags, -1);
          TheSession().Messages.Add_Edit(
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx,
              kTextFont, kTextFlags, nullptr, '_', d_message2_w);
          display = REDRAW_MESSAGE;
        }

        break;
    }

    //.....................................................................
    //	Resend our query packets
    //.....................................................................
    Send_Join_Queries(game_index, joinstate, 0, 0, 0, namebuf);

    //.....................................................................
    //	Process incoming packets
    //.....................................................................
    event = Get_Join_Responses(&joinstate, &gamelist, &playerlist, join_index,
                               namebuf, &why);

    //.....................................................................
    //	If we've changed state, redraw everything; if we're starting the game,
    //	break out of the loop.  If we've just joined, send out a player query
    //	so I'll get added to the list instantly.
    //.....................................................................
    if (event == EV_STATE_CHANGE) {
      display = REDRAW_ALL;

      if (joinstate == JOIN_GAME_START || joinstate == JOIN_GAME_START_LOAD) {
        if (joinstate == JOIN_GAME_START_LOAD) {
          load_game = 1;
        }

        /*
        ** Special new kludge for counterstrike.
        **
        ** Find local scenario will fail to match a counterstrike mission
        ** unless the CS CD is in the drive. So....
        **
        ** If Counterstrike is installed and this is an official map and
        ** the file name matches a counterstrike map then tell the host
        ** that I have the scenario so he can continue while we make
        ** sure the local user has the Counterstrike CD in the drive.
        **
        */
        //	This is duplicated for Aftermath scenarios. ajw

        bool ready_packet_was_sent = false;
        if (TheSession().ScenarioIsOfficial &&
            ((Expansion_CS_Present() &&
              IsMissionCounterstrike(TheSession().ScenarioFileName)) ||
             (Expansion_AM_Present() &&
              IsMissionAftermath(TheSession().ScenarioFileName))) &&
            !GameFileExists(TheSession().ScenarioFileName)) {
          const int current_drive = SearchPaths::current_cd_drive();
          const int index = Get_CD_Index(current_drive, 1 * 60);
          bool needcd = false;
          if (IsMissionCounterstrike(TheSession().ScenarioFileName) &&
              (index != 2 && index != 3)) {
            TheGameState().required_cd() = 2;
            needcd = true;
          }

          if (IsMissionAftermath(TheSession().ScenarioFileName) &&
              (index != 3)) {
            TheGameState().required_cd() = 3;
            needcd = true;
          }

          if (needcd) {
            /*
            ** We should have the scenario but the wrong disk is in.
            ** Tell the host that I am ready to go anyway.
            */
            base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                            sizeof(TheSession().GPacket));
            TheSession().GPacket.Command = NET_READY_TO_GO;
            TheNetwork().ipx().Send_Global_Message(
                base::ObjectBytes(TheSession().GPacket),
                sizeof(GlobalPacketType), 1, &TheSession().HostAddress);
            while (TheNetwork().ipx().Global_Num_Send() > 0 &&
                   TheNetwork().ipx().Service() != 0) {
            }
            ready_packet_was_sent = true;

            if (!Force_CD_Available(TheGameState().required_cd())) {
              EmergencyExit(EXIT_FAILURE);
            }

            /*
            ** Update the internal list of scenarios to include the
            *counterstrike
            ** list.
            */
            TheSession().Read_Scenario_Descriptions();
          }
        }

        /*
        ** If the scenario that the host wants to play doesn't exist locally
        *then we *	need to request that it is sent. If we can identify the
        *scenario locally then *	we need to fix up the file name so we
        *load the right one.
        */
        TheNetwork().ipx().Set_Timing(25, -1, 1000);
        if (Find_Local_Scenario(
                TheSession().Options.ScenarioDescription,
                TheSession().ScenarioFileName, TheSession().ScenarioFileLength,
                TheSession().ScenarioDigest, TheSession().ScenarioIsOfficial)) {
          TheSession().Options.ScenarioIndex = 1;  // We dont care what it
                                                   // is as long as it isnt -1

          /*
          ** We have the scenario. Tell the host that I am ready to go.
          */
          if (!ready_packet_was_sent) {
            base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                            sizeof(TheSession().GPacket));
            TheSession().GPacket.Command = NET_READY_TO_GO;
            TheNetwork().ipx().Send_Global_Message(
                base::ObjectBytes(TheSession().GPacket),
                sizeof(GlobalPacketType), 1, &TheSession().HostAddress);

            while (TheNetwork().ipx().Global_Num_Send() > 0 &&
                   TheNetwork().ipx().Service() != 0) {
            }
          }
        } else {
          TheSession().Options.ScenarioIndex = 1;  // We dont care what it
                                                   // is as long as it isnt -1
          if (bSpecialAftermathScenario(
                  TheSession().Options.ScenarioDescription)) {
            break;
          }

          if (!Get_Scenario_File_From_Host(
                  TheSession().ScenarioFileName,
                  sizeof(TheSession().ScenarioFileName), 1)) {
            break;
          }
          /*
           ** Make sure we dont time-out because of the download
           */
        }

        TheNetwork().ipx().Set_Timing(30, -1, 600);
        base::SafeCopy(TheScenario().ScenarioName,
                       TheSession().ScenarioFileName);
        rc = 0;
        process = false;
      } else if (joinstate == JOIN_CONFIRMED) {
        //..................................................................
        //	If we're newly-confirmed, add myself to the Players list, and
        // immediately send out a player query
        //..................................................................
        //...............................................................
        //	Clear the player list, then add myself to the list.
        //...............................................................

        Clear_Listbox(&playerlist);
        TheSession().Players.Clear();

#ifdef OLDWAY
        if (TheSession().House == HOUSE_GOOD) {
          absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                         TextString(TXT_ALLIES));
        } else {
          absl::SNPrintF(item, sizeof(item), "%s\t%s", namebuf,
                         TextString(TXT_SOVIET));
        }
#else   // OLDWAY
        absl::SNPrintF(
            item, sizeof(item), "%s\t%s", namebuf,
            TextString(
                HouseTypeClass::As_Reference(TheSession().House).Full_Name()));
#endif  // OLDWAY
        playerlist.Add_Item(
            item,
            TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                ? &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE)
                : &ThePalettes().color_remaps().at(TheSession().ColorIdx));

        auto* const who =
            TheSession().Players.Add(std::make_unique<PlayerNode>());
        base::SafeCopy(who->Name, namebuf);
        who->House = TheSession().House;
        who->Color = TheSession().ColorIdx;

        Send_Join_Queries(game_index, joinstate, 0, 1, 0, namebuf);

        //...............................................................
        // Re-init the message system to its new smaller size
        //...............................................................
        TheSession().Messages.Init(d_message2_x + 2, d_message2_y + 2, 8,
                                   MAX_MESSAGE_LENGTH, d_txt6_h, d_send_x + 2,
                                   d_send_y + 2, 1, 20, MAX_MESSAGE_LENGTH - 5,
                                   d_message2_w);
        TheSession().Messages.Add_Edit(
            TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                        : TheSession().ColorIdx,
            kTextFont, kTextFlags, nullptr, '_', d_message2_w);
      } else if (joinstate == JOIN_REJECTED) {
        //..................................................................
        //	If we've been rejected, clear any messages we may have been
        // typing, add a message stating why we were rejected, and send a
        // chat announcement.
        //..................................................................
        TheSession().Messages.Init(d_message1_x + 2, d_message1_y + 2, 14,
                                   MAX_MESSAGE_LENGTH, d_txt6_h, d_send_x + 2,
                                   d_send_y + 2, 1, 20, MAX_MESSAGE_LENGTH - 5,
                                   d_message2_w);
        TheSession().Messages.Add_Edit(
            TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                        : TheSession().ColorIdx,
            kTextFont, kTextFlags, nullptr, '_', d_message2_w);

        TheSession().Messages.Add_Message(
            nullptr, 0, TextString(TXT_REQUEST_DENIED), PCOLOR_BROWN, kTextFont,
            kTextFlags, 1200);
        PlaySoundEffect(VOC_SYS_ERROR);

        const char* message = nullptr;
        if (why == REJECT_DUPLICATE_NAME) {
          message = TextString(TXT_NAME_MUSTBE_UNIQUE);
        } else if (why == REJECT_GAME_FULL) {
          message = TextString(TXT_GAME_FULL);
        } else if (why == REJECT_VERSION_TOO_OLD) {
          message = TextString(TXT_YOURGAME_OUTDATED);
        } else if (why == REJECT_VERSION_TOO_NEW) {
          message = TextString(TXT_DESTGAME_OUTDATED);
        } else if (why == REJECT_MISMATCH) {
          message = TextString(TXT_MISMATCH);
        } else if (why == REJECT_DISBANDED) {
          message = TextString(TXT_GAME_CANCELLED);
        }
        if (message) {
          TheSession().Messages.Add_Message(nullptr, 0, message, PCOLOR_BROWN,
                                            kTextFont, kTextFlags, 1200);
        }

        Send_Join_Queries(game_index, joinstate, 0, 0, 1, namebuf);
        display = REDRAW_ALL;
      }
    } else if (event == EV_GAME_OPTIONS) {
      //.....................................................................
      //	If the game options have changed, print them.
      //.....................................................................
      countgauge.SetMaximum(
          base::At(SessionClass::CountMax, TheSession().Options.Bases) -
          base::At(SessionClass::CountMin, TheSession().Options.Bases));
      countgauge.SetValue(
          TheSession().Options.UnitCount -
          base::At(SessionClass::CountMin, TheSession().Options.Bases));
      levelgauge.SetValue(TheWorld().build_level() - 1);
      creditsgauge.SetValue(TheSession().Options.Credits);
      if (TheSession().Options.AIPlayers >
          TheRules().MaxPlayers - TheSession().Players.Count()) {
        aiplayersgauge.SetValue(TheRules().MaxPlayers -
                                static_cast<int>(TheSession().Players.Count()));
      } else {
        aiplayersgauge.SetValue(TheSession().Options.AIPlayers);
      }
      optionlist.Check_Item(0, TheSession().Options.Bases != 0);
      optionlist.Check_Item(1, TheSession().Options.Tiberium != 0);
      optionlist.Check_Item(2, TheSession().Options.Goodies != 0);
      optionlist.Check_Item(3, TheSpecialFlags().capture_the_flag);
      optionlist.Check_Item(4, TheSpecialFlags().shadow_grows);
      optionlist.FlagToRedraw();

      PlaySoundEffect(VOC_OPTIONS_CHANGED);

      parms_received = 1;
      display = REDRAW_PARMS;
    } else if (event == EV_MESSAGE) {
      //.....................................................................
      //	Draw an incoming message
      //.....................................................................
      display = REDRAW_MESSAGE;
      PlaySoundEffect(VOC_INCOMING_MESSAGE);
    } else if (event == EV_NEW_GAME) {
      //.....................................................................
      // If a new game has formed, or an existing game has changed state
      // (from open to closed or closed to open), redraw the message system.
      //.....................................................................
      display = REDRAW_MESSAGE;
    } else if (event == EV_NEW_PLAYER || event == EV_PLAYER_SIGNOFF) {
      aiplayersgauge.SetMaximum(TheRules().MaxPlayers -
                                static_cast<int>(TheSession().Players.Count()));
      if (TheSession().Options.AIPlayers >
          TheRules().MaxPlayers - TheSession().Players.Count()) {
        aiplayersgauge.SetValue(TheRules().MaxPlayers -
                                static_cast<int>(TheSession().Players.Count()));
      }
    } else if (event == EV_GAME_SIGNOFF) {
      //.....................................................................
      // EV_GAME_SIGNOFF:
      //	A game before the one I've selected is gone, so we have a new
      // index
      // now. 'game_index' must be kept set to the currently-selected list
      // item, so we send out queries for the currently-selected game.  It's
      // therefore imperative that we detect any changes to the game list.
      // If we're joined in a game, we must decrement our game_index to keep
      // it aligned with the game we're joined to.
      //.....................................................................
      if (joinstate == JOIN_CONFIRMED) {
        game_index--;
        join_index--;
        gamelist.SelectItem(join_index);
      } else {
        gamelist.FlagToRedraw();
        Clear_Listbox(&playerlist);
        TheSession().Players.Clear();
        game_index = gamelist.selected_index();
        Send_Join_Queries(game_index, joinstate, 0, 1, 0, namebuf);
      }
    }

    //.....................................................................
    //	Service the Ipx connections
    //.....................................................................
    TheNetwork().ipx().Service();

    if (process) {
      //.....................................................................
      //	Clean out the Game List; if an old entry is found:
      //	- Remove it
      //	- Clear the player list
      //	- Send queries for the new selected game, if there is one
      //.....................................................................
      for (i = 1; i < TheSession().Games.Count(); i++) {
        if (engine::platform::SystemTicks() -
                TheSession().Games.at(i)->LastTime >
            400) {
          TheSession().Games.Delete(i);

          gamelist.RemoveItem(i);

          gamelist.FlagToRedraw();

          if (i <= game_index) {
            if (joinstate == JOIN_CONFIRMED) {
              game_index--;
              join_index--;
              gamelist.SelectItem(join_index);
            } else {
              gamelist.FlagToRedraw();
              Clear_Listbox(&playerlist);
              TheSession().Players.Clear();
              game_index = gamelist.selected_index();
              Send_Join_Queries(game_index, joinstate, 0, 1, 0, namebuf);
            }
          }
        }
      }

      //.....................................................................
      // If I've changed my name or color, make sure those changes go into
      // the Chat vector.
      //.....................................................................
      base::SafeCopy(TheSession().Chat.at(0)->Name, namebuf);
      TheSession().Chat.at(0)->Color = TheSession().ColorIdx;
      if (TheSession().Chat.at(0)->Color == PCOLOR_DIALOG_BLUE) {
        TheSession().Chat.at(0)->Color = PCOLOR_REALLY_BLUE;
      }

      //.....................................................................
      // Clean out the chat vector.  If we find a node that we haven't heard
      // from in 6 seconds, delete that node.
      // If we haven't heard from a node in 5 seconds, send him a request
      // for a chat announcement; he then has 1 second to reply.
      //.....................................................................
      for (i = 1; i < TheSession().Chat.Count(); i++) {
        if (engine::platform::SystemTicks() -
                TheSession().Chat.at(i)->LastTime >
            360) {
          TheSession().Chat.Delete(i);
        } else if (engine::platform::SystemTicks() -
                           TheSession().Chat.at(i)->LastTime >
                       300 &&
                   TheSession().Chat.at(i)->LastChance == 0) {
          base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                          sizeof(TheSession().GPacket));
          TheSession().GPacket.Name[0] = 0;
          TheSession().GPacket.Command = NET_CHAT_REQUEST;
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
              0, &TheSession().Chat.at(i)->Address);
          TheNetwork().ipx().Service();
          TheSession().Chat.at(i)->LastChance = 1;
        }
      }

      //.....................................................................
      // Manage the Lobby list:
      // If the user has selected the 1st Game ("Lobby"), the names of all
      // users in the Chat area show up in the Players list box.
      // Users can be changing their names and their colors at any time, so
      // we scan the Chat list each time to see if anything's changed; if
      // so, we redraw the player list.
      // (If WWChat is on, the Chat list is ignored, and the playerlist
      // contains custom names.)
      //.....................................................................
      if (game_index == 0) {
        if (!TheSession().WWChat) {
          while (TheSession().Chat.Count() > playerlist.Count()) {
            playerlist.AddItem("");
            playerlist.FlagToRedraw();
          }
          while (playerlist.Count() > TheSession().Chat.Count()) {
            playerlist.RemoveItem(0);
            playerlist.FlagToRedraw();
          }
          for (i = 0; i < TheSession().Chat.Count(); i++) {
            if (!absl::EqualsIgnoreCase(TheSession().Chat.at(i)->Name,
                                        playerlist.Item(i)) ||
                &ThePalettes().color_remaps().at(
                    TheSession().Chat.at(i)->Color == PCOLOR_DIALOG_BLUE
                        ? PCOLOR_REALLY_BLUE
                        : TheSession().Chat.at(i)->Color) !=
                    base::At(playerlist.Colors, i)) {
              base::At(playerlist.Colors, i) = &ThePalettes().color_remaps().at(
                  TheSession().Chat.at(i)->Color);
              if (base::At(playerlist.Colors, i) ==
                  &ThePalettes().color_remaps().at(PCOLOR_DIALOG_BLUE)) {
                base::At(playerlist.Colors, i) =
                    &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE);
              }
              playerlist.SetItem(i, TheSession().Chat.at(i)->Name);
              playerlist.FlagToRedraw();
            }
          }
        } else {
          if (!absl::EqualsIgnoreCase(TheSession().Chat.at(0)->Name,
                                      playerlist.Item(0)) ||
              &ThePalettes().color_remaps().at(
                  TheSession().Chat.at(0)->Color) !=
                  base::At(playerlist.Colors, 0)) {
            base::At(playerlist.Colors, 0) = &ThePalettes().color_remaps().at(
                TheSession().Chat.at(0)->Color);
            playerlist.SetItem(0, TheSession().Chat.at(0)->Name);
            playerlist.FlagToRedraw();
          }
          if (Update_WWChat()) {
            display = REDRAW_MESSAGE;
          }
        }
      }
    }
    //.....................................................................
    //	Service the sounds & score; GameActive must be false at this
    // point, 	so ServiceRealTime() doesn't intercept global messages from
    // me!
    //.....................................................................
    ServiceRealTime();

  }  // end of while

  //------------------------------------------------------------------------
  //	Establish connections with all other players.
  //------------------------------------------------------------------------
  if (rc == 0) {
    //.....................................................................
    //	If the other guys are playing a scenario I don't have (sniff), I
    // can't 	play.  Try to bail gracefully.
    //.....................................................................
    if (TheSession().Options.ScenarioIndex == -1) {
      WWMessageBox().Process(TXT_UNABLE_PLAY_WAAUGH);

      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));

      TheSession().GPacket.Command = NET_SIGN_OFF;
      base::SafeCopy(TheSession().GPacket.Name, namebuf);

      //..................................................................
      // Don't send myself the message.
      //..................................................................
      for (int j = 1; j < TheSession().Players.Count(); j++) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            1, &TheSession().Players.at(j)->Address);
        TheNetwork().ipx().Service();
      }

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
          nullptr);
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
          nullptr);

      if (TheSession().IsBridge) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            0, &TheSession().BridgeNet);
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            0, &TheSession().BridgeNet);
      }

      while (TheNetwork().ipx().Global_Num_Send() > 0 &&
             TheNetwork().ipx().Service() != 0) {
      }

      rc = -1;

    } else {
      //---------------------------------------------------------------------
      // Prepare to load the scenario.
      //---------------------------------------------------------------------
      //..................................................................
      //	Set the number of players in this game, and the scenario number.
      //..................................................................
      TheSession().NumPlayers = static_cast<int>(TheSession().Players.Count());
    }

    //.....................................................................
    //	Wait a while, polling the IPX service routines, to give our ACK
    //	a chance to get to the other system.  If he doesn't get our ACK,
    // he'll be waiting the whole time we load MIX files.
    //.....................................................................
    const int j = std::max<int>(
        static_cast<int>(TheNetwork().ipx().Global_Response_Time()) * 2, 60);
    starttime = engine::platform::SystemTicks();
    while (engine::platform::SystemTicks() - starttime <
           static_cast<int64_t>(j)) {
      TheNetwork().ipx().Service();
    }
  }

  //------------------------------------------------------------------------
  //	Init network timing values, using previous response times as a measure
  //	of what our retry delta & timeout should be.
  //------------------------------------------------------------------------
  //	Ipx.Set_Timing (Ipx.Global_Response_Time()
  //+ 2, -1, 		Ipx.Global_Response_Time() * 4);
  TheNetwork().ipx().Set_Timing(
      TheNetwork().ipx().Global_Response_Time() + 2, -1,
      std::max(120, TheNetwork().ipx().Global_Response_Time() * 8));

  //------------------------------------------------------------------------
  //	Clear all lists, but NOT the Games & Players vectors.
  //------------------------------------------------------------------------
  Clear_Listbox(&gamelist);
  Clear_Listbox(&playerlist);

  //------------------------------------------------------------------------
  // Remove the chat edit box
  //------------------------------------------------------------------------
  TheSession().Messages.Remove_Edit();

  //------------------------------------------------------------------------
  //	Restore screen
  //------------------------------------------------------------------------
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  //------------------------------------------------------------------------
  // Load a game if the game owner told us to
  //------------------------------------------------------------------------
  if (load_game) {
    if (!Load_Game(-1)) {
      WWMessageBox().Process(TXT_ERROR_LOADING_GAME);
      rc = -1;
    }
    game::TheGameClock().Advance();
  }

  //------------------------------------------------------------------------
  // Clear the Players & Games vectors if we're not joined to a game.
  // Clear the Chat vector regardless.
  //------------------------------------------------------------------------
  if (rc != 0) {
    TheSession().Games.Clear();
    TheSession().Players.Clear();
  }
  TheSession().Chat.Clear();

  return rc;

} /* end of Net_Join_Dialog */

/***************************************************************************
 * Request_To_Join -- Sends a JOIN request packet to game owner            *
 *                                                                         *
 * Regardless of the return code, the Join Dialog will need to be redrawn
 ** after calling this routine.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		playername		player's name
 ** join_index		index of game we're joining
 ** house				requested house
 ** color				requested color
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		1 = Packet sent, 0 = wasn't
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *=========================================================================*/
static bool Request_To_Join(const char* playername, int join_index,
                            HousesType house, PlayerColorType color) {
  //------------------------------------------------------------------------
  //	Validate join_index
  //------------------------------------------------------------------------
  if (join_index < 1) {
    TheSession().Messages.Add_Message(
        nullptr, 0, TextString(TXT_MUST_SELECT_GAME), PCOLOR_BROWN, kTextFont,
        kTextFlags, 1200);
    PlaySoundEffect(VOC_SYS_ERROR);
    return false;
  }
  if (TheSession().Games.Count() <= 1 ||
      join_index > TheSession().Games.Count()) {
    TheSession().Messages.Add_Message(
        nullptr, 0, TextString(TXT_NOTHING_TO_JOIN), PCOLOR_BROWN, kTextFont,
        kTextFlags, 1200);
    PlaySoundEffect(VOC_SYS_ERROR);
    return false;
  }

  //------------------------------------------------------------------------
  //	Force user to enter a name
  //------------------------------------------------------------------------
  if (std::string_view(playername).empty()) {
    TheSession().Messages.Add_Message(nullptr, 0, TextString(TXT_NAME_ERROR),
                                      PCOLOR_BROWN, kTextFont, kTextFlags,
                                      1200);
    PlaySoundEffect(VOC_SYS_ERROR);
    return false;
  }

  //------------------------------------------------------------------------
  //	The game must be open
  //------------------------------------------------------------------------
  if (!TheSession().Games.at(join_index)->IsOpen) {
    TheSession().Messages.Add_Message(
        nullptr, 0, TextString(TXT_GAME_IS_CLOSED), PCOLOR_BROWN, kTextFont,
        kTextFlags, 1200);
    PlaySoundEffect(VOC_SYS_ERROR);
    return false;
  }

  //------------------------------------------------------------------------
  //	Send packet to game's owner
  //------------------------------------------------------------------------
  base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                  sizeof(TheSession().GPacket));

  TheSession().GPacket.Command = NET_QUERY_JOIN;
  base::SafeCopy(TheSession().GPacket.Name, playername);
  TheSession().GPacket.UpdateData<GlobalPacketType::PlayerInfoData>(
      [&](GlobalPacketType::PlayerInfoData& d) {
        d.House = house;
        d.Color = color;
      });
  //	Guest sends host his version.
  //	Added to the transmitted _min_ version number is a bit indicating
  // presence of Aftermath expansion.
  if (Is_Aftermath_Installed()) {
    //		debugprint( "Guest tells host 'I have Aftermath'\n" );
    TheSession().GPacket.UpdateData<GlobalPacketType::PlayerInfoData>(
        [&](GlobalPacketType::PlayerInfoData& d) {
          d.MinVersion = VersionClass::Min_Version() | 0x80000000;
        });
  } else {
    //		debugprint( "Guest tells host 'I don't have
    // Aftermath'\n" );
    TheSession().GPacket.UpdateData<GlobalPacketType::PlayerInfoData>(
        [&](GlobalPacketType::PlayerInfoData& d) {
          d.MinVersion = VersionClass::Min_Version();
        });
  }
  TheSession().GPacket.UpdateData<GlobalPacketType::PlayerInfoData>(
      [&](GlobalPacketType::PlayerInfoData& d) {
        d.MaxVersion = VersionClass::Max_Version();
        d.CheatCheck = TheRules().rule_ini().UniqueId();
      });

  TheNetwork().ipx().Send_Global_Message(
      base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
      &TheSession().Games.at(join_index)->Address);

  return true;

} /* end of Request_To_Join */

/***************************************************************************
 * Unjoin_Game -- Cancels joining a game                                   *
 *                                                                         *
 * INPUT:                                                                  *
 *		namebuf			current player name
 ** joinstate		current join state
 ** gamelist			ListBox of game names
 ** playerlist		ListBox of player names
 ** game_index		index in 'gamelist' of game we're leaving
 ** goto_lobby		true = we're going to the lobby
 ** msg_x				message system x-coord
 ** msg_y				message system y-coord
 ** msg_h				message system char height
 ** send_x			message system send x-coord
 ** send_y			message system send y-coord
 ** msg_len			message system max msg length
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *                                                                         *
 * WARNINGS:                                                               *
 *                                                                         *
 * HISTORY:                                                                *
 *   12/12/1995 BRR : Created.                                             *
 *=========================================================================*/
static void Unjoin_Game(char* namebuf, JoinStateType joinstate,
                        game::ListBox* gamelist, ColorListClass* playerlist,
                        int game_index, int goto_lobby, int msg_x, int msg_y,
                        int msg_h, int send_x, int send_y, int msg_len) {
  //------------------------------------------------------------------------
  // Fill in a SIGN_OFF packet
  //------------------------------------------------------------------------
  base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                  sizeof(TheSession().GPacket));
  TheSession().GPacket.Command = NET_SIGN_OFF;
  base::SafeCopy(TheSession().GPacket.Name, namebuf);

  //------------------------------------------------------------------------
  //	If we're joined to a game, make extra sure the other players in
  //	that game know I'm exiting; send my SIGN_OFF as an ack-required
  //	packet.  Don't send this to myself (index 0).
  //------------------------------------------------------------------------
  for (int i = 1; i < TheSession().Players.Count(); i++) {
    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
        &TheSession().Players.at(i)->Address);
    TheNetwork().ipx().Service();
  }

  if (joinstate == JOIN_WAIT_CONFIRM || joinstate == JOIN_CONFIRMED) {
    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
        &TheSession().Games.at(game_index)->Address);
  }

  //------------------------------------------------------------------------
  // Re-init the message system to its new larger size
  //------------------------------------------------------------------------
  TheSession().Messages.Init(msg_x + 1, msg_y + 1, 14, msg_len, msg_h,
                             send_x + 1, send_y + 1, 1, 20, msg_len - 5);
  TheSession().Messages.Add_Edit(TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                                     ? PCOLOR_REALLY_BLUE
                                     : TheSession().ColorIdx,
                                 kTextFont, kTextFlags, nullptr, '_');

  //------------------------------------------------------------------------
  // Remove myself from the player list, and reset my game name
  //------------------------------------------------------------------------
  if (playerlist->Count()) {
    playerlist->RemoveItem(0);
    playerlist->FlagToRedraw();
  }

  if (TheSession().Players.Count() > 0) {
    TheSession().Players.Delete(0);
  }

  TheSession().GameName[0] = 0;

  //------------------------------------------------------------------------
  // Highlight "Lobby" on the Game list, Announce I'm ready to chat
  //------------------------------------------------------------------------
  if (goto_lobby) {
    gamelist->SelectItem(0);
    Send_Join_Queries(game_index, joinstate, 0, 0, 1, namebuf);
  }

}  // end of Unjoin_Game

/***********************************************************************************************
 * Send_Join_Queries -- sends queries for the Join Dialog
 **
 *                                                                         						  *
 * This routine [re]sends the queries related to the Join Dialog:
 **
 * - NET_QUERY_GAME
 **
 * - NET_QUERY_PLAYER for the game currently selected (if there is one)
 **
 *																															  *
 * The queries are "staggered" in time so they aren't all sent at once;
 *otherwise, we'd		  * be inundated with reply packets & we'd miss
 *some (even though the replies will require		  * ACK's).
 **
 *                                                                         						  *
 * INPUT: * curgame		index of currently-selected game; -1 = none
 ** joinstate	our current joinstate
 ** gamenow		if 1, will immediately send the game query
 ** playernow	if 1, will immediately send the player query for
 *currently-selected game	  * chatnow		if 1, will immediately
 *send the chat announcement
 ** myname		user's name
 ** init			initialize the timers
 **
 *                                                                         						  *
 * OUTPUT: * none.
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. * 04/15/1995 BRR : Created. *
 *=============================================================================================*/
static void Send_Join_Queries(int curgame, JoinStateType joinstate, int gamenow,
                              int playernow, int chatnow, const char* myname,
                              int init) {
  //........................................................................
  // These values control the timeouts for sending various types of packets;
  // they're designed such that they'll rarely occur simultaneously.
  //........................................................................
  constexpr int kGameQueryTime = 120;
  constexpr int kPlayerQueryTime = 35;
  constexpr int kChatAnnounceTime = 83;
  static engine::platform::Countdown<engine::platform::SystemTickSource>
      game_timer;  // time between NET_QUERY_GAME's
  static engine::platform::Countdown<engine::platform::SystemTickSource>
      player_timer;  // time between NET_QUERY_PLAYERS's
  static engine::platform::Countdown<engine::platform::SystemTickSource>
      chat_timer;  // time between NET_CHAT_ANNOUNCE's

  //------------------------------------------------------------------------
  // Initialize timers
  //------------------------------------------------------------------------
  if (init) {
    game_timer.Set(kGameQueryTime);
    player_timer.Set(kPlayerQueryTime);
    chat_timer.Set(kChatAnnounceTime);
  }

  //------------------------------------------------------------------------
  //	Send the game-name query if the time has expired, or we're told to do
  //	it right now
  //------------------------------------------------------------------------
  if (game_timer.IsFinished() || gamenow) {
    game_timer.Set(kGameQueryTime);

    base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                    sizeof(TheSession().GPacket));

    TheSession().GPacket.Command = NET_QUERY_GAME;

    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
        nullptr);

    //.....................................................................
    //	If the user specified a remote server address, broadcast over
    // that 	network, too.
    //.....................................................................
    if (TheSession().IsBridge) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
          &TheSession().BridgeNet);
    }
  }

  //------------------------------------------------------------------------
  //	Send the player query for the game currently clicked on, if the time has
  //	expired and there is a currently-selected game, or we're told to do it
  //	right now
  //------------------------------------------------------------------------
  if ((curgame > 0 && curgame < TheSession().Games.Count() &&
       player_timer.IsFinished()) ||
      playernow) {
    player_timer.Set(kPlayerQueryTime);

    base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                    sizeof(TheSession().GPacket));

    TheSession().GPacket.Command = NET_QUERY_PLAYER;
    base::SafeCopy(TheSession().GPacket.Name,
                   TheSession().Games.at(curgame)->Name);

    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
        nullptr);

    //.....................................................................
    //	If the user specified a remote server address, broadcast over
    // that 	network, too.
    //.....................................................................
    if (TheSession().IsBridge) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
          &TheSession().BridgeNet);
    }
  }

  //------------------------------------------------------------------------
  // Send the chat announcement
  //------------------------------------------------------------------------
  if ((chat_timer.IsFinished() && joinstate != JOIN_CONFIRMED) || chatnow) {
    chat_timer.Set(kChatAnnounceTime);

    base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                    sizeof(TheSession().GPacket));

    TheSession().GPacket.Command = NET_CHAT_ANNOUNCE;
    base::SafeCopy(TheSession().GPacket.Name, myname);
    TheSession().GPacket.UpdateData<GlobalPacketType::ChatData>(
        [&](GlobalPacketType::ChatData& d) {
          d.ID = static_cast<uint32_t>(TheSession().UniqueID);
          d.Color = TheSession().ColorIdx;
        });

    TheNetwork().ipx().Send_Global_Message(
        base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
        nullptr);

    if (TheSession().IsBridge) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
          &TheSession().BridgeNet);
    }
  }

} /* end of Send_Join_Queries */

/***********************************************************************************************
 * Get_Join_Responses -- sends queries for the Join Dialog
 **
 *                                                                         						  *
 * This routine polls the Global Channel to see if there are any incoming
 *packets;				  * if so, it processes them.  This
 *routine can change the state of the Join Dialog, or			  * the
 *contents of the list boxes, based on what the packet is.
 **
 *                                                                         						  *
 * The list boxes are passed in as pointers; they can't be made globals,
 * because they			  * can't be constructed, because they
 * require shape pointers to the arrow buttons, and			  * the
 * mix files won't have been initialized when the global variables'
 * constructors are * called.
 **
 *                                                                         						  *
 * This routine sets the globals
 ** Session.House					(from NET_CONFIRM_JOIN)
 ** Session.ColorIdx				(from NET_CONFIRM_JOIN)
 ** Session.Options.Bases		(from NET_GAME_OPTIONS)
 ** Session.Options.Tiberium	(from NET_GAME_OPTIONS)
 ** Session.Options.Goodies		(from NET_GAME_OPTIONS)
 ** Session.Options.Ghosts		(from NET_GAME_OPTIONS)
 ** ScenarioIdx				(from NET_GAME_OPTIONS; -1 =
 * scenario not found)						  *
 *                                                                         						  *
 * INPUT: * joinstate		current state of Join Dialog
 ** gamelist			list box containing game names
 ** playerlist		list box containing player names for the
 *currently-selected game			  * join_index		index of
 *the game we've joined or are asking to join
 ** my_name			name of local system
 ** why				ptr: filled in with reason for rejection
 * from a game							  *
 *                                                                         						  *
 * OUTPUT: * Event that occurred
 **
 *                                                                         						  *
 * WARNINGS: * none.
 **
 *                                                                         						  *
 * HISTORY: * 02/14/1995 BR : Created. * 04/15/1995 BRR : Created. *
 *=============================================================================================*/
static JoinEventType Get_Join_Responses(JoinStateType* joinstate,
                                        game::ListBox* gamelist,
                                        ColorListClass* playerlist,
                                        int join_index, const char* my_name,
                                        RejectType* why) {
  char item[kGameListItemSize];  // general-purpose string
  int i = 0;
  int found = 0;
  JoinEventType retcode = EV_NONE;

  //------------------------------------------------------------------------
  //	If there is no incoming packet, just return
  //------------------------------------------------------------------------
  const int rc = TheNetwork().ipx().Get_Global_Message(
      base::ObjectBytes(TheSession().GPacket), &TheSession().GPacketlen,
      &TheSession().GAddress, &TheSession().GProductID);
  if (!rc ||
      TheSession().GProductID != IPXGlobalConnClass::kCommandAndConquer0) {
    return EV_NONE;
  }

  //------------------------------------------------------------------------
  //	If we're joined in a game, handle the packet in a standard way;
  // otherwise, 	don't answer standard queries.
  //------------------------------------------------------------------------
  if (*joinstate == JOIN_CONFIRMED &&
      Process_Global_Packet(&TheSession().GPacket, &TheSession().GAddress)) {
    return EV_NONE;
  }

  //------------------------------------------------------------------------
  //	NET_ANSWER_GAME:  Another system is answering our GAME query, so add
  // that 	system to our list box if it's new.
  //------------------------------------------------------------------------
  if (TheSession().GPacket.Command == NET_ANSWER_GAME) {
    //.....................................................................
    //	See if this name is unique
    //.....................................................................
    retcode = EV_NONE;
    found = 0;
    for (i = 1; i < TheSession().Games.Count(); i++) {
      if (std::string_view(TheSession().Games.at(i)->Name) ==
          TheSession().GPacket.Name) {
        found = 1;

        //...............................................................
        //	If name was found, update the node's time stamp & IsOpen flag.
        //...............................................................
        TheSession().Games.at(i)->LastTime = engine::platform::SystemTicks();
        if (TheSession().Games.at(i)->IsOpen !=
            TheSession()
                .GPacket.data<GlobalPacketType::GameInfoData>()
                .IsOpen) {
          gamelist->SetItem(
              i, base::FormatRuntime(
                     TextString(
                         TheSession()
                                 .GPacket.data<GlobalPacketType::GameInfoData>()
                                 .IsOpen
                             ? TXT_THATGUYS_GAME
                             : TXT_THATGUYS_GAME_BRACKET),
                     TheSession().GPacket.Name));
          TheSession().Games.at(i)->IsOpen =
              TheSession()
                  .GPacket.data<GlobalPacketType::GameInfoData>()
                  .IsOpen;
          gamelist->FlagToRedraw();

          //............................................................
          //	If this game has gone from closed to open, copy the
          // responder's address into our Game slot, since the guy
          // responding to this must be game owner.
          //............................................................
          if (TheSession().Games.at(i)->IsOpen) {
            TheSession().Games.at(i)->Address = TheSession().GAddress;
          }

          //............................................................
          // If we're in chat mode, print a message that the state of
          // this game has changed.
          //............................................................
          if (*joinstate < JOIN_CONFIRMED) {
            std::string message;
            if (TheSession().Games.at(i)->IsOpen) {
              message = base::FormatRuntime(
                  TextString(TXT_S_FORMED_NEW_GAME),
                  TheSession().Games.at(TheSession().Games.Count() - 1)->Name);
              PlaySoundEffect(VOC_GAME_FORMING);
            } else {
              message = base::FormatRuntime(
                  TextString(TXT_GAME_NOW_IN_PROGRESS),
                  TheSession().Games.at(TheSession().Games.Count() - 1)->Name);
              PlaySoundEffect(VOC_GAME_CLOSED);
            }
            TheSession().Messages.Add_Message(nullptr, 0, message.c_str(),
                                              PCOLOR_BROWN, kTextFont,
                                              kTextFlags, 1200);
            retcode = EV_NEW_GAME;
          }
        }
        break;
      }
    }

    //.....................................................................
    //	name not found (or addresses are different); add it to 'Games'
    //.....................................................................
    if (found == 0) {
      //..................................................................
      //	Create a new node structure, fill it in, add it to 'Games'
      //..................................................................
      auto* const who = TheSession().Games.Add(std::make_unique<GameNode>());
      base::SafeCopy(who->Name, TheSession().GPacket.Name);
      who->Address = TheSession().GAddress;
      who->IsOpen =
          TheSession().GPacket.data<GlobalPacketType::GameInfoData>().IsOpen;
      who->LastTime = engine::platform::SystemTicks();

      //..................................................................
      //	Create a string for "xxx's Game", leaving room for brackets
      // around 	the string if it's a closed game
      //..................................................................
      gamelist->AddItem(
          base::FormatRuntime(
              TextString(TheSession()
                                 .GPacket.data<GlobalPacketType::GameInfoData>()
                                 .IsOpen
                             ? TXT_THATGUYS_GAME
                             : TXT_THATGUYS_GAME_BRACKET),
              TheSession().GPacket.Name)
              .c_str());

      //..................................................................
      // If this player's in the Chat vector, remove him from there
      //..................................................................
      for (i = 1; i < TheSession().Chat.Count(); i++) {
        if (TheSession().Chat.at(i)->Address == TheSession().GAddress) {
          TheSession().Chat.Delete(i);
          break;
        }
      }

      //..................................................................
      // If this game is open, display a message stating that it's
      // now available.
      //..................................................................
      if (TheSession().GPacket.data<GlobalPacketType::GameInfoData>().IsOpen &&
          *joinstate < JOIN_CONFIRMED) {
        const std::string message = base::FormatRuntime(
            TextString(TXT_S_FORMED_NEW_GAME), TheSession().GPacket.Name);
        TheSession().Messages.Add_Message(nullptr, 0, message.c_str(),
                                          PCOLOR_BROWN, kTextFont, kTextFlags,
                                          1200);
        PlaySoundEffect(VOC_GAME_FORMING);
      }

      retcode = EV_NEW_GAME;
    }
  } else if (TheSession().GPacket.Command == NET_ANSWER_PLAYER) {
    //------------------------------------------------------------------------
    //	NET_ANSWER_PLAYER: Another system is answering our PLAYER query, so add
    // it to our player list box & the Player Vector if it's new
    //------------------------------------------------------------------------
    //.....................................................................
    //	See if this name is unique
    //.....................................................................
    retcode = EV_NONE;
    found = 0;
    for (i = 0; i < TheSession().Players.Count(); i++) {
      //..................................................................
      //	If the address is already present, re-copy their name, color &
      //	house into the existing entry, in case they've changed it
      // without 	our knowledge; set the 'found' flag so we won't create a
      // new entry.
      //..................................................................
      if (TheSession().Players.at(i)->Address == TheSession().GAddress) {
        base::SafeCopy(TheSession().Players.at(i)->Name,
                       TheSession().GPacket.Name);
        TheSession().Players.at(i)->House =
            TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().House;
        TheSession().Players.at(i)->Color =
            TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().Color;

        base::At(playerlist->Colors, i) = &ThePalettes().color_remaps().at(
            TheSession()
                .GPacket.data<GlobalPacketType::PlayerInfoData>()
                .Color);

        if (base::At(playerlist->Colors, i) ==
            &ThePalettes().color_remaps().at(PCOLOR_DIALOG_BLUE)) {
          base::At(playerlist->Colors, i) =
              &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE);
        }

        found = 1;
        break;
      }
    }

    //.....................................................................
    //	Don't add this player if he's not part of the game that's
    // selected.
    //.....................................................................
    i = gamelist->selected_index();
    if (TheSession().Games.Count() &&
        TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().NameCRC !=
            Compute_Name_CRC(TheSession().Games.at(i)->Name)) {
      found = 1;
    }

    //.....................................................................
    //	Don't add this player if it's myself.  (We must check the name
    // since the address of myself in 'Players' won't be valid.)
    //.....................................................................
    if ((std::string_view(my_name) == TheSession().GPacket.Name)) {
      found = 1;
    }

    //.....................................................................
    //	name not found, or address didn't match; add to player list box
    // & Players Vector
    //.....................................................................
    if (found == 0) {
      //..................................................................
      //	Create & add a node to the Vector
      //..................................................................
      auto* const who =
          TheSession().Players.Add(std::make_unique<PlayerNode>());
      base::SafeCopy(who->Name, TheSession().GPacket.Name);
      who->Address = TheSession().GAddress;
      who->House =
          TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().House;
      who->Color =
          TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().Color;

      //..................................................................
      //	Create & add a string to the list box
      //..................................................................
#ifdef OLDWAY
      if (TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().House ==
          HOUSE_GOOD) {
        absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().GPacket.Name,
                       TextString(TXT_ALLIES));
      } else {
        absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().GPacket.Name,
                       TextString(TXT_SOVIET));
      }
#else   // OLDWAY
      absl::SNPrintF(
          item, sizeof(item), "%s\t%s", TheSession().GPacket.Name,
          TextString(HouseTypeClass::As_Reference(
                         TheSession()
                             .GPacket.data<GlobalPacketType::PlayerInfoData>()
                             .House)
                         .Full_Name()));
#endif  // OLDWAY
      playerlist->Add_Item(
          item, who->Color == PCOLOR_DIALOG_BLUE
                    ? &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE)
                    : &ThePalettes().color_remaps().at(who->Color));

      //..................................................................
      // If this player's in the Chat vector, remove him from there
      //..................................................................
      for (i = 1; i < TheSession().Chat.Count(); i++) {
        if (TheSession().Chat.at(i)->Address == TheSession().GAddress) {
          TheSession().Chat.Delete(i);
          break;
        }
      }

      //..................................................................
      // If this player has joined our game, play a special sound.
      //..................................................................
      if (*joinstate >= JOIN_CONFIRMED) {
        PlaySoundEffect(VOC_PLAYER_JOINED);
      }

      retcode = EV_NEW_PLAYER;
    }
  } else if (TheSession().GPacket.Command == NET_CONFIRM_JOIN) {
    //------------------------------------------------------------------------
    //	NET_CONFIRM_JOIN: The game owner has confirmed our JOIN query; mark us
    // as being confirmed, and start answering queries from other systems
    //------------------------------------------------------------------------
    if (*joinstate != JOIN_CONFIRMED) {
      base::SafeCopy(TheSession().GameName, TheSession().GPacket.Name);
      TheSession().House =
          TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().House;
      TheSession().ColorIdx =
          TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().Color;

      *joinstate = JOIN_CONFIRMED;
      retcode = EV_STATE_CHANGE;
    }
  } else if (TheSession().GPacket.Command == NET_REJECT_JOIN) {
    //------------------------------------------------------------------------
    //	NET_REJECT_JOIN: The game owner has turned down our JOIN query; restore
    //	the dialog state to its first pop-up state.
    //------------------------------------------------------------------------
    //.....................................................................
    // If we're confirmed in a game, broadcast a sign-off to tell all other
    // systems that I'm no longer a part of any game; this way, I'll be
    // properly removed from their dialogs.
    //.....................................................................
    if (*joinstate == JOIN_CONFIRMED) {
      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));
      TheSession().GPacket.Command = NET_SIGN_OFF;
      base::SafeCopy(TheSession().GPacket.Name, my_name);

      for (i = 1; i < TheSession().Players.Count(); i++) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            1, &TheSession().Players.at(i)->Address);
        TheNetwork().ipx().Service();
      }

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 0,
          nullptr);
      if (TheSession().IsBridge) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            0, &TheSession().BridgeNet);
      }

      while (TheNetwork().ipx().Global_Num_Send() > 0 &&
             TheNetwork().ipx().Service() != 0) {
      }

      TheSession().GameName[0] = 0;

      //..................................................................
      // remove myself from the player list
      //..................................................................
      playerlist->RemoveItem(0);
      playerlist->FlagToRedraw();

      TheSession().Players.Delete(0);

      *joinstate = JOIN_REJECTED;
      *why = REJECT_BY_OWNER;
      retcode = EV_STATE_CHANGE;
    } else if (*joinstate == JOIN_WAIT_CONFIRM) {
      //.....................................................................
      // If we're waiting for confirmation & got rejected, tell the user why
      //.....................................................................
      *why = static_cast<RejectType>(
          TheSession().GPacket.data<GlobalPacketType::RejectData>().Why);
      *joinstate = JOIN_REJECTED;
      retcode = EV_STATE_CHANGE;
    }
  } else if (TheSession().GPacket.Command == NET_GAME_OPTIONS) {
    //------------------------------------------------------------------------
    //	NET_GAME_OPTIONS: The game owner has changed the game options & is
    // sending us the new values.
    //------------------------------------------------------------------------
    if (*joinstate == JOIN_CONFIRMED || *joinstate == JOIN_WAIT_CONFIRM) {
      TheSession().Options.Credits =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .Credits;
      TheSession().Options.Bases =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .IsBases;
      TheSession().Options.Tiberium =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .IsTiberium;
      TheSession().Options.Goodies =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .IsGoodies;
      //			Session.Options.Ghosts =
      // Session.GPacket.ScenarioInfo.IsGhosties;
      TheSession().Options.AIPlayers =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .AIPlayers;
      TheWorld().build_level() =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .BuildLevel;
      TheSession().Options.UnitCount =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .UnitCount;
      TheWorld().seed() =
          TheSession().GPacket.data<GlobalPacketType::ScenarioInfoData>().Seed;
      TheSpecialFlags() =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .Special;
      TheOptions().GameSpeed =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .GameSpeed;

      //	Guest receives game version number from host.
      //	Added to the transmitted version number is a bit indicating
      // presence of Aftermath expansion.
      const uint32_t lVersion =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .Version &
          ~0x80000000;  //	Actual version number.
      TheSession().CommProtocol = VersionClass::Version_Protocol(lVersion);
      TheSession().IsAftermath =
          (TheSession()
               .GPacket.data<GlobalPacketType::ScenarioInfoData>()
               .Version &
           0x80000000) != 0;
      //			if( bAftermathMultiplayer )
      //				debugprint( "Guest hears host say 'This
      // is an
      // Aftermath game'\n" ); 			else
      // debugprint( "Guest hears host say 'This is NOT an Aftermath game'\n"
      // );

      if (TheSession().Options.Tiberium) {
        TheSpecialFlags().ore_grows = 1;
        TheRules().IsTGrowth = true;
        TheSpecialFlags().ore_spreads = 1;
        TheRules().IsTSpread = true;
      } else {
        TheSpecialFlags().ore_grows = 0;
        TheRules().IsTGrowth = false;
        TheSpecialFlags().ore_spreads = 0;
        TheRules().IsTSpread = false;
      }

      /*...............................................................
      Copy the information about the scenario that the host wants to
      play so ee can request this scenario from the host if we don't
      have it locally.
      ...............................................................*/
      base::SafeCopy(TheSession().Options.ScenarioDescription,
                     TheSession()
                         .GPacket.data<GlobalPacketType::ScenarioInfoData>()
                         .Scenario);
      base::SafeCopy(TheSession().ScenarioFileName,
                     TheSession()
                         .GPacket.data<GlobalPacketType::ScenarioInfoData>()
                         .ShortFileName);
      base::SafeCopy(TheSession().ScenarioDigest,
                     TheSession()
                         .GPacket.data<GlobalPacketType::ScenarioInfoData>()
                         .FileDigest);
      TheSession().ScenarioIsOfficial =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .OfficialScenario;
      TheSession().ScenarioFileLength =
          TheSession()
              .GPacket.data<GlobalPacketType::ScenarioInfoData>()
              .FileLength;

      retcode = EV_GAME_OPTIONS;
    }
  } else if (TheSession().GPacket.Command == NET_SIGN_OFF) {
    //------------------------------------------------------------------------
    //	NET_SIGN_OFF: Another system is signing off: search for that system in
    //	both the game list & player list, & remove it if found
    //------------------------------------------------------------------------
    //.....................................................................
    //	Remove this name from the list of games
    //.....................................................................
    for (i = 1; i < TheSession().Games.Count(); i++) {
      if (std::string_view(TheSession().Games.at(i)->Name) ==
              TheSession().GPacket.Name &&
          TheSession().Games.at(i)->Address == TheSession().GAddress) {
        //...............................................................
        //	If the system signing off is the currently-selected list
        //	item, clear the player list since that game is no longer
        //	forming.
        //...............................................................
        if (i == gamelist->selected_index()) {
          Clear_Listbox(playerlist);
          TheSession().Players.Clear();
        }

        //...............................................................
        //	If the system signing off was the owner of our game, mark
        //	ourselves as rejected
        //...............................................................
        if (*joinstate > JOIN_NOTHING && i == join_index) {
          *joinstate = JOIN_REJECTED;
          retcode = EV_STATE_CHANGE;
          *why = REJECT_DISBANDED;
        }

        //...............................................................
        //	Set my return code
        //...............................................................
        if (retcode == EV_NONE) {
          if (i <= gamelist->selected_index()) {
            retcode = EV_GAME_SIGNOFF;
          } else {
            retcode = EV_PLAYER_SIGNOFF;
          }
        }

        //...............................................................
        //	Remove game name from game list
        //...............................................................
        TheSession().Games.Delete(i);
        gamelist->RemoveItem(i);
        gamelist->FlagToRedraw();
      }
    }

    //.....................................................................
    //	Remove this name from the list of players
    //.....................................................................
    for (i = 0; i < TheSession().Players.Count(); i++) {
      //..................................................................
      //	Name found; remove it
      //..................................................................
      if (TheSession().Players.at(i)->Address == TheSession().GAddress) {
        playerlist->RemoveItem(i);

        TheSession().Players.Delete(i);

        playerlist->FlagToRedraw();

        //...............................................................
        // If this player has left our game, play a special sound.
        //...............................................................
        if (*joinstate >= JOIN_CONFIRMED) {
          PlaySoundEffect(VOC_PLAYER_LEFT);
        }

        if (retcode == EV_NONE) {
          retcode = EV_PLAYER_SIGNOFF;
        }
      }
    }

    //.....................................................................
    //	Remove this name from the chat list
    //.....................................................................
    for (i = 1; i < TheSession().Chat.Count(); i++) {
      //..................................................................
      //	Name found; remove it
      //..................................................................
      if (TheSession().Chat.at(i)->Address == TheSession().GAddress) {
        TheSession().Chat.Delete(i);

        if (retcode == EV_NONE) {
          retcode = EV_PLAYER_SIGNOFF;
        }
      }
    }
  } else if (TheSession().GPacket.Command == NET_GO) {
    //------------------------------------------------------------------------
    //	NET_GO: The game's owner is signalling us to start playing.
    //------------------------------------------------------------------------
    if (*joinstate == JOIN_CONFIRMED) {
      TheSession().MaxAhead =
          TheSession()
              .GPacket.data<GlobalPacketType::ResponseTimeData>()
              .OneWay;
      *joinstate = JOIN_GAME_START;
      retcode = EV_STATE_CHANGE;
      TheSession().HostAddress = TheSession().GAddress;
    }
  } else if (TheSession().GPacket.Command == NET_LOADGAME) {
    //------------------------------------------------------------------------
    //	NET_LOADGAME: The game's owner is signalling us to start playing.
    //------------------------------------------------------------------------
    if (*joinstate == JOIN_CONFIRMED) {
      TheSession().MaxAhead =
          TheSession()
              .GPacket.data<GlobalPacketType::ResponseTimeData>()
              .OneWay;
      *joinstate = JOIN_GAME_START_LOAD;
      retcode = EV_STATE_CHANGE;
    }
  } else if (TheSession().GPacket.Command == NET_CHAT_ANNOUNCE) {
    //------------------------------------------------------------------------
    // NET_CHAT_ANNOUNCE: Someone is ready to chat; add them to our list, if
    // they aren't already on it, and it's not myself.
    //------------------------------------------------------------------------
    found = 0;
    //.....................................................................
    // If this packet is from myself, don't add it to the list
    //.....................................................................
    if (std::cmp_equal(
            TheSession().GPacket.data<GlobalPacketType::ChatData>().ID,
            TheSession().UniqueID)) {
      found = 1;
    }
    //.....................................................................
    // Otherwise, see if we already have this address stored in our list
    // If so, update that node's time values & name (in case the user
    // changed it), and return.
    //.....................................................................
    else {
      for (i = 0; i < TheSession().Chat.Count(); i++) {
        if (TheSession().Chat.at(i)->Address == TheSession().GAddress) {
          base::SafeCopy(TheSession().Chat.at(i)->Name,
                         TheSession().GPacket.Name);
          TheSession().Chat.at(i)->LastTime = engine::platform::SystemTicks();
          TheSession().Chat.at(i)->LastChance = 0;
          TheSession().Chat.at(i)->Color =
              TheSession().GPacket.data<GlobalPacketType::ChatData>().Color;
          found = 1;
          break;
        }
      }
    }
    //.....................................................................
    // Add a new node to the list
    //.....................................................................
    if (!found) {
      auto* const who = TheSession().Chat.Add(std::make_unique<ChatNode>());
      base::SafeCopy(who->Name, TheSession().GPacket.Name);
      who->Address = TheSession().GAddress;
      who->LastTime = engine::platform::SystemTicks();
      who->LastChance = 0;
      who->Color =
          TheSession().GPacket.data<GlobalPacketType::ChatData>().Color;
    }
  } else if (TheSession().GPacket.Command == NET_CHAT_REQUEST) {
    //------------------------------------------------------------------------
    // NET_CHAT_REQUEST: Someone is requesting a CHAT_ANNOUNCE from us; send
    // one to him directly.
    //------------------------------------------------------------------------
    if (*joinstate != JOIN_WAIT_CONFIRM && *joinstate != JOIN_CONFIRMED) {
      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));

      TheSession().GPacket.Command = NET_CHAT_ANNOUNCE;
      base::SafeCopy(TheSession().GPacket.Name, my_name);
      TheSession().GPacket.UpdateData<GlobalPacketType::ChatData>(
          [&](GlobalPacketType::ChatData& d) {
            d.ID = static_cast<uint32_t>(TheSession().UniqueID);
            d.Color = TheSession().ColorIdx;
          });

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
          &TheSession().GAddress);

      TheNetwork().ipx().Service();
    }
  } else if (TheSession().GPacket.Command == NET_MESSAGE) {
    //------------------------------------------------------------------------
    // NET_MESSAGE: Someone is sending us a message
    //------------------------------------------------------------------------
    //.....................................................................
    // If we're in a game, the sender must be in our game.
    //.....................................................................
    if (*joinstate == JOIN_CONFIRMED) {
      if (TheSession().GPacket.data<GlobalPacketType::MessageData>().NameCRC ==
          Compute_Name_CRC(TheSession().GameName)) {
        TheSession().Messages.Add_Message(
            TheSession().GPacket.Name,
            static_cast<int>(
                TheSession().GPacket.data<GlobalPacketType::MessageData>()
                            .Color == PCOLOR_DIALOG_BLUE
                    ? PCOLOR_REALLY_BLUE
                    : TheSession()
                          .GPacket.data<GlobalPacketType::MessageData>()
                          .Color),
            TheSession().GPacket.data<GlobalPacketType::MessageData>().Buf,
            TheSession().GPacket.data<GlobalPacketType::MessageData>().Color ==
                    PCOLOR_DIALOG_BLUE
                ? PCOLOR_REALLY_BLUE
                : TheSession()
                      .GPacket.data<GlobalPacketType::MessageData>()
                      .Color,
            kTextFont, kTextFlags, -1);
      }
    }
    //.....................................................................
    // Otherwise, we're in the chat room; display any old message.
    //.....................................................................
    else {
      TheSession().Messages.Add_Message(
          TheSession().GPacket.Name,
          static_cast<int>(
              TheSession().GPacket.data<GlobalPacketType::MessageData>().Color),
          TheSession().GPacket.data<GlobalPacketType::MessageData>().Buf,
          TheSession().GPacket.data<GlobalPacketType::MessageData>().Color ==
                  PCOLOR_DIALOG_BLUE
              ? PCOLOR_REALLY_BLUE
              : TheSession()
                    .GPacket.data<GlobalPacketType::MessageData>()
                    .Color,
          kTextFont, kTextFlags, -1);
    }

    retcode = EV_MESSAGE;
  }

  //------------------------------------------------------------------------
  //	Default case: nothing happened.  (This case will be hit every time I
  //	receive my own NET_QUERY_GAME or NET_QUERY_PLAYER packets.)  It also
  // covers NET_PING: someone pinging me to get a response time measure (will
  // only happen after I've joined a game); the IPX Manager will handle
  // sending an ACK, and updating the response time measurements.
  //------------------------------------------------------------------------
  else {
    retcode = EV_NONE;
  }

  return retcode;

} /* end of Get_Join_Responses */

/***********************************************************************************************
 * Net_New_Dialog -- lets user start a new game *
 *                                                                                             *
 * This dialog shows a list of who's requesting to join this game, and lets *
 * the game initiator selectively approve each user. *
 *                                                                                             *
 * The 'Players' vector matches one-for-one the contents of the list box.  The
 *local system	  * is always listed first; the IPX Address of the local
 * system will NOT be valid in the		  * Players vector.  The Games &
 * Players vectors should be left filled in even after this		  *
 * routine is exited; their contents are used to form connections to the other
 * players,
 ** after the scenario has been loaded.
 **
 *                                                                                             *
 * INPUT: * none. *
 *                                                                                             *
 * OUTPUT: * true = success, false = cancel *
 *                                                                                             *
 * WARNINGS: * Session.GameName must contain this player's name. *
 *                                                                                             *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
static int Net_New_Dialog() {
  static constexpr int kNumMessages = 10;

  PixelView& view = TheScreen().visible_view();

  //------------------------------------------------------------------------
  //	Dialog & button dimensions
  //------------------------------------------------------------------------
  const int d_dialog_w = 640;                             // dialog width
  const int d_dialog_h = 400;                             // dialog height
  const int d_dialog_x = (640 - d_dialog_w) / 2;          // dialog x-coord
  const int d_dialog_y = (400 - d_dialog_h) / 2;          // centered y-coord
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // center x-coord

  const int d_txt6_h = 12 + 1;  // ht of 6-pt text
  const int d_margin1 = 10;     // margin width/height
  const int d_margin2 = 4;      // margin width/height

  // BG	int d_playerlist_w = 118*2;
  const int d_playerlist_w = 248;
  const int d_playerlist_h = (6 * d_txt6_h) + 6;  // 6 rows high
  const int d_playerlist_x = d_dialog_x + d_margin1 + d_margin1 + 10;
  const int d_playerlist_y = d_dialog_y + d_margin1 + d_txt6_h + 6;

  const int d_scenariolist_w = 324;
  const int d_scenariolist_h = (6 * d_txt6_h) + 6;  // 6 rows high
  const int d_scenariolist_x =
      d_dialog_x + d_dialog_w - d_margin1 - d_margin1 - d_scenariolist_w - 10;
  const int d_scenariolist_y = d_playerlist_y;

  const int d_reject_w = 110;
  const int d_reject_h = 18;
  const int d_reject_x =
      d_playerlist_x + (d_playerlist_w / 2) - (d_reject_w / 2);
  const int d_reject_y = d_playerlist_y + d_playerlist_h + d_margin2;

  const int d_count_w = 50;
  const int d_count_h = d_txt6_h;
  const int d_count_x = d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  const int d_count_y = d_reject_y + d_reject_h /*KO+ d_margin2*/;

  const int d_level_w = 50;
  const int d_level_h = d_txt6_h;
  const int d_level_x = d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  const int d_level_y = d_count_y + d_count_h;

  const int d_credits_w = 50;
  const int d_credits_h = d_txt6_h;
  const int d_credits_x =
      d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  const int d_credits_y = d_level_y + d_level_h;

  const int d_aiplayers_w = 50;
  const int d_aiplayers_h = d_txt6_h;
  const int d_aiplayers_x =
      d_playerlist_x + (d_playerlist_w / 2) + 40;  // (fudged)
  const int d_aiplayers_y = d_credits_y + d_credits_h;

  const int d_options_w = 212;
  const int d_options_h = ((5 * 6) + 4) * 2;
  const int d_options_x =
      d_scenariolist_x + ((d_scenariolist_w - d_options_w) / 2);
  const int d_options_y = d_scenariolist_y + d_scenariolist_h + d_margin1;

  const int d_message_w = d_dialog_w - (d_margin1 * 2) - 40;
  const int d_message_h = (kNumMessages * d_txt6_h) + 6;  // 10 rows high
  const int d_message_x = d_dialog_x + d_margin1 + 20;
  const int d_message_y = d_dialog_y + d_dialog_h - (54 + d_message_h);
  //	int d_message_y = d_options_y + d_options_h + d_margin1;

  const int d_send_w = d_dialog_w - (d_margin1 * 2) - 40;
  const int d_send_h = 18;
  const int d_send_x = d_dialog_x + d_margin1 + 20;
  const int d_send_y = d_message_y + d_message_h;

  const int d_ok_w = 100;
  const int d_ok_h = 18;
  const int d_ok_x = d_dialog_x + (d_dialog_w / 6) - (d_ok_w / 2);
  const int d_ok_y = d_dialog_y + d_dialog_h - d_ok_h - d_margin1 - 6;

  const int d_cancel_w = 100;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  const int d_cancel_y = d_dialog_y + d_dialog_h - d_cancel_h - d_margin1 - 6;

  const int d_load_w = 100;
  const int d_load_h = 18;
  const int d_load_x = d_dialog_x + (d_dialog_w * 5 / 6) - (d_load_w / 2);
  const int d_load_y = d_dialog_y + d_dialog_h - d_load_h - d_margin1 - 6;

  //------------------------------------------------------------------------
  //	Button Enumerations
  //------------------------------------------------------------------------
  constexpr int kButtonPlayerlist = 100;
  constexpr int kButtonScenariolist = 101;
  constexpr int kButtonReject = 102;
  constexpr int kButtonCount = 103;
  constexpr int kButtonLevel = 104;
  constexpr int kButtonCredits = 105;
  constexpr int kButtonAiplayers = 106;
  constexpr int kButtonOptions = 107;
  constexpr int kButtonOk = 108;
  constexpr int kButtonLoad = 109;
  constexpr int kButtonCancel = 110;

  //------------------------------------------------------------------------
  //	Redraw values: in order from "top" to "bottom" layer of the dialog
  //------------------------------------------------------------------------
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_PARMS = 1,
    REDRAW_MESSAGE = 2,
    REDRAW_BUTTONS = 3,
    REDRAW_BACKGROUND = 4,
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  //------------------------------------------------------------------------
  //	Dialog variables
  //------------------------------------------------------------------------
  RedrawType display = REDRAW_ALL;  // redraw level
  bool process = true;              // process while true
  engine::window::KeyNumber input = KN_NONE;

  int64_t ok_timer = 0;  // for timing OK button
  int index = 0;         // index for rejecting a player
  int rc = 0;
  int i = 0;
  int j = 0;
  char item[kGameListItemSize];
  const int tabs[] = {77 * 2};       // tabs for player list box
  const int optiontabs[] = {8 * 2};  // tabs for option list box

  int64_t ping_timer = 0;  // for sending Ping packets

  ColorUsedArray color_used;  // 1 = color has been used
  char txt[80];
  JoinEventType whahoppa = EV_NONE;  // event generated by received packets
  static int first_time = 1;  // 1 = 1st time this dialog is run
  int load_game = 0;  // 1 = load a saved game
  RemapControlType* scheme = Get_Color_Scheme();

  //------------------------------------------------------------------------
  // Buttons
  //------------------------------------------------------------------------

  ColorListClass playerlist(kUiSkin, kButtonPlayerlist,
                            base::Rect{d_playerlist_x, d_playerlist_y,
                                       d_playerlist_w, d_playerlist_h},
                            kTextFont, kTextFlags,
                            MixArchive::RetrieveData("BTN-UP.SHP"),
                            MixArchive::RetrieveData("BTN-DN.SHP"));
  game::ListBox scenariolist(kUiSkin, kButtonScenariolist,
                             base::Rect{d_scenariolist_x, d_scenariolist_y,
                                        d_scenariolist_w, d_scenariolist_h},
                             kTextFont, kTextFlags,
                             MixArchive::RetrieveData("BTN-UP.SHP"),
                             MixArchive::RetrieveData("BTN-DN.SHP"));
  game::TextButton rejectbtn(kUiSkin, kButtonReject, TXT_REJECT, kButtonFont,
                             kButtonFlags, base::Point{d_reject_x, d_reject_y});
  game::Gauge countgauge(
      kUiSkin, kButtonCount,
      base::Rect{d_count_x, d_count_y, d_count_w, d_count_h});
  game::Gauge levelgauge(
      kUiSkin, kButtonLevel,
      base::Rect{d_level_x, d_level_y, d_level_w, d_level_h});
  game::Gauge creditsgauge(
      kUiSkin, kButtonCredits,
      base::Rect{d_credits_x, d_credits_y, d_credits_w, d_credits_h});
  game::Gauge aiplayersgauge(
      kUiSkin, kButtonAiplayers,
      base::Rect{d_aiplayers_x, d_aiplayers_y, d_aiplayers_w, d_aiplayers_h});
  CheckListClass optionlist(
      kUiSkin, kButtonOptions,
      base::Rect{d_options_x, d_options_y, d_options_w, d_options_h}, kTextFont,
      kTextFlags, MixArchive::RetrieveData("BTN-UP.SHP"),
      MixArchive::RetrieveData("BTN-DN.SHP"));
  game::TextButton okbtn(kUiSkin, kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
                         base::Point{d_ok_x, d_ok_y}, 120);
  game::TextButton loadbtn(kUiSkin, kButtonLoad, TXT_LOAD_BUTTON, kButtonFont,
                           kButtonFlags, base::Point{d_load_x, d_load_y}, 120);
  game::TextButton cancelbtn(kUiSkin, kButtonCancel, TXT_CANCEL, kButtonFont,
                             kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                             120);

  StaticButtonClass staticunit(
      0, "    ", kTextFont, kTextFlags,
      base::Point{d_count_x + d_count_w + 4, d_count_y});
  StaticButtonClass staticlevel(
      0, "    ", kTextFont, kTextFlags,
      base::Point{d_level_x + d_level_w + 4, d_level_y});
  StaticButtonClass staticcredits(
      0, "         ", kTextFont, kTextFlags,
      base::Point{d_credits_x + d_credits_w + 4, d_credits_y});
  StaticButtonClass staticaiplayers(
      0, "   ", kTextFont, kTextFlags,
      base::Point{d_aiplayers_x + d_aiplayers_w + 4, d_aiplayers_y});

  //------------------------------------------------------------------------
  //	Build the button list
  //------------------------------------------------------------------------
  game::GadgetList commands;
  commands.Add(playerlist);  // button list
  commands.Add(scenariolist);
  commands.Add(rejectbtn);
  commands.Add(staticunit);
  commands.Add(staticlevel);
  commands.Add(staticcredits);
  commands.Add(staticaiplayers);
  commands.Add(countgauge);
  commands.Add(creditsgauge);
  commands.Add(aiplayersgauge);
  commands.Add(levelgauge);
  commands.Add(optionlist);
  commands.Add(okbtn);
  commands.Add(cancelbtn);
  if (GameFileExists("SAVEGAME.NET")) {
    // loadbtn.AppendTo(*commands);
  } else {
    cancelbtn.SetPosition(base::Point{loadbtn.x(), cancelbtn.y()});
  }
  playerlist.set_tabs(tabs);

  //------------------------------------------------------------------------
  //	Init dialog values, only the first time through
  //------------------------------------------------------------------------
  TheSpecialFlags().capture_the_flag = TheRules().IsMPCaptureTheFlag;
  if (first_time) {
    TheSession().Options.Credits =
        TheRules().MPDefaultMoney;  // init credits & credit buffer
    TheSession().Options.Bases =
        TheRules().IsMPBasesOn;  // init scenario parameters
    TheSession().Options.Tiberium = TheRules().IsMPTiberiumGrow;
    TheSession().Options.Goodies = TheRules().IsMPCrates;
    TheSession().Options.AIPlayers = 0;
    TheSession().Options.UnitCount =
        (base::At(SessionClass::CountMax, TheSession().Options.Bases) +
         base::At(SessionClass::CountMin, TheSession().Options.Bases)) /
        2;
    first_time = 0;
  }

  //------------------------------------------------------------------------
  //	Init button states
  //------------------------------------------------------------------------
  optionlist.set_tabs(optiontabs);
  optionlist.Set_Read_Only(false);

  optionlist.AddItem(TextString(TXT_BASES));
  optionlist.AddItem(TextString(TXT_ORE_SPREADS));
  optionlist.AddItem(TextString(TXT_CRATES));
  optionlist.AddItem(TextString(TXT_CAPTURE_THE_FLAG));
  optionlist.AddItem(TextString(TXT_SHADOW_REGROWS));

  optionlist.Check_Item(0, TheSession().Options.Bases != 0);
  optionlist.Check_Item(1, TheSession().Options.Tiberium != 0);
  optionlist.Check_Item(2, TheSession().Options.Goodies != 0);
  optionlist.Check_Item(3, TheSpecialFlags().capture_the_flag);
  optionlist.Check_Item(4, TheSpecialFlags().shadow_grows);

  countgauge.SetMaximum(
      base::At(SessionClass::CountMax, TheSession().Options.Bases) -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));
  countgauge.SetValue(
      TheSession().Options.UnitCount -
      base::At(SessionClass::CountMin, TheSession().Options.Bases));

  levelgauge.SetMaximum(MPLAYER_BUILD_LEVEL_MAX - 1);
  levelgauge.SetValue(TheWorld().build_level() - 1);

  creditsgauge.SetMaximum(TheRules().MPMaxMoney);
  creditsgauge.SetValue(TheSession().Options.Credits);

  //------------------------------------------------------------------------
  //	Init other scenario parameters
  //------------------------------------------------------------------------
  TheSpecialFlags().ore_grows =
      static_cast<unsigned>(TheSession().Options.Tiberium);
  TheRules().IsTGrowth = TheSession().Options.Tiberium != 0;
  TheSpecialFlags().ore_spreads =
      static_cast<unsigned>(TheSession().Options.Tiberium);
  TheRules().IsTSpread = TheSession().Options.Tiberium != 0;
  int transmit = 0;  // 1 = re-transmit new game options

  //------------------------------------------------------------------------
  //	Init scenario description list box
  //------------------------------------------------------------------------
  for (i = 0; i < TheSession().Scenarios.Count(); i++) {
    for (j = 0; base::At(EngMisStr, base::ToSize(j)) != nullptr; j++) {
      if (std::string_view(TheSession().Scenarios.at(i)->Description()) ==
          base::At(EngMisStr, base::ToSize(j))) {
        // ajw Added Aftermath installed checks (before, it was
        // assumed). Add mission if it's available to us.
        if ((!IsMissionCounterstrike(
                 TheSession().Scenarios.at(i)->Get_Filename()) ||
             Is_Counterstrike_Installed()) &&
            (!IsMissionAftermath(
                 TheSession().Scenarios.at(i)->Get_Filename()) ||
             Is_Aftermath_Installed())) {
          scenariolist.AddItem(base::At(
              EngMisStr, base::ToSize(config::kIsEnglish ? j : j + 1)));
        }

        break;
      }
    }
    if ((base::At(EngMisStr, base::ToSize(j)) == nullptr) &&
        (!TheSession().Scenarios.at(i)->Get_Official() ||
         ((!IsMissionCounterstrike(
               TheSession().Scenarios.at(i)->Get_Filename()) ||
           Is_Counterstrike_Installed()) &&
          (!IsMissionAftermath(TheSession().Scenarios.at(i)->Get_Filename()) ||
           Is_Aftermath_Installed()))))
    // ajw Added Aftermath installed checks (before, it was
    // assumed). Added officialness check. Add mission if
    // it's available to us.
    {
      scenariolist.AddItem(TheSession().Scenarios.at(i)->Description());
    }
  }

  TheSession().Options.ScenarioIndex = 0;  // 1st scenario is selected
  TheSession().IsAftermath = Is_Aftermath_Installed();
  //	debugprint( "Host decides that, initially, bAftermathMultiplayer is
  //%i\n", bAftermathMultiplayer );

  //------------------------------------------------------------------------
  //	Init player color-used flags
  //------------------------------------------------------------------------
  color_used = {};                   // init all colors to available
  color_used.at(TheSession().ColorIdx) = 1;  // set my color to used
  playerlist.Set_Selected_Style(ColorListClass::SELECT_BAR, scheme);

  //------------------------------------------------------------------------
  //	Init random-number generator, & create a seed to be used for all random
  //	numbers from here on out
  //------------------------------------------------------------------------
  TheWorld().seed() = engine::platform::RandomSeed();

  //------------------------------------------------------------------------
  //	Init the message display system
  //------------------------------------------------------------------------
  TheSession().Messages.Init(d_message_x + 2, d_message_y + 2, kNumMessages,
                             MAX_MESSAGE_LENGTH, d_txt6_h, d_send_x + 2,
                             d_send_y + 2, 1, 20, MAX_MESSAGE_LENGTH - 5,
                             d_message_w);
  TheSession().Messages.Add_Edit(
      TheSession().ColorIdx == PCOLOR_DIALOG_BLUE ? PCOLOR_REALLY_BLUE
                                                  : TheSession().ColorIdx,
      kTextFont, kTextFlags, nullptr, '_', d_message_w);

  //------------------------------------------------------------------------
  //	Init the version-clipping system
  //------------------------------------------------------------------------
  TheVersion().Init_Clipping();

  //------------------------------------------------------------------------
  //	Clear the list of players
  //------------------------------------------------------------------------
  TheSession().Players.Clear();

  //------------------------------------------------------------------------
  //	Add myself to the list, and to the Players vector.
  //------------------------------------------------------------------------
#ifdef OLDWAY
  if (TheSession().House == HOUSE_GOOD) {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().Handle,
                   TextString(TXT_ALLIES));
  } else {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().Handle,
                   TextString(TXT_SOVIET));
  }
#else   // OLDWAY
  absl::SNPrintF(
      item, sizeof(item), "%s\t%s", TheSession().Handle,
      TextString(HouseTypeClass::As_Reference(TheSession().House).Full_Name()));
#endif  // OLDWAY
  playerlist.Add_Item(
      item, TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                ? &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE)
                : &ThePalettes().color_remaps().at(TheSession().ColorIdx));

  auto* const who = TheSession().Players.Add(std::make_unique<PlayerNode>());
  base::SafeCopy(who->Name, TheSession().Handle);
  who->House = TheSession().House;
  who->Color = TheSession().ColorIdx;
  Load_Title_Page(true);
  ThePalettes().title_palette().Set();  // GamePalette.Set();

  //
  // Now init the max range of the AI players slider.
  //
  aiplayersgauge.SetMaximum(TheRules().MaxPlayers -
                            static_cast<int>(TheSession().Players.Count()));
  aiplayersgauge.SetValue(TheSession().Options.AIPlayers);

  //------------------------------------------------------------------------
  //	Processing loop
  //------------------------------------------------------------------------
  while (process) {

    //.....................................................................
    //	Refresh display if needed
    //.....................................................................
    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();

      //..................................................................
      //	Redraw backgound & dialog box
      //..................................................................
      if (display >= REDRAW_BACKGROUND) {
        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);

        //...............................................................
        //	Dialog & Field labels
        //...............................................................
        const TextPrinter label(
            view, {scheme, game::kTransparentBlack, kTextFont, kTextFlags});
        const TextPrinter heading = label.With(TPF_CENTER);
        const TextPrinter right_label = label.With(TPF_RIGHT);
        heading.Print(TXT_PLAYERS, {d_playerlist_x + (d_playerlist_w / 2),
                                    d_playerlist_y - d_txt6_h});
        heading.Print(TXT_SCENARIOS, {d_scenariolist_x + (d_scenariolist_w / 2),
                                      d_scenariolist_y - d_txt6_h});
        right_label.Print(TXT_COUNT, {d_count_x - 4, d_count_y});
        right_label.Print(TXT_LEVEL, {d_level_x - 4, d_level_y});
        right_label.Print(TXT_CREDITS_COLON, {d_credits_x - 4, d_credits_y});
        right_label.Print(TXT_AI_PLAYERS_COLON,
                          {d_aiplayers_x - 4, d_aiplayers_y});
      }

      //..................................................................
      //	Redraw buttons
      //..................................................................
      if (display >= REDRAW_BUTTONS) {
        // Rebuild the button list.
        commands.Clear();
        commands.Add(playerlist);
        commands.Add(scenariolist);
        commands.Add(rejectbtn);
        commands.Add(staticunit);
        commands.Add(staticlevel);
        commands.Add(staticcredits);
        commands.Add(staticaiplayers);
        commands.Add(countgauge);
        commands.Add(creditsgauge);
        commands.Add(aiplayersgauge);
        commands.Add(levelgauge);
        commands.Add(optionlist);
        commands.Add(okbtn);
        commands.Add(cancelbtn);
        if (GameFileExists("SAVEGAME.NET")) {
          commands.Add(loadbtn);
        }
        commands.DrawAll(view);
      }

      //..................................................................
      //	Draw the messages:
      //	- Erase an old message first
      //	- If we're in a game, print the game options (if they've been
      //	  received)
      //	- If we've been rejected from a game, print that message
      //..................................................................
      if (display >= REDRAW_MESSAGE) {
        Draw_Box(view, d_message_x, d_message_y, d_message_w, d_message_h,
                 BOXSTYLE_BOX, true);
        Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h, BOXSTYLE_BOX,
                 true);
        TheSession().Messages.Draw(view);
      }

      //..................................................................
      // Update game parameter labels
      //..................................................................
      if (display >= REDRAW_PARMS) {
        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().Options.UnitCount);
        staticunit.Set_Text(txt);
        staticunit.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_count_x +
        // d_count_w + 2*2, d_count_y, scheme, BLACK, kTpfText);

        if (TheWorld().build_level() <= MPLAYER_BUILD_LEVEL_MAX) {
          absl::SNPrintF(txt, sizeof(txt), "%d", TheWorld().build_level());
        } else {
          absl::SNPrintF(txt, sizeof(txt), "**");
        }
        staticlevel.Set_Text(txt);
        staticlevel.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_level_x +
        // d_level_w + 2*2, d_level_y, scheme, BLACK, kTpfText);

        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().Options.Credits);
        staticcredits.Set_Text(txt);
        staticcredits.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_credits_x +
        // d_credits_w + 2*2, d_credits_y, scheme, BLACK, kTpfText);

        absl::SNPrintF(txt, sizeof(txt), "%d", TheSession().Options.AIPlayers);
        staticaiplayers.Set_Text(txt);
        staticaiplayers.DrawIfNeeded(view);
        //				Fancy_Text_Print(txt, d_aiplayers_x +
        // d_aiplayers_w + 2*2, d_aiplayers_y, scheme, BLACK,
        // kTpfText);
      }

      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    //.....................................................................
    //	Get user input
    //.....................................................................
    input = commands.Input(view).key;

    //.....................................................................
    //	Process input
    //.....................................................................
    switch (static_cast<int>(input)) {
      //..................................................................
      //	New Scenario selected.
      //..................................................................
      // All scenarios now allowable as downloads. ajw
      case engine::window::ButtonKey(kButtonScenariolist):
        if (scenariolist.selected_index() !=
            TheSession().Options.ScenarioIndex) {
          TheSession().Options.ScenarioIndex = scenariolist.selected_index();
          transmit = 1;
        }
        break;
      //..................................................................
      //	Reject the currently-selected player (don't allow rejecting
      // myself, 	who will be the first entry in the list)
      //..................................................................
      case engine::window::ButtonKey(kButtonReject):
        index = playerlist.selected_index();

        if (index == 0) {
          TheSession().Messages.Add_Message(
              nullptr, 0, TextString(TXT_CANT_REJECT_SELF), PCOLOR_BROWN,
              kTextFont, kTextFlags, 1200);
          PlaySoundEffect(VOC_SYS_ERROR);
          display = REDRAW_MESSAGE;
          break;
        }
        if (index < 0 || index >= playerlist.Count()) {
          TheSession().Messages.Add_Message(
              nullptr, 0, TextString(TXT_SELECT_PLAYER_REJECT), PCOLOR_BROWN,
              kTextFont, kTextFlags, 1200);
          PlaySoundEffect(VOC_SYS_ERROR);
          display = REDRAW_MESSAGE;
          break;
        }
        base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                        sizeof(TheSession().GPacket));

        TheSession().GPacket.Command = NET_REJECT_JOIN;

        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            1, &TheSession().Players.at(index)->Address);
        break;

      //..................................................................
      //	User adjusts max # units
      //..................................................................
      case engine::window::ButtonKey(kButtonCount):
        TheSession().Options.UnitCount =
            countgauge.value() +
            base::At(SessionClass::CountMin, TheSession().Options.Bases);
        transmit = 1;
        display = REDRAW_PARMS;
        break;

      //..................................................................
      //	User adjusts build level
      //..................................................................
      case engine::window::ButtonKey(kButtonLevel):
        TheWorld().build_level() =
            std::min(levelgauge.value() + 1, MPLAYER_BUILD_LEVEL_MAX);
        transmit = 1;
        display = REDRAW_PARMS;
        break;

      //..................................................................
      //	User edits the credits value; retransmit new game options
      // Round the credits to the nearest 500.
      //..................................................................
      case engine::window::ButtonKey(kButtonCredits):
        TheSession().Options.Credits = creditsgauge.value();
        TheSession().Options.Credits =
            (TheSession().Options.Credits + 250) / 500 * 500;
        transmit = 1;
        display = REDRAW_PARMS;
        break;

      //..................................................................
      //	User adjusts # of AI players
      //..................................................................
      case engine::window::ButtonKey(kButtonAiplayers):
        TheSession().Options.AIPlayers = aiplayersgauge.value();
        if (TheSession().Options.AIPlayers + TheSession().Players.Count() >
            TheRules().MaxPlayers) {  // if it's pegged, max it out
          TheSession().Options.AIPlayers =
              TheRules().MaxPlayers -
              static_cast<int>(TheSession().Players.Count());
          aiplayersgauge.SetValue(TheSession().Options.AIPlayers);
        }
        transmit = 1;
        display = REDRAW_PARMS;
        break;

      //..................................................................
      // Toggle-able options:
      // If 'Bases' gets toggled, we have to change the range of the
      // UnitCount slider.
      // Also, if Tiberium gets toggled, we have to set the flags
      // in SpecialFlags.
      //..................................................................
      case engine::window::ButtonKey(kButtonOptions):
        if ((TheSpecialFlags().capture_the_flag != 0) !=
                optionlist.Is_Checked(3) &&
            !TheSpecialFlags().capture_the_flag) {
          optionlist.Check_Item(0, true);
        }
        if ((TheSession().Options.Bases != 0) != optionlist.Is_Checked(0)) {
          TheSession().Options.Bases = optionlist.Is_Checked(0) ? 1 : 0;
          if (TheSession().Options.Bases) {
            TheSession().Options.UnitCount = static_cast<int>(
                Rescale(static_cast<uint32_t>(TheSession().Options.UnitCount -
                                              SessionClass::CountMin[0]),
                        static_cast<uint32_t>(SessionClass::CountMax[0] -
                                              SessionClass::CountMin[0]),
                        static_cast<uint32_t>(SessionClass::CountMax[1] -
                                              SessionClass::CountMin[1])));
          } else {
            optionlist.Check_Item(3, false);
            TheSession().Options.UnitCount = static_cast<int>(
                Rescale(static_cast<uint32_t>(TheSession().Options.UnitCount -
                                              SessionClass::CountMin[1]),
                        static_cast<uint32_t>(SessionClass::CountMax[1] -
                                              SessionClass::CountMin[1]),
                        static_cast<uint32_t>(SessionClass::CountMax[0] -
                                              SessionClass::CountMin[0])));
          }
          countgauge.SetMaximum(
              base::At(SessionClass::CountMax, TheSession().Options.Bases) -
              base::At(SessionClass::CountMin, TheSession().Options.Bases));
          countgauge.SetValue(
              TheSession().Options.UnitCount -
              base::At(SessionClass::CountMin, TheSession().Options.Bases));
        }
        TheSession().Options.Tiberium = optionlist.Is_Checked(1) ? 1 : 0;
        TheSpecialFlags().ore_grows =
            static_cast<unsigned>(TheSession().Options.Tiberium);
        TheRules().IsTGrowth = TheSession().Options.Tiberium != 0;
        TheSpecialFlags().ore_spreads =
            static_cast<unsigned>(TheSession().Options.Tiberium);
        TheRules().IsTSpread = TheSession().Options.Tiberium != 0;

        TheSession().Options.Goodies = optionlist.Is_Checked(2) ? 1 : 0;
        TheSpecialFlags().capture_the_flag = optionlist.Is_Checked(3);
        TheSpecialFlags().shadow_grows = optionlist.Is_Checked(4);

        transmit = 1;
        display = REDRAW_PARMS;
        break;

      //..................................................................
      //	OK: exit loop with true status
      //..................................................................
      case engine::window::ButtonKey(kButtonLoad):
      case engine::window::ButtonKey(kButtonOk):
        //...............................................................
        //	If a new player has joined in the last second, don't allow
        //	an OK; force a wait longer than 1 second (to give all players
        //	a chance to know about this new guy)
        //...............................................................
        i = std::max<int>(
            static_cast<int>(TheNetwork().ipx().Global_Response_Time()) * 2,
            60);
        while (engine::platform::SystemTicks() - ok_timer < i) {
          TheNetwork().ipx().Service();
        }

        //...............................................................
        //	If there are at least 2 players, go ahead & play; error
        // otherwise
        //...............................................................
        if (TheSession().Players.Count() > 1) {
          //				if (Session.Players.Count() +
          // Session.Options.AIPlayers > 1 ) {
          rc = 1;
          process = false;
        } else {
          TheSession().Messages.Add_Message(
              nullptr, 0, TextString(TXT_ONLY_ONE), PCOLOR_BROWN, kTextFont,
              kTextFlags, 1200);
          PlaySoundEffect(VOC_SYS_ERROR);
          display = REDRAW_MESSAGE;
        }
        if (input == engine::window::ButtonKey(kButtonLoad)) {
          load_game = 1;
        } else {
          load_game = 0;
        }
        break;

      //..................................................................
      //	CANCEL: send a SIGN_OFF, bail out with error code
      //..................................................................
      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                        sizeof(TheSession().GPacket));

        TheSession().GPacket.Command = NET_SIGN_OFF;
        base::SafeCopy(TheSession().GPacket.Name, TheSession().Handle);

        //...............................................................
        //	Broadcast my sign-off over my network
        //...............................................................
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            0, nullptr);
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            0, nullptr);
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

        //...............................................................
        //	Broadcast my sign-off over a bridged network if there is one
        //...............................................................
        if (TheSession().IsBridge) {
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
              0, &TheSession().BridgeNet);
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
              0, &TheSession().BridgeNet);
        }
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }

        //...............................................................
        //	And now, just be absolutely sure, send my sign-off to each
        //	player in my game.  (If there's a bridge between us, the other
        //	player will have specified my address, so he can cross the
        //	bridge; but I may not have specified a bridge address, so the
        //	only way I have of crossing the bridge is to send a packet
        //	directly to him.)
        // Don't send this message to myself.
        //...............................................................
        for (i = 1; i < TheSession().Players.Count(); i++) {
          TheNetwork().ipx().Send_Global_Message(
              base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
              1, &TheSession().Players.at(i)->Address);
          TheNetwork().ipx().Service();
        }
        while (TheNetwork().ipx().Global_Num_Send() > 0 &&
               TheNetwork().ipx().Service() != 0) {
        }
        TheSession().GameName[0] = 0;
        process = false;
        rc = 0;
        break;

      //..................................................................
      //	Default: manage the inter-player messages
      //..................................................................
      default:
        if (TheSession().Messages.Manage()) {
          display = REDRAW_MESSAGE;
        }

        //...............................................................
        //	Re-draw the messages & service keyboard input for any message
        //	being edited.
        //...............................................................
        i = TheSession().Messages.Input(input);

        //...............................................................
        //	If 'Input' returned 1 or 2, it means refresh or redraw the
        // message display.
        //...............................................................
        if (i == 1 || i == 2) {
          game::TheMouse().Hide();
          Draw_Box(view, d_send_x, d_send_y, d_send_w, d_send_h, BOXSTYLE_BOX,
                   true);  // (erase the cursor)
          TheSession().Messages.Draw(view);
          game::TheMouse().Show();
        } else if (i == 3 || i == 4) {
          //...............................................................
          //	If 'input' returned 3, it means send the current message.
          //...............................................................
          base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                          sizeof(TheSession().GPacket));
          TheSession().GPacket.Command = NET_MESSAGE;
          base::SafeCopy(TheSession().GPacket.Name, TheSession().Handle);
          if (i == 3) {
            TheSession().GPacket.UpdateData<GlobalPacketType::MessageData>(
                [&](GlobalPacketType::MessageData& d) {
                  base::SafeCopy(d.Buf, TheSession().Messages.Get_Edit_Buf());
                });
          } else {
            TheSession().GPacket.UpdateData<GlobalPacketType::MessageData>(
                [&](GlobalPacketType::MessageData& d) {
                  base::SafeCopy(d.Buf,
                                 TheSession().Messages.Get_Overflow_Buf());
                });
            TheSession().Messages.Clear_Overflow_Buf();
          }
          TheSession().GPacket.UpdateData<GlobalPacketType::MessageData>(
              [&](GlobalPacketType::MessageData& d) {
                d.Color = TheSession().ColorIdx;
                d.NameCRC = Compute_Name_CRC(TheSession().GameName);
              });

          //............................................................
          //	Send the message to every player in our player list, except
          // myself.
          //............................................................
          for (i = 1; i < TheSession().Players.Count(); i++) {
            TheNetwork().ipx().Send_Global_Message(
                base::ObjectBytes(TheSession().GPacket),
                sizeof(GlobalPacketType), 1,
                &TheSession().Players.at(i)->Address);
            TheNetwork().ipx().Service();
          }

          //............................................................
          //	Add the message to our own list, since we're not in the
          // player list on this dialog.
          // If there's no message with this ID already displayed, just
          // add a new message; if there is one, concatenate it.
          //............................................................
          TheSession().Messages.Add_Message(
              TheSession().GPacket.Name,
              static_cast<int>(
                  TheSession().GPacket.data<GlobalPacketType::MessageData>()
                              .Color == PCOLOR_DIALOG_BLUE
                      ? PCOLOR_REALLY_BLUE
                      : TheSession()
                            .GPacket.data<GlobalPacketType::MessageData>()
                            .Color),
              TheSession().GPacket.data<GlobalPacketType::MessageData>().Buf,
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx,
              kTextFont, kTextFlags, -1);

          TheSession().Messages.Add_Edit(
              TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                  ? PCOLOR_REALLY_BLUE
                  : TheSession().ColorIdx,
              kTextFont, kTextFlags, nullptr, '_', d_message_w);

          display = REDRAW_MESSAGE;
        }
        break;
    }

    //.....................................................................
    //	Process incoming packets
    //.....................................................................
    whahoppa = Get_NewGame_Responses(&playerlist, color_used);
    if (whahoppa == EV_NEW_PLAYER) {
      ok_timer = engine::platform::SystemTicks();
      aiplayersgauge.SetMaximum(TheRules().MaxPlayers -
                                static_cast<int>(TheSession().Players.Count()));
      TheSession().Options.AIPlayers = aiplayersgauge.value();
      if (TheSession().Options.AIPlayers + TheSession().Players.Count() >
          TheRules().MaxPlayers) {  // if it's pegged, max it out
        TheSession().Options.AIPlayers =
            TheRules().MaxPlayers -
            static_cast<int>(TheSession().Players.Count());
        aiplayersgauge.SetValue(TheSession().Options.AIPlayers);
      }
      // All scenarios now allowable for download,
      // regardless of if CS scen. or 126x126 scen.
      display = std::max(display, REDRAW_PARMS);
      transmit = 1;
    } else if (whahoppa == EV_MESSAGE) {
      display = REDRAW_MESSAGE;
    } else if (whahoppa == EV_PLAYER_SIGNOFF) {
      aiplayersgauge.SetMaximum(TheRules().MaxPlayers -
                                static_cast<int>(TheSession().Players.Count()));
      TheSession().Options.AIPlayers = aiplayersgauge.value();
      if (TheSession().Options.AIPlayers + TheSession().Players.Count() >
          TheRules().MaxPlayers) {  // if it's pegged, max it out
        TheSession().Options.AIPlayers =
            TheRules().MaxPlayers -
            static_cast<int>(TheSession().Players.Count());
        aiplayersgauge.SetValue(TheSession().Options.AIPlayers);
        display = REDRAW_PARMS;
      }
      transmit = 1;
    }

    //.....................................................................
    //	If our Transmit flag is set, we need to send out a game option
    // packet
    // Don't send it to myself.
    //.....................................................................
    if (transmit) {
      for (i = 1; i < TheSession().Players.Count(); i++) {
        base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                        sizeof(TheSession().GPacket));

        TheSession().GPacket.Command = NET_GAME_OPTIONS;

        /*
        ** Set up the scenario info so the remote player can match the
        * scenario on his machine
        ** or request a download if it doesnt exist
        */
        TheSession().GPacket.UpdateData<GlobalPacketType::ScenarioInfoData>(
            [&](GlobalPacketType::ScenarioInfoData& d) {
              base::SafeCopy(
                  d.Scenario,
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Description());
              d.FileLength = static_cast<unsigned int>(GameFileSize(
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Filename()));
              base::SafeCopy(
                  d.ShortFileName,
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Filename());
              base::SafeCopy(
                  d.FileDigest,
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Digest());
              d.OfficialScenario =
                  TheSession()
                      .Scenarios.at(TheSession().Options.ScenarioIndex)
                      ->Get_Official();
            });

        TheSession().GPacket.UpdateData<GlobalPacketType::ScenarioInfoData>(
            [&](GlobalPacketType::ScenarioInfoData& d) {
              d.Credits = TheSession().Options.Credits;
              d.IsBases = static_cast<uint8_t>(TheSession().Options.Bases);
              d.IsTiberium =
                  static_cast<uint8_t>(TheSession().Options.Tiberium);
              d.IsGoodies = static_cast<uint8_t>(TheSession().Options.Goodies);
              d.BuildLevel =
                  static_cast<unsigned char>(TheWorld().build_level());
              d.UnitCount =
                  static_cast<unsigned char>(TheSession().Options.UnitCount);
              d.AIPlayers =
                  static_cast<unsigned char>(TheSession().Options.AIPlayers);
              d.Seed = TheWorld().seed();
              d.Special = TheSpecialFlags();
              d.GameSpeed = TheOptions().GameSpeed;
              d.Version = TheVersion().Get_Clipped_Version();
            });
        //	Host encodes whether or not this is an Aftermath game in the
        // highest bit.
        if (TheSession().IsAftermath) {
          //					debugprint( "Host tells guests
          //'This is an Aftermath game'\n" );
          TheSession().GPacket.UpdateData<GlobalPacketType::ScenarioInfoData>(
              [&](GlobalPacketType::ScenarioInfoData& d) {
                d.Version = TheVersion().Get_Clipped_Version() | 0x80000000;
              });
        } else {
          //					debugprint( "Host tells guests
          //'This is NOT an Aftermath game'\n" );
          TheSession().GPacket.UpdateData<GlobalPacketType::ScenarioInfoData>(
              [&](GlobalPacketType::ScenarioInfoData& d) {
                d.Version = TheVersion().Get_Clipped_Version();
              });
        }

        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            1, &TheSession().Players.at(i)->Address);
      }
      PlaySoundEffect(VOC_OPTIONS_CHANGED);
      transmit = 0;
    }

    //.....................................................................
    //	Ping every player in my game, to force the Global Channel to
    // measure 	the connection response time.  Don't ping myself (index
    // 0).
    //.....................................................................
    if (engine::platform::SystemTicks() - ping_timer > 15) {
      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));
      TheSession().GPacket.Command = NET_PING;
      for (i = 1; i < TheSession().Players.Count(); i++) {
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            1, &TheSession().Players.at(i)->Address);
      }
      ping_timer = engine::platform::SystemTicks();
    }

    //.....................................................................
    //	Service the Ipx connections
    //.....................................................................
    TheNetwork().ipx().Service();

    //.....................................................................
    //	Service the sounds & score; GameActive must be false at this
    // point, 	so ServiceRealTime() doesn't intercept global messages from
    // me!
    //.....................................................................
    ServiceRealTime();
  }

  //------------------------------------------------------------------------
  //	Prepare to load the scenario
  //------------------------------------------------------------------------
  if (rc) {
    //.....................................................................
    //	Set the player count & scenario number
    //.....................................................................
    TheSession().NumPlayers = static_cast<int>(TheSession().Players.Count());

    TheScenario().Scenario = TheSession().Options.ScenarioIndex;
    base::SafeCopy(TheScenario().ScenarioName,
                   TheSession()
                       .Scenarios.at(TheSession().Options.ScenarioIndex)
                       ->Get_Filename());

    //.....................................................................
    //	Compute frame delay value for packet transmissions:
    //	- Divide global channel's response time by 8 (2 to convert to
    // 1-way 	  value, 4 more to convert from ticks to frames)
    //.....................................................................
    if (TheSession().CommProtocol == COMM_PROTOCOL_MULTI_E_COMP) {
      TheSession().MaxAhead = static_cast<int>(
          std::max(((TheNetwork().ipx().Global_Response_Time() / 8) +
                    (TheSession().FrameSendRate - 1)) /
                       TheSession().FrameSendRate * TheSession().FrameSendRate,
                   TheSession().FrameSendRate * 2));
    } else {
      TheSession().MaxAhead = std::max(
          TheNetwork().ipx().Global_Response_Time() / 8, NETWORK_MIN_MAX_AHEAD);
    }

    TheNetwork().ipx().Set_Timing(25, -1, 1000);

    //.....................................................................
    //	Send all players the NET_GO packet.  Wait until all ACK's have
    // been 	received.
    //.....................................................................
    base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                    sizeof(TheSession().GPacket));
    if (load_game) {
      TheSession().GPacket.Command = NET_LOADGAME;
    } else {
      TheSession().GPacket.Command = NET_GO;
    }
    TheSession().GPacket.UpdateData<GlobalPacketType::ResponseTimeData>(
        [&](GlobalPacketType::ResponseTimeData& d) {
          d.OneWay = TheSession().MaxAhead;
        });
    for (i = 1; i < TheSession().Players.Count(); i++) {
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
          &TheSession().Players.at(i)->Address);
    }
    //.....................................................................
    //	Wait for all the ACK's to come in.
    //.....................................................................
    while (TheNetwork().ipx().Global_Num_Send() > 0) {
      TheNetwork().ipx().Service();
    }

    /*
    ** Wait for the go responses from each player in case someone needs the
    *scenario
    ** file to be sent.
    */
    int responses[20];  // In big trub if more than 20 players
    base::FillBytes(base::ObjectBytes(responses), 0, sizeof(responses));
    int num_responses = 0;
    bool send_scenario = false;
    DLOG(INFO) << "About to wait for 'GO' response.";
    // timeout timer for waiting for responses
    // Wait for 10 seconds. If we dont hear by then assume someone crashed
    const engine::platform::Countdown<engine::platform::SystemTickSource>
        response_timer{static_cast<int64_t>(60) * 10};

    do {
      TheNetwork().ipx().Service();
      const int retcode = TheNetwork().ipx().Get_Global_Message(
          base::ObjectBytes(TheSession().GPacket), &TheSession().GPacketlen,
          &TheSession().GAddress, &TheSession().GProductID);
      if (retcode &&
          TheSession().GProductID == IPXGlobalConnClass::kCommandAndConquer0) {
        for (i = 1; i < TheSession().Players.Count(); i++) {
          if ((TheSession().Players.at(i)->Address == TheSession().GAddress) &&
              (!base::At(responses, i))) {
            if (TheSession().GPacket.Command == NET_REQ_SCENARIO) {
              base::At(responses, i) =
                  static_cast<int>(TheSession().GPacket.Command);
              send_scenario = true;
              num_responses++;
            }
            if (TheSession().GPacket.Command == NET_READY_TO_GO) {
              base::At(responses, i) =
                  static_cast<int>(TheSession().GPacket.Command);
              num_responses++;
            }
          }
        }
      }
    } while (num_responses < TheSession().Players.Count() - 1 &&
             response_timer.HasTimeLeft());

    if (TheSession()
            .Scenarios.at(TheSession().Options.ScenarioIndex)
            ->Get_Official() &&
        (!Force_Scenario_Available(TheScenario().ScenarioName))) {
      EmergencyExit(EXIT_FAILURE);
    }

    /*
    ** If one of the machines requested that the scenario be sent then send
    * it.
    */
    if (send_scenario) {
      base::FillBytes(base::ObjectBytes(TheSession().ScenarioRequests), 0,
                      sizeof(TheSession().ScenarioRequests));
      TheSession().RequestCount = 0;
      for (i = 1; i < TheSession().Players.Count(); i++) {
        if (base::At(responses, i) == static_cast<int>(NET_REQ_SCENARIO)) {
          base::At(TheSession().ScenarioRequests, TheSession().RequestCount++) =
              static_cast<char>(i);
        }
      }
      Send_Remote_File(TheScenario().ScenarioName, 1);
    }
  }

  //------------------------------------------------------------------------
  //	Init network timing values, using previous response times as a measure
  //	of what our retry delta & timeout should be.
  //------------------------------------------------------------------------
  // Ipx.Set_Timing (Ipx.Global_Response_Time() +
  // 2, -1, Ipx.Global_Response_Time() * 4);
  TheNetwork().ipx().Set_Timing(
      TheNetwork().ipx().Global_Response_Time() + 2, -1,
      std::max(120, TheNetwork().ipx().Global_Response_Time() * 8));

  //------------------------------------------------------------------------
  //	Clear all lists, but NOT the Games or Players vectors.
  //------------------------------------------------------------------------
  while (scenariolist.Count()) {
    scenariolist.RemoveItem(scenariolist.Item(0));
  }
  Clear_Listbox(&playerlist);

  //------------------------------------------------------------------------
  // Remove the chat edit box
  //------------------------------------------------------------------------
  TheSession().Messages.Remove_Edit();

  //------------------------------------------------------------------------
  //	Restore screen
  //------------------------------------------------------------------------
  game::TheMouse().Hide();
  Load_Title_Page(true);
  game::TheMouse().Show();

  if (load_game) {
    if (!Load_Game(-1)) {
      WWMessageBox().Process(TXT_ERROR_LOADING_GAME);
      rc = 0;
    }
    game::TheGameClock().Advance();
  }

  //------------------------------------------------------------------------
  // Clear the Players vector if we're not starting a game.
  //------------------------------------------------------------------------
  if (!rc) {
    TheSession().Players.Clear();
  }

  //	while (optionlist.Count()>0) {
  //		item = (char *)optionlist.Get_Item(0);
  //		delete [] item;
  //		optionlist.Remove_Item(item);
  //	}

  return rc;

} /* end of Net_New_Dialog */

/***************************************************************************
 * Get_NewGame_Responses -- processes packets for New Game dialog          *
 *                                                                         *
 * This routine can modify the contents of the given list box, as well * as
 * the contents of the Players Vector global.
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		playerlist		list of players in this game
 ** color_used		array of color-used flags
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		EV_NONE = nothing happened
 ** EV_NEW_PLAYER = a new player has joined; false otherwise
 ** EV_PLAYER_SIGNOFF = a player has left
 ** EV_MESSAGE = a message was received
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/18/1995 BRR : Created.                                             *
 *=========================================================================*/
static JoinEventType Get_NewGame_Responses(ColorListClass* playerlist,
                                           ColorUsedArray& color_used) {
  char item[kGameListItemSize];  // general-purpose string
  int found = 0;
  JoinEventType retval = EV_NONE;
  int resend = 0;
  uint32_t version = 0;  // version # to use

  //------------------------------------------------------------------------
  //	If there is no incoming packet, just return
  //------------------------------------------------------------------------
  const int rc = TheNetwork().ipx().Get_Global_Message(
      base::ObjectBytes(TheSession().GPacket), &TheSession().GPacketlen,
      &TheSession().GAddress, &TheSession().GProductID);
  if (!rc ||
      TheSession().GProductID != IPXGlobalConnClass::kCommandAndConquer0) {
    return EV_NONE;
  }

  //------------------------------------------------------------------------
  //	Try to handle the packet in a standard way
  //------------------------------------------------------------------------
  if (Process_Global_Packet(&TheSession().GPacket, &TheSession().GAddress)) {
    return EV_NONE;
  }
  if (TheSession().GPacket.Command == NET_QUERY_JOIN) {
    //------------------------------------------------------------------------
    //	NET_QUERY_JOIN:
    //------------------------------------------------------------------------
    //.....................................................................
    //	See if this name is unique:
    //	- If the name matches, but the address is different, reject this
    // player
    //	- If the name & address match, this packet must be a re-send of
    // a 	  previous request; in this case, do nothing.  The other player
    // must
    // have 	  received my CONFIRM_JOIN packet (since it was sent with an ACK
    //	  required), so we can ignore this resend.
    //.....................................................................
    found = 0;
    resend = 0;
    for (int i = 1; i < TheSession().Players.Count(); i++) {
      if (std::string_view(TheSession().Players.at(i)->Name) ==
          TheSession().GPacket.Name) {
        if (TheSession().Players.at(i)->Address != TheSession().GAddress) {
          found = 1;
        } else {
          resend = 1;
        }
        break;
      }
    }
    //.....................................................................
    // If his name is the same as mine, treat it like a duplicate name
    //.....................................................................
    if (std::string_view(TheSession().Players.at(0)->Name) ==
        TheSession().GPacket.Name) {
      found = 1;
    }

    //.....................................................................
    //	Reject if name is a duplicate
    //.....................................................................
    if (found) {
      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));
      TheSession().GPacket.Command = NET_REJECT_JOIN;
      TheSession().GPacket.UpdateData<GlobalPacketType::RejectData>(
          [&](GlobalPacketType::RejectData& d) {
            d.Why = static_cast<int>(REJECT_DUPLICATE_NAME);
          });
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
          &TheSession().GAddress);
      return EV_NONE;
    }

    //.....................................................................
    //	Reject if there are too many players
    //.....................................................................
    if (TheSession().Players.Count() >= TheSession().MaxPlayers && !resend) {
      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));
      TheSession().GPacket.Command = NET_REJECT_JOIN;
      TheSession().GPacket.UpdateData<GlobalPacketType::RejectData>(
          [&](GlobalPacketType::RejectData& d) {
            d.Why = static_cast<int>(REJECT_GAME_FULL);
          });
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
          &TheSession().GAddress);
      return EV_NONE;
    }

    /*
    **	Don't allow joining if the rules.ini file doesn't appear to
    * match.
    */
    if (TheSession()
                .GPacket.data<GlobalPacketType::PlayerInfoData>()
                .CheatCheck != TheRules().rule_ini().UniqueId() &&
        !resend) {
      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));
      TheSession().GPacket.Command = NET_REJECT_JOIN;
      TheSession().GPacket.UpdateData<GlobalPacketType::RejectData>(
          [&](GlobalPacketType::RejectData& d) {
            d.Why = static_cast<int>(REJECT_MISMATCH);
          });
      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
          &TheSession().GAddress);
      return EV_NONE;
    }

    //.....................................................................
    //	If this packet is NOT a resend, accept the player.  Grant him
    // the 	requested color if possible.
    //.....................................................................
    if (!resend) {
      //..................................................................
      //	Check the player's version range against our own, to see if
      // there's an overlap region
      //..................................................................
      //	Added to the transmitted _min_ version number is a bit
      // indicating presence of Aftermath expansion.
      const bool bGuestHasAftermath =
          (TheSession()
               .GPacket.data<GlobalPacketType::PlayerInfoData>()
               .MinVersion &
           0x80000000) != 0;
      if (!bGuestHasAftermath && TheSession().IsAftermath) {
        TheSession().IsAftermath = false;
      }

      TheSession().GPacket.UpdateData<GlobalPacketType::PlayerInfoData>(
          [&](GlobalPacketType::PlayerInfoData& d) {
            d.MinVersion &= ~0x80000000;  // Strip special bit.
          });
      version = TheVersion().Clip_Version(
          TheSession()
              .GPacket.data<GlobalPacketType::PlayerInfoData>()
              .MinVersion,
          TheSession()
              .GPacket.data<GlobalPacketType::PlayerInfoData>()
              .MaxVersion);

      // TCTCTC save off version number

      //..................................................................
      // Reject player if his version is too old
      //..................................................................
      if (version == 0) {
        base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                        sizeof(TheSession().GPacket));
        TheSession().GPacket.Command = NET_REJECT_JOIN;
        TheSession().GPacket.UpdateData<GlobalPacketType::RejectData>(
            [&](GlobalPacketType::RejectData& d) {
              d.Why = static_cast<int>(REJECT_VERSION_TOO_OLD);
            });
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            1, &TheSession().GAddress);
        return EV_NONE;
      }

      //..................................................................
      // Reject player if his version is too new
      //..................................................................
      if (version == 0xffffffff) {
        base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                        sizeof(TheSession().GPacket));
        TheSession().GPacket.Command = NET_REJECT_JOIN;
        TheSession().GPacket.UpdateData<GlobalPacketType::RejectData>(
            [&](GlobalPacketType::RejectData& d) {
              d.Why = static_cast<int>(REJECT_VERSION_TOO_NEW);
            });
        TheNetwork().ipx().Send_Global_Message(
            base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType),
            1, &TheSession().GAddress);
        return EV_NONE;
      }
      //..................................................................
      // If the player is accepted, our mutually-accepted version may be
      // different; set the CommProtocol accordingly.
      //..................................................................
      TheSession().CommProtocol = VersionClass::Version_Protocol(version);

      //..................................................................
      //	Add node to the Vector list
      //..................................................................
      auto* const who =
          TheSession().Players.Add(std::make_unique<PlayerNode>());
      base::SafeCopy(who->Name, TheSession().GPacket.Name);
      who->Address = TheSession().GAddress;
      who->House =
          TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().House;

      //..................................................................
      //	Set player's color; if requested color isn't used, give it to
      // him; 	otherwise, give him the 1st available color.  Mark the
      // color we
      //	give him as used.
      //..................................................................
      if (color_used.at(TheSession()
                            .GPacket.data<GlobalPacketType::PlayerInfoData>()
                            .Color) == 0) {
        who->Color =
            TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().Color;
      } else {
        for (int i = 0; i < MAX_MPLAYER_COLORS; i++) {
          if (color_used.at(static_cast<PlayerColorType>(i)) == 0) {
            who->Color = static_cast<PlayerColorType>(i);
            break;
          }
        }
      }
      color_used.at(who->Color) = 1;

      //..................................................................
      //	Add player name to the list box
      //..................................................................
#ifdef OLDWAY
      if (TheSession().GPacket.data<GlobalPacketType::PlayerInfoData>().House ==
          HOUSE_GOOD) {
        absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().GPacket.Name,
                       TextString(TXT_ALLIES));
      } else {
        absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().GPacket.Name,
                       TextString(TXT_SOVIET));
      }
#else   // OLDWAY
      absl::SNPrintF(
          item, sizeof(item), "%s\t%s", TheSession().GPacket.Name,
          TextString(HouseTypeClass::As_Reference(
                         TheSession()
                             .GPacket.data<GlobalPacketType::PlayerInfoData>()
                             .House)
                         .Full_Name()));
#endif  // OLDWAY
      playerlist->Add_Item(
          item, who->Color == PCOLOR_DIALOG_BLUE
                    ? &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE)
                    : &ThePalettes().color_remaps().at(who->Color));

      //..................................................................
      //	Send a confirmation packet
      //..................................................................
      base::FillBytes(base::ObjectBytes(TheSession().GPacket), 0,
                      sizeof(TheSession().GPacket));

      TheSession().GPacket.Command = NET_CONFIRM_JOIN;
      base::SafeCopy(TheSession().GPacket.Name, TheSession().Handle);
      TheSession().GPacket.UpdateData<GlobalPacketType::PlayerInfoData>(
          [&](GlobalPacketType::PlayerInfoData& d) {
            d.House = who->House;
            d.Color = who->Color;
          });

      TheNetwork().ipx().Send_Global_Message(
          base::ObjectBytes(TheSession().GPacket), sizeof(GlobalPacketType), 1,
          &TheSession().GAddress);

      //..................................................................
      // Play a special sound.
      //..................................................................
      PlaySoundEffect(VOC_PLAYER_JOINED);

      retval = EV_NEW_PLAYER;
    }
  } else if (TheSession().GPacket.Command == NET_SIGN_OFF) {
    //------------------------------------------------------------------------
    //	NET_SIGN_OFF: Another system is signing off: search for that system in
    //	the player list, & remove it if found
    //------------------------------------------------------------------------
    for (int i = 0; i < TheSession().Players.Count(); i++) {
      //..................................................................
      //	Name found; remove it
      //..................................................................
      if (std::string_view(TheSession().Players.at(i)->Name) ==
              TheSession().GPacket.Name &&
          TheSession().Players.at(i)->Address == TheSession().GAddress) {
        //...............................................................
        //	Remove from the list box
        //...............................................................
        playerlist->RemoveItem(i);
        playerlist->FlagToRedraw();

        //...............................................................
        //	Mark his color as available
        //...............................................................
        color_used.at(TheSession().Players.at(i)->Color) = 0;

        //...............................................................
        //	Delete from the Vector list
        //...............................................................
        TheSession().Players.Delete(i);

        //...............................................................
        // Play a special sound.
        //...............................................................
        PlaySoundEffect(VOC_PLAYER_LEFT);

        retval = EV_PLAYER_SIGNOFF;

        break;
      }
    }
  } else if (TheSession().GPacket.Command == NET_MESSAGE) {
    //------------------------------------------------------------------------
    //	NET_MESSAGE: Someone is sending us a message
    //------------------------------------------------------------------------
    TheSession().Messages.Add_Message(
        TheSession().GPacket.Name,
        static_cast<int>(
            TheSession().GPacket.data<GlobalPacketType::MessageData>().Color ==
                    PCOLOR_DIALOG_BLUE
                ? PCOLOR_REALLY_BLUE
                : TheSession()
                      .GPacket.data<GlobalPacketType::MessageData>()
                      .Color),
        TheSession().GPacket.data<GlobalPacketType::MessageData>().Buf,
        TheSession().GPacket.data<GlobalPacketType::MessageData>().Color ==
                PCOLOR_DIALOG_BLUE
            ? PCOLOR_REALLY_BLUE
            : TheSession().GPacket.data<GlobalPacketType::MessageData>().Color,
        kTextFont, kTextFlags, -1);

    PlaySoundEffect(VOC_INCOMING_MESSAGE);

    retval = EV_MESSAGE;
  }

  return retval;

} /* end of Get_NewGame_Responses */

/***************************************************************************
 * Compute_Name_CRC -- computes CRC from char string                       *
 *                                                                         *
 * INPUT:                                                                  *
 *		name		string to create CRC for
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		CRC
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   06/29/1995 BRR : Created.                                             *
 *=========================================================================*/
uint32_t Compute_Name_CRC(const char* name) {
  char buf[80];
  uint32_t crc = 0L;

  base::SafeCopy(buf, name);
  std::ranges::transform(base::MutableCString(buf), buf, absl::ascii_toupper);

  for (int i = 0; std::cmp_less(i, std::string_view(buf).size()); i++) {
    Add_CRC(&crc, static_cast<uint32_t>(base::At(buf, i)));
  }

  return crc;

} /* end of Compute_Name_CRC */

/***************************************************************************
 * Net_Reconnect_Dialog -- Draws/updates the network reconnect dialog      *
 *                                                                         *
 * INPUT:                                                                  *
 *		reconn			1 = reconnect, 0 = waiting for
 *first-time connection	* fresh				1 = draw from
 * scratch, 0 = only update time counter	* oldest_index	IPX connection
 * index of oldest connection 				* (only used for
 * reconnection)
 ** timeval			value to print in the countdown field
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none.
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   07/08/1995 BRR : Created.                                             *
 *=========================================================================*/
void Net_Reconnect_Dialog(bool reconn, bool fresh, int oldest_index,
                          int timeval) {
  static int x;
  static int y;
  static int w;
  static int h;
  const int d_txt6_h = 12 + 1;
  const int d_margin = 10;

  RemapControlType* scheme = Get_Color_Scheme();
  PixelView& view = TheScreen().visible_view();
  // Every line of the dialog prints in this.
  const FontStyle font = TextFontStyle(kTextFont, TPF_CENTER | kTextFlags);

  //------------------------------------------------------------------------
  //	Draw the dialog from scratch
  //------------------------------------------------------------------------
  if (fresh) {
    std::string status;
    switch (TheSession().Type) {
      case GAME_IPX:
      case GAME_INTERNET:
      case GAME_MODEM:
      case GAME_NULL_MODEM:

        if (reconn) {
          const int id = TheNetwork().ipx().Connection_ID(oldest_index);
          status = base::FormatRuntime(TextString(TXT_RECONNECTING_TO),
                                       TheNetwork().ipx().Connection_Name(id));
        } else {
          status = TextString(TXT_WAITING_FOR_CONNECTIONS);
        }
        break;
      case GameType::GAME_NORMAL:
      case GameType::GAME_SKIRMISH:
      default:
        break;
    }

    const std::string time_allowed =
        base::FormatRuntime(TextString(TXT_TIME_ALLOWED), timeval + 1);
    const char* buf3 = TextString(TXT_PRESS_ESC);

    w = std::max(StringPixelWidth(font, status.c_str()),
                 StringPixelWidth(font, time_allowed.c_str()));

    //	A tournament game forfeits if you cancel, so the box says so and has
    //	to be wide enough for the longer line.
    char szNewCancelMessage[300];
    absl::SNPrintF(szNewCancelMessage, sizeof(szNewCancelMessage), "%s%s", buf3,
                   TXT_WOL_CANCELMEANSFORFEIT);
    const bool bForfeitWarning =
        config::kWolapiEnabled && TheSession().Type == GAME_INTERNET &&
        TheNetwork().wolapi() != nullptr &&
        TheNetwork().wolapi()->GameInfoCurrent.bTournament;
    if (bForfeitWarning) {
      w = std::max(StringPixelWidth(font, szNewCancelMessage), w);
      //	* 2;		why was it ever multiplied by this!!!?
      w += d_margin * 12;
    } else {
      w = std::max(StringPixelWidth(font, buf3), w) * 2;
      w += d_margin * 5;
    }

    h = (d_txt6_h * 3) + (d_margin * 6);
    x = 320 - (w / 2);
    y = 200 - (h / 2);

    game::TheMouse().Hide();
    Dialog_Box(x, y, w, h);

    const TextPrinter line(view, {scheme, game::kTransparentBlack, kTextFont,
                                  TPF_CENTER | kTextFlags});
    line.Print(status.c_str(), {320, y + (d_margin * 2)});

    line.Print(time_allowed.c_str(),
               {320, y + (d_margin * 2) + d_txt6_h + d_margin});

    line.Print(bForfeitWarning ? szNewCancelMessage : buf3,
               {320, y + (d_margin * 2) + ((d_txt6_h + d_margin) * 2)});

    game::TheMouse().Show();
  }
  //------------------------------------------------------------------------
  //	Just update the timeout value on the dialog
  //------------------------------------------------------------------------
  else {
    game::TheMouse().Hide();

    const std::string time_allowed =
        base::FormatRuntime(TextString(TXT_TIME_ALLOWED), timeval + 1);
    const int time_width = StringPixelWidth(font, time_allowed.c_str());

    const int fillx = 320 - (time_width / 2) - 6;
    view.FillRect(base::Rect{fillx, y + (d_margin * 2) + d_txt6_h + d_margin,
                             time_width + 12, d_txt6_h + 2},
                  game::kBlack);

    TextPrinter(view,
                {scheme, game::kBlack, kTextFont, TPF_CENTER | kTextFlags})
        .Print(time_allowed.c_str(),
               {320, y + (d_margin * 2) + d_txt6_h + d_margin});

    game::TheMouse().Show();
  }
} /* end of Net_Reconnect_Dialog */

#define MAX_CHAT_NAME 12
#define MAX_CHAT_PHRASE 45

struct WWPerson {
  char Name[MAX_CHAT_NAME];
  char Phrase[MAX_CHAT_PHRASE];
  PlayerColorType Color;
  int64_t LastTime;
};

static struct WWPerson WWPersons[] = {
    {{
         66,
         105,
         108,
         108,
         32,
         82,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72, 101, 121, 44,  32,  105, 115, 110, 39, 116, 32, 116, 104, 105, 115,
         32, 99,  111, 111, 108, 63,  0,   0,   0,  0,   0,  0,   0,   0,   0,
         0,  0,   0,   0,   0,   0,   0,   0,   0,  0,   0,  0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         105,
         108,
         108,
         32,
         82,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72,  101, 121, 44,  32,  119, 97,  110, 116, 32,  115, 111,
         109, 101, 32,  115, 101, 97,  102, 111, 111, 100, 63,  0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         97,
         114,
         114,
         121,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
     },
     {
         71, 114, 101, 97, 116, 46, 32, 74, 117, 115, 116, 32, 103, 114, 101,
         97, 116, 46,  0,  0,   0,  0,  0,  0,   0,   0,   0,  0,   0,   0,
         0,  0,   0,   0,  0,   0,  0,  0,  0,   0,   0,   0,  0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         97,
         114,
         114,
         121,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
     },
     {
         87,  111, 110, 100, 101, 114, 102, 117, 108, 46,  32, 80,
         101, 114, 102, 101, 99,  116, 44,  32,  105, 110, 32, 102,
         97,  99,  116, 46,  0,   0,   0,   0,   0,   0,   0,  0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         105,
         108,
         108,
         32,
         80,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         89, 111, 117, 32, 99, 97,  108, 108, 32,  116, 104, 105, 115, 32, 65,
         73, 63,  32,  32, 83, 104, 101, 101, 115, 104, 33,  0,   0,   0,  0,
         0,  0,   0,   0,  0,  0,   0,   0,   0,   0,   0,   0,   0,   0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         105,
         108,
         108,
         32,
         80,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         66, 105, 108, 108, 115, 32, 114, 117, 108, 101, 33, 0, 0, 0, 0,
         0,  0,   0,   0,   0,   0,  0,   0,   0,   0,   0,  0, 0, 0, 0,
         0,  0,   0,   0,   0,   0,  0,   0,   0,   0,   0,  0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         114,
         101,
         116,
         116,
         32,
         83,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  97,  107, 101, 32, 116, 104, 105, 115, 32, 111, 117, 116, 44, 32,
         110, 111, 119, 33,  0,  0,   0,   0,   0,   0,  0,   0,   0,   0,  0,
         0,   0,   0,   0,   0,  0,   0,   0,   0,   0,  0,   0,   0,   0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         114,
         101,
         116,
         116,
         32,
         83,
         0,
         0,
         0,
         0,
         0,
     },
     {
         87,  104, 121, 32,  99,  97,  110, 39,  116, 32,  121, 111,
         117, 32,  102, 105, 116, 32,  97,  110, 121, 32,  109, 111,
         114, 101, 32,  108, 101, 116, 116, 101, 114, 115, 32,  111,
         110, 32,  116, 104, 101, 32,  108, 0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         114,
         101,
         116,
         116,
         32,
         83,
         0,
         0,
         0,
         0,
         0,
     },
     {
         69,  100, 44,  32, 73,  32,  119, 97,  110, 116, 32,  116,
         111, 32,  116, 97, 108, 107, 32,  116, 111, 32,  121, 111,
         117, 32,  97,  98, 111, 117, 116, 32,  116, 104, 105, 115,
         46,  0,   0,   0,  0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         114,
         101,
         116,
         116,
         32,
         83,
         0,
         0,
         0,
         0,
         0,
     },
     {
         69,  100, 44, 32,  99,  111, 109, 101, 32,  116, 111, 32,
         109, 121, 32, 111, 102, 102, 105, 99,  101, 44,  32,  110,
         111, 119, 33, 32,  32,  91,  99,  114, 97,  99,  107, 33,
         93,  0,   0,  0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         80,
         101,
         110,
         105,
         110,
         97,
         32,
         70,
         0,
         0,
         0,
         0,
     },
     {
         72,  97,  115, 32, 97,  110, 121, 111, 110, 101, 32,  115,
         101, 101, 110, 32, 109, 121, 32,  115, 116, 97,  112, 108,
         101, 114, 63,  0,  0,   0,   0,   0,   0,   0,   0,   0,
         0,   0,   0,   0,  0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         80,
         101,
         110,
         105,
         110,
         97,
         32,
         70,
         0,
         0,
         0,
         0,
     },
     {
         72,  97,  115, 32,  97,  110, 121, 111, 110, 101, 32,  115,
         101, 101, 110, 32,  109, 121, 32,  116, 104, 101, 115, 97,
         117, 114, 117, 115, 63,  0,   0,   0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         80,
         101,
         110,
         105,
         110,
         97,
         32,
         70,
         0,
         0,
         0,
         0,
     },
     {
         72, 97,  115, 32, 97,  110, 121, 111, 110, 101, 32, 115, 101, 101, 110,
         32, 109, 121, 32, 112, 101, 110, 99,  105, 108, 63, 0,   0,   0,   0,
         0,  0,   0,   0,  0,   0,   0,   0,   0,   0,   0,  0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         105,
         108,
         111,
         32,
         66,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72,  101, 121, 32,  83,  116, 101, 118, 101, 44,  32,  99,
         97,  110, 32,  119, 101, 32,  109, 101, 101, 116, 32,  105,
         110, 32,  121, 111, 117, 114, 32,  111, 102, 102, 105, 99,
         101, 63,  0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         105,
         108,
         111,
         32,
         66,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         83, 116, 101, 118, 101, 44,  32,  105, 116, 39,  108, 108,
         32, 111, 110, 108, 121, 32,  116, 97,  107, 101, 32,  97,
         32, 109, 105, 110, 117, 116, 101, 46,  0,   0,   0,   0,
         0,  0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         82,
         111,
         98,
         32,
         83,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         77, 105, 108, 111, 44, 32, 100, 105, 97, 108, 32, 50, 52, 57, 46,
         0,  0,   0,   0,   0,  0,  0,   0,   0,  0,   0,  0,  0,  0,  0,
         0,  0,   0,   0,   0,  0,  0,   0,   0,  0,   0,  0,  0,  0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         108,
         115,
         98,
         101,
         116,
         104,
         32,
         87,
         0,
         0,
         0,
     },
     {
         84, 104, 97, 116, 39,  115, 32,  39, 69, 108, 115, 98, 101, 116, 104,
         39, 44,  32, 119, 105, 116, 104, 32, 97, 110, 32,  69, 45,  76,  45,
         83, 46,  0,  0,   0,   0,   0,   0,  0,  0,   0,   0,  0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         108,
         115,
         98,
         101,
         116,
         104,
         32,
         87,
         0,
         0,
         0,
     },
     {
         84, 104, 97, 116, 39,  115, 32, 39, 69, 108, 115, 98, 101, 116, 104,
         39, 44,  32, 110, 111, 116, 32, 39, 69, 108, 115, 98, 97,  114, 102,
         39, 46,  0,  0,   0,   0,   0,  0,  0,  0,   0,   0,  0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         108,
         115,
         98,
         101,
         116,
         104,
         32,
         87,
         0,
         0,
         0,
     },
     {
         84, 104, 97, 116, 39,  115, 32, 39, 69, 108, 115, 98, 101, 116, 104,
         39, 44,  32, 110, 111, 116, 32, 39, 69, 108, 102, 98, 117, 116, 116,
         39, 46,  0,  0,   0,   0,   0,  0,  0,  0,   0,   0,  0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         75,
         97,
         114,
         101,
         110,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 105, 115, 32, 105, 115, 32, 115, 111, 111, 111, 32, 119, 101,
         105, 114, 100, 33,  0,  0,   0,   0,  0,   0,   0,   0,   0,  0,   0,
         0,   0,   0,   0,   0,  0,   0,   0,  0,   0,   0,   0,   0,  0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         75,
         97,
         114,
         101,
         110,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
     },
     {
         68, 117, 104, 33, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         80,
         104,
         105,
         108,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72,  101, 121, 44,  32,  105, 116, 32,  119, 111, 114, 107,
         101, 100, 32,  111, 110, 32,  109, 121, 32,  99,  111, 109,
         112, 117, 116, 101, 114, 33,  0,   0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         80,
         104,
         105,
         108,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 105, 115, 32,  116, 104, 105, 110, 103, 32,  105,
         115, 32,  99,  108, 101, 97,  114, 108, 121, 32,  97,  32,
         119, 97,  115, 116, 101, 32,  111, 102, 32,  109, 101, 109,
         111, 114, 121, 46,  0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         111,
         101,
         32,
         66,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72, 109, 109, 44, 32, 73, 32, 115, 101, 101, 33, 0, 0, 0, 0,
         0,  0,   0,   0,  0,  0,  0,  0,   0,   0,   0,  0, 0, 0, 0,
         0,  0,   0,   0,  0,  0,  0,  0,   0,   0,   0,  0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         111,
         101,
         32,
         66,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         65, 104, 104, 44, 32, 121, 101, 115, 46, 0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,  0,  0,   0,   0,   0,  0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,  0,  0,   0,   0,   0,  0, 0, 0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         97,
         114,
         105,
         97,
         32,
         68,
         77,
         77,
         76,
         0,
         0,
     },
     {
         78,  111, 116, 32,  97, 110, 111, 116, 104, 101, 114, 32,
         105, 110, 115, 116, 97, 108, 108, 101, 114, 33,  0,   0,
         0,   0,   0,   0,   0,  0,   0,   0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,  0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         97,
         114,
         105,
         97,
         32,
         68,
         77,
         77,
         76,
         0,
         0,
     },
     {
         72, 65, 32, 72, 65, 32, 72, 65, 32, 72, 65, 32, 72, 65, 33,
         0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         105,
         107,
         101,
         32,
         76,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 105, 115, 32,  105, 115, 32, 114, 101, 97, 108,
         108, 121, 32,  99,  111, 111, 108, 33, 32,  32,  71, 111,
         115, 104, 32,  103, 117, 121, 115, 33, 32,  32,  87, 111,
         119, 33,  0,   0,   0,   0,   0,   0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         105,
         107,
         101,
         32,
         76,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         87,  111, 119, 33,  32,  32,  89,  111, 117, 32,  103, 117,
         121, 115, 32,  97,  114, 101, 32,  116, 104, 101, 32,  103,
         114, 101, 97,  116, 101, 115, 116, 33,  0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         105,
         107,
         101,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         71, 114, 97,  121, 102, 105, 115, 104, 32,  102, 111, 114,
         32, 108, 117, 110, 99,  104, 32,  97,  103, 97,  105, 110,
         63, 0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
         0,  0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         105,
         107,
         101,
         32,
         71,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84, 104, 105, 115, 32, 105, 115, 32, 108, 97, 109, 101, 46, 0, 0,
         0,  0,   0,   0,   0,  0,   0,   0,  0,   0,  0,   0,   0,  0, 0,
         0,  0,   0,   0,   0,  0,   0,   0,  0,   0,  0,   0,   0,  0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         71,
         108,
         101,
         110,
         110,
         32,
         83,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 105, 115, 32, 116, 104, 105, 110, 103, 39, 115, 32, 98, 117,
         103, 103, 101, 100, 46, 0,   0,   0,   0,   0,   0,  0,   0,  0,  0,
         0,   0,   0,   0,   0,  0,   0,   0,   0,   0,   0,  0,   0,  0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         71,
         108,
         101,
         110,
         110,
         32,
         83,
         0,
         0,
         0,
         0,
         0,
     },
     {
         83, 104, 105, 112, 32, 105, 116, 33, 33, 0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,   0,  0,   0,   0,  0,  0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,   0,  0,   0,   0,  0,  0, 0, 0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         83,
         116,
         101,
         118,
         101,
         32,
         87,
         0,
         0,
         0,
         0,
         0,
     },
     {
         79,  75,  32,  101, 118, 101, 114, 121, 111, 110, 101, 44,
         32,  111, 117, 116, 32,  111, 102, 32,  109, 121, 32,  111,
         102, 102, 105, 99,  101, 46,  0,   0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         100,
         32,
         68,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         65,  32,  103, 111, 111, 100, 32,  99,  104, 97,  116, 32,
         112, 114, 111, 103, 114, 97,  109, 32,  105, 115, 32,  108,
         105, 107, 101, 32,  97,  32,  110, 105, 110, 106, 97,  46,
         46,  46,  0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         100,
         32,
         68,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         65, 32,  103, 111, 111, 100, 32, 110, 105, 110, 106, 97,  32, 105, 115,
         32, 108, 105, 107, 101, 32,  97, 32,  110, 105, 110, 106, 97, 46,  46,
         46, 0,   0,   0,   0,   0,   0,  0,   0,   0,   0,   0,   0,  0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         114,
         105,
         107,
         32,
         89,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  32,  119, 101, 97,  114, 32, 100, 101, 115, 105, 103,
         110, 101, 114, 32,  106, 101, 97, 110, 115, 46,  0,   0,
         0,   0,   0,   0,   0,   0,   0,  0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,  0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         114,
         105,
         107,
         32,
         89,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72,  101, 121, 32,  66,  105, 108, 108, 44, 32,  116, 104,
         105, 115, 32,  116, 104, 105, 110, 103, 32, 107, 101, 101,
         112, 115, 32,  99,  114, 97,  25,  26,  24, 104, 105, 110,
         103, 0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         101,
         102,
         102,
         32,
         70,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 105, 115, 32,  105, 115, 32,  97,  98,  115, 111,
         108, 117, 116, 101, 108, 121, 32,  116, 104, 101, 32,  98,
         101, 115, 116, 32,  101, 118, 101, 114, 33,  0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         101,
         102,
         102,
         32,
         70,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 105, 115, 32,  105, 115, 32,  97,  98,  115, 111,
         108, 117, 116, 101, 108, 121, 32,  116, 104, 101, 32,  119,
         111, 114, 115, 116, 32,  101, 118, 101, 114, 33,  0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         82,
         105,
         99,
         107,
         32,
         78,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         83, 111, 117, 110, 100, 115, 32,  108, 105, 107, 101, 32,
         97, 32,  100, 114, 105, 118, 101, 114, 32,  112, 114, 111,
         98, 108, 101, 109, 46,  0,   0,   0,   0,   0,   0,   0,
         0,  0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         83,
         99,
         111,
         116,
         116,
         32,
         66,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73, 32, 110, 101, 101, 100, 32, 116, 104, 105, 115, 32, 102, 111, 114,
         32, 76, 79,  76,  50,  33,  0,  0,   0,   0,   0,   0,  0,   0,   0,
         0,  0,  0,   0,   0,   0,   0,  0,   0,   0,   0,   0,  0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         83,
         116,
         101,
         118,
         101,
         32,
         84,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84, 104, 105, 115, 32,  115, 101, 101, 109, 115, 32,  114,
         97, 116, 104, 101, 114, 32,  115, 105, 108, 108, 121, 44,
         32, 97,  99,  116, 117, 97,  108, 108, 121, 46,  0,   0,
         0,  0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         80,
         97,
         117,
         108,
         32,
         77,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         78, 111, 32, 46, 46, 46, 46, 32, 32, 87, 32, 65, 32, 89, 33,
         33, 0,   0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
         0,  0,   0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         82,
         105,
         99,
         107,
         32,
         80,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         65, 72, 32, 72, 65, 32, 72, 65, 32, 72, 65, 33, 33, 32, 32,
         72, 65, 72, 65, 33, 33, 32, 32, 65, 72, 72, 32, 72, 65, 33,
         0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         111,
         101,
         32,
         75,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         83,  116, 97,  108, 105, 110, 32, 107, 105, 108, 108, 101,
         100, 32,  109, 121, 32,  102, 97, 116, 104, 101, 114, 46,
         0,   0,   0,   0,   0,   0,   0,  0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,  0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         111,
         101,
         32,
         75,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  32,  104, 111, 112, 101, 32,  121, 111, 117, 39,  114,
         101, 32,  112, 114, 111, 117, 100, 32,  111, 102, 32,  121,
         111, 117, 114, 115, 101, 108, 102, 44,  32,  66,  105, 108,
         108, 46,  0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         105,
         103,
         32,
         87,
         105,
         108,
         108,
         121,
         0,
         0,
         0,
     },
     {
         65,  110, 121, 98,  111, 100, 121, 32,  102, 101, 114, 32,
         97,  32,  115, 112, 105, 116, 116, 105, 110, 39,  32,  99,
         111, 110, 116, 101, 115, 116, 63,  0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         69,
         114,
         105,
         99,
         32,
         87,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         75,  97,  114, 97,  116, 101, 32,  105, 115, 32,  103, 111,
         111, 100, 32,  98,  117, 116, 32,  121, 111, 117, 32,  117,
         115, 101, 32,  105, 116, 32,  102, 111, 114, 32,  101, 118,
         105, 108, 33,  0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         84,
         101,
         100,
         32,
         77,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72,  97,  46, 32,  32,  70, 117, 110, 110, 121, 46,  32, 32, 84, 104,
         105, 115, 32, 105, 115, 32, 102, 117, 110, 110, 121, 46, 0,  0,  0,
         0,   0,   0,  0,   0,   0,  0,   0,   0,   0,   0,   0,  0,  0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         68,
         97,
         109,
         111,
         110,
         32,
         82,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  32, 98,  108, 97, 109, 101, 32, 116, 104, 101, 32, 70, 114, 101,
         110, 99, 104, 46,  0,  0,   0,   0,  0,   0,   0,   0,  0,  0,   0,
         0,   0,  0,   0,   0,  0,   0,   0,  0,   0,   0,   0,  0,  0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         68,
         119,
         105,
         103,
         104,
         116,
         32,
         79,
         0,
         0,
         0,
         0,
     },
     {
         79, 104, 44, 32, 109, 97, 110, 33, 0, 0, 0, 0, 0, 0, 0,
         0,  0,   0,  0,  0,   0,  0,   0,  0, 0, 0, 0, 0, 0, 0,
         0,  0,   0,  0,  0,   0,  0,   0,  0, 0, 0, 0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         75,
         105,
         97,
         32,
         72,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  111, 110, 32, 99, 97, 110, 110, 111, 110, 32, 114, 101, 97, 100,
         121, 46,  0,   0,  0,  0,  0,   0,   0,   0,   0,  0,   0,   0,  0,
         0,   0,   0,   0,  0,  0,  0,   0,   0,   0,   0,  0,   0,   0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         75,
         105,
         97,
         32,
         72,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         83, 101, 108, 101, 99, 116, 32, 116, 97, 114, 103, 101, 116, 46, 0,
         0,  0,   0,   0,   0,  0,   0,  0,   0,  0,   0,   0,   0,   0,  0,
         0,  0,   0,   0,   0,  0,   0,  0,   0,  0,   0,   0,   0,   0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         66,
         114,
         117,
         99,
         101,
         32,
         74,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  32,  97, 109, 32,  116, 104, 101, 32, 71,  101, 110, 105, 101, 32,
         111, 102, 32, 116, 104, 101, 32,  108, 97, 109, 112, 33,  0,   0,   0,
         0,   0,   0,  0,   0,   0,   0,   0,   0,  0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         76,
         97,
         117,
         114,
         97,
         32,
         87,
         0,
         0,
         0,
         0,
         0,
     },
     {
         71, 111, 32, 97, 119, 97, 121, 44, 32, 66, 105, 108, 108, 0, 0,
         0,  0,   0,  0,  0,   0,  0,   0,  0,  0,  0,   0,   0,   0, 0,
         0,  0,   0,  0,  0,   0,  0,   0,  0,  0,  0,   0,   0,   0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         68,
         97,
         118,
         105,
         100,
         32,
         68,
         0,
         0,
         0,
         0,
         0,
     },
     {
         72, 109, 109, 109, 46, 46, 46, 0, 0, 0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,   0,  0,  0,  0, 0, 0, 0, 0, 0, 0, 0,
         0,  0,   0,   0,   0,  0,  0,  0, 0, 0, 0, 0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         105,
         107,
         101,
         32,
         76,
         105,
         0,
         0,
         0,
         0,
         0,
     },
     {
         67, 97, 108, 108, 32, 109, 101, 32, 78, 97, 116, 101, 46, 0, 0,
         0,  0,  0,   0,   0,  0,   0,   0,  0,  0,  0,   0,   0,  0, 0,
         0,  0,  0,   0,   0,  0,   0,   0,  0,  0,  0,   0,   0,  0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         68,
         101,
         110,
         122,
         105,
         108,
         32,
         76,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 105, 115, 32,  119, 111, 117, 108, 100, 32,  98,
         101, 32,  98,  101, 116, 116, 101, 114, 32,  111, 110, 32,
         116, 104, 101, 32,  77,  97,  99,  46,  0,   0,   0,   0,
         0,   0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         71,
         114,
         101,
         103,
         32,
         72,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         66, 117, 116, 32,  100, 111, 101, 115, 32, 105, 116, 32, 102, 105, 116,
         32, 105, 110, 116, 111, 32,  50,  32,  77, 66,  63,  0,  0,   0,   0,
         0,  0,   0,   0,   0,   0,   0,   0,   0,  0,   0,   0,  0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         111,
         110,
         97,
         116,
         104,
         97,
         110,
         32,
         76,
         0,
         0,
     },
     {
         73, 32, 116, 104, 105, 110, 107, 32,  73,  32, 110, 101, 101, 100, 32,
         97, 32, 104, 97,  105, 114, 99,  117, 116, 46, 0,   0,   0,   0,   0,
         0,  0,  0,   0,   0,   0,   0,   0,   0,   0,  0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         65,
         100,
         97,
         109,
         32,
         73,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         87, 104, 97, 116, 101, 118, 101, 114, 46, 32, 32, 66, 101, 101, 102,
         33, 0,   0,  0,   0,   0,   0,   0,   0,  0,  0,  0,  0,   0,   0,
         0,  0,   0,  0,   0,   0,   0,   0,   0,  0,  0,  0,  0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         75,
         117,
         114,
         116,
         32,
         79,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         70, 105, 120, 32, 105, 116, 32, 121, 111, 117, 114, 115, 101, 108, 102,
         46, 32,  32,  73, 39,  109, 32, 98,  117, 115, 121, 46,  0,   0,   0,
         0,  0,   0,   0,  0,   0,   0,  0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         111,
         115,
         101,
         112,
         104,
         32,
         72,
         0,
         0,
         0,
         0,
     },
     {
         60, 73, 99, 121, 32, 103, 108, 97, 114, 101, 62, 0, 0, 0, 0,
         0,  0,  0,  0,   0,  0,   0,   0,  0,   0,   0,  0, 0, 0, 0,
         0,  0,  0,  0,   0,  0,   0,   0,  0,   0,   0,  0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         77,
         97,
         116,
         116,
         32,
         72,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  39,  109, 32,  110, 101, 118, 101, 114, 32,  103, 111,
         111, 100, 32,  119, 105, 116, 104, 32,  99,  108, 101, 118,
         101, 114, 32,  111, 110, 32,  116, 104, 101, 32,  115, 112,
         111, 116, 46,  46,  46,  0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         67,
         104,
         114,
         105,
         115,
         32,
         82,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73, 32, 108, 111, 118, 101, 32, 109, 121, 32, 106, 111, 98, 46, 32,
         32, 89, 101, 97,  104, 46,  0,  0,   0,   0,  0,   0,   0,  0,  0,
         0,  0,  0,   0,   0,   0,   0,  0,   0,   0,  0,   0,   0,  0,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         80,
         97,
         116,
         32,
         67,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  39,  109, 32,  97, 32,  112, 114, 111, 102, 101, 115,
         115, 105, 111, 110, 97, 108, 32,  121, 111, 100, 101, 108,
         108, 101, 114, 46,  0,  0,   0,   0,   0,   0,   0,   0,
         0,   0,   0,   0,   0,  0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
    {{
         73,
         97,
         110,
         32,
         76,
         0,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         97,
         99,
         107,
         32,
         77,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         73,  32,  108, 105, 118, 101, 32,  97,  98,  111, 117, 116,
         32,  97,  32,  98,  108, 111, 99,  107, 32,  102, 114, 111,
         109, 32,  116, 104, 101, 32,  112, 114, 111, 112, 111, 115,
         101, 100, 32,  115, 105, 116, 101, 46,  0,
     },
     PCOLOR_GREEN,
     0},
    {{
         74,
         101,
         102,
         102,
         32,
         66,
         0,
         0,
         0,
         0,
         0,
         0,
     },
     {
         84,  104, 101, 121, 32,  97,  108, 108, 32,  108, 111, 111,
         107, 32,  108, 105, 107, 101, 32,  97,  110, 116, 115, 32,
         102, 114, 111, 109, 32,  117, 112, 32,  104, 101, 114, 101,
         46,  0,   0,   0,   0,   0,   0,   0,   0,
     },
     PCOLOR_GREEN,
     0},
};

static engine::platform::Countdown<engine::platform::SystemTickSource>
    wwperson_timer;

void Start_WWChat(ColorListClass* playerlist) {
  char item[kGameListItemSize];
  int i = 0;
  //------------------------------------------------------------------------
  // Ensure a different sequence each time
  //------------------------------------------------------------------------
  TheScenario().sync_rng_.set_seed(
      static_cast<uint32_t>(engine::platform::RandomSeed()));

  //------------------------------------------------------------------------
  // Add myself to the player list
  //------------------------------------------------------------------------
#ifdef OLDWAY
  if (TheSession().House == HOUSE_GOOD) {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().Handle,
                   TextString(TXT_ALLIES));
  } else {
    absl::SNPrintF(item, sizeof(item), "%s\t%s", TheSession().Handle,
                   TextString(TXT_SOVIET));
  }
#else   // OLDWAY
  absl::SNPrintF(
      item, sizeof(item), "%s\t%s", TheSession().Handle,
      TextString(HouseTypeClass::As_Reference(TheSession().House).Full_Name()));
#endif  // OLDWAY
  playerlist->Add_Item(
      item, TheSession().ColorIdx == PCOLOR_DIALOG_BLUE
                ? &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE)
                : &ThePalettes().color_remaps().at(TheSession().ColorIdx));

  //------------------------------------------------------------------------
  // Add everyone else to the list
  //------------------------------------------------------------------------
  for (i = 0; i < std::ssize(WWPersons); i++) {
    //.....................................................................
    // Add the 1st entry to the list no matter what; for entries after the
    // 1st, only add the name if it's different from the previous name.
    //.....................................................................
    if (i == 0 || std::string_view(base::At(WWPersons, i).Name) !=
                      base::At(WWPersons, i - 1).Name) {
      base::At(WWPersons, i).Color = static_cast<PlayerColorType>(RandomPick(
          0,
          static_cast<int>(magic_enum::enum_values<PlayerColorType>().back()) -
              1));
      const HousesType house = PercentChance(50) ? HOUSE_GREECE : HOUSE_USSR;
      //			house =
      //(HousesType)RandomPick((int)HOUSE_GOOD,(int)HOUSE_BAD);
      if (!IsSovietHouse(house)) {
        absl::SNPrintF(item, sizeof(item), "%s\t%s",
                       base::At(WWPersons, i).Name, TextString(TXT_ALLIES));
      } else {
        absl::SNPrintF(item, sizeof(item), "%s\t%s",
                       base::At(WWPersons, i).Name, TextString(TXT_SOVIET));
      }
      playerlist->Add_Item(
          item,
          base::At(WWPersons, i).Color == PCOLOR_DIALOG_BLUE
              ? &ThePalettes().color_remaps().at(PCOLOR_REALLY_BLUE)
              : &ThePalettes().color_remaps().at(base::At(WWPersons, i).Color));
    } else if (i > 0) {
      //.....................................................................
      // If this entry's name is the same as the previous, copy the color
      // value from the previous entry.
      //.....................................................................
      base::At(WWPersons, i).Color = base::At(WWPersons, i - 1).Color;
    }
  }

  // wwperson_timer = 240;
  wwperson_timer.Set(RandomPick(90, 360));

}  // end of Start_WWChat

int Update_WWChat() {

  //------------------------------------------------------------------------
  // Do nothing if it's too soon.
  //------------------------------------------------------------------------
  if (wwperson_timer.HasTimeLeft()) {
    return 0;
  }

  // wwperson_timer = 240;
  wwperson_timer.Set(RandomPick(90, 360));

  //------------------------------------------------------------------------
  // Even after the timer's gone off, there's only a 1/8 chance we'll
  // print a message.
  //------------------------------------------------------------------------
  if (PercentChance(12)) {
    return 0;
  }

  //------------------------------------------------------------------------
  // Randomly select a message to "send"; ensure we pick a message that
  // hasn't been recently displayed.
  //------------------------------------------------------------------------
  const int j = sizeof(WWPersons) / sizeof(struct WWPerson);
  const int i = RandomPick(0, j - 1);
  if (engine::platform::SystemTicks() - base::At(WWPersons, i).LastTime <
          1800 &&
      base::At(WWPersons, i).LastTime != 0) {
    return 0;
  }

  TheSession().Messages.Add_Message(
      base::At(WWPersons, i).Name, 0, base::At(WWPersons, i).Phrase,
      base::At(WWPersons, i).Color, kTextFont, kTextFlags, -1);
  base::At(WWPersons, i).LastTime = engine::platform::SystemTicks();

  return 1;

}  // end of Update_WWChat

/*************************** end of netdlg.cpp *****************************/

}  // namespace ra
