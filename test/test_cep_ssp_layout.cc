// test/test_cep_ssp_layout.cc
// **`cep.ssps` 定位面**的四形态 + 10 条布局规则的单测
// (change `cep-ssp-config-surface` · Task 1~6 · 红因码族 `SSPCFG-01..12`)
//
// 判据纪律:每条违规输入都断言**红因签名命中**(⛔ 不断言「退出码非零」)。
// 作者:CppTLM Team / 日期:2026-11-28
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <unistd.h>
#include <vector>

#include "catch_amalgamated.hpp"   // 本地预编译 Catch2(per test/CMakeLists.txt 约定)
#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/ssp_config_surface.hh"

namespace {

namespace fs = std::filesystem;

/// 临时目录 fixture(建目录树 ⇒ 造违规输入 ⇒ 用完即删)
struct TempTree {
    fs::path root;

    explicit TempTree(const std::string& tag) {
        static int counter = 0;
        root = fs::temp_directory_path() /
               ("cep_ssp_layout_" + tag + "_" + std::to_string(::getpid()) + "_" +
                std::to_string(++counter));
        std::error_code ec;
        fs::remove_all(root, ec);
        fs::create_directories(root);
    }
    ~TempTree() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    void write(const std::string& rel, const std::string& content) const {
        const fs::path p = root / rel;
        fs::create_directories(p.parent_path());
        std::ofstream out(p);
        out << content;
    }
    void mkdir(const std::string& rel) const { fs::create_directories(root / rel); }
    void symlink(const std::string& target, const std::string& link) const {
        std::error_code ec;
        fs::create_symlink(target, root / link, ec);
    }
    std::string str() const { return root.string(); }
};

/// 一件合规的声明文档(完整文档形态:{schema, ssps:[...]})
std::string doc(const std::string& id, const std::string& source = "") {
    nlohmann::json item = {{"id", id}};
    if (!source.empty()) {
        item["source"] = source;
    }
    nlohmann::json d = {{"schema", "cep-ssp-declaration/v1"}, {"ssps", nlohmann::json::array({item})}};
    return d.dump();
}

}  // namespace

TEST_CASE("SSPCFG 码族齐备且互不重复 · 不复用既有 E 码", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    const auto codes = detail::all_codes();
    REQUIRE(codes.size() == 12);
    REQUIRE(std::set<std::string>(codes.begin(), codes.end()).size() == 12);
    REQUIRE(detail::code_of("SSPCFG-09") == "SSPCFG-09");
    REQUIRE(detail::code_of("E2").empty());  // ⛔ 不复用既有 E 码
    REQUIRE(detail::code_of("SSPENG-01").empty());
}

TEST_CASE("文件形态:可解析 · 显式不可读 ⇒ SSPCFG-12 + source_error", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("file_ok");
    t.write("a.json", doc("mesif_ssp"));
    Surface out;
    const auto r = resolve_file((t.root / "a.json").string(), out);
    REQUIRE(r.ok);
    REQUIRE(out.doc.contains("ssps"));
    REQUIRE(out.doc["ssps"].size() == 1);
    REQUIRE(out.sources.size() == 1);
    REQUIRE_FALSE(out.source_error);

    Surface bad;
    const auto r2 = resolve_file((t.root / "missing.json").string(), bad);
    REQUIRE_FALSE(r2.ok);
    REQUIRE(r2.error.code == "SSPCFG-12");
    REQUIRE(bad.source_error);  // ⛔ 显式失败必须走 source_error(红因不失真)
}

TEST_CASE("文件形态:路径含 '.'/'..' 段 ⇒ SSPCFG-10", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("file_dotdot");
    t.write("std/a.json", doc("x"));
    Surface out;
    const auto r = resolve_file((t.root / "std" / ".." / "std" / "a.json").string(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-10");
}

TEST_CASE("文件形态:形状不合 ⇒ SSPCFG-12", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("file_shape");
    t.write("a.json", R"({"schema":"cep-ssp-declaration/v1"})");
    Surface out;
    const auto r = resolve_file((t.root / "a.json").string(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-12");
}

TEST_CASE("目录形态:只认 std/user · 根级 .json ⇒ SSPCFG-02", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    {
        TempTree t("dir_extra_subdir");
        t.write("std/a.json", doc("x"));
        t.write("other/c.json", doc("y"));
        Surface out;
        const auto r = resolve_dir(t.str(), out);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.code == "SSPCFG-02");
    }
    {
        TempTree t("dir_root_json");
        t.write("std/a.json", doc("x"));
        t.write("root.json", doc("y"));
        Surface out;
        const auto r = resolve_dir(t.str(), out);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.code == "SSPCFG-02");
    }
}

TEST_CASE("目录形态:std/ 下的子目录 ⇒ SSPCFG-11(不递归但不静默忽略)", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_nested");
    t.write("std/a.json", doc("x"));
    t.mkdir("std/sub");
    Surface out;
    const auto r = resolve_dir(t.str(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-11");
}

TEST_CASE("目录形态:非 .json 扩展名(含 .JSON)⇒ SSPCFG-06", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    {
        TempTree t("dir_txt");
        t.write("std/a.json", doc("x"));
        t.write("std/b.txt", doc("y"));
        Surface out;
        REQUIRE(resolve_dir(t.str(), out).error.code == "SSPCFG-06");
    }
    {
        TempTree t("dir_upper");
        t.write("std/a.json", doc("x"));
        t.write("std/b.JSON", doc("y"));
        Surface out;
        REQUIRE(resolve_dir(t.str(), out).error.code == "SSPCFG-06");
    }
}

TEST_CASE("目录形态:条目是 symlink ⇒ SSPCFG-05", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    // ⚠️ 声明根 = `<tmp>/decl`(**不是** `<tmp>` 本身):symlink 的**目标**必须放在声明根
    //    **之外** —— 否则目标会先命中「根级 `.json`」/「其它子目录」(SSPCFG-02)。
    TempTree t("dir_symlink_file");
    t.write("decl/std/a.json", doc("x"));
    t.write("outside.json", doc("y"));
    t.symlink((t.root / "outside.json").string(), "decl/std/b.json");
    Surface out;
    const auto r = resolve_dir((t.root / "decl").string(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-05");
}

TEST_CASE("目录形态:std/ 是 symlink ⇒ SSPCFG-04(逃逸)", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_symlink_subdir");
    t.write("outside/a.json", doc("x"));   // 目标在声明根**之外**
    t.mkdir("decl");
    t.symlink((t.root / "outside").string(), "decl/std");
    Surface out;
    const auto r = resolve_dir((t.root / "decl").string(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-04");
}

TEST_CASE("目录形态:给定根含 '.'/'..' 段 ⇒ SSPCFG-10(冻结逃逸封堵)", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_root_dotdot");
    t.write("std/a.json", doc("x"));
    Surface out;
    const auto r = resolve_dir((t.root / "std" / "..").string(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-10");
}

TEST_CASE("目录形态:缺 std/ ⇒ SSPCFG-01 · 空 std/ ⇒ SSPCFG-01", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    {
        TempTree t("dir_no_std");
        t.write("user/u.json", doc("x", "user_defined"));
        Surface out;
        const auto r = resolve_dir(t.str(), out);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.code == "SSPCFG-01");
    }
    {
        TempTree t("dir_empty_std");
        t.write("std/a.json", R"({"schema":"cep-ssp-declaration/v1","ssps":[]})");
        Surface out;
        const auto r = resolve_dir(t.str(), out);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.code == "SSPCFG-01");
    }
}

TEST_CASE("目录形态:user/ 为空 ⇒ 合法(0 个用户协议)", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_empty_user");
    t.write("std/a.json", doc("x"));
    t.mkdir("user");
    Surface out;
    const auto r = resolve_dir(t.str(), out);
    REQUIRE(r.ok);
    REQUIRE(out.doc["ssps"].size() == 1);
}

TEST_CASE("目录形态:std/ 条目带 user_defined ⇒ SSPCFG-07", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_std_source");
    t.write("std/a.json", doc("x", "user_defined"));
    Surface out;
    const auto r = resolve_dir(t.str(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-07");
}

TEST_CASE("目录形态:user/ 条目缺 source ⇒ SSPCFG-08", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_user_source");
    t.write("std/a.json", doc("x"));
    t.write("user/u.json", doc("u"));
    Surface out;
    const auto r = resolve_dir(t.str(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-08");
}

TEST_CASE("目录形态:跨文件 id 重复 ⇒ SSPCFG-09", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_dup_id");
    t.write("std/a.json", doc("same"));
    t.write("user/u.json", doc("same", "user_defined"));
    Surface out;
    const auto r = resolve_dir(t.str(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-09");
}

TEST_CASE("目录形态:合并后文档含全部条目 + 逐件 provenance", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_merge");
    t.write("std/a.json", doc("mesif_ssp"));
    t.write("std/b.json", doc("tilelink_cap_ssp"));
    t.write("user/u.json", doc("my_ssp", "user_defined"));
    Surface out;
    const auto r = resolve_dir(t.str(), out);
    REQUIRE(r.ok);
    REQUIRE(out.doc["ssps"].size() == 3);
    REQUIRE(out.sources.size() == 3);
    REQUIRE(out.provenance["mesif_ssp"]["subdir"] == "std");
    REQUIRE(out.provenance["my_ssp"]["subdir"] == "user");
    REQUIRE(out.provenance["my_ssp"]["file"].get<std::string>().find("user/u.json") != std::string::npos);
}

TEST_CASE("目录形态:畸形 JSON ⇒ SSPCFG-12", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dir_malformed");
    t.write("std/a.json", "{ broken");
    Surface out;
    const auto r = resolve_dir(t.str(), out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-12");
    REQUIRE(out.source_error);
}

TEST_CASE("内联形态:对象可解析 · 数组/数字/布尔/null ⇒ SSPCFG-03", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    {
        Surface out;
        const auto r = resolve_inline(nlohmann::json::parse(doc("x")), out);
        REQUIRE(r.ok);
        REQUIRE(out.doc["ssps"].size() == 1);
    }
    const std::vector<nlohmann::json> bad = {nlohmann::json::parse("[]"), nlohmann::json(1),
                                             nlohmann::json(true), nlohmann::json()};
    for (const auto& b : bad) {
        Surface out;
        const auto r = resolve_inline(b, out);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.code == "SSPCFG-03");
        REQUIRE(out.source_error);
    }
}

TEST_CASE("四形态分发:字符串→文件/目录 · 对象→内联 · 其它 ⇒ SSPCFG-03", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    TempTree t("dispatch");
    t.write("std/a.json", doc("x"));
    {
        Surface out;
        REQUIRE(resolve_value(t.root / "std" / "a.json", out).ok);  // 字符串 → 文件
    }
    {
        Surface out;
        REQUIRE(resolve_value(t.str(), out).ok);  // 字符串 → 目录
    }
    {
        Surface out;
        REQUIRE(resolve_value(nlohmann::json::parse(doc("x")), out).ok);  // 对象 → 内联
    }
    {
        Surface out;
        const auto r = resolve_value(nlohmann::json::parse("[]"), out);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.code == "SSPCFG-03");
    }
}
