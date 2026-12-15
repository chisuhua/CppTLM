#!/usr/bin/env bash
# scripts/test/module_group_deprecated_check.sh
# 判据：`ModuleGroup::unregisterInstance` 带 `[[deprecated]]`（per `ADR-X.24` D3）
#   ① 以 `-Werror=deprecated-declarations` 编译调用点 ⇒ **必须失败**（证明标注真实生效）
#   ② 不加该 flag 编译 ⇒ **必须成功**且输出含 deprecated 告警（证明失败原因不是语法错误）
# ⛔ 零仓库副作用（仅临时 TU，退出即删）。
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TMPBASE="${TMPDIR:-/tmp/opencode}"
TMPDIR_PATH="${TMPBASE}/module_group_deprecated_check.$$"
mkdir -p "$TMPDIR_PATH"
trap 'rm -rf "$TMPDIR_PATH"' EXIT

cat > "$TMPDIR_PATH/tu.cc" <<'EOF'
#include "utils/module_group.hh"
int main() {
    ModuleGroup::unregisterInstance("probe");
    return 0;
}
EOF

CXX_BIN="${CXX:-g++}"
INCLUDES=(-I"$ROOT/include" -I"$ROOT/include/core" -I"$ROOT/external/json")

# ① -Werror=deprecated-declarations ⇒ 必须失败
if "$CXX_BIN" -std=c++23 "${INCLUDES[@]}" -Werror=deprecated-declarations \
        -fsyntax-only "$TMPDIR_PATH/tu.cc" > "$TMPDIR_PATH/err_strict.log" 2>&1; then
    echo "FAIL: -Werror=deprecated-declarations 下编译成功 ⇒ [[deprecated]] 未生效"
    exit 1
fi
if ! grep -q "deprecated" "$TMPDIR_PATH/err_strict.log"; then
    echo "FAIL: 严格模式编译失败，但失败原因不是弃用告警："
    sed -n '1,10p' "$TMPDIR_PATH/err_strict.log"
    exit 1
fi

# ② 普通编译 ⇒ 必须成功（仅告警）
if ! "$CXX_BIN" -std=c++23 "${INCLUDES[@]}" \
        -fsyntax-only "$TMPDIR_PATH/tu.cc" > "$TMPDIR_PATH/err_plain.log" 2>&1; then
    echo "FAIL: 未加 -Werror 时编译失败（不应发生）："
    sed -n '1,10p' "$TMPDIR_PATH/err_plain.log"
    exit 1
fi
if ! grep -q "deprecated" "$TMPDIR_PATH/err_plain.log"; then
    echo "FAIL: 未加 -Werror 时未见弃用告警 ⇒ 标注可能未生效"
    exit 1
fi

echo "PASS: unregisterInstance 的 [[deprecated]] 生效（严格模式编译失败 / 普通模式仅告警）"
exit 0
