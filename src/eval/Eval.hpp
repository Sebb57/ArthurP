/**
 * @file Eval.hpp
 * @brief position evaluator class
 *
 * @author Seb
 * @date 2026-11-27
**/

#ifndef EVAL_HPP_
#define EVAL_HPP_

#include "engine/Bitboard.hpp"
#include "engine/Types.hpp"
#include <algorithm>
#include <array>
#include <bit>

namespace eval {

namespace detail {

using Table = std::array<int, engine::SQUARE_COUNT>;

inline constexpr Table PAWN_MIDGAME = {
      0,   0,   0,   0,   0,   0,   0,   0,
     50,  50,  50,  50,  50,  50,  50,  50,
     10,  10,  20,  30,  30,  20,  10,  10,
      5,   5,  10,  25,  25,  10,   5,   5,
      0,   0,   0,  20,  20,   0,   0,   0,
      5,  -5, -10,   0,   0, -10,  -5,   5,
      5,  10,  10, -20, -20,  10,  10,   5,
      0,   0,   0,   0,   0,   0,   0,   0,
};

inline constexpr Table PAWN_ENDGAME = {
      0,   0,   0,   0,   0,   0,   0,   0,
     80,  80,  80,  80,  80,  80,  80,  80,
     50,  50,  50,  50,  50,  50,  50,  50,
     30,  30,  30,  30,  30,  30,  30,  30,
     15,  15,  15,  15,  15,  15,  15,  15,
      5,   5,   5,   5,   5,   5,   5,   5,
      0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,
};

inline constexpr Table KNIGHT = {
    -50, -40, -30, -30, -30, -30, -40, -50,
    -40, -20,   0,   0,   0,   0, -20, -40,
    -30,   0,  10,  15,  15,  10,   0, -30,
    -30,   5,  15,  20,  20,  15,   5, -30,
    -30,   0,  15,  20,  20,  15,   0, -30,
    -30,   5,  10,  15,  15,  10,   5, -30,
    -40, -20,   0,   5,   5,   0, -20, -40,
    -50, -40, -30, -30, -30, -30, -40, -50,
};

inline constexpr Table BISHOP = {
    -20, -10, -10, -10, -10, -10, -10, -20,
    -10,   0,   0,   0,   0,   0,   0, -10,
    -10,   0,   5,  10,  10,   5,   0, -10,
    -10,   5,   5,  10,  10,   5,   5, -10,
    -10,   0,  10,  10,  10,  10,   0, -10,
    -10,  10,  10,  10,  10,  10,  10, -10,
    -10,   5,   0,   0,   0,   0,   5, -10,
    -20, -10, -10, -10, -10, -10, -10, -20,
};

inline constexpr Table ROOK = {
      0,   0,   0,   0,   0,   0,   0,   0,
      5,  10,  10,  10,  10,  10,  10,   5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
      0,   0,   0,   5,   5,   0,   0,   0,
};

inline constexpr Table QUEEN = {
    -20, -10, -10,  -5,  -5, -10, -10, -20,
    -10,   0,   0,   0,   0,   0,   0, -10,
    -10,   0,   5,   5,   5,   5,   0, -10,
     -5,   0,   5,   5,   5,   5,   0,  -5,
      0,   0,   5,   5,   5,   5,   0,  -5,
    -10,   5,   5,   5,   5,   5,   0, -10,
    -10,   0,   5,   0,   0,   0,   0, -10,
    -20, -10, -10,  -5,  -5, -10, -10, -20,
};

inline constexpr Table KING_MIDGAME = {
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -20, -30, -30, -40, -40, -30, -30, -20,
    -10, -20, -20, -20, -20, -20, -20, -10,
     20,  20,   0,   0,   0,   0,  20,  20,
     20,  30,  10,   0,   0,  10,  30,  20,
};

inline constexpr Table KING_ENDGAME = {
    -50, -40, -30, -20, -20, -30, -40, -50,
    -30, -20, -10,   0,   0, -10, -20, -30,
    -30, -10,  20,  30,  30,  20, -10, -30,
    -30, -10,  30,  40,  40,  30, -10, -30,
    -30, -10,  30,  40,  40,  30, -10, -30,
    -30, -10,  20,  30,  30,  20, -10, -30,
    -30, -30,   0,   0,   0,   0, -30, -30,
    -50, -30, -30, -30, -30, -30, -30, -50,
};

inline constexpr std::array<Table, engine::PIECE_TYPE_COUNT> MIDGAME_TABLES = {PAWN_MIDGAME, KNIGHT, BISHOP, ROOK, QUEEN, KING_MIDGAME};
inline constexpr std::array<Table, engine::PIECE_TYPE_COUNT> ENDGAME_TABLES = {PAWN_ENDGAME, KNIGHT, BISHOP, ROOK, QUEEN, KING_ENDGAME};
inline constexpr std::array<int, engine::PIECE_TYPE_COUNT> PHASE_WEIGHTS = {0, 1, 1, 2, 4, 0};
inline constexpr int MAX_PHASE = 24;
inline constexpr int BISHOP_PAIR_MIDGAME = 30;
inline constexpr int BISHOP_PAIR_ENDGAME = 50;

[[nodiscard]] constexpr int tableIndex(engine::Color color, engine::Square sq)
{
    return color == engine::WHITE ? engine::makeSquare(engine::fileOf(sq), 7 - engine::rankOf(sq)) : sq;
}

} // namespace detail

class Evaluator {
public:
    Evaluator() = default;
    ~Evaluator() = default;

    [[nodiscard]] static int evaluate(const engine::Bitboard& board) {
        int midgame = 0;
        int endgame = 0;
        int phase = 0;

        for (int p = engine::WP; p <= engine::BK; p++) {
            const auto piece = static_cast<engine::Piece>(p);
            const engine::Color color = engine::pieceColor(piece);
            const engine::PieceType type = engine::pieceType(piece);
            const int sign = color == engine::WHITE ? 1 : -1;
            const engine::bitboardType pieces = board.getPieceBitboard(piece);

            for (const engine::Square sq : engine::squaresOf(pieces)) {
                const int index = detail::tableIndex(color, sq);

                midgame += sign * (engine::pieceValue(piece) + detail::MIDGAME_TABLES[type][index]);
                endgame += sign * (engine::pieceValue(piece) + detail::ENDGAME_TABLES[type][index]);
                phase += detail::PHASE_WEIGHTS[type];
            }
            if (type == engine::BISHOP && std::popcount(pieces) >= 2) {
                midgame += sign * detail::BISHOP_PAIR_MIDGAME;
                endgame += sign * detail::BISHOP_PAIR_ENDGAME;
            }
        }
        phase = std::min(phase, detail::MAX_PHASE);
        const int whiteScore = (midgame * phase + endgame * (detail::MAX_PHASE - phase)) / detail::MAX_PHASE;
        return board.getSideToMove() == engine::WHITE ? whiteScore : -whiteScore;
    }
};

} // namespace eval

#endif /* EVAL_HPP_ */
