#!/usr/bin/env bash
# scripts/test/tlm_unit_tsan_check.sh
# ADR-X.20 V-22 / A-27 的 ThreadSanitizer 取证载体
#
# 背景：CMakeLists.txt 的 USE_TSAN 只有 option 声明，未接 -fsanitize=thread
# （已登记独立 improvement）。本脚本用**独立 harness**（transaction_tracker.hh +
# txn_block.hh 均 header-only）编译并运行 8 线程 × 400 轮并发分配/登记/查询/关联/删除，
# 要求 0 条 ThreadSanitizer 报告且账本计数自洽。
#
# 用法：bash scripts/test/tlm_unit_tsan_check.sh [BUILD_ROOT]
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TMPBASE="${TMPDIR:-/tmp/opencode}"
mkdir -p "$TMPBASE"
WORK="$(mktemp -d "$TMPBASE/tlm_unit_tsan.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
    echo "[SKIP] 找不到 C++ 编译器: $CXX" >&2
    exit 0
fi

cat > "$WORK/tsan_harness.cc" <<'EOF'
#include "framework/transaction_tracker.hh"
#include "core/txn_block.hh"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <vector>

int main() {
    auto& tracker = TransactionTracker::instance();
    constexpr int kThreads = 8;
    constexpr int kRounds = 400;
    std::atomic<int> failures{0};
    std::atomic<int> allocated{0};

    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < kRounds; ++i) {
                const uint64_t h = tracker.allocate_handle();
                tlm_unit::TxnBlock b{};
                b.handle = h;
                b.sibling_total = 1;
                b.type_id = 1;
                tracker.upsert(b);
                ++allocated;

                tracker.with_record(h, [&](const TxnRecord& r) {
                    if (r.id.handle != h) ++failures;
                });
                if (!tracker.contains(h)) ++failures;
                const auto rec = tracker.record(h);
                if (!rec.has_value() || rec->id.handle != h) ++failures;

                const uint64_t ch = tracker.allocate_handle();
                tlm_unit::TxnBlock cb{};
                cb.handle = ch;
                cb.parent = h;
                cb.sibling_total = 1;
                cb.type_id = 1;
                tracker.upsert(cb);
                tracker.link_transactions(h, ch);
                if (!tracker.contains(ch)) ++failures;

                // 偶数轮双删（父 + 子）；奇数轮保留由尾部清理
                if ((i & 1) == 0) {
                    tracker.remove(ch);
                    tracker.remove(h);
                }
                ++allocated;
            }
        });
    }
    for (auto& th : threads) th.join();

    // 清理奇数轮残留，避免进程退出时账本残留（不影响 TSAN 判据）
    for (uint64_t h = 1; h < tracker.next_issued(); ++h) tracker.remove(h);

    std::printf("tsan_harness: allocated=%d failures=%d next_issued=%llu\n",
                allocated.load(), failures.load(),
                static_cast<unsigned long long>(tracker.next_issued()));
    return failures.load() == 0 ? 0 : 1;
}
EOF

LOG="$WORK/tsan.log"
echo "[RUN] 编译 TSAN harness: $CXX -std=c++23 -O1 -g -fsanitize=thread -I $ROOT/include"
if ! "$CXX" -std=c++23 -O1 -g -fsanitize=thread -pthread -I "$ROOT/include" \
        "$WORK/tsan_harness.cc" -o "$WORK/tsan_harness" 2>"$LOG"; then
    echo "[FAIL] TSAN harness 编译失败:" >&2
    cat "$LOG" >&2
    exit 2
fi
echo "[RUN] 运行 8 线程 × 400 轮 TSAN harness"
if ! "$WORK/tsan_harness" >"$WORK/run.out" 2>"$WORK/run.err"; then
    echo "[FAIL] TSAN harness 运行失败（rc != 0）:" >&2
    cat "$WORK/run.out" >&2
    cat "$WORK/run.err" >&2
    exit 1
fi
cat "$WORK/run.out"
if grep -q "ThreadSanitizer" "$WORK/run.err" "$WORK/run.out" 2>/dev/null; then
    echo "[FAIL] 检测到 ThreadSanitizer 报告:" >&2
    cat "$WORK/run.err" >&2
    exit 1
fi
echo "[PASS] 0 条 ThreadSanitizer 报告"
exit 0
