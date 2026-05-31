#pragma once

#include <string>
#include <vector>

#include "config.h"
#include "document.h"
#include "embeddingengine.h"
#include "generationengine.h"
#include "vectordatabase.h"

class MragApp {
public:
    explicit MragApp(AppConfig config);

    // 执行离线建库流程，并将结果写入数据库文件。
    bool buildKnowledgeBase(const std::string& txt_path, const std::string& db_path);
    bool buildKnowledgeBase(const std::vector<std::string>& txt_paths, const std::string& db_path);

    // 加载数据库并进入命令行问答循环。
    bool chatLoop(const std::string& db_path);

private:
    // 保证 llama 后端生命周期完整包裹所有模型与引擎对象。
    struct BackendGuard {
        BackendGuard();
        ~BackendGuard();

        BackendGuard(const BackendGuard&) = delete;
        BackendGuard& operator=(const BackendGuard&) = delete;
    };

    BackendGuard backend_guard_;
    AppConfig config_;
    DocumentProcessor document_processor_;
    EmbeddingEngine embedding_engine_;
    GenerationEngine generation_engine_;
};
