#pragma once

#include "ai2048.h"
#include <QString>
#include <optional>

inline constexpr int TrainingPopulationSize = 40;
inline constexpr auto TrainingCheckpointFile = "population_state.txt";

struct TrainingCheckpoint {
    int generation = 0;
    Population population;
    std::optional<Individual> champion;
};

enum class CheckpointStatus { Missing, Loaded, Invalid };

CheckpointStatus loadCheckpoint(const QString& filePath, int expectedSize, TrainingCheckpoint& out);
bool saveCheckpoint(const QString& filePath, const TrainingCheckpoint& checkpoint);
