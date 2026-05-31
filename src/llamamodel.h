#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "config.h"

struct llama_context;
struct llama_model;
struct llama_vocab;
typedef int32_t llama_token;

enum class ModelMode {
    Embedding,
    Generation
};

class LlamaModelBase {
public:
    LlamaModelBase(const AppConfig& config, ModelMode mode);
    virtual ~LlamaModelBase();

    LlamaModelBase(const LlamaModelBase&) = delete;
    LlamaModelBase& operator=(const LlamaModelBase&) = delete;
    LlamaModelBase(LlamaModelBase&& other) noexcept;
    LlamaModelBase& operator=(LlamaModelBase&& other) noexcept;

protected:
    // 通过两次 llama_tokenize 调用精确获取 token 列表。
    std::vector<llama_token> tokenize(const std::string& text,
                                      bool add_special,
                                      bool parse_special) const;

    llama_model* model() const;
    llama_context* context() const;
    const llama_vocab* vocab() const;
    ModelMode mode() const;

private:
    static std::string resolveModelPath(const AppConfig& config, ModelMode mode);

    ModelMode mode_;
    llama_model* model_ = nullptr;
    llama_context* ctx_ = nullptr;
};
