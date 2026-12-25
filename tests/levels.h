// A level file of an original game (.PHD, .TR2; Tomb Raider III's too are .TR2) laid out in memory the way the running game has it
// (src/games.h): only what the mod reads. From tr-mod-map (tests/levels.h).
#pragma once
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include "../src/games.h"

template <class T> void put(uint8_t* p, size_t off, T v) { memcpy(p + off, &v, sizeof(T)); }

// An opening between two rooms, as the pictures see it: how it is in the file and in memory.
struct Portal { int16_t to, normal[3], at[4][3]; };
struct Face { int16_t at[4][3]; int corners; };     // of a room's own shape, from its corner (y: of the world)
struct LevelFile {
    std::vector<std::vector<uint8_t>> portals;      // of each room: how many (int16), then they
    std::vector<std::vector<Face>> faces;
    std::vector<uint8_t> rooms;
    std::vector<std::vector<uint8_t>> sectors;
    std::vector<uint16_t> floor_data;
    int room_count = 0;
    int x = 0, y = 0, z = 0, room = -1;      // where Lara starts

    bool load(const char* path) {
        std::ifstream f(path, std::ios::binary);
        d_.assign(std::istreambuf_iterator<char>(f), {});
        at_ = 0;
        const uint32_t version = get<uint32_t>();
        const bool third = version == 0xFF180038 || version == 0xFF180034, second = version == 0x2D || third;   // (much of it is the same)
        if (version != 0x20 && !second) return false;
        if (second) {
            skip(768 + 1024);                 // palettes
            many(65536 + 131072);             // textures, in 8 and 16 bits
        } else {
            many(65536);
        }
        skip(4);
        room_count = get<uint16_t>();
        rooms.assign(static_cast<size_t>(room_count) * tomb::ROOM_SIZE, 0);
        sectors.resize(static_cast<size_t>(room_count));
        portals.resize(sectors.size()), faces.resize(sectors.size());
        for (int i = 0; i < room_count; ++i) {
            uint8_t* r = rooms.data() + static_cast<size_t>(i) * tomb::ROOM_SIZE;
            put(r, tomb::ROOM_X, get<int32_t>());
            put(r, tomb::ROOM_Z, get<int32_t>());
            skip(8);
            const size_t mesh = at_ + 4;
            many(2);
            shape(mesh, second ? 12 : 8, &faces[i]);
            const size_t open = 2 + sizeof(Portal) * at<uint16_t>(at_);
            if (at_ + open > d_.size()) return false;
            portals[i].assign(d_.begin() + std::ptrdiff_t(at_), d_.begin() + std::ptrdiff_t(at_ + open));
            skip(open);
            put(r, tomb::ROOM_PORTALS, portals[i].data());
            const int nz = get<uint16_t>(), nx = get<uint16_t>();
            put(r, tomb::ROOM_NZ, static_cast<int16_t>(nz));
            put(r, tomb::ROOM_NX, static_cast<int16_t>(nx));
            auto& s = sectors[i];
            s.assign(static_cast<size_t>(nx) * nz * tomb::SECTOR_STRIDE, 0);
            for (int k = 0; k < nx * nz; ++k) {
                uint8_t* p = s.data() + static_cast<size_t>(k) * tomb::SECTOR_STRIDE;
                put(p, tomb::SECTOR_FD_INDEX, get<uint16_t>());
                skip(2);
                for (const uint32_t o : {tomb::SECTOR_PIT, tomb::SECTOR_FLOOR, tomb::SECTOR_SKY, tomb::SECTOR_CEILING}) put(p, o, get<uint8_t>());
            }
            put(r, tomb::ROOM_SECTORS, s.data());
            skip(third ? 4 : second ? 6 : 2);     // its light
            skip(size_t(second ? 24 : 18) * get<uint16_t>());   // lights
            skip(size_t(second ? 20 : 18) * get<uint16_t>());   // statics
            skip(4);
            skip(third ? 3 : 0);                  // the kind of water, the echo
        }
        floor_data.resize(get<uint32_t>());
        if (at_ + floor_data.size() * 2 > d_.size()) return false;
        memcpy(floor_data.data(), d_.data() + at_, floor_data.size() * 2);
        skip(floor_data.size() * 2);
        // meshes, pointers, animations, changes, dispatches, commands, trees, frames, objects, statics, textures, sprites,
        // sequences, cameras, sound sources
        // (in TR3 the textures come after the animated ones)
        for (const size_t size : {2, 4, 32, 6, 8, 2, 4, 2, 18, 32, 20, 16, 8, 16, 16})
            if (!third || size != 20) many(size);
        const size_t boxes = get<uint32_t>();
        skip(boxes * (second ? 8 : 20));
        many(2);                              // overlaps
        skip(boxes * (second ? 20 : 12));     // zones
        many(2);                              // animated textures
        if (third) many(20);
        const int item_count = static_cast<int>(get<uint32_t>());
        if (item_count > 1024) return false;
        for (int i = 0; i < item_count; ++i) {
            const auto object = get<int16_t>(), in = get<int16_t>();
            const auto px = get<int32_t>(), py = get<int32_t>(), pz = get<int32_t>();
            skip(second ? 8 : 6);
            if (in < 0 || in >= room_count) return false;
            if (object == 0) x = px, y = py, z = pz, room = in;
        }
        return room >= 0 && at_ <= d_.size();
    }

private:
    template <class T> T at(size_t where) const {
        T v = {};
        if (where + sizeof v <= d_.size()) memcpy(&v, d_.data() + where, sizeof v);
        return v;
    }
    void shape(size_t p, size_t each, std::vector<Face>* out) const {      // corners, squares, triangles
        const size_t corners = p + 2;
        p = corners + each * at<uint16_t>(p);
        for (int n = 4; n >= 3; --n) {
            const int many = at<uint16_t>(p);
            p += 2;
            for (int i = 0; i < many && p < d_.size(); ++i, p += size_t(n) * 2 + 2) {
                Face f = {{}, n};
                for (int k = 0; k < n; ++k)
                    for (int a = 0; a < 3; ++a) f.at[k][a] = at<int16_t>(corners + each * at<uint16_t>(p + size_t(k) * 2) + size_t(a) * 2);
                out->push_back(f);
            }
        }
    }
    template <class T> T get() {
        T v = {};
        if (at_ + sizeof v <= d_.size()) memcpy(&v, d_.data() + at_, sizeof v);
        at_ += sizeof v;
        return v;
    }
    void skip(size_t n) { at_ += n; }
    void many(size_t each) { const size_t n = get<uint32_t>(); skip(n * each); }
    std::vector<uint8_t> d_;
    size_t at_ = 0;
};
