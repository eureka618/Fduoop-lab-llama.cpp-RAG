#include "llamamodel.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <utility>

#include <llama.h>

namespace {

llama_context_params buildContextParams(const AppConfig& config, ModelMode mode) {
    llama_context_params params = llama_context_default_params();

    if (mode == ModelMode::Embedding) {
        params.n_ctx = static_cast<uint32_t>(config.emb_n_ctx);
        params.n_batch = static_cast<uint32_t>(config.emb_n_batch);
        params.n_ubatch = static_cast<uint32_t>(config.emb_n_ubatch);
        params.embeddings = true;
        params.pooling_type = LLAMA_POOLING_TYPE_MEAN;
    } else {
        params.n_ctx = static_cast<uint32_t>(config.gen_n_ctx);
        params.n_batch = static_cast<uint32_t>(config.gen_n_batch);
        params.n_ubatch = static_cast<uint32_t>(config.gen_n_ubatch);
        params.embeddings = false;
    }

    return params;
}

llama_model_params buildModelParams(const AppConfig& config) {
    llama_model_params params = llama_model_default_params();
    params.n_gpu_layers = config.n_gpu_layers;
    return params;
}

}  // namespace

LlamaModelBase::LlamaModelBase(const AppConfig& config, ModelMode mode)
    : mode_(mode) {
    const std::string model_path = resolveModelPath(config, mode);

    const auto model_params = buildModelParams(config);
    model_ = llama_model_load_from_file(model_path.c_str(), model_params);
    if (model_ == nullptr) {
        throw std::runtime_error("Failed to load llama model from path: " + model_path);
    }

    const auto ctx_params = buildContextParams(config, mode);
    ctx_ = llama_init_from_model(model_, ctx_params);
    if (ctx_ == nullptr) {
        llama_model_free(model_);
        model_ = nullptr;
        throw std::runtime_error("Failed to create llama context for model: " + model_path);
    }
}

LlamaModelBase::~LlamaModelBase() {
    if (ctx_ != nullptr) {
        llama_free(ctx_);
        ctx_ = nullptr;
    }
    if (model_ != nullptr) {
        llama_model_free(model_);
        model_ = nullptr;
    }
}

LlamaModelBase::LlamaModelBase(LlamaModelBase&& other) noexcept
    : mode_(other.mode_),
      model_(other.model_),
      ctx_(other.ctx_) {
    other.model_ = nullptr;
    other.ctx_ = nullptr;
}

LlamaModelBase& LlamaModelBase::operator=(LlamaModelBase&& other) noexcept {
    if (this == &other) {
        return *this;
    }

    if (ctx_ != nullptr) {
        llama_free(ctx_);
    }
    if (model_ != nullptr) {
        llama_model_free(model_);
    }

    mode_ = other.mode_;
    model_ = other.model_;
    ctx_ = other.ctx_;

    other.model_ = nullptr;
    other.ctx_ = nullptr;
    return *this;
}

std::vector<llama_token> LlamaModelBase::tokenize(const std::string& text,
                                                  bool add_special,
                                                  bool parse_special) const {
    if (text.empty()) {
        return {};
    }

    const auto* model_vocab = vocab();
    if (model_vocab == nullptr) {
        throw std::runtime_error("Failed to access llama vocabulary.");
    }

    const int32_t text_len = static_cast<int32_t>(text.size());
    const int32_t probe = llama_tokenize(
        model_vocab, text.data(), text_len, nullptr, 0, add_special, parse_special);
    if (probe >= 0) {
        return {};
    }

    std::vector<llama_token> tokens(static_cast<std::size_t>(-probe));
    const int32_t actual = llama_tokenize(model_vocab,
                                          text.data(),
                                          text_len,
                                          tokens.data(),
                                          static_cast<int32_t>(tokens.size()),
                                          add_special,
                                          parse_special);
    if (actual < 0) {
        throw std::runtime_error("Failed to tokenize input text.");
    }

    tokens.resize(static_cast<std::size_t>(actual));
    return tokens;
}

llama_model* LlamaModelBase::model() const {
    return model_;
}

llama_context* LlamaModelBase::context() const {
    return ctx_;
}

const llama_vocab* LlamaModelBase::vocab() const {
    return model_ != nullptr ? llama_model_get_vocab(model_) : nullptr;
}

ModelMode LlamaModelBase::mode() const {
    return mode_;
}

std::string LlamaModelBase::resolveModelPath(const AppConfig& config, ModelMode mode) {
    const std::string& path = (mode == ModelMode::Embedding)
                                  ? config.emb_model_path
                                  : config.gen_model_path;
    if (path.empty()) {
        throw std::runtime_error("Model path is empty.");
    }

    if (!std::filesystem::exists(path)) {
        throw std::runtime_error("Model file does not exist: " + path);
    }

    return path;
}
