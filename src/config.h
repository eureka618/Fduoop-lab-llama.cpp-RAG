#pragma once

#include <cstddef>
#include <string>

struct AppConfig {
    std::string emb_model_path = "./models/bge-small-zh-v1.5-gguf/bge-small-zh-v1.5-f16.gguf";
    std::string gen_model_path = "./models/Qwen2.5-1.5B-Instruct-GGUF/qwen2.5-1.5b-instruct-q4_k_m.gguf";
    int n_gpu_layers = 99;

    std::size_t chunk_size = 500;
    std::size_t overlap_size = 50;
    std::size_t top_k = 3;

    int gen_n_ctx = 4096;
    int gen_n_batch = 4096;
    int gen_n_ubatch = 512;
    int max_output_tokens = 512;
    float temperature = 0.7f;
    int top_k_sampler = 40;
    float top_p = 0.9f;

    int emb_n_ctx = 512;
    int emb_n_batch = 512;
    int emb_n_ubatch = 512;

    // 从 JSON 文件加载运行配置；若文件不存在则返回默认配置。
    static AppConfig loadFromFile(const std::string& path);
};
