/*
**	Command & Conquer(tm)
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

/* $Header:   F:\projects\c&c\vcs\code\tdata.cpv   2.16   16 Oct 1995 16:52:04
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : TDATA.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : May 2, 1994 *
 *                                                                                             *
 *                  Last Update : May 8, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * TerrainTypeClass::Prep_For_Add -- Prepares to add terrain
 *object.                         * TerrainTypeClass::Display -- Display a
 *generic terrain object.                            *
 *   TerrainTypeClass::From_Name -- Convert name to terrain type. *
 *   TerrainTypeClass::Init -- Loads terrain object shape files. *
 *   TerrainTypeClass::Create_And_Place -- Creates and places terrain object on
 *map.           * TerrainTypeClass::Create_On_Of -- Creates a terrain object
 *from type.                     * TerrainTypeClass::TerrainTypeClass -- The
 *general constructor for the terrain type objects*
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

#include "absl/strings/match.h"
#include "base/bit.h"
#include "base/enum_array.h"
#include "base/pooled.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "game/sim/enums.h"
#include "td/core/const.h"
#include "td/core/defines.h"
#include "td/core/inline.h"
#include "td/map/world.h"
#include "td/objects/house.h"
#include "td/objects/object.h"
#include "td/objects/terrain.h"
#include "td/objects/type.h"
#include "td/startup/conquer.h"

namespace td {

#define TREE_NORMAL 600
// #define TREE_WEAK 400
// #define TREE_STRONG 800

static const int16_t List1[] = {0, REFRESH_EOL};
static const int16_t List000010[] = {MAP_CELL_W + 1, REFRESH_EOL};
static const int16_t List000011101000[] = {
    MAP_CELL_W, MAP_CELL_W + 1, MAP_CELL_W + 2, MAP_CELL_W * 2, REFRESH_EOL};
static const int16_t List00001[] = {4, REFRESH_EOL};
static const int16_t List000110[] = {MAP_CELL_W, MAP_CELL_W + 1, REFRESH_EOL};
static const int16_t List000111[] = {MAP_CELL_W, MAP_CELL_W + 1, MAP_CELL_W + 2,
                                     REFRESH_EOL};
static const int16_t List001011100110[] = {2,
                                           MAP_CELL_W,
                                           MAP_CELL_W + 1,
                                           MAP_CELL_W + 2,
                                           (MAP_CELL_W * 2) + 1,
                                           (MAP_CELL_W * 2) + 2,
                                           REFRESH_EOL};
static const int16_t List0010[] = {MAP_CELL_W, REFRESH_EOL};
static const int16_t List0011[] = {MAP_CELL_W, MAP_CELL_W + 1, REFRESH_EOL};
static const int16_t List001[] = {2, REFRESH_EOL};
static const int16_t List010110[] = {1, MAP_CELL_W, MAP_CELL_W + 1,
                                     REFRESH_EOL};
static const int16_t List01[] = {1, REFRESH_EOL};
static const int16_t List1001[] = {0, MAP_CELL_W + 1, REFRESH_EOL};
static const int16_t List101001[] = {0, 2, MAP_CELL_W + 2, REFRESH_EOL};
static const int16_t List10[] = {0, REFRESH_EOL};
static const int16_t List110000011001[] = {
    0, 1, MAP_CELL_W + 3, MAP_CELL_W * 2, (MAP_CELL_W * 2) + 3, REFRESH_EOL};
static const int16_t List110000[] = {0, 1, REFRESH_EOL};
static const int16_t List110001[] = {0, 1, MAP_CELL_W + 2, REFRESH_EOL};
static const int16_t List1100[] = {0, 1, REFRESH_EOL};
static const int16_t List110110[] = {0, 1, MAP_CELL_W, MAP_CELL_W + 1,
                                     REFRESH_EOL};
static const int16_t List1101[] = {0, 1, MAP_CELL_W + 1, REFRESH_EOL};
static const int16_t List111000010110[] = {0,
                                           1,
                                           2,
                                           MAP_CELL_W + 3,
                                           (MAP_CELL_W * 2) + 1,
                                           (MAP_CELL_W * 2) + 2,
                                           REFRESH_EOL};
static const int16_t List111001[] = {0, 1, 2, MAP_CELL_W + 2, REFRESH_EOL};
static const int16_t List111101[] = {
    0, 1, 2, MAP_CELL_W, MAP_CELL_W + 2, REFRESH_EOL};
static const int16_t List11110[] = {0, 1, 2, 3, REFRESH_EOL};

static const TerrainTypeClass Tree1Class(
    TERRAIN_TREE1, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(11, 41),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T01", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree2Class(
    TERRAIN_TREE2, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(11, 44),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T02", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree3Class(
    TERRAIN_TREE3, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(12, 45),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T03", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree4Class(
    TERRAIN_TREE4, kTheaterFlagDesert,
    XYP_Coord(8, 9),  // Center base coordinate offset.
    false,            // Spawns Tiberium spontaneously?
    true,             // Does it have destruction animation?
    false,            // Does it have transformation (blossom tree) anim?
    true,             // Does it catch fire?
    false,            // Is this object crushable by heavy vehicles?
    false,            // Can this object be selected by the player?
    false,            // Can it be the target of a move or attack order?
    true,             // Don't make a big deal about it if it gets destroyed?
    false,            // Is it immune to normal combat damage?
    "T04", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List1, {});

static const TerrainTypeClass Tree5Class(
    TERRAIN_TREE5, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(15, 41),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T05", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree6Class(
    TERRAIN_TREE6, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(16, 37),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T06", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree7Class(
    TERRAIN_TREE7, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(15, 41),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T07", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree8Class(
    TERRAIN_TREE8,
    kTheaterFlagWinter | kTheaterFlagTemperate | kTheaterFlagDesert,
    XYP_Coord(14, 22),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T08", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List10, List01);

static const TerrainTypeClass Tree9Class(
    TERRAIN_TREE9, kTheaterFlagDesert,
    XYP_Coord(11, 22),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T09", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List10, List01);

static const TerrainTypeClass Tree10Class(
    TERRAIN_TREE10, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(25, 43),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T10", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0011, List1100);

static const TerrainTypeClass Tree11Class(
    TERRAIN_TREE11, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(23, 44),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T11", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0011, List1100);

static const TerrainTypeClass Tree12Class(
    TERRAIN_TREE12, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(14, 36),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T12", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree13Class(
    TERRAIN_TREE13, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(19, 40),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T13", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1101);

static const TerrainTypeClass Tree14Class(
    TERRAIN_TREE14, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(19, 40),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T14", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0011, List1100);

static const TerrainTypeClass Tree15Class(
    TERRAIN_TREE15, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(19, 40),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T15", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0011, List1100);

static const TerrainTypeClass Tree16Class(
    TERRAIN_TREE16, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(13, 36),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T16", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree17Class(
    TERRAIN_TREE17, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(18, 44),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T17", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010, List1001);

static const TerrainTypeClass Tree18Class(
    TERRAIN_TREE18, kTheaterFlagDesert,
    XYP_Coord(33, 40),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    true,               // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    true,               // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    false,              // Is it immune to normal combat damage?
    "T18", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List000010, List111101);

static const TerrainTypeClass Split1Class(
    TERRAIN_BLOSSOMTREE1, kTheaterFlagTemperate | kTheaterFlagWinter,
    XYP_Coord(18, 44),  // Center base coordinate offset.
    true,               // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    true,               // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "SPLIT2", TXT_BLOSSOM_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010,
    List1101);

static const TerrainTypeClass Split2Class(
    TERRAIN_BLOSSOMTREE2,
    kTheaterFlagTemperate | kTheaterFlagWinter | kTheaterFlagDesert,
    XYP_Coord(18, 44),  // Center base coordinate offset.
    true,               // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    true,               // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "SPLIT3", TXT_BLOSSOM_TREE, TREE_NORMAL, game::ARMOR_WOOD, List0010,
    List1101);

static const TerrainTypeClass Clump1Class(
    TERRAIN_CLUMP1, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(28, 41),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "TC01", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List000110, List110001);

static const TerrainTypeClass Clump2Class(
    TERRAIN_CLUMP2, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(38, 41),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "TC02", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List010110, List101001);

static const TerrainTypeClass Clump3Class(
    TERRAIN_CLUMP3, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(33, 35),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "TC03", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List110110, List001);

static const TerrainTypeClass Clump4Class(
    TERRAIN_CLUMP4, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(44, 49),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "TC04", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List000011101000,
    List111000010110);

static const TerrainTypeClass Clump5Class(
    TERRAIN_CLUMP5, kTheaterFlagWinter | kTheaterFlagTemperate,
    XYP_Coord(49, 58),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "TC05", TXT_TREE, TREE_NORMAL, game::ARMOR_WOOD, List001011100110,
    List110000011001);

static const TerrainTypeClass Rock1Class(
    TERRAIN_ROCK1, kTheaterFlagDesert,
    XYP_Coord(33, 41),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "ROCK1", TXT_ROCK, 1000, game::ARMOR_STEEL, List0011, List111001);

static const TerrainTypeClass Rock2Class(
    TERRAIN_ROCK2, kTheaterFlagDesert,
    XYP_Coord(24, 23),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "ROCK2", TXT_ROCK, 1000, game::ARMOR_STEEL, List1100, List001);

static const TerrainTypeClass Rock3Class(
    TERRAIN_ROCK3, kTheaterFlagDesert,
    XYP_Coord(20, 39),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "ROCK3", TXT_ROCK, 1000, game::ARMOR_STEEL, List000110, List110001);

static const TerrainTypeClass Rock4Class(
    TERRAIN_ROCK4, kTheaterFlagDesert,
    XYP_Coord(12, 20),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "ROCK4", TXT_ROCK, 1000, game::ARMOR_STEEL, List10, List01);

static const TerrainTypeClass Rock5Class(
    TERRAIN_ROCK5, kTheaterFlagDesert,
    XYP_Coord(17, 19),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "ROCK5", TXT_ROCK, 1000, game::ARMOR_STEEL, List10, List01);

static const TerrainTypeClass Rock6Class(
    TERRAIN_ROCK6, kTheaterFlagDesert,
    XYP_Coord(28, 40),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "ROCK6", TXT_ROCK, 1000, game::ARMOR_STEEL, List000111, List110000);

static const TerrainTypeClass Rock7Class(
    TERRAIN_ROCK7, kTheaterFlagDesert,
    XYP_Coord(57, 22),  // Center base coordinate offset.
    false,              // Spawns Tiberium spontaneously?
    false,              // Does it have destruction animation?
    false,              // Does it have transformation (blossom tree) anim?
    false,              // Does it catch fire?
    false,              // Is this object crushable by heavy vehicles?
    false,              // Can this object be selected by the player?
    false,              // Can it be the target of a move or attack order?
    true,               // Don't make a big deal about it if it gets destroyed?
    true,               // Is it immune to normal combat damage?
    "ROCK7", TXT_ROCK, 1000, game::ARMOR_STEEL, List11110, List00001);

const base::EnumArray<TerrainType, const TerrainTypeClass*, kTerrainCount>
    TerrainTypeClass::Pointers = {
        &Tree1Class,   //	TERRAIN_TREE1
        &Tree2Class,   //	TERRAIN_TREE2
        &Tree3Class,   //	TERRAIN_TREE3
        &Tree4Class,   //	TERRAIN_TREE4
        &Tree5Class,   //	TERRAIN_TREE5
        &Tree6Class,   //	TERRAIN_TREE6
        &Tree7Class,   //	TERRAIN_TREE7
        &Tree8Class,   //	TERRAIN_TREE8
        &Tree9Class,   //	TERRAIN_TREE9
        &Tree10Class,  //	TERRAIN_TREE10
        &Tree11Class,  //	TERRAIN_TREE11
        &Tree12Class,  //	TERRAIN_TREE12
        &Tree13Class,  //	TERRAIN_TREE13
        &Tree14Class,  //	TERRAIN_TREE14
        &Tree15Class,  //	TERRAIN_TREE15
        &Tree16Class,  //	TERRAIN_TREE16
        &Tree17Class,  //	TERRAIN_TREE17
        &Tree18Class,  //	TERRAIN_TREE18
        &Split1Class,  // TERRAIN_BLOSSOMTREE1
        &Split2Class,  // TERRAIN_BLOSSOMTREE2
        &Clump1Class,  //	TERRAIN_CLUMP1
        &Clump2Class,  //	TERRAIN_CLUMP2
        &Clump3Class,  //	TERRAIN_CLUMP3
        &Clump4Class,  //	TERRAIN_CLUMP4
        &Clump5Class,  //	TERRAIN_CLUMP5
        &Rock1Class,   //	TERRAIN_ROCK1
        &Rock2Class,   //	TERRAIN_ROCK2
        &Rock3Class,   //	TERRAIN_ROCK3
        &Rock4Class,   //	TERRAIN_ROCK4
        &Rock5Class,   //	TERRAIN_ROCK5
        &Rock6Class,   //	TERRAIN_ROCK6
        &Rock7Class    //	TERRAIN_ROCK7
};

/***********************************************************************************************
 * TerrainTypeClass::TerrainTypeClass -- The general constructor for the terrain
 *type objects. *
 *                                                                                             *
 *    This is the constructor for terrain type objects. It is only used to
 *construct the       * static (constant) terrain type objects. *
 *                                                                                             *
 * INPUT:   see below.. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/19/1994 JLB : Created. *
 *=============================================================================================*/
TerrainTypeClass::TerrainTypeClass(
    TerrainType terrain, int theater, Coordinate centerbase, bool is_spawn,
    bool is_destroyable, bool is_transformable, bool is_flammable,
    bool is_crushable, bool is_selectable, bool is_legal_target,
    bool is_insignificant, bool is_immune, const char* ininame, int fullname,
    int16_t strength, game::ArmorType armor, std::span<const int16_t> occupy,
    std::span<const int16_t> overlap) noexcept
    : ObjectTypeClass(true, is_flammable, is_crushable, true, is_selectable,
                      is_legal_target, is_insignificant, is_immune, fullname,
                      ininame, armor, strength),
      Type(terrain),
      IsDestroyable(is_destroyable),
      IsTransformable(is_transformable),
      IsTiberiumSpawn(is_spawn),
      CenterBase(centerbase),
      Theater(static_cast<unsigned char>(theater)),
      Occupy(occupy),
      Overlap(overlap) {}

/***********************************************************************************************
 * TerrainTypeClass::Init -- Loads terrain object shape files. *
 *                                                                                             *
 *    This routine is used to load up the terrain object shape files. * The
 *shape files loaded depends on theater. *
 *                                                                                             *
 * INPUT:   theater  -- The theater to load the terrain shape data for. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/16/1994 JLB : Created. *
 *=============================================================================================*/
void TerrainTypeClass::Init(TheaterType theater) {
  if (theater != TheWorld().last_theater()) {
    for (TerrainType index = TERRAIN_TREE1; index < TERRAIN_COUNT; index++) {
      const TerrainTypeClass& terrain = As_Reference(index);

      /*
      **	Clear any existing shape pointer. All terrain is theater
      *specific, thus if *	it isn't loaded in this routine, it shouldn't
      *exist at all.
      */
      terrain.Set_Image_Data({});

      if ((terrain.Theater & base::Bit<uint8_t>(theater)) != 0) {
        /*
        **	Load in the appropriate object shape data.
        */
        const auto fullname =
            std::filesystem::path(terrain.IniName)
                .replace_extension(Theaters.at(theater).Suffix)
                .string();
        terrain.Set_Image_Data(MixArchive::RetrieveData(fullname));

        terrain.Set_Radar_Icon(
            Get_Radar_Icon(terrain.Get_Image_Data(), 0, 1, 3));
      }
    }
  }
}

/***********************************************************************************************
 * TerrainTypeClass::From_Name -- Convert name to terrain type. *  * This
 *routine is used to convert a text name into the matching * terrain type
 *number. This is used during scenario initialization.                        *
 *                                                                                             *
 * INPUT:   name  -- The name to convert. *
 *                                                                                             *
 * OUTPUT:  Returns the TerrainType that matches the name specified. If * no
 *match was found, then TERRAIN_NONE is returned. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/16/1994 JLB : Created. *
 *=============================================================================================*/
TerrainType TerrainTypeClass::From_Name(std::string_view name) {
  if (!name.empty()) {
    for (TerrainType index = TERRAIN_TREE1; index < TERRAIN_COUNT; index++) {
      if (absl::EqualsIgnoreCase(name, Pointers.at(index)->IniName)) {
        return index;
      }
    }
  }
  return TERRAIN_NONE;
}

/***********************************************************************************************
 * TerrainTypeClass::Display -- Display a generic terrain object. *
 *                                                                                             *
 *    This routine is used to display a generic terrain object. Typical * use is
 *during scenario editing. *
 *                                                                                             *
 * INPUT:   x,y   -- Pixel coordinates to display object at (centered). *
 *                                                                                             *
 *          window-- The window to display the object within. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/16/1994 JLB : Created. *
 *=============================================================================================*/
void TerrainTypeClass::Display(PixelView& view, int x, int y,
                               WindowNumberType window,
                               HousesType /*unused*/) const {
  CC_Draw_Shape(view, Get_Image_Data(), 0, x, y, window,
                engine::gfx::ShapeFlags::kCentered);
}

/***********************************************************************************************
 * TerrainTypeClass::Prep_For_Add -- Prepares to add terrain object. *
 *                                                                                             *
 *    Submits all of the valid terrain objects to the scenario editor for
 *possible selection   * and subsequent placement on the map. All terrain
 *objects, that have a valid shape        * file available, are added. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/23/1994 JLB : Created. *
 *=============================================================================================*/
void TerrainTypeClass::Prep_For_Add() {
  for (TerrainType index = TERRAIN_TREE1; index < TERRAIN_COUNT; index++) {
    if (!As_Reference(index).Get_Image_Data().empty()) {
      TheMap().Add_To_List(&As_Reference(index));
    }
  }
}

/***********************************************************************************************
 * TerrainTypeClass::Create_And_Place -- Creates and places terrain object on
 *map.             *
 *                                                                                             *
 *    This support routine is used by the scenario editor to add a terrain
 *object to the map.  *
 *                                                                                             *
 * INPUT:   cell  -- The cell to place the terrain object in. *
 *                                                                                             *
 * OUTPUT:  bool; Was the placement successful? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/28/1994 JLB : Created. *
 *=============================================================================================*/
bool TerrainTypeClass::Create_And_Place(Cell cell,
                                        HousesType /*unused*/) const {
  return base::NewPooled<TerrainClass>(Type, cell) != nullptr;
}

/***********************************************************************************************
 * TerrainTypeClass::Create_On_Of -- Creates a terrain object from type. *
 *                                                                                             *
 *    This is used to create a terrain object by using the terrain type as a
 *guide. This       * routine is typically used by the scenario editor in order
 *to place a terrain object      * onto the map. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the created terrain object or NULL if one
 *couldn't be    * created. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/19/1994 JLB : Created. *
 *=============================================================================================*/
ObjectClass* TerrainTypeClass::Create_One_Of(HouseClass* /*unused*/) const {
  return base::NewPooled<TerrainClass>(Type);
}

std::span<const int16_t> TerrainTypeClass::Occupy_List(
    bool /*placement*/) const {
  if (!Occupy.empty()) {
    return Occupy;
  }

  static const int16_t _simple[1] = {REFRESH_EOL};
  return _simple;
}

std::span<const int16_t> TerrainTypeClass::Overlap_List() const {
  if (!Overlap.empty()) {
    return Overlap;
  }

  static const int16_t _simple[1] = {REFRESH_EOL};
  return _simple;
}

}  // namespace td
