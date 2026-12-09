#pragma once
#include <cstdint>
#include <optional>
#include <random>
#include <vector>

enum class Direction { Left, Right, Up, Down };

class Game2048 {
public:
    Game2048(int size = 4);
    Game2048(int size, std::uint32_t seed);

    void reset();
    bool move(Direction direction);
    bool moveLeft() { return move(Direction::Left); }
    bool moveRight() { return move(Direction::Right); }
    bool moveUp() { return move(Direction::Up); }
    bool moveDown() { return move(Direction::Down); }
    std::optional<Game2048> previewMove(Direction direction) const;

    bool isWin() const;
    bool isGameOver() const;
    int  score() const { return m_score; }
    int  size()  const { return m_n; }

    int  at(int r, int c) const { return m_board[r][c]; }
    const std::vector<std::vector<int>>& board() const { return m_board; }

private:
    int m_n;
    int m_score;
    std::vector<std::vector<int>> m_board;

    std::mt19937 m_rng;

    bool slide(Direction direction);
    void spawnRandomTile();
    bool canMergeOrMove() const;
    bool slideAndMergeRowLeft(std::vector<int>& row);
};
