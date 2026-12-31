#!/usr/bin/env bash
# scripts/test/tlm_unit_packet_business_neutral_check.sh
# Packet 核心层业务无关机械闸（ADR-X.29 D29-7 / doc22 §10.3 / change cpptlm-tlm-unit-traffic-generator）
#
# 判据：目标文件（默认 include/core/packet.hh + include/core/tlm_unit_codec.hh）
#   剥 `//` 行注释与 `/* */` 块注释（**不剥字符串字面量**、**大小写敏感**）后，
#   以词边界匹配闭合词表 \b(MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat)\b：
#   0 命中 ⇒ exit 0；命中 ⇒ exit 1 并逐条打印 file:line。
#
# 用法：
#   bash scripts/test/tlm_unit_packet_business_neutral_check.sh               # 默认目标
#   bash scripts/test/tlm_unit_packet_business_neutral_check.sh --selftest    # 双向 fixture 自测
#   bash scripts/test/tlm_unit_packet_business_neutral_check.sh -- <file>...  # 覆盖目标
#
# 退出码：0 = 通过（或 selftest 全过）；1 = 命中禁词 / selftest 失败；2 = 工具或目标不可用
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$REPO_ROOT" || exit 2

DEFAULT_TARGETS=("include/core/packet.hh" "include/core/tlm_unit_codec.hh")
SELFTEST=0
TARGETS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --selftest) SELFTEST=1; shift ;;
        --) shift; while [ $# -gt 0 ]; do TARGETS+=("$1"); shift; done ;;
        *) TARGETS+=("$1"); shift ;;
    esac
done

TMP_BASE="/tmp/opencode"
[ -d "$TMP_BASE" ] || TMP_BASE="/tmp"
PY_CHECK="$(mktemp "$TMP_BASE/pkt_neutral_check_XXXXXX")"
trap 'rm -f "$PY_CHECK"' EXIT

cat > "$PY_CHECK" <<'PY'
import re
import sys

WORD_RE = re.compile(r'\b(MemMapped|opcode|wstrb|burst|corrupt|RdReq|RdBeat)\b')


def strip_comments(text: str) -> str:
    """剥 // 与 /* */ 注释（保留换行以保行号）；不剥字符串/字符字面量。"""
    out = []
    i = 0
    n = len(text)
    state = 'normal'
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ''
        if state == 'normal':
            if c == '/' and nxt == '/':
                state = 'line'
                i += 2
                continue
            if c == '/' and nxt == '*':
                state = 'block'
                i += 2
                continue
            if c == '"':
                state = 'str'
                out.append(c)
                i += 1
                continue
            if c == "'":
                state = 'chr'
                out.append(c)
                i += 1
                continue
            out.append(c)
            i += 1
        elif state == 'line':
            if c == '\n':
                state = 'normal'
                out.append(c)
            i += 1
        elif state == 'block':
            if c == '*' and nxt == '/':
                state = 'normal'
                i += 2
                continue
            if c == '\n':
                out.append(c)
            i += 1
        elif state == 'str':
            out.append(c)
            i += 1
            if c == '\\' and i < n:
                out.append(text[i])
                i += 1
            elif c == '"':
                state = 'normal'
        elif state == 'chr':
            out.append(c)
            i += 1
            if c == '\\' and i < n:
                out.append(text[i])
                i += 1
            elif c == "'":
                state = 'normal'
    return ''.join(out)


def scan(path: str) -> int:
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            raw = f.read()
    except OSError as e:
        print(f'ERROR\t{path}\t{e}', file=sys.stderr)
        return 2
    code = strip_comments(raw)
    hits = 0
    for lineno, line in enumerate(code.split('\n'), start=1):
        if WORD_RE.search(line):
            print(f'{path}:{lineno}: {line.strip()}')
            hits += 1
    return 1 if hits else 0


def main() -> int:
    rc = 0
    for p in sys.argv[1:]:
        r = scan(p)
        if r == 2:
            return 2
        if r != 0:
            rc = 1
    return rc


if __name__ == '__main__':
    sys.exit(main())
PY

if [ "$SELFTEST" -eq 1 ]; then
    TD="$(mktemp -d "$TMP_BASE/pkt_neutral_selftest_XXXXXX")"
    trap 'rm -rf "$TD"; rm -f "$PY_CHECK"' EXIT
    printf 'int x = MemMapped;\n' > "$TD/bad_word.cc"
    printf 'const char* s = "MemMapped";\n' > "$TD/bad_in_string.cc"
    printf '// MemMapped opcode wstrb burst corrupt RdReq RdBeat\n/* MemMapped */\nint clean = 1;\n' > "$TD/comment_only.cc"
    printf 'int clean(int a, int b) { return a + b; }\n' > "$TD/clean.cc"
    printf 'int memmapped = 1;\n' > "$TD/lowercase.cc"

    FAILED=0
    expect_rc() { # file expected_rc label
        local out rc
        out="$(python3 "$PY_CHECK" "$1" 2>&1)"
        rc=$?
        if [ "$rc" -eq "$2" ]; then
            echo "  ✓ $3 (rc=$rc)"
        else
            echo "  ✗ $3 (expected rc=$2, got rc=$rc)"
            echo "$out" | sed 's/^/      /'
            FAILED=$((FAILED + 1))
        fi
    }
    expect_rc "$TD/bad_word.cc" 1 "含禁词的合成 fixture ⇒ 判红"
    expect_rc "$TD/bad_in_string.cc" 1 "字符串字面量内禁词不剥离 ⇒ 判红"
    expect_rc "$TD/comment_only.cc" 0 "仅注释内禁词 ⇒ 判绿"
    expect_rc "$TD/clean.cc" 0 "干净 fixture ⇒ 判绿"
    expect_rc "$TD/lowercase.cc" 0 "大小写敏感（小写不命中）⇒ 判绿"

    # 仓内现状判绿（selftest 同时验证默认真实目标）
    for t in "${DEFAULT_TARGETS[@]}"; do
        if [ ! -f "$t" ]; then
            echo "  ✗ 默认目标不存在：$t"
            FAILED=$((FAILED + 1))
        elif python3 "$PY_CHECK" "$t" >/dev/null 2>&1; then
            echo "  ✓ 仓内现状判绿：$t"
        else
            echo "  ✗ 仓内现状命中禁词：$t"
            FAILED=$((FAILED + 1))
        fi
    done

    if [ "$FAILED" -eq 0 ]; then
        echo "SELFTEST OK"
        exit 0
    fi
    echo "SELFTEST FAILED ($FAILED)"
    exit 1
fi

if [ "${#TARGETS[@]}" -eq 0 ]; then
    TARGETS=("${DEFAULT_TARGETS[@]}")
fi
for t in "${TARGETS[@]}"; do
    if [ ! -f "$t" ]; then
        echo "ERROR: 目标不存在：$t" >&2
        exit 2
    fi
done

RC=0
for t in "${TARGETS[@]}"; do
    python3 "$PY_CHECK" "$t" || RC=1
done
if [ "$RC" -eq 0 ]; then
    echo "OK: Packet 层业务无关（0 命中：${TARGETS[*]}）"
fi
exit "$RC"
