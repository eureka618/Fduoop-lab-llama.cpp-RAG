#include "mragapp.h"

#include <exception>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <llama.h>

namespace {

bool isUtf8ContinuationByte(unsigned char byte) {
    return (byte & 0xC0U) == 0x80U;
}

std::vector<std::string> splitUtf8Chars(const std::string& text) {
    std::vector<std::string> chars;
    for (std::size_t i = 0; i < text.size();) {
        std::size_t j = i + 1;
        while (j < text.size() && isUtf8ContinuationByte(static_cast<unsigned char>(text[j]))) {
            ++j;
        }
        chars.push_back(text.substr(i, j - i));
        i = j;
    }
    return chars;
}

std::vector<std::string> buildQueryTerms(const std::string& query) {
    const auto chars = splitUtf8Chars(query);
    std::set<std::string> terms;

    for (std::size_t n = 2; n <= 4; ++n) {
        if (chars.size() < n) {
            continue;
        }
        for (std::size_t i = 0; i + n <= chars.size(); ++i) {
            std::string term;
            for (std::size_t j = 0; j < n; ++j) {
                term += chars[i + j];
            }
            if (term.find_first_of("？，。、；：！？“”\"'（）() ") == std::string::npos) {
                terms.insert(term);
            }
        }
    }

    return {terms.begin(), terms.end()};
}

std::vector<Chunk> lexicalSearch(const VectorDatabase& database,
                                 const std::string& query,
                                 std::size_t max_hits) {
    const auto terms = buildQueryTerms(query);
    std::map<std::string, std::size_t> document_frequency;
    for (const auto& term : terms) {
        for (const auto& chunk : database.chunks()) {
            if (chunk.text.find(term) != std::string::npos) {
                ++document_frequency[term];
            }
        }
    }

    std::multimap<double, const Chunk*, std::greater<double>> scored;

    for (const auto& chunk : database.chunks()) {
        double score = 0.0;
        for (const auto& term : terms) {
            const auto df_it = document_frequency.find(term);
            if (df_it == document_frequency.end() || df_it->second == 0 || df_it->second > 80) {
                continue;
            }
            if (chunk.text.find(term) != std::string::npos) {
                const double rarity = std::log(1.0 + static_cast<double>(database.size()) /
                                                        static_cast<double>(df_it->second));
                score += static_cast<double>(term.size() * term.size()) * rarity;
            }
        }
        if (score > 0) {
            scored.emplace(score, &chunk);
        }
    }

    std::vector<Chunk> result;
    result.reserve(std::min(max_hits, scored.size()));
    for (const auto& [score, chunk] : scored) {
        (void)score;
        result.push_back(*chunk);
        if (result.size() >= max_hits) {
            break;
        }
    }
    return result;
}

std::vector<Chunk> expandWithNeighborChunks(const VectorDatabase& database,
                                            const std::vector<Chunk>& semantic_hits,
                                            const std::vector<Chunk>& lexical_hits,
                                            std::size_t neighbor_window,
                                            std::size_t max_chunks) {
    std::set<std::size_t> selected_ids;
    std::vector<Chunk> hits = lexical_hits;
    hits.insert(hits.end(), semantic_hits.begin(), semantic_hits.end());

    for (const auto& hit : hits) {
        const std::size_t begin = (hit.id > neighbor_window) ? hit.id - neighbor_window : 0;
        const std::size_t end = hit.id + neighbor_window;
        for (std::size_t id = begin; id <= end; ++id) {
            selected_ids.insert(id);
            if (selected_ids.size() >= max_chunks) {
                break;
            }
        }
        if (selected_ids.size() >= max_chunks) {
            break;
        }
    }

    std::vector<Chunk> expanded;
    expanded.reserve(selected_ids.size());
    const auto& all_chunks = database.chunks();
    for (std::size_t id : selected_ids) {
        if (id < all_chunks.size()) {
            expanded.push_back(all_chunks[id]);
        }
    }
    return expanded;
}

}  // namespace

MragApp::BackendGuard::BackendGuard() {
    llama_backend_init();
}

MragApp::BackendGuard::~BackendGuard() {
    llama_backend_free();
}

MragApp::MragApp(AppConfig config)
    : backend_guard_(),
      config_(std::move(config)),
      document_processor_(config_),
      embedding_engine_(config_),
      generation_engine_(config_) {}

bool MragApp::buildKnowledgeBase(const std::string& txt_path, const std::string& db_path) {
    return buildKnowledgeBase(std::vector<std::string>{txt_path}, db_path);
}

bool MragApp::buildKnowledgeBase(const std::vector<std::string>& txt_paths, const std::string& db_path) {
    try {
        if (txt_paths.empty()) {
            std::cerr << "No input documents were provided.\n";
            return false;
        }

        std::vector<Chunk> chunks;
        for (const auto& txt_path : txt_paths) {
            std::cout << "Reading and splitting document: " << txt_path << '\n';
            std::vector<Chunk> document_chunks = document_processor_.processNovel(txt_path);
            for (auto& chunk : document_chunks) {
                chunk.id = chunks.size();
                chunks.push_back(std::move(chunk));
            }
        }

        if (chunks.empty()) {
            std::cerr << "No chunks were produced from input documents.\n";
            return false;
        }

        VectorDatabase database;
        std::cout << "Generating embeddings for " << chunks.size() << " chunks...\n";
        for (std::size_t i = 0; i < chunks.size(); ++i) {
            chunks[i].embedding = embedding_engine_.generateEmbedding(chunks[i].text);
            database.insert(std::move(chunks[i]));

            if ((i + 1) % 10 == 0 || i + 1 == chunks.size()) {
                std::cout << "Embedded " << (i + 1) << "/" << chunks.size() << " chunks\n";
            }
        }

        std::cout << "Saving vector database to disk...\n";
        if (!database.saveToDisk(db_path)) {
            std::cerr << "Failed to save vector database: " << db_path << '\n';
            return false;
        }

        std::cout << "Knowledge base built successfully: " << db_path << '\n';
        return true;
    } catch (const std::exception& error) {
        std::cerr << "Knowledge base build failed: " << error.what() << '\n';
        return false;
    }
}

bool MragApp::chatLoop(const std::string& db_path) {
    try {
        VectorDatabase database;
        std::cout << "Loading vector database...\n";
        if (!database.loadFromDisk(db_path)) {
            return false;
        }

        std::cout << "Database loaded. Enter your question, or type 'exit' to quit.\n";
        for (std::string query; std::cout << "\n> ", std::getline(std::cin, query);) {
            if (query == "exit" || query == "quit") {
                break;
            }
            if (query.empty()) {
                continue;
            }

            std::vector<float> query_embedding = embedding_engine_.generateEmbedding(query);
            std::vector<Chunk> related_chunks = database.search(query_embedding, config_.top_k);
            std::vector<Chunk> keyword_chunks = lexicalSearch(database, query, config_.top_k);
            related_chunks = expandWithNeighborChunks(database, related_chunks, keyword_chunks, 1, 16);
            if (related_chunks.empty()) {
                std::cout << "No relevant chunks were found in the database.\n";
                continue;
            }

            std::cout << "Assistant: ";
            generation_engine_.generateStream(query, related_chunks);
        }

        return true;
    } catch (const std::exception& error) {
        std::cerr << "Chat loop failed: " << error.what() << '\n';
        return false;
    }
}
