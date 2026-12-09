# 2048 — Qt Widgets (C++) with AI Training

Classic 2048 game implemented in C++ using Qt Widgets, featuring
both manual gameplay and an AI training mode based on population-based learning.

The project follows a clean MVC-style architecture:
- game logic implemented in a standalone model
- rendering handled by a custom QWidget
- user input managed by the main window

In addition to manual play, the application includes an AI mode where
an agent learns to play the game through population-based training
(genetic algorithm–style evolution).

---

## Features
- Qt Widgets GUI
- Object-oriented game model (Game2048)
- Clear separation between model, view, and controller
- Manual gameplay mode
- AI training mode with population-based learning
- Score tracking
- Win (2048) prompt with option to continue
- Game-over detection
- Keyboard controls: arrow keys / W, A, S, D
- Clean build artifacts ignored via .gitignore

---

## AI Training Mode

The project includes an optional AI mode where the game is played automatically
by an agent trained using population-based techniques inspired by
genetic algorithms.

### AI Approach
- Each agent evaluates the board state using heuristic features
- A population of agents is trained over multiple generations
- Each generation ranks agents by mean score across 10 games. Every agent plays the same set of seeds.
- The top agent is compared with the saved champion on 10 separate validation seeds.
- The champion is saved in `population_state.txt` and is used for AI moves on the main board.
- Closing the population window stops training. Reopening it resumes from the last saved generation.

This mode demonstrates:
- algorithmic thinking
- decision-making under uncertainty
- population-based optimization
- practical application of AI concepts in C++

---

## Controls
- Manual play: Arrow keys or W / A / S / D
- Restart game: "New Game" button
- Play one AI move with **E**
- Click **Show GA population** to start training

---

## Project Layout
├── game2048.h / game2048.cpp

├── boardwidget.h / boardwidget.cpp

├── mainwindow.h / mainwindow.cpp

├── populationwindow.h / populationwindow.cpp

├── ai2048.h / ai2048.cpp

├── main.cpp

├── checkpoint.h / checkpoint.cpp

├── game-2048.pro

├── tests/

└── .gitignore


---

## Technologies
- C++
- STL
- Qt Widgets
- Object-Oriented Programming (OOP)
- Genetic Algorithms (population-based training)
- Heuristic evaluation

---

## Build

### Qt Creator
1. Open game-2048.pro
2. Select a Qt 5 or Qt 6 kit
3. Build and run the project

### Terminal (qmake)

#### Qt 5
```bash
sudo apt install qtbase5-dev qt5-qmake qtbase5-dev-tools -y
qmake game-2048.pro
make -j$(nproc)
./game-2048
```
#### Qt 6
```bash
sudo apt install qt6-base-dev qt6-tools-dev-tools -y
qmake6 game-2048.pro
make -j$(nproc)
./game-2048
```
### Regression tests

From the repository root, run the tests in a separate build directory.

```bash
mkdir -p build-tests
cd build-tests
qmake ../tests/review-tests.pro  # Use qmake6 with Qt 6.
make -j$(nproc)
QT_QPA_PLATFORM=offscreen ./review-tests
```

---

## Purpose
This project was created to practice:
- clean C++ architecture
- object-oriented design
- GUI development with Qt
- algorithmic problem solving
- AI training using population-based methods
- separation of concerns in real-world applications
