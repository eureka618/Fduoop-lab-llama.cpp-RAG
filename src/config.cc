#include "config.h"

#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

namespace {

template <typename T>
void assignIfPresent(const nlohmann::json& object, const char* key, T& target) {
    if (object.contains(key) && !object.at(key).is_null()) {
        target = object.at(key).get<T>();
    }
}

}  // namespace

AppConfig AppConfig::loadFromFile(const std::string& path) {
    AppConfig config;

    std::ifstream input(path);
    if (!input.is_open()) {
        return config;
    }

    nlohmann::json root;
    try {
        input >> root;
    } catch (const nlohmann::json::parse_error& error) {
        throw std::runtime_error("Failed to parse config file '" + path + "': " + error.what());
    }

    if (root.contains("models") && root["models"].is_object()) {
        const auto& models = root["models"];
        assignIfPresent(models, "embedding", config.emb_model_path);
        assignIfPresent(models, "generation", config.gen_model_path);
        assignIfPresent(models, "n_gpu_layers", config.n_gpu_layers);
    }

    if (root.contains("document") && root["document"].is_object()) {
        const auto& document = root["document"];
        assignIfPresent(document, "chunk_size", config.chunk_size);
        assignIfPresent(document, "overlap_size", config.overlap_size);
    }

    if (root.contains("retrieval") && root["retrieval"].is_object()) {
        const auto& retrieval = root["retrieval"];
        assignIfPresent(retrieval, "top_k", config.top_k);
    }

    if (root.contains("generation") && root["generation"].is_object()) {
        const auto& generation = root["generation"];
        assignIfPresent(generation, "n_ctx", config.gen_n_ctx);
        assignIfPresent(generation, "n_batch", config.gen_n_batch);
        assignIfPresent(generation, "n_ubatch", config.gen_n_ubatch);
        assignIfPresent(generation, "max_output_tokens", config.max_output_tokens);
        assignIfPresent(generation, "temperature", config.temperature);
        assignIfPresent(generation, "top_k", config.top_k_sampler);
        assignIfPresent(generation, "top_p", config.top_p);
    }

    if (root.contains("embedding") && root["embedding"].is_object()) {
        const auto& embedding = root["embedding"];
        assignIfPresent(embedding, "n_ctx", config.emb_n_ctx);
        assignIfPresent(embedding, "n_batch", config.emb_n_batch);
        assignIfPresent(embedding, "n_ubatch", config.emb_n_ubatch);
    }

    return config;
}
