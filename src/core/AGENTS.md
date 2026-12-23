# src/core/ — 核心实现

**域**: 仿真框架核心逻辑（12 个 `.cc`，`wc -l src/core/*.cc` = 4663 行 @2026-12-23）
**作用**: 双注册表、实例化、拓扑连接、插件加载、参数/兼容性/内聚域校验、TlmUnit 壳实现

## 文件（关键文件，非穷举）

| 文件 | 行数（@2026-12-23） | 作用 |
|------|------|------|
| `module_factory.cc` | ~3.1k | ModuleFactory 双注册表、instantiateAll、Step 7 StreamAdapter 注入 |
| `module_factory_validate.cc` | ~470 | 装配期校验逻辑 |
| `tlm_unit_packet_shell.cc` | ~280 | TlmUnitPacketShell 生产壳实现 |
| `port_compatibility.cc` | ~220 | 端口兼容性校验 |
| `connection_resolver.cc` | ~150 | ConnectionResolver 拓扑连线解析 |
| `topology_parser.cc` · `topology_node.cc` | ~120 / ~40 | 拓扑解析与节点 |
| `param_parser.cc` · `payload_type_registry.cc` | ~120 / ~34 | 参数解析 / payload type 注册表 |
| `plugin_loader.cc` | ~80 | PluginLoader SO/DLL 动态加载 |
| `coherence_domain.cc` · `packet_clone.cc` | ~57 / ~41 | 内聚域 / Packet 克隆 |

完整清单与实时行数：`ls src/core/*.cc` · `wc -l src/core/*.cc`。

## ModuleFactory 核心流程

> 步骤编号/规模以 `src/core/module_factory.cc` 文件头为准（含 Step 0.x / 4.5 / 4.6 / 7c / 7d 等子步）；下表为高层概览。

```
Step 1: registerAllObjects()      → 从 REGISTRY 全局注册表注入所有对象
Step 2: registerAllModules()      → 从 REGISTRY 全局注册表注入所有模块
Step 3: loadPlugins()             → dlopen 动态加载 .so
Step 4: instantiateAll(config)    → JSON 配置实例化所有模块
Step 5: resolveConnections()      → 根据 connections 数组连接端口
Step 6: loadGroupTopology()       → 处理 module_groups 层级
Step 7: injectStreamAdapters()    → ChStreamAdapterFactory 创建并注入适配器
Step 8: startAllTicks()           → 启动所有模块 tick() 循环
```

## 关键符号（module_factory.cc）

- `getObjectRegistry()` / `getModuleRegistry()` — 双注册表
- `parsePortSpec(name)` — 解析 `"xbar.0"` → `("xbar", "0")`
- `stream_adapters_` — `vector<unique_ptr<StreamAdapterBase>>`
- `ChStreamAdapterFactory::createAdapter(type)` — 创建适配器

## 约定

- **显式源文件**: CMakeLists.txt 使用 `set(CORE_SOURCES ...)` 显式列举
- **已删除**: 早年的 `packet.cc` / `noc/` 已移除（`src/core/` 现只含上列 `.cc`；勿按旧文档找它们）
- **JSON Schema 验证**: `validateConfig()` 检查 modules/connections 必需字段

## 注意事项

- `module_factory.cc` 中 `instantiateAll` 是主入口（`~3.1k` 行，规模以 `wc -l src/core/module_factory.cc` 为准）
- ConnectionResolver 处理 `"dst": "xbar.0"` 端口索引语法
- PluginLoader 使用 `dlopen`/`dlsym` 加载共享库