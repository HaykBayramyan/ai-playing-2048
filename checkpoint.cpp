#include "checkpoint.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace {

constexpr int FormatVersion = 1;

bool readIndividual(std::istream& input, Individual& individual) {
    auto& weights = individual.w;
    if (!(input >> weights.wEmpty >> weights.wMonotonic >> weights.wSmooth
                >> weights.wCornerMax >> weights.wMerge >> individual.fitness
                >> individual.bestScore >> individual.bestMoves)) {
        return false;
    }
    return std::isfinite(weights.wEmpty) && std::isfinite(weights.wMonotonic)
        && std::isfinite(weights.wSmooth) && std::isfinite(weights.wCornerMax)
        && std::isfinite(weights.wMerge) && std::isfinite(individual.fitness)
        && std::isfinite(individual.bestScore) && individual.fitness >= 0
        && individual.bestScore >= 0 && individual.bestMoves >= 0;
}

void writeIndividual(std::ostream& output, const Individual& individual) {
    const auto& weights = individual.w;
    output << weights.wEmpty << ' ' << weights.wMonotonic << ' ' << weights.wSmooth << ' '
           << weights.wCornerMax << ' ' << weights.wMerge << ' ' << individual.fitness << ' '
           << individual.bestScore << ' ' << individual.bestMoves << '\n';
}

} // namespace

CheckpointStatus loadCheckpoint(const QString& filePath, int expectedSize, TrainingCheckpoint& out) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QFileInfo::exists(filePath) ? CheckpointStatus::Invalid : CheckpointStatus::Missing;
    }

    // Allow 256 bytes per record and room for the header and champion.
    const qint64 maxBytes = (static_cast<qint64>(expectedSize) + 1) * 256 + 128;
    if (expectedSize <= 0 || file.size() > maxBytes) {
        return CheckpointStatus::Invalid;
    }
    const auto contents = file.read(maxBytes + 1);
    if (file.error() != QFileDevice::NoError || contents.size() > maxBytes) {
        return CheckpointStatus::Invalid;
    }

    std::istringstream input(contents.toStdString());
    input.imbue(std::locale::classic());
    std::string tag;
    input >> tag;
    const bool legacy = tag != "AI2048";
    if (legacy) {
        input.clear();
        input.seekg(0);
    } else {
        int version = 0;
        if (!(input >> version) || version != FormatVersion) {
            return CheckpointStatus::Invalid;
        }
    }

    TrainingCheckpoint checkpoint;
    int size = 0;
    if (!(input >> checkpoint.generation >> size) || checkpoint.generation < 0 || size != expectedSize) {
        return CheckpointStatus::Invalid;
    }
    checkpoint.population.resize(size);
    for (auto& individual : checkpoint.population) {
        if (!readIndividual(input, individual)) {
            return CheckpointStatus::Invalid;
        }
        if (legacy) {
            individual.w.wSmooth = std::abs(individual.w.wSmooth);
        } else if (individual.w.wSmooth < 0) {
            return CheckpointStatus::Invalid;
        }
    }

    if (!legacy) {
        int hasChampion = 0;
        if (!(input >> hasChampion) || (hasChampion != 0 && hasChampion != 1)) {
            return CheckpointStatus::Invalid;
        }
        if (hasChampion) {
            auto& champion = checkpoint.champion.emplace();
            if (!readIndividual(input, champion) || champion.w.wSmooth < 0) {
                return CheckpointStatus::Invalid;
            }
        }
    }

    input >> std::ws;
    if (!input.eof()) {
        return CheckpointStatus::Invalid;
    }

    out = std::move(checkpoint);
    return CheckpointStatus::Loaded;
}

bool saveCheckpoint(const QString& filePath, const TrainingCheckpoint& checkpoint) {
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << std::setprecision(std::numeric_limits<double>::max_digits10);
    output << "AI2048 " << FormatVersion << '\n';
    output << checkpoint.generation << '\n' << checkpoint.population.size() << '\n';
    for (const auto& individual : checkpoint.population) {
        writeIndividual(output, individual);
    }
    output << (checkpoint.champion ? 1 : 0) << '\n';
    if (checkpoint.champion) {
        writeIndividual(output, *checkpoint.champion);
    }
    if (!output) {
        return false;
    }

    QSaveFile file(filePath);
    const auto text = output.str();
    const auto length = static_cast<qint64>(text.size());
    if (!file.open(QIODevice::WriteOnly) || file.write(text.data(), length) != length) {
        return false;
    }
    return file.commit();
}
