#pragma once

#include <string>
#include <vector>

#include "config.h"
#include "llamamodel.h"

class EmbeddingEngine : public LlamaModelBase {
public:
    explicit EmbeddingEngine(const AppConfig& config);

    // 将输入文本编码为固定维度的嵌入向量。
    std::vector<float> generateEmbedding(const std::string& text);

private:
    int n_ctx_limit_;
    int n_batch_limit_;

    static std::string sanitizeUtf8(const std::string& text);
};
