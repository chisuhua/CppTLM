#!/usr/bin/env bash
# scripts/test/weak_assertion_gate_check.sh
#   —— 「测试名承诺 vs 断言实际」常驻闸（C4 cpptlm-test-regression-restoration Capabilities 新增）
#
# 判据（2 条，作用于 test/test_*.cc 的**活动代码**，注释 / 字符串已剥离）：
#   1. 不得出现恒真断言：`REQUIRE(true)` / `CHECK(true)` / `REQUIRE_FALSE(false)` /
#      `CHECK_FALSE(false)`（基线 2026-12-27: 28 处 ⇒ 清零后不得回潮）。
#   2. 任何 TEST_CASE **不得只含 SUCCEED 而没有任何断言**
#      （REQUIRE* / CHECK* / STATIC_REQUIRE / static_assert 均算断言）。
#      例外：显式标注 `weak-assertion-gate-exempt: compile-gate`（编译门卫）
#            或 `weak-assertion-gate-exempt: deferred`（已登记的 deferral）。
#
# 用法：
#   bash scripts/test/weak_assertion_gate_check.sh              # 仓内检查
#   bash scripts/test/weak_assertion_gate_check.sh --self-test  # 正/负向自测
set -uo pipefail

MODE="${1:-}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)"

python3 - "$ROOT" "$MODE" <<'PY'
import glob
import os
import re
import sys
import tempfile

root, mode = sys.argv[1], sys.argv[2]

WEAK_RE = re.compile(
    r"\b(?:REQUIRE|CHECK)\s*\(\s*true\s*\)|\b(?:REQUIRE_FALSE|CHECK_FALSE)\s*\(\s*false\s*\)"
)
TESTCASE_RE = re.compile(r"\bTEST_CASE\s*\(")
EXEMPT_MARKER = "weak-assertion-gate-exempt"


def strip_comments_keep(text: str) -> str:
    """剥离注释与字符串/字符字面量内容，**保持长度与换行**（偏移可回映 raw text）。"""
    def blank_block(m):
        return re.sub(r"[^\n]", " ", m.group(0))

    def blank_line(m):
        return " " * len(m.group(0))

    text = re.sub(r"/\*.*?\*/", blank_block, text, flags=re.S)
    text = re.sub(r"//[^\n]*", blank_line, text)
    text = re.sub(r'"(?:\\.|[^"\\])*"',
                  lambda m: '"' + " " * max(0, len(m.group(0)) - 2) + '"', text)
    text = re.sub(r"'(?:\\.|[^'\\])*'",
                  lambda m: "'" + " " * max(0, len(m.group(0)) - 2) + "'", text)
    return text


def scan_text(text: str, label: str):
    problems = []
    code = strip_comments_keep(text)

    # 规则 1：恒真断言（全文件范围）
    for m in WEAK_RE.finditer(code):
        line = code.count("\n", 0, m.start()) + 1
        problems.append(f"{label}:{line}: 恒真断言 `{' '.join(m.group(0).split())}`")

    # 规则 2：SUCCEED-only 空壳 TEST_CASE
    for m in TESTCASE_RE.finditer(code):
        i = m.end()
        depth = 1
        while i < len(code) and depth:
            if code[i] == "(":
                depth += 1
            elif code[i] == ")":
                depth -= 1
            i += 1
        while i < len(code) and code[i] in " \t\r\n":
            i += 1
        if i >= len(code) or code[i] != "{":
            continue
        j = i
        d = 0
        while j < len(code):
            if code[j] == "{":
                d += 1
            elif code[j] == "}":
                d -= 1
                if d == 0:
                    break
            j += 1
        body = code[i:j + 1]
        if "SUCCEED" not in body:
            continue
        if any(k in body for k in ("REQUIRE", "CHECK", "STATIC_REQUIRE", "static_assert")):
            continue
        # 豁免：TEST_CASE 之前的 3 行或 TEST_CASE 原始跨度内出现标记
        line_start = text.rfind("\n", 0, m.start()) + 1
        pre_lines = text[:line_start].splitlines()[-3:]
        raw_span = text[m.start():j + 1] + "\n" + "\n".join(pre_lines)
        if EXEMPT_MARKER in raw_span:
            continue
        line = code.count("\n", 0, m.start()) + 1
        name_m = re.search(r'TEST_CASE\s*\(\s*"([^"]*)"', text[m.start():j + 1])
        name = name_m.group(1) if name_m else "<unnamed>"
        problems.append(f"{label}:{line}: SUCCEED-only 空壳 TEST_CASE `{name}`（无断言）")

    return problems


def scan_repo(repo_root: str):
    problems = []
    for f in sorted(glob.glob(os.path.join(repo_root, "test", "test_*.cc"))):
        try:
            text = open(f, encoding="utf-8", errors="replace").read()
        except OSError:
            continue
        rel = os.path.relpath(f, repo_root)
        problems.extend(scan_text(text, rel))
    return problems


if mode == "--self-test":
    failures = 0
    with tempfile.TemporaryDirectory() as td:
        os.makedirs(os.path.join(td, "test"))
        # 正向：有真实断言 ⇒ 不得判红
        with open(os.path.join(td, "test", "test_ok.cc"), "w", encoding="utf-8") as f:
            f.write('TEST_CASE("ok", "[x]") {\n    REQUIRE(1 == 1);\n}\n')
        if scan_repo(td):
            print("❌ self-test: 正向 fixture 被误判红")
            failures += 1
        # 负向 1：REQUIRE(true) ⇒ 必须判红
        with open(os.path.join(td, "test", "test_weak.cc"), "w", encoding="utf-8") as f:
            f.write('TEST_CASE("weak", "[x]") {\n    REQUIRE(true);\n}\n')
        if not any("恒真断言" in p for p in scan_repo(td)):
            print("❌ self-test: REQUIRE(true) 负向 fixture 未判红")
            failures += 1
        os.remove(os.path.join(td, "test", "test_weak.cc"))
        # 负向 2：SUCCEED-only ⇒ 必须判红
        with open(os.path.join(td, "test", "test_shell.cc"), "w", encoding="utf-8") as f:
            f.write('TEST_CASE("shell", "[x]") {\n    SUCCEED("ok");\n}\n')
        if not any("SUCCEED-only" in p for p in scan_repo(td)):
            print("❌ self-test: SUCCEED-only 负向 fixture 未判红")
            failures += 1
        # 豁免：带 marker ⇒ 放行
        with open(os.path.join(td, "test", "test_shell.cc"), "w", encoding="utf-8") as f:
            f.write('// weak-assertion-gate-exempt: compile-gate — fixture\n'
                    'TEST_CASE("shell", "[x]") {\n    SUCCEED("ok");\n}\n')
        if scan_repo(td):
            print("❌ self-test: 带豁免标记的 fixture 被误判红")
            failures += 1
    if failures:
        sys.exit(1)
    print("✅ weak_assertion_gate_check self-test passed")
    sys.exit(0)

problems = scan_repo(root)
if problems:
    print("❌ 弱断言闸失败：")
    for p in problems:
        print("   " + p)
    print(f"   共 {len(problems)} 条")
    sys.exit(1)
print("✅ 弱断言闸通过（无 REQUIRE(true)/CHECK(true)；无未标注的 SUCCEED-only 空壳 TEST_CASE）")
PY
