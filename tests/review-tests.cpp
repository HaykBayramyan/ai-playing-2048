#include "ai2048.h"
#include "boardwidget.h"
#include "checkpoint.h"
#include "mainwindow.h"
#include "populationwindow.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QThreadPool>
#include <QTimer>

namespace {

class TestDirectory {
public:
    bool enter() { return directory.isValid() && QDir::setCurrent(directory.path()); }
    ~TestDirectory() { QDir::setCurrent(previous); }

private:
    QString previous = QDir::currentPath();
    QTemporaryDir directory;
};

using Board = std::vector<std::vector<int>>;
const Board MoveExample{
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {8, 4, 0, 2},
    {64, 16, 8, 4}
};

void setBoard(Game2048& game, const Board& board) {
    // The underlying board belongs to this non-const game.
    const_cast<Board&>(game.board()) = board;
}

bool writeFixture(const QString& path, const QByteArray& contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.flush();
}

QPushButton* populationButton(MainWindow& window) {
    for (auto* button : window.findChildren<QPushButton*>()) {
        if (button->text() == "Show GA population") {
            return button;
        }
    }
    return nullptr;
}

bool finishPreview(PopulationWindow& window) {
    auto* timer = window.findChild<QTimer*>();
    for (int steps = 0; steps <= 1000 && timer && timer->isActive(); ++steps) {
        QMetaObject::invokeMethod(&window, "stepAll", Qt::DirectConnection);
    }
    return timer && !timer->isActive();
}

int fontWarnings = 0;

void observeFontWarnings(QtMsgType, const QMessageLogContext&, const QString& message) {
    if (message.contains("size <= 0")) {
        ++fontWarnings;
    }
}

} // namespace

class ReviewTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QApplication::setQuitOnLastWindowClosed(false);
    }

    void previewsMergeWithoutSpawning() {
        const Board horizontal{{2, 2, 2, 2}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
        const Board vertical{{2, 0, 0, 0}, {2, 0, 0, 0}, {2, 0, 0, 0}, {2, 0, 0, 0}};
        for (auto direction : {Direction::Left, Direction::Right, Direction::Up, Direction::Down}) {
            const bool againstColumn = direction == Direction::Up || direction == Direction::Down;
            const bool back = direction == Direction::Right || direction == Direction::Down;
            const auto& input = againstColumn ? vertical : horizontal;
            Board expected(4, std::vector<int>(4));
            for (int i = 0; i < 2; ++i) {
                const int target = back ? 3 - i : i;
                if (againstColumn) {
                    expected[target][0] = 4;
                } else {
                    expected[0][target] = 4;
                }
            }

            Game2048 game(4, 123);
            setBoard(game, input);
            auto control = game;
            const auto preview = game.previewMove(direction);
            QVERIFY(preview);
            QVERIFY(preview->board() == expected);
            QCOMPARE(preview->score(), 8);
            QVERIFY(game.board() == input);
            QCOMPARE(game.score(), 0);

            QVERIFY(game.move(direction));
            QVERIFY(control.move(direction));
            QVERIFY(game.board() == control.board());
            QCOMPARE(game.score(), 8);
            int spawns = 0;
            for (int row = 0; row < 4; ++row) {
                for (int col = 0; col < 4; ++col) {
                    const int tile = game.at(row, col);
                    if (tile != expected[row][col]) {
                        QCOMPARE(expected[row][col], 0);
                        QVERIFY(tile == 2 || tile == 4);
                        ++spawns;
                    }
                }
            }
            QCOMPARE(spawns, 1);
        }

        Game2048 still(4, 42);
        setBoard(still, {{4, 2, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}});
        QVERIFY(!still.previewMove(Direction::Left));
        QVERIFY(!still.move(Direction::Left));
        QVERIFY(!still.isGameOver());
        setBoard(still, {{2, 4, 2, 4}, {4, 2, 4, 2}, {2, 4, 2, 4}, {4, 2, 4, 2}});
        QVERIFY(still.isGameOver());
    }

    void choosesFromTheBoardWithoutTheNextSpawn() {
        Game2048 first(4, 0);
        Game2048 second(4, 1);
        setBoard(first, MoveExample);
        setBoard(second, MoveExample);
        const Weights weights;
        QCOMPARE(chooseMove(first, weights), chooseMove(second, weights));
        const auto chosen = first.previewMove(chooseMove(first, weights));
        QVERIFY(chosen);
        for (auto direction : {Direction::Left, Direction::Right, Direction::Up, Direction::Down}) {
            if (const auto other = first.previewMove(direction)) {
                QVERIFY(evaluateBoard(*chosen, weights) >= evaluateBoard(*other, weights));
            }
        }
    }

    void smoothnessPenalizesUnevenNeighbors() {
        Game2048 game(4, 123);
        Weights smoothnessOnly;
        smoothnessOnly.wEmpty = smoothnessOnly.wMonotonic = smoothnessOnly.wCornerMax
                              = smoothnessOnly.wMerge = 0;
        setBoard(game, {{2, 2, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}});
        const double smooth = evaluateBoard(game, smoothnessOnly);
        setBoard(game, {{2, 128, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}});
        QVERIFY(evaluateBoard(game, smoothnessOnly) < smooth);

        auto mutant = randomWeights();
        for (int i = 0; i < 32; ++i) {
            mutateWeights(mutant, 1.0);
            QVERIFY(mutant.wSmooth >= 0.0);
        }
    }

    void matchesGamesAcrossAgents() {
        Population agents(2);
        const GameSeeds seeds{19, 222, 734, 9911};
        evaluatePopulation(agents, seeds, 150);
        QCOMPARE(agents[0].fitness, agents[1].fitness);
        QCOMPARE(agents[0].bestScore, agents[1].bestScore);
        QCOMPARE(agents[0].bestMoves, agents[1].bestMoves);
        QVERIFY(agents[0].fitness > 0.0);

        std::atomic_bool cancelled{true};
        const double oldFitness = agents[0].fitness;
        evaluatePopulation(agents, seeds, 1, &cancelled);
        QCOMPARE(agents[0].fitness, oldFitness);
    }

    void includesTheLastParent() {
        Population parents(4);
        for (int i = 0; i < 4; ++i) {
            parents[i].fitness = 4 - i;
            parents[i].w.wEmpty = i + 1;
        }
        bool sawLastParent = false;
        for (int i = 0; i < 128 && !sawLastParent; ++i) {
            const auto next = evolve(parents, 0.1, 0.0);
            QCOMPARE(next.size(), parents.size());
            QCOMPARE(next.front().w.wEmpty, 1.0);
            for (const auto& child : next) {
                sawLastParent |= child.w.wEmpty == 4.0;
            }
        }
        QVERIFY(sawLastParent);
    }

    void checkpointRecoversLegacyWeightsAndRejectsMalformedFiles() {
        TestDirectory temp;
        QVERIFY(temp.enter());
        TrainingCheckpoint restored;
        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, 2, restored), CheckpointStatus::Missing);
        QVERIFY(writeFixture(TrainingCheckpointFile,
            "17\n2\n200 50 -3 10000 100 0 0 0\n200 50 2 10000 100 0 0 0\n"));
        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, 2, restored), CheckpointStatus::Loaded);
        QCOMPARE(restored.generation, 17);
        QCOMPARE(restored.population[0].w.wSmooth, 3.0);
        QCOMPARE(restored.population[1].w.wSmooth, 2.0);
        QVERIFY(!restored.champion);

        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, 40, restored), CheckpointStatus::Invalid);
        QCOMPARE(restored.generation, 17);
        QVERIFY(writeFixture(TrainingCheckpointFile, "18\n2\n"));
        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, 2, restored), CheckpointStatus::Invalid);
        QCOMPARE(restored.generation, 17);
        QVERIFY(writeFixture(TrainingCheckpointFile, "AI2048 99\n"));
        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, 2, restored), CheckpointStatus::Invalid);
    }

    void checkpointSavesChampionAndFullPrecision() {
        TestDirectory temp;
        QVERIFY(temp.enter());
        TrainingCheckpoint checkpoint;
        checkpoint.generation = 89;
        checkpoint.population.resize(2);
        checkpoint.population[0].w.wEmpty = 205.12345678912345;
        checkpoint.champion = checkpoint.population[0];
        checkpoint.champion->fitness = 10000.01234567891;
        QVERIFY(saveCheckpoint(TrainingCheckpointFile, checkpoint));

        TrainingCheckpoint restored;
        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, 2, restored), CheckpointStatus::Loaded);
        QCOMPARE(restored.generation, checkpoint.generation);
        QVERIFY(restored.population[0].w.wEmpty == checkpoint.population[0].w.wEmpty);
        QVERIFY(restored.champion);
        QVERIFY(restored.champion->fitness == checkpoint.champion->fitness);

        QVERIFY(QDir().mkdir("blocked"));
        QVERIFY(writeFixture("blocked/keep", "keep"));
        QVERIFY(!saveCheckpoint("blocked", checkpoint));
        QFile sentinel("blocked/keep");
        QVERIFY(sentinel.open(QIODevice::ReadOnly));
        QCOMPARE(sentinel.readAll(), QByteArray("keep"));
    }

    void smallBoardsRenderWithoutInvalidFonts() {
        Game2048 game(4, 456);
        BoardWidget board(&game);
        board.setFixedSize(80, 80);
        QPixmap image(board.size());
        fontWarnings = 0;
        auto oldHandler = qInstallMessageHandler(observeFontWarnings);
        board.render(&image);
        qInstallMessageHandler(oldHandler);
        QCOMPARE(fontWarnings, 0);
    }

    void shortcutWorksFromAButtonAndClosingStopsTraining() {
        TestDirectory temp;
        QVERIFY(temp.enter());
        QVERIFY(writeFixture(TrainingCheckpointFile, "23\n1\n200 50 -3 10000 100 0 0 0\n"));
        MainWindow window;
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto* button = populationButton(window);
        QVERIFY(button);
        button->setFocus();
        auto* board = window.findChild<BoardWidget*>();
        QVERIFY(board);
        const QImage before = board->grab().toImage();
        QTest::keyClick(button, Qt::Key_E);
        QVERIFY(board->grab().toImage() != before);
        QVERIFY(window.findChild<PopulationWindow*>() == nullptr);

        QTest::keyClick(button, Qt::Key_Space);
        QPointer<PopulationWindow> training = window.findChild<PopulationWindow*>();
        QVERIFY(training && training->isVisible());
        QCOMPARE(training->findChildren<BoardWidget*>().size(), TrainingPopulationSize);
        bool showedError = false;
        for (auto* label : training->findChildren<QLabel*>()) {
            showedError |= label->text().contains("Checkpoint could not be loaded");
        }
        QVERIFY(showedError);
        auto* timer = training->findChild<QTimer*>();
        QVERIFY(timer && timer->isActive());
        training->close();
        QVERIFY(!timer->isActive());
        QTRY_VERIFY(training.isNull());

        button->click();
        training = window.findChild<PopulationWindow*>();
        QVERIFY(training && training->isVisible());
        window.close();
        QVERIFY(!training || !training->isVisible());
        QTRY_VERIFY(training.isNull());
    }

    void generationSavesChampionAndClosingCancelsTheNextEvaluation() {
        TestDirectory temp;
        QVERIFY(temp.enter());
        TrainingCheckpoint initial;
        initial.generation = 4;
        initial.population.resize(TrainingPopulationSize);
        QVERIFY(saveCheckpoint(TrainingCheckpointFile, initial));

        auto* training = new PopulationWindow;
        QPointer<PopulationWindow> lifetime = training;
        int champions = 0;
        connect(training, &PopulationWindow::championUpdated, this, [&](const Weights&) { ++champions; });
        QVERIFY(finishPreview(*training));
        QTRY_COMPARE_WITH_TIMEOUT(champions, 1, 20000);

        TrainingCheckpoint saved;
        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, TrainingPopulationSize, saved),
                 CheckpointStatus::Loaded);
        QCOMPARE(saved.generation, 5);
        QVERIFY(saved.champion);
        QVERIFY(saved.champion->fitness > 0);

        QVERIFY(finishPreview(*training));
        training->close();
        QVERIFY(QThreadPool::globalInstance()->waitForDone(5000));
        QTRY_VERIFY(lifetime.isNull());
        QCOMPARE(champions, 1);
        QCOMPARE(loadCheckpoint(TrainingCheckpointFile, TrainingPopulationSize, saved),
                 CheckpointStatus::Loaded);
        QCOMPARE(saved.generation, 5);
    }
};

QTEST_MAIN(ReviewTests)
#include "review-tests.moc"
