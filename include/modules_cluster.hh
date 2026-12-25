// include/modules_cluster.hh
// SimModule 派生类集中注册 (Phase 2: GPU 端 4 个核心类 + CpuCluster)
// REGISTER_MODULE 宏走 getModuleRegistry() (双注册表 SimModule 路径)
//
// 使用方式: 在 #include "modules.hh" (拿到 REGISTER_MODULE 宏) 之后
//           再 #include "modules_cluster.hh" (触发集中注册)
//
// 不在 modules.hh 末尾自动 include 是为了避免循环 include:
//   modules.hh 定义 REGISTER_MODULE 宏 + 末尾 include modules_cluster.hh
//   modules_cluster.hh 使用 REGISTER_MODULE 宏 (需 modules.hh 先处理)
//
// 参考: include/AGENTS.md 注册宏体系 + include/modules.hh::REGISTER_MODULE
//       docs/superpowers/specs/2026-06-19-simmodule-complex-hierarchies-design.md §0.4
// 作者: Sisyphus / 日期: 2026-06-19
#ifndef MODULES_CLUSTER_HH
#define MODULES_CLUSTER_HH

#include "core/module_factory.hh"
#include "core/tlm_unit_packet_shell.hh" // 2026-12-10: 生产 TlmUnit 壳（ADR-X.22 D6 / AC-14 可用物）
#include "tlm_legacy/cep/cep_mesh_interconnect.hh" // 2026-11-16: CEP 互联拓扑容器(蓝图由 params.template 承载)
#include "tlm_legacy/cluster/apu_soc.hh"
#include "tlm_legacy/cluster/cache_cluster.hh"
#include "tlm_legacy/cluster/compute_cluster.hh"
#include "tlm_legacy/cluster/cpu_cluster.hh"
#include "tlm_legacy/cluster/gpc_cluster.hh"
#include "tlm_legacy/cluster/gpu_cluster.hh"
#include "tlm_legacy/cluster/gpu_internal_fabric.hh" // P3 Task 22 (GpuInternalFabric wrapper)
#include "tlm_legacy/cluster/gpu_noc_cluster.hh"
#include "tlm_legacy/cluster/memory_cluster.hh"
#include "tlm_legacy/cluster/soc_internal_noc.hh" // cpptlm-dgpu-soc-internal-noc-minimal (2026-10-08, SoC 内部 NoC functional routing)
#include "tlm_legacy/cluster/tpc_cluster.hh"
#include "tlm_legacy/gpu/dgpu_soc.hh"
#include "tlm_legacy/gpu/gmmu_tlm.hh"
#include "tlm_legacy/pcie/pcie_controller_ip.hh" // P2 PR-A facade (register_module needs full type)
#include "tlm_legacy/pcie/pcie_endpoint_ip.hh"

// ComputeCluster / TpcCluster / GpcCluster / GpuCluster / CacheCluster / MemoryCluster / GpuNoC /
// ApuSoC 在 cpptlm::tlm 命名空间
using namespace cpptlm::tlm;

// 注册表写入是 expression statement, C++ 全局作用域禁止 expression statement,
// 必须包成变量初始化: const auto _reg_X = REGISTER_MODULE(X);  触发 static init
// ⚠️ CEP 互联容器用**显式短名**注册 —— `REGISTER_MODULE` 宏字符串化的是 `#T`
//    (`tlm::cep::CepMeshInterconnect`),JSON 里写长名不合仓内短名惯例。
const bool _reg_cepmeshinterconnect =
    (ModuleFactory::registerModule<tlm::cep::CepMeshInterconnect>("CepMeshInterconnect"), true);
const bool _reg_cpucluster = (REGISTER_MODULE(CpuCluster), true);
const bool _reg_computecluster = (REGISTER_MODULE(ComputeCluster), true);
const bool _reg_tpccluster = (REGISTER_MODULE(TpcCluster), true);
const bool _reg_gpccluster = (REGISTER_MODULE(GpcCluster), true);
const bool _reg_gpucluster = (REGISTER_MODULE(GpuCluster), true);
const bool _reg_cachecluster = (REGISTER_MODULE(CacheCluster), true);
const bool _reg_memorycluster = (REGISTER_MODULE(MemoryCluster), true);
const bool _reg_gpunoc = (REGISTER_MODULE(GpuNoC), true);
const bool _reg_apusoc = (REGISTER_MODULE(ApuSoC), true);

// dgpu-realip-refactor P3 Task 22: GpuInternalFabric (SimModule wrapper
// around CrossbarTLM, inner crossbar non-owning per Oracle bg_c60653e0 §3.4
// — must be instantiated via ModuleFactory JSON child-modules pipeline).
const bool _reg_gpuinternalfabric = (REGISTER_MODULE(tlm::cluster::GpuInternalFabric), true);
const bool _reg_dgpusoc = (REGISTER_MODULE(DGpuSoc), true);
// Phase 2 (pcie-endpoint-ip-simmodule-refactor): EP 从 REGISTER_CHSTREAM 迁 REGISTER_MODULE
// 双注册 (FQ + 短名): 配置 JSON "type": "PcieEndpointIP" 必须可解析 (per dgpu_soc
// v1.0 配置文件 + examples/dgpu_soc_with_pcie_ip.json); FQ 路径仍兼容既有代码。
// 短名原本只在 test/test_pcie_endpoint_ip_simmodule_refactor.cc 测试 TU 注册,
// 跨 TU 掩蔽测试通过但生产环境 (libcpptlm_emulator.so / 主可执行) 静默失败
// (pcie_ep nullptr → msix_*/pcie_config_* 返 -ENOSYS)。现统一在生产注册表登记。
const bool _reg_pcieendpointip = (REGISTER_MODULE(tlm::pcie::PcieEndpointIP), true);
const bool _reg_pcieendpointip_short =
    (ModuleFactory::registerModule<tlm::pcie::PcieEndpointIP>("PcieEndpointIP"), true);

// dgpu-realip-refactor P2 PR-A (Tasks 13-16):
// PcieControllerIP facade over PcieEndpointIP. Extends SimModule (per H1
// Oracle bg_fb84a648 review: REGISTER_MODULE static_assert requires SimModule base).
// PcieAxiBridgeIP REMOVED from REGISTER_MODULE per Oracle bg_c60653e0 §4:
// bridge will be EP-internal composite (internal_factory pattern like
// PcieLinkPhyMux) in PR-B to kill the PcieAxiAdapter(PcieEndpointIP*) ordering
// problem by construction-order guarantee. JSON-instantiable top-level form
// is invalid (half-constructed state representable). Class definition retained
// in include/tlm_legacy/pcie/pcie_axi_bridge_ip.hh for use as EP composite member.
const bool _reg_pciecontrollerip = (REGISTER_MODULE(tlm::pcie::PcieControllerIP), true);

// cpptlm-dgpu-soc-internal-noc-minimal (2026-10-08): SoC 内部 NoC functional routing
// (per Arteris FlexNoC / Custom Mesh IP). 仿 PcieControllerIP precedent: 双注册
// (FQ + 短名) 让 JSON 短名 "SocInternalNoc" 与 FQ 均 resolve 到 create lambda。
// 路由逻辑在 route_flit(), 4 NODE_ID 唯一 (per architecture.md §2.4)。
const bool _reg_socinternalnoc = (REGISTER_MODULE(tlm::cluster::SocInternalNoc), true);
const bool _reg_socinternalnoc_short =
    (ModuleFactory::registerModule<tlm::cluster::SocInternalNoc>("SocInternalNoc"), true);

// dgpu-realip-refactor P3 T23B.0 (per Oracle bg_49146b46 + Metis bg_06a27d8b
// pre-Phase-C 评审, commit 8919afa3 P3 Amendment §0 P0 #1/#2):
// 双注册 (FQ + 短名) — 同 PcieEndpointIP precedent (line 62-64)。FQ 键由
// `REGISTER_MODULE` 的 `#T` 字符串化产生 (e.g. "tlm::pcie::PcieControllerIP");
// 但 JSON 配置 (configs/dgpu_soc_v2_realip_p2.json) 用短名 "PcieControllerIP"
// (符合 PcieEndpointIP precedent)。ModuleFactory::instantiateAll (module_factory.cc:264)
// 精确匹配 → 短名 miss → 静默丢模块。T23B 验收 "4 模块全可见" 会失败,
// 失败模式是"少模块"而非报错,与 PcieEndpointIP P0 fix 前的 same pattern。
//
// MUST NOT #3 (P3 Amendment §0) 允许此新增:它是新增短名注册行(仿 _reg_pcieendpointip_short),
// 不是改任何**已存在**注册宏的语义。
const bool _reg_pciecontrollerip_short =
    (ModuleFactory::registerModule<tlm::pcie::PcieControllerIP>("PcieControllerIP"), true);

// dgpu-realip-refactor P3 T23B.0 (per Oracle bg_49146b46 + Metis bg_06a27d8b
// pre-Phase-C 评审): GpuInternalFabric 短名注册 — 同上理由。
// T22b pin-contract test (commit 139534ac) 仅锁 C++ API; T23B JSON 装配路径
// 必须能通过 ModuleFactory 按 "GpuInternalFabric" 短名查表。
const bool _reg_gpuinternalfabric_short =
    (ModuleFactory::registerModule<tlm::cluster::GpuInternalFabric>("GpuInternalFabric"), true);

// 2026-12-10: 生产 TlmUnit 壳（change `cpptlm-tlm-unit-json-assembly` · AC-14 可用物）
// ⛔ 类型名不含 `poc` 子串（ADR-X.22 V22-17 的命名约束）。
const bool _reg_tlmunitpacketshell =
    (ModuleFactory::registerModule<TlmUnitPacketShell>("TlmUnitPacketShell"), true);

#endif // MODULES_CLUSTER_HH
