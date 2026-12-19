#pragma once
// The generator's description of a BLOX tileset (spec 6.3): tile NUMBERS only, no pixels, no attributes. Generated
// into tileset_data.inc by tools/mapgen/derive_description.py (the owner's decision 2026-12-18: our own tables are
// committed). Attributes (drive / walk / build / sand) always come from the player's own TILEATRn.BIN.

#include "mapgen/mapgen.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace d2k::mapgen {

inline constexpr int kRockCliff = 1, kSandCliff = 2, kRockEdge = 3, kDuneEdge = 4;  // piece groups
inline constexpr std::uint16_t kFoldSand = 1000, kFoldRock = 1001;                  // pair-table classes

struct PieceRow {
    std::uint8_t group;
    char key;
    std::uint8_t var, w, h;
    std::uint16_t tiles[6];
    const char* around;  // per outer cell, in the order of Piece::around below
    std::uint8_t ports;  // edges where the cliff goes on: L 1, T 2, R 4, B 8
    bool joint, end;
    std::uint8_t weight;
};
struct NextRow {
    std::uint16_t from, to;
    std::int8_t dx, dy;
    std::uint8_t edge, weight;
};
struct DecorRow {
    std::uint8_t tileset, ground, w, h;  // ground 0 sand, 1 rock
    std::uint16_t tiles[12];
    std::uint8_t weight;
};

struct Piece {
    int index = 0, group = 0, var = 0, w = 1, h = 1, weight = 1, ports = 0;
    char key = 0;
    bool joint = false, end = false;
    std::uint16_t tiles[6]{};
    std::uint16_t tile(int i, int j) const { return tiles[j * w + i]; }
    struct Around {
        int dx, dy;
        char c;  // 'S' sand, 'R' rock, 'c' cliff, '?' any
    };
    std::vector<Around> around;
    struct Next {
        int to, dx, dy, edge, weight;
    };
    std::vector<Next> next;  // strongest first
};

struct Decoration {
    int ground = 0, w = 1, h = 1, weight = 1;
    std::uint16_t tiles[12]{};
    std::uint16_t tile(int i, int j) const { return tiles[j * w + i]; }
};

class TilesetDescription {
  public:
    static const TilesetDescription& get(Tileset);

    std::span<const std::uint16_t> plainSand() const;
    std::span<const std::uint16_t> plainRock() const;
    std::span<const std::uint16_t> plainDunes() const;
    std::span<const std::uint8_t> plainSandWeights() const;
    std::span<const std::uint8_t> plainRockWeights() const;
    std::span<const std::uint8_t> plainDuneWeights() const;

    const std::vector<Piece>& pieces() const { return pieces_; }
    // 1 x 1 border tiles of group 3 / 4 for a key ("3", "C", "E", "D", "1", "5", "Z", "B", "W", "R", "S", "F")
    const std::vector<const Piece*>& borders(int group, char key) const;
    // 2 x 2 diagonal border piece of group 3 / 4 for a key ('2', '4', 'Q', 'T', 'X', 'A', 'V', 'G'), or null
    const Piece* diagonal(int group, char key) const;
    const std::vector<Decoration>& decorations() const { return decor_; }

    // Tile pairs of the vocabulary (plain sand, rock and dunes, the pieces). Tiles outside the vocabulary are not
    // judged (true).
    bool okH(std::uint16_t left, std::uint16_t right) const;
    bool okV(std::uint16_t top, std::uint16_t bottom) const;
    bool inVocabulary(std::uint16_t t) const { return t < 800 && vocab_[t]; }
    std::uint16_t fold(std::uint16_t t) const;
    bool isPlainSand(std::uint16_t t) const { return t < 800 && cls_[t] == 1; }
    bool isPlainRock(std::uint16_t t) const { return t < 800 && cls_[t] == 2; }
    bool isPlainDune(std::uint16_t t) const { return t < 800 && cls_[t] == 3; }
    int pieceGroupOf(std::uint16_t t) const { return t < 800 ? group_[t] : 0; }  // first group listing the tile

  private:
    explicit TilesetDescription(Tileset);
    std::vector<Piece> pieces_;
    std::vector<Decoration> decor_;
    std::vector<std::vector<const Piece*>> borders_;  // [group 3/4][key index]
    std::uint8_t vocab_[800]{}, cls_[800]{}, group_[800]{};
};

}  // namespace d2k::mapgen
