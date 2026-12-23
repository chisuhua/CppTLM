# CppTLM 指南文档

> **版本**: 1.6
> **最后更新**: 2026-12-24 (同步 `TLM_UNIT_EXAMPLES.md` 用例计数 20→22 —— 含 2 个 PoC 退役后迁移到标准 TlmUnit 设计的判据用例)

---

## 指南文档

| 文档 | 说明 | 适用对象 |
|------|------|---------|
| [GETTING_STARTED.md](./GETTING_STARTED.md) | 快速开始（构建、运行第一个仿真） | 新用户 |
| [TOPOLOGY_USER_GUIDE.md](./TOPOLOGY_USER_GUIDE.md) | 拓扑配置与仿真流程 | 用户/开发者 |
| [PYTHON_TOOLING_GUIDE.md](./PYTHON_TOOLING_GUIDE.md) | Python 验证工具链使用 | 用户/开发者 |
| [CREDIT_FLOW_USER_GUIDE.md](./CREDIT_FLOW_USER_GUIDE.md) | Credit-based Flow Control | 用户/开发者 |
| [DEVELOPER_GUIDE.md](./DEVELOPER_GUIDE.md) | 开发者指南（模块开发、调试） | 开发者 |
| [UE_DRIVER_MIGRATION_GUIDE.md](./UE_DRIVER_MIGRATION_GUIDE.md) | UE driver 移植指南（framebuffer_size 单一真源约定） | UE driver 作者 |
| [cep-usage.md](./cep-usage.md) | **CEP 使用手册**（Stage 4+ 维护态交接：10 分钟上手 / 载体地图 / 新增协议族流程 / 实验 4 件套 / 闸清单 / 冻结面五步授权链 / DoD 读法 / 未结义务） | CEP 维护者 |
| [cep-ssp-e2e-demo.md](./cep-ssp-e2e-demo.md) | **SSP 驱动的生成 + 拓扑级 E2E 一条命令**（3 条命令 / 期望输出 / 换协议 4 步 / 表述纪律；证据档位固定为「档 0」） | CEP 维护者 / 拓扑作者 |
| [TLM_UNIT_EXAMPLES.md](./TLM_UNIT_EXAMPLES.md) | **TlmUnit 典型模块与端到端示例指南**（8 个参考模块 / 22 个用例 = 9 个端到端场景 + 5 个逐字段判别用例 + 2 个 PoC 迁移判据 + 6 个 `RESET-04` 族用例 / P5 真实 IP 经壳试点 / 能力阶梯 ↔ V25 对应 / 运行命令） | TlmUnit 模块作者 / 系统集成者 |
| [TLM_UNIT_DEVELOPER_GUIDE.md](./TLM_UNIT_DEVELOPER_GUIDE.md) | **TlmUnit 模块开发指南**（最小骨架 / 端口声明与模式 / 所有权契约 / 事务运行时 helper / JSON 装配与别名蓝图 / 装配钩子与复位 / 错误速查表 / 常见陷阱） | TlmUnit 模块作者 |

> **与 [`../user-guide/`](../user-guide/) 的分工**（主题相邻，内容不重叠）：
> 本目录回答「**这个功能怎么用**？」；[`../user-guide/`](../user-guide/) 回答「**我要做一件事，怎么把它跑起来**？」
> （E2E 性能建模模板 / 层次化 SoC 配置 / ConfigBuilder API / 可视化 Dashboard）。

---

## 快速开始

### 1. 环境准备

```bash
# 必需
- CMake >= 3.16
- C++23 兼容编译器（GCC 13+, Clang 16+）
- Python 3.8+（用于验证工具链）
- pydantic >= 2.0
- ccache（推荐）
```

### 2. 构建项目

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)
```

### 3. 运行测试

```bash
# C++ 测试
ctest --output-on-failure

# Python 测试
python3 -m pytest test/python/ -v
```

---

## 核心内容

- **新用户**: 从 [GETTING_STARTED.md](./GETTING_STARTED.md) 开始
- **配置拓扑**: 参考 [TOPOLOGY_USER_GUIDE.md](./TOPOLOGY_USER_GUIDE.md)
- **Python 工具**: 参考 [PYTHON_TOOLING_GUIDE.md](./PYTHON_TOOLING_GUIDE.md)
- **开发模块**: 参考 [DEVELOPER_GUIDE.md](./DEVELOPER_GUIDE.md)

---

**维护**: CppTLM 开发团队