#include "game2048.h"
#include <algorithm>
#include <stdexcept>

Game2048::Game2048(int size)
    : Game2048(size, std::random_device{}()) {}

Game2048::Game2048(int size, std::uint32_t seed)
    : m_n(size), m_score(0), m_rng(seed) {
    if (size < 1) {
        throw std::invalid_argument("board size must be positive");
    }
    m_board.assign(size, std::vector<int>(size, 0));
    reset();
}

void Game2048::reset() {
    m_score = 0;
    for (auto& row : m_board)
        std::fill(row.begin(), row.end(), 0);

    spawnRandomTile();
    spawnRandomTile();
}

bool Game2048::slideAndMergeRowLeft(std::vector<int>& row) {
    bool changed = false;
    std::vector<int> original = row;
    std::vector<int> tmp;
    tmp.reserve(m_n);
    for (int v : row) if (v != 0) tmp.push_back(v);
    std::vector<int> merged;
    merged.reserve(m_n);
    for (int i = 0; i < (int)tmp.size(); ++i) {
        if (i + 1 < (int)tmp.size() && tmp[i] == tmp[i + 1]) {
            int nv = tmp[i] * 2;
            merged.push_back(nv);
            m_score += nv;
            ++i;
        } else {
            merged.push_back(tmp[i]);
        }
    }
    row.assign(m_n, 0);
    for (int i = 0; i < (int)merged.size(); ++i)
        row[i] = merged[i];

    if (row != original) changed = true;
    return changed;
}

bool Game2048::move(Direction direction) {
    if (!slide(direction)) {
        return false;
    }
    spawnRandomTile();
    return true;
}

std::optional<Game2048> Game2048::previewMove(Direction direction) const {
    Game2048 preview = *this;
    if (!preview.slide(direction)) {
        return std::nullopt;
    }
    return preview;
}

bool Game2048::slide(Direction direction) {
    const bool vertical = direction == Direction::Up || direction == Direction::Down;
    const bool reversed = direction == Direction::Right || direction == Direction::Down;
    bool changed = false;
    std::vector<int> line(m_n);

    for (int i = 0; i < m_n; ++i) {
        auto tile = [&](int position) -> int& {
            const int j = reversed ? m_n - 1 - position : position;
            return vertical ? m_board[j][i] : m_board[i][j];
        };
        for (int j = 0; j < m_n; ++j) {
            line[j] = tile(j);
        }

        changed |= slideAndMergeRowLeft(line);

        for (int j = 0; j < m_n; ++j) {
            tile(j) = line[j];
        }
    }
    return changed;
}

void Game2048::spawnRandomTile() {
    std::vector<std::pair<int,int>> empties;
    empties.reserve(m_n*m_n);
    for (int r=0;r<m_n;++r)
        for (int c=0;c<m_n;++c)
            if (m_board[r][c]==0) empties.push_back({r,c});

    if (empties.empty()) return;

    std::uniform_int_distribution<int> posDist(0, (int)empties.size()-1);
    auto [r,c] = empties[posDist(m_rng)];

    std::uniform_int_distribution<int> valDist(1, 10);
    m_board[r][c] = (valDist(m_rng)==10) ? 4 : 2;
}

bool Game2048::isWin() const {
    for (auto& row : m_board)
        for (int v : row)
            if (v == 2048) return true;
    return false;
}

bool Game2048::canMergeOrMove() const {
    for (int r=0;r<m_n;++r){
        for (int c=0;c<m_n;++c){
            if (m_board[r][c]==0) return true;
            if (c+1<m_n && m_board[r][c]==m_board[r][c+1]) return true;
            if (r+1<m_n && m_board[r][c]==m_board[r+1][c]) return true;
        }
    }
    return false;
}

bool Game2048::isGameOver() const {
    return !canMergeOrMove();
}
