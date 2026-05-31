# Local MRAG

基于 `llama.cpp` C API 的本地 RAG 小说问答系统。程序支持离线建库和在线问答两种模式，默认使用《地下室手记》作为测试文本。

## 依赖安装

推荐在 Ubuntu 22.04 / 24.04 x86-64 环境编译运行：

```bash
sudo apt update
sudo apt install -y build-essential cmake git
```

项目依赖：

- `llama.cpp`：通过 `CMakeLists.txt` 的 `FetchContent` 自动拉取，或使用本项目 `third_party/llama.cpp`。
- `nlohmann/json`：通过 `CMakeLists.txt` 的 `FetchContent` 自动拉取，或使用本项目 `third_party/json`。

Windows 下也可使用 Visual Studio 2022 自带 CMake 编译，本项目已在 Windows + MSVC 环境下通过 Release 编译。

## 平台验证

本项目已完成以下环境下的实际编译运行验证：

- Windows + Visual Studio 2022 + CMake
- WSL Ubuntu 环境

在 WSL 中可直接访问 Windows 目录，示例路径如下：

```bash
cd /mnt/d/lab/ooplab
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux -j
```

## 模型文件

请将 GGUF 模型放在 `models/` 目录下。当前 `config.json` 默认路径如下：

```text
models/
├── bge-small-zh-v1.5-gguf/
│   └── bge-small-zh-v1.5-f16.gguf
└── Qwen2.5-1.5B-Instruct-GGUF/
    └── qwen2.5-1.5b-instruct-q4_k_m.gguf
```

推荐下载来源：

- BGE embedding 模型：`bge-small-zh-v1.5-f16.gguf`
- Qwen 生成模型：`qwen2.5-1.5b-instruct-q4_k_m.gguf`

参考地址：

- https://huggingface.co/CompendiumLabs/bge-small-zh-v1.5-gguf
- https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF

## 编译

Linux / WSL：

```bash
cd <project-root>
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Windows PowerShell：

```powershell
cd D:\lab\ooplab
cmake -S . -B build
cmake --build build --config Release --target mrag
```

如果系统中没有全局 `cmake` 命令，可使用 Visual Studio 自带的 `cmake.exe`。

## 运行

离线建库，只需对同一批小说执行一次。单文档示例：

```bash
./build/mrag --ingest ./data/underground.txt ./underground.db
```

多文档建库示例，最后一个参数是输出数据库路径：

```bash
./build/mrag --ingest ./data/book1.txt ./data/book2.txt ./multi.db
```

Windows PowerShell 示例：

```powershell
cd D:\lab\ooplab
$env:PATH = "D:\lab\ooplab\build\bin\Release;$env:PATH"
.\build\Release\mrag.exe --ingest "D:\lab\地下室手记txt.txt" "D:\lab\ooplab\underground.db"
```

在线问答：

```bash
./build/mrag --chat ./underground.db
```

Windows PowerShell 示例：

```powershell
cd D:\lab\ooplab
$env:PATH = "D:\lab\ooplab\build\bin\Release;$env:PATH"
.\build\Release\mrag.exe --chat "D:\lab\ooplab\underground.db"
```

进入问答模式后，输入问题并回车。输入 `exit` 或 `quit` 退出。

## 问答示例

以下为本项目在《地下室手记》数据库上的测试问题示例，可用于验证系统能够完成检索、上下文拼接和流式回答：

```text
> 地下室人为什么说自己是病人？
> 主人公如何看待自己与其他“实干家”和“正常人”的区别？
> 主人公与他的仆人阿波罗之间是什么关系？
> 主人公为什么说“二二得四”是令人厌恶的东西？
```

受本地小模型规模和检索片段覆盖范围影响，复杂文学细节题可能出现回答不完整的情况；系统会尽量基于检索上下文作答。

## 配置文件

程序启动时默认读取当前工作目录下的 `config.json`。如果文件不存在，程序会使用代码中的默认值继续运行。

主要配置项包括：

- `models.embedding`：嵌入模型路径。
- `models.generation`：生成模型路径。
- `document.chunk_size`：文本块字节大小。
- `document.overlap_size`：相邻文本块重叠字节数。
- `retrieval.top_k`：向量检索返回片段数量。
- `generation`：上下文窗口、输出长度和采样参数。
- `embedding`：嵌入模型上下文和 batch 参数。

## 已知问题和局限性

- 当前生成模型为 `Qwen2.5-1.5B-Instruct` 量化版本，复杂文学分析问题仍可能回答不完整。
- 检索采用内存中的线性扫描和最小堆，适合课程规模文本，不适合超大规模语料。
- `--ingest` 模式支持一次传入多个 TXT 文件，最后一个参数作为输出数据库路径。
- Windows 下运行时需要确保 `llama.dll`、`ggml.dll` 等动态库所在目录在 `PATH` 中。
- 程序依赖合法 UTF-8 文本；文档切分会避免截断 UTF-8 多字节字符。
