#include "nn_eval.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace chess {

namespace {

constexpr int kNetInputSize = 770;
constexpr int kNetHidden1 = 256;
constexpr int kNetHidden2 = 32;
constexpr int kBlackToMoveFeature = 768;
constexpr float kScaleK = 0.00368208f;

int piece_to_feature_index(Piece p) {
    switch (p) {
        case Piece::WP: return 0;
        case Piece::WN: return 1;
        case Piece::WB: return 2;
        case Piece::WR: return 3;
        case Piece::WQ: return 4;
        case Piece::WK: return 5;
        case Piece::BP: return 6;
        case Piece::BN: return 7;
        case Piece::BB: return 8;
        case Piece::BR: return 9;
        case Piece::BQ: return 10;
        case Piece::BK: return 11;
        default:        return -1;
    }
}

}  // namespace

NetEvaluator::NetEvaluator(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        throw std::runtime_error("Failed to open network file: " + path);
    }

    const std::streamsize fileSize = in.tellg();
    const std::streamsize expectedFloatCount =
        static_cast<std::streamsize>(kNetInputSize) * kNetHidden1 +
        kNetHidden1 +
        static_cast<std::streamsize>(kNetHidden2) * kNetHidden1 +
        kNetHidden2 +
        kNetHidden2 +
        1;
    const std::streamsize expectedBytes = 20 + expectedFloatCount * static_cast<std::streamsize>(sizeof(float));

    if (fileSize < 20) {
        throw std::runtime_error("Network file too small (truncated header): " + path);
    }

    in.seekg(0, std::ios::beg);
    char magic[4]{};
    in.read(magic, 4);
    if (!in || std::memcmp(magic, "ECNN", 4) != 0) {
        throw std::runtime_error("Invalid network magic header in: " + path);
    }

    int32_t header[4]{};
    in.read(reinterpret_cast<char*>(header), sizeof(header));
    if (!in) {
        throw std::runtime_error("Failed reading network dimensions from: " + path);
    }
    if (header[0] != 1 || header[1] != kNetInputSize ||
        header[2] != kNetHidden1 || header[3] != kNetHidden2) {
        throw std::runtime_error("Unsupported network version or layer dimensions in: " + path);
    }

    if (fileSize != expectedBytes) {
        throw std::runtime_error("Network file size mismatch (truncated or corrupt): " + path);
    }

    embWeight_.resize(static_cast<size_t>(kNetInputSize) * kNetHidden1);
    bias1_.resize(static_cast<size_t>(kNetHidden1));
    w2_.resize(static_cast<size_t>(kNetHidden2) * kNetHidden1);
    b2_.resize(static_cast<size_t>(kNetHidden2));
    w3_.resize(static_cast<size_t>(kNetHidden2));
    b3_.resize(1);

    in.read(reinterpret_cast<char*>(embWeight_.data()),
            static_cast<std::streamsize>(embWeight_.size() * sizeof(float)));
    in.read(reinterpret_cast<char*>(bias1_.data()),
            static_cast<std::streamsize>(bias1_.size() * sizeof(float)));
    in.read(reinterpret_cast<char*>(w2_.data()),
            static_cast<std::streamsize>(w2_.size() * sizeof(float)));
    in.read(reinterpret_cast<char*>(b2_.data()),
            static_cast<std::streamsize>(b2_.size() * sizeof(float)));
    in.read(reinterpret_cast<char*>(w3_.data()),
            static_cast<std::streamsize>(w3_.size() * sizeof(float)));
    in.read(reinterpret_cast<char*>(b3_.data()),
            static_cast<std::streamsize>(b3_.size() * sizeof(float)));

    if (!in) {
        throw std::runtime_error("Failed reading network weights from: " + path);
    }
}

// Computes the raw network logit z for 'board' using float32 arithmetic.
float NetEvaluator::logit(const Board& board) const {
    float acc[kNetHidden1];
    for (int j = 0; j < kNetHidden1; ++j) {
        acc[j] = bias1_[static_cast<size_t>(j)];
    }

    for (int sq = 0; sq < 64; ++sq) {
        const int pieceIdx = piece_to_feature_index(board.squares[sq]);
        if (pieceIdx < 0) {
            continue;
        }
        const int feat = pieceIdx * 64 + sq;
        const float* row = &embWeight_[static_cast<size_t>(feat) * kNetHidden1];
        for (int j = 0; j < kNetHidden1; ++j) {
            acc[j] += row[j];
        }
    }

    if (board.sideToMove == Color::Black) {
        const float* row = &embWeight_[static_cast<size_t>(kBlackToMoveFeature) * kNetHidden1];
        for (int j = 0; j < kNetHidden1; ++j) {
            acc[j] += row[j];
        }
    }

    float h1[kNetHidden1];
    for (int j = 0; j < kNetHidden1; ++j) {
        h1[j] = (acc[j] > 0.0f) ? acc[j] : 0.0f;
    }

    float h2[kNetHidden2];
    for (int i = 0; i < kNetHidden2; ++i) {
        float sum = b2_[static_cast<size_t>(i)];
        const float* wRow = &w2_[static_cast<size_t>(i) * kNetHidden1];
        for (int j = 0; j < kNetHidden1; ++j) {
            sum += wRow[j] * h1[j];
        }
        h2[i] = (sum > 0.0f) ? sum : 0.0f;
    }

    float z = b3_[0];
    for (int i = 0; i < kNetHidden2; ++i) {
        z += w3_[static_cast<size_t>(i)] * h2[i];
    }
    return z;
}

// Returns round(logit(board) / 0.00368208f) clamped to [-2000, 2000] centipawns (White's view).
int NetEvaluator::evaluate_cp(const Board& board) const {
    const float z = logit(board);
    const int cp = static_cast<int>(std::lround(z / kScaleK));
    return std::clamp(cp, -2000, 2000);
}

}  // namespace chess
