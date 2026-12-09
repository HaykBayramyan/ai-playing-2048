#include "mainwindow.h"
#include "populationwindow.h"
#include "boardwidget.h"
#include "checkpoint.h"
#include "game2048.h"
#include <QCloseEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QKeyEvent>
#include <QMessageBox>
#include <QShortcut>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , m_game(new Game2048())
    , m_board(nullptr)
    , m_scoreLabel(nullptr)
    , m_resetBtn(nullptr)
    , m_winShown(false)
{
    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    auto* top = new QHBoxLayout();

    QLabel* title = new QLabel("2048");
    title->setStyleSheet("font-size:32px; font-weight:900; color:#776e65;");

    m_scoreLabel = new QLabel("Score: 0");
    m_scoreLabel->setStyleSheet(
        "font-size:18px; font-weight:700; padding:6px 12px; "
        "background:#eee4da; border-radius:8px; color:#776e65;"
        );

    auto* gaButton = new QPushButton("Show GA population");
    gaButton->setStyleSheet("font-size:14px; padding:4px 8px;");

    top->addWidget(title);
    top->addWidget(gaButton);
    top->addStretch();
    top->addWidget(m_scoreLabel);

    m_resetBtn = new QPushButton("New Game");
    m_resetBtn->setStyleSheet(
        "font-size:16px; font-weight:700; padding:6px 12px; "
        "background:#8f7a66; color:white; border-radius:8px;"
        );
    top->addWidget(m_resetBtn);

    TrainingCheckpoint checkpoint;
    if (loadCheckpoint(TrainingCheckpointFile, TrainingPopulationSize, checkpoint)
            == CheckpointStatus::Loaded && checkpoint.champion) {
        m_aiWeights = checkpoint.champion->w;
    }

    connect(gaButton, &QPushButton::clicked, this, [this] {
        if (!m_populationWindow || !m_populationWindow->isVisible()) {
            m_populationWindow = new PopulationWindow(this);
            connect(m_populationWindow, &PopulationWindow::championUpdated, this,
                    [this](const Weights& weights) { m_aiWeights = weights; });
        }
        m_populationWindow->showFullScreen();
        m_populationWindow->raise();
        m_populationWindow->activateWindow();
    });

    auto* aiShortcut = new QShortcut(QKeySequence(Qt::Key_E), this);
    connect(aiShortcut, &QShortcut::activated, this, [this] {
        if (!m_game->isGameOver() && m_game->move(chooseMove(*m_game, m_aiWeights))) {
            refreshUI();
        }
    });

    m_board = new BoardWidget(m_game);

    root->addLayout(top);
    root->addWidget(m_board, 1);

    setCentralWidget(central);
    setWindowTitle("2048 Qt");
    resize(520, 600);

    connect(m_resetBtn, &QPushButton::clicked, this, [this] {
        m_game->reset();
        m_winShown = false;
        refreshUI();
    });

    refreshUI();
}

MainWindow::~MainWindow() {
    delete m_game;
}

void MainWindow::closeEvent(QCloseEvent* event) {
    for (auto* window : findChildren<PopulationWindow*>(QString(), Qt::FindDirectChildrenOnly)) {
        window->close();
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::refreshUI() {
    m_scoreLabel->setText("Score: " + QString::number(m_game->score()));
    m_board->update();
    showWinDialogIfNeeded();

    if (m_game->isGameOver()) {
        QMessageBox::information(this, "Game Over", "No more moves!");
    }
}

void MainWindow::showWinDialogIfNeeded() {
    if (!m_winShown && m_game->isWin()) {
        m_winShown = true;
        auto res = QMessageBox::question(
            this, "You win!",
            "🎉 Congratulations! Continue playing?",
            QMessageBox::Yes | QMessageBox::No
            );
        if (res == QMessageBox::No) close();
    }
}

void MainWindow::keyPressEvent(QKeyEvent* e) {
    bool moved = false;

    switch (e->key()) {
    case Qt::Key_Left:
    case Qt::Key_A:
        moved = m_game->moveLeft();
        break;
    case Qt::Key_Right:
    case Qt::Key_D:
        moved = m_game->moveRight();
        break;
    case Qt::Key_Up:
    case Qt::Key_W:
        moved = m_game->moveUp();
        break;
    case Qt::Key_Down:
    case Qt::Key_S:
        moved = m_game->moveDown();
        break;
    default:
        QMainWindow::keyPressEvent(e);
        return;
    }

    if (moved) {
        refreshUI();
    }
}
