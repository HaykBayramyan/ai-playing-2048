#include "populationwindow.h"

#include <QCloseEvent>
#include <QGridLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrentRun>
#include <algorithm>
#include <exception>
#include <limits>

namespace {

constexpr int GamesPerAgent = 10;
constexpr int MaxMoves = 1000;
const GameSeeds ValidationSeeds{
    0xd5ca8fe2U, 0x82e0977bU, 0xebe1bcd2U, 0xff180ac3U, 0x9c16dbe7U,
    0xf8f0d37aU, 0xe491969bU, 0xc9aa80bcU, 0x8cc59191U, 0x953dfcd2U
};

} // namespace

PopulationWindow::PopulationWindow(QWidget* parent)
    : QWidget(parent, Qt::Window)
    , m_agents(TrainingPopulationSize)
    , m_stepTimer(new QTimer(this))
    , m_generationLabel(new QLabel(this))
    , m_statusLabel(new QLabel(this))
{
    setWindowTitle("GA Population Visualization");
    setAttribute(Qt::WA_DeleteOnClose);
    m_generationLabel->setAlignment(Qt::AlignCenter);
    m_statusLabel->setAlignment(Qt::AlignCenter);

    auto* grid = new QGridLayout();
    grid->setSpacing(4);
    grid->setContentsMargins(0, 0, 0, 0);

    for (int i = 0; i < TrainingPopulationSize; ++i) {
        auto& agent = m_agents[i];
        agent.game = std::make_unique<Game2048>();
        agent.board = new BoardWidget(agent.game.get(), this);
        agent.board->setMinimumSize(80, 80);
        agent.board->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

        agent.score = new QLabel(this);
        agent.score->setAlignment(Qt::AlignCenter);
        agent.score->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

        auto* cellLayout = new QVBoxLayout();
        cellLayout->addWidget(agent.score);
        cellLayout->addWidget(agent.board);
        grid->addLayout(cellLayout, i / Cols, i % Cols);
    }

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_generationLabel);
    layout->addWidget(m_statusLabel);
    layout->addLayout(grid);

    const auto status = loadCheckpoint(TrainingCheckpointFile, TrainingPopulationSize, m_checkpoint);
    if (status != CheckpointStatus::Loaded) {
        m_checkpoint.population = createInitialPopulation(TrainingPopulationSize);
    }
    if (status == CheckpointStatus::Invalid) {
        m_statusLabel->setText("Checkpoint could not be loaded. Started a new population.");
    }

    connect(m_stepTimer, &QTimer::timeout, this, &PopulationWindow::stepAll);
    connect(&m_evaluation, &QFutureWatcherBase::finished, this, &PopulationWindow::finishEvaluation);
    startGeneration();
}

PopulationWindow::~PopulationWindow() {
    m_cancelled->store(true, std::memory_order_relaxed);
}

void PopulationWindow::closeEvent(QCloseEvent* event) {
    m_stepTimer->stop();
    m_cancelled->store(true, std::memory_order_relaxed);
    QWidget::closeEvent(event);
}

void PopulationWindow::startGeneration() {
    m_generationLabel->setText(QString("Generation %1").arg(m_checkpoint.generation));
    m_trainingSeeds = randomGameSeeds(GamesPerAgent);
    for (auto& agent : m_agents) {
        *agent.game = Game2048(4, m_trainingSeeds.front());
        agent.moves = 0;
        agent.finished = false;
        agent.score->setText("Score 0 | Moves 0");
        agent.board->update();
    }
    m_stepTimer->start(50);
}

void PopulationWindow::stepAll() {
    bool allFinished = true;
    for (std::size_t i = 0; i < m_agents.size(); ++i) {
        auto& agent = m_agents[i];
        if (agent.finished) {
            continue;
        }
        if (!agent.game->isGameOver() && agent.moves < MaxMoves
            && agent.game->move(chooseMove(*agent.game, m_checkpoint.population[i].w))) {
            ++agent.moves;
            agent.score->setText(QString("Score %1 | Moves %2")
                .arg(agent.game->score()).arg(agent.moves));
            agent.board->update();
        } else {
            agent.finished = true;
        }
        allFinished &= agent.finished;
    }

    if (allFinished) {
        m_stepTimer->stop();
        startEvaluation();
    }
}

void PopulationWindow::startEvaluation() {
    if (m_checkpoint.generation == std::numeric_limits<int>::max()) {
        m_statusLabel->setText("Generation counter has reached its limit.");
        return;
    }

    m_generationLabel->setText(QString("Generation %1 · Evaluating %2 games per agent")
        .arg(m_checkpoint.generation).arg(GamesPerAgent));
    m_evaluation.setFuture(QtConcurrent::run(
        [checkpoint = m_checkpoint, seeds = m_trainingSeeds, cancelled = m_cancelled]()
            mutable -> std::optional<Evaluation> {
            evaluatePopulation(checkpoint.population, seeds, MaxMoves, cancelled.get());
            if (cancelled->load(std::memory_order_relaxed)) {
                return std::nullopt;
            }

            const auto best = std::max_element(
                checkpoint.population.begin(), checkpoint.population.end(),
                [](const Individual& a, const Individual& b) { return a.fitness < b.fitness; });
            const double trainingScore = best->fitness;
            Population finalists{*best};
            if (checkpoint.champion) {
                finalists.push_back(*checkpoint.champion);
            }
            evaluatePopulation(finalists, ValidationSeeds, MaxMoves, cancelled.get());
            if (cancelled->load(std::memory_order_relaxed)) {
                return std::nullopt;
            }

            const auto& candidate = finalists.front();
            const auto& incumbent = finalists.back();
            const auto& champion = candidate.fitness > incumbent.fitness ? candidate : incumbent;
            return Evaluation{evolve(checkpoint.population), champion, trainingScore, candidate.fitness};
        }));
}

void PopulationWindow::finishEvaluation() {
    if (m_cancelled->load(std::memory_order_relaxed)) {
        return;
    }

    std::optional<Evaluation> result;
    try {
        result = m_evaluation.result();
    } catch (const std::exception&) {
        m_statusLabel->setText("Training evaluation failed. Reopen the window to retry.");
        return;
    }
    if (!result) {
        return;
    }

    ++m_checkpoint.generation;
    m_checkpoint.population = std::move(result->population);
    m_checkpoint.champion = result->champion;
    emit championUpdated(result->champion.w);

    const bool saved = saveCheckpoint(TrainingCheckpointFile, m_checkpoint);
    m_statusLabel->setText(QString("Training mean %1 | Candidate validation %2 | Champion validation %3%4")
        .arg(result->trainingScore, 0, 'f', 1)
        .arg(result->validationScore, 0, 'f', 1)
        .arg(result->champion.fitness, 0, 'f', 1)
        .arg(saved ? QString{} : QString(" | Could not save checkpoint")));
    startGeneration();
}
