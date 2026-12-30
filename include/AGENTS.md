# include/ — 头文件总览

**域**: C++ 头文件（C++17）
**约定**: 所有 `.hh` 头文件在此，`src/` 仅放 `.cc` 实现
**子域**: core(核心框架), tlm(V2.1+ 模块), framework(流适配器), bundles(消息定义), utils(工具), ext(插件), experiment(实验产物 sink), sc_core(SimC 兼容)

## 关键入口

| 文件 | 作用 |
|------|------|
| `core/sim_object.hh` | 所有模块基类（Packet, TransactionInfo, SimObject, ResetConfig） |
| `core/module_factory.hh` | 模块工厂：双注册表(registerObject/registerModule), instantiateAll |
| `core/chstream_module.hh` | ChStreamModuleBase — TLM 模块的统一类型标识 |
| `chstream_register.hh` | REGISTER_CHSTREAM 宏（注册 TLM 模块 + StreamAdapter + 多端口适配器） |
| `modules.hh` | REGISTER_OBJECT 宏（v2.2 起为 no-op, CPUSim 已退场）+ REGISTER_MODULE 宏（参数化, P2-T2.4 起支持 9 个 SimModule 集中注册） |
| `modules_cluster.hh` | P2-T2.4: 集中注册 9 个 SimModule 派生类 (CpuCluster + 4 GPU 端 + 3 基础设施 + 1 顶层) |
| `bundles/mem_mapped_bundles_tlm.hh` | Stream Bundle 叶子层：MemMapped 5 流 TLM Bundle + canonical 宽度/编码常量（无 CppHDL 类型） |
| `tlm_unit/stream_bundle_leaf.hh` | L1 协议无关叶子基类（adapter 注入守卫 + 复位编排；零 MemMapped 标识符） |
| `tlm_unit/mem_mapped_leaf.hh` | L2 MemMapped 族基类（5 条单写者直通信号槽 + `kStreamSpecs` + `LastBeat` 快照） |
| `tlm_unit/mem_mapped_backend.hh` | 非模板 `MemMappedBackend` 接口 + `has_backend`/`create_mem_mapped_backend` 工厂声明 |
| `tlm_unit/mem_mapped_ram_leaf.hh` | L3 `MemMappedRamLeaf`（持 `unique_ptr<MemMappedBackend>`，构造期默认 behavioral） |
| `tlm_unit/interface_bundle.hh` | 业务接口 Bundle：显式字段表 + 独立于 sizeof 的 wire 位布局（C++23，无 CppHDL） |
| `tlm_unit/interface_channel.hh` | `Dir`/`Role` 视图、`flip_view`、`SidebandSpec`、`ResetPolicy` traits |
| `tlm_unit/mem_mapped_reg_block_spec.hh` | RegBlock 纯 C++ 寄存器表（window/6 项/access_code）；**生成物**（由 CppHDL `ChRegSpec` 经生成器产出，勿手改；契约 ADR-X.28） |
| `tlm_unit/mem_mapped_reg_block_leaf.hh` | L3 `MemMappedRegBlockLeaf` + sideband 快照 + 5 流 PayloadTraits 特化 |
| `tlm_unit/mem_mapped_reg_block_backend.hh` | 非模板 `MemMappedRegBlockBackend` 接口 + 独立工厂声明 |

## 注册宏体系

### 宏清单

| 宏 | 入口文件 | 派生自 | 注册到 | Build flag |
|----|----------|--------|--------|------------|
| `REGISTER_OBJECT` | `include/modules.hh` | `SimObject`（v2.2 起为 no-op, 见宏体注释） | `getObjectRegistry()` | **Always ON**（v2.2: 宏体为空, CPUSim 已退场） |
| `REGISTER_MODULE(T)` | `include/modules.hh` | `SimModule`（参数化宏, P2-T2.4 起支持任意 SimModule 派生类） | `getModuleRegistry()` | **Always ON** |
| `REGISTER_CHSTREAM` | `include/chstream_register.hh` | `ChStreamModuleBase`（如 `CacheTLM`/`CrossbarTLM`/`MemoryTLM`） | `getObjectRegistry()` + `ChStreamAdapterFactory` | **Always ON**（推荐） |
| `REGISTER_ALL` | `include/chstream_register.hh` | 复合宏 | `REGISTER_OBJECT; REGISTER_CHSTREAM` + 末尾 `modules_cluster.hh`（触发 9 个 SimModule 集中注册） | **Always ON** |
| `modules_cluster.hh` | `include/modules_cluster.hh` | 集中注册 | `REGISTER_MODULE(CpuCluster/ComputeCluster/TpcCluster/GpcCluster/GpuCluster/CacheCluster/MemoryCluster/GpuNoC/ApuSoC)` 全 9 个 SimModule 派生类 | **Always ON**（P2-T2.4 引入, P5 扩展至 9） |
| `register_experiment_sink` | `experiment/experiment_sink.hh` + 域侧自注册（`chstream_register.hh` 末尾 include） | **实验产物贡献者**（不是模块类型） | `experiment_sink_registry()`（`inline` 函数内 static，跨 TU 唯一） | **Always ON**（change `cep-ssp-e2e-demo`）|
| `PcieEndpointIP` | `include/tlm_legacy/pcie/pcie_endpoint_ip.hh` | `SimModule`（Phase 2 从 `REGISTER_CHSTREAM` 迁移, per openspec/changes/2026-09-15-cpptlm-pcie-endpoint-ip-simmodule-refactor） | `getModuleRegistry()` | **Always ON**（`REGISTER_MODULE(PcieEndpointIP)` 集中于 modules_cluster.hh） |

### 设计意图

注册宏体系是模块工厂（`ModuleFactory`）与具体模块类之间的唯一耦合点。设计动机：

1. **解耦类注册与实例化**：模块类只需在 `*.hh` 中通过对应宏注册一次，`ModuleFactory::instantiateAll()` 即可从 JSON 拓扑配置按名称构造实例，模块类无需依赖工厂实现。
2. **静态多态 + 动态分发**：宏内 lambda `[](const std::string& n, EventQueue* eq) -> SimObject* { return new T(n, eq); }` 把具体类 `T` 的构造点烧入注册表，运行时通过字符串名查表创建，避免每个模块写显式 if/else 分支。
3. **双注册表分离（SimObject vs SimModule）**：两种基类的构造签名、生命周期、布局语义不同，强行合并会导致：
   - `registerModule<T>` 必须 `static_assert(std::is_base_of_v<SimModule, T>)`，而 ChStream 模块（继承 `ChStreamModuleBase` → `SimObject`）不满足；
   - `SimModule` 子树引入 Layout 特性，与 `SimObject` 通用调度器职责混淆；
   - `unregister/clear/getRegisteredTypes` 必须做联合遍历，增加迭代开销。
   因此采用 `getObjectRegistry()` 与 `getModuleRegistry()` 两个独立 `unordered_map`，看似"不对称"，实为类型系统强制约束，非设计冗余。
4. **ChStreamModuleBase 必须用 `REGISTER_OBJECT`**：因 `ChStreamModuleBase` 继承 `SimObject`（非 `SimModule`），其 StreamAdapter 通过 `ChStreamAdapterFactory` 单独注册，两者解耦但同一对象通过 `REGISTER_CHSTREAM` 复合宏一次性完成。
5. **P2-T2.4 起 `REGISTER_MODULE` 参数化**：v2.2 时 `REGISTER_MODULE` 是无参宏（硬编码 `CpuCluster`）；P2-T2.4 (2026-06-19) 改为 `#define REGISTER_MODULE(T) ModuleFactory::registerModule<T>(#T), true`（expression 形式, 末尾带 `, true` 允许全局作用域变量初始化）。9 个 SimModule 派生类（`CpuCluster` + `ComputeCluster` + `TpcCluster` + `GpcCluster` + `GpuCluster` + `CacheCluster` + `MemoryCluster` + `GpuNoC` + `ApuSoC`）集中在 `include/modules_cluster.hh` 注册，通过 `chstream_register.hh` 末尾的 `#include "modules_cluster.hh"` 自动触发。
6. **C3(cpptlm-compiler-warning-gate) 注册宏形态**：`REGISTER_MODULE(T)` / `REGISTER_MODULE_COMPOSITE_ONLY(T)` 改为**自包含的静态初始化声明**（lambda IIFE，无逗号表达式）—— 全局作用域直接写 `REGISTER_MODULE(MyClass);` 即可在 `main()` 前完成注册。旧形态 `const bool _reg_x = (REGISTER_MODULE(X), true);`（双重 `, true`）会触发 `-Wunused-value`（1160 条）；新形态语义等价（`registerModule()` 按名称去重，重复 include 安全）。

### 实验 sink 的注册范式（change `cep-ssp-e2e-demo`）

`register_experiment_sink(name, fn)` 与上表三套「类型 → 构造」注册表**职责不同**：它登记的是
**实验产物贡献者**（`void(const ExperimentContext&, json& metrics, json& sim_config)`）。

- **注册表**：`experiment_sink_registry()`（header-only · `inline` 函数内 static ⇒ 跨 TU 唯一）；
- **语义**：**按名幂等覆盖** · 按**注册序**调用 · ⛔ 无 `unregister`（进程内一次装配）；
- **自注册写法**：`inline const bool kXxxRegistered = (register_experiment_sink("xxx", &fn), true);`
  —— 与 `REGISTER_MODULE` 旧形态（C3 前的「全局作用域 hack（`, true`）」）同源；
- **静态初始化顺序**：域侧自注册点在 `include/chstream_register.hh` 末尾 ⇒ 与 `src/main.cpp` 同 TU；
  `run_all_sinks()` 只在 `main()` 内调用 ⇒ 顺序安全。

⚠️ **适用性由 sink 自己判**（例：CEP 的 collector 只在存在 `StubCacheEndpointTLM` + `CohIfResponderTLM`
这对端点时才写档位 / 预登记 / 实测键；否则只写 `cep_e2e_device: "absent"`）—— ⛔ 入口不得替 sink 假定设备。

### 使用顺序

```cpp
#include "modules.hh"            // REGISTER_OBJECT + REGISTER_MODULE(T) 宏
#include "chstream_register.hh"  // REGISTER_CHSTREAM + REGISTER_ALL + 自动 include modules_cluster.hh
```

`REGISTER_ALL` = `REGISTER_OBJECT; REGISTER_CHSTREAM`（`chstream_register.hh:103`），末尾追加 `#include "modules_cluster.hh"`，一键注册 Object + ChStream + 9 个 SimModule 派生类全量。

## 约定差异

- **头文件后缀**: `.hh` 而非 `.h`
- **include 路径**: `include/` 直接作为 PUBLIC include dir，支持 `#include "core/xxx.hh"` 和 `#include "xxx.hh"`（无 core/ 前缀兼容旧代码）
- **命名空间**: 大部分代码在全局命名空间（非 cpptlm），仅 StreamAdapter 在 `cpptlm::`
- **DPRINTF 宏**: 编译期 `-DDEBUG_PRINT` 控制的日志，`DPRINTF(MODULE, "fmt", args...)`

## 注意事项

- `include/core/` 同时作为 include 目录添加到 CMake target，允许无 `core/` 前缀 `#include "packet.hh"` — 新旧代码共存
- 添加新 TLM 模块时：`include/tlm_legacy/*.hh` + `REGISTER_CHSTREAM` 宏更新
- 添加新 SimModule 容器（如 MemoryCluster/CacheCluster）时：`include/tlm_legacy/cluster/*.hh` + `include/modules.hh` 的 `REGISTER_MODULE` 宏更新
- `include/ext/` 多 extension 并存：`tlm::tlm_generic_payload` 通过 `tlm_extension_registry` + `tlm_array<T>` 支持多个不同类型 extension 同时附加（Phase 1c 升级，详见 `docs/adr/ADR-X.13-stub-multi-extension.md`）
