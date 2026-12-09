#pragma once

#include "boardwidget.h"
#include "checkpoint.h"
#include <QFutureWatcher>
#include <QWidget>
#include <memory>
#include <vector>

class QCloseEvent;
class QLabel;
class QTimer;

class PopulationWindow : public QWidget {
    Q_OBJECT

public:
    explicit PopulationWindow(QWidget* parent = nullptr);
    ~PopulationWindow() override;

signals:
    void championUpdated(const Weights& weights);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void stepAll();
    void finishEvaluation();

private:
    struct Agent {
        std::unique_ptr<Game2048> game;
        BoardWidget* board = nullptr;
        QLabel* score = nullptr;
        int moves = 0;
        bool finished = false;
    };

    struct Evaluation {
        Population population;
        Individual champion;
        double trainingScore;
        double validationScore;
    };

    void startGeneration();
    void startEvaluation();

    static constexpr int Rows = 5;
    static constexpr int Cols = 8;
    static_assert(Rows * Cols == TrainingPopulationSize);

    std::vector<Agent> m_agents;
    QTimer* m_stepTimer;
    QLabel* m_generationLabel;
    QLabel* m_statusLabel;
    QFutureWatcher<std::optional<Evaluation>> m_evaluation;
    std::shared_ptr<std::atomic_bool> m_cancelled = std::make_shared<std::atomic_bool>(false);
    TrainingCheckpoint m_checkpoint;
    GameSeeds m_trainingSeeds;
};
