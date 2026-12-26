#!/usr/bin/env bash
# scripts/test/deprecated_attribute_effect_check.sh
#   —— 「`[[deprecated]]` 属性**真的生效**」常驻闸（编译器行为面）
#
# 为什么有这个闸：
#   C++ 属性语法要求 `[[deprecated(...)]]` **跟在被修饰实体声明之后**：
#     ✅ class [[deprecated("...")]] Foo
#     ❌ [[deprecated("...")]] class Foo   ⇒ GCC 只报 `-Wattributes: attribute ignored in declaration`
#   ⇒ 「文档声明已废弃」在语言层可能**完全失效**（编译器静默忽略该属性）。
#   `scripts/test/deprecated_attribute_position_check.sh`（位置闸）查的是**源码文本形态**；
#   本闸查的是**编译器实际行为**（属性是否被采纳）⇒ 两闸互补。
#
# 判据：
#   编译 `scripts/test/deprecated_attribute_effect_probe.cc`（`-fsyntax-only`，**不进任何构建目标**），
#   断言：
#     ① `PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` **各自**至少产生 1 条
#        `-Wdeprecated-declarations` 警告（⇒ 属性被编译器采纳 ⇒ 新代码引用会被告警）；
#     ② 输出中**无** `attribute ignored in declaration`（⇒ 没有属性被静默丢弃）。
#
# 用法：
#   bash scripts/test/deprecated_attribute_effect_check.sh
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)"
PROBE="$ROOT/scripts/test/deprecated_attribute_effect_probe.cc"

if [ ! -f "$PROBE" ]; then
    echo "  ✗ 探针源文件缺失：$PROBE" >&2
    exit 1
fi

# ── 编译器选择：优先用本仓 CMake 缓存里记录的编译器（与实际构建一致）────────
CXX_BIN=""
for cache in "$ROOT/build/CMakeCache.txt" "$ROOT/build-on/CMakeCache.txt"; do
    if [ -f "$cache" ]; then
        cand="$(sed -n 's/^CMAKE_CXX_COMPILER:FILEPATH=//p' "$cache" | head -1)"
        if [ -n "$cand" ] && [ -x "$cand" ]; then CXX_BIN="$cand"; break; fi
    fi
done
if [ -z "$CXX_BIN" ]; then
    CXX_BIN="$(command -v c++ || command -v g++ || true)"
fi
if [ -z "$CXX_BIN" ]; then
    echo "  ✗ 找不到 C++ 编译器（CMakeCache 缺失且 PATH 无 c++/g++）" >&2
    exit 1
fi

# ── 编译探针（只做语法检查，不产出目标文件）──────────────────────────────
OUT="$(mktemp)"
trap 'rm -f "$OUT"' EXIT
"$CXX_BIN" -std=c++23 -fsyntax-only \
    -I"$ROOT/include" -I"$ROOT/include/core" -I"$ROOT/external/json" \
    "$PROBE" > "$OUT" 2>&1
rc=$?

if [ $rc -ne 0 ]; then
    echo "  ✗ 探针编译失败（rc=$rc）—— 3 个弃用类的头文件不可用：" >&2
    sed -n '1,40p' "$OUT" >&2
    exit 1
fi

problems=0

# ② 属性被静默忽略 ⇒ 判红（该形态 = 声明意图失效）
if grep -q 'attribute ignored in declaration' "$OUT"; then
    echo "  ✗ 探针输出含 'attribute ignored in declaration' ⇒ 有 `[[deprecated]]` 属性被编译器**静默忽略**：" >&2
    grep 'attribute ignored in declaration' "$OUT" | sed 's/^/      /' >&2
    problems=$((problems + 1))
fi

# ① 3 个符号各自必须出现弃用诊断 ⇒ 属性被编译器采纳
#    ⚠️ 匹配**不依赖引号类型**(GCC 用 U+2018/U+2019,Clang 用 ASCII)⇒ 只锚定
#    「warning: …<符号>… is deprecated」这一形态。
for sym in PcieEndpointTLM CoherenceDomain DomainRegistry; do
    n="$(grep -c "warning:.*${sym}.*is deprecated" "$OUT" || true)"
    if [ "${n:-0}" -lt 1 ]; then
        echo "  ✗ 探针未观察到 '${sym}' 的弃用诊断 ⇒ 该类的 \`[[deprecated]]\` 属性**未生效**（写法错位？）" >&2
        problems=$((problems + 1))
    else
        echo "  ✓ '${sym}' 产生 ${n} 条 -Wdeprecated-declarations 诊断 ⇒ 属性**真生效**"
    fi
done

if [ "$problems" -ne 0 ]; then
    echo "  ✗ deprecated 属性生效闸：${problems} 项不通过" >&2
    exit 1
fi
echo "  ✅ deprecated 属性生效闸通过（3 个类均被编译器采纳为弃用 + 0 处属性被忽略）"
exit 0
