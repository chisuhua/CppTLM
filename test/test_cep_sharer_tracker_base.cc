// test/test_cep_sharer_tracker_base.cc
// capability `cep-sharer-tracker-base` —— 10 Scenario / 10 锚点(
//   接口签名 / caps 形态 / 5×6 数据表 / FullMap 行为 / 生命周期 / 同址 hazard /
//   IC2 幂等 + IC3 五事件 / 禁 API 扫描 / 4 实现 deferred /
//   状态机边界(拒绝语义 + no-op 语义,与 spec 第 10 个 Scenario 对应))
//
// 作者: CppTLM Team / 日期: 2026-10-25
//
// 纪律:
//   · 「判据实现退化」= 用例红;「判定结论为红」= 用例仍绿且结论登记(本文件无此类条款)
//   · 纯负向断言必须配正控(禁 API 扫描:必须能命中确实存在的标识符)
//   · 断言必须有判别力:不做「恒真的常量存在性」检查

#include "catch_amalgamated.hpp"

#include <cstddef>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>

#include "tlm_legacy/cep/broadcast_null_tracker.hh"
#include "tlm_legacy/cep/cxl_dcoh_tracker.hh"
#include "tlm_legacy/cep/sharer_tracker.hh"
#include "tlm_legacy/cep/tilelink_tree_manager.hh"

namespace {

    namespace cep = tlm::cep;

    std::string read_repo_file(const std::string& rel) {
        std::ifstream in(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
        if (!in)
            return {};
        std::ostringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    /// 去掉 `//` 与 `/* */` 注释(禁 API 扫描的前提:注释里允许解释被禁的名字)
    std::string strip_comments(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        bool line_comment = false;
        bool block_comment = false;
        for (std::size_t i = 0; i < s.size(); ++i) {
            const char c = s[i];
            const char n = (i + 1 < s.size()) ? s[i + 1] : '\0';
            if (line_comment) {
                if (c == '\n') {
                    line_comment = false;
                    out.push_back(c);
                }
                continue;
            }
            if (block_comment) {
                if (c == '*' && n == '/') {
                    block_comment = false;
                    ++i;
                }
                continue;
            }
            if (c == '/' && n == '/') {
                line_comment = true;
                ++i;
                continue;
            }
            if (c == '/' && n == '*') {
                block_comment = true;
                ++i;
                continue;
            }
            out.push_back(c);
        }
        return out;
    }

    /// 统计「行首恰为 4 空格 + virtual 」的行数(接口面的虚方法计数)
    std::size_t count_member_virtuals(const std::string& code) {
        std::size_t n = 0;
        std::istringstream in(code);
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("    virtual ", 0) == 0)
                ++n;
        }
        return n;
    }

    constexpr cep::responder_set_t mask(cep::node_id_t id) {
        return cep::responder_mask_of(id);
    }

    cep::SharerTrackerCaps caps_of(cep::TrackerImpl impl) {
        const auto* t = cep::find_tracker_traits(impl);
        return t ? t->caps : cep::SharerTrackerCaps{};
    }

    cep::SharerTrackerBehavior behavior_of(cep::TrackerImpl impl) {
        const auto* t = cep::find_tracker_traits(impl);
        return t ? t->behavior : cep::SharerTrackerBehavior{};
    }

    /// 读 delta spec:**双态**(change 目录内 → main specs → 归档件)。
    /// 归档会把 `openspec/changes/<name>/specs/<cap>/spec.md` 搬到
    /// `openspec/changes/archive/<date>-<name>/specs/<cap>/spec.md` 并把 delta 并入 main spec,
    /// 断言必须两态都成立 —— 否则归档当天用例自己就红了。
    std::string read_capability_spec(const std::string& capability) {
        namespace fs = std::filesystem;
        const std::string change = "cpptlm-cep-directory-ordering-plane";
        const std::vector<std::string> direct{
            "openspec/changes/" + change + "/specs/" + capability + "/spec.md",
            "openspec/specs/" + capability + "/spec.md",
        };
        for (const auto& rel : direct) {
            const std::string text = read_repo_file(rel);
            if (!text.empty())
                return text;
        }
        const fs::path arch = fs::path(CPPTLM_SOURCE_DIR) / "openspec/changes/archive";
        std::error_code ec;
        if (fs::is_directory(arch, ec)) {
            for (const auto& e : fs::directory_iterator(arch, ec)) {
                if (!e.is_directory())
                    continue;
                if (e.path().filename().string().find(change) == std::string::npos)
                    continue;
                const fs::path sp = e.path() / "specs" / capability / "spec.md";
                std::error_code ec2;
                if (fs::exists(sp, ec2)) {
                    std::ifstream in(sp);
                    std::ostringstream ss;
                    ss << in.rdbuf();
                    return ss.str();
                }
            }
        }
        return {};
    }

    /// FullMap 行的期望值(ADR-CEP-04 §2 决策 3 表 + §4 表首行)
    cep::SharerTrackerCaps fullmap_caps_expected() {
        return cep::SharerTrackerCaps{.scope = cep::Scope::SYSTEM,
                                      .completeness = cep::Completeness::EXACT,
                                      .authority = cep::Authority::GLOBAL,
                                      .aggregation_at = cep::AggregationAt::HOME};
    }

} // namespace

// ═════════════════════════════════════════════════════════════════════
// Scenario 1:接口面恰好 4 个方法,命名与签名逐字对齐 ADR-CEP-04 §3
// ═════════════════════════════════════════════════════════════════════
namespace {
    /// 成员指针 → **函数类型**(去类部分)—— 用于比对「签名逐字一致」而与类无关。
    /// ⚠️ `void (D::*)(...)` 与 `void (B::*)(...)` 是**不同类型**(即使签名相同)
    ///    ⇒ 必须去类部分再比。
    template <class MPtr> struct MemberFnType;
    template <class C, class R, class... A> struct MemberFnType<R (C::*)(A...)> {
        using type = R(A...);
    };
} // namespace

TEST_CASE("CEP SharerTracker: 接口恰好 4 个方法且签名逐字对齐", "[cep][sharer-tracker]") {
    using LookupSig = void (cep::SharerTrackerIf::*)(std::uint64_t, cep::Intent, cep::LookupResult&,
                                                     cep::LocalView&, cep::LookupHazard&);
    using BeginSig =
        void (cep::SharerTrackerIf::*)(std::uint64_t, cep::responder_set_t, cep::snoop_handle_t&);
    using FoldSig =
        void (cep::SharerTrackerIf::*)(cep::snoop_handle_t, cep::node_id_t, cep::SnoopState, bool,
                                       bool, cep::responder_set_t&, cep::MergedState&);
    using ObserveSig =
        void (cep::SharerTrackerIf::*)(std::uint64_t, cep::node_id_t, cep::SnoopState);

    CHECK(std::is_same_v<decltype(&cep::SharerTrackerIf::lookup), LookupSig>);
    CHECK(std::is_same_v<decltype(&cep::SharerTrackerIf::snoop_begin), BeginSig>);
    CHECK(std::is_same_v<decltype(&cep::SharerTrackerIf::snoop_fold), FoldSig>);
    CHECK(std::is_same_v<decltype(&cep::SharerTrackerIf::observe_snoop), ObserveSig>);

    // 「恰好 4 个」的机检:虚成员计数 = 4 方法 + 1 虚析构
    const std::string code = strip_comments(read_repo_file("include/tlm_legacy/cep/sharer_tracker.hh"));
    REQUIRE(!code.empty());
    CHECK(count_member_virtuals(code) == 5);

    // intent 的 4 个规范值(替代协议 opcode)
    CHECK(static_cast<int>(cep::Intent::want_read) == 0);
    CHECK(static_cast<int>(cep::Intent::want_own) == 2);
    CHECK(static_cast<int>(cep::Intent::evict) == 3);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 2:caps descriptor 4 属性 + ResponderSet 64-bit + bit→node 显式映射
// ═════════════════════════════════════════════════════════════════════
TEST_CASE("CEP SharerTracker: caps 4 属性 / ResponderSet 64-bit / bit→node 映射",
          "[cep][sharer-tracker]") {
    // ① 4 个字段名由**指定初始化**机检(字段改名/删除 ⇒ 编译失败)
    const cep::SharerTrackerCaps caps{.scope = cep::Scope::SYSTEM,
                                      .completeness = cep::Completeness::EXACT,
                                      .authority = cep::Authority::GLOBAL,
                                      .aggregation_at = cep::AggregationAt::HOME};
    CHECK(caps == fullmap_caps_expected());
    // ② 4 × 1 字节(加第 5 个属性会改变尺寸)
    static_assert(sizeof(cep::SharerTrackerCaps) == 4, "caps 必须恰为 4 个 1-byte 枚举字段");

    // ③ ResponderSet 编译期锁 64-bit
    static_assert(sizeof(cep::responder_set_t) == 8, "ResponderSet 必须为 64-bit bitmask");

    // ④ bit→node 显式映射:bit 0 = SDMA;4 个已知节点构成双射
    CHECK(cep::responder_node_of(0) == cep::kNodeIdSdma);
    CHECK(cep::responder_bit_of(cep::kNodeIdSdma) == 0u);
    CHECK(mask(cep::kNodeIdSdma) == 1u);
    for (const cep::node_id_t id :
         {cep::kNodeIdSdma, cep::kNodeIdVram, cep::kNodeIdGmmu, cep::kNodeIdPcie}) {
        const unsigned b = cep::responder_bit_of(id);
        CHECK(b < cep::kResponderMappedBits);
        CHECK(cep::responder_node_of(b) == id); // 双向一致
    }
    // ④-b **满射判据**(per `ADR-CEP-21` S1-4 · 台账 Entry #423):
    //     对 [0, kResponderMappedBits) 的**每一个** bit:① 必映射到有效 node
    //     ② 该 node 的 bit 必须回到原值(双向自洽)。
    //     ⚠️ **本判据随 `kResponderMappedBits` 自动覆盖新位**(上面的 initializer list 不会);
    //     ⚠️ **仅在 `kResponderMappedBits > 4` 时有增量判别力** —— 当前 = 4 ⇒ 与上面
    //        的 4 个具体 node 断言**等价**(⛔ 不得据此宣称「今日新增了覆盖」)。
    //     ⚠️ ⛔ 本判据**不替代**上面的 bit↔具体 node 断言 —— 满射只证**双射自洽**,
    //        不钉 bit→具体 node(置换两个表项仍绿)。
    for (std::size_t b = 0; b < cep::kResponderMappedBits; ++b) {
        INFO("满射判据 bit #" << b);
        CHECK(cep::responder_node_of(b) != cep::kInvalidNode);
        CHECK(cep::responder_bit_of(cep::responder_node_of(b)) == b);
    }

    // 未映射节点 ⇒ 位号为 kNoBit、掩码为 0(不得静默映射到某个位)
    CHECK(cep::responder_bit_of(cep::kInvalidNode) == cep::kNoBit);
    CHECK(mask(cep::kInvalidNode) == 0u);

    // 未映射节点写目录 = 显式 no-op(不得把它「就近」塞进某个已映射位)
    cep::FullMapDirectory dir;
    dir.set_sharer(0xA000, cep::kInvalidNode, cep::SnoopState::S);
    CHECK(dir.view_of(0xA000).sharers == 0u);
    CHECK(dir.view_of(0xA000).dirty == 0u);
    // no-op 必须彻底:不得留下 sharers == dirty == 0 的**可见空条目**
    // (否则与「该地址从未出现过」在 view_of 上无法区分)
    CHECK(!dir.view_of(0xA000).valid);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 3:6 实现 × (4 caps + 2 behavior) 数据级自洽
//   (2026-10-29 per `ADR-CEP-04 §13` 的 R-1 裁决:新增第 6 种 `HierarchicalDirectory`
//    + `AggregationAt::HIERARCHICAL` —— 原 5 行 ⇒ 6 行)
// ═════════════════════════════════════════════════════════════════════
TEST_CASE("CEP SharerTracker: 6 实现 × caps/behavior 数据表自洽", "[cep][sharer-tracker]") {
    CHECK(cep::kTrackerTraits.size() == 6);

    // FullMap 行(ADR §2 决策 3 表 + §4 表首行)
    CHECK(caps_of(cep::TrackerImpl::FullMapDirectory) == fullmap_caps_expected());
    CHECK(behavior_of(cep::TrackerImpl::FullMapDirectory).hazard_under_contention ==
          cep::LookupHazard::STALL);
    CHECK(behavior_of(cep::TrackerImpl::FullMapDirectory).broadcast_fallback == false);

    // SparseSnoopFilter / DcohSymmetric 是 CONSERVATIVE(宁多探不漏探)
    CHECK(caps_of(cep::TrackerImpl::SparseSnoopFilter).completeness ==
          cep::Completeness::CONSERVATIVE);
    CHECK(caps_of(cep::TrackerImpl::DcohSymmetric).completeness == cep::Completeness::CONSERVATIVE);
    CHECK(caps_of(cep::TrackerImpl::DcohSymmetric).authority == cep::Authority::LOCAL_HINT);

    // DcohSymmetric 的 aggregation_at = **HOME**(聚合点**恒为 home**)。
    // ⚠️ **2026-11-02 收紧**(per 台账 Entry #154 + `ADR-CEP-04` 第 3 则 SU):
    //    原断言是**二元**(`∈ {REQUESTER, HOME}`)⇒ 允许 `REQUESTER` 混过 ⇒
    //    该分支已被**公开来源反证** ⇒ 断言**收紧**为**单值** `== HOME`。
    const auto dcoh_agg = caps_of(cep::TrackerImpl::DcohSymmetric).aggregation_at;
    CHECK(dcoh_agg == cep::AggregationAt::HOME);

    // TreeManager:向上递归 ⇒ CHAIN 而非 STALL(与 FullMap 的区别点)
    CHECK(behavior_of(cep::TrackerImpl::TreeManager).hazard_under_contention ==
          cep::LookupHazard::CHAIN);
    CHECK(caps_of(cep::TrackerImpl::TreeManager).aggregation_at == cep::AggregationAt::TREE_PARENT);

    // BroadcastNull:无状态 ⇒ 无 hazard
    CHECK(behavior_of(cep::TrackerImpl::BroadcastNull).hazard_under_contention ==
          cep::LookupHazard::NONE);

    // HierarchicalDirectory(第 6 种,per `ADR-CEP-04 §13` 的 R-1 裁决):
    //   EXACT + GLOBAL,但 `aggregation_at` 是**多级** —— HOME(单点)/ TREE_PARENT(单父)
    //   都表达不了「三级目录」⇒ 新枚举值 `HIERARCHICAL`。
    {
        const auto caps = caps_of(cep::TrackerImpl::HierarchicalDirectory);
        CHECK(caps.scope == cep::Scope::SYSTEM);
        CHECK(caps.completeness == cep::Completeness::EXACT);
        CHECK(caps.authority == cep::Authority::GLOBAL);
        CHECK(caps.aggregation_at == cep::AggregationAt::HIERARCHICAL);
        // EXACT ⇒ 与 FullMapDirectory 同款:无 broadcast fallback、STALL 而非 CHAIN
        CHECK(behavior_of(cep::TrackerImpl::HierarchicalDirectory).broadcast_fallback == false);
        CHECK(behavior_of(cep::TrackerImpl::HierarchicalDirectory).hazard_under_contention ==
              cep::LookupHazard::STALL);
        // ⚠️ **多级聚合不得退化成单级**:既有 4 个取值仍各自可达(否则「多级」无处表达)
        CHECK(caps_of(cep::TrackerImpl::FullMapDirectory).aggregation_at ==
              cep::AggregationAt::HOME);
        CHECK(caps_of(cep::TrackerImpl::TreeManager).aggregation_at ==
              cep::AggregationAt::TREE_PARENT);
    }

    // 数据级自洽:6 行 name 唯一;合法实现不声明 PARTIAL(决策 2:无兜底的 PARTIAL = 失效实例)
    std::set<std::string> names;
    for (const auto& t : cep::kTrackerTraits) {
        names.insert(t.name);
        CHECK(t.caps.completeness != cep::Completeness::PARTIAL);
        REQUIRE(cep::find_tracker_traits(t.impl) != nullptr);
        CHECK(cep::find_tracker_traits(t.impl)->caps == t.caps);
    }
    CHECK(names.size() == 6);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 4:FullMapDirectory 的 lookup 语义
// ═════════════════════════════════════════════════════════════════════
TEST_CASE("CEP SharerTracker: FullMapDirectory lookup 语义", "[cep][sharer-tracker]") {
    cep::FullMapDirectory dir;
    const std::uint64_t addr = 0x1000;
    dir.set_sharer(addr, cep::kNodeIdSdma, cep::SnoopState::S);
    dir.set_sharer(addr, cep::kNodeIdVram, cep::SnoopState::E);

    cep::LookupResult result = cep::LookupResult::BROADCAST;
    cep::LocalView view;
    cep::LookupHazard hazard = cep::LookupHazard::CHAIN;
    dir.lookup(addr, cep::Intent::want_write, result, view, hazard);

    CHECK(result == cep::LookupResult::ANSWER_HERE);
    CHECK(hazard == cep::LookupHazard::NONE);
    CHECK(view.valid);
    CHECK(view.sharers == (mask(cep::kNodeIdSdma) | mask(cep::kNodeIdVram)));
    CHECK(view.dirty == 0u);
    CHECK(view.forward_to == cep::kInvalidNode);

    // caps 与实现逐项对齐:EXACT / 无广播兜底 / 争用时 STALL
    CHECK(dir.caps.completeness == cep::Completeness::EXACT);
    CHECK(dir.caps == caps_of(cep::TrackerImpl::FullMapDirectory));
    CHECK(dir.behavior.broadcast_fallback == false);
    CHECK(dir.behavior.hazard_under_contention == cep::LookupHazard::STALL);

    // dirty 持有者 + want_read ⇒ FORWARD_TO(取数走 cache-to-cache)
    const std::uint64_t dirty_addr = 0x2000;
    dir.set_sharer(dirty_addr, cep::kNodeIdGmmu, cep::SnoopState::M);
    dir.lookup(dirty_addr, cep::Intent::want_read, result, view, hazard);
    CHECK(result == cep::LookupResult::FORWARD_TO);
    CHECK(view.forward_to == cep::kNodeIdGmmu);
    CHECK(view.dirty == mask(cep::kNodeIdGmmu));

    // 输入改变 ⇒ 输出改变(同地址,只换 intent)
    dir.lookup(dirty_addr, cep::Intent::want_write, result, view, hazard);
    CHECK(result == cep::LookupResult::ANSWER_HERE);
    CHECK(view.forward_to == cep::kInvalidNode);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 5:snoop begin → fold → RetireOnZeroPending(mask 单调递减)
// ═════════════════════════════════════════════════════════════════════
TEST_CASE("CEP SharerTracker: snoop begin/fold 生命周期", "[cep][sharer-tracker]") {
    cep::FullMapDirectory dir;
    cep::responder_set_t remaining = 0;
    cep::MergedState merged = cep::SnoopState::I;

    // ── 序列 1:两个 responder ──
    cep::snoop_handle_t h = 0;
    dir.snoop_begin(0x3000, mask(cep::kNodeIdSdma) | mask(cep::kNodeIdVram), h);
    REQUIRE(h != 0);
    CHECK(dir.inflight_count() == 1);

    dir.snoop_fold(h, cep::kNodeIdSdma, cep::SnoopState::S, false, false, remaining, merged);
    CHECK(remaining == mask(cep::kNodeIdVram));
    CHECK(merged == cep::SnoopState::S);
    CHECK(dir.inflight_count() == 1);

    dir.snoop_fold(h, cep::kNodeIdVram, cep::SnoopState::M, true, true, remaining, merged);
    CHECK(remaining == 0u);
    CHECK(merged == cep::SnoopState::M);
    CHECK(dir.inflight_count() == 0); // remaining == 0 ⇔ RetireOnZeroPending
    CHECK(dir.event_count(cep::LifecycleEvent::RetireOnZeroPending) == 1);

    // ── 序列 2:单 responder(同一台机器的另一实例)──
    cep::FullMapDirectory dir2;
    cep::snoop_handle_t h2 = 0;
    dir2.snoop_begin(0x4000, mask(cep::kNodeIdGmmu), h2);
    dir2.snoop_fold(h2, cep::kNodeIdGmmu, cep::SnoopState::E, true, true, remaining, merged);
    CHECK(remaining == 0u);
    CHECK(merged == cep::SnoopState::M);

    // ── dirty 但未带数据:不升 M(数据须走 forward_data 槽,per ArchForge VC-R2)──
    cep::FullMapDirectory dir3;
    cep::snoop_handle_t h3 = 0;
    dir3.snoop_begin(0x5000, mask(cep::kNodeIdSdma), h3);
    dir3.snoop_fold(h3, cep::kNodeIdSdma, cep::SnoopState::S, true, false, remaining, merged);
    CHECK(merged == cep::SnoopState::S);

    // ── 未知 handle:显式哨兵(全 1 + I),不是静默成功 ──
    dir3.snoop_fold(0xBEEFu, cep::kNodeIdSdma, cep::SnoopState::M, true, true, remaining, merged);
    CHECK(remaining == ~cep::responder_set_t{0});
    CHECK(merged == cep::SnoopState::I);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 6:同地址并发 lookup ⇒ hazard 按 caps 表返回 STALL
// ═════════════════════════════════════════════════════════════════════
TEST_CASE("CEP SharerTracker: 同地址并发 lookup 返回 STALL", "[cep][sharer-tracker]") {
    cep::FullMapDirectory dir;
    const std::uint64_t addr = 0x6000;
    dir.set_sharer(addr, cep::kNodeIdSdma, cep::SnoopState::S);

    cep::LookupResult r1 = cep::LookupResult::BROADCAST;
    cep::LocalView v1;
    cep::LookupHazard hz1 = cep::LookupHazard::CHAIN;
    dir.lookup(addr, cep::Intent::want_read, r1, v1, hz1);
    CHECK(hz1 == cep::LookupHazard::NONE);
    CHECK(v1.valid);

    // snoop 在飞 ⇒ 第二次同地址 lookup 必须 STALL(不是 NONE,也不是 CHAIN)
    cep::snoop_handle_t h = 0;
    dir.snoop_begin(addr, mask(cep::kNodeIdSdma), h);
    cep::LookupResult r2 = cep::LookupResult::BROADCAST;
    cep::LocalView v2;
    cep::LookupHazard hz2 = cep::LookupHazard::NONE;
    dir.lookup(addr, cep::Intent::want_read, r2, v2, hz2);
    CHECK(hz2 == cep::LookupHazard::STALL);
    CHECK(hz2 != cep::LookupHazard::CHAIN);
    CHECK(v2.valid == false); // hazard != NONE ⇒ view 无意义

    // 与 caps 表一致
    CHECK(dir.behavior.hazard_under_contention == hz2);

    // snoop 完成后 hazard 回到 NONE(输入改变 ⇒ 输出改变)
    cep::responder_set_t remaining = 0;
    cep::MergedState merged = cep::SnoopState::I;
    dir.snoop_fold(h, cep::kNodeIdSdma, cep::SnoopState::I, false, false, remaining, merged);
    REQUIRE(remaining == 0u);
    dir.lookup(addr, cep::Intent::want_read, r2, v2, hz2);
    CHECK(hz2 == cep::LookupHazard::NONE);
    CHECK(v2.valid);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 7:INV-CEP-04-IC2 幂等 + IC3 五事件名与顺序
// ═════════════════════════════════════════════════════════════════════
// INV-CARRIER: INV-CEP-04-IC2
// 变红理由(per ADR-CEP-06 SU#4 规则 B):同参 lookup 返回不同 ⇒ 红
// ⛔ 短式 id 已在本标题消除 ⇒ 目标唯一
TEST_CASE("CEP SharerTracker: IC2 幂等 + IC3 生命周期事件", "[cep][sharer-tracker]") {
    cep::FullMapDirectory dir;
    const std::uint64_t addr = 0x7000;
    dir.set_sharer(addr, cep::kNodeIdSdma, cep::SnoopState::S);

    // ── IC2:lookup 同参同返 ──
    cep::LookupResult ra = cep::LookupResult::BROADCAST, rb = cep::LookupResult::BROADCAST;
    cep::LocalView va, vb;
    cep::LookupHazard ha = cep::LookupHazard::CHAIN, hb = cep::LookupHazard::CHAIN;
    dir.lookup(addr, cep::Intent::want_read, ra, va, ha);
    dir.lookup(addr, cep::Intent::want_read, rb, vb, hb);
    CHECK(ra == rb);
    CHECK(ha == hb);
    CHECK(va == vb);

    // ── IC2:snoop_begin 重复调用返回同一 handle ──
    //    期望集取两个 responder ⇒ 首次 fold 不会 retire(否则第二次 fold 打的是失效 handle,
    //    那属于**协议错误**而非幂等场景)
    cep::snoop_handle_t h1 = 0, h2 = 0;
    const cep::responder_set_t exp = mask(cep::kNodeIdSdma) | mask(cep::kNodeIdVram);
    dir.snoop_begin(addr, exp, h1);
    dir.snoop_begin(addr, exp, h2);
    CHECK(h1 == h2);
    CHECK(dir.inflight_count() == 1);

    // 期望集**不同**的重复 begin ⇒ 拒绝(handle = 0),不得新建第二条 pending
    cep::snoop_handle_t h3 = 0xFFFF;
    dir.snoop_begin(addr, mask(cep::kNodeIdGmmu), h3);
    CHECK(h3 == 0);
    CHECK(dir.inflight_count() == 1); // 无泄漏

    // ── IC2:snoop_fold 重复 fold 不重复扣减 ──
    cep::responder_set_t rem_a = 0, rem_b = 0;
    cep::MergedState m_a = cep::SnoopState::I, m_b = cep::SnoopState::I;
    dir.snoop_fold(h1, cep::kNodeIdSdma, cep::SnoopState::S, false, false, rem_a, m_a);
    const auto decrements_before = dir.event_count(cep::LifecycleEvent::DecrementOnSnoopFold);
    dir.snoop_fold(h1, cep::kNodeIdSdma, cep::SnoopState::S, false, false, rem_b, m_b);
    CHECK(rem_a == rem_b);
    CHECK(m_a == m_b);
    CHECK(rem_a == mask(cep::kNodeIdVram)); // 只扣了一次
    CHECK(dir.event_count(cep::LifecycleEvent::DecrementOnSnoopFold) == decrements_before);
    CHECK(dir.inflight_count() == 1); // 仍在飞(VRAM 未应答)

    // ── IC2:observe_snoop 幂等(同 from_node 连续两次 ⇒ 同一投影)──
    cep::FullMapDirectory obs;
    obs.observe_snoop(0x8000, cep::kNodeIdVram, cep::SnoopState::M);
    const cep::LocalView before = obs.peer_view_of(0x8000);
    obs.observe_snoop(0x8000, cep::kNodeIdVram, cep::SnoopState::M);
    CHECK(before == obs.peer_view_of(0x8000));
    CHECK(before.sharers == mask(cep::kNodeIdVram));
    CHECK(before.dirty == mask(cep::kNodeIdVram));

    // ── IC3:5 个事件名逐字一致 + 时序(allocate 在 merge 之前,decrement 在 retire 之前)──
    REQUIRE(cep::kLifecycleEventNames.size() == 5);
    CHECK(std::string(cep::lifecycle_event_name(cep::LifecycleEvent::AllocateOnFirstForward)) ==
          "allocate-on-first-forward");
    CHECK(std::string(cep::lifecycle_event_name(cep::LifecycleEvent::MergeOnSnoopBegin)) ==
          "merge-on-snoop-begin");
    CHECK(std::string(cep::lifecycle_event_name(cep::LifecycleEvent::DecrementOnSnoopFold)) ==
          "decrement-on-snoop-fold");
    CHECK(std::string(cep::lifecycle_event_name(cep::LifecycleEvent::RetireOnZeroSharers)) ==
          "retire-on-zero-sharers");
    CHECK(std::string(cep::lifecycle_event_name(cep::LifecycleEvent::RetireOnZeroPending)) ==
          "retire-on-zero-pending");

    // 时序:在同一实例上按脚本跑一遍,事件序列必须按契约序出现
    cep::FullMapDirectory seq;
    cep::LookupResult r = cep::LookupResult::BROADCAST;
    cep::LocalView v;
    cep::LookupHazard hz = cep::LookupHazard::CHAIN;
    seq.lookup(0x9000, cep::Intent::want_read, r, v, hz); // allocate
    cep::snoop_handle_t hs = 0;
    seq.snoop_begin(0x9000, mask(cep::kNodeIdSdma), hs); // merge
    cep::responder_set_t rem = 0;
    cep::MergedState mm = cep::SnoopState::I;
    seq.snoop_fold(hs, cep::kNodeIdSdma, cep::SnoopState::I, false, false, rem,
                   mm); // decrement + retire
    REQUIRE(rem == 0u);

    const auto& ev = seq.events();
    REQUIRE(ev.size() >= 4);
    CHECK(ev[0] == cep::LifecycleEvent::AllocateOnFirstForward);
    CHECK(ev[1] == cep::LifecycleEvent::MergeOnSnoopBegin);
    CHECK(ev[2] == cep::LifecycleEvent::DecrementOnSnoopFold);
    CHECK(ev.back() == cep::LifecycleEvent::RetireOnZeroPending);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 8:禁用 API 去注释静态扫描(+ 正控)
// ═════════════════════════════════════════════════════════════════════
TEST_CASE("CEP SharerTracker: 禁用 API 零出现(去注释 + 正控)", "[cep][sharer-tracker]") {
    const std::string code = strip_comments(read_repo_file("include/tlm_legacy/cep/sharer_tracker.hh"));
    REQUIRE(!code.empty());

    CHECK(code.find("snoop_complete") == std::string::npos);
    CHECK(code.find("subscribe_remote_snoop") == std::string::npos);
    CHECK(code.find("is_distributed") == std::string::npos);
    CHECK(code.find("sharer_bitmap") == std::string::npos);

    // 正控 1:同一机制必须能命中确实存在的标识符(否则「零命中」可能只是扫了个空串)
    CHECK(code.find("observe_snoop") != std::string::npos);
    CHECK(code.find("snoop_begin") != std::string::npos);

    // 正控 2:注释被剥掉,但**代码里**的同名 token 必须被抓到
    const std::string probe =
        strip_comments("// snoop_complete 在注释里\nvoid snoop_complete();\n");
    CHECK(probe.find("snoop_complete") != std::string::npos);
    CHECK(strip_comments("// snoop_complete only in comment\n").find("snoop_complete") ==
          std::string::npos);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 9:其余 4 实现只做声明层断言(deferred);
//             `HierarchicalDirectory` **已不在** deferred 名单里(第 6 种行为实现)
// ═════════════════════════════════════════════════════════════════════
// ⚠️ 2026-10-30 更新(队列 #9):此前本 case 断言「非 FullMap 的实现都只有声明层」——
//    该口径在 `HierarchicalDirectory` 落地后**已不成立**(它是第 2 个**行为**实现)。
//    ⇒ 判据改为**双向**:
//      · 4 个 deferred 实现 ⇒ 只有声明层(无 class 定义)
//      · `HierarchicalDirectory` ⇒ **必须**有 class 定义 + 是 `SharerTrackerIf` 派生
//    (单向断言会**空转**:一旦所有实现都落地,「非 FullMap 无 class」不再有鉴别力)
// ⚠️ 2026-11-02(per 台账 Entry #167):标题与注释**订正** —— `TreeManager`(队列 #11)与
//    `DcohSymmetric`(队列 #12)的**行为实现已落地**,只是落在**独立头**(层级纪律:
//    协议专有行为类不定义在协议无关的 `sharer_tracker.hh` 内)。
//    ⇒ 本 case 的真不变量**不是**「未落地」,而是「**不在通用头内定义**」;
//    ⇒ 真正仍 deferred 的只剩 `BroadcastNull`。
TEST_CASE("CEP SharerTracker: 协议专有行为类不定义在通用头内(BroadcastNull 仍 deferred)",
          "[cep][sharer-tracker]") {
    const std::string code = strip_comments(read_repo_file("include/tlm_legacy/cep/sharer_tracker.hh"));
    REQUIRE(!code.empty());

    // ── (a) 3 个实现的**声明层行**在表里,但**本头文件内不得**有它们的类定义 ──
    // ⚠️ 2026-11-01 更新(队列 #10 实现层):`SparseSnoopFilter` **已落地**行为实现 ⇒
    //    从本名单**移出**(该名单必须随实现落地而收缩,否则守门判据失真)。
    // ⚠️ 2026-11-02(per 台账 Entry #167):`TreeManager` / `DcohSymmetric` 的**行为实现已落地**
    //    但落**独立头** ⇒ 断言**不变**(本头文件内不得出现其类定义 = **层级纪律回归锁**),
    //    ⚠️ 它们的缺席**不**等于「行为未落地」。真 deferred 只有 `BroadcastNull`。
    for (const char* name : {"DcohSymmetric", "TreeManager", "BroadcastNull"}) {
        INFO("impl declared in traits only (not defined in this header): " << name);
        CHECK(code.find(std::string("\"") + name + "\"") != std::string::npos);
        CHECK(code.find(std::string("class ") + name) == std::string::npos);
        CHECK(code.find(std::string("struct ") + name) == std::string::npos);
    }

    // ── (b) `HierarchicalDirectory`:**反向**断言 —— 必须有行为实现 ─────────────
    //    纯负向断言(「4 个没有 class」)若不加这条,实现全落地后判据仍绿 ⇒ 空转。
    INFO("behavior impl: HierarchicalDirectory");
    CHECK(code.find("class HierarchicalDirectory") != std::string::npos);
    // 编译期佐证:它确实是 `SharerTrackerIf` 的派生(= 有 4 方法行为面,而非只声明)
    static_assert(std::is_base_of_v<cep::SharerTrackerIf, cep::HierarchicalDirectory>,
                  "HierarchicalDirectory 必须是 SharerTrackerIf 的派生类");
    // 行为面有**可观测差异**(多级聚合),不是空壳
    CHECK(code.find("aggregate_view_at") != std::string::npos);
    CHECK(code.find("lookup_scoped") != std::string::npos);

    // ── (b2) `SparseSnoopFilter`:**反向**断言 —— 必须是行为实现(队列 #10 实现层)──
    //    ⚠️ 与 `HierarchicalDirectory` 同型:纯负向断言(「deferred 无 class」)在实现落地后
    //    会**空转** ⇒ 每落地一个实现,SHALL 补一条**反向**断言。
    INFO("behavior impl: SparseSnoopFilter");
    CHECK(code.find("class SparseSnoopFilter") != std::string::npos);
    static_assert(std::is_base_of_v<cep::SharerTrackerIf, cep::SparseSnoopFilter>,
                  "SparseSnoopFilter 必须是 SharerTrackerIf 的派生类");
    // 行为面有**可观测差异**:CONSERVATIVE ⇒ **永不** `ANSWER_HERE`
    // (EXACT 目录能答「没有其他 sharer」,它不能)⇒ 二者可判别
    CHECK(code.find("SparseSnoopFilter") != std::string::npos);
    CHECK(code.find("possible_sharer_count") != std::string::npos);

    // ── (c) 只有 **3** 个行为实现(其余 3 仍是声明层)────────────────────────
    CHECK(std::is_base_of_v<cep::SharerTrackerIf, cep::FullMapDirectory>);
    CHECK(std::is_base_of_v<cep::SharerTrackerIf, cep::HierarchicalDirectory>);
    CHECK(std::is_base_of_v<cep::SharerTrackerIf, cep::SparseSnoopFilter>);

    // deferred 的登记必须可在 spec 里查到(不是只在本文件的注释里);
    // 读取走双态(change 目录 → main specs → 归档件),归档前后都必须绿
    const std::string spec = read_capability_spec("cep-sharer-tracker-base");
    REQUIRE(!spec.empty());
    CHECK(spec.find("只做声明层断言") != std::string::npos);
    CHECK(spec.find("deferred") != std::string::npos);
}

// ═════════════════════════════════════════════════════════════════════
// Scenario 10:状态机边界(handle 空间满 / 未映射 expected / 伪 retire)
// ═════════════════════════════════════════════════════════════════════
// 这四条是同批 critic 评审实测出的真缺陷,每条都配「拒绝/不触发」负向 + 一个正控
// (纯负向断言无正控 = 判据可能根本没生效)。
TEST_CASE("CEP SharerTracker: 状态机边界(handle 满 / 未映射位 / 伪 retire)",
          "[cep][sharer-tracker]") {
    // ① handle 空间满 ⇒ 拒绝新 snoop,不得覆盖存活条目。
    //    16-bit 是 ADR-CEP-04 的 RTL 契约,不可 widen ⇒ 只能探测 + 拒绝。
    {
        cep::FullMapDirectory dir;
        std::size_t accepted = 0;
        for (std::uint64_t a = 1; a <= cep::FullMapDirectory::kHandleSpace; ++a) {
            cep::snoop_handle_t h = 0;
            dir.snoop_begin(a, mask(cep::kNodeIdVram), h);
            if (h != 0)
                ++accepted;
        }
        CHECK(accepted == cep::FullMapDirectory::kHandleSpace);
        CHECK(dir.inflight_count() == cep::FullMapDirectory::kHandleSpace);

        cep::snoop_handle_t overflow = 0;
        dir.snoop_begin(999999, mask(cep::kNodeIdVram), overflow);
        CHECK(overflow == 0);      // 满表 ⇒ 拒绝
        CHECK(dir.is_inflight(1)); // 最老条目仍活着(旧实现会把它覆盖成 handle=1)
        CHECK(dir.inflight_count() == cep::FullMapDirectory::kHandleSpace);
    }

    // ② expected_responders 含未映射位(bits 4..63)⇒ 拒绝。
    //    那些位永远无法被 snoop_fold 扣减 ⇒ snoop 永不 retire ⇒ 地址永久 STALL。
    {
        cep::FullMapDirectory dir;
        cep::snoop_handle_t h = 0xFFFF;
        dir.snoop_begin(0x1000, mask(cep::kNodeIdSdma) | (cep::responder_set_t{1} << 5), h);
        CHECK(h == 0);
        CHECK(!dir.is_inflight(0x1000));

        cep::LookupResult result = cep::LookupResult::ANSWER_HERE;
        cep::LocalView view;
        cep::LookupHazard hazard = cep::LookupHazard::STALL;
        dir.lookup(0x1000, cep::Intent::want_read, result, view, hazard);
        CHECK(hazard == cep::LookupHazard::NONE); // 未被永久 STALL

        // 正控:只含已映射位 ⇒ 接受
        cep::snoop_handle_t ok = 0;
        dir.snoop_begin(0x2000, mask(cep::kNodeIdSdma), ok);
        CHECK(ok != 0);
        CHECK(dir.is_inflight(0x2000));
    }

    // ③ clear 一个「本非 sharer」的节点不得伪触发 RetireOnZeroSharers。
    //    lookup 会 Allocate 一个 sharers == dirty == 0 的空条目;旧实现在它上面清一次
    //    就满足 0/0 条件 ⇒ 事件流出现 Allocate → Retire,而全程无 sharer 存在。
    {
        cep::FullMapDirectory dir;
        cep::LookupResult result = cep::LookupResult::ANSWER_HERE;
        cep::LocalView view;
        cep::LookupHazard hazard = cep::LookupHazard::NONE;
        dir.lookup(0xB000, cep::Intent::want_read, result, view, hazard);

        const auto before = dir.event_count(cep::LifecycleEvent::RetireOnZeroSharers);
        dir.clear_sharer(0xB000, cep::kNodeIdVram);
        CHECK(dir.event_count(cep::LifecycleEvent::RetireOnZeroSharers) == before);
        CHECK(dir.view_of(0xB000).valid); // 空条目仍在(未被误删)

        // ④ 正控:真 retire 恰好 1 次(IC3 五事件里 RetireOnZeroSharers 此前零行为覆盖)
        dir.set_sharer(0xC000, cep::kNodeIdVram, cep::SnoopState::S);
        REQUIRE(dir.view_of(0xC000).valid);
        const auto b2 = dir.event_count(cep::LifecycleEvent::RetireOnZeroSharers);
        dir.clear_sharer(0xC000, cep::kNodeIdVram);
        CHECK(dir.event_count(cep::LifecycleEvent::RetireOnZeroSharers) == b2 + 1);
        CHECK(!dir.view_of(0xC000).valid); // retire 后条目消失
    }

    // ⑤ clear 未映射节点同样 no-op(不制造位、不改条目)
    {
        cep::FullMapDirectory dir;
        dir.set_sharer(0xD000, cep::kNodeIdGmmu, cep::SnoopState::S);
        REQUIRE(dir.view_of(0xD000).valid);
        dir.clear_sharer(0xD000, cep::kInvalidNode);
        CHECK(dir.view_of(0xD000).sharers == mask(cep::kNodeIdGmmu));
    }
}

// ═════════════════════════════════════════════════════════════════════
// B2 映射审计补断言(per 台账 Entry #232 · C1 裁决规则 B「载体有牙」)
// ═════════════════════════════════════════════════════════════════════

// INV-CARRIER: INV-CEP-04-IC6
TEST_CASE("CEP SharerTracker: IC6 —— 6 实现的 hazard 行为契约全字面收敛(NONE/STALL/CHAIN)",
          "[cep][sharer-tracker]") {
    // ① 类型层:6 个实现的 hazard 字段**共用同一个枚举类型**
    //    ⇒ 字面值**结构上**不可能各自漂移(各实现不可能自定义 hazard 枚举)
    for (const auto& tr : cep::kTrackerTraits) {
        INFO("实现的 hazard 字段类型必须统一为 cep::LookupHazard: " << tr.name);
        REQUIRE(std::is_same_v<decltype(tr.behavior.hazard_under_contention), cep::LookupHazard>);
    }

    // ② 值域层:每个实现只允许三个字面值之一
    for (const auto& tr : cep::kTrackerTraits) {
        const auto h = tr.behavior.hazard_under_contention;
        INFO("实现的 hazard 必须是 NONE/STALL/CHAIN 之一: " << tr.name);
        REQUIRE((h == cep::LookupHazard::NONE || h == cep::LookupHazard::STALL ||
                 h == cep::LookupHazard::CHAIN));
    }

    // ③ 逐实现字面值(**全 6 行**;此前 SparseSnoopFilter / DcohSymmetric 两行**未被断言**)
    REQUIRE(behavior_of(cep::TrackerImpl::FullMapDirectory).hazard_under_contention ==
            cep::LookupHazard::STALL);
    REQUIRE(behavior_of(cep::TrackerImpl::SparseSnoopFilter).hazard_under_contention ==
            cep::LookupHazard::STALL);
    REQUIRE(behavior_of(cep::TrackerImpl::DcohSymmetric).hazard_under_contention ==
            cep::LookupHazard::STALL);
    REQUIRE(behavior_of(cep::TrackerImpl::TreeManager).hazard_under_contention ==
            cep::LookupHazard::CHAIN);
    REQUIRE(behavior_of(cep::TrackerImpl::BroadcastNull).hazard_under_contention ==
            cep::LookupHazard::NONE);
    REQUIRE(behavior_of(cep::TrackerImpl::HierarchicalDirectory).hazard_under_contention ==
            cep::LookupHazard::STALL);
}

// INV-CARRIER: INV-CEP-04-IC3
TEST_CASE("CEP SharerTracker: IC3 —— 5 事件名唯一表 + 事件方法签名跨 6 实现一致",
          "[cep][sharer-tracker]") {
    // ① 5 个生命周期事件名来自**唯一一张表**(`kLifecycleEventNames`)
    //    ⇒ 任何实现都**不得**自带一份名字表(否则「事件名一致」会被各自漂移破坏)
    REQUIRE(cep::kLifecycleEventNames.size() == 5);
    for (std::size_t i = 0; i < cep::kLifecycleEventNames.size(); ++i) {
        INFO("生命周期事件名必须与唯一表逐字一致,index=" << i);
        REQUIRE(std::string(cep::lifecycle_event_name(static_cast<cep::LifecycleEvent>(i))) ==
                std::string(cep::kLifecycleEventNames[i]));
    }

    // ② 事件方法的签名:6 个实现**逐字**与接口一致
    //    (⇒ 「事件名 + 时序契约」的载体跨实现一致 —— 此前只断言了接口本身)
    //
    // ⚠️ **判据写法**:比对「成员指针的**函数类型**」(去类部分)而不是成员指针本身
    //    —— `void (D::*)(...)` 与 `void (B::*)(...)` **恒不同类型**(即使签名逐字相同)
    //    ⇒ 直接 `is_same_v` 成员指针会**恒红**(假红)。
    //    ⚠️ 也不用 `is_convertible_v<成员指针, 基类成员指针>`:它对**虚**成员函数的
    //    成员指针转换判定不可靠(GCC 上实测 false)。
    using IfLookup = typename MemberFnType<decltype(&cep::SharerTrackerIf::lookup)>::type;
    using IfBegin = typename MemberFnType<decltype(&cep::SharerTrackerIf::snoop_begin)>::type;
    using IfFold = typename MemberFnType<decltype(&cep::SharerTrackerIf::snoop_fold)>::type;
    using IfObserve = typename MemberFnType<decltype(&cep::SharerTrackerIf::observe_snoop)>::type;

    auto lookup_matches = []() {
        return std::is_same_v<typename MemberFnType<decltype(&cep::FullMapDirectory::lookup)>::type,
                              IfLookup> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::SparseSnoopFilter::lookup)>::type,
                   IfLookup> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::HierarchicalDirectory::lookup)>::type,
                   IfLookup> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::BroadcastNullTracker::lookup)>::type,
                   IfLookup> &&
               std::is_same_v<typename MemberFnType<decltype(&cep::DcohSymmetric::lookup)>::type,
                              IfLookup> &&
               std::is_same_v<typename MemberFnType<decltype(&cep::TreeManager::lookup)>::type,
                              IfLookup>;
    };
    auto begin_matches = []() {
        return std::is_same_v<
                   typename MemberFnType<decltype(&cep::FullMapDirectory::snoop_begin)>::type,
                   IfBegin> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::SparseSnoopFilter::snoop_begin)>::type,
                   IfBegin> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::HierarchicalDirectory::snoop_begin)>::type,
                   IfBegin> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::BroadcastNullTracker::snoop_begin)>::type,
                   IfBegin> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::DcohSymmetric::snoop_begin)>::type,
                   IfBegin> &&
               std::is_same_v<typename MemberFnType<decltype(&cep::TreeManager::snoop_begin)>::type,
                              IfBegin>;
    };
    auto fold_matches = []() {
        return std::is_same_v<
                   typename MemberFnType<decltype(&cep::FullMapDirectory::snoop_fold)>::type,
                   IfFold> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::SparseSnoopFilter::snoop_fold)>::type,
                   IfFold> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::HierarchicalDirectory::snoop_fold)>::type,
                   IfFold> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::BroadcastNullTracker::snoop_fold)>::type,
                   IfFold> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::DcohSymmetric::snoop_fold)>::type,
                   IfFold> &&
               std::is_same_v<typename MemberFnType<decltype(&cep::TreeManager::snoop_fold)>::type,
                              IfFold>;
    };
    auto observe_matches = []() {
        return std::is_same_v<
                   typename MemberFnType<decltype(&cep::FullMapDirectory::observe_snoop)>::type,
                   IfObserve> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::SparseSnoopFilter::observe_snoop)>::type,
                   IfObserve> &&
               std::is_same_v<typename MemberFnType<
                                  decltype(&cep::HierarchicalDirectory::observe_snoop)>::type,
                              IfObserve> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::BroadcastNullTracker::observe_snoop)>::type,
                   IfObserve> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::DcohSymmetric::observe_snoop)>::type,
                   IfObserve> &&
               std::is_same_v<
                   typename MemberFnType<decltype(&cep::TreeManager::observe_snoop)>::type,
                   IfObserve>;
    };

    INFO("6 个实现的 lookup 签名必须与接口逐字一致");
    REQUIRE(lookup_matches());
    INFO("6 个实现的 snoop_begin 签名必须与接口逐字一致");
    REQUIRE(begin_matches());
    INFO("6 个实现的 snoop_fold 签名必须与接口逐字一致");
    REQUIRE(fold_matches());
    INFO("6 个实现的 observe_snoop 签名必须与接口逐字一致");
    REQUIRE(observe_matches());
}

// ── INV-CEP-04-IC1:caps struct 字段值必须 ∈ enum 字面值 ───────────────
// 判据(per `ADR-CEP-04 §2 决策 3` 表下方的不变量):`SharerTrackerCaps` 的 4 个字段
//   **必须**是 enum 类型(`Scope` / `Completeness` / `Authority` / `AggregationAt`),
//   且每个实现的取值**必须**落在对应 enum 的**已声明枚举子集**内。
// ⚠️ 本断言**不是**「ADR 里写着这句话」(文本存在性按 architect 判据 1.1 不咬合语义)
//   —— 变红条件:① caps 字段类型退化为整数 ② 某实现取了枚举子集外的值。
namespace {

    // 值域判定:**逐枚举子集**白名单(⛔ 不用「≤ max」—— 枚举可稀疏,须按声明子集)
    constexpr bool in_scope(cep::Scope v) {
        switch (v) {
        case cep::Scope::SYSTEM:
        case cep::Scope::SUBTREE:
        case cep::Scope::LOCAL_MEMORY_REGION:
        case cep::Scope::NONE:
            return true;
        }
        return false;
    }
    constexpr bool in_completeness(cep::Completeness v) {
        switch (v) {
        case cep::Completeness::EXACT:
        case cep::Completeness::CONSERVATIVE:
        case cep::Completeness::PARTIAL:
            return true;
        }
        return false;
    }
    constexpr bool in_authority(cep::Authority v) {
        switch (v) {
        case cep::Authority::GLOBAL:
        case cep::Authority::LOCAL_HINT:
        case cep::Authority::LOCAL:
        case cep::Authority::NONE:
            return true;
        }
        return false;
    }
    constexpr bool in_aggregation_at(cep::AggregationAt v) {
        switch (v) {
        case cep::AggregationAt::HOME:
        case cep::AggregationAt::REQUESTER:
        case cep::AggregationAt::TREE_PARENT:
        case cep::AggregationAt::NONE:
        case cep::AggregationAt::HIERARCHICAL:
            return true;
        }
        return false;
    }
    // ADR 注:`Hazard_*` 枚举**同标准**(oracle SHOULD-FIX #7)⇒ 一并纳入 IC1 覆盖
    constexpr bool in_lookup_hazard(cep::LookupHazard v) {
        switch (v) {
        case cep::LookupHazard::NONE:
        case cep::LookupHazard::STALL:
        case cep::LookupHazard::CHAIN:
            return true;
        }
        return false;
    }

    // 类型层 trait:caps 的 4 个字段**必须**恰好是 4 个 enum class 类型
    template <class C>
    struct CapsFieldsAreEnums
        : std::bool_constant<std::is_same_v<decltype(C::scope), cep::Scope> &&
                             std::is_same_v<decltype(C::completeness), cep::Completeness> &&
                             std::is_same_v<decltype(C::authority), cep::Authority> &&
                             std::is_same_v<decltype(C::aggregation_at), cep::AggregationAt>> {};

    // 反向 fixture:同形但字段退化为整数 ⇒ 类型检查必须判否
    struct BadCapsAsInts {
        std::uint8_t scope = 0;
        std::uint8_t completeness = 0;
        std::uint8_t authority = 0;
        std::uint8_t aggregation_at = 0;
    };

    // 反向 fixture 的判否 trait:4 个字段**都不是** enum 类型 ⇒ 必须为 false
    template <class C>
    struct CapsFieldsAreInts
        : std::bool_constant<!std::is_same_v<decltype(C::scope), cep::Scope> &&
                             !std::is_same_v<decltype(C::completeness), cep::Completeness> &&
                             !std::is_same_v<decltype(C::authority), cep::Authority> &&
                             !std::is_same_v<decltype(C::aggregation_at), cep::AggregationAt>> {};

} // namespace

// INV-CARRIER: INV-CEP-04-IC1
// 变红理由(per ADR-CEP-06 SU#4 规则 B):caps 字段类型退化为整数 / 取值落在枚举子集外 ⇒ 红
TEST_CASE("CEP SharerTracker: IC1 —— caps 4 字段是 enum 类型且取值 ∈ 枚举子集",
          "[cep][sharer-tracker]") {
    // ① 类型层:caps 的 4 个字段必须是 4 个 enum class 类型
    static_assert(CapsFieldsAreEnums<cep::SharerTrackerCaps>::value,
                  "caps 字段必须是 enum 类型(IC1)");
    REQUIRE(CapsFieldsAreEnums<cep::SharerTrackerCaps>::value);

    // ② 值域层:6 个实现的每个 caps 字段取值 ∈ 对应 enum 的**已声明枚举子集**
    REQUIRE(cep::kTrackerTraits.size() == 6u);
    for (const auto& t : cep::kTrackerTraits) {
        INFO("实现的 scope 取值不在枚举子集内: " << t.name);
        REQUIRE(in_scope(t.caps.scope));
        INFO("实现的 completeness 取值不在枚举子集内: " << t.name);
        REQUIRE(in_completeness(t.caps.completeness));
        INFO("实现的 authority 取值不在枚举子集内: " << t.name);
        REQUIRE(in_authority(t.caps.authority));
        INFO("实现的 aggregation_at 取值不在枚举子集内: " << t.name);
        REQUIRE(in_aggregation_at(t.caps.aggregation_at));
        // `Hazard_*` 枚举同标准(per ADR §2 IC1 注)
        INFO("实现的 hazard 取值不在枚举子集内: " << t.name);
        REQUIRE(in_lookup_hazard(t.behavior.hazard_under_contention));
    }

    // ③ 反向 fixture(判别力证据):枚举子集外的取值**必须**被判否
    //    (否则「值域检查恒真」⇒ 判据失效)
    REQUIRE_FALSE(in_scope(static_cast<cep::Scope>(9)));
    REQUIRE_FALSE(in_completeness(static_cast<cep::Completeness>(7)));
    REQUIRE_FALSE(in_authority(static_cast<cep::Authority>(6)));
    REQUIRE_FALSE(in_aggregation_at(static_cast<cep::AggregationAt>(8)));
    REQUIRE_FALSE(in_lookup_hazard(static_cast<cep::LookupHazard>(5)));

    // ④ 反向 fixture:caps 字段退化为整数 ⇒ 类型检查必须判否
    //    (先证明 fixture **确实是** 反例 —— 4 字段都不是 enum 类型)
    REQUIRE(CapsFieldsAreInts<BadCapsAsInts>::value);
    REQUIRE_FALSE(CapsFieldsAreEnums<BadCapsAsInts>::value);
}

// ═════════════════════════════════════════════════════════════════════
// responder 位宽常量与掩码数值锚(per change `cpptlm-cep-adr-verification-carriers`)
//   —— 兑现 `ADR-CEP-21` **V1-6** 的自认真空(「无任何机器闸/测试钉死
//      `kResponderMappedBits == 4`」)+ 堵住 `ADR-CEP-21:47` 的**文本锚盲区**
// ═════════════════════════════════════════════════════════════════════
// ⚠️ **判别力纪律**(本文件头「不做『恒真的常量存在性』检查」):
//   · 宽度用**具体数值** 4 钉死 ⇒ 改常量即红;
//   · 掩码用**数值锚** `0xF`,⛔ **不得**写 `== (1 << kResponderMappedBits) - 1`
//     —— `sharer_tracker.hh:141-142` 的定义**就是**该式 ⇒ 恒真 ⇒ 零判别力。
//     数值锚在宽度被改成 8 时实测 `mask == 0xFF` ⇒ 红 ⇒ 这正是文本锚闸
//     (`scripts/test/cep_tilelink_adapter_reverse_verify.sh:49` 的
//     `join-no-unmapped-reject` 锚 = **源码文本**)照绿的那条盲区。
// ⚠️ **⛔ 不写成编译期 `static_assert`**:那会让 `ADR-CEP-21` **阶段 2 的合法扩容**
//     也编译不过 ⇒ 与该 ADR 的两阶段设计直接冲突 ⇒ 本判据是 test-only。
TEST_CASE("CEP SharerTracker: responder 位宽常量与掩码数值锚", "[cep][sharer-tracker]") {
    // ① 阶段 1「未扩容」状态被机器钉死(per `ADR-CEP-21` V1-6 的自认真空)
    INFO("kResponderMappedBits 实测 = " << cep::kResponderMappedBits
                                        << "(期望 4;非 4 ⇒ `ADR-CEP-21` 阶段 2 已被执行或被误改)");
    REQUIRE(cep::kResponderMappedBits == 4u);

    // ② 掩码数值锚(⛔ 非恒等式 —— 恒等式是定义复述 ⇒ 零判别力)
    INFO("kMappedResponderMask 实测 = 0x" << std::hex << cep::kMappedResponderMask << std::dec
                                          << "(期望 0xF;≠ 0xF ⇒ 掩码语义已漂移,而文本锚闸照绿)");
    REQUIRE(cep::kMappedResponderMask == 0xFu);
}
