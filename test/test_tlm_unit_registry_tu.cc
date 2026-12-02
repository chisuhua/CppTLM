// test/test_tlm_unit_registry_tu.cc
// A-8 的第二翻译单元：在 `main` 之前做全局 register_type 调用。
// 与 test_tlm_unit_kernel.cc 一起证明注册表是 Meyers singleton（无 SIOF）。
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#include <cstdint>
#include "core/payload_type_registry.hh"

namespace {

    struct GlobalRegistrar {
        std::uint8_t a = 0;
        std::uint8_t b = 0;
        GlobalRegistrar() {
            a = payload_type_registry::instance().register_type("__tlm_unit_tu_a");
            b = payload_type_registry::instance().register_type("__tlm_unit_tu_b");
        }
    };

    GlobalRegistrar g_registrar;

} // namespace

std::uint8_t tlm_unit_registry_tu_a() {
    return g_registrar.a;
}
std::uint8_t tlm_unit_registry_tu_b() {
    return g_registrar.b;
}
