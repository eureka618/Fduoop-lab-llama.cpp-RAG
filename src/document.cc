#include "document.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace {

bool isUtf8ContinuationByte(unsigned char byte) {
    return (byte & 0xC0U) == 0x80U;
}

}  // namespace

DocumentProcessor::DocumentProcessor(std::size_t chunk_size, std::size_t overlap_size)
    : chunk_size_(chunk_size), overlap_size_(overlap_size) {}

DocumentProcessor::DocumentProcessor(const AppConfig& config)
    : chunk_size_(config.chunk_size), overlap_size_(config.overlap_size) {}

std::vector<Chunk> DocumentProcessor::processNovel(const std::string& filepath) const {
    std::ifstream input(filepath, std::ios::binary);
    if (!input.is_open()) {
        throw std::runtime_error("Failed to open novel file: " + filepath);
    }

    std::vector<Chunk> chunks;
    std::string current_metadata = "未分章";
    std::string current_text;
    std::string line;
    std::size_t next_id = 0;

    while (std::getline(input, line)) {
        line = trimCarriageReturn(std::move(line));
        if (isChapterTitle(line)) {
            auto chapter_chunks = splitChapterText(
                current_text, current_metadata, chunk_size_, overlap_size_, next_id);
            chunks.insert(chunks.end(),
                          std::make_move_iterator(chapter_chunks.begin()),
                          std::make_move_iterator(chapter_chunks.end()));

            current_metadata = line;
            current_text = line;
            current_text.push_back('\n');
            continue;
        }

        current_text.append(line);
        current_text.push_back('\n');
    }

    auto chapter_chunks = splitChapterText(
        current_text, current_metadata, chunk_size_, overlap_size_, next_id);
    chunks.insert(chunks.end(),
                  std::make_move_iterator(chapter_chunks.begin()),
                  std::make_move_iterator(chapter_chunks.end()));

    return chunks;
}

bool DocumentProcessor::isChapterTitle(const std::string& line) {
    if (line.rfind("Chapter ", 0) == 0) {
        return line.size() > 8 && std::isdigit(static_cast<unsigned char>(line[8]));
    }

    if (line.rfind("第", 0) != 0) {
        return false;
    }

    const std::size_t marker = std::min({
        line.find("章"),
        line.find("节"),
        line.find("回"),
        line.find("卷")
    });

    return marker != std::string::npos && marker <= 30;
}

std::string DocumentProcessor::trimCarriageReturn(std::string line) {
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

std::size_t DocumentProcessor::nextUtf8Boundary(const std::string& text, std::size_t index) {
    std::size_t pos = std::min(index, text.size());
    while (pos < text.size() && isUtf8ContinuationByte(static_cast<unsigned char>(text[pos]))) {
        ++pos;
    }
    return pos;
}

std::size_t DocumentProcessor::previousUtf8Boundary(const std::string& text, std::size_t index) {
    std::size_t pos = std::min(index, text.size());
    while (pos > 0 && pos < text.size() &&
           isUtf8ContinuationByte(static_cast<unsigned char>(text[pos]))) {
        --pos;
    }
    return pos;
}

std::size_t DocumentProcessor::chooseSplitPoint(const std::string& text,
                                                std::size_t start,
                                                std::size_t limit) {
    std::size_t end = previousUtf8Boundary(text, limit);
    if (end <= start) {
        end = nextUtf8Boundary(text, limit);
    }
    if (end <= start || end > text.size()) {
        return text.size();
    }

    static const std::string kNewline = "\n";
    static const std::string kFullStop = "\xE3\x80\x82";
    static const std::string kExclamation = "\xEF\xBC\x81";
    static const std::string kQuestion = "\xEF\xBC\x9F";
    const std::string* candidates[] = {&kNewline, &kFullStop, &kExclamation, &kQuestion};

    std::size_t best = start;
    for (const auto* token : candidates) {
        const std::size_t found = text.rfind(*token, end - 1);
        if (found != std::string::npos && found >= start) {
            const std::size_t candidate_end = found + token->size();
            if (candidate_end > best && candidate_end <= end) {
                best = candidate_end;
            }
        }
    }

    return (best > start) ? best : end;
}

std::vector<Chunk> DocumentProcessor::splitChapterText(const std::string& text,
                                                       const std::string& metadata,
                                                       std::size_t chunk_size,
                                                       std::size_t overlap_size,
                                                       std::size_t& next_id) {
    std::vector<Chunk> result;
    if (text.empty() || chunk_size == 0) {
        return result;
    }

    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t limit = std::min(start + chunk_size, text.size());
        std::size_t end = (limit == text.size()) ? text.size() : chooseSplitPoint(text, start, limit);
        if (end <= start) {
            end = std::min(text.size(), nextUtf8Boundary(text, start + 1));
        }
        if (end <= start) {
            break;
        }

        Chunk chunk;
        chunk.id = next_id++;
        chunk.text = text.substr(start, end - start);
        chunk.metadata = metadata;
        result.push_back(std::move(chunk));

        if (end == text.size()) {
            break;
        }

        const std::size_t chunk_bytes = end - start;
        const std::size_t max_overlap = (chunk_bytes > 1)
                                            ? std::min(overlap_size, chunk_bytes - 1)
                                            : 0;
        const std::size_t candidate_start = end - max_overlap;
        std::size_t next_start = nextUtf8Boundary(text, candidate_start);
        if (next_start >= end) {
            next_start = end;
        }
        start = next_start;
    }

    return result;
}
