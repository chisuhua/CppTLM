// test/test_tlm_unit_kernel.cc
// TlmUnit 事务层内核 Phase 1（PoC）判据用例 —— 覆盖 A-1~A-31
//
// 判据真源 = change `cpptlm-tlm-unit-kernel` 的 proposal.md `## Acceptance`
//            （活动期 `openspec/changes/cpptlm-tlm-unit-kernel/`，归档后 `.../archive/<date>-…/`；
//              本文件的 change 工件读取一律走 `resolve_change_doc()` 双路径回落）
// 决策源   = docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md（Accepted）
//
// 作者: CppTLM Team
// 日期: 2026-12-02
#include "catch_amalgamated.hpp"

#include "bundles/bundle_serialization.hh"
#include "bundles/cache_bundles_tlm.hh"
#include "core/chstream_module.hh"
#include "core/event_queue.hh"
#include "core/packet.hh"
#include "core/packet_pool.hh"
#include "core/payload_type_registry.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_codec.hh"
#include "core/txn_block.hh"
#include "core/txn_boundary.hh"
#include "ext/transaction_context_ext.hh"
#include "ext/txn_block_ext.hh"
#include "framework/stream_adapter.hh"
#include "framework/transaction_tracker.hh"
#include "frozen_header_norm.hh" // 2026-12-26(C2):冻结面「零 diff」判据的 deprecated 属性位置归一化
#include "tlm_legacy/traffic_gen_tlm.hh"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using tlm_unit::Completion;
using tlm_unit::InboundMode;
using tlm_unit::TxnBlock;

namespace {

    /// M4：边界校验 payload_type 需已注册 —— 静态初始化早于 A-7 填满注册表
    struct KernelPayloadTypeRegistrar {
        std::uint8_t id =
            payload_type_registry::instance().register_type("tlm_unit.kernel.payload");
    };
    const KernelPayloadTypeRegistrar g_kernel_payload_type;

    // ────────────────────────────────────────────────────────────────────────────
    // 文件/命令助手
    // ────────────────────────────────────────────────────────────────────────────

    std::string read_repo_file(const std::string& rel) {
        std::ifstream in(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
        if (!in)
            return {};
        std::ostringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    /// 去掉 // 与 /* */ 注释（判据口径：「注释除外」）
    std::string strip_comments(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        bool line_comment = false;
        bool block_comment = false;
        for (std::size_t i = 0; i < s.size(); ++i) {
            const char c = s[i];
            const char next = (i + 1 < s.size()) ? s[i + 1] : '\0';
            if (line_comment) {
                if (c == '\n') {
                    line_comment = false;
                    out.push_back(c);
                }
                continue;
            }
            if (block_comment) {
                if (c == '*' && next == '/') {
                    block_comment = false;
                    ++i;
                }
                continue;
            }
            if (c == '/' && next == '/') {
                line_comment = true;
                ++i;
                continue;
            }
            if (c == '/' && next == '*') {
                block_comment = true;
                ++i;
                continue;
            }
            out.push_back(c);
        }
        return out;
    }

    std::string run_cmd(const std::string& cmd) {
        FILE* f = popen(cmd.c_str(), "r");
        if (!f)
            throw std::runtime_error("popen failed: " + cmd);
        std::string out;
        char buf[512];
        while (fgets(buf, sizeof buf, f) != nullptr)
            out += buf;
        const int rc = pclose(f);
        if (rc != 0)
            throw std::runtime_error("command failed (rc=" + std::to_string(rc) + "): " + cmd);
        return out;
    }

    std::string trim(std::string s) {
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' '))
            s.pop_back();
        std::size_t begin = 0;
        while (begin < s.size() && (s[begin] == '\n' || s[begin] == '\r' || s[begin] == ' '))
            ++begin;
        return s.substr(begin);
    }

    std::string repo_root() {
        static const std::string root = trim(run_cmd("git rev-parse --show-toplevel"));
        return root;
    }

    std::string git_cmd(const std::string& args) {
        return run_cmd("git -C \"" + repo_root() + "\" " + args);
    }

    /// 基线 commit（A-12/A-13）：**钉死**实施前基线（CEP seam 同范式）。
    /// `git diff --name-only <base> -- <paths>` 的「must change」判据在 base 前移后会假红
    /// （合入主干即红）⇒ 不用 merge-base，用钉死基线；TLM_UNIT_BASELINE_COMMIT 仅用于调试覆盖。
    constexpr const char* kTlmUnitBaselineCommit = "3735f9fdb684d03a2c0720f8eb3f8f36aeed6b1f";

    std::string baseline_commit() {
        const char* env = std::getenv("TLM_UNIT_BASELINE_COMMIT");
        if (env != nullptr && *env != '\0')
            return trim(env);
        return kTlmUnitBaselineCommit;
    }

    std::set<std::string> git_changed_paths(const std::string& base,
                                            const std::vector<std::string>& paths) {
        std::string cmd = "diff --name-only " + base + " --";
        for (const auto& p : paths)
            cmd += " " + p;
        const std::string out = git_cmd(cmd);
        std::set<std::string> changed;
        std::istringstream ss(out);
        std::string line;
        while (std::getline(ss, line)) {
            if (!line.empty())
                changed.insert(line);
        }
        return changed;
    }

    /// change 工件路径解析：活动路径优先；`openspec archive` 后回落
    /// `openspec/changes/archive/<date>-cpptlm-tlm-unit-kernel/`（取日期最新的一份）。
    /// ⚠️ 守卫若写死活动路径，归档后会**假红**（判据内容本身并未变化）。
    std::string resolve_change_doc(const std::string& fname) {
        namespace fs = std::filesystem;
        std::error_code ec;
        const std::string active = "openspec/changes/cpptlm-tlm-unit-kernel/" + fname;
        if (fs::is_regular_file(fs::path(CPPTLM_SOURCE_DIR) / active, ec))
            return active;
        const fs::path archive = fs::path(CPPTLM_SOURCE_DIR) / "openspec/changes/archive";
        const std::string suffix = "-cpptlm-tlm-unit-kernel";
        std::string best;
        if (!fs::is_directory(archive, ec))
            return best;
        for (const auto& entry : fs::directory_iterator(archive, ec)) {
            if (!entry.is_directory())
                continue;
            const std::string name = entry.path().filename().string();
            if (name.size() <= suffix.size() ||
                name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0)
                continue;
            const std::string rel = "openspec/changes/archive/" + name + "/" + fname;
            if (fs::is_regular_file(fs::path(CPPTLM_SOURCE_DIR) / rel, ec) && rel > best)
                best = rel;
        }
        return best;
    }

    std::string read_change_doc(const std::string& fname) {
        return read_repo_file(resolve_change_doc(fname));
    }

    /// 递归扫描目录里的 .hh/.cc/.h 文件，返回包含 needle 的文件（原始文本）
    std::vector<std::string> scan_tree(const std::string& rel_dir, const std::string& needle) {
        namespace fs = std::filesystem;
        std::vector<std::string> hits;
        const fs::path root = fs::path(CPPTLM_SOURCE_DIR) / rel_dir;
        std::error_code ec;
        if (!fs::is_directory(root, ec))
            return hits;
        for (const auto& entry : fs::recursive_directory_iterator(root, ec)) {
            if (!entry.is_regular_file())
                continue;
            const std::string ext = entry.path().extension().string();
            if (ext != ".hh" && ext != ".cc" && ext != ".h")
                continue;
            std::ifstream in(entry.path());
            if (!in)
                continue;
            std::ostringstream ss;
            ss << in.rdbuf();
            if (ss.str().find(needle) != std::string::npos) {
                hits.push_back(entry.path().string());
            }
        }
        return hits;
    }

    TxnBlock root_block(uint64_t handle) {
        TxnBlock b{};
        b.handle = handle;
        b.sibling_total = 1;
        return b;
    }

} // namespace

// ────────────────────────────────────────────────────────────────────────────
// 测试替身：Packet 直连叶子 / 壳包 ChStream 叶子
// ────────────────────────────────────────────────────────────────────────────

/// 基础探针（A-1/A-18①）
class CountingUnit : public TlmUnit {
public:
    using TlmUnit::TlmUnit;
};

/// 编译期证明 tick() 非 final（A-1）
struct TickOverrideProbe : TlmUnit {
    using TlmUnit::TlmUnit;
    int tick_calls = 0;
    void tick() override {
        ++tick_calls;
    }
};

/// 形态 B：Packet 直连叶子（严格模式）
class PacketLeafUnit : public TlmUnit {
public:
    using TlmUnit::TlmUnit;

    InboundMode inboundMode() const override {
        return InboundMode::strict;
    }

    int sendRequest(Packet* req) override {
        auto& tracker = TransactionTracker::instance();
        const TxnBlock block =
            tlm_unit::decode_external_request(req, inboundMode(), unitName(), tracker);
        tick(); // 触发 on_tick() 恰好一次
        Packet* resp = PacketPool::get().acquire();
        resp->type = PKT_RESP;
        tlm_unit::encode_external_response(*resp, block);
        response_ = resp;
        last_handle_ = block.handle;
        return 1;
    }

    const Packet* lastResponse() const override {
        return response_;
    }
    uint64_t lastIssuedHandle() const override {
        return last_handle_;
    }

    ~PacketLeafUnit() override {
        if (response_ != nullptr)
            PacketPool::get().release(response_);
    }

private:
    Packet* response_ = nullptr;
    uint64_t last_handle_ = 0;
};

/// 视觉上的 ChStream 叶子（被壳组合；内部不做 adapter 搬运，PoC 直连）
class ShellLeafStub : public ChStreamModuleBase {
public:
    enum class EchoMode { kEcho, kOmit, kWrongHandle, kWrongSibling };

    explicit ShellLeafStub(const std::string& n, EventQueue* eq) : ChStreamModuleBase(n, eq) {
    }

    void set_stream_adapter(cpptlm::StreamAdapterBase*) override {
    }
    void tick() override {
    }

    bundles::CacheRespBundle process(const bundles::CacheReqBundle& req) {
        bundles::CacheRespBundle resp;
        if (echo_mode_ == EchoMode::kEcho || echo_mode_ == EchoMode::kWrongHandle ||
            echo_mode_ == EchoMode::kWrongSibling) {
            tlm_unit::from_block(tlm_unit::to_block(req), resp);
        }
        if (echo_mode_ == EchoMode::kWrongHandle) {
            resp.txn_handle.write(resp.txn_handle.read() + 1);
        } else if (echo_mode_ == EchoMode::kWrongSibling) {
            resp.sibling_index.write(resp.sibling_index.read() + 1);
        }
        resp.data.write(req.data.read());
        resp.is_hit.write(1);
        resp.error_code.write(0);
        resp.first.write(1);
        resp.last.write(1);
        return resp;
    }

    void set_echo_mode(EchoMode mode) {
        echo_mode_ = mode;
    }

private:
    EchoMode echo_mode_ = EchoMode::kEcho;
};

/// 形态 A：壳包 ChStream 叶子（ingress 仅作测试替身，生产白名单 = 0）
class ShellUnit : public TlmUnit {
public:
    using TlmUnit::TlmUnit;

    InboundMode inboundMode() const override {
        return InboundMode::ingress;
    }

    void attach(std::unique_ptr<ShellLeafStub> leaf) {
        leaf_ = leaf.get();
        attachChStreamLeaf(std::move(leaf));
    }

    int sendRequest(Packet* req) override {
        auto& tracker = TransactionTracker::instance();
        const TxnBlock block =
            tlm_unit::decode_external_request(req, inboundMode(), unitName(), tracker);

        bundles::CacheReqBundle req_bundle;
        tlm_unit::encode_shell_request(block, req_bundle, unitName());
        outstanding_.begin(block, unitName());

        tick(); // 触发 on_tick() 恰好一次

        bundles::CacheRespBundle resp_bundle = leaf_->process(req_bundle);
        const TxnBlock out = outstanding_.complete_from_leaf(unitName(), resp_bundle);

        Packet* resp = PacketPool::get().acquire();
        resp->type = PKT_RESP;
        tlm_unit::encode_external_response(*resp, out);
        response_ = resp;
        last_handle_ = out.handle;
        return 1;
    }

    const Packet* lastResponse() const override {
        return response_;
    }
    uint64_t lastIssuedHandle() const override {
        return last_handle_;
    }
    ShellLeafStub* leaf() const {
        return leaf_;
    }

    ~ShellUnit() override {
        if (response_ != nullptr)
            PacketPool::get().release(response_);
    }

private:
    ShellLeafStub* leaf_ = nullptr;
    tlm_unit::ShellOutstanding outstanding_;
    Packet* response_ = nullptr;
    uint64_t last_handle_ = 0;
};

/// A-2：两种叶子共享**同一**断言组
static void run_external_boundary_semantics(TlmUnit& unit, const char* unit_name) {
    auto& tracker = TransactionTracker::instance();
    const std::string expected_name(unit_name);

    Packet* req = PacketPool::get().acquire();
    req->type = PKT_REQ;
    req->payload->set_data_length(64);

    TxnBlock block{};
    block.handle = tracker.allocate_handle();
    block.parent = 0;
    block.sibling_index = 0;
    block.sibling_total = 1;
    block.completion = static_cast<uint8_t>(Completion::NONE);
    block.type_id = g_kernel_payload_type.id;
    block.len = 8;
    tlm_unit::replace_txn_block(*req->payload, block);
    tracker.upsert(block);

    REQUIRE(unit.sendRequest(req) == 1);

    // ① on_tick() 恰好一次
    REQUIRE(unit.onTickCalls() == 1);
    // ② 出向响应恰好 1 个
    REQUIRE(unit.lastResponse() != nullptr);
    // ③ 身份回声（I2/I3）
    const TxnBlock got = tlm_unit::get_txn_block(*unit.lastResponse()->payload);
    REQUIRE(got.handle == block.handle);
    REQUIRE(got.handle == unit.lastIssuedHandle());
    REQUIRE(got.parent == block.parent);
    REQUIRE(got.sibling_index == block.sibling_index);
    // ④ 唯一投影无有损
    REQUIRE(got.type_id == block.type_id);
    REQUIRE(got.len == block.len);
    // 单元名可用于错误消息定位
    REQUIRE(unit.unitName().find(expected_name) != std::string::npos);

    tracker.remove(block.handle);
    PacketPool::get().release(req);
}

// ────────────────────────────────────────────────────────────────────────────
// A-1 / A-18：基类、tick 非 final、零子单元
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-1: TlmUnit 派生关系与 tick 可覆写（编译期证明）", "[tlm_unit]") {
    static_assert(std::is_base_of<SimModule, TlmUnit>::value, "TlmUnit 必须派生 SimModule");
    static_assert(!std::is_base_of<ChStreamModuleBase, TlmUnit>::value,
                  "TlmUnit 不得同时派生 ChStreamModuleBase（非虚菱形）");
    static_assert(!std::is_final<TlmUnit>::value, "TlmUnit 不应是 final");

    EventQueue eq;
    TickOverrideProbe probe("probe", &eq); // 本文件编译通过即证 tick() 非 final
    probe.tick();
    REQUIRE(probe.tick_calls == 1);
}

TEST_CASE("A-18①: 零子单元 ⇒ on_tick 恰好一次", "[tlm_unit]") {
    EventQueue eq;
    CountingUnit unit("u0", &eq);
    for (int i = 0; i < 3; ++i)
        unit.tick();
    REQUIRE(unit.onTickCalls() == 3); // ⛔ 不因空集合早退
}

TEST_CASE("A-18②: 嵌套 tick 递归推进且装配深度上限由 SimModule 守护", "[tlm_unit]") {
    // 装配期深度上限是 SimModule::MAX_DEPTH（instantiate 期守护）；tick() 本身不新增无界递归。
    static_assert(TlmUnit::getMaxDepth() == 8, "装配期深度上限");
    REQUIRE(TlmUnit::getMaxDepth() == 8);

    EventQueue eq;
    CountingUnit root("root", &eq);
    auto* mid = new CountingUnit("mid", &eq);
    auto* leaf = new CountingUnit("leaf", &eq);
    mid->addInternalInstance(leaf);
    root.addInternalInstance(mid);

    root.tick();
    REQUIRE(root.onTickCalls() == 1);
    REQUIRE(mid->onTickCalls() == 1);
    REQUIRE(leaf->onTickCalls() == 1);

    root.tick();
    REQUIRE(root.onTickCalls() == 2);
    REQUIRE(mid->onTickCalls() == 2);
    REQUIRE(leaf->onTickCalls() == 2);
}

// ────────────────────────────────────────────────────────────────────────────
// A-2：两种叶子形态共享同一断言组
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-2: Packet 直连叶子边界语义", "[tlm_unit][codec]") {
    EventQueue eq;
    PacketLeafUnit unit("pkt0", &eq);
    run_external_boundary_semantics(unit, "pkt0");
}

TEST_CASE("A-2: 壳包 ChStream 叶子边界语义", "[tlm_unit][codec]") {
    EventQueue eq;
    ShellUnit unit("sh0", &eq);
    unit.attach(std::make_unique<ShellLeafStub>("leaf0", &eq));
    run_external_boundary_semantics(unit, "sh0");
}

// ────────────────────────────────────────────────────────────────────────────
// A-3：strict 外部跳缺身份 ⇒ fail-loud（首个响应解码即抛）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-3: strict 缺 TxnBlock ⇒ fail-loud（含单元名）", "[tlm_unit][codec]") {
    auto& tracker = TransactionTracker::instance();
    EventQueue eq;
    TlmUnit unit("strict_u", &eq);

    SECTION("响应未携带 TxnBlock") {
        Packet* p = PacketPool::get().acquire();
        p->type = PKT_RESP;
        REQUIRE_THROWS_WITH(tlm_unit::decode_external_response(p, unit.unitName(), tracker),
                            Catch::Matchers::ContainsSubstring("strict_u"));
        // 「首个响应解码即抛」：再次调用仍抛（不缓存失败）
        REQUIRE_THROWS(tlm_unit::decode_external_response(p, unit.unitName(), tracker));
        PacketPool::get().release(p);
    }

    SECTION("handle == 0 视同缺失") {
        Packet* p = PacketPool::get().acquire();
        p->type = PKT_RESP;
        TxnBlock zero{};
        zero.sibling_total = 1;
        tlm_unit::replace_txn_block(*p->payload, zero);
        REQUIRE_THROWS_WITH(tlm_unit::decode_external_response(p, unit.unitName(), tracker),
                            Catch::Matchers::ContainsSubstring("handle == 0"));
        PacketPool::get().release(p);
    }

    SECTION("正向：合法响应不抛") {
        Packet* p = PacketPool::get().acquire();
        p->type = PKT_RESP;
        const uint64_t h = tracker.allocate_handle();
        TxnBlock b = root_block(h);
        b.type_id = g_kernel_payload_type.id;
        tracker.upsert(b);
        tlm_unit::replace_txn_block(*p->payload, b);
        REQUIRE_NOTHROW(tlm_unit::decode_external_response(p, unit.unitName(), tracker));
        tracker.remove(h);
        PacketPool::get().release(p);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// A-4：壳内请求哨兵 txn_handle == 0 ⇒ fail-loud
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-4: 壳内请求哨兵 txn_handle==0 ⇒ fail-loud", "[tlm_unit][codec]") {
    bundles::CacheReqBundle bundle;
    TxnBlock zero{}; // handle 0
    REQUIRE_THROWS_WITH(tlm_unit::encode_shell_request(zero, bundle, "sh"),
                        Catch::Matchers::ContainsSubstring("txn_handle == 0"));

    TxnBlock ok = root_block(7);
    REQUIRE_NOTHROW(tlm_unit::encode_shell_request(ok, bundle, "sh"));
    REQUIRE(bundle.txn_handle.read() == 7);
    REQUIRE(bundle.sibling_total.read() == 1);
}

// ────────────────────────────────────────────────────────────────────────────
// A-5 / A-18③：错误消息模板 + 装配路径
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-5: TlmUnitBoundaryError 消息模板固定", "[tlm_unit]") {
    TlmUnitBoundaryError err("cache.l1", "missing TxnBlock");
    REQUIRE(std::string(err.what()) == "[TlmUnit:cache.l1] missing TxnBlock");
    REQUIRE(err.unitName() == "cache.l1");
}

TEST_CASE("A-5/A-18③: 同名单元的错误取装配路径", "[tlm_unit]") {
    EventQueue eq;
    SimModule p1("p1", &eq);
    SimModule p2("p2", &eq);
    TlmUnit a("dup", &eq);
    TlmUnit b("dup", &eq);
    p1.add_child(&a);
    p2.add_child(&b);

    REQUIRE(a.unitName() == "p1.dup");
    REQUIRE(b.unitName() == "p2.dup");
    REQUIRE(a.unitName() != b.unitName());

    auto& tracker = TransactionTracker::instance();
    Packet* pkt = PacketPool::get().acquire();
    pkt->type = PKT_RESP;
    REQUIRE_THROWS_WITH(tlm_unit::decode_external_response(pkt, a.unitName(), tracker),
                        Catch::Matchers::ContainsSubstring("p1.dup"));
    PacketPool::get().release(pkt);
}

// ────────────────────────────────────────────────────────────────────────────
// A-6：唯一载体
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-6③: TxnBlock 全 0 且是唯一 extension 的载荷", "[tlm_unit]") {
    static_assert(std::is_trivially_copyable<TxnBlock>::value, "TxnBlock 必须 POD");
    static_assert(std::is_base_of<tlm::tlm_extension_base, TxnBlockExt>::value,
                  "TxnBlockExt 必须是 tlm_extension");

    TxnBlock b{};
    REQUIRE(b.handle == 0);
    REQUIRE(b.parent == 0);
    REQUIRE(b.sibling_index == 0);
    REQUIRE(b.sibling_total == 0);
    REQUIRE(b.completion == 0);
    REQUIRE(b.type_id == 0);
    REQUIRE(b.len == 0);
    REQUIRE(b.flags == 0);
}

TEST_CASE("A-6①②: 仓内不存在第二套事务身份载体", "[tlm_unit][guard]") {
    // 名称分段构造，避免本文件自身被 grep 命中
    const std::string txn_id_ext = std::string("Txn") + "Id" + "Ext";
    const std::string proto_meta = std::string("Proto") + "Meta" + "Ext";
    const std::string txn_role = std::string("Txn") + "Role";

    for (const std::string& needle :
         {std::string("class ") + txn_id_ext, std::string("class ") + proto_meta, txn_role}) {
        for (const std::string dir : {"include", "src", "test"}) {
            const auto hits = scan_tree(dir, needle);
            INFO("needle=" << needle << " dir=" << dir);
            for (const auto& h : hits)
                INFO("hit: " << h);
            REQUIRE(hits.empty());
        }
    }

    // `TransactionContextExt` 身份四字段不存在（注释除外）
    const std::string ctx =
        strip_comments(read_repo_file("include/ext/transaction_context_ext.hh"));
    REQUIRE_FALSE(ctx.empty());
    for (const std::string banned :
         {"transaction_id", "parent_id", "fragment_id", "fragment_total"}) {
        INFO("banned=" << banned);
        REQUIRE(ctx.find(banned) == std::string::npos);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// A-7 / A-8：载荷类型注册表
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-7: 注册表幂等 / 异名 / 第 257 个 fail-loud", "[tlm_unit][registry]") {
    auto& reg = payload_type_registry::instance();

    const std::string name_a = "__tlm_unit_reg_alpha";
    const std::string name_b = "__tlm_unit_reg_beta";
    const uint8_t a1 = reg.register_type(name_a);
    const uint8_t a2 = reg.register_type(name_a);
    REQUIRE(a1 == a2); // 幂等
    const uint8_t b = reg.register_type(name_b);
    REQUIRE(b != a1); // 异名不同 id（排除恒返回 0）
    REQUIRE(reg.lookup(name_a).has_value());
    REQUIRE(*reg.lookup(name_a) == a1);
    REQUIRE(*reg.lookup(name_b) == b);
    REQUIRE_FALSE(reg.lookup("__tlm_unit_reg_not_registered").has_value());

    // 定义不在 header（A-7 判据）
    const std::string header = read_repo_file("include/core/payload_type_registry.hh");
    const std::string impl = read_repo_file("src/core/payload_type_registry.cc");
    REQUIRE_FALSE(header.empty());
    REQUIRE_FALSE(impl.empty());
    REQUIRE(header.find("payload_type_registry::register_type") == std::string::npos);
    REQUIRE(impl.find("payload_type_registry::register_type") != std::string::npos);

    // 填满 256 个合法 id ⇒ 第 257 个抛
    int guard = 0;
    while (reg.size() < payload_type_registry::kCapacity && guard < 2000) {
        reg.register_type("__tlm_unit_cap_fill_" + std::to_string(guard));
        ++guard;
    }
    REQUIRE(reg.size() == payload_type_registry::kCapacity);
    REQUIRE_THROWS_AS(reg.register_type("__tlm_unit_cap_overflow"), std::runtime_error);
}

// 另一 TU 的全局注册（A-8）
std::uint8_t tlm_unit_registry_tu_a();
std::uint8_t tlm_unit_registry_tu_b();

TEST_CASE("A-8: 全局注册在 main 前可见（Meyers singleton，无 SIOF）", "[tlm_unit][registry]") {
    auto& reg = payload_type_registry::instance();
    const auto a = reg.lookup("__tlm_unit_tu_a");
    const auto b = reg.lookup("__tlm_unit_tu_b");
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    REQUIRE(*a == tlm_unit_registry_tu_a());
    REQUIRE(*b == tlm_unit_registry_tu_b());
    REQUIRE(tlm_unit_registry_tu_a() != tlm_unit_registry_tu_b());
}

// ────────────────────────────────────────────────────────────────────────────
// A-9：payload_resize 顺序约束（只文档化 + 先 resize 再写）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-9: payload_resize 必须先于写数据", "[tlm_unit][packet]") {
    const std::string src = read_repo_file("include/core/packet.hh");
    REQUIRE_FALSE(src.empty());
    REQUIRE(src.find("必须先于写数据") != std::string::npos);
    REQUIRE(src.find("不保留") != std::string::npos);

    Packet* p = PacketPool::get().acquire();
    p->payload_resize(512); // 增长 ⇒ set_data_length 会清空
    REQUIRE(p->payload->get_data_length() == 512);
    const uint64_t v = 0x1122334455667788ULL;
    std::memcpy(p->payload->get_data_ptr(), &v, sizeof(v));
    uint64_t back = 0;
    std::memcpy(&back, p->payload->get_data_ptr(), sizeof(back));
    REQUIRE(back == v);
    PacketPool::get().release(p);
}

// ────────────────────────────────────────────────────────────────────────────
// A-10：extension 生命周期（不跨 release）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-10: extension 不跨 release 存活；同一 Packet 存活期可读", "[tlm_unit][packet]") {
    Packet* p = PacketPool::get().acquire();
    TxnBlock b = root_block(1234);
    tlm_unit::replace_txn_block(*p->payload, b);
    REQUIRE(tlm_unit::get_txn_block(*p->payload).handle == 1234); // 正向面

    // 重复替换（旧指针由 replace_txn_block delete；ASan 下无泄漏）
    for (uint64_t i = 1235; i < 1240; ++i) {
        b.handle = i;
        tlm_unit::replace_txn_block(*p->payload, b);
        REQUIRE(tlm_unit::get_txn_block(*p->payload).handle == i);
    }

    PacketPool::get().release(p);

    Packet* p2 = PacketPool::get().acquire();
    REQUIRE(tlm_unit::get_txn_block(*p2->payload).handle == 0);
    REQUIRE(p2->payload->get_extension<TxnBlockExt>() == nullptr);
    PacketPool::get().release(p2);
}

// ────────────────────────────────────────────────────────────────────────────
// A-11：clone_for_split
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-11: clone_for_split 深拷贝且 TxnBlock 逐位相等", "[tlm_unit][packet]") {
    Packet* p = PacketPool::get().acquire();
    p->cmd = CMD_READ;
    p->type = PKT_REQ;
    p->stream_id = 9;
    p->src_cycle = 3;
    p->dst_cycle = 5;
    p->hop_count = 2;
    p->priority = 4;
    p->flow_id = 6;
    p->vc_id = 1;
    p->payload->set_address(0x1000);
    p->payload->set_data_length(sizeof(uint64_t));
    const uint64_t data = 0xAABBCCDDEEFF0011ULL;
    std::memcpy(p->payload->get_data_ptr(), &data, sizeof(data));

    TxnBlock b{};
    b.handle = 777;
    b.parent = 700;
    b.sibling_index = 1;
    b.sibling_total = 3;
    b.completion = static_cast<uint8_t>(Completion::REASSEMBLE);
    b.type_id = 3;
    b.len = 8;
    tlm_unit::replace_txn_block(*p->payload, b);

    Packet* clone = p->clone_for_split();
    REQUIRE(clone != nullptr);
    REQUIRE(clone != p);
    REQUIRE(clone->payload != p->payload);
    REQUIRE(clone->cmd == p->cmd);
    REQUIRE(clone->type == p->type);
    REQUIRE(clone->stream_id == p->stream_id);
    REQUIRE(clone->src_cycle == p->src_cycle);
    REQUIRE(clone->dst_cycle == p->dst_cycle);
    REQUIRE(clone->hop_count == p->hop_count);
    REQUIRE(clone->priority == p->priority);
    REQUIRE(clone->flow_id == p->flow_id);
    REQUIRE(clone->vc_id == p->vc_id);
    REQUIRE(clone->payload->get_address() == 0x1000);

    const TxnBlock cloned = tlm_unit::get_txn_block(*clone->payload);
    REQUIRE(cloned.handle == b.handle); // I2：handle 不变
    REQUIRE(cloned.parent == b.parent);
    REQUIRE(cloned.sibling_index == b.sibling_index);
    REQUIRE(cloned.sibling_total == b.sibling_total);
    REQUIRE(cloned.completion == b.completion);
    REQUIRE(cloned.type_id == b.type_id);
    REQUIRE(cloned.len == b.len);

    // 深拷贝：改源 buffer 不影响副本
    const uint64_t other = 0xFFFFFFFFFFFFFFFFULL;
    std::memcpy(p->payload->get_data_ptr(), &other, sizeof(other));
    uint64_t clone_data = 0;
    std::memcpy(&clone_data, clone->payload->get_data_ptr(), sizeof(clone_data));
    REQUIRE(clone_data == data);

    PacketPool::get().release(clone);
    PacketPool::get().release(p);
}

// ────────────────────────────────────────────────────────────────────────────
// A-12 / A-13：范围与冻结守卫（钉基线）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-12: 4 个冻结头零 diff（钉基线，禁 git diff HEAD）", "[tlm_unit][guard]") {
    // ⚠️ 基线 commit 早于 include/tlm → include/tlm_legacy 重命名：git 查询须用基线侧旧路径。
    // 2026-12-24：允许纯路径迁移（内容归一化后相同）—— 语义零变更。
    auto norm_legacy = [](std::string t) {
        auto repl=[&](const std::string& a,const std::string& b){ std::size_t p=0; while((p=t.find(a,p))!=std::string::npos){ t.replace(p,a.size(),b); p+=b.size(); } };
        repl("include/tlm_legacy/","include/tlm/"); repl("include/tlm/","include/tlm_legacy/");
        repl("\"tlm_legacy/","\"tlm/"); repl("\"tlm/","\"tlm_legacy/");
        repl("<tlm_legacy/","<tlm/"); repl("<tlm/","<tlm_legacy/");
        // 2026-12-26(C2):再归一化**`[[deprecated]]` 属性位置**(per `test/frozen_header_norm.hh`)——
        //   「属性位置修正」是**语义零变更**的写法修正,不应算冻结头改动;
        //   ⛔ 只容忍这一种形态差异 ⇒ **其它任何**内容差异(属性文本/类名/签名/实现/注释)仍逐字比较 ⇒ 判别力不降;
        //   ⚠️ 写法形态**回归**的可见性由 `scripts/test/deprecated_attribute_position_check.sh` 兜底(互补)。
        t = cpptlm_test::normalize_deprecated_attr_position(t);
        return t;
    };
    const std::vector<std::pair<std::string, std::string>> frozen = {
        {"include/abi/cpptlm_emulator.h", "include/abi/cpptlm_emulator.h"},
        {"include/tlm_legacy/gpu/pcie_endpoint_tlm.h", "include/tlm/gpu/pcie_endpoint_tlm.h"},
        {"include/tlm_legacy/gpu/pcie_display_device.hh", "include/tlm/gpu/pcie_display_device.hh"},
        {"include/bundles/pcie_bundles_tlm.hh", "include/bundles/pcie_bundles_tlm.hh"},
    };
    std::vector<std::string> base_paths;
    for (const auto& fp : frozen) base_paths.push_back(fp.second);
    const auto changed = git_changed_paths(baseline_commit(), base_paths);
    for (const auto& fp : frozen) {
        INFO("frozen path changed: " << fp.first);
        const bool touched =
            (changed.count(fp.second) > 0) || (changed.count(fp.first) > 0);
        if (!touched) continue;
        const std::string base_content = git_cmd("show " + baseline_commit() + ":" + fp.second);
        const std::string cur_content = read_repo_file(fp.first);
        REQUIRE(norm_legacy(base_content) == norm_legacy(cur_content));
    }
}

TEST_CASE("A-13: 范围纪律（零 diff 与必须有 diff 两面）", "[tlm_unit][guard]") {
    const std::string base = baseline_commit();

    // d7 AC-3：移除 `include/tlm_legacy/pcie/pcie_endpoint_ip.hh`（解冻）；
    // 2026-12-15 覆盖补全（P4 R3 / F-14）：`include/core/event_queue.hh` 也解冻
    // （EventQueue::run delete Event 修 TickEvent 泄漏；替代判据 = V6-R3 用例）。
    // 仍留 4 个冻结头（必须零 diff）。
    const std::vector<std::pair<std::string, std::string>> must_not_change = {
        {"include/abi/cpptlm_emulator.h", "include/abi/cpptlm_emulator.h"},
        {"include/tlm_legacy/gpu/pcie_endpoint_tlm.h", "include/tlm/gpu/pcie_endpoint_tlm.h"},
        {"include/tlm_legacy/gpu/pcie_display_device.hh", "include/tlm/gpu/pcie_display_device.hh"},
        {"include/bundles/pcie_bundles_tlm.hh", "include/bundles/pcie_bundles_tlm.hh"},
    };
    std::vector<std::string> base_paths;
    for (const auto& p : must_not_change) base_paths.push_back(p.second);
    const auto changed = git_changed_paths(base, base_paths);
    auto norm_legacy = [](std::string t) {
        auto repl=[&](const std::string& a,const std::string& b){ std::size_t p=0; while((p=t.find(a,p))!=std::string::npos){ t.replace(p,a.size(),b); p+=b.size(); } };
        repl("include/tlm_legacy/","include/tlm/"); repl("include/tlm/","include/tlm_legacy/");
        repl("\"tlm_legacy/","\"tlm/"); repl("\"tlm/","\"tlm_legacy/");
        repl("<tlm_legacy/","<tlm/"); repl("<tlm/","<tlm_legacy/");
        // 2026-12-26(C2):再归一化**`[[deprecated]]` 属性位置**(per `test/frozen_header_norm.hh`)——
        //   「属性位置修正」是**语义零变更**的写法修正,不应算冻结头改动;
        //   ⛔ 只容忍这一种形态差异 ⇒ **其它任何**内容差异(属性文本/类名/签名/实现/注释)仍逐字比较 ⇒ 判别力不降;
        //   ⚠️ 写法形态**回归**的可见性由 `scripts/test/deprecated_attribute_position_check.sh` 兜底(互补)。
        t = cpptlm_test::normalize_deprecated_attr_position(t);
        return t;
    };
    for (const auto& p : must_not_change) {
        INFO("must not change: " << p.first);
        const bool touched =
            (changed.count(p.second) > 0) || (changed.count(p.first) > 0);
        if (!touched) continue;
        const std::string base_content = git_cmd("show " + base + ":" + p.second);
        const std::string cur_content = read_repo_file(p.first);
        REQUIRE(norm_legacy(base_content) == norm_legacy(cur_content));
    }

    const std::vector<std::string> must_change = {
        "include/ext/transaction_context_ext.hh",
        "include/bundles/cache_bundles_tlm.hh",
        "include/core/packet.hh",
    };
    const auto changed_required = git_changed_paths(base, must_change);
    for (const auto& p : must_change) {
        INFO("must change but did not: " << p);
        REQUIRE(changed_required.count(p) == 1);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// A-14：构建面接线
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-14: 源文件显式列举 + ctest 标签注册", "[tlm_unit][guard]") {
    const std::string src_cmake = read_repo_file("src/CMakeLists.txt");
    const std::string test_cmake = read_repo_file("test/CMakeLists.txt");
    REQUIRE_FALSE(src_cmake.empty());
    REQUIRE_FALSE(test_cmake.empty());
    REQUIRE(src_cmake.find("core/payload_type_registry.cc") != std::string::npos);
    REQUIRE(test_cmake.find("[tlm_unit]") != std::string::npos);
    REQUIRE_FALSE(read_repo_file("src/core/payload_type_registry.cc").empty());
}

// ────────────────────────────────────────────────────────────────────────────
// A-16 / A-17：文档同步 + 回滚面声明
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-16: 文档 P1 标记与 §10 交叉引用", "[tlm_unit][guard]") {
    const std::string arch = read_repo_file("docs/architecture/15-tlm-unit-architecture.md");
    REQUIRE_FALSE(arch.empty());
    const std::regex marker("P1 .*cpptlm-tlm-unit-kernel");
    REQUIRE(std::regex_search(arch, marker));

    const std::string txn_doc = read_repo_file("docs/architecture/02-transaction-architecture.md");
    REQUIRE_FALSE(txn_doc.empty());
    // §10 必须交叉引用 P1 契约层（批次1 81b1c5af 起文案由「Phase 1」同步为「P1」）
    REQUIRE(txn_doc.find("P1 契约层已实施") != std::string::npos);
    REQUIRE(txn_doc.find("TxnBlock") != std::string::npos);
}

TEST_CASE("A-17: 回滚面 = 同一 commit 收口", "[tlm_unit][guard]") {
    INFO("change doc: " << resolve_change_doc("design.md"));
    const std::string design = read_change_doc("design.md");
    REQUIRE_FALSE(design.empty());
    REQUIRE(design.find("同一 commit 收口") != std::string::npos);
    REQUIRE(design.find("TLM_UNIT_BASELINE_COMMIT") != std::string::npos);
}

// ────────────────────────────────────────────────────────────────────────────
// A-19 / A-30：回声校验 + 壳强制覆写 + 单 outstanding
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-19①: 叶子漏写身份 ⇒ 壳覆写后通过", "[tlm_unit][codec]") {
    TxnBlock req{};
    req.handle = 100;
    req.parent = 90;
    req.sibling_index = 1;
    req.sibling_total = 2;

    tlm_unit::ShellOutstanding outstanding;
    outstanding.begin(req, "sh");

    bundles::CacheRespBundle resp{}; // 全 0（叶子漏写）
    const TxnBlock out = outstanding.complete_from_leaf("sh", resp);

    REQUIRE(out.handle == 100);
    REQUIRE(resp.txn_handle.read() == 100);
    REQUIRE(resp.parent_handle.read() == 90);
    REQUIRE(resp.sibling_index.read() == 1);
    REQUIRE(resp.sibling_total.read() == 2);
}

TEST_CASE("A-19②: 叶子写了不同的非 0 handle ⇒ fail-loud", "[tlm_unit][codec]") {
    TxnBlock req{};
    req.handle = 100;
    req.sibling_total = 1;

    tlm_unit::ShellOutstanding outstanding;
    outstanding.begin(req, "sh");

    bundles::CacheRespBundle resp{};
    resp.txn_handle.write(999);
    resp.sibling_total.write(1);

    REQUIRE_THROWS_WITH(outstanding.complete_from_leaf("sh", resp),
                        Catch::Matchers::ContainsSubstring("expected=100"));
    REQUIRE_THROWS_WITH(outstanding.complete_from_leaf("sh", resp),
                        Catch::Matchers::ContainsSubstring("actual=999"));
}

TEST_CASE("A-19③: 相同 handle 但 sibling_index 不同 ⇒ fail-loud", "[tlm_unit][codec]") {
    TxnBlock req{};
    req.handle = 100;
    req.sibling_index = 1;
    req.sibling_total = 2;

    tlm_unit::ShellOutstanding outstanding;
    outstanding.begin(req, "sh");

    bundles::CacheRespBundle resp{};
    tlm_unit::from_block(req, resp);
    resp.sibling_index.write(0); // 错配

    REQUIRE_THROWS_WITH(outstanding.complete_from_leaf("sh", resp),
                        Catch::Matchers::ContainsSubstring("sibling_index"));
}

TEST_CASE("A-30: 单 outstanding —— 第二笔在途 ⇒ fail-loud", "[tlm_unit][codec]") {
    TxnBlock req{};
    req.handle = 100;
    req.sibling_total = 1;

    tlm_unit::ShellOutstanding outstanding;
    outstanding.begin(req, "sh");
    REQUIRE_THROWS_WITH(outstanding.begin(req, "sh"),
                        Catch::Matchers::ContainsSubstring("单 outstanding"));
}

TEST_CASE("A-19/A-30: 无在途请求时收到响应 ⇒ fail-loud", "[tlm_unit][codec]") {
    tlm_unit::ShellOutstanding outstanding;
    bundles::CacheRespBundle resp{};
    REQUIRE_THROWS_WITH(outstanding.complete_from_leaf("sh", resp),
                        Catch::Matchers::ContainsSubstring("无在途请求"));
}

// ────────────────────────────────────────────────────────────────────────────
// A-20：三态水位（正向迟到 + 负向孤儿）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-20: 合法迟到响应不 fail-loud；凭空大 handle ⇒ 孤儿 fail-loud", "[tlm_unit][codec]") {
    auto& tracker = TransactionTracker::instance();
    EventQueue eq;
    TlmUnit unit("water_u", &eq);

    // ① 已完成/过期（不在账本但 handle < next_issued）⇒ 合法迟到
    const uint64_t h = tracker.allocate_handle();
    TxnBlock b = root_block(h);
    b.type_id = g_kernel_payload_type.id;
    tracker.upsert(b);
    REQUIRE(tlm_unit::classify_handle(tracker, h) == tlm_unit::HandleState::InLedger);
    tracker.remove(h);
    REQUIRE(tlm_unit::classify_handle(tracker, h) == tlm_unit::HandleState::Late);

    Packet* late = PacketPool::get().acquire();
    late->type = PKT_RESP;
    tlm_unit::replace_txn_block(*late->payload, b);
    REQUIRE_NOTHROW(tlm_unit::decode_external_response(late, unit.unitName(), tracker));
    PacketPool::get().release(late);

    // ② 未知（handle >= next_issued 且不在账本）⇒ 孤儿
    const uint64_t unknown = tracker.next_issued() + 1000;
    TxnBlock orphan = root_block(unknown);
    orphan.type_id = g_kernel_payload_type.id;
    REQUIRE(tlm_unit::classify_handle(tracker, unknown) == tlm_unit::HandleState::Unknown);

    Packet* bad = PacketPool::get().acquire();
    bad->type = PKT_RESP;
    tlm_unit::replace_txn_block(*bad->payload, orphan);
    REQUIRE_THROWS_WITH(tlm_unit::decode_external_response(bad, unit.unitName(), tracker),
                        Catch::Matchers::ContainsSubstring("孤儿"));
    PacketPool::get().release(bad);

    // ③ 在账本内且未完成 ⇒ 正常处理
    const uint64_t h2 = tracker.allocate_handle();
    TxnBlock b2 = root_block(h2);
    b2.type_id = g_kernel_payload_type.id;
    tracker.upsert(b2);
    REQUIRE(tlm_unit::classify_handle(tracker, h2) == tlm_unit::HandleState::InLedger);
    tracker.remove(h2);
}

// ────────────────────────────────────────────────────────────────────────────
// A-21：非法值 / 零值矩阵
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-21: 非法值逐一 fail-loud，合法对应值不抛", "[tlm_unit]") {
    const std::string unit = "matrix_u";
    auto legal = [&](TxnBlock b) { REQUIRE_NOTHROW(tlm_unit::validate_block(b, unit)); };
    auto illegal = [&](TxnBlock b) {
        REQUIRE_THROWS_AS(tlm_unit::validate_block(b, unit), TlmUnitBoundaryError);
    };

    TxnBlock base{};
    base.handle = 1;
    base.sibling_total = 1;

    // 合法基线
    legal(base);

    // ③ completion 越界
    {
        TxnBlock b = base;
        b.completion = 3;
        illegal(b);
    }
    // ④ NONE + sibling_total > 1
    {
        TxnBlock b = base;
        b.completion = static_cast<uint8_t>(Completion::NONE);
        b.sibling_total = 2;
        b.sibling_index = 0;
        illegal(b);
    }
    // ⑤ sibling_total == 0
    {
        TxnBlock b = base;
        b.sibling_total = 0;
        illegal(b);
    }
    // ⑥ sibling_index >= sibling_total
    {
        TxnBlock b = base;
        b.sibling_total = 2;
        b.sibling_index = 2;
        illegal(b);
    }
    // ⑦ REASSEMBLE + sibling_total < 2
    {
        TxnBlock b = base;
        b.completion = static_cast<uint8_t>(Completion::REASSEMBLE);
        b.sibling_total = 1;
        illegal(b);
    }
    // ⑧ flags != 0
    {
        TxnBlock b = base;
        b.flags = 1;
        illegal(b);
    }
    // ⑨ sibling_total > 64
    {
        TxnBlock b = base;
        b.completion = static_cast<uint8_t>(Completion::AGGREGATE);
        b.sibling_total = 65;
        b.sibling_index = 0;
        illegal(b);
    }
    // 合法 REASSEMBLE / AGGREGATE
    {
        TxnBlock b = base;
        b.completion = static_cast<uint8_t>(Completion::REASSEMBLE);
        b.sibling_total = 2;
        b.sibling_index = 0;
        legal(b);
        b.sibling_index = 1;
        legal(b);
    }
    {
        TxnBlock b = base;
        b.completion = static_cast<uint8_t>(Completion::AGGREGATE);
        b.sibling_total = 1;
        legal(b);
    }

    // ① type_id > 255 / ② len > 65535（容量边界，入口转换处检查）
    REQUIRE_NOTHROW(tlm_unit::validate_type_id(255, unit));
    REQUIRE_THROWS_AS(tlm_unit::validate_type_id(256, unit), TlmUnitBoundaryError);
    REQUIRE_NOTHROW(tlm_unit::validate_payload_len(65535, unit));
    REQUIRE_THROWS_AS(tlm_unit::validate_payload_len(65536, unit), TlmUnitBoundaryError);

    // 零值语义：TxnBlock{} 全 0；handle==0 在边界视同缺失（A-3）
    TxnBlock zero{};
    REQUIRE(zero.handle == 0);
    REQUIRE(zero.sibling_total == 0);
    EventQueue eq;
    TlmUnit u("zero_u", &eq);
    Packet* p = PacketPool::get().acquire();
    tlm_unit::replace_txn_block(*p->payload, zero);
    REQUIRE_THROWS_AS(tlm_unit::decode_external_request(p, InboundMode::strict, u.unitName(),
                                                        TransactionTracker::instance()),
                      TlmUnitBoundaryError);
    PacketPool::get().release(p);
}

// ────────────────────────────────────────────────────────────────────────────
// A-22：旧载体退役
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-22①②: TransactionContextExt / TransactionInfo 身份字段退役", "[tlm_unit][guard]") {
    const std::string ctx =
        strip_comments(read_repo_file("include/ext/transaction_context_ext.hh"));
    REQUIRE_FALSE(ctx.empty());
    for (const std::string banned :
         {"transaction_id", "parent_id", "fragment_id", "fragment_total"}) {
        INFO("banned=" << banned);
        REQUIRE(ctx.find(banned) == std::string::npos);
    }

    const std::string sim = strip_comments(read_repo_file("include/core/sim_object.hh"));
    REQUIRE_FALSE(sim.empty());
    const std::size_t pos = sim.find("struct TransactionInfo");
    REQUIRE(pos != std::string::npos);
    const std::size_t end = sim.find("};", pos);
    REQUIRE(end != std::string::npos);
    const std::string info = sim.substr(pos, end - pos);
    for (const std::string banned :
         {"transaction_id", "parent_id", "fragment_id", "fragment_total"}) {
        INFO("TransactionInfo banned=" << banned);
        REQUIRE(info.find(banned) == std::string::npos);
    }
}

TEST_CASE("A-22③④⑤: Packet helper 改指向 TxnBlock 且无静默回退", "[tlm_unit][packet]") {
    const std::string packet = strip_comments(read_repo_file("include/core/packet.hh"));
    REQUIRE_FALSE(packet.empty());
    REQUIRE(packet.find("return stream_id") == std::string::npos);
    REQUIRE(packet.find("create_transaction_context") == std::string::npos);

    Packet* p = PacketPool::get().acquire();
    p->stream_id = 42;
    REQUIRE(p->get_transaction_id() == 0); // 不回退 stream_id
    REQUIRE(p->get_group_key() == 0);

    p->set_transaction_id(7);
    REQUIRE(p->get_transaction_id() == 7);
    REQUIRE(get_transaction_context(p->payload) == nullptr); // 不自动建旧 extension

    p->set_fragment_info(1, 4);
    REQUIRE(p->is_fragmented());
    REQUIRE(p->get_group_key() == 7); // 根 ⇒ 自身 handle
    REQUIRE(p->get_parent_id() == 0);
    p->stream_id = 99;
    REQUIRE(p->get_transaction_id() == 7); // stream_id 不再承载身份
    PacketPool::get().release(p);
}

TEST_CASE("A-22: ingress 白名单条目数为 0（只减不增）", "[tlm_unit][guard]") {
    REQUIRE(tlm_unit::kIngressWhitelistEntries == 0);
    INFO("change doc: " << resolve_change_doc("design.md"));
    const std::string design = read_change_doc("design.md");
    REQUIRE_FALSE(design.empty());
    REQUIRE(design.find("N = 0") != std::string::npos);
    REQUIRE(design.find("只减不增") != std::string::npos);
}

// ────────────────────────────────────────────────────────────────────────────
// A-23：唯一投影 + 映射表（Cache* 族）
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-23①: Cache*Bundle 身份字段存在且宽度正确", "[tlm_unit][bundle]") {
    using Req = bundles::CacheReqBundle;
    using Resp = bundles::CacheRespBundle;
    auto width = [](auto&& v) { return std::remove_reference_t<decltype(v)>::width; };
    Req r{};
    Resp s{};
    REQUIRE(width(r.txn_handle) == 64);
    REQUIRE(width(r.parent_handle) == 64);
    REQUIRE(width(r.sibling_index) == 8);
    REQUIRE(width(r.sibling_total) == 8);
    REQUIRE(width(r.completion) == 8);
    REQUIRE(width(r.type_id) == 8);
    REQUIRE(width(r.payload_len) == 16);
    REQUIRE(width(r.flags) == 8);
    REQUIRE(width(s.txn_handle) == 64);
    REQUIRE(width(s.parent_handle) == 64);
    REQUIRE(width(s.sibling_index) == 8);
    REQUIRE(width(s.sibling_total) == 8);
    REQUIRE(width(s.completion) == 8);
    REQUIRE(width(s.type_id) == 8);
    REQUIRE(width(s.payload_len) == 16);
    REQUIRE(width(s.flags) == 8);
}

TEST_CASE("A-23②③: Cache 族无事务级 fragment 字段，拍语义保留", "[tlm_unit][bundle]") {
    const std::string header =
        strip_comments(read_repo_file("include/bundles/cache_bundles_tlm.hh"));
    REQUIRE_FALSE(header.empty());
    for (const std::string banned : {"parent_id", "fragment_id", "fragment_total"}) {
        INFO("banned=" << banned);
        REQUIRE(header.find(banned) == std::string::npos);
    }
    // V-16 追加：Cache* 族不得存在旧 64-bit transaction_id
    REQUIRE(header.find("transaction_id") == std::string::npos);

    // 拍语义保留
    bundles::CacheRespBundle resp{};
    resp.first.write(1);
    resp.last.write(0);
    REQUIRE(resp.first.read());
    REQUIRE_FALSE(resp.last.read());
}

TEST_CASE("A-23④: to_block/from_block 双向往返 + 宽度截断检查", "[tlm_unit][bundle]") {
    bundles::CacheReqBundle r{};
    r.txn_handle.write(0x1122334455667788ULL);
    r.parent_handle.write(0x8877665544332211ULL);
    r.sibling_index.write(3);
    r.sibling_total.write(9);
    r.completion.write(2);
    r.type_id.write(200);
    r.payload_len.write(0x1234);
    r.flags.write(0);

    const TxnBlock b = tlm_unit::to_block(r);
    REQUIRE(b.handle == 0x1122334455667788ULL);
    REQUIRE(b.parent == 0x8877665544332211ULL);
    REQUIRE(b.sibling_index == 3);
    REQUIRE(b.sibling_total == 9);
    REQUIRE(b.completion == 2);
    REQUIRE(b.type_id == 200);
    REQUIRE(b.len == 0x1234);
    REQUIRE(b.flags == 0);

    bundles::CacheReqBundle r2{};
    tlm_unit::from_block(b, r2);
    REQUIRE(r2.txn_handle.read() == 0x1122334455667788ULL);
    REQUIRE(r2.parent_handle.read() == 0x8877665544332211ULL);
    REQUIRE(r2.sibling_index.read() == 3);
    REQUIRE(r2.sibling_total.read() == 9);
    REQUIRE(r2.completion.read() == 2);
    REQUIRE(r2.type_id.read() == 200);
    REQUIRE(r2.payload_len.read() == 0x1234);
    REQUIRE(r2.flags.read() == 0);

    // 宽度截断 ⇒ 显式抛，不静默丢失
    bundles::CacheReqBundle bad{};
    bad.sibling_index.write(0x1FF); // ch_uint<8> 存储不裁剪
    REQUIRE_THROWS_AS(tlm_unit::to_block(bad), std::runtime_error);
    bad.sibling_index.write(0);
    bad.payload_len.write(0x10000);
    REQUIRE_THROWS_AS(tlm_unit::to_block(bad), std::runtime_error);
}

// ────────────────────────────────────────────────────────────────────────────
// A-24：全局 handle 语义
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-24: handle 严格单调 / 不复用 / reset 二选一 / 上界", "[tlm_unit][tracker]") {
    auto& tracker = TransactionTracker::instance();

    // 相对判据：不做「首值 = 1」假设
    const uint64_t a = tracker.allocate_handle();
    const uint64_t b = tracker.allocate_handle();
    const uint64_t c = tracker.allocate_handle();
    REQUIRE(a != 0);
    REQUIRE(a < b);
    REQUIRE(b < c);

    // ② 同一 epoch 内不复用：完成并删除后再次分配 ⇒ 仍严格递增
    {
        TxnBlock b1 = root_block(b);
        tracker.upsert(b1);
        tracker.remove(b);
        const uint64_t next = tracker.allocate_handle();
        REQUIRE(next > c);
    }

#ifdef CPPTLM_TESTING
    tracker.clear_for_testing();
#endif

    // ③ 方案 (a)：账本空 ⇒ 允许；账本非空 ⇒ fail-loud
    REQUIRE_NOTHROW(tracker.reset_for_testing_or_fail());
    const uint64_t h = tracker.allocate_handle();
    REQUIRE(h > c); // 清账本不重置计数器 ⇒ 不复用
    TxnBlock block = root_block(h);
    tracker.upsert(block);
    REQUIRE_THROWS_AS(tracker.reset_for_testing_or_fail(), std::runtime_error);
#ifdef CPPTLM_TESTING
    tracker.clear_for_testing();
#endif

    // ④ 上界 < 2^62，触顶 fail-loud，不回绕
    REQUIRE(TransactionTracker::kMaxHandle < (1ULL << 62));
    const uint64_t saved = tracker.next_issued();
    tracker.set_next_handle_for_testing(TransactionTracker::kMaxHandle);
    REQUIRE_THROWS_AS(tracker.allocate_handle(), std::runtime_error);
    tracker.set_next_handle_for_testing(saved);
    const uint64_t resumed = tracker.allocate_handle();
    REQUIRE(resumed >= saved);
    REQUIRE(resumed < (1ULL << 62));
}

// ────────────────────────────────────────────────────────────────────────────
// A-25：无裸 payload 指针
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-25: TxnRecord 不持有裸 payload 指针（跨 release 无 UAF）", "[tlm_unit][tracker]") {
    const std::string tracker_src = read_repo_file("include/framework/transaction_tracker.hh");
    REQUIRE_FALSE(tracker_src.empty());
    // 模式分段构造，避免本测试文件自身被误命中
    const std::string pattern = std::string("tlm_generic_payload") + "*";
    REQUIRE(tracker_src.find(pattern) == std::string::npos);

    auto& tracker = TransactionTracker::instance();
    const uint64_t h = tracker.allocate_handle();
    TxnBlock block = root_block(h);
    tracker.upsert(block);

    Packet* p = PacketPool::get().acquire();
    PacketPool::get().release(p); // 账本条目与 Packet 生命周期无关

    REQUIRE(tracker.record(h).has_value());
    REQUIRE(tracker.record(h)->id.handle == h);
    tracker.remove(h);
}

// ────────────────────────────────────────────────────────────────────────────
// A-26：发送失败 fail-loud
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-26: send 失败 ⇒ fail-loud；正常发送不抛", "[tlm_unit][codec]") {
    bundles::CacheRespBundle bundle(1, 0, 1);
    uint8_t tiny[1] = {0};
    REQUIRE_FALSE(bundles::serialize_bundle(bundle, tiny, sizeof(tiny)));
    REQUIRE_THROWS_WITH(tlm_unit::check_send_result(false, "sh"),
                        Catch::Matchers::ContainsSubstring("send 失败"));
    REQUIRE_NOTHROW(tlm_unit::check_send_result(true, "sh"));
}

// ────────────────────────────────────────────────────────────────────────────
// A-27：并发安全
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-27: 多线程并发分配 handle 无重复且账本一致", "[tlm_unit][tracker]") {
    auto& tracker = TransactionTracker::instance();
#ifdef CPPTLM_TESTING
    tracker.clear_for_testing();
#endif

    constexpr int kThreads = 8;
    constexpr int kPerThread = 50;
    std::mutex mu;
    std::vector<uint64_t> handles;
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < kPerThread; ++i) {
                const uint64_t h = tracker.allocate_handle();
                TxnBlock block = root_block(h);
                tracker.upsert(block);
                std::lock_guard<std::mutex> lock(mu);
                handles.push_back(h);
            }
        });
    }
    for (auto& th : threads)
        th.join();

    REQUIRE(handles.size() == static_cast<std::size_t>(kThreads * kPerThread));
    std::set<uint64_t> unique(handles.begin(), handles.end());
    REQUIRE(unique.size() == handles.size());
    for (uint64_t h : handles)
        REQUIRE(tracker.contains(h));
    for (uint64_t h : handles)
        tracker.remove(h);
}

// ────────────────────────────────────────────────────────────────────────────
// A-28：CEP 命名空间共存
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-28: 全局 handle 空间避开 CEP 预留段", "[tlm_unit][tracker]") {
    constexpr uint64_t kCepEvictTxnBase = 1ULL << 62; // 与 CEP 常量同口径
    REQUIRE(TransactionTracker::kMaxHandle < kCepEvictTxnBase);
    const uint64_t h = TransactionTracker::instance().allocate_handle();
    REQUIRE(h < kCepEvictTxnBase);
    TransactionTracker::instance().remove(h);
}

// ────────────────────────────────────────────────────────────────────────────
// A-29：窄字段豁免
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-29: 非 Cache 族不得出现 txn_handle/parent_handle", "[tlm_unit][guard]") {
    // d7 / P1 gap：补齐 NoCFlitBundle / CohIfBundle 两族枚举（ADR-X.20 V-24 类型名枚举）
    const std::vector<std::string> narrow_bundles = {
        "include/bundles/cr_bundles_tlm.hh",
        "include/bundles/dma_bundles_tlm.hh",
        "include/bundles/pcie_bundles_tlm.hh",
        "include/bundles/pcie_dllp_bundles_tlm.hh",
        "include/bundles/dgpu_bundles_tlm.hh",
        "include/bundles/noc_bundles_tlm.hh",
        "include/bundles/cep_coherence_bundles_tlm.hh",
    };
    for (const auto& rel : narrow_bundles) {
        const std::string text = strip_comments(read_repo_file(rel));
        INFO("bundle=" << rel);
        REQUIRE_FALSE(text.empty());
        REQUIRE(text.find("txn_handle") == std::string::npos);
        REQUIRE(text.find("parent_handle") == std::string::npos);
    }

    // 实际截断点：不得新增一次 handle 传递
    const std::vector<std::string> truncation_points = {
        "include/tlm_legacy/vram_noc_adapter.hh",       "include/tlm_legacy/gpu/sdma_noc_adapter.hh",
        "src/tlm/pcie/pcie_requester_engine.cc", "src/tlm/pcie/pcie_completer_engine.cc",
        "src/bundles/pcie_tlp_wire_bundle.cc",
    };
    for (const auto& rel : truncation_points) {
        const std::string text = strip_comments(read_repo_file(rel));
        INFO("truncation point=" << rel);
        REQUIRE_FALSE(text.empty());
        REQUIRE(text.find("txn_handle") == std::string::npos);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// A-31：单写者
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-31: 非定义 DSO 分配 handle ⇒ fail-loud", "[tlm_unit][tracker]") {
    auto& tracker = TransactionTracker::instance();

    // ① 定义 DSO 内正常
    REQUIRE_NOTHROW(tracker.allocate_handle());

    // ② 伪造「别的 DSO」⇒ 拒绝分配（可注入钩子，非 dlopen）
    tracker.set_owner_tag_for_testing(reinterpret_cast<const void*>(0xdead));
    REQUIRE_THROWS_WITH(tracker.allocate_handle(), Catch::Matchers::ContainsSubstring("跨 DSO"));

    // 恢复本 DSO
    tracker.set_owner_tag_for_testing(nullptr);
    REQUIRE_NOTHROW(tracker.allocate_handle());
}

// ────────────────────────────────────────────────────────────────────────────
// A-6④ / A-31③（critic 第 1 轮 BLOCKER 回归）：子事务 id 不走第二分配器
//
// 历史 BLOCKER：Legacy 基类曾用局部 static 计数器签发子事务 id，并写进
// `TxnBlock.handle`（ADR-X.20 唯一投影）⇒ 两个 id 空间被**静默合并**
// （ADR-X.20 关联章明文禁止）。A2 已删该类与局部计数器；现行子事务身份
// 唯一走 `TransactionTracker` 全局 handle。
// 危害：① 合法子事务被 `decode_external_response` 误判为孤儿（fail-loud 误杀）；
//      ② `upsert` 抬高 `next_issued_` ⇒ A-20 三态水位对低段 handle 退化为恒真；
//      ③ tracker 计数涨到 20000 后与旧 B 空间撞号 ⇒ 重复 upsert **静默覆盖**他人账本条目。
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-6④: 子事务 id 不经第二分配器（无 B 空间计数器）", "[tlm_unit][guard]") {
    // ① A2：Legacy 基类头已删除（拼接串避免本断言自身命中源码 grep）
    const std::string legacy_header =
        std::string("include/core/") + std::string("tlm_module") + ".hh";
    REQUIRE_FALSE(
        std::filesystem::exists(std::filesystem::path(CPPTLM_SOURCE_DIR) / legacy_header));

    // ② 全树无旧局部计数器（用拼接串避免本测试自身命中）
    const std::string sub_tid = std::string("g_sub_") + "tid";
    for (const char* dir : {"include", "src", "test"}) {
        const auto hits = scan_tree(dir, sub_tid);
        INFO("dir=" << dir);
        for (const auto& h : hits)
            INFO("hit: " << h);
        REQUIRE(hits.empty());
    }

    // ③ 仓内无第二套 handle 分配器：全树扫描 `allocate_handle` 的定义点唯一
    const auto alloc_defs = scan_tree("include", "uint64_t allocate_handle()");
    REQUIRE(alloc_defs.size() == 1);
}

TEST_CASE("A-31③: 子事务 handle 可被账本识别（非孤儿）", "[tlm_unit][tracker]") {
    auto& tracker = TransactionTracker::instance();

    // 父事务：走唯一真源分配 + 登记（⇒ 在账本内，split/link 才生效）
    const uint64_t parent_handle = tracker.create_transaction("cpu", "READ");
    REQUIRE(tracker.contains(parent_handle));

    Packet* parent = PacketPool::get().acquire();
    parent->set_transaction_id(parent_handle);
    Packet* child = PacketPool::get().acquire();

    const uint64_t issued_before = tracker.next_issued();
    const auto kids =
        tracker.split_transaction(parent_handle, 1, static_cast<uint8_t>(Completion::AGGREGATE));
    REQUIRE(kids.size() == 1);
    const uint64_t child_handle = kids[0];
    const auto child_rec = tracker.record(child_handle);
    REQUIRE(child_rec.has_value());
    tlm_unit::TxnBlock child_block = child_rec->id;
    child_block.type_id = g_kernel_payload_type.id; // M4: 边界解码需已注册 payload_type
    tlm_unit::replace_txn_block(*child->payload, child_block);

    // ① 子事务 handle ≠ 0，且**在账本内** ⇒ `classify_handle` 判 InLedger 而非 Unknown
    REQUIRE(child_handle != 0);
    REQUIRE(tracker.contains(child_handle));
    REQUIRE(tlm_unit::classify_handle(tracker, child_handle) == tlm_unit::HandleState::InLedger);

    // ①b 反例（BLOCKER 危害②：水位污染）：子事务 id 必须来自 tracker 计数器 ⇒
    //      水位只推进 1；若改回旧 B 空间计数器，upsert 会把
    //      `next_issued_` 抬到 ≥20001 ⇒ A-20 三态判别对低段 handle 退化为恒真。
    REQUIRE(tracker.next_issued() <= issued_before + 2);

    // ② 父子关联成立（投影的 parent 指向父句柄）
    const tlm_unit::TxnBlock child_block_pkt = tlm_unit::get_txn_block(*child->payload);
    REQUIRE(child_block_pkt.handle == child_handle);
    REQUIRE(child_block_pkt.parent == parent_handle);
    REQUIRE(tracker.get_children(parent_handle).size() == 1);

    // ③ 该子事务响应经边界解码**不被误判为孤儿**（BLOCKER 危害 ① 的可证伪回归）
    Packet* resp = PacketPool::get().acquire();
    // ⚠️ ADR-X.18 D2：响应解码入口要求 `PKT_RESP`；包池复用的包默认 `PKT_REQ`
    //    （`Packet::reset()`）⇒ 此处**手工打标**（与本文件既有 8 处打标同口径）。
    resp->type = PKT_RESP;
    tlm_unit::replace_txn_block(*resp->payload, child_block);
    REQUIRE_NOTHROW(tlm_unit::decode_external_response(resp, "sub_txn_host", tracker));

    tracker.remove(child_handle);
    tracker.remove(parent_handle);
    PacketPool::get().release(resp);
    PacketPool::get().release(child);
    PacketPool::get().release(parent);
}

TEST_CASE("A-31③: 越过 20000 边界的 handle 仍唯一且在账本内（无孤儿陷阱）", "[tlm_unit][tracker]") {
    auto& tracker = TransactionTracker::instance();

    // 造出「handle 恰好等于旧 B 空间起点」的撞号条件
    tracker.set_next_handle_for_testing(20000);
    const uint64_t boundary = tracker.allocate_handle();
    REQUIRE(boundary == 20000);

    // 登记（子事务路径的实际行为：allocate → upsert）
    tlm_unit::TxnBlock first{};
    first.handle = boundary;
    first.sibling_total = 1;
    first.type_id = 7;
    tracker.upsert(first);

    // ① 边界 handle **在账本内** ⇒ 判 InLedger 而非 Unknown。
    //    ⚠️ 旧实现下这个 id 来自旧局部计数器（从不入账本）⇒ 20000 ≥ next_issued_
    //    且不在账本 ⇒ 被 `decode_external_response` 误判**孤儿**（合法子事务被 fail-loud 误杀）。
    REQUIRE(tracker.contains(boundary));
    REQUIRE(tlm_unit::classify_handle(tracker, boundary) == tlm_unit::HandleState::InLedger);

    // ② 越过边界后 handle 仍严格单调、互不相同 ⇒ 无第二个分配器撞号
    const uint64_t next = tracker.allocate_handle();
    REQUIRE(next == boundary + 1);

    // ③ 两个条目各自独立存在，无静默覆盖（账本条目数 +1）
    tlm_unit::TxnBlock second{};
    second.handle = next;
    second.sibling_total = 1;
    second.type_id = 9;
    tracker.upsert(second);

    const auto rec_boundary = tracker.record(boundary);
    const auto rec_next = tracker.record(next);
    REQUIRE(rec_boundary.has_value());
    REQUIRE(rec_next.has_value());
    REQUIRE(rec_boundary->id.handle == boundary);
    REQUIRE(rec_boundary->id.type_id == 7);
    REQUIRE(rec_next->id.type_id == 9);

    tracker.remove(boundary);
    tracker.remove(next);
}

TEST_CASE("A-31③: 子事务与 tracker 分配不撞号（第二分配器消失的判别力）", "[tlm_unit][tracker]") {
    auto& tracker = TransactionTracker::instance();

    // ⚠️ 撞号条件：tracker 的下一个 handle **恰好**落在旧 B 空间起点 20000。
    //    旧实现下旧局部计数器也从 20000 起发号 ⇒ 子事务与 tracker 分配拿到
    //    **同一个 handle** ⇒ 两个事务共用一条账本条目 ⇒ 后者 upsert 静默覆盖前者
    //    （`transaction_tracker.hh` 的同 key 刷新分支）= intent 要消灭的「静默错链」。
    tracker.set_next_handle_for_testing(20000);

    const uint64_t parent_handle = tracker.create_transaction("cpu", "READ");
    const auto kids =
        tracker.split_transaction(parent_handle, 1, static_cast<uint8_t>(Completion::AGGREGATE));
    const uint64_t child_handle = kids[0];
    const uint64_t tracker_handle = tracker.allocate_handle();

    // ① 两者必须不同 ⇒ 只有一个分配器
    REQUIRE(child_handle != tracker_handle);

    // ② 两笔事务的账本条目各自独立（未互相覆盖）
    const auto child_rec = tracker.record(child_handle);
    REQUIRE(child_rec.has_value());
    tlm_unit::TxnBlock child_block = child_rec->id;
    child_block.type_id = 5;
    tracker.upsert(child_block);

    tlm_unit::TxnBlock tracker_block{};
    tracker_block.handle = tracker_handle;
    tracker_block.sibling_total = 1;
    tracker_block.type_id = 6;
    tracker.upsert(tracker_block);

    const auto rec_child = tracker.record(child_handle);
    const auto rec_tracker = tracker.record(tracker_handle);
    REQUIRE(rec_child.has_value());
    REQUIRE(rec_tracker.has_value());
    REQUIRE(rec_child->id.type_id == 5);
    REQUIRE(rec_tracker->id.type_id == 6);

    tracker.remove(child_handle);
    tracker.remove(tracker_handle);
    tracker.remove(parent_handle);
}

// ───────────────────────────────────────────────────────────────────────────
// M5-AC9：`is_transaction_type` / `type_name` 下沉到 `core/packet.hh` 后语义不变
//   （下沉动机：TlmUnit 端口边界校验要复用，而端口头不得引 codec —— 见 design §2.5）
// ───────────────────────────────────────────────────────────────────────────
TEST_CASE("M5-AC9: type 判定与可读名的语义（定义在 packet.hh，全局命名空间）",
          "[tlm_unit][codec][payload-type]") {
    REQUIRE(is_transaction_type(PKT_REQ));
    REQUIRE(is_transaction_type(PKT_RESP));
    REQUIRE_FALSE(is_transaction_type(PKT_CREDIT_RETURN));
    REQUIRE_FALSE(is_transaction_type(PKT_STREAM_DATA));

    REQUIRE(std::string(type_name(PKT_REQ)) == "PKT_REQ");
    REQUIRE(std::string(type_name(PKT_RESP)) == "PKT_RESP");
    REQUIRE(std::string(type_name(PKT_STREAM_DATA)) == "PKT_STREAM_DATA");
    REQUIRE(std::string(type_name(PKT_CREDIT_RETURN)) == "PKT_CREDIT_RETURN");
}

// ───────────────────────────────────────────────────────────────────────────
// d7（cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip）替代判据与守卫带牙
//   ① 冻结/守卫路径存在 + 已跟踪 + baseline != HEAD（AC-1）
//   ② PcieEndpointIP 声明面（成员函数签名 + override）与基线一致（AC-4④）
//   ③ Bundle 字段宽度清单快照 + TLP golden 字节流载体存在（AC-4①）
//   ④ 负控：可观测声明面/字段布局改动可被替代判据捕获（AC-5）
// ───────────────────────────────────────────────────────────────────────────

namespace {

    std::string normalize_ws(const std::string& s) {
        std::string out;
        bool pending_space = false;
        for (char c : s) {
            const bool ws = (c == ' ' || c == '\n' || c == '\r' || c == '\t');
            if (ws) {
                pending_space = !out.empty();
                continue;
            }
            if (pending_space) {
                out.push_back(' ');
                pending_space = false;
            }
            out.push_back(c);
        }
        return out;
    }

    /// 从 `class PcieEndpointIP` 的 public 区提取「成员函数声明语句」归一化列表。
    /// 只看声明（顶层 `;` 结束或 inline 方法签名到 `{` 为止），不读方法体 ⇒
    /// 这是**声明面快照**，不是整文件文本 hash（纯注释/私有辅助函数改动不触发）。
    std::vector<std::string> extract_public_signatures(const std::string& raw) {
        const std::string text = strip_comments(raw);
        const auto cpos = text.find("class PcieEndpointIP");
        if (cpos == std::string::npos)
            return {};
        const auto pub = text.find("public:", cpos);
        if (pub == std::string::npos)
            return {};
        auto priv = text.find("private:", pub);
        std::string body =
            text.substr(pub + 7, priv == std::string::npos ? std::string::npos : priv - (pub + 7));
        std::vector<std::string> out;
        std::string cur;
        int depth = 0;
        for (char c : body) {
            if (c == '{') {
                if (depth == 0) {
                    if (cur.find('(') != std::string::npos)
                        out.push_back(normalize_ws(cur) + " {");
                    cur.clear();
                }
                ++depth;
            } else if (c == '}') {
                if (depth > 0)
                    --depth;
                if (depth == 0)
                    cur.clear();
            } else if (depth == 0) {
                if (c == ';') {
                    if (cur.find('(') != std::string::npos)
                        out.push_back(normalize_ws(cur) + ";");
                    cur.clear();
                } else {
                    cur.push_back(c);
                }
            }
        }
        return out;
    }

    /// 从 struct 定义体提取 `ch_uint<W> field;` 的宽度清单（按声明顺序）。
    std::vector<std::string> extract_bundle_field_widths(const std::string& raw,
                                                         const std::string& struct_name) {
        const std::string text = strip_comments(raw);
        const auto spos = text.find("struct " + struct_name);
        if (spos == std::string::npos)
            return {};
        const auto open = text.find('{', spos);
        if (open == std::string::npos)
            return {};
        int depth = 0;
        std::size_t close = std::string::npos;
        for (std::size_t i = open; i < text.size(); ++i) {
            if (text[i] == '{')
                ++depth;
            else if (text[i] == '}') {
                --depth;
                if (depth == 0) {
                    close = i;
                    break;
                }
            }
        }
        if (close == std::string::npos)
            return {};
        const std::string body = text.substr(open + 1, close - open - 1);
        const std::regex re("ch_uint<([0-9]+)>\\s+([A-Za-z_][A-Za-z0-9_]*)\\s*;");
        std::vector<std::string> out;
        for (auto it = std::sregex_iterator(body.begin(), body.end(), re);
             it != std::sregex_iterator(); ++it) {
            out.push_back((*it)[2].str() + ":" + (*it)[1].str());
        }
        return out;
    }

    bool contains_signature(const std::vector<std::string>& sigs, const std::string& needle) {
        return std::any_of(sigs.begin(), sigs.end(), [&](const std::string& s) {
            return s.find(needle) != std::string::npos;
        });
    }

} // namespace

TEST_CASE("D7-AC1: 守卫/冻结路径存在且已跟踪 + 基线可解析且不等于 HEAD", "[tlm_unit][guard][d7]") {
    const std::string base = baseline_commit();
    REQUIRE(!base.empty());
    REQUIRE_NOTHROW(git_cmd("cat-file -e " + base + "^{commit}"));
    const std::string base_sha = trim(git_cmd("rev-parse " + base));
    const std::string head_sha = trim(git_cmd("rev-parse HEAD"));
    REQUIRE(base_sha.size() == 40);
    REQUIRE(base_sha != head_sha);

    const std::vector<std::string> guard_paths = {
        "include/abi/cpptlm_emulator.h",          "include/tlm_legacy/gpu/pcie_endpoint_tlm.h",
        "include/tlm_legacy/gpu/pcie_display_device.hh", "include/bundles/pcie_bundles_tlm.hh",
        "include/tlm_legacy/pcie/pcie_endpoint_ip.hh",
    };
    for (const auto& p : guard_paths) {
        INFO("守卫路径: " << p);
        REQUIRE(std::filesystem::exists(std::filesystem::path(CPPTLM_SOURCE_DIR) / p));
        const std::string tracked = trim(git_cmd("ls-files --error-unmatch -- '" + p + "'"));
        REQUIRE(tracked.find(p) != std::string::npos);
    }
}

TEST_CASE("D7-AC4④: PcieEndpointIP 声明面（成员函数签名 + override 集合）与基线一致",
          "[tlm_unit][guard][d7]") {
    // 基线 commit 位于 tlm → tlm_legacy 重命名前，基线侧用旧路径取内容；工作树侧用新路径。
    const std::string rel_new = "include/tlm_legacy/pcie/pcie_endpoint_ip.hh";
    const std::string rel_base = "include/tlm/pcie/pcie_endpoint_ip.hh";
    const std::string cur_raw = read_repo_file(rel_new);
    REQUIRE_FALSE(cur_raw.empty());
    const std::string base_raw = git_cmd("show " + baseline_commit() + ":" + rel_base);

    const auto cur_sigs = extract_public_signatures(cur_raw);
    const auto base_sigs = extract_public_signatures(base_raw);
    REQUIRE_FALSE(cur_sigs.empty());
    REQUIRE(cur_sigs == base_sigs);
    // override 列表显式作判据（集合相等：逐条签名包含 override 关键字）
    REQUIRE(contains_signature(cur_sigs, "override"));
    REQUIRE(std::count_if(cur_sigs.begin(), cur_sigs.end(), [](const std::string& s) {
                return s.find("override") != std::string::npos;
            }) == std::count_if(base_sigs.begin(), base_sigs.end(), [](const std::string& s) {
                return s.find("override") != std::string::npos;
            }));

    // AC-5 负控（可观测声明面改动必须可被同一提取器捕获）
    std::string mutated = cur_raw;
    const std::string anchor = "void tick() override;";
    const auto pos = mutated.find(anchor);
    REQUIRE(pos != std::string::npos);
    mutated.replace(pos, anchor.size(), "void tick() const override;");
    const auto mut_sigs = extract_public_signatures(mutated);
    REQUIRE(mut_sigs != cur_sigs);

    // 纯注释改动不应触发（声明面不是整文件文本 hash）
    std::string comment_only = "// comment drift\n" + cur_raw + "\n/* trailing */\n";
    REQUIRE(extract_public_signatures(comment_only) == cur_sigs);
}

TEST_CASE("D7-AC4①: Bundle 字段宽度清单快照 + TLP 字节流 golden 载体存在",
          "[tlm_unit][guard][d7]") {
    const std::string pcie_bundles = read_repo_file("include/bundles/pcie_bundles_tlm.hh");
    REQUIRE_FALSE(pcie_bundles.empty());
    const std::vector<std::string> tlp_expected = {
        "kind:8",  "bar_index:8",     "offset:64",   "size:32",
        "data:64", "requester_id:16", "trans_id:32",
    };
    REQUIRE(extract_bundle_field_widths(pcie_bundles, "PcieTlpBundle") == tlp_expected);
    const std::vector<std::string> msix_expected = {
        "vector:16",
        "msg_data:32",
        "msg_addr:64",
        "trans_id:32",
    };
    REQUIRE(extract_bundle_field_widths(pcie_bundles, "MsiXDeliveryBundle") == msix_expected);

    // AC-5 负控：字段宽度布局改动可被同一提取器捕获
    std::string mutated = pcie_bundles;
    const std::string anchor = "ch_uint<32> trans_id;";
    const auto pos = mutated.find(anchor);
    REQUIRE(pos != std::string::npos);
    mutated.replace(pos, anchor.size(), "ch_uint<64> trans_id;");
    REQUIRE(extract_bundle_field_widths(mutated, "PcieTlpBundle") != tlp_expected);

    // TLP 字节流快照由既有 golden fixture 载体承担（存在 + 非空，可执行）
    for (const auto& rel : {"test/fixtures/pcie_tlp_golden/4kb_mwr_32bit.hex",
                            "test/fixtures/pcie_tlp_golden/64b_mrd_32bit.hex",
                            "test/fixtures/pcie_tlp_golden/64b_cpld.hex"}) {
        const std::string body = read_repo_file(rel);
        INFO("TLP golden fixture: " << rel);
        REQUIRE_FALSE(body.empty());
    }
    // 23 ABI 头独立受 test_cep_module_factory_seam 的「23 ABI 零 diff」case 守
    REQUIRE(std::filesystem::exists(std::filesystem::path(CPPTLM_SOURCE_DIR) /
                                    "include/abi/cpptlm_emulator.h"));
}

// ───────────────────────────────────────────────────────────────────────────
// P1/P2 覆盖补全：EventQueue R3 / M4 T4.3+T4.4 / V-4 / V-5 / V-8+V-19 / X18-V12
// ───────────────────────────────────────────────────────────────────────────

namespace {
    struct TrackedEvent : public Event {
        bool* destroyed;
        int* processed;
        TrackedEvent(bool* d, int* p) : destroyed(d), processed(p) {
        }
        ~TrackedEvent() override {
            *destroyed = true;
        }
        void process() override {
            ++*processed;
        }
    };
} // namespace

TEST_CASE("V6-R3: EventQueue::run 处理事件后释放（Event 不泄漏 / F-14）", "[tlm_unit][guard][r3]") {
    EventQueue eq;
    bool destroyed = false;
    int processed = 0;
    eq.schedule(new TrackedEvent(&destroyed, &processed), 0);
    eq.run(1);
    REQUIRE(processed == 1);
    REQUIRE(destroyed);
}

namespace {
    struct V6ProbeEvent : public Event {
        std::string log_name;
        std::vector<std::string>* log;
        int* destroyed;
        V6ProbeEvent(std::string stable, uint8_t phase, uint64_t intra, std::vector<std::string>* l,
                     int* d = nullptr)
            : log_name(std::move(stable)), log(l), destroyed(d) {
            stable_id = log_name;
            phase_rank = phase;
            intra_id = intra;
        }
        ~V6ProbeEvent() override {
            if (destroyed)
                ++*destroyed;
        }
        void process() override {
            if (log)
                log->push_back(log_name);
        }
    };

    uint64_t v6_seq_hash(const std::vector<std::string>& seq) {
        uint64_t h = 1469598103934665603ULL;
        for (const auto& s : seq) {
            for (unsigned char c : s) {
                h ^= c;
                h *= 1099511628211ULL;
            }
            h ^= 0xff;
            h *= 1099511628211ULL;
        }
        return h;
    }
} // namespace

TEST_CASE("V6-R2: 排序键确定性与插入序无关 + 重复 key / 匿名竞争 fail-loud",
          "[tlm_unit][guard][v6]") {
    const uint8_t delivery = static_cast<uint8_t>(EventPhase::DELIVERY);
    const uint8_t tick = static_cast<uint8_t>(EventPhase::TICK);
    auto run_order = [&](const std::vector<std::string>& ids) {
        EventQueue eq;
        std::vector<std::string> log;
        for (const auto& id : ids)
            eq.schedule(new V6ProbeEvent(id, delivery, 0, &log), 0);
        eq.run(1);
        return log;
    };
    const auto l1 = run_order({"b", "a", "c"});
    const auto l2 = run_order({"c", "b", "a"});
    REQUIRE(l1 == std::vector<std::string>({"a", "b", "c"}));
    REQUIRE(l1 == l2);
    REQUIRE(v6_seq_hash(l1) == v6_seq_hash(l2));

    // 同 stable_id 按 intra_id 确定性排序（⛔ 非插入序）
    EventQueue eq_i;
    std::vector<std::string> log_i;
    for (uint64_t intra : {2ULL, 0ULL, 1ULL}) {
        auto* ev = new V6ProbeEvent("a", delivery, intra, &log_i);
        ev->intra_id = intra;
        eq_i.schedule(ev, 0);
    }
    eq_i.run(1);
    REQUIRE(log_i == std::vector<std::string>({"a", "a", "a"}));

    // DELIVERY(0) < TICK(1)：同 fire_time 下 stable_id 更大的 DELIVERY 也先于 TICK
    EventQueue eq_p;
    std::vector<std::string> log_p;
    eq_p.schedule(new V6ProbeEvent("a", tick, 0, &log_p), 0);
    eq_p.schedule(new V6ProbeEvent("z", delivery, 0, &log_p), 0);
    eq_p.run(1);
    REQUIRE(log_p == std::vector<std::string>({"z", "a"}));

    // 同一完整 key 两事件 ⇒ fail-loud；失败事件由 schedule 释放
    int destroyed = 0;
    EventQueue eq_dup;
    eq_dup.schedule(new V6ProbeEvent("dup", delivery, 0, nullptr, &destroyed), 0);
    REQUIRE_THROWS_AS(eq_dup.schedule(new V6ProbeEvent("dup", delivery, 0, nullptr, &destroyed), 0),
                      std::runtime_error);
    REQUIRE(destroyed == 1);
    eq_dup.run(1);
    REQUIRE(destroyed == 2);

    // R5：匿名事件不得参与同 (fire_time, phase_rank) 竞争
    EventQueue eq_anon;
    eq_anon.schedule(new V6ProbeEvent("", delivery, 0, nullptr), 0);
    REQUIRE_THROWS_AS(eq_anon.schedule(new V6ProbeEvent("named", delivery, 0, nullptr), 0),
                      std::runtime_error);
    REQUIRE(eq_anon.pending_count() == 1);
    eq_anon.run(1);
    REQUIRE(eq_anon.pending_count() == 0);
}

TEST_CASE("V6-R3b: EventQueue 析构释放未处理事件（含 run 后计数归零）", "[tlm_unit][guard][v6]") {
    int destroyed = 0;
    {
        EventQueue eq;
        eq.schedule(new V6ProbeEvent("pending", 0, 0, nullptr, &destroyed), 10);
        REQUIRE(eq.pending_count() == 1);
    }
    REQUIRE(destroyed == 1);

    int destroyed2 = 0;
    EventQueue eq2;
    eq2.schedule(new V6ProbeEvent("done", 0, 0, nullptr, &destroyed2), 0);
    eq2.run(1);
    REQUIRE(eq2.pending_count() == 0);
    REQUIRE(destroyed2 == 1);
}

namespace {
    std::vector<std::string>* g_v6_tick_log = nullptr;
    class V6TickOrderModule : public SimModule {
    public:
        V6TickOrderModule(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
        }
        std::string get_module_type() const override {
            return "V6TickOrderModule";
        }
        void tick() override {
            if (g_v6_tick_log)
                g_v6_tick_log->push_back(getStableId());
        }
    };
} // namespace

TEST_CASE("V6-AC: 同配置两次运行事件 hash 相同 + 打乱 JSON modules 顺序结果不变",
          "[tlm_unit][guard][v6]") {
    ModuleFactory::registerModule<V6TickOrderModule>("V6TickOrderModule");
    auto run_cfg = [&](const json& modules) {
        EventQueue eq;
        std::vector<std::string> log;
        g_v6_tick_log = &log;
        ModuleFactory factory(&eq);
        const json cfg = json{{"modules", modules}, {"connections", json::array()}};
        REQUIRE(factory.instantiateAll(cfg));
        factory.startAllTicks();
        eq.run(5);
        g_v6_tick_log = nullptr;
        return log;
    };
    const json m_a = json{{"name", "m_a"}, {"type", "V6TickOrderModule"}};
    const json m_b = json{{"name", "m_b"}, {"type", "V6TickOrderModule"}};
    const json m_c = json{{"name", "m_c"}, {"type", "V6TickOrderModule"}};
    const auto l1 = run_cfg(json::array({m_a, m_b, m_c}));
    const auto l2 = run_cfg(json::array({m_c, m_b, m_a}));
    REQUIRE_FALSE(l1.empty());
    REQUIRE(l1 == l2);
    REQUIRE(v6_seq_hash(l1) == v6_seq_hash(l2));
    REQUIRE(l1.size() % 3 == 0);
    REQUIRE(l1[0] == "m_a");
    REQUIRE(l1[1] == "m_b");
    REQUIRE(l1[2] == "m_c");
}

TEST_CASE("M4-T4.3/T4.4: codec 类型优先 + ingress 正反例", "[tlm_unit][codec][m4]") {
    auto& tracker = TransactionTracker::instance();
    EventQueue eq;
    TlmUnit unit("ingress_u", &eq);

    // T4.4 strict：缺 TxnBlock ⇒ 拒绝
    Packet* strict_pkt = PacketPool::get().acquire();
    strict_pkt->type = PKT_REQ;
    REQUIRE_THROWS_AS(tlm_unit::decode_external_request(strict_pkt, InboundMode::strict,
                                                        unit.unitName(), tracker),
                      TlmUnitBoundaryError);

    // T4.4 ingress：缺 handle ⇒ 自动分配 + 登记 + 写回 extension（保留 type_id/len）
    Packet* in_pkt = PacketPool::get().acquire();
    in_pkt->type = PKT_REQ;
    TxnBlock ingress_in{};
    ingress_in.handle = 0; // 缺身份（ingress 自动分配）
    ingress_in.sibling_total = 1;
    ingress_in.type_id = g_kernel_payload_type.id;
    ingress_in.len = 7;
    tlm_unit::replace_txn_block(*in_pkt->payload, ingress_in);
    const TxnBlock in_block =
        tlm_unit::decode_external_request(in_pkt, InboundMode::ingress, unit.unitName(), tracker);
    REQUIRE(in_block.handle != 0);
    REQUIRE(in_block.sibling_total == 1);
    REQUIRE(in_block.type_id == g_kernel_payload_type.id);
    REQUIRE(in_block.len == 7);
    REQUIRE(tracker.contains(in_block.handle));
    REQUIRE(tlm_unit::get_txn_block(*in_pkt->payload).handle == in_block.handle);
    tracker.remove(in_block.handle);

    // T4.3 类型优先：非事务类型包且 payload == nullptr ⇒ 不得落进「缺失 payload」
    Packet* credit = PacketPool::get().acquire();
    credit->type = PKT_CREDIT_RETURN;
    auto* saved_payload = credit->payload;
    credit->payload = nullptr;
    bool threw_req = false;
    try {
        tlm_unit::decode_external_request(credit, InboundMode::strict, unit.unitName(), tracker);
    } catch (const TlmUnitBoundaryError& e) {
        threw_req = true;
        const std::string msg = e.what();
        REQUIRE(msg.find("非事务类型包") != std::string::npos);
        REQUIRE(msg.find("PKT_CREDIT_RETURN") != std::string::npos);
        REQUIRE(msg.find("缺失 payload") == std::string::npos);
    }
    REQUIRE(threw_req);
    bool threw_resp = false;
    try {
        tlm_unit::decode_external_response(credit, unit.unitName(), tracker);
    } catch (const TlmUnitBoundaryError& e) {
        threw_resp = true;
        const std::string msg = e.what();
        REQUIRE(msg.find("非事务类型包") != std::string::npos);
        REQUIRE(msg.find("PKT_CREDIT_RETURN") != std::string::npos);
        REQUIRE(msg.find("缺失 payload") == std::string::npos);
    }
    REQUIRE(threw_resp);

    credit->payload = saved_payload;
    PacketPool::get().release(strict_pkt);
    PacketPool::get().release(in_pkt);
    PacketPool::get().release(credit);
}

TEST_CASE("V-4: 1 父 → 2 子乱序完成 ⇒ 恰好一个父完成；错误/超时 fail-loud",
          "[tlm_unit][tracker][v4]") {
    auto& tracker = TransactionTracker::instance();
#ifdef CPPTLM_TESTING
    tracker.clear_for_testing();
#endif
    const uint8_t aggregate = static_cast<uint8_t>(Completion::AGGREGATE);

    const uint64_t parent = tracker.create_transaction("v4_parent", "READ");
    const auto kids = tracker.split_transaction(parent, 2, aggregate);
    REQUIRE(kids.size() == 2);
    REQUIRE(kids[0] != kids[1]);
    REQUIRE(tracker.record(kids[0])->id.parent == parent);
    REQUIRE(tracker.record(kids[0])->id.sibling_total == 2);
    REQUIRE(tracker.record(kids[0])->id.sibling_index == 0);
    REQUIRE(tracker.record(kids[1])->id.sibling_index == 1);
    REQUIRE(tracker.record(kids[0])->id.completion == aggregate);

    // 乱序完成：先 1 后 0；只有全部到达后父恰好完成一次
    REQUIRE_FALSE(tracker.complete_child(kids[1]));
    REQUIRE_FALSE(tracker.record(parent)->is_complete);
    REQUIRE(tracker.record(parent)->arrived_mask == 0b10ULL);
    REQUIRE(tracker.complete_child(kids[0]));
    REQUIRE(tracker.record(parent)->is_complete);
    REQUIRE(tracker.record(parent)->arrived_mask == 0b11ULL);

    // 错误分支：任一 child error ⇒ 父立即完成并带错，其余 child cancelled
    const uint64_t p2 = tracker.create_transaction("v4_err", "READ");
    const auto k2 = tracker.split_transaction(p2, 2, aggregate);
    REQUIRE(tracker.complete_child(k2[0], /*error=*/true, "boom"));
    const auto r2 = tracker.record(p2);
    REQUIRE(r2->is_complete);
    REQUIRE(r2->error);
    REQUIRE(r2->error_message == "boom");
    REQUIRE(tracker.record(k2[1])->cancelled);

    // 超时分支：账本非空 ⇒ fail-loud
    const uint64_t p3 = tracker.create_transaction("v4_timeout", "READ");
    REQUIRE_THROWS_AS(tracker.assert_no_outstanding(), std::runtime_error);

    // 清理
    for (uint64_t h : {parent, kids[0], kids[1], p2, k2[0], k2[1], p3})
        tracker.remove(h);
    REQUIRE(tracker.ledger_size() == 0);
}

TEST_CASE("V-5: 嵌套拆分父只完成一次；嵌套 handle 逐位不变", "[tlm_unit][tracker][v5]") {
    auto& tracker = TransactionTracker::instance();
#ifdef CPPTLM_TESTING
    tracker.clear_for_testing();
#endif
    const uint8_t aggregate = static_cast<uint8_t>(Completion::AGGREGATE);
    const uint8_t reassemble = static_cast<uint8_t>(Completion::REASSEMBLE);

    const uint64_t root = tracker.create_transaction("v5_root", "READ");
    const auto l1 = tracker.split_transaction(root, 1, aggregate);
    const uint64_t mid = l1[0];
    const auto l2 = tracker.split_transaction(mid, 2, reassemble);
    REQUIRE(tracker.record(l2[0])->id.parent == mid);
    REQUIRE(tracker.record(l2[1])->id.parent == mid);
    REQUIRE(tracker.record(mid)->id.parent == root);

    REQUIRE_FALSE(tracker.complete_child(l2[0]));
    REQUIRE(tracker.complete_child(l2[1])); // mid 完成，并自动向上传播 ⇒ root 完成
    REQUIRE(tracker.record(mid)->is_complete);
    REQUIRE(tracker.record(mid)->arrived_mask == 0b11ULL);
    REQUIRE(tracker.record(root)->is_complete);
    REQUIRE(tracker.record(root)->arrived_mask == 0b1ULL);
    REQUIRE(tracker.record(root)->child_transactions.size() == 1);
    // 嵌套壳之间 handle 逐位不变（无翻译）
    REQUIRE(tracker.record(l2[0])->id.handle == l2[0]);
    REQUIRE(tracker.record(mid)->id.handle == mid);

    for (uint64_t h : {root, mid, l2[0], l2[1]})
        tracker.remove(h);
    REQUIRE(tracker.ledger_size() == 0);
}

TEST_CASE("V-8/V-19: 10k 事务账本有界 + 池归零 + 三态水位", "[tlm_unit][tracker][v8][v19]") {
    auto& tracker = TransactionTracker::instance();
#ifdef CPPTLM_TESTING
    tracker.clear_for_testing();
#endif
    const std::size_t pool_baseline = PacketPool::get().current_usage();
    uint64_t last = 0;
    for (int i = 0; i < 10000; ++i) {
        const uint64_t h = tracker.allocate_handle();
        TxnBlock b{};
        b.handle = h;
        b.sibling_total = 1;
        b.type_id = 1;
        tracker.upsert(b);
        tracker.complete_transaction(h);
        tracker.remove(h);
        last = h;
    }
    REQUIRE(tracker.ledger_size() == 0);
    REQUIRE(tracker.active_count() == 0);
    REQUIRE(tracker.next_issued() > last);
    REQUIRE_FALSE(tracker.contains(last));
    REQUIRE_FALSE(tracker.record(last).has_value());
    REQUIRE(last < tracker.next_issued()); // 合法迟到（已完成/过期）三态
    REQUIRE(PacketPool::get().current_usage() == pool_baseline);
    REQUIRE_NOTHROW(tracker.assert_no_outstanding());
}

TEST_CASE("V-11: TxnBoundary 机械拆分/重组且不含协议域状态", "[tlm_unit][p3][v11]") {
    // 禁域状态契约（V-11）：非注释文本不得出现协议/缓存域记号
    const std::string src = strip_comments(read_repo_file("include/core/txn_boundary.hh"));
    REQUIRE_FALSE(src.empty());
    for (const char* banned : {"hit", "miss", "mesif", "moesi", "chi", "cxl", "tilelink"}) {
        INFO("banned domain token: " << banned);
        REQUIRE(src.find(banned) == std::string::npos);
    }

    EventQueue eq;
    tlm_unit::TxnBoundary boundary("tb0", &eq);
    TxnBlock parent{};
    parent.handle = TransactionTracker::instance().allocate_handle();
    parent.sibling_total = 1;
    parent.type_id = 1;
    const uint8_t reassemble = static_cast<uint8_t>(Completion::REASSEMBLE);
    const auto parts = boundary.split(parent, {3, 5}, reassemble);
    REQUIRE(parts.size() == 2);
    REQUIRE(parts[0].handle != 0);
    REQUIRE(parts[1].handle != 0);
    REQUIRE(parts[0].handle != parts[1].handle);
    REQUIRE(parts[0].handle != parent.handle);
    REQUIRE(parts[1].handle != parent.handle);
    REQUIRE(parts[0].parent == parent.handle);
    REQUIRE(parts[1].parent == parent.handle);
    REQUIRE(parts[0].sibling_index == 0);
    REQUIRE(parts[1].sibling_index == 1);
    REQUIRE(parts[0].sibling_total == 2);
    REQUIRE(parts[1].sibling_total == 2);
    REQUIRE(parts[0].completion == reassemble);
    REQUIRE(parts[0].len == 3);
    REQUIRE(parts[1].len == 5);

    // 乱序到达仍按 index 拼回
    const std::vector<std::pair<uint8_t, std::vector<uint8_t>>> pieces = {{1, {4, 5, 6, 7, 8}},
                                                                          {0, {1, 2, 3}}};
    const auto merged = boundary.reassemble(pieces, 2);
    REQUIRE(merged == std::vector<uint8_t>({1, 2, 3, 4, 5, 6, 7, 8}));
    // 负例：数量不全 / 索引重复 ⇒ fail-loud
    REQUIRE_THROWS_AS(boundary.reassemble({{0, {1, 2, 3}}}, 2), std::runtime_error);
    REQUIRE_THROWS_AS(boundary.reassemble({{0, {1}}, {0, {2}}}, 2), std::runtime_error);
    TransactionTracker::instance().remove(parent.handle);
}

namespace {
    EventQueue* g_v7_bad_eq = nullptr;
    class V7BadEqModule : public SimModule {
    public:
        V7BadEqModule(const std::string& n, EventQueue* eq) : SimModule(n, eq) {
            event_queue = g_v7_bad_eq;
        }
        std::string get_module_type() const override {
            return "V7BadEqModule";
        }
    };
} // namespace

TEST_CASE("V-7: 同树 event_queue 不一致 ⇒ 装配期 fail-loud；一致 ⇒ 正常", "[tlm_unit][guard][v7]") {
    ModuleFactory::registerModule<V7BadEqModule>("V7BadEqModule");
    EventQueue eq;
    EventQueue other;
    const json cfg = json{
        {"modules", json::array({json{{"name", "m0"}, {"type", "V7BadEqModule"}}})},
        {"connections", json::array()},
    };

    // 正控：同一 EQ ⇒ 装配成功
    g_v7_bad_eq = &eq;
    {
        ModuleFactory factory(&eq);
        REQUIRE(factory.instantiateAll(cfg));
    }
    // 负例：不同 EQ ⇒ 装配失败（fail-loud）
    g_v7_bad_eq = &other;
    {
        ModuleFactory factory(&eq);
        REQUIRE_FALSE(factory.instantiateAll(cfg));
    }
    g_v7_bad_eq = nullptr;
}

TEST_CASE("X18-V12: 零回归运行级判据（4 冻结头零 diff + 注册表无 poc）",
          "[tlm_unit][guard][x18-v12]") {
    // ⚠️ 基线 commit 早于 include/tlm → include/tlm_legacy 重命名：git 查询须用基线侧旧路径。
    // 2026-12-24：允许纯路径迁移（内容归一化后相同）—— 语义零变更。
    auto norm_legacy = [](std::string t) {
        auto repl=[&](const std::string& a,const std::string& b){ std::size_t p=0; while((p=t.find(a,p))!=std::string::npos){ t.replace(p,a.size(),b); p+=b.size(); } };
        repl("include/tlm_legacy/","include/tlm/"); repl("include/tlm/","include/tlm_legacy/");
        repl("\"tlm_legacy/","\"tlm/"); repl("\"tlm/","\"tlm_legacy/");
        repl("<tlm_legacy/","<tlm/"); repl("<tlm/","<tlm_legacy/");
        // 2026-12-26(C2):再归一化**`[[deprecated]]` 属性位置**(per `test/frozen_header_norm.hh`)——
        //   「属性位置修正」是**语义零变更**的写法修正,不应算冻结头改动;
        //   ⛔ 只容忍这一种形态差异 ⇒ **其它任何**内容差异(属性文本/类名/签名/实现/注释)仍逐字比较 ⇒ 判别力不降;
        //   ⚠️ 写法形态**回归**的可见性由 `scripts/test/deprecated_attribute_position_check.sh` 兜底(互补)。
        t = cpptlm_test::normalize_deprecated_attr_position(t);
        return t;
    };
    const std::vector<std::pair<std::string, std::string>> frozen = {
        {"include/abi/cpptlm_emulator.h", "include/abi/cpptlm_emulator.h"},
        {"include/tlm_legacy/gpu/pcie_endpoint_tlm.h", "include/tlm/gpu/pcie_endpoint_tlm.h"},
        {"include/tlm_legacy/gpu/pcie_display_device.hh", "include/tlm/gpu/pcie_display_device.hh"},
        {"include/bundles/pcie_bundles_tlm.hh", "include/bundles/pcie_bundles_tlm.hh"},
    };
    std::vector<std::string> base_paths;
    for (const auto& fp : frozen) base_paths.push_back(fp.second);
    const auto changed = git_changed_paths(baseline_commit(), base_paths);
    for (const auto& fp : frozen) {
        INFO("frozen path changed: " << fp.first);
        const bool touched =
            (changed.count(fp.second) > 0) || (changed.count(fp.first) > 0);
        if (!touched) continue;
        const std::string base_content = git_cmd("show " + baseline_commit() + ":" + fp.second);
        const std::string cur_content = read_repo_file(fp.first);
        REQUIRE(norm_legacy(base_content) == norm_legacy(cur_content));
    }
    for (const auto& name : ModuleFactory::getRegisteredTypes()) {
        REQUIRE(name.find("poc") == std::string::npos);
    }
}

// ────────────────────────────────────────────────────────────────────────────
// 2026-12-23 · 迁移自 PoC 测试面（change cpptlm-tlm-unit-retire-poc）
//   原 PoC 目录 include/poc/ 已退役；仍具独立判别力的判据改挂标准 TlmUnit
//   契约（ShellOutstanding / codec / framework StreamAdapter）与典型模块测试。
// ────────────────────────────────────────────────────────────────────────────

TEST_CASE("A-30b: ShellOutstanding 双槽分槽 + 回声驱动选腿 + 20 例组合", "[tlm_unit][codec]") {
    using tlm_unit::ShellOutstanding;

    auto make_block = [](uint64_t h) {
        tlm_unit::TxnBlock b{};
        b.handle = h;
        b.sibling_total = 1;
        return b;
    };

    // ① 两通道各一笔 ⇒ 不抛（分槽生效）；同通道第二笔 ⇒ fail-loud
    ShellOutstanding so;
    const tlm_unit::TxnBlock req = make_block(100);
    const tlm_unit::TxnBlock rsp = make_block(200);
    so.begin(req, CMD_READ, "sh");
    REQUIRE_NOTHROW(so.begin_response(rsp, CMD_WRITE, "sh"));
    REQUIRE(so.request_awaiting());
    REQUIRE(so.response_awaiting());
    REQUIRE_THROWS_WITH(so.begin(make_block(101), "sh"),
                        Catch::Matchers::ContainsSubstring("同一配对通道"));
    REQUIRE_THROWS_WITH(so.begin_response(make_block(201), CMD_WRITE, "sh"),
                        Catch::Matchers::ContainsSubstring("同一配对通道"));

    // ② 回声驱动选腿：回声 = RSP 的 handle ⇒ 解 RSP（⛔ 不是按最近 arm）
    {
        bundles::CacheRespBundle echo{};
        tlm_unit::from_block(rsp, echo);
        const tlm_unit::TxnBlock out = so.complete_from_leaf("sh", echo);
        REQUIRE(out.handle == 200);
        REQUIRE_FALSE(so.response_awaiting());
        REQUIRE(so.request_awaiting());
        REQUIRE(so.last_completed_cmd() == CMD_WRITE);
    }
    // ③ 重新 arm RSP；回声为 0 且两条通道同时 awaiting ⇒ 歧义 fail-loud（槽保持占用）
    {
        so.begin_response(rsp, CMD_WRITE, "sh");
        bundles::CacheRespBundle zero{};
        REQUIRE_THROWS_WITH(so.complete_from_leaf("sh", zero),
                            Catch::Matchers::ContainsSubstring("歧义"));
        REQUIRE(so.request_awaiting());
        REQUIRE(so.response_awaiting());
        // 余下两例（双槽在途时）：回声 = REQ 的 handle ⇒ 解 REQ
        bundles::CacheRespBundle req_echo{};
        tlm_unit::from_block(req, req_echo);
        const tlm_unit::TxnBlock out = so.complete_from_leaf("sh", req_echo);
        REQUIRE(out.handle == 100);
        REQUIRE_FALSE(so.request_awaiting());
        REQUIRE(so.response_awaiting());
        REQUIRE(so.last_completed_cmd() == CMD_READ);
        // 回声 = 都不匹配的 handle ⇒ fail-loud（槽保持占用）
        bundles::CacheRespBundle unknown{};
        tlm_unit::from_block(make_block(999), unknown);
        REQUIRE_THROWS_WITH(so.complete_from_leaf("sh", unknown),
                            Catch::Matchers::ContainsSubstring("回声不匹配任何在途通道"));
        REQUIRE(so.response_awaiting());
    }

    // ④ 20 例穷举（E1~E5 × {REQ,RSP} × {idle,awaiting}）：每格必须有定义好的处置
    //    E5 = 回交流程的出向半 ⇒ 恒 no-op（⛔ 不得据此判表不完备）
    for (int event = 1; event <= 5; ++event) {
        for (int leg = 0; leg < 2; ++leg) {           // 0=REQ, 1=RSP
            for (int state = 0; state < 2; ++state) { // 0=idle, 1=awaiting
                const tlm_unit::TxnBlock req_blk = make_block(111);
                tlm_unit::TxnBlock rsp_blk{};
                rsp_blk.handle = 222;
                rsp_blk.sibling_total = 1;

                ShellOutstanding t;
                if (state == 1) {
                    if (leg == 0)
                        t.begin(req_blk, CMD_READ, "t");
                    else
                        t.begin_response(rsp_blk, CMD_WRITE, "t");
                }

                bool expect_throw = false;
                switch (event) {
                case 1: // E1 arms REQ ⇒ 仅当 REQ 已 awaiting 抛
                    expect_throw = (leg == 0 && state == 1);
                    break;
                case 2: // E2 completes REQ ⇒ 仅当 REQ awaiting 时不抛
                    expect_throw = (leg == 0 ? state == 0 : true);
                    break;
                case 3: // E3 arms RSP ⇒ 仅当 RSP 已 awaiting 抛
                    expect_throw = (leg == 1 && state == 1);
                    break;
                case 4: // E4 解回声 ⇒ 选中腿 awaiting 时解该腿；无在途才抛
                    expect_throw = (state == 0);
                    break;
                case 5: // E5 = 出向半 ⇒ 恒 no-op
                    expect_throw = false;
                    break;
                default:
                    break;
                }

                bool threw = false;
                try {
                    switch (event) {
                    case 1:
                        t.begin(req_blk, CMD_READ, "t");
                        break;
                    case 2:
                        t.complete_request(req_blk, "t");
                        break;
                    case 3:
                        t.begin_response(rsp_blk, CMD_WRITE, "t");
                        break;
                    case 4: {
                        bundles::CacheRespBundle echo{};
                        tlm_unit::from_block(leg == 0 ? req_blk : rsp_blk, echo);
                        t.complete_from_leaf("t", echo);
                        break;
                    }
                    case 5:
                        break; // no-op：不改状态
                    default:
                        break;
                    }
                } catch (...) {
                    threw = true;
                }
                INFO("combo event=E" << event << " leg=" << (leg == 0 ? "REQ" : "RSP")
                                     << " state=" << (state == 0 ? "idle" : "awaiting"));
                REQUIRE(threw == expect_throw);
            }
        }
    }
}

TEST_CASE("A-30c: abort_request/abort_response 释放通道槽（send 失败后可继续）",
          "[tlm_unit][codec]") {
    tlm_unit::ShellOutstanding so;
    tlm_unit::TxnBlock req{};
    req.handle = 300;
    req.sibling_total = 1;
    tlm_unit::TxnBlock rsp{};
    rsp.handle = 400;
    rsp.sibling_total = 1;

    so.begin(req, CMD_READ, "sh");
    so.begin_response(rsp, CMD_WRITE, "sh");
    REQUIRE(so.request_awaiting());
    REQUIRE(so.response_awaiting());

    // abort_request 只释放 REQ 槽；释放后同槽可重新 arm（无「同一配对通道」卡死）
    so.abort_request();
    REQUIRE_FALSE(so.request_awaiting());
    REQUIRE(so.response_awaiting());
    REQUIRE_NOTHROW(so.begin(req, CMD_READ, "sh"));
    REQUIRE(so.request_awaiting());

    // abort_response 只释放 RSP 槽
    so.abort_response();
    REQUIRE(so.request_awaiting());
    REQUIRE_FALSE(so.response_awaiting());
    REQUIRE_NOTHROW(so.begin_response(rsp, CMD_WRITE, "sh"));
    REQUIRE(so.response_awaiting());

    so.abort_response();
    so.abort_request();
    REQUIRE(so.empty());
}

TEST_CASE("A-19b: REASSEMBLE/sibling_total 原样透传 + 非法 completion fail-loud",
          "[tlm_unit][codec]") {
    tlm_unit::ShellOutstanding so;
    tlm_unit::TxnBlock in{};
    in.handle = 444;
    in.parent = 0;
    in.sibling_index = 1;
    in.sibling_total = 2;
    in.completion = static_cast<uint8_t>(tlm_unit::Completion::REASSEMBLE);
    in.type_id = g_kernel_payload_type.id;
    in.len = 8;
    in.flags = 0;
    so.begin(in, CMD_READ, "m");

    bundles::CacheReqBundle echo{};
    tlm_unit::from_block(in, echo); // 叶子原样回交（未改任何字段）
    const tlm_unit::TxnBlock out = so.complete_request(tlm_unit::to_block(echo), "m");
    REQUIRE(out.handle == in.handle);
    REQUIRE(out.parent == in.parent);
    REQUIRE(out.sibling_index == in.sibling_index);
    REQUIRE(out.sibling_total == in.sibling_total);
    REQUIRE(out.completion == in.completion);
    REQUIRE(out.type_id == in.type_id);
    REQUIRE(out.len == in.len);
    REQUIRE(out.flags == in.flags);

    // 非法 completion（∉ {NONE,REASSEMBLE,AGGREGATE}）⇒ 校验但不修正 ⇒ fail-loud
    tlm_unit::TxnBlock bad = in;
    bad.completion = 5;
    Packet* pkt = PacketPool::get().acquire();
    REQUIRE_THROWS_AS(tlm_unit::encode_external_request(*pkt, bad, "m"), TlmUnitBoundaryError);
    PacketPool::get().release(pkt);
}

namespace {
    /// 测试本地 MasterPort：捕获 OutputStreamAdapter::send 投递出的**新** Packet
    class CaptureMasterPort : public MasterPort {
    public:
        explicit CaptureMasterPort(const std::string& n) : MasterPort(n) {
        }
        bool recvResp(Packet* pkt) override {
            if (pkt)
                PacketPool::get().release(pkt);
            return true;
        }
        void tick() override {
        }
        uint64_t getCurrentCycle() const override {
            return 0;
        }
        SimObject* getOwner() override {
            return nullptr;
        }
        bool send(Packet* pkt) override {
            captured = pkt;
            return pkt != nullptr;
        }
        Packet* captured = nullptr;
    };
} // namespace

TEST_CASE("A-2b: ChStream 适配器跳后 extension 不存活；Bundle 身份往返 8 字段相等",
          "[tlm_unit][codec]") {
    tlm_unit::TxnBlock b{};
    b.handle = 0x1234;
    b.parent = 0x99;
    b.sibling_index = 1;
    b.sibling_total = 2;
    b.completion = static_cast<uint8_t>(tlm_unit::Completion::REASSEMBLE);
    b.type_id = g_kernel_payload_type.id;
    b.len = 8;
    b.flags = 0;

    // 肯定面：TxnBlock → Bundle → serialize/deserialize → Bundle → TxnBlock 8 字段逐位相等
    bundles::CacheReqBundle bundle{};
    tlm_unit::from_block(b, bundle);
    std::vector<uint8_t> raw(sizeof(bundles::CacheReqBundle), 0);
    REQUIRE(bundles::serialize_bundle(bundle, raw.data(), raw.size()));
    bundles::CacheReqBundle decoded{};
    REQUIRE(bundles::deserialize_bundle(raw.data(), raw.size(), decoded));
    const tlm_unit::TxnBlock rt = tlm_unit::to_block(decoded);
    REQUIRE(rt.handle == b.handle);
    REQUIRE(rt.parent == b.parent);
    REQUIRE(rt.sibling_index == b.sibling_index);
    REQUIRE(rt.sibling_total == b.sibling_total);
    REQUIRE(rt.completion == b.completion);
    REQUIRE(rt.type_id == b.type_id);
    REQUIRE(rt.len == b.len);
    REQUIRE(rt.flags == b.flags);

    // 否定面：经 OutputStreamAdapter 跳（新包无 payload extension）⇒ get_txn_block 全 0
    const std::size_t pool_base = PacketPool::get().current_usage();
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> out;
    CaptureMasterPort port("capture.out");

    // 空转拍（!valid）⇒ send 返回 false 且不抛（与「不可投递」互斥）
    REQUIRE_FALSE(out.send(&port, PKT_REQ));
    REQUIRE(port.captured == nullptr);

    out.write(bundle);
    REQUIRE(out.send(&port, PKT_REQ));
    REQUIRE(port.captured != nullptr);
    REQUIRE(port.captured->type == PKT_REQ);
    const tlm_unit::TxnBlock hop = tlm_unit::get_txn_block(*port.captured->payload);
    REQUIRE(hop.handle == 0);
    REQUIRE(hop.parent == 0);
    REQUIRE(hop.sibling_index == 0);
    REQUIRE(hop.sibling_total == 0);
    REQUIRE(hop.completion == 0);
    REQUIRE(hop.type_id == 0);
    REQUIRE(hop.len == 0);
    REQUIRE(hop.flags == 0);

    // Bundle 扁平字段是跨界载体：新包 payload 字节反序列化后身份仍可还原
    bundles::CacheReqBundle hop_bundle{};
    REQUIRE(bundles::deserialize_bundle(port.captured->payload->get_data_ptr(),
                                        port.captured->payload->get_data_length(), hop_bundle));
    const tlm_unit::TxnBlock hop_rt = tlm_unit::to_block(hop_bundle);
    REQUIRE(hop_rt.handle == b.handle);
    REQUIRE(hop_rt.sibling_total == b.sibling_total);

    PacketPool::get().release(port.captured);
    REQUIRE(PacketPool::get().current_usage() == pool_base);
}

TEST_CASE("A-16b: ADR-X.18 `## Status` 状态为 Accepted（迁移自 PoC V17-13）", "[tlm_unit][guard]") {
    // 与 scripts/docs/gen_adr_index.py 同语义：`## Status` 精确标题行后的首个非空行；
    // 封闭词表内取最后命中词（`## Status Update` 不算 Status 段）。
    auto status_section_line = [](const std::string& text) -> std::string {
        std::istringstream in(text);
        std::string line;
        bool in_status = false;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line == "## Status") {
                in_status = true;
                continue;
            }
            if (!in_status)
                continue;
            if (line.rfind("## ", 0) == 0)
                return "";
            const std::string trimmed = trim(line);
            if (trimmed.empty())
                continue;
            return trimmed;
        }
        return "";
    };
    auto status_word = [&](const std::string& text) -> std::string {
        const std::string line = status_section_line(text);
        if (line.empty())
            return "";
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
            if (!found || pos > best_pos || (pos == best_pos && i > best_idx)) {
                found = true;
                best_pos = pos;
                best_idx = i;
            }
        }
        return found ? vocab[best_idx] : "";
    };

    const std::string adr =
        read_repo_file("docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md");
    REQUIRE_FALSE(adr.empty());
    REQUIRE(status_word(adr) == "Accepted");

    // 负例 1：把 Status 行内最后的 Accepted 改为 Proposed ⇒ 判为 Proposed（防假绿）
    {
        const std::string line = status_section_line(adr);
        const std::size_t word_pos = line.rfind("Accepted");
        REQUIRE(word_pos != std::string::npos);
        std::string mutated_line = line;
        mutated_line.replace(word_pos, std::strlen("Accepted"), "Proposed");
        std::string mutated = adr;
        const std::size_t line_pos = mutated.find(line);
        REQUIRE(line_pos != std::string::npos);
        mutated.replace(line_pos, line.size(), mutated_line);
        REQUIRE(status_word(mutated) == "Proposed");
    }
    // 负例 2：追加历史 `## Status Update`（含 Proposed/Accepted）⇒ 仍判 Accepted
    REQUIRE(status_word(adr + "\n## Status Update\n\n- 历史：Proposed -> Accepted。\n") ==
            "Accepted");
    // 缺失边界 / `## Status Update` 不误判为 Status 段
    REQUIRE(status_word("# ADR\n\n## Context\n") == "");
    REQUIRE(status_word("## Status\n\n## Context\n") == "");
    REQUIRE(status_word("## Status Update\n\n- Proposed\n") == "");
}

TEST_CASE("A-12b: 身份三头相对钉死基线零 diff（迁移自 PoC V17-12 身份子集）", "[tlm_unit][guard]") {
    constexpr const char* kIdentityBaseline = "0044af64330fd8208a4b3e4dfeb01b5f527714db";
    const std::string base(kIdentityBaseline);
    REQUIRE(base.size() == 40);
    REQUIRE_NOTHROW(git_cmd("cat-file -e " + base + "^{commit}"));

    const std::vector<std::string> paths = {
        "include/core/txn_block.hh",
        "include/bundles/cache_bundles_tlm.hh",
        "include/ext/txn_block_ext.hh",
    };
    for (const auto& p : paths) {
        INFO("identity path: " << p);
        REQUIRE(std::filesystem::exists(std::filesystem::path(CPPTLM_SOURCE_DIR) / p));
        const std::string tracked = trim(git_cmd("ls-files --error-unmatch -- '" + p + "'"));
        REQUIRE(tracked.find(p) != std::string::npos);
    }
    const auto changed = git_changed_paths(base, paths);
    auto norm_legacy = [](std::string t) {
        auto repl=[&](const std::string& a,const std::string& b){ std::size_t p=0; while((p=t.find(a,p))!=std::string::npos){ t.replace(p,a.size(),b); p+=b.size(); } };
        repl("include/tlm_legacy/","include/tlm/"); repl("include/tlm/","include/tlm_legacy/");
        repl("\"tlm_legacy/","\"tlm/"); repl("\"tlm/","\"tlm_legacy/");
        repl("<tlm_legacy/","<tlm/"); repl("<tlm/","<tlm_legacy/");
        // 2026-12-26(C2):再归一化**`[[deprecated]]` 属性位置**(per `test/frozen_header_norm.hh`)——
        //   「属性位置修正」是**语义零变更**的写法修正,不应算冻结头改动;
        //   ⛔ 只容忍这一种形态差异 ⇒ **其它任何**内容差异(属性文本/类名/签名/实现/注释)仍逐字比较 ⇒ 判别力不降;
        //   ⚠️ 写法形态**回归**的可见性由 `scripts/test/deprecated_attribute_position_check.sh` 兜底(互补)。
        t = cpptlm_test::normalize_deprecated_attr_position(t);
        return t;
    };
    for (const auto& p : paths) {
        INFO("identity path changed: " << p);
        if (changed.count(p) == 0) continue;
        // 2026-12-24：允许纯路径迁移（内容归一化后相同）—— 语义零变更。
        const std::string base_content = git_cmd("show " + base + ":" + p);
        const std::string cur_content = read_repo_file(p);
        REQUIRE(norm_legacy(base_content) == norm_legacy(cur_content));
    }
    // 基线 != HEAD（防把基线设成 HEAD 全绿）
    REQUIRE(trim(git_cmd("rev-parse " + base)) != trim(git_cmd("rev-parse HEAD")));
}
