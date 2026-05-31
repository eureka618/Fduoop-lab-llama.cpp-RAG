#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "chunk.h"
#include "config.h"

class DocumentProcessor {
public:
    explicit DocumentProcessor(std::size_t chunk_size, std::size_t overlap_size);
    explicit DocumentProcessor(const AppConfig& config);

    // 读取 UTF-8 小说文本，按章节与块大小切分为 Chunk 列表。
    std::vector<Chunk> processNovel(const std::string& filepath) const;

private:
    std::size_t chunk_size_;
    std::size_t overlap_size_;

    static bool isChapterTitle(const std::string& line);
    static std::string trimCarriageReturn(std::string line);
    static std::size_t nextUtf8Boundary(const std::string& text, std::size_t index);
    static std::size_t previousUtf8Boundary(const std::string& text, std::size_t index);
    static std::size_t chooseSplitPoint(const std::string& text, std::size_t start, std::size_t limit);
    static std::vector<Chunk> splitChapterText(const std::string& text,
                                               const std::string& metadata,
                                               std::size_t chunk_size,
                                               std::size_t overlap_size,
                                               std::size_t& next_id);
};
