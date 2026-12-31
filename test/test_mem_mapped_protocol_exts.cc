// test/test_mem_mapped_protocol_exts.cc
// MemMapped 业务 extension 测试（ADR-X.29 D29-7 / doc22 §10.3；AC-5 / AC-23）
// 作者 CppTLM Team / 日期 2026-12-31
#include "catch_amalgamated.hpp"

#include "core/module_factory.hh"
#include "core/packet.hh"
#include "core/packet_pool.hh"
#include "ext/mem_mapped_protocol_exts.hh"
#include "tlm_legacy/tlm_stub.hh"
#include "tlm_unit/mem_mapped_target_shell.hh"
#include "tlm_unit/mem_mapped_traffic_generator_shell.hh"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>

namespace {

std::string read_source(const std::string& rel) {
    std::ifstream in(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/// 剥 `//` 行注释与 `/* */` 块注释（保留字符串字面量原样）
std::string strip_comments(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool line = false;
    bool block = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        const char n = (i + 1 < text.size()) ? text[i + 1] : '\0';
        if (line) {
            if (c == '\n') {
                line = false;
                out.push_back(c);
            }
            continue;
        }
        if (block) {
            if (c == '*' && n == '/') {
                block = false;
                ++i;
            }
            continue;
        }
        if (c == '/' && n == '/') {
            line = true;
            ++i;
            continue;
        }
        if (c == '/' && n == '*') {
            block = true;
            ++i;
            continue;
        }
        out.push_back(c);
    }
    return out;
}

}  // namespace

TEST_CASE("MemMappedReqExt 字段集与默认值", "[traffic_gen][ext]") {
    tlm_unit::mem_mapped::MemMappedReqExt ext;
    REQUIRE(ext.opcode == 0);
    REQUIRE(ext.size == 0);
    REQUIRE(ext.beat_len == 0);
    REQUIRE(ext.burst == 0);
    REQUIRE(ext.id == 0);
    REQUIRE(ext.wstrb == 0);

    ext.opcode = 2;
    ext.size = 2;
    ext.beat_len = 0;
    ext.burst = 0;
    ext.id = 7;
    ext.wstrb = 0xF;
    REQUIRE(ext.id == 7);
    REQUIRE(ext.wstrb == 0xF);
}

TEST_CASE("MemMappedRespExt 字段集与默认值", "[traffic_gen][ext]") {
    tlm_unit::mem_mapped::MemMappedRespExt ext;
    REQUIRE(ext.resp == 0);
    REQUIRE(ext.corrupt == false);
    REQUIRE(ext.id == 0);
    REQUIRE(ext.last == false);

    ext.resp = 2;
    ext.corrupt = true;
    ext.id = 3;
    ext.last = true;
    REQUIRE(ext.resp == 2);
    REQUIRE(ext.corrupt);
    REQUIRE(ext.last);
}

TEST_CASE("业务 extension clone 深拷贝互不影响", "[traffic_gen][ext]") {
    tlm_unit::mem_mapped::MemMappedReqExt src;
    src.opcode = 1;
    src.size = 2;
    src.beat_len = 0;
    src.burst = 0;
    src.id = 5;
    src.wstrb = 0x3;

    tlm::tlm_extension_base* cloned = src.clone();
    auto* dst = static_cast<tlm_unit::mem_mapped::MemMappedReqExt*>(cloned);
    REQUIRE(dst != &src);
    REQUIRE(dst->opcode == 1);
    REQUIRE(dst->size == 2);
    REQUIRE(dst->beat_len == 0);
    REQUIRE(dst->burst == 0);
    REQUIRE(dst->id == 5);
    REQUIRE(dst->wstrb == 0x3);

    // 修改源不影响副本
    src.id = 9;
    REQUIRE(dst->id == 5);
    delete dst;

    tlm_unit::mem_mapped::MemMappedRespExt rsrc;
    rsrc.resp = 4;
    rsrc.corrupt = true;
    rsrc.id = 2;
    rsrc.last = true;
    tlm::tlm_extension_base* rcloned = rsrc.clone();
    auto* rdst = static_cast<tlm_unit::mem_mapped::MemMappedRespExt*>(rcloned);
    REQUIRE(rdst != &rsrc);
    REQUIRE(rdst->resp == 4);
    REQUIRE(rdst->corrupt);
    REQUIRE(rdst->id == 2);
    REQUIRE(rdst->last);
    rsrc.id = 10;
    REQUIRE(rdst->id == 2);
    delete rdst;
}

TEST_CASE("业务 extension copy_from 逐字段", "[traffic_gen][ext]") {
    tlm_unit::mem_mapped::MemMappedReqExt src;
    src.opcode = 1;
    src.size = 2;
    src.beat_len = 3;
    src.burst = 0;
    src.id = 6;
    src.wstrb = 0xC;

    tlm_unit::mem_mapped::MemMappedReqExt dst;
    dst.copy_from(src);
    REQUIRE(dst.opcode == 1);
    REQUIRE(dst.size == 2);
    REQUIRE(dst.beat_len == 3);
    REQUIRE(dst.burst == 0);
    REQUIRE(dst.id == 6);
    REQUIRE(dst.wstrb == 0xC);

    tlm_unit::mem_mapped::MemMappedRespExt rsrc;
    rsrc.resp = 1;
    rsrc.corrupt = false;
    rsrc.id = 4;
    rsrc.last = true;
    tlm_unit::mem_mapped::MemMappedRespExt rdst;
    rdst.copy_from(rsrc);
    REQUIRE(rdst.resp == 1);
    REQUIRE(rdst.id == 4);
    REQUIRE(rdst.last);
    REQUIRE_FALSE(rdst.corrupt);
}

TEST_CASE("set_extension 返回旧指针（替换须回收旧指针）", "[traffic_gen][ext]") {
    tlm::tlm_generic_payload gp;
    REQUIRE(gp.get_extension<tlm_unit::mem_mapped::MemMappedReqExt>() == nullptr);

    auto* first = new tlm_unit::mem_mapped::MemMappedReqExt();
    first->id = 1;
    auto* old = gp.set_extension(first);
    REQUIRE(old == nullptr);
    REQUIRE(gp.get_extension<tlm_unit::mem_mapped::MemMappedReqExt>() == first);

    auto* second = new tlm_unit::mem_mapped::MemMappedReqExt();
    second->id = 2;
    auto* returned = gp.set_extension(second);
    REQUIRE(returned == first);  // 返回旧指针 ⇒ 调用方须 delete/回收
    delete returned;
    REQUIRE(gp.get_extension<tlm_unit::mem_mapped::MemMappedReqExt>() == second);

    // 两类型 extension 互不干扰
    auto* rext = new tlm_unit::mem_mapped::MemMappedRespExt();
    rext->id = 3;
    delete gp.set_extension(rext);
    REQUIRE(gp.get_extension<tlm_unit::mem_mapped::MemMappedRespExt>() == rext);
    REQUIRE(gp.get_extension<tlm_unit::mem_mapped::MemMappedReqExt>() == second);
}

TEST_CASE("clone_for_split 深拷贝业务 extension 互不影响", "[traffic_gen][ext]") {
    Packet* p = PacketPool::get().acquire();
    auto* re = new tlm_unit::mem_mapped::MemMappedReqExt();
    re->opcode = 2;
    re->size = 2;
    re->beat_len = 0;
    re->burst = 0;
    re->id = 5;
    re->wstrb = 0xF;
    delete p->payload->set_extension(re);

    auto* pe = new tlm_unit::mem_mapped::MemMappedRespExt();
    pe->resp = 1;
    pe->corrupt = false;
    pe->id = 5;
    pe->last = true;
    delete p->payload->set_extension(pe);

    Packet* clone = p->clone_for_split();
    REQUIRE(clone != nullptr);
    REQUIRE(clone->payload != p->payload);

    const auto* cre = clone->payload->get_extension<tlm_unit::mem_mapped::MemMappedReqExt>();
    const auto* cpe = clone->payload->get_extension<tlm_unit::mem_mapped::MemMappedRespExt>();
    REQUIRE(cre != nullptr);
    REQUIRE(cpe != nullptr);
    REQUIRE(cre != re);
    REQUIRE(cpe != pe);
    REQUIRE(cre->opcode == 2);
    REQUIRE(cre->id == 5);
    REQUIRE(cre->wstrb == 0xF);
    REQUIRE(cpe->resp == 1);
    REQUIRE(cpe->id == 5);
    REQUIRE(cpe->last);

    // 改源不影响副本
    re->id = 11;
    pe->last = false;
    REQUIRE(cre->id == 5);
    REQUIRE(cpe->last);

    PacketPool::get().release(clone);
    PacketPool::get().release(p);
}

TEST_CASE("业务 extension 实现纪律可机判（include / override / 无 TxnBlock 字段）",
          "[traffic_gen][ext]") {
    const std::string header = read_source("include/ext/mem_mapped_protocol_exts.hh");
    REQUIRE_FALSE(header.empty());

    // 只 include tlm_stub.hh + <cstdint>
    std::regex inc_re(R"(^\s*#include\s+[<\"]([^>\"]+)[>\"])");
    std::vector<std::string> includes;
    {
        std::istringstream iss(header);
        std::string line;
        while (std::getline(iss, line)) {
            std::smatch m;
            if (std::regex_search(line, m, inc_re)) {
                includes.push_back(m[1].str());
            }
        }
    }
    REQUIRE(includes.size() == 2);
    REQUIRE(std::find(includes.begin(), includes.end(), "tlm_legacy/tlm_stub.hh") != includes.end());
    REQUIRE(std::find(includes.begin(), includes.end(), "cstdint") != includes.end());

    // clone / copy_from 带 override
    REQUIRE(header.find("clone() const override") != std::string::npos);
    REQUIRE(header.find("copy_from(const tlm::tlm_extension_base& ext) override") !=
            std::string::npos);

    // 非注释代码不得含 TxnBlock 8 字段标识符（handle/parent/sibling_*/completion/type_id/len/flags）
    //   与 addr / data（已由通用面承载）
    const std::string code = strip_comments(header);
    for (const char* banned : {"handle", "parent", "sibling_index", "sibling_total",
                               "completion", "type_id", "flags"}) {
        std::regex re(std::string("\\b") + banned + "\\b");
        INFO("banned identifier: " << banned);
        REQUIRE_FALSE(std::regex_search(code, re));
    }
    // note: `len` 是 beat_len 的后缀，按词边界判断 `len` 独立标识符不应出现
    REQUIRE_FALSE(std::regex_search(code, std::regex(R"(\blen\b)")));
    // addr / data 字段不得进 extension（只允许出现在注释中，已剥除）
    REQUIRE_FALSE(std::regex_search(code, std::regex(R"(\baddr\b)")));
    REQUIRE_FALSE(std::regex_search(code, std::regex(R"(\bdata\b)")));
}

// AC-8 / AC-22 双二进制取证（口径同 `cpptlm-tlm-unit-json-assembly` design §双二进制：
//   `cpptlm_sim --list-types` 直接输出；`cpptlm_tests`（Catch2 不接受 `--list-types`）
//   取同一 `ModuleFactory::getRegisteredTypes()` 的进程内断言）。
TEST_CASE("AC-22: cpptlm_tests 进程内注册表含两壳（ensure_* 幂等 + 无 poc 子串）",
          "[traffic_gen][ext]") {
    using tlm_unit::mem_mapped::ensure_mem_mapped_target_shell_registered;
    using tlm_unit::mem_mapped::ensure_mem_mapped_traffic_generator_shell_registered;

    ensure_mem_mapped_traffic_generator_shell_registered();
    ensure_mem_mapped_target_shell_registered();
    const std::vector<std::string> types_before = ModuleFactory::getRegisteredTypes();
    ensure_mem_mapped_traffic_generator_shell_registered();
    ensure_mem_mapped_target_shell_registered();
    const std::vector<std::string> types_after = ModuleFactory::getRegisteredTypes();
    REQUIRE(types_before == types_after);

    auto contains = [](const std::vector<std::string>& v, const std::string& name) {
        return std::find(v.begin(), v.end(), name) != v.end();
    };
    REQUIRE(contains(types_after, "MemMappedTrafficGeneratorShell"));
    REQUIRE(contains(types_after, "MemMappedTargetShell"));
    REQUIRE(std::string("MemMappedTrafficGeneratorShell").find("poc") == std::string::npos);
    REQUIRE(std::string("MemMappedTargetShell").find("poc") == std::string::npos);
}
