// test/test_cep_instance_assembly.cc
// 判据:`ualink_4` 的**实例级装配闭环**(change `cpptlm-cep-ualink-instance-assembly`)。
//
// 覆盖:
//   IAG-01 正控 —— `configs/cep_ualink_pe_minimal.json` 装配完整 ⇒ PASS
//   IAG-02 反控 —— bridge 指向未声明实例 ⇒ `[IAG-02]`
//   IAG-03 反控 —— family 不可解析 ⇒ `[IAG-03]`
//   IAG-04 反控 —— plane 绑定为空 ⇒ `[IAG-04]`
//   IAG-05 反控 —— plane 名未登记 ⇒ `[IAG-05]`
//   IAG-06 反控 —— bridge 引用的模块不在拓扑里 ⇒ `[IAG-06]`
//   IAG-07 反控 —— bridge_id 重复 ⇒ `[IAG-07]`
//   IAG-08 一致性 —— `ualink_4` 在 channel dependency 闸中也有逐 VC verdict
//   IAG-09 SSP 绑定维 —— 用户自定义协议的 id + adapter + SSP 三方解析（批 2）
//   IAG-10 一致性维 —— 实例 `family==user-defined` ⇔ 其 SSP 的 `source==user_defined`
//          （`ADR-CEP-24` 决策 4 与 SU 2026-11-27 · 台账 Entry #562）
//
// 作者: builder  日期: 2026-11-06
#include "catch_amalgamated.hpp"

#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/channel_dependency_graph.hh"
#include "tlm_legacy/cep/instance_assembly_gate.hh"
#include "cep_ssp_surface.hh"  // 合并后 SSP 声明面（目录形态）

using namespace tlm::cep;

namespace {

    nlohmann::json load_json(const std::string& rel) {
        std::ifstream in(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
        REQUIRE(in.good());
        nlohmann::json j;
        in >> j;
        return j;
    }

    /// 合成一份 SSP 声明面：`acme_ssp` = **用户自定义**（`source: user_defined`）。
    /// ⚠️ 为什么需要它：`configs/cep/std/` 的两个 SSP（`mesif_ssp` / `tilelink_cap_ssp`）是
    ///    **内置协议**的声明（无 `source` 字段）⇒ 用它们充当「用户自定义」的正控夹具
    ///    本身就是**伪装**（实例自称 user-defined 却绑定内置协议）⇒ 会被 `[IAG-10]` 判红。
    nlohmann::json user_ssps_doc() {
        nlohmann::json s = nlohmann::json::object();
        s["id"] = "acme_ssp";
        s["source"] = "user_defined";
        nlohmann::json doc = nlohmann::json::object();
        doc["schema"] = "cep-ssp-declaration/v1";
        doc["ssps"] = nlohmann::json::array({s});
        return doc;
    }

    constexpr const char* kConfigRel = "configs/cep_ualink_pe_minimal.json";
    constexpr const char* kInstancesRel = "include/tlm_legacy/cep/protocol_instances.json";
    constexpr const char* kPlanesRel = "include/tlm_legacy/cep/collective_planes.json";

} // namespace

TEST_CASE("IAG-01: ualink_4 实例级装配正控 —— 声明 + 拓扑 + 平面三层齐备", "[cep][assembly]") {
    const auto cfg = load_json(kConfigRel);
    const auto instances = load_json(kInstancesRel);
    const auto planes = load_json(kPlanesRel);

    const auto rep =
        run_instance_assembly_gate(cfg, instances, planes, std::vector<std::string>{"ualink_4"});
    INFO(rep.log);
    REQUIRE(rep.verdict == InstanceAssemblyVerdict::PASS);
    REQUIRE(rep.errors.empty());
    REQUIRE(rep.mounted.size() == 1u);
    REQUIRE(rep.mounted.front() == "ualink_4");

    // 平面层:`ualink_4` 必须绑**非空且已登记**的 plane。
    REQUIRE(planes.at("plane_binding").contains("ualink_4"));
    REQUIRE(planes.at("plane_binding").at("ualink_4").get<std::string>() ==
            "FabricCollectivePlane");
    REQUIRE(find_collective_plane("FabricCollectivePlane") != nullptr);

    // 拓扑层:bridge 必须真的把 `ualink_4` 挂上,且引用的模块在拓扑里。
    REQUIRE(cfg.at("cep").at("bridges").size() == 1u);
    REQUIRE(cfg.at("cep").at("bridges")[0].at("protocol_instance").get<std::string>() ==
            "ualink_4");
}

TEST_CASE("IAG-02~07: 装配闸的反向 fixture(逐条按归因 tag 变红)", "[cep][assembly]") {
    const auto instances = load_json(kInstancesRel);
    const auto planes = load_json(kPlanesRel);

    // ② bridge 指向**未声明**的实例
    {
        auto cfg = load_json(kConfigRel);
        cfg["cep"]["bridges"][0]["protocol_instance"] = "no_such_instance";
        const auto rep = run_instance_assembly_gate(cfg, instances, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-02]"));
    }
    // ③ family 不可解析
    {
        auto cfg = load_json(kConfigRel);
        auto inst = instances;
        for (auto& i : inst["instances"]) {
            if (i.value("id", "") == "ualink_4") {
                i["family"] = "no_such_family";
            }
        }
        const auto rep = run_instance_assembly_gate(cfg, inst, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-03]"));
    }
    // ④ plane 绑定为空(仅对**显式要求绑定**的实例判红)
    {
        auto pl = planes;
        pl["plane_binding"]["ualink_4"] = nullptr;
        const auto cfg = load_json(kConfigRel);
        const auto rep =
            run_instance_assembly_gate(cfg, instances, pl, std::vector<std::string>{"ualink_4"});
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-04]"));
    }
    // ④′ 未要求绑定的实例 + 空绑定 ⇒ **合法**(该实例不启用 collective)⇒ 不判红
    {
        auto pl = planes;
        pl["plane_binding"]["ualink_4"] = nullptr;
        const auto cfg = load_json(kConfigRel);
        const auto rep = run_instance_assembly_gate(cfg, instances, pl);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::PASS);
    }
    // ④″ 要求绑定但**键缺失** ⇒ 红
    {
        auto pl = planes;
        pl["plane_binding"].erase("ualink_4");
        const auto cfg = load_json(kConfigRel);
        const auto rep =
            run_instance_assembly_gate(cfg, instances, pl, std::vector<std::string>{"ualink_4"});
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-04]"));
    }
    // ⑤ plane 名未登记
    {
        auto pl = planes;
        pl["plane_binding"]["ualink_4"] = "NoSuchPlane";
        const auto cfg = load_json(kConfigRel);
        const auto rep = run_instance_assembly_gate(cfg, instances, pl);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-05]"));
    }
    // ⑥ bridge 引用的模块不在拓扑里
    {
        auto cfg = load_json(kConfigRel);
        cfg["cep"]["bridges"][0]["modules"] = nlohmann::json::array({"ghost_module"});
        const auto rep = run_instance_assembly_gate(cfg, instances, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-06]"));
    }
    // ⑦ bridge_id 重复
    {
        auto cfg = load_json(kConfigRel);
        cfg["cep"]["bridges"].push_back(cfg["cep"]["bridges"][0]);
        const auto rep = run_instance_assembly_gate(cfg, instances, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-07]"));
    }
    // ⑧ 缺 `family` ⇒ 红(声明层不完整)
    {
        auto cfg = load_json(kConfigRel);
        auto inst = instances;
        for (auto& i : inst["instances"]) {
            if (i.value("id", "") == "ualink_4") {
                i.erase("family");
            }
        }
        const auto rep = run_instance_assembly_gate(cfg, inst, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-03]"));
    }
    // ⑨ bridge 的 `modules` 为空 ⇒ 红(拓扑层不完整)
    {
        auto cfg = load_json(kConfigRel);
        cfg["cep"]["bridges"][0]["modules"] = nlohmann::json::array();
        const auto rep = run_instance_assembly_gate(cfg, instances, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-06]"));
    }
    // ⑩ 缺 `bridge_id` ⇒ 红
    {
        auto cfg = load_json(kConfigRel);
        cfg["cep"]["bridges"][0].erase("bridge_id");
        const auto rep = run_instance_assembly_gate(cfg, instances, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-07]"));
    }
    // ① 无 bridge ⇒ 未挂进拓扑
    {
        auto cfg = load_json(kConfigRel);
        cfg["cep"]["bridges"] = nlohmann::json::array();
        const auto rep = run_instance_assembly_gate(cfg, instances, planes);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-01]"));
    }
}

TEST_CASE("IAG-08: 装配闭环与既有闸一致 —— channel 闸对 ualink_4 也有逐 VC verdict",
          "[cep][assembly]") {
    const auto cfg = load_json(kConfigRel);
    const auto rep = run_channel_gate(cfg);
    REQUIRE(rep.verdict != GateVerdict::FAIL);
    REQUIRE(rep.per_instance.count("ualink_4") == 1u);
    bool saw_ualink_verdict = false;
    for (const auto& v : rep.verdicts) {
        if (v.instance == "ualink_4") {
            saw_ualink_verdict = true;
            REQUIRE(v.verdict != GateVerdict::FAIL);
        }
    }
    REQUIRE(saw_ualink_verdict);
}

// ══════════════════════════════════════════════════════════════════════════
// IAG-09（批 2 `cep-ssp-batch2` · ⑧ 装配集成）—— **SSP 绑定维**
//   用户自定义协议实例 ⇒ 实例 `id` + `adapter` + SSP 绑定**三方**解析到同一插件。
//   ⚠️ 只覆盖**形态 + 引用闭环**（⛔ 不承诺语义）· ⚠️ `[IAG-08]` 已被占用 ⇒ 本维用 `[IAG-09]`。
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("IAG-10: 实例 `family==user-defined` ⇔ SSP 的 `source==user_defined`（双向一致）",
          "[cep][assembly][iag]") {
    const auto cfg = load_json(kConfigRel);
    const auto instances = load_json(kInstancesRel);
    const auto planes = load_json(kPlanesRel);

    auto make_inst = [&](const std::string& version) {
        auto user_cfg = cfg;
        auto user_inst = instances;
        user_cfg["cep"]["bridges"][0]["protocol_instance"] = "user_demo";
        nlohmann::json demo;
        demo["id"] = "user_demo";
        demo["family"] = "user-defined";
        demo["adapter"] = "UserSspAdapter";
        demo["protocol_version"] = version;
        user_inst["instances"].push_back(demo);
        return std::make_pair(user_cfg, user_inst);
    };

    // ── 正控：SSP 自述 `source: user_defined` ⇒ PASS ────────────────────────
    {
        const auto user_ssps = user_ssps_doc();
        auto [c, i] = make_inst("user:acme_ssp");
        const auto rep = run_instance_assembly_gate(c, i, planes, {}, &user_ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::PASS);
        REQUIRE_FALSE(rep.has_error("[IAG-10]"));
    }

    // ── 反控（本维的存在理由）：绑定**内置协议**（无 `source`）却自称 user-defined
    //    ⇒ 「未声明的用户协议」留口 ⇒ **必红** ────────────────────────────────
    {
        const auto builtin_ssps = cpptlm::cep::load_builtin_ssps_doc();
        auto [c, i] = make_inst("user:mesif_ssp");
        const auto rep = run_instance_assembly_gate(c, i, planes, {}, &builtin_ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-10]"));
    }

    // ── 边界：`ssps_doc == nullptr` ⇒ 本维**不判**（既有调用方零行为变更）────────
    {
        auto [c, i] = make_inst("user:acme_ssp");
        const auto rep = run_instance_assembly_gate(c, i, planes, {}, nullptr);
        INFO(rep.log);
        REQUIRE_FALSE(rep.has_error("[IAG-10]"));
    }

    // ── 回归：**内置**实例（family ≠ user-defined）⇒ 本维不触发 ──────────────
    {
        const auto builtin_ssps = cpptlm::cep::load_builtin_ssps_doc();
        const auto rep =
            run_instance_assembly_gate(cfg, instances, planes, {}, &builtin_ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::PASS);
        REQUIRE_FALSE(rep.has_error("[IAG-10]"));
    }
}

TEST_CASE("IAG-09: 用户自定义协议的 SSP 绑定维 —— id + adapter + SSP 三方解析",
          "[cep][assembly][iag]") {
    const auto cfg = load_json(kConfigRel);
    const auto instances = load_json(kInstancesRel);
    const auto planes = load_json(kPlanesRel);
    const auto ssps = cpptlm::cep::load_builtin_ssps_doc();

    // ── 正控:三方齐备 ⇒ PASS ──────────────────────────────────────────────
    {
        auto user_cfg = cfg;
        auto user_inst = instances;
        user_cfg["cep"]["bridges"][0]["protocol_instance"] = "user_demo";
        nlohmann::json demo;
        demo["id"] = "user_demo";
        demo["family"] = "user-defined";
        demo["adapter"] = "UserSspAdapter";
        demo["protocol_version"] = "user:acme_ssp";
        user_inst["instances"].push_back(demo);

        // ⚠️ 2026-11-27（`[IAG-10]` 引入后）：正控**不能**再用内置的 `mesif_ssp`
        //    —— 实例自称 `user-defined` 却绑定内置协议的声明 = **伪装** ⇒ `[IAG-10]` 会判红。
        //    ⇒ 改用合成声明面（`acme_ssp` + `source: user_defined`）。
        const auto user_ssps = user_ssps_doc();
        const auto rep = run_instance_assembly_gate(user_cfg, user_inst, planes, {}, &user_ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::PASS);
        REQUIRE_FALSE(rep.has_error("[IAG-09]"));
        REQUIRE_FALSE(rep.has_error("[IAG-10]"));
    }

    // ── 反向 fixture ①:SSP **未登记** ⇒ `[IAG-09]` ────────────────────────
    {
        auto user_cfg = cfg;
        auto user_inst = instances;
        user_cfg["cep"]["bridges"][0]["protocol_instance"] = "user_demo";
        nlohmann::json demo;
        demo["id"] = "user_demo";
        demo["family"] = "user-defined";
        demo["adapter"] = "UserSspAdapter";
        demo["protocol_version"] = "user:no_such_ssp";
        user_inst["instances"].push_back(demo);

        const auto rep = run_instance_assembly_gate(user_cfg, user_inst, planes, {}, &ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-09]"));
    }

    // ── 反向 fixture ②:`family` 与 `protocol_version` 分支**不一致** ⇒ `[IAG-09]` ──
    {
        auto user_cfg = cfg;
        auto user_inst = instances;
        user_cfg["cep"]["bridges"][0]["protocol_instance"] = "user_demo";
        nlohmann::json demo;
        demo["id"] = "user_demo";
        demo["family"] = "industrial";  // ⛔ 不是 user-defined
        demo["adapter"] = "UserSspAdapter";
        demo["protocol_version"] = "user:mesif_ssp";
        user_inst["instances"].push_back(demo);

        const auto rep = run_instance_assembly_gate(user_cfg, user_inst, planes, {}, &ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-09]"));
    }

    // ── 反向 fixture ③:`user-defined` 但 `protocol_version` 非 `user:` 形态 ⇒ `[IAG-09]` ──
    {
        auto user_cfg = cfg;
        auto user_inst = instances;
        user_cfg["cep"]["bridges"][0]["protocol_instance"] = "user_demo";
        nlohmann::json demo;
        demo["id"] = "user_demo";
        demo["family"] = "user-defined";
        demo["adapter"] = "UserSspAdapter";
        demo["protocol_version"] = "mesif-gpu-1.0";  // ⛔ 不是 user:<ssp-id> 形态
        user_inst["instances"].push_back(demo);

        const auto rep = run_instance_assembly_gate(user_cfg, user_inst, planes, {}, &ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-09]"));
    }

    // ── 反向 fixture ④:`adapter` 缺失 ⇒ `[IAG-09]` ────────────────────────
    {
        auto user_cfg = cfg;
        auto user_inst = instances;
        user_cfg["cep"]["bridges"][0]["protocol_instance"] = "user_demo";
        nlohmann::json demo;
        demo["id"] = "user_demo";
        demo["family"] = "user-defined";
        demo["adapter"] = "";
        demo["protocol_version"] = "user:mesif_ssp";
        user_inst["instances"].push_back(demo);

        const auto rep = run_instance_assembly_gate(user_cfg, user_inst, planes, {}, &ssps);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::FAIL);
        REQUIRE(rep.has_error("[IAG-09]"));
    }

    // ── 零行为变更见证:`ssps_doc == nullptr` ⇒ 本维**不判** ────────────────
    {
        auto user_cfg = cfg;
        auto user_inst = instances;
        user_cfg["cep"]["bridges"][0]["protocol_instance"] = "user_demo";
        nlohmann::json demo;
        demo["id"] = "user_demo";
        demo["family"] = "user-defined";
        demo["adapter"] = "UserSspAdapter";
        demo["protocol_version"] = "user:mesif_ssp";
        user_inst["instances"].push_back(demo);

        const auto rep = run_instance_assembly_gate(user_cfg, user_inst, planes, {}, nullptr);
        INFO(rep.log);
        REQUIRE(rep.verdict == InstanceAssemblyVerdict::PASS);
    }
}
