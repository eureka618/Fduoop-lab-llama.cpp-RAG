#include "embeddingengine.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

#include <llama.h>

namespace {

int utf8SequenceLength(unsigned char lead) {
    if ((lead & 0x80U) == 0x00U) {
        return 1;
    }
    if ((lead & 0xE0U) == 0xC0U) {
        return 2;
    }
    if ((lead & 0xF0U) == 0xE0U) {
        return 3;
    }
    if ((lead & 0xF8U) == 0xF0U) {
        return 4;
    }
    return 0;
}

bool isContinuationByte(unsigned char byte) {
    return (byte & 0xC0U) == 0x80U;
}

}  // namespace

EmbeddingEngine::EmbeddingEngine(const AppConfig& config)
    : LlamaModelBase(config, ModelMode::Embedding),
      n_ctx_limit_(config.emb_n_ctx),
      n_batch_limit_(config.emb_n_batch) {}

std::vector<float> EmbeddingEngine::generateEmbedding(const std::string& text) {
    const std::string cleaned = sanitizeUtf8(text);
    std::vector<llama_token> tokens = tokenize(cleaned, true, true);
    if (tokens.empty()) {
        throw std::runtime_error("Embedding input produced no valid tokens.");
    }

    const std::size_t max_tokens = static_cast<std::size_t>(std::max(1, std::min(n_ctx_limit_, n_batch_limit_)));
    if (tokens.size() > max_tokens) {
        tokens.resize(max_tokens);
    }

    llama_memory_clear(llama_get_memory(context()), true);

    llama_batch batch = llama_batch_init(static_cast<int32_t>(tokens.size()), 0, 1);
    batch.n_tokens = static_cast<int32_t>(tokens.size());
    for (int32_t i = 0; i < batch.n_tokens; ++i) {
        batch.token[i] = tokens[static_cast<std::size_t>(i)];
        batch.pos[i] = i;
        batch.n_seq_id[i] = 1;
        batch.seq_id[i][0] = 0;
        batch.logits[i] = (i == batch.n_tokens - 1) ? 1 : 0;
    }

    const int32_t decode_result = llama_decode(context(), batch);
    if (decode_result != 0) {
        llama_batch_free(batch);
        throw std::runtime_error("llama_decode failed in embedding generation with code: " +
                                 std::to_string(decode_result));
    }

    const float* embedding_ptr = llama_get_embeddings_seq(context(), 0);
    if (embedding_ptr == nullptr) {
        embedding_ptr = llama_get_embeddings(context());
    }
    if (embedding_ptr == nullptr) {
        llama_batch_free(batch);
        throw std::runtime_error("Failed to retrieve embedding vector from llama context.");
    }

    const int32_t dim = llama_model_n_embd(model());
    std::vector<float> embedding(static_cast<std::size_t>(dim));
    std::memcpy(embedding.data(), embedding_ptr, static_cast<std::size_t>(dim) * sizeof(float));

    llama_batch_free(batch);
    return embedding;
}

std::string EmbeddingEngine::sanitizeUtf8(const std::string& text) {
    std::string cleaned;
    cleaned.reserve(text.size());

    for (std::size_t i = 0; i < text.size();) {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        const int seq_len = utf8SequenceLength(lead);
        if (seq_len == 0) {
            ++i;
            continue;
        }

        if (i + static_cast<std::size_t>(seq_len) > text.size()) {
            break;
        }

        bool valid = true;
        for (int j = 1; j < seq_len; ++j) {
            const unsigned char byte = static_cast<unsigned char>(text[i + static_cast<std::size_t>(j)]);
            if (!isContinuationByte(byte)) {
                valid = false;
                break;
            }
        }

        if (!valid) {
            ++i;
            continue;
        }

        cleaned.append(text, i, static_cast<std::size_t>(seq_len));
        i += static_cast<std::size_t>(seq_len);
    }

    return cleaned;
}
