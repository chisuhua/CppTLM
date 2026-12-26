#!/usr/bin/env bash
# scripts/test/deprecated_attribute_position_check.sh
#   —— `[[deprecated]]` 属性位置写法常驻闸
#
# 为什么有这个闸：
#   GCC 要求 C++ 属性 `[[deprecated(...)]]` **跟在被修饰实体声明之后**：
#     ✅ class [[deprecated("...")]] Foo
#     ❌ [[deprecated("...")]] class Foo    ⇒ GCC 只报 `-Wattributes: attribute ignored in declaration`
#   ⇒ 「文档声明已废弃」在语言层实际为零强制（曾导致 3 处声明意图完全失效）。
#   本闸防同类写法回归（编译器只警告不报错 ⇒ 极易复发）。
#
# 判据：`include/` `src/` `test/` `examples/` 下的 C/C++ 源码（排除 `external/`、`build*/`）
#   中不得出现 `[[deprecated...]]` 后紧跟 `class` / `struct` 的写法（属性在实体之前）。
#   注释内的提及不计（先剥离 // 行注释与 /* */ 块注释）。
#
# 用法：
#   bash scripts/test/deprecated_attribute_position_check.sh              # 仓内检查
#   bash scripts/test/deprecated_attribute_position_check.sh --self-test  # 正/负向自测
set -uo pipefail

MODE="${1:-}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)"

python3 - "$ROOT" "$MODE" <<'PY'
import os
import re
import sys
import tempfile

root, mode = sys.argv[1], sys.argv[2]

SCAN_DIRS = ["include", "src", "test", "examples"]
EXCLUDE_DIR_NAMES = {"external", "build", "docs-archived", ".git"}
EXTS = (".h", ".hh", ".hpp", ".cc", ".cpp", ".cxx")

# 属性在实体之前：`[[deprecated ...]]` 紧跟 class/struct（中间只允许空白）
BAD = re.compile(r"\[\[deprecated\b[^\]]*\]\]\s*(?:class|struct)\b")

def strip_comments(text: str) -> str:
    # 去掉 // 行注释与 /* */ 块注释（保留换行以便报行号）
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    # 再去掉字符串/字符字面量（测试夹具的字符串里可能**描述**旧写法，不是真实声明）
    text = re.sub(r"\"(?:\\.|[^\"\\])*\"", "", text)
    text = re.sub(r"'(?:\\.|[^'\\])*'", "''", text)
    return text

def scan(root_dir: str):
    hits = []
    for d in SCAN_DIRS:
        base = os.path.join(root_dir, d)
        if not os.path.isdir(base):
            continue
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames[:] = [x for x in dirnames
                           if x not in EXCLUDE_DIR_NAMES and not x.startswith("build")]
            for fn in filenames:
                if not fn.endswith(EXTS):
                    continue
                p = os.path.join(dirpath, fn)
                try:
                    txt = open(p, encoding="utf-8", errors="replace").read()
                except OSError:
                    continue
                clean = strip_comments(txt)
                for m in BAD.finditer(clean):
                    line = clean.count("\n", 0, m.start()) + 1
                    snippet = m.group(0).splitlines()[0][:120]
                    hits.append((os.path.relpath(p, root_dir), line, snippet))
    return hits

if mode == "--self-test":
    problems = 0
    with tempfile.TemporaryDirectory() as td:
        os.makedirs(os.path.join(td, "include"))
        os.makedirs(os.path.join(td, "src"))
        # 负向 fixture：属性写在 class 之前 ⇒ 必须判红
        with open(os.path.join(td, "include", "bad.hh"), "w", encoding="utf-8") as f:
            f.write('[[deprecated("x")]] class Bad : public Base {\n};\n')
        # 正向 fixture：属性在 class 之后 + 注释中提及旧写法 ⇒ 不得判红
        with open(os.path.join(td, "src", "good.cc"), "w", encoding="utf-8") as f:
            f.write('// [[deprecated("x")]] class LegacyOk  (注释内不计)\n'
                    'class [[deprecated("x")]] Good {\n};\n'
                    'struct [[deprecated("y")]] GoodS {\n};\n')
        hits = scan(td)
        bad_rels = {h[0] for h in hits}
        if "include/bad.hh" not in bad_rels:
            print("  ✗ 自测失败：负向 fixture（属性在 class 前）未被判红", file=sys.stderr)
            problems += 1
        else:
            print("  ✓ 负向 fixture（属性写在 class 之前）⇒ 判红")
        if any("good.cc" in r for r in bad_rels):
            print("  ✗ 自测失败：正向 fixture（正确写法 / 注释内提及）被误判", file=sys.stderr)
            problems += 1
        else:
            print("  ✓ 正向 fixture（正确写法 / 注释内提及）⇒ 不判红")
    if problems:
        sys.exit(1)
    print("  ✅ self-test 通过（负向判红 + 正向不误判）")
    sys.exit(0)

hits = scan(root)
if hits:
    print("  ✗ `[[deprecated]]` 属性写在 class/struct 之前（GCC 会静默忽略该属性）：", file=sys.stderr)
    for rel, line, snip in hits:
        print(f"      {rel}:{line}: {snip}", file=sys.stderr)
    print("    修法：`class [[deprecated(\"...\")]] Name`（属性跟在被修饰实体声明之后）", file=sys.stderr)
    print(f"  ✗ deprecated 属性位置闸：{len(hits)} 处违例", file=sys.stderr)
    sys.exit(1)
print("  ✅ deprecated 属性位置闸通过（0 处属性在 class/struct 之前）")
sys.exit(0)
PY
