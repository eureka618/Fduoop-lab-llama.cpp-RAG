# Design

## 架构图

```text
                 config.json
                     |
                     v
                AppConfig
                     |
                     v
                 MragApp
        +------------+-------------+
        |                          |
        v                          v
  --ingest mode               --chat mode
        |                          |
        v                          v
DocumentProcessor          VectorDatabase::loadFromDisk
        |                          |
        v                          v
     Chunk list              EmbeddingEngine
        |                          |
        v                          v
EmbeddingEngine            VectorDatabase::search
        |                          |
        v                          v
VectorDatabase::insert      GenerationEngine
        |                          |
        v                          v
VectorDatabase::saveToDisk   Stream answer
```

`EmbeddingEngine` 和 `GenerationEngine` 都继承自 `LlamaModelBase`，统一复用 llama 模型加载、上下文创建、tokenize 和 RAII 资源管理逻辑。

## 模块职责

### `config`

`AppConfig` 保存所有运行参数，包括模型路径、GPU 层数、文档切分参数、检索参数、生成参数和嵌入参数。`loadFromFile()` 使用 `nlohmann/json` 读取 `config.json`，文件不存在时保留默认值。

### `chunk`

`Chunk` 是系统中流转的核心数据结构，包含全局递增 `id`、文本内容 `text`、章节元数据 `metadata` 和向量 `embedding`。它支持二进制序列化和反序列化，长度字段统一使用 `uint64_t` 写入。

### `document`

`DocumentProcessor` 读取 UTF-8 TXT 小说，去除 Windows 换行中的 `\r`，按章节标题切分并打上章节名。切块按字节大小控制，并通过 UTF-8 边界检查避免截断多字节字符。切割点优先对齐到中文句末标点或换行，并保留 overlap。

### `vectordatabase`

`VectorDatabase` 保存全部 `Chunk`，支持单条和批量插入。检索时计算查询向量和文档向量的余弦相似度，并使用最小堆维护 top-k 结果。数据库持久化时写入魔数 `0x4D524147`、版本号和全部 chunk 数据，加载时会校验文件头。

### `llamamodel`

`LlamaModelBase` 负责封装 `llama_model*` 和 `llama_context*` 生命周期。构造函数按 `ModelMode` 区分嵌入模型和生成模型，析构函数先释放 context，再释放 model。类禁止拷贝，支持移动，避免重复释放资源。

### `embeddingengine`

`EmbeddingEngine` 使用 embedding 模型将文本转换为 `vector<float>`。流程包括 UTF-8 清理、tokenize、截断到 `min(n_ctx, n_batch)`、清空 llama memory、构造 batch、执行 `llama_decode`，并优先通过 `llama_get_embeddings_seq` 获取序列向量。

### `generationengine`

`GenerationEngine` 负责 RAG 生成。它将检索到的 chunk 格式化为带出处的上下文，组装 ChatML prompt，完成 prompt prefill，然后按 `top_k -> top_p -> temperature -> dist` 顺序构造 sampler chain，循环采样并流式输出回答。

### `mragapp`

`MragApp` 是应用协调层。`BackendGuard` 作为第一个成员，确保 `llama_backend_init()` 和 `llama_backend_free()` 包裹所有模型对象生命周期。`buildKnowledgeBase()` 负责建库流程，`chatLoop()` 负责加载数据库并进行多轮问答。

### `main`

`main.cc` 解析命令行参数，支持 `--ingest <小说TXT路径> <输出数据库路径>` 和 `--chat <数据库路径>`。程序启动时注册空 llama 日志回调，屏蔽底层日志。

## 建库流程

```text
TXT novel
  -> DocumentProcessor::processNovel
  -> vector<Chunk>
  -> EmbeddingEngine::generateEmbedding for each chunk
  -> VectorDatabase::insert
  -> VectorDatabase::saveToDisk
```

建库阶段只需对同一批小说执行一次。`--ingest` 支持一个或多个 TXT 输入，程序会依次切分每个文档，并重新分配全局递增 chunk id，最终写入同一个数据库文件。生成的数据库文件包含原文片段、章节元数据和对应 embedding。

## 问答流程

```text
User query
  -> EmbeddingEngine::generateEmbedding
  -> VectorDatabase::search
  -> keyword search and neighbor expansion
  -> GenerationEngine::generateStream
  -> streamed answer
```

问答阶段在向量检索之外加入了轻量关键词补检索和相邻 chunk 扩展。这样可以改善小说问答中人名、事件名、固定短语等关键词问题的召回率，同时保留 RAG 的向量检索能力。

## 资源管理

系统遵循 RAII：

- `llama_backend_init()` / `llama_backend_free()` 由 `BackendGuard` 管理。
- `llama_model*` / `llama_context*` 由 `LlamaModelBase` 管理。
- `llama_batch` 在使用后通过 `llama_batch_free()` 释放。
- `llama_sampler*` 在生成结束后通过 `llama_sampler_free()` 释放。

## 错误处理

- 模型文件不存在时抛出带路径信息的 `std::runtime_error`。
- 数据库魔数或版本号不匹配时拒绝加载并输出原因。
- `llama_decode` 返回非零时输出错误信息，并结束当前推理流程。
- Prompt 超出上下文窗口时输出警告并跳过本次回答。
- 配置文件不存在时不报错，使用默认配置继续运行。

## 已知局限性

- 当前向量数据库使用内存线性扫描，适合课程作业和中小文本，不适合百万级 chunk。
- 当前生成模型较小，复杂推理和文学概括问题可能不如大模型稳定。
- 多文档建库会写入同一个向量数据库；当前 metadata 仍以章节名为主，未额外记录源文件名。
- Windows 下动态库需要加入 `PATH`；Linux 下通常由构建产物路径自动解析。
- 关键词补检索是启发式策略，能提高召回，但不是完整搜索引擎。
