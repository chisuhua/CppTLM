#include <memory>
#include "core/coherence_domain.hh"
#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include <catch2/catch_all.hpp>

// ⚠️ 2026-12-26(change cpptlm-deprecation-attribute-enforcement):**本文件测试已废弃的 `DomainRegistry` / `CoherenceDomain`** ——
//    `DomainRegistry` / `CoherenceDomain` 带 `[[deprecated]]`(per ADR-CEP-07A IC1:该实体**已退役**,
//    但按 ADR-CEP-07A 决策 4 显式排除「删除」以免破坏既有引用)⇒ 本文件的用例**直接测该退役实体**,
//    属**有意保留的存量测试** ⇒ 在本文件范围内**局部抑制**该警告。
//    ⛔ 不引入全局 `-Wdeprecated-declarations`(AC-8)⇒ 新代码引用该类**仍会照常告警**;
//    ⛔ 不改测试语义;⚠️ 该类未来被移除时,本文件需随迁(登记为后续迁移 change 的输入)。
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

TEST_CASE("validate_domain_boundary passes for same domain", "[domain][boundary]") {
    EventQueue eq;
    auto domain = std::make_shared<CoherenceDomain>("cpu_domain", &eq);
    domain->set_members({"cpu0", "l2_cache"});
    DomainRegistry::register_domain("cpu_domain", domain);

    bool result = ModuleFactory::validate_domain_boundary("cpu0", "l2_cache", "cpu_domain");
    REQUIRE(result == true);

    DomainRegistry::clear();
}

TEST_CASE("validate_domain_boundary rejects cross-domain without bridge", "[domain][boundary]") {
    EventQueue eq;
    auto domain = std::make_shared<CoherenceDomain>("cpu_domain", &eq);
    domain->set_members({"cpu0"});
    DomainRegistry::register_domain("cpu_domain", domain);

    bool result = ModuleFactory::validate_domain_boundary("cpu0", "gpu0", "cpu_domain");
    REQUIRE(result == false);

    DomainRegistry::clear();
}

TEST_CASE("validate_domain_boundary passes cross-domain with bridge", "[domain][boundary]") {
    EventQueue eq;
    auto domain = std::make_shared<CoherenceDomain>("cpu_domain", &eq);
    domain->set_members({"cpu0"});
    domain->register_bridge("gpu_domain", "bridge_cpu_gpu");
    DomainRegistry::register_domain("cpu_domain", domain);

    bool result =
        ModuleFactory::validate_domain_boundary("cpu0", "gpu0", "cpu_domain", "bridge_cpu_gpu");
    REQUIRE(result == true);

    DomainRegistry::clear();
}

TEST_CASE("validate_domain_boundary logs error for invalid config", "[domain][boundary]") {
    bool result = ModuleFactory::validate_domain_boundary("", "gpu0", "cpu_domain");
    REQUIRE(result == false);
}
#pragma GCC diagnostic pop
