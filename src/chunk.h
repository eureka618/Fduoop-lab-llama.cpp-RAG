#pragma once

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

struct Chunk {
    std::size_t id = 0;
    std::string text;
    std::string metadata;
    std::vector<float> embedding;

    // 按统一二进制格式写出当前 Chunk，便于数据库持久化。
    void serialize(std::ofstream& out) const;

    // 从二进制流中恢复一个 Chunk，读取失败时抛出异常。
    static Chunk deserialize(std::ifstream& in);
};
