#pragma once

#include <string>
#include <vector>

#include "chunk.h"
#include "config.h"
#include "llamamodel.h"

class GenerationEngine : public LlamaModelBase {
public:
    explicit GenerationEngine(const AppConfig& config);

    // 基于检索出的上下文执行流式生成，并返回完整答案文本。
    std::string generateStream(const std::string& query, const std::vector<Chunk>& chunks);

private:
    int max_output_tokens_;
    float temperature_;
    int top_k_sampler_;
    float top_p_;

    static std::string buildContext(const std::vector<Chunk>& chunks);
    static std::string buildPrompt(const std::string& query, const std::string& context);
    static std::string tokenToPiece(const llama_vocab* vocab, llama_token token);
};
