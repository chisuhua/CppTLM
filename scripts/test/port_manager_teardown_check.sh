#!/usr/bin/env bash
# scripts/test/port_manager_teardown_check.sh
#
# AC-9（ADR-X.23 V23-9）静态判据：全仓任何析构函数体内**不得**解引用端口管理器
# 或端口指针 —— 模块析构后解引用其端口是新增的 UAF 面（属主化把「泄漏」变成
# 「已释放」），因此该纪律必须可机检。
#
# 判据按**函数体花括号边界**匹配（单行 grep 会把签名与实现误判）。
#
# 用法:
#   port_manager_teardown_check.sh              扫描仓库
#   port_manager_teardown_check.sh --self-test  反向 fixture（必须报红）
set -euo pipefail

REPO_ROOT="${REPO_ROOT:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"

scan_root() {
    local root="$1"
    python3 - "$root" <<'PY'
import re
import sys
from pathlib import Path

root = Path(sys.argv[1])

# 析构函数定义：~Name( ... ) [noexcept] {
DESTRUCTOR = re.compile(r'~\s*[A-Za-z_]\w*\s*\([^;{}]*\)\s*(?:noexcept\s*)?\{')
# 禁止在析构体内出现的解引用形态
FORBIDDEN = ('getPortManager()', '->getUpstreamPort', '->getDownstreamPort',
             '->getUpstreamPorts', '->getDownstreamPorts')

hits = []
files = 0
for pattern in ('include/**/*.hh', 'src/**/*.cc'):
    for path in sorted(root.glob(pattern)):
        files += 1
        try:
            text = path.read_text(encoding='utf-8', errors='ignore')
        except OSError:
            continue
        for match in DESTRUCTOR.finditer(text):
            depth = 1
            i = match.end()
            while i < len(text) and depth > 0:
                ch = text[i]
                if ch == '{':
                    depth += 1
                elif ch == '}':
                    depth -= 1
                i += 1
            body = text[match.end():i - 1]
            for token in FORBIDDEN:
                if token in body:
                    line = text.count('\n', 0, match.start()) + 1
                    hits.append(f'{path}:{line}: {token}')
                    break

print(f'scanned={files} hits={len(hits)}')
if files == 0:
    print('ERROR: 扫描文件数为 0 —— 判据未真正执行（路径或工作目录错误）')
    sys.exit(2)
for hit in hits:
    print('HIT', hit)
sys.exit(1 if hits else 0)
PY
}

if [ "${1:-}" = "--self-test" ]; then
    TMP_DIR="$(mktemp -d)"
    mkdir -p "$TMP_DIR/include/x" "$TMP_DIR/src"
    printf 'class Foo { public: ~Foo() { (void)getPortManager(); } };\n' \
        > "$TMP_DIR/include/x/bad_dtor.hh"
    printf 'class Bar { public: ~Bar() { cleanup_only(); } };\n' \
        > "$TMP_DIR/include/x/good_dtor.hh"
    if scan_root "$TMP_DIR"; then
        echo "SELF-TEST FAILED: 反向 fixture 未被检出（单行/多行形态都须命中）"
        rm -rf "$TMP_DIR"
        exit 1
    fi
    echo "SELF-TEST OK: 反向 fixture 已检出"
    rm -rf "$TMP_DIR"
    exit 0
fi

scan_root "$REPO_ROOT"
