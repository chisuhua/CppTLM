// include/modules.hh
// 注册宏体系入口 (v2.2)
//
// 设计意图:
//   - REGISTER_OBJECT: 注册 SimObject 派生类（Legacy CPUSim 已退场, ChStreamModuleBase 子树改走 REGISTER_CHSTREAM）
//   - REGISTER_MODULE(T): 注册 SimModule 派生类（参数化, 支持 CpuCluster + 4 GPU SimModule）
//
// 约束:
//   - registerModule 含 static_assert(std::is_base_of_v<SimModule, T>)
//   - ChStreamModuleBase 继承 SimObject, 必须用 registerObject (走 REGISTER_CHSTREAM)
//   - 双注册表"不对称"是技术约束, 不是设计缺陷
//
// v2.2 变更 (json-nested-simmodule Stage 1):
//   - 移除 BUILD_LEGACY_MODULES 编译守卫 (无条件注册)
//   - REGISTER_OBJECT 改为 no-op 注释 (CPUSim 退场, 由 CPUTLM/REGISTER_CHSTREAM 替代)
//   - REGISTER_MODULE 改为参数化宏, 由 modules_cluster.hh 集中注册 5 个 SimModule 派生类
//
// v2.2 变更 (Phase 2 P2-T2.4, 2026-06-19):
//   - REGISTER_MODULE 由无参 (硬编码 CpuCluster) 改为参数化宏
//   - 集中注册点迁至 include/modules_cluster.hh, 自动 include 在末尾
//   - 用户使用 REGISTER_MODULE(MySimModule) 即可注册任何 SimModule 派生类
//
// 作者: CppTLM Team
// 日期: 2026-06-18 (更新 2026-06-19)

#include "tlm_legacy/cluster/cpu_cluster.hh"

// v2.2: CPUSim 已由 CPUTLM (include/tlm_legacy/cpu_tlm.hh + REGISTER_CHSTREAM) 替代
// 新代码统一使用 REGISTER_CHSTREAM (include/chstream_register.hh)
#define REGISTER_OBJECT  /* no-op: CPUSim removed in v2.2; use REGISTER_CHSTREAM for CPUTLM */

// v2.2 (P2-T2.4): 参数化宏, 支持任意 SimModule 派生类
// 集中注册点见 include/modules_cluster.hh
// 返回 bool 类型 (始终 true), 可在全局作用域作为变量初始化器使用:
//   const bool _ = (REGISTER_MODULE(MyClass), true);
#define REGISTER_MODULE(T) \
    ModuleFactory::registerModule<T>(#T), true

// D.1 (Change D): composite-only 变体宏 — 注册时同时标 kCompositeOnly 作用域
// 用于 EP-internal composite 成员 (per Oracle bg_c60653e0 §4 PcieAxiBridgeIP
// precedent)。当前 PcieAxiBridgeIP 已不 REGISTER (本宏为未来 composite
// 类型预留)。kCompositeOnly 类型在 JSON 顶层实例化会立即 return false +
// DPRINTF ERROR (per module_factory.cc Step 2 检查)。
// 用法: REGISTER_MODULE_COMPOSITE_ONLY(MyComposite);
//   注意: `, true` 保持与 REGISTER_MODULE 一致的 expression statement
//   兼容 (全局作用域可作为变量初始化器)。
#define REGISTER_MODULE_COMPOSITE_ONLY(T) \
    (ModuleFactory::registerModule<T>(#T), \
     ModuleFactory::registerModuleScope(#T, ModuleFactory::ModuleInstScope::kCompositeOnly), true)

// REGISTER_CHSTREAM moved to chstream_register.hh

// v2.2 (P2-T2.4): 集中注册 5 个 SimModule 派生类 (CpuCluster + 4 GPU 端核心类)
// 用户的 REGISTER_ALL 自动触发此 include, 无需手动引用
// 注意: 不在末尾 #include "modules_cluster.hh" 以避免循环 include
//   (modules_cluster.hh 自身依赖 REGISTER_MODULE 宏)
// 用户使用方式: #include "modules.hh" 后再 #include "modules_cluster.hh"