// test/test_tlm_unit_poc_verification.cc
// TlmUnit 拓扑级 PoC —— **对账用例**（Scenario→证据映射 / 命中数 N / 防陈旧 / 范围守卫）
//
// 功能/作者/日期：PoC 的**对账闸**（doc17 §10 的 V17 组 + AC-POC-05/07/08）
//               / CppTLM build agent / 2026-12-04
//
// ⚠️ 命名纪律（CEP 先例的自伤防线）：**文件名**用 `tlm_unit_poc*` 前缀，但
//    **ctest 名 / Catch2 tag 不得**用 `tlm_unit_poc` 前缀（否则 `ctest -R tlm_unit_poc`
//    的命中数会被本用例 +1 ⇒ V17-9 的「恰好命中 N」永远对不上）。本文件 tag = `[poc_ledger]`，
//    ctest 名 = `poc_ledger_reconcile`。
//
// ⚠️ 红绿分离（doc17 裁决 6）：本文件的判据是**判据退化面**（映射缺失 / 陈旧行 /
//    命中数不符 / 范围被破坏）⇒ 恒红即缺陷；「判定结论为红」的登记载体见 AC-POC-05。

#include "catch_amalgamated.hpp"

#include "core/module_factory.hh"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

    // ────────────────────────────────────────────────────────────────────────────
    // 文件 / git 取证（cwd = 仓库根；ctest 已设 WORKING_DIRECTORY=CMAKE_SOURCE_DIR）
    // ────────────────────────────────────────────────────────────────────────────

    std::string read_file(const std::string& rel) {
        std::vector<std::string> candidates = {rel, "../" + rel, "../../" + rel};
        for (const auto& p : candidates) {
            std::ifstream in(p, std::ios::binary);
            if (in) {
                std::ostringstream ss;
                ss << in.rdbuf();
                return ss.str();
            }
        }
        throw std::runtime_error("read_file 失败（候选均不存在）: " + rel);
    }

    bool file_exists(const std::string& rel) {
        for (const auto& p : {rel, "../" + rel, "../../" + rel}) {
            std::ifstream in(p);
            if (in)
                return true;
        }
        return false;
    }

    struct CmdResult {
        int rc = -1;
        std::string out;
    };

    CmdResult run_cmd(const std::string& cmd) {
        CmdResult r;
        FILE* pipe = popen((cmd + " 2>/dev/null").c_str(), "r");
        if (!pipe)
            throw std::runtime_error("popen 失败: " + cmd);
        char buf[4096];
        while (std::fgets(buf, sizeof(buf), pipe))
            r.out += buf;
        const int status = pclose(pipe);
        r.rc = (status == -1) ? -1 : (WIFEXITED(status) ? WEXITSTATUS(status) : -1);
        return r;
    }

    /// `git` 失败 ⇒ **抛异常**（⛔ 不得静默当成「未改动」）
    std::string run_git(const std::string& args) {
        CmdResult r = run_cmd("git " + args);
        if (r.rc != 0) {
            throw std::runtime_error("git " + args + " 失败（rc=" + std::to_string(r.rc) + "）");
        }
        return r.out;
    }

    std::string trim(std::string s) {
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' '))
            s.pop_back();
        return s;
    }

    // ────────────────────────────────────────────────────────────────────────────
    // P-0.4：**钉死**的基线 commit（⛔ 不用 merge-base / git diff HEAD）
    // ────────────────────────────────────────────────────────────────────────────

    // ⚠️ `TLM_UNIT_POC_BASELINE_COMMIT` env **仅作调试覆盖**（per tasks.md T0.1）。
    constexpr const char* kTlmUnitPocBaselineCommit = "0044af64330fd8208a4b3e4dfeb01b5f527714db";

    std::string baseline_commit() {
        const char* env = std::getenv("TLM_UNIT_POC_BASELINE_COMMIT");
        if (env && *env)
            return env;
        return kTlmUnitPocBaselineCommit;
    }

    /// P-0.4 的冻结/身份路径（4 冻结头 + TxnBlock + Bundle + ext；7 项）
    /// 2026-12-15：3 条 PCIe 路径由 bogus 改为真实位置（`tlm/gpu/` / `tlm/gpu/` / `bundles/`），
    /// 与 d7 AC-1 的「守卫路径存在 + 已跟踪」一致（原路径磁盘不存在 ⇒ diff 恒空假绿）。
    /// 同日 P2 覆盖补全（V-4/V-5/V-8/V-19）为 `TransactionTracker` 新增拆分/聚合/收尾 API
    /// ⇒ `include/framework/transaction_tracker.hh` 解冻移出本清单（替代判据 = V-4/V-5/V-8/V-19
    /// 用例）。
    const std::vector<std::string>& frozen_paths() {
        static const std::vector<std::string> paths = {
            "include/abi/cpptlm_emulator.h",
            "include/tlm/gpu/pcie_endpoint_tlm.h",
            "include/tlm/gpu/pcie_display_device.hh",
            "include/bundles/pcie_bundles_tlm.hh",
            "include/core/txn_block.hh",
            "include/bundles/cache_bundles_tlm.hh",
            "include/ext/txn_block_ext.hh",
        };
        return paths;
    }

    // ────────────────────────────────────────────────────────────────────────────
    // 解析器
    // ────────────────────────────────────────────────────────────────────────────

    /// tasks.md「用例清单」段的条目（N 的真源；AC-POC-08）
    std::set<std::string> parse_manifest(const std::string& tasks_md) {
        std::set<std::string> out;
        std::istringstream in(tasks_md);
        std::string line;
        bool in_section = false;
        const std::regex re("^- `(poc_s[0-9]+)`");
        while (std::getline(in, line)) {
            if (line.rfind("## 用例清单", 0) == 0) {
                in_section = true;
                continue;
            }
            if (in_section && line.rfind("## ", 0) == 0) {
                in_section = false;
            }
            if (!in_section)
                continue;
            std::smatch m;
            if (std::regex_search(line, m, re))
                out.insert(m[1].str());
        }
        return out;
    }

    /// .cc 里真实存在的 `[poc_sNN]` 标签
    std::set<std::string> parse_case_tags(const std::string& cc) {
        std::set<std::string> out;
        const std::regex re("\\[poc_s([0-9]+)\\]");
        for (auto it = std::sregex_iterator(cc.begin(), cc.end(), re); it != std::sregex_iterator();
             ++it) {
            out.insert("poc_s" + (*it)[1].str());
        }
        return out;
    }

    /// CMakeLists 里注册的 `tlm_unit_poc_sNN` ctest 名
    std::set<std::string> parse_ctest_names(const std::string& cmake) {
        std::set<std::string> out;
        const std::regex re("NAME (tlm_unit_poc_s[0-9]+)");
        for (auto it = std::sregex_iterator(cmake.begin(), cmake.end(), re);
             it != std::sregex_iterator(); ++it) {
            out.insert((*it)[1].str());
        }
        return out;
    }

    /// B-10：从 `TEST_CASE(` / `SECTION(` 的**首个字符串字面量**内抽取 P 编号
    ///   （⛔ 注释不计入 —— 含注释的 grep 是伪值：`P-6.2` 只出现在注释里）
    std::set<std::string> parse_p_ids_from_case_names(const std::string& cc) {
        std::set<std::string> out;
        const std::regex name_re("(?:TEST_CASE|SECTION)\\(\"([^\"]*)\"");
        const std::regex p_re("P-[0-9]+\\.[0-9]+[a-z]?");
        for (auto it = std::sregex_iterator(cc.begin(), cc.end(), name_re);
             it != std::sregex_iterator(); ++it) {
            const std::string name = (*it)[1].str();
            for (auto p = std::sregex_iterator(name.begin(), name.end(), p_re);
                 p != std::sregex_iterator(); ++p) {
                out.insert((*p)[0].str());
            }
        }
        return out;
    }

    /// B-10：从真源 doc17 §6 章节区间抽取 P 编号（**判据集的真源**）
    std::set<std::string> parse_p_ids_from_doc17(const std::string& doc) {
        std::set<std::string> out;
        const std::size_t b = doc.find("\n## 6");
        if (b == std::string::npos)
            return out;
        const std::size_t e = doc.find("\n## 7", b);
        const std::string sec = doc.substr(b, (e == std::string::npos ? doc.size() : e) - b);
        const std::regex p_re("P-[0-9]+\\.[0-9]+[a-z]?");
        for (auto p = std::sregex_iterator(sec.begin(), sec.end(), p_re);
             p != std::sregex_iterator(); ++p) {
            out.insert((*p)[0].str());
        }
        return out;
    }

    std::set<std::string> to_ctest_names(const std::set<std::string>& tags) {
        std::set<std::string> out;
        for (const auto& t : tags)
            out.insert("tlm_unit_" + t); // poc_sNN → tlm_unit_poc_sNN
        return out;
    }

    std::string join(const std::set<std::string>& s) {
        std::string out;
        for (const auto& v : s)
            out += (out.empty() ? "" : ", ") + v;
        return out;
    }

    // ────────────────────────────────────────────────────────────────────────────
    // A4（V17-13）：ADR 状态词解析 —— 与 `scripts/docs/gen_adr_index.py` §7.1/§7.2 同语义
    //   （仅本文件判据使用的局部 helper，不新增公共 helper）
    //   · 精确 `## Status` 标题行之后的首个非空行（遇下一个 `## ` 标题止；
    //     `## Status Update` 不算；缺段 / 段内无内容行 ⇒ ""）
    //   · 封闭词表内**最后**命中词（后写者为准）；无命中 ⇒ ""
    // ────────────────────────────────────────────────────────────────────────────

    std::string adr_status_line_section(const std::string& text) {
        std::istringstream in(text);
        std::string line;
        bool in_status = false;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line == "## Status") { // 精确标题行（⛔ 不匹配 `## Status Update`）
                in_status = true;
                continue;
            }
            if (!in_status)
                continue;
            if (line.rfind("## ", 0) == 0)
                return ""; // 下一章已开始仍无内容行
            std::string trimmed = trim(line);
            const std::size_t first = trimmed.find_first_not_of(" \t");
            if (first == std::string::npos)
                continue; // 空行
            return trimmed.substr(first);
        }
        return "";
    }

    std::string adr_status_word_section(const std::string& text) {
        const std::string line = adr_status_line_section(text);
        if (line.empty())
            return "";
        // 封闭词表（顺序同 gen_adr_index.py::VOCAB）；取行内最后一个命中词
        static const std::vector<std::string> vocab = {"已签发",   "已实施",   "已确认",
                                                       "Accepted", "Proposed", "起草中",
                                                       "部分实施", "提案",     "待确认"};
        bool found = false;
        std::size_t best_pos = 0;
        std::size_t best_idx = 0;
        for (std::size_t i = 0; i < vocab.size(); ++i) {
            const std::size_t pos = line.rfind(vocab[i]);
            if (pos == std::string::npos)
                continue;
            // 位置大者胜；同位置取词表序大者（同 gen_adr_index.py::normalize 的排序）
            if (!found || pos > best_pos || (pos == best_pos && i > best_idx)) {
                found = true;
                best_pos = pos;
                best_idx = i;
            }
        }
        return found ? vocab[best_idx] : "";
    }

} // namespace

// ────────────────────────────────────────────────────────────────────────────
// AC-POC-08 / V17-9 / T6.2 / T6.3 —— 用例清单 == .cc 标签 == ctest 注册
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("AC-POC-08/V17-9/T6.2/T6.3: 用例清单 == .cc 标签 == ctest 注册（防陈旧行）",
          "[poc_ledger]") {
    // 用例清单：归档前位于活跃目录，归档后位于 archive/ ⇒ 解析实际存在路径（V17-9 防陈旧）
    std::string tasks_path = "openspec/changes/cpptlm-tlm-unit-poc/tasks.md";
    if (!file_exists(tasks_path)) {
        const std::string hit = trim(
            run_cmd("ls openspec/changes/archive/*-cpptlm-tlm-unit-poc/tasks.md 2>/dev/null").out);
        REQUIRE_FALSE(hit.empty()); // 活跃与归档两处都没有 ⇒ 真缺陷
        tasks_path = hit;
    }
    const std::string tasks = read_file(tasks_path);
    const std::string cc = read_file("test/test_tlm_unit_poc_topology.cc");
    const std::string cmake = read_file("test/CMakeLists.txt");

    const std::set<std::string> manifest = parse_manifest(tasks);
    const std::set<std::string> tags = parse_case_tags(cc);
    const std::set<std::string> ctest_names = parse_ctest_names(cmake);

    // ① 清单非空，且 N 由**清单**给出（⛔ 不从 ctest -N 反推）
    REQUIRE_FALSE(manifest.empty());
    const size_t N = manifest.size();

    // ② 清单 ⊆ 实际标签（无陈旧行）且 实际标签 ⊆ 清单（无漏登记）
    REQUIRE(tags == manifest);
    REQUIRE(tags.size() == N);

    // ③ ctest 注册名与清单**一一对应**（`ctest -R tlm_unit_poc` 恰好命中 N）
    REQUIRE(to_ctest_names(manifest) == ctest_names);
    REQUIRE(ctest_names.size() == N);

    // ④ 对账用例自身**不得**用该前缀命名（否则命中数 +1）
    REQUIRE(cmake.find("NAME tlm_unit_poc_ledger") == std::string::npos);
    REQUIRE(cmake.find("NAME poc_ledger_reconcile") != std::string::npos);

    INFO("manifest = " << join(manifest));
    INFO("tags     = " << join(tags));
    INFO("ctest    = " << join(ctest_names));

    // ⑤ B-10：判据集（锚 = 真源 doc17 §6）与测试侧 P 标签集的两条**非恒真**判据
    //    ⛔ 锚在 doc17 §6（**不属本 change 的写集** ⇒ 非恒真）；⛔ 不与 poc_sNN 用例数（N）混用
    {
        const std::set<std::string> doc17_ids =
            parse_p_ids_from_doc17(read_file("docs/architecture/17-tlm-unit-poc-verification.md"));
        std::set<std::string> test_ids =
            parse_p_ids_from_case_names(read_file("test/test_tlm_unit_poc_topology.cc"));
        for (const auto& id :
             parse_p_ids_from_case_names(read_file("test/test_tlm_unit_poc_verification.cc"))) {
            test_ids.insert(id);
        }
        // 已登记拆分项（P-6.2 拆为 P-6.2a / P-6.2b；见 change design §3.3）
        const std::set<std::string> registered_splits = {"P-6.2a", "P-6.2b"};

        REQUIRE_FALSE(doc17_ids.empty());
        INFO("doc17 P ids = " << join(doc17_ids));
        INFO("test  P ids = " << join(test_ids));

        // 判据①：doc17 §6 的**每个** P 编号在测试侧标签集中出现 ≥1 次（漏标签 ⇒ 红）
        for (const auto& id : doc17_ids) {
            INFO("missing P id on test side: " << id);
            REQUIRE(test_ids.count(id) == 1);
        }
        // 判据②：测试侧标签集不超出「doc17 §6 ∪ 已登记拆分项」（编号漂移 ⇒ 红）
        for (const auto& id : test_ids) {
            if (doc17_ids.count(id) != 0 || registered_splits.count(id) != 0)
                continue;
            INFO("unexpected P id on test side: " << id);
            REQUIRE(false);
        }
    }
}

// ────────────────────────────────────────────────────────────────────────────
// AC-POC-05 / T6.6 / V17-10 —— 结论登记载体（红绿分离）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("AC-POC-05/T6.6/V17-10: 判定结论已在固定路径登记（[x][VERDICT] 载体）", "[poc_ledger]") {
    const std::string path = ".rddf/reviews/cpptlm-tlm-unit-poc-verdicts.txt";
    REQUIRE(file_exists(path));
    const std::string verdicts = read_file(path);

    // 格式载体：`[x][VERDICT] <case> = <PASS|FAIL> UNTIL=<token>`
    REQUIRE(verdicts.find("[x][VERDICT]") != std::string::npos);
    REQUIRE(verdicts.find("P-6.2a") != std::string::npos);
    REQUIRE(verdicts.find("= PASS") != std::string::npos);
    REQUIRE(verdicts.find("UNTIL=") != std::string::npos);

    // 「结论为红仍绿」的登记项必须存在（P-6.2a 是本 PoC 的结论型交付物）
    const std::regex re("\\[x\\]\\[VERDICT\\] P-6\\.2a = (PASS|FAIL) UNTIL=([^\\n]+)");
    REQUIRE(std::regex_search(verdicts, re));
}

// ────────────────────────────────────────────────────────────────────────────
// P-0.4 / V17-12 —— 冻结面零 diff（钉死基线；⛔ merge-base / git diff HEAD）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("P-0.4/V17-12: 7 项冻结路径相对**钉死基线**零 diff", "[poc_ledger]") {
    const std::string base = baseline_commit();
    // 基线必须可解析（⛔ 不可解析 ⇒ 抛，不得当成「未改动」）
    REQUIRE_NOTHROW(run_git("cat-file -e " + base + "^{commit}"));
    REQUIRE(base.size() == 40); // 完整 sha（⛔ 不是相对 ref）

    std::string paths;
    for (const auto& p : frozen_paths()) {
        REQUIRE(file_exists(p));
        const std::string tracked = trim(run_git("ls-files --error-unmatch -- '" + p + "'"));
        REQUIRE(tracked.find(p) != std::string::npos);
        paths += " " + p;
    }
    const std::string diff = trim(run_git("diff --name-only " + base + " --" + paths));
    REQUIRE(diff.empty());
    // d7 AC-1③：baseline != HEAD（防环境变量把基线设成 HEAD 全绿）
    REQUIRE(trim(run_git("rev-parse " + base)) != trim(run_git("rev-parse HEAD")));

    // PoC 源不进 CORE_SOURCES（比 nm 更直接）
    const std::string src_cmake = read_file("src/CMakeLists.txt");
    REQUIRE(src_cmake.find("poc/") == std::string::npos);
}

// ────────────────────────────────────────────────────────────────────────────
// V17-1 / V17-2 / V17-18 —— 零注册 + 独立 target + 可丢弃性（源级取证）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("V17-1/V17-2/V17-18: PoC 零注册 + 独立 target + 无直连", "[poc_ledger]") {
    // ① 零注册：ModuleFactory 里没有任何 PoC 类型
    for (const auto& name : ModuleFactory::getRegisteredTypes()) {
        std::string lower = name;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        REQUIRE(lower.find("poc") == std::string::npos);
    }

    // ② PoC 头里无任何 REGISTER_* 调用（使用 ≠ 注册）
    for (const auto& h :
         {std::string("include/poc/poc_unit.hh"), std::string("include/poc/poc_units.hh"),
          std::string("include/poc/poc_topology.hh"), std::string("include/poc/poc_ports.hh"),
          std::string("include/poc/poc_traffic_gen_leaf.hh"),
          std::string("include/poc/poc_memory_leaf.hh"),
          std::string("include/poc/poc_forward_leaf.hh")}) {
        const std::string body = read_file(h);
        REQUIRE(body.find("REGISTER_CHSTREAM") == std::string::npos);
        REQUIRE(body.find("REGISTER_MODULE") == std::string::npos);
        REQUIRE(body.find("REGISTER_OBJECT") == std::string::npos);
    }

    // ③ 独立 target：`add_library(cpptlm_poc STATIC ...)` + 单向依赖
    const std::string poc_cmake = read_file("src/poc/CMakeLists.txt");
    REQUIRE(poc_cmake.find("add_library(cpptlm_poc STATIC") != std::string::npos);
    REQUIRE(poc_cmake.find("target_link_libraries(cpptlm_poc PUBLIC cpptlm_core)") !=
            std::string::npos);
    // ⛔ cpptlm_core / cpptlm_emulator 不得反向链接 PoC
    const std::string src_cmake = read_file("src/CMakeLists.txt");
    REQUIRE(src_cmake.find("cpptlm_poc") == std::string::npos);

    // ④ 无直连：测试文件里⛔ 无 `leaf_->process(`（真接线走真实 StreamAdapter）
    const std::string cc = read_file("test/test_tlm_unit_poc_topology.cc");
    REQUIRE(cc.find("leaf_->process(") == std::string::npos);
}

// ────────────────────────────────────────────────────────────────────────────
// V17-13 —— ADR-X.18 状态为 Accepted（gate 已解除）
//   ⚠️ 判据取 `## Status` 段首个非空行里的状态词（封闭词表最后命中词）。
//      ADR 状态发生合法变更时须同步本判据；`docs/architecture/17-tlm-unit-poc-verification.md:537`
//      的 V17-13 历史判据文本（Proposed 时期）保留不改。
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("V17-13: ADR-X.18 状态为 Accepted（gate 已解除）", "[poc_ledger]") {
    const std::string adr = read_file("docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md");
    REQUIRE_FALSE(adr_status_line_section(adr).empty());
    const std::string status = adr_status_word_section(adr);
    REQUIRE_FALSE(status.empty());
    REQUIRE(status == "Accepted");

    // 负例 1：把 Status 段行内最后的 Accepted 改为 Proposed ⇒ 判为 Proposed（防假绿）
    {
        const std::string status_line = adr_status_line_section(adr);
        const std::size_t word_pos = status_line.rfind("Accepted");
        REQUIRE(word_pos != std::string::npos);
        std::string mutated_line = status_line;
        mutated_line.replace(word_pos, std::string("Accepted").size(), "Proposed");
        std::string mutated = adr;
        const std::size_t line_pos = mutated.find(status_line);
        REQUIRE(line_pos != std::string::npos);
        mutated.replace(line_pos, status_line.size(), mutated_line);
        REQUIRE(adr_status_word_section(mutated) == "Proposed");
    }

    // 负例 2：追加历史 `## Status Update`（含 Proposed/Accepted）⇒ 仍判 Accepted
    {
        const std::string with_history =
            adr + "\n## Status Update\n\n- 历史：Proposed -> Accepted。\n";
        REQUIRE(adr_status_word_section(with_history) == "Accepted");
    }

    // 缺失边界：缺 Status 段 / 段内无内容行 / 状态行无词表命中 ⇒ 空串
    REQUIRE(adr_status_word_section("# ADR\n\n## Context\n") == "");
    REQUIRE(adr_status_word_section("## Status\n\n## Context\n") == "");
    REQUIRE(adr_status_word_section("## Status\n\n状态说明无词表命中\n") == "");
    // `## Status Update` 不等于 `## Status`（⛔ 不得误判为状态段）
    REQUIRE(adr_status_word_section("## Status Update\n\n- Proposed\n") == "");
}

// ────────────────────────────────────────────────────────────────────────────
// V17-11 —— 零删除 + 退役流水线骨架（LABELS / legacy 清单对账）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("V17-11: 零删除测试文件 + legacy 清单计数对账", "[poc_ledger]") {
    const std::string base = baseline_commit();
    // ① 相对钉死基线**0 个既有测试文件被删除**（`D` 状态行）
    const std::string name_status = run_git("diff --name-status " + base + " -- test/");
    std::istringstream in(name_status);
    std::string line;
    while (std::getline(in, line)) {
        REQUIRE(line.rfind("D", 0) != 0); // 不得有删除
    }

    // ② legacy 流水线清单（T7.3）：每行 = family × 用例名 × 目标 Phase × 状态
    REQUIRE(file_exists("test/LEGACY-PATH-MIGRATION.md"));
    const std::string ledger = read_file("test/LEGACY-PATH-MIGRATION.md");

    // ③ 清单条目数 == legacy 标签用例数（本 change **不迁移**，T7.5 出范围 ⇒ 0 == 0；
    //    脚本 `scripts/test/tlm_unit_migration_ledger_check.sh` 做同一对账）

    // 清单的行 = 以 `| ` 开头且不是表头/分隔行（表格式清单）
    size_t rows = 0;
    std::istringstream ls(ledger);
    bool in_table = false;
    while (std::getline(ls, line)) {
        if (line.rfind("| family", 0) == 0) {
            in_table = true;
            continue;
        }
        if (in_table) {
            if (line.rfind("|", 0) != 0) {
                in_table = false;
                continue;
            }
            if (line.find("---") != std::string::npos)
                continue; // 分隔行
            ++rows;
        }
    }
    // 本 change 未打 legacy 标签（迁移属 Phase 5）⇒ 清单为空表
    REQUIRE(rows == 0);

    // ④ LABELS：PoC ctest 条目带 `family:poc` 标签（四维分层的族维）
    const std::string cmake = read_file("test/CMakeLists.txt");
    REQUIRE(cmake.find("family:poc") != std::string::npos);
}
