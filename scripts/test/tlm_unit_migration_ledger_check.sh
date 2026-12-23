#!/usr/bin/env bash
# scripts/test/tlm_unit_migration_ledger_check.sh
# 测试退役流水线对账闸（T7.4 / V17-11）
#
# 判据（change cpptlm-tlm-unit-poc；原 V17-11 用例已随 2026-12-23 PoC 退役删除）：
#   ① 清单条目数 == `[legacy-path]` 用例数（test/*.cc 的 TEST_CASE 行）
#   ② 每条清单项指向的用例**实际存在**（空表 ⇒ 空真）
#   ③ 已迁移条目 SHALL 从清单移除（本 change 不迁移 ⇒ 不检查增量方向）
#   ④ 「0 个既有测试文件被删除」原由 test_tlm_unit_poc_verification.cc 覆盖；该测试已退役，
#      本条不再机判（后续如需恢复请另立契约）
#
# ⚠️ 本 change **不迁移**任何既有测试（T7.5 出范围）⇒ 期望 0 == 0。
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

LEDGER="test/LEGACY-PATH-MIGRATION.md"
if [[ ! -f "$LEDGER" ]]; then
    echo "FAIL: 缺少 $LEDGER" >&2
    exit 1
fi

# ① 清单行数（表格式：`| family` 表头之后、`|` 开头的非分隔行）
rows=$(awk '
    /^\| family/ { in_table=1; next }
    in_table && /^\|/ {
        if ($0 ~ /---/) next
        n++
    }
    END { print n+0 }
' "$LEDGER")

# `[legacy-path]` 用例数（只看 TEST_CASE 行，排除注释）
cases=$(grep -h "TEST_CASE" test/*.cc 2>/dev/null | grep -c "\[legacy-path\]" || true)

# ② 清单每行第三列可解析（空表 ⇒ 空真）；非空时逐行检查用例名存在
if [[ "$rows" -gt 0 ]]; then
    awk '
        /^\| family/ { in_table=1; next }
        in_table && /^\|/ {
            if ($0 ~ /---/) next
            n = split($0, a, "|")
            # a[1]="", a[2]=family, a[3]=case, a[4]=phase, a[5]=status, a[6]=""
            gsub(/^ +| +$/, "", a[3])
            print a[3]
        }
    ' "$LEDGER" | while IFS= read -r case_name; do
        [[ -z "$case_name" ]] && continue
        if ! grep -rq -- "$case_name" test/*.cc 2>/dev/null; then
            echo "FAIL: 清单条目指向不存在的用例: $case_name" >&2
            exit 1
        fi
    done
fi

if [[ "$rows" -ne "$cases" ]]; then
    echo "FAIL: 清单行数($rows) != [legacy-path] 用例数($cases)" >&2
    exit 1
fi

echo "OK: migration ledger rows=$rows legacy-path cases=$cases"
