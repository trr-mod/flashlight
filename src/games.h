// What the mod knows of each game: addresses in its DLL (offsets from where it is loaded). The structures behind them are the same
// in the three games. For Steam build 25209630: tomb1.dll with SHA-256 979990f9...1687, tomb2.dll with c91e8fe7...3d1a, tomb3.dll
// with 067a1861...2e30; for GOG build 60089001912254513: 5bb06d27...2d3b, 961b9e39...ee46, 76f41250...b964; and for the Gold Edition
// 1.5.3: 409a9010...a4cf, 81257977...914c, 26590be8...6d6b. The loader starts no mod with any other build.
// TR1's come from Tomb Raider Remastered Remastered (src/game_tr1.h; linerec, MIT), found there by reverse engineering; those
// of TR2 and TR3 were found by comparing the DLLs, which are built from much the same code.
// GOG's game is the same code built into other files: the structures are the same, the addresses are not. Its own were found by
// comparing its DLLs with Steam's, function by function, and checked against the names in the PDB files it comes with.
// The Gold Edition is a mod that replaces the three DLLs and the exe with its own: Steam's files with its code added behind them.
// Its tomb1.dll is Steam's of this build, so that everything is where it is there; its tomb2.dll and tomb3.dll are those of an
// older one (July 2026), with other addresses: found by comparing them with Steam's and with GOG's, which had to agree. It also
// brings shaders of its own: what the light needs of them is in shaders.cpp and gl.cpp.
#pragma once
#include <cstdint>

#include "../sdk/trml.h"

namespace tomb {

// The exe's table of callbacks and shared fields: one for the three games.
constexpr uint32_t IFACE_SYNC = 0x80;             // int (int32* frac): ends the frame; returns the ticks to run before the next one,
                                                  // and how far that is between the last two ticks (0..256)
// ROOM. Its sectors: (xi, zi) is number zi + xi * ROOM_NZ, 1024 units each.
constexpr uint32_t ROOM_SIZE      = 0xA8;
constexpr uint32_t ROOM_PORTALS   = 0x08;         // int16 how many, then PORTAL[]: the openings to other rooms, as the pictures see them
constexpr uint32_t ROOM_SECTORS   = 0x10;         // SECTOR*
constexpr uint32_t ROOM_X         = 0x28;         // int32: the world position of the grid's corner
constexpr uint32_t ROOM_Z         = 0x30;         // int32
constexpr uint32_t ROOM_NZ        = 0x3C;         // int16
constexpr uint32_t ROOM_NX        = 0x3E;         // int16
constexpr uint32_t ROOM_ITEM_LIST = 0x60;         // int16: the first item in the room, -1 none
// SECTOR. Heights in clicks of 256 units, growing downward; floor -127 = a wall. One that leads into another room (its floor data says
// so) may have any heights: only those of the other room count. A shut door makes its sectors walls that lead nowhere, until it opens.
constexpr uint32_t SECTOR_STRIDE   = 0x0C;
constexpr uint32_t SECTOR_FD_INDEX = 0x00;        // uint16 into the floor data, 0 = none
constexpr uint32_t SECTOR_PIT      = 0x08;        // uint8: the room below, 255 none
constexpr uint32_t SECTOR_FLOOR    = 0x09;        // int8
constexpr uint32_t SECTOR_SKY      = 0x0A;        // uint8: the room above, 255 none
constexpr uint32_t SECTOR_CEILING  = 0x0B;        // int8
constexpr int8_t   SECTOR_WALL     = -127;
// PORTAL: int16 the room it leads to, the way it faces (x, y, z: into its own room), four corners (x, y, z; x and z from the room's).
constexpr uint32_t PORTAL_SIZE     = 0x20;
constexpr uint32_t PORTAL_FACES    = 0x02;
constexpr uint32_t PORTAL_CORNERS  = 0x08;
// ITEM
constexpr uint32_t ITEM_STRIDE    = 0xE50;
constexpr uint32_t ITEM_OBJECT    = 0x10;         // int16
constexpr uint32_t ITEM_ROOM      = 0x1C;         // int16
constexpr uint32_t ITEM_NEXT_ITEM = 0x1E;         // int16: the next one in the room
constexpr uint32_t ITEM_POS_X     = 0x58;         // int32; y grows downward
constexpr uint32_t ITEM_POS_Y     = 0x5C;
constexpr uint32_t ITEM_POS_Z     = 0x60;
constexpr uint32_t ITEM_ROT_X     = 0x64;         // int16: 65536 = 360 degrees, + = looking up
constexpr uint32_t ITEM_ROT_Y     = 0x66;         // int16: 0 = +z, 0x4000 = +x
// How each joint was last drawn: int32[12], three rows of (the rotation in 1/16384, the place << 14), from the item's position.
constexpr uint32_t ITEM_JOINTS    = 0x820;
constexpr uint32_t JOINT_STRIDE   = 0x30;
constexpr int      JOINT_TORSO    = 7;            // Lara's; its x goes to her right, y down, z forward

struct Game {
    uint32_t bit;                  // TRML_GAME_TR1...
    uint32_t lara_item;            // ITEM*, null between levels
    uint32_t iface;                // the exe's table
    uint32_t room_count;           // int16
    uint32_t rooms;                // ROOM*
    uint32_t floor_data;           // uint16*
    uint32_t items;                // ITEM*
    int16_t doors;                 // the first of the eight kinds of doors
    uint32_t camera_pos;           // int32 x, y, z
    uint32_t camera_target;        // int32 x, y, z: what it looks at
    uint32_t frame_frac;           // int32 0..256: how far the picture is from the last tick but one to the last
};

inline constexpr Game TR1 = {TRML_GAME_TR1, 0x33EA90, 0x420D70, 0x420C30, 0x420D68, 0x420A60, 0x420D78, 57, 0x420C40, 0x420C50, 0x2CB8D8};
inline constexpr Game TR2 = {TRML_GAME_TR2, 0x37CBB0, 0x434EB0, 0x434D30, 0x45EEE0, 0x434B58, 0x532700, 106, 0x434E20, 0x434E30, 0x309A58};
inline constexpr Game TR3 = {TRML_GAME_TR3, 0x3D6AD0, 0x496C58, 0x495E30, 0x496D00, 0x495C58, 0x4C0D28, 131, 0x496C80, 0x496C90, 0x363904};
// GOG's: all but the addresses is as in Steam's.
inline constexpr Game TR1_GOG = [] {
    Game g = TR1;
    g.lara_item = 0x33DB50; g.iface = 0x41FE30; g.room_count = 0x41FCF0; g.rooms = 0x41FE28; g.floor_data = 0x41FB20; g.items = 0x41FE38;
    g.camera_pos = 0x41FD00; g.camera_target = 0x41FD10; g.frame_frac = 0x2CA998;
    return g;
}();
inline constexpr Game TR2_GOG = [] {
    Game g = TR2;
    g.lara_item = 0x37BC70; g.iface = 0x433F70; g.room_count = 0x433DF0; g.rooms = 0x45DFA0; g.floor_data = 0x433C18; g.items = 0x5317C0;
    g.camera_pos = 0x433EE0; g.camera_target = 0x433EF0; g.frame_frac = 0x308B18;
    return g;
}();
inline constexpr Game TR3_GOG = [] {
    Game g = TR3;
    g.lara_item = 0x3D3B90; g.iface = 0x493D18; g.room_count = 0x492EF0; g.rooms = 0x493DC0; g.floor_data = 0x492D18; g.items = 0x4BDDE8;
    g.camera_pos = 0x493D40; g.camera_target = 0x493D50; g.frame_frac = 0x3609C4;
    return g;
}();
// The Gold Edition's: Tomb Raider I is where Steam's has it, II and III are not.
inline constexpr Game TR1_GOLD = TR1;
inline constexpr Game TR2_GOLD = [] {
    Game g = TR2;
    g.lara_item = 0x37AE30; g.iface = 0x433130; g.room_count = 0x432FB0; g.rooms = 0x45D160; g.floor_data = 0x432DD8; g.items = 0x530980;
    g.camera_pos = 0x4330A0; g.camera_target = 0x4330B0; g.frame_frac = 0x307CD8;
    return g;
}();
inline constexpr Game TR3_GOLD = [] {
    Game g = TR3;
    g.lara_item = 0x3D4D30; g.iface = 0x494EB8; g.room_count = 0x494090; g.rooms = 0x494F60; g.floor_data = 0x493EB8; g.items = 0x4BEF88;
    g.camera_pos = 0x494EE0; g.camera_target = 0x494EF0; g.frame_frac = 0x361B64;
    return g;
}();
// The one that runs: trml::game() and trml::build() say which.
constexpr const Game& game(uint32_t bit, uint32_t build) {
    const bool gog = build == TRML_BUILD_GOG, gold = build == TRML_BUILD_GOLD;
    return bit == TRML_GAME_TR3   ? (gog ? TR3_GOG : gold ? TR3_GOLD : TR3)
           : bit == TRML_GAME_TR2 ? (gog ? TR2_GOG : gold ? TR2_GOLD : TR2)
                                  : (gog ? TR1_GOG : gold ? TR1_GOLD : TR1);
}

}  // namespace tomb
