#include "chunk.h"

#include <stdexcept>

namespace {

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

void writeString(std::ofstream& out, const std::string& value) {
    writeUint64(out, static_cast<std::uint64_t>(value.size()));
    out.write(value.data(), static_cast<std::streamsize>(value.size()));
    if (!out) {
        throw std::runtime_error("Failed to write string field.");
    }
}

std::string readString(std::ifstream& in) {
    const auto size = readUint64(in);
    std::string value(size, '\0');
    if (size > 0) {
        in.read(value.data(), static_cast<std::streamsize>(size));
        if (!in) {
            throw std::runtime_error("Failed to read string field.");
        }
    }
    return value;
}

void writeEmbedding(std::ofstream& out, const std::vector<float>& embedding) {
    writeUint64(out, static_cast<std::uint64_t>(embedding.size()));
    if (!embedding.empty()) {
        const auto* raw = reinterpret_cast<const char*>(embedding.data());
        const auto bytes = static_cast<std::streamsize>(embedding.size() * sizeof(float));
        out.write(raw, bytes);
        if (!out) {
            throw std::runtime_error("Failed to write embedding field.");
        }
    }
}

std::vector<float> readEmbedding(std::ifstream& in) {
    const auto size = readUint64(in);
    std::vector<float> embedding(size);
    if (size > 0) {
        auto* raw = reinterpret_cast<char*>(embedding.data());
        const auto bytes = static_cast<std::streamsize>(size * sizeof(float));
        in.read(raw, bytes);
        if (!in) {
            throw std::runtime_error("Failed to read embedding field.");
        }
    }
    return embedding;
}

}  // namespace

void Chunk::serialize(std::ofstream& out) const {
    writeUint64(out, static_cast<std::uint64_t>(id));
    writeString(out, text);
    writeString(out, metadata);
    writeEmbedding(out, embedding);
}

Chunk Chunk::deserialize(std::ifstream& in) {
    Chunk chunk;
    chunk.id = static_cast<std::size_t>(readUint64(in));
    chunk.text = readString(in);
    chunk.metadata = readString(in);
    chunk.embedding = readEmbedding(in);
    return chunk;
}
