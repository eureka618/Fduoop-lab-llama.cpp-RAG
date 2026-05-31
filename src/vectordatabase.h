#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "chunk.h"

class VectorDatabase {
public:
    void insert(const Chunk& chunk);
    void insert(Chunk&& chunk);
    void insert(const std::vector<Chunk>& chunks);
    void insert(std::vector<Chunk>&& chunks);

    // 返回与查询向量最相近的 top_k 个文本块。
    std::vector<Chunk> search(const std::vector<float>& query_emb, std::size_t top_k) const;

    // 将数据库按带文件头的二进制格式持久化到磁盘。
    bool saveToDisk(const std::string& path) const;

    // 读取数据库文件并校验文件头，失败时返回 false。
    bool loadFromDisk(const std::string& path);

    const std::vector<Chunk>& chunks() const;
    std::size_t size() const;
    void clear();

private:
    static constexpr std::uint32_t kMagic = 0x4D524147U;
    static constexpr std::uint32_t kVersion = 1U;

    std::vector<Chunk> chunks_;

    static float cosineSimilarity(const std::vector<float>& lhs, const std::vector<float>& rhs);
};
