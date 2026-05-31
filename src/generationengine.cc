#include "generationengine.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

#include <llama.h>

GenerationEngine::GenerationEngine(const AppConfig& config)
    : LlamaModelBase(config, ModelMode::Generation),
      max_output_tokens_(config.max_output_tokens),
      temperature_(config.temperature),
      top_k_sampler_(config.top_k_sampler),
      top_p_(config.top_p) {}

std::string GenerationEngine::generateStream(const std::string& query, const std::vector<Chunk>& chunks) {
    llama_memory_clear(llama_get_memory(context()), true);

    const std::string context_text = buildContext(chunks);
    const std::string prompt = buildPrompt(query, context_text);
    std::vector<llama_token> prompt_tokens = tokenize(prompt, false, true);
    if (prompt_tokens.empty()) {
        throw std::runtime_error("Prompt tokenization produced no tokens.");
    }

    const uint32_t n_ctx = llama_n_ctx(context());
    if (prompt_tokens.size() >= n_ctx) {
        std::cerr << "Warning: prompt exceeds the generation context window; skipping this query.\n";
        return {};
    }

    llama_batch prefill = llama_batch_init(static_cast<int32_t>(prompt_tokens.size()), 0, 1);
    prefill.n_tokens = static_cast<int32_t>(prompt_tokens.size());
    for (int32_t i = 0; i < prefill.n_tokens; ++i) {
        prefill.token[i] = prompt_tokens[static_cast<std::size_t>(i)];
        prefill.pos[i] = i;
        prefill.n_seq_id[i] = 1;
        prefill.seq_id[i][0] = 0;
        prefill.logits[i] = (i == prefill.n_tokens - 1) ? 1 : 0;
    }

    const int32_t prefill_result = llama_decode(context(), prefill);
    if (prefill_result != 0) {
        llama_batch_free(prefill);
        std::cerr << "llama_decode failed during prompt prefill with code: "
                  << prefill_result << '\n';
        return {};
    }

    auto sampler_params = llama_sampler_chain_default_params();
    sampler_params.no_perf = true;
    llama_sampler* sampler = llama_sampler_chain_init(sampler_params);
    llama_sampler_chain_add(sampler, llama_sampler_init_top_k(top_k_sampler_));
    llama_sampler_chain_add(sampler, llama_sampler_init_top_p(top_p_, 1));
    llama_sampler_chain_add(sampler, llama_sampler_init_temp(temperature_));
    llama_sampler_chain_add(sampler, llama_sampler_init_dist(LLAMA_DEFAULT_SEED));

    llama_batch next_batch = llama_batch_init(1, 0, 1);
    std::string answer;

    for (int generated = 0; generated < max_output_tokens_; ++generated) {
        const llama_token token = llama_sampler_sample(sampler, context(), -1);
        if (llama_vocab_is_eog(vocab(), token)) {
            break;
        }

        llama_sampler_accept(sampler, token);

        const std::string piece = tokenToPiece(vocab(), token);
        std::cout << piece << std::flush;
        answer += piece;

        next_batch.n_tokens = 1;
        next_batch.token[0] = token;
        next_batch.pos[0] = static_cast<llama_pos>(prompt_tokens.size() + static_cast<std::size_t>(generated));
        next_batch.n_seq_id[0] = 1;
        next_batch.seq_id[0][0] = 0;
        next_batch.logits[0] = 1;

        const int32_t decode_result = llama_decode(context(), next_batch);
        if (decode_result != 0) {
            std::cerr << "\nllama_decode failed during autoregressive generation with code: "
                      << decode_result << '\n';
            break;
        }
    }

    llama_sampler_free(sampler);
    llama_batch_free(next_batch);
    llama_batch_free(prefill);
    std::cout << '\n';
    return answer;
}

std::string GenerationEngine::buildContext(const std::vector<Chunk>& chunks) {
    std::string context;
    for (const auto& chunk : chunks) {
        context += "[出处: ";
        context += chunk.metadata.empty() ? "未知章节" : chunk.metadata;
        context += "]\n";
        context += chunk.text;
        if (context.empty() || context.back() != '\n') {
            context.push_back('\n');
        }
        context.push_back('\n');
    }
    return context;
}

std::string GenerationEngine::buildPrompt(const std::string& query, const std::string& context) {
    std::string prompt;
    prompt += "<|im_start|>system\n";
    prompt += "你是一个严谨的小说阅读助手。请你【必须并且只能】根据下面提供的[参考上下文]来回答用户的问题。\n";
    prompt += "每个事实都必须能在参考上下文中找到依据，不要根据常识、剧情印象或猜测补全答案。\n";
    prompt += "如果上下文中有答案，请简明回答并引用出处；如果上下文中没有明确提到相关信息，请直接回答\"根据当前片段无法得到答案。\"。\n";
    prompt += "<|im_end|>\n";
    prompt += "<|im_start|>user\n";
    prompt += "[参考上下文]：\n";
    prompt += context;
    prompt += "用户问题：";
    prompt += query;
    prompt += "<|im_end|>\n";
    prompt += "<|im_start|>assistant\n";
    return prompt;
}

std::string GenerationEngine::tokenToPiece(const llama_vocab* vocab, llama_token token) {
    std::vector<char> buffer(256);
    int written = llama_token_to_piece(vocab, token, buffer.data(), buffer.size(), 0, true);
    if (written < 0) {
        buffer.resize(static_cast<std::size_t>(-written));
        written = llama_token_to_piece(vocab, token, buffer.data(), buffer.size(), 0, true);
    }

    if (written < 0) {
        throw std::runtime_error("Failed to convert token to text piece.");
    }

    return std::string(buffer.data(), static_cast<std::size_t>(written));
}
