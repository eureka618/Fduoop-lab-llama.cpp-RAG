#include "vectordatabase.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <queue>
#include <stdexcept>
#include <utility>

namespace {

void writeUint32(std::ofstream& out, std::uint32_t value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
    if (!out) {
        throw std::runtime_error("Failed to write uint32_t field.");
    }
}

std::uint32_t readUint32(std::ifstream& in) {
    std::uint32_t value = 0;
    in.read(reinterpret_cast<char*>(&value), sizeof(value));
    if (!in) {
        throw std::runtime_error("Failed to read uint32_t field.");
    }
    return value;
}

void writeUint64(std::ofstream& out, std::uint64_t value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
    if (!out) {
        throw std::runtime_error("Failed to write uint64_t field.");
    }
}

std::uint64_t readUint64(std::ifstream& in) {
    std::uint64_t value = 0;
    in.read(reinterpret_cast<char*>(&value), sizeof(value));
    if (!in) {
        throw std::runtime_error("Failed to read uint64_t field.");
    }
    return value;
}

struct SearchEntry {
    float score;
    const Chunk* chunk;
};

struct SearchEntryGreater {
    bool operator()(const SearchEntry& lhs, const SearchEntry& rhs) const {
        return lhs.score > rhs.score;
    }
};

}  // namespace

void VectorDatabase::insert(const Chunk& chunk) {
    chunks_.push_back(chunk);
}

void VectorDatabase::insert(Chunk&& chunk) {
    chunks_.push_back(std::move(chunk));
}

void VectorDatabase::insert(const std::vector<Chunk>& chunks) {
    chunks_.insert(chunks_.end(), chunks.begin(), chunks.end());
}

void VectorDatabase::insert(std::vector<Chunk>&& chunks) {
    if (chunks.empty()) {
        return;
    }
    chunks_.reserve(chunks_.size() + chunks.size());
    std::move(chunks.begin(), chunks.end(), std::back_inserter(chunks_));
}

std::vector<Chunk> VectorDatabase::search(const std::vector<float>& query_emb, std::size_t top_k) const {
    if (top_k == 0 || query_emb.empty()) {
        return {};
    }

    std::priority_queue<SearchEntry, std::vector<SearchEntry>, SearchEntryGreater> heap;
    for (const auto& chunk : chunks_) {
        if (chunk.embedding.empty()) {
            continue;
        }

        const float score = cosineSimilarity(query_emb, chunk.embedding);
        if (heap.size() < top_k) {
            heap.push(SearchEntry{score, &chunk});
            continue;
        }

        if (score > heap.top().score) {
            heap.pop();
            heap.push(SearchEntry{score, &chunk});
        }
    }

    std::vector<SearchEntry> ranked;
    ranked.reserve(heap.size());
    while (!heap.empty()) {
        ranked.push_back(heap.top());
        heap.pop();
    }

    std::sort(ranked.begin(), ranked.end(), [](const SearchEntry& lhs, const SearchEntry& rhs) {
        return lhs.score > rhs.score;
    });

    std::vector<Chunk> result;
    result.reserve(ranked.size());
    for (const auto& entry : ranked) {
        result.push_back(*entry.chunk);
    }
    return result;
}

bool VectorDatabase::saveToDisk(const std::string& path) const {
    try {
        std::ofstream out(path, std::ios::binary);
        if (!out.is_open()) {
            throw std::runtime_error("Failed to open database file for writing: " + path);
        }

        writeUint32(out, kMagic);
        writeUint32(out, kVersion);
        writeUint64(out, static_cast<std::uint64_t>(chunks_.size()));
        for (const auto& chunk : chunks_) {
            chunk.serialize(out);
        }
        return true;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return false;
    }
}

bool VectorDatabase::loadFromDisk(const std::string& path) {
    try {
        std::ifstream in(path, std::ios::binary);
        if (!in.is_open()) {
            std::cerr << "Failed to open database file for reading: " << path << '\n';
            return false;
        }

        const std::uint32_t magic = readUint32(in);
        if (magic != kMagic) {
            std::cerr << "Invalid database magic number in file: " << path << '\n';
            return false;
        }

        const std::uint32_t version = readUint32(in);
        if (version != kVersion) {
            std::cerr << "Unsupported database version " << version
                      << " in file: " << path << '\n';
            return false;
        }

        const std::uint64_t count = readUint64(in);
        std::vector<Chunk> loaded;
        loaded.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i) {
            loaded.push_back(Chunk::deserialize(in));
        }

        chunks_ = std::move(loaded);
        return true;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return false;
    }
}

const std::vector<Chunk>& VectorDatabase::chunks() const {
    return chunks_;
}

std::size_t VectorDatabase::size() const {
    return chunks_.size();
}

void VectorDatabase::clear() {
    chunks_.clear();
}

float VectorDatabase::cosineSimilarity(const std::vector<float>& lhs, const std::vector<float>& rhs) {
    if (lhs.size() != rhs.size() || lhs.empty()) {
        return -1.0f;
    }

    double dot = 0.0;
    double lhs_norm = 0.0;
    double rhs_norm = 0.0;
    for (std::size_t i = 0; i < lhs.size(); ++i) {
        dot += static_cast<double>(lhs[i]) * static_cast<double>(rhs[i]);
        lhs_norm += static_cast<double>(lhs[i]) * static_cast<double>(lhs[i]);
        rhs_norm += static_cast<double>(rhs[i]) * static_cast<double>(rhs[i]);
    }

    if (lhs_norm <= 0.0 || rhs_norm <= 0.0) {
        return -1.0f;
    }

    return static_cast<float>(dot / (std::sqrt(lhs_norm) * std::sqrt(rhs_norm)));
}
