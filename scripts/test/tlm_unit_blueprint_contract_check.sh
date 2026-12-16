#!/usr/bin/env bash
# scripts/test/tlm_unit_blueprint_contract_check.sh
# 蓝图契约闸（doc16 §3.8 / V16-4）
#
# 判据（对 configs/templates/*.json + configs/interconnect/*.json 全量扫描，零豁免）：
#   1. 顶层 `modules`  SHALL 存在且为非空数组
#   2. 顶层 SHALL NOT 含 `outputs` / `inputs`（端口暴露归宿主）
#   3. 递归收集的每个模块 `type` SHALL 存在于运行时注册表（`cpptlm_sim --list-types --json`）
#   4. 含反向自测：构造违例临时蓝图 ⇒ 同一套判据必须判红（证明闸有牙）
#
# 用法：
#   bash scripts/test/tlm_unit_blueprint_contract_check.sh
#   bash scripts/test/tlm_unit_blueprint_contract_check.sh --bin <path> [--no-self-test]
#
# 退出码：0 = 通过（且反向自测通过）；1 = 有违例 / 自测失败；2 = 工具不可用/扫描域为空
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$REPO_ROOT" || exit 2

SIM_BIN="./build/bin/cpptlm_sim"
RUN_SELFTEST=1
while [ $# -gt 0 ]; do
    case "$1" in
        --bin) SIM_BIN="$2"; shift 2 ;;
        --no-self-test) RUN_SELFTEST=0; shift ;;
        --self-test) RUN_SELFTEST=1; shift ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done

RED=$'\033[0;31m'; GRN=$'\033[0;32m'; RST=$'\033[0m'
FAILED=0
fail() { echo -e "${RED}  ✗ $1${RST}"; FAILED=$((FAILED + 1)); }
ok()   { echo -e "${GRN}  ✓ $1${RST}"; }

if [ ! -x "$SIM_BIN" ]; then
    echo -e "${RED}工具不可用：$SIM_BIN 不存在或不可执行${RST}" >&2
    echo "  先构建：./build.sh" >&2
    exit 2
fi

TMPDIR_SELF="$(mktemp -d)"
trap 'rm -rf "$TMPDIR_SELF"' EXIT

# 1. 运行时注册表（唯一真源）
TYPES_JSON="$("$SIM_BIN" --list-types --json 2>/dev/null)"
if [ -z "$TYPES_JSON" ]; then
    echo -e "${RED}--list-types --json 无输出${RST}" >&2
    exit 2
fi
echo "$TYPES_JSON" > "$TMPDIR_SELF/types.json"

# 2. 收集蓝图文件（扫描域 = templates + interconnect）
shopt -s nullglob
BLUEPRINTS=(configs/templates/*.json configs/interconnect/*.json)
shopt -u nullglob
if [ "${#BLUEPRINTS[@]}" -eq 0 ]; then
    echo -e "${RED}扫描域为空：configs/templates/*.json 与 configs/interconnect/*.json 未找到蓝图${RST}" >&2
    exit 2
fi
mapfile -t BLUEPRINTS < <(printf '%s\n' "${BLUEPRINTS[@]}" | LC_ALL=C sort)

# 3. 判据实现（Python：main 扫描与反向自测共用同一份 checker）
CHECKER="$TMPDIR_SELF/blueprint_check.py"
cat > "$CHECKER" <<'PY'
import json
import sys


def collect_types(modules, src, seen, problems):
    for m in modules:
        if not isinstance(m, dict):
            problems.append(f"module entry is not an object ({src})")
            continue
        t = m.get("type")
        if not isinstance(t, str) or not t:
            problems.append(f"module entry missing string 'type' ({src})")
        else:
            seen.append(t)
        sub = m.get("modules")
        if isinstance(sub, list):
            collect_types(sub, src, seen, problems)


def check_file(path, registered):
    problems = []
    try:
        with open(path, encoding="utf-8") as f:
            bp = json.load(f)
    except Exception as e:  # noqa: BLE001
        return [f"parse failure: {e}"]
    if not isinstance(bp, dict):
        return ["blueprint root is not an object"]
    mods = bp.get("modules")
    if not isinstance(mods, list):
        problems.append("missing or non-array 'modules'")
    elif len(mods) == 0:
        problems.append("empty 'modules' array")
    else:
        seen = []
        collect_types(mods, path, seen, problems)
        for t in seen:
            if t not in registered:
                problems.append(f"module type not registered: {t}")
    for k in ("outputs", "inputs"):
        if k in bp:
            problems.append(f"forbidden top-level key: '{k}'")
    return problems


def main():
    types_path = sys.argv[1]
    files = sys.argv[2:]
    registered = set(json.load(open(types_path, encoding="utf-8"))["types"])
    violations = 0
    for path in files:
        problems = check_file(path, registered)
        if problems:
            violations += len(problems)
            for p in problems:
                print(f"VIOLATION\t{path}\t{p}")
    print(f"# scanned={len(files)} violations={violations}")
    sys.exit(1 if violations else 0)


if __name__ == "__main__":
    main()
PY

# 4. 主扫描
SCAN_OUT="$(python3 "$CHECKER" "$TMPDIR_SELF/types.json" "${BLUEPRINTS[@]}")"
SCAN_RC=$?
echo "  扫描：${#BLUEPRINTS[@]} 份蓝图"
if [ "$SCAN_RC" -eq 0 ]; then
    ok "现有蓝图全部满足契约（非空 modules / 无 outputs/inputs / type 在运行时注册表）"
else
    fail "蓝图契约违例："
    echo "$SCAN_OUT" | grep '^VIOLATION' | head -20 |
        awk -F'\t' '{printf "     %s  ← %s\n", $3, $2}'
fi

# 5. 反向自测（只验绿 = 没验）
if [ "$RUN_SELFTEST" -eq 1 ]; then
    FAKE_TYPE="ZzSelfTestFakeBlueprintType_$(date +%s)_$$"
    cat > "$TMPDIR_SELF/selftest_missing.json" <<'EOF'
{ "connections": [] }
EOF
    cat > "$TMPDIR_SELF/selftest_empty.json" <<'EOF'
{ "modules": [], "connections": [] }
EOF
    cat > "$TMPDIR_SELF/selftest_outputs.json" <<'EOF'
{ "modules": [ {"name": "x", "type": "CacheTLM"} ], "outputs": [] }
EOF
    cat > "$TMPDIR_SELF/selftest_inputs.json" <<'EOF'
{ "modules": [ {"name": "x", "type": "CacheTLM"} ], "inputs": [] }
EOF
    cat > "$TMPDIR_SELF/selftest_badtype.json" <<EOF
{ "modules": [ {"name": "x", "type": "$FAKE_TYPE"} ] }
EOF
    cat > "$TMPDIR_SELF/selftest_valid.json" <<'EOF'
{ "modules": [ {"name": "x", "type": "CacheTLM"} ], "connections": [] }
EOF

    SELFTEST_FAILED=0
    for fixture in selftest_missing selftest_empty selftest_outputs selftest_inputs \
                   selftest_badtype; do
        if python3 "$CHECKER" "$TMPDIR_SELF/types.json" \
                "$TMPDIR_SELF/$fixture.json" >/dev/null 2>&1; then
            fail "反向自测失败：违例 fixture '$fixture' 未被判红"
            SELFTEST_FAILED=1
        fi
    done
    if ! python3 "$CHECKER" "$TMPDIR_SELF/types.json" \
            "$TMPDIR_SELF/selftest_valid.json" >/dev/null 2>&1; then
        fail "反向自测失败：合法 fixture 被误报"
        SELFTEST_FAILED=1
    fi
    if [ "$SELFTEST_FAILED" -eq 0 ]; then
        ok "反向自测：5 类违例均判红 + 合法 fixture 不误报"
    fi
fi

echo ""
if [ "$FAILED" -gt 0 ]; then
    echo -e "${RED}蓝图契约闸失败：$FAILED 项${RST}"
    exit 1
fi
echo -e "${GRN}蓝图契约闸通过${RST}"
exit 0
