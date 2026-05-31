#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include <llama.h>

#include "config.h"
#include "mragapp.h"

namespace {

void printUsage(const char* program_name) {
    std::cerr << "Usage:\n";
    std::cerr << "  " << program_name << " --ingest <novel.txt> [more.txt ...] <database.bin>\n";
    std::cerr << "  " << program_name << " --chat <database.bin>\n";
}

}  // namespace

int main(int argc, char** argv) {
    llama_log_set(
        [](enum ggml_log_level, const char*, void*) {
        },
        nullptr);

    if (argc < 3) {
        printUsage(argv[0]);
        return 1;
    }

    try {
        const AppConfig config = AppConfig::loadFromFile("config.json");
        MragApp app(config);

        const std::string mode = argv[1];
        if (mode == "--ingest") {
            if (argc < 4) {
                printUsage(argv[0]);
                return 1;
            }

            std::vector<std::string> txt_paths;
            for (int i = 2; i < argc - 1; ++i) {
                txt_paths.emplace_back(argv[i]);
            }
            const std::string db_path = argv[argc - 1];
            return app.buildKnowledgeBase(txt_paths, db_path) ? 0 : 1;
        }

        if (mode == "--chat") {
            if (argc != 3) {
                printUsage(argv[0]);
                return 1;
            }
            return app.chatLoop(argv[2]) ? 0 : 1;
        }

        printUsage(argv[0]);
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    }
}
