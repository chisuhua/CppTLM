# cpptlm-tlm-unit-spec-doc-hygiene Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 完成 TlmUnit hardening C4 —— I8 `tlm-unit-packet-plane` spec 收敛（两条 >500 字符 requirement 缩短、细则移入 scenarios、SHALL 不删减）、I9 ADR-X.25 转 Accepted + doc15/16 状态行同步、I10 13 文件独立格式提交、I11 docs/validation 索引 + AGENTS.md guide 指针 + 计数同步。

**Architecture:** I8 载体 = change-local delta spec（`## MODIFIED Requirements`），归档时 merge 进主 spec；I9 通过 `## Status` 行尾词改 `Accepted` + `## Status Update` + `gen_adr_index.py --write`；I10 仅 13 文件 `clang-format -style=file -i` 单独 commit；I11 只写索引与指针，不复述证据全文。

**Tech Stack:** OpenSpec CLI · python3 docs 生成器 · clang-format (file style) · bash 文档三闸

---

## File Structure

### Spec Delta（change-local）

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/specs/tlm-unit-packet-plane/spec.md` | MODIFIED `tlm-unit-packet-port`（正文 966→389 字符 + PPR-02/PPR-19 承载细则）与 `tlm-unit-assembly-cycle-detection`（正文 1082→182 字符 + 新增 PPR-20 承载细则） |

### Docs / Spec（仓内）

| File | Responsibility |
|---|---|
| `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` | `## Status` 行尾 `Proposed` → `Accepted` + 追加 `## Status Update`（D2 裁决，无决策变更） |
| `docs/adr/README.md` | `gen_adr_index.py --write` 重生成 X.25 状态行 |
| `docs/architecture/15-tlm-unit-architecture.md` | 状态行（`:5`）与 P5 表行状态词同步 |
| `docs/architecture/16-tlm-unit-subtopology-system-design.md` | 状态行（`:5`）状态词同步 |
| `docs/validation/2026-12-20-tlm-unit-v25-verification.md` | 新建：索引 + 单真源声明（不复制判据/证据全文） |
| `docs/validation/README.md` | 新增一行登记该验证索引 |
| `docs/README.md` | validation 计数 18 → 19 |
| `include/core/AGENTS.md` | 两份 guide 指针（保持 ≤ 10240 B） |

### Format-only（13 文件，独立 commit）

`src/core/module_factory.cc` · `src/core/tlm_unit_packet_shell.cc` · `test/isolated/tlm_unit_payload_type_probe.cc` · `test/test_tlm_unit_blueprint_contract.cc` · `test/test_tlm_unit_blueprint_registry.cc` · `test/test_tlm_unit_directional_cycle.cc` · `test/test_tlm_unit_json_assembly.cc` · `test/test_tlm_unit_kernel.cc` · `test/test_tlm_unit_leaf_shell_pilot.cc` · `test/test_tlm_unit_packet_plane.cc` · `test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_poc_verification.cc` · `test/test_tlm_unit_typical_modules.cc`

---

### Task 1: I8 spec 收敛（delta spec）

**Files:**
- Modify: `openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/specs/tlm-unit-packet-plane/spec.md`

- [ ] **Step 1: 校验 delta（已写）**

```bash
openspec validate cpptlm-tlm-unit-spec-doc-hygiene --strict
```

Expected: `Change 'cpptlm-tlm-unit-spec-doc-hygiene' is valid`。

- [ ] **Step 2: 记录修改前 failed-spec 集合基线**

```bash
openspec validate --specs --strict --json > /tmp/opencode/c4_specs_before.json
python3 - <<'PY'
import json
d=json.load(open('/tmp/opencode/c4_specs_before.json'))
fails=sorted(i['id'] for i in d['items'] if not i.get('valid'))
print(len(fails)); print('tlm-unit-packet-plane' in fails)
PY
```

Expected: 57 fails，含 `tlm-unit-packet-plane`（记录列表用于归档后差集比对）。

- [ ] **Step 3: SHALL 子句不删减比对（delta vs 主 spec）**

```bash
python3 - <<'PY'
import re
orig = open('openspec/specs/tlm-unit-packet-plane/spec.md').read()
new = open('openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/specs/tlm-unit-packet-plane/spec.md').read()
def blocks(text):
    parts = re.split(r'(?m)^(?=### Requirement: |#### Scenario: )', text)
    out, cur = {}, None
    for p in parts:
        if p.startswith('### Requirement: '):
            cur = p.split('\n',1)[0][len('### Requirement: '):].strip(); out[cur] = p
        elif p.startswith('#### Scenario: ') and cur:
            out[cur] += p
    return out
def norm(s):
    return re.sub(r'\s+','', s.replace('**','').strip(' -*'))
def clauses(t):
    t = re.sub(r'^### Requirement:.*$', '', t, flags=re.M)
    return [c for c in re.split(r'[。\n]', t) if 'SHALL' in c]
ob, nb = blocks(orig), blocks(new)
for name in ['tlm-unit-packet-port','tlm-unit-assembly-cycle-detection']:
    o = [norm(c) for c in clauses(ob[name])]
    n = norm(nb[name])
    missing = [x for x in o if x[:50] not in n and x[:30] not in n]
    print(name, 'clauses', len(o), 'missing', len(missing))
    for m in missing[:5]: print('  MISS', m[:80])
PY
```

Expected: 两个 requirement 的 SHALL 子句 missing=0（若个别因拆分导致匹配误差，人工逐条确认语义仍在 scenarios 中）。

- [ ] **Step 4: 归档后验证主 spec（在 P3 归档后执行）**

```bash
openspec validate tlm-unit-packet-plane --type spec --strict --json
openspec validate --specs --strict --json > /tmp/opencode/c4_specs_after.json
```

Expected: `valid=true`；after failed 集合 = before failed 集合 − {`tlm-unit-packet-plane`}。

---

### Task 2: I9 ADR-X.25 转 Accepted + doc15/16 状态行（独立提交）

**Files:**
- Modify: `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`
- Modify: `docs/adr/README.md`（脚本生成）
- Modify: `docs/architecture/15-tlm-unit-architecture.md`
- Modify: `docs/architecture/16-tlm-unit-subtopology-system-design.md`

- [ ] **Step 1: 前置核对审稿记录指针**

```bash
test -s .rddf/reviews/ADR-X.25.md && echo OK
```

Expected: OK（已存在且有 oracle/critic 审稿结论/指针）。

- [ ] **Step 2: ADR-X.25 Status 行尾词改 Accepted + 追加 `## Status Update`**

`## Status` 首行行尾 `— Proposed` 改 `— Accepted`（该行不出现其它状态词）；文末追加：

```markdown
## Status Update

- **2026-12-22 · Status: Proposed → Accepted（无决策变更；user 2026-12-21 D2 裁决）**：
  - 触发：hardening 母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` D2（user 2026-12-21 按推荐裁决）+ producer `cpptlm-tlm-unit-spec-doc-hygiene`（C4/I9）。
  - 依据：6 个 change + p5-leaf-shell-pilot + C1/C2/C3 均已实施并归档，V25-1~V25-18 判据载体见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`。
  - 不改：D25-1~D25-7 决策正文、`V25-1`~`V25-18` 判据文本。
```

- [ ] **Step 3: 重生成 ADR 索引**

```bash
python3 scripts/docs/gen_adr_index.py --write
python3 scripts/docs/gen_adr_index.py --check
```

Expected: `--check` rc=0；`docs/adr/README.md` X.25 行变为 `✅ Accepted`。

- [ ] **Step 4: doc15/doc16 状态词同步（只状态词）**

- `docs/architecture/15-tlm-unit-architecture.md:5`：`P5~P6 规划中` → `P5 已实施并归档（2026-12-20）/ P6 规划中`；`:351` P5 行状态列 `⏸ 规划中（设计已审）` → `✅ 已实施并归档（2026-12-20）`。
- `docs/architecture/16-tlm-unit-subtopology-system-design.md:5`：未完成项中 `P5/P6` 表述更新为 `P6`（P5 pilot 已归档 2026-12-20；`D6` 仅余 Legacy 清退）；`:236` 未实施声明中 `P5/P6` 同步（只改状态词）。

- [ ] **Step 5: 校验 + 独立提交**

```bash
python3 scripts/docs/gen_adr_index.py --check
bash scripts/test/docs_index_consistency_check.sh
bash scripts/test/markdown_link_check.sh
git add docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md docs/adr/README.md docs/architecture/15-tlm-unit-architecture.md docs/architecture/16-tlm-unit-subtopology-system-design.md
git commit -m "docs(adr): ADR-X.25 转 Accepted（D2 裁决，无决策变更）+ doc15/16 状态行同步（C4/I9）"
```

Expected: 三闸 rc=0；提交仅含 4 个文档文件。

---

### Task 3: I10 格式债 13 文件（独立 format-only commit）

**Files:**
- Format-only: 13 文件（见 `design.md` §3.3）

- [ ] **Step 1: 确认 13 文件当前均有格式差异**

```bash
for f in src/core/module_factory.cc src/core/tlm_unit_packet_shell.cc test/isolated/tlm_unit_payload_type_probe.cc test/test_tlm_unit_blueprint_contract.cc test/test_tlm_unit_blueprint_registry.cc test/test_tlm_unit_directional_cycle.cc test/test_tlm_unit_json_assembly.cc test/test_tlm_unit_kernel.cc test/test_tlm_unit_leaf_shell_pilot.cc test/test_tlm_unit_packet_plane.cc test/test_tlm_unit_poc_topology.cc test/test_tlm_unit_poc_verification.cc test/test_tlm_unit_typical_modules.cc; do
  clang-format -style=file -output-replacements-xml "$f" | grep -q "<replacement " && echo "NEED $f" || echo "OK $f"
done
```

- [ ] **Step 2: 逐文件格式化**

```bash
for f in src/core/module_factory.cc src/core/tlm_unit_packet_shell.cc test/isolated/tlm_unit_payload_type_probe.cc test/test_tlm_unit_blueprint_contract.cc test/test_tlm_unit_blueprint_registry.cc test/test_tlm_unit_directional_cycle.cc test/test_tlm_unit_json_assembly.cc test/test_tlm_unit_kernel.cc test/test_tlm_unit_leaf_shell_pilot.cc test/test_tlm_unit_packet_plane.cc test/test_tlm_unit_poc_topology.cc test/test_tlm_unit_poc_verification.cc test/test_tlm_unit_typical_modules.cc; do
  clang-format -style=file -i "$f"
done
```

- [ ] **Step 3: 验证「仅格式、无逻辑改动」+ 独立 commit**

```bash
git diff --stat
git diff -w --stat    # 忽略空白后应无差异（若 clang-format 重排换行会有少量差异，人工审阅为纯格式）
git add src/core/module_factory.cc src/core/tlm_unit_packet_shell.cc test/isolated/tlm_unit_payload_type_probe.cc test/test_tlm_unit_blueprint_contract.cc test/test_tlm_unit_blueprint_registry.cc test/test_tlm_unit_directional_cycle.cc test/test_tlm_unit_json_assembly.cc test/test_tlm_unit_kernel.cc test/test_tlm_unit_leaf_shell_pilot.cc test/test_tlm_unit_packet_plane.cc test/test_tlm_unit_poc_topology.cc test/test_tlm_unit_poc_verification.cc test/test_tlm_unit_typical_modules.cc
git commit -m "style(tlm-unit): clang-format 13 个 TlmUnit 相关文件（format-only；C4/I10）"
git show --name-only --format= HEAD | sort > /tmp/opencode/c4_fmt_files.txt
wc -l /tmp/opencode/c4_fmt_files.txt   # 期望 13
```

Expected: format commit 的 `--name-only` 恰为 13 个文件。

---

### Task 4: I11 证据/索引沉淀 + AGENTS.md guide 指针

**Files:**
- Create: `docs/validation/2026-12-20-tlm-unit-v25-verification.md`
- Modify: `docs/validation/README.md`
- Modify: `docs/README.md`
- Modify: `include/core/AGENTS.md`

- [ ] **Step 1: 新建 validation 索引文件（只索引 + 单真源声明）**

内容含：标题/日期（2026-12-20）/状态（索引）；「结论口径」一句（V25-1~V25-18 取证结论以映射表为准）；「证据真源」链接 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` 与 `docs/architecture/20-tlm-unit-design-container-infrastructure.md` §8；「不复述」声明。⛔ 不复制判据/证据表全文。

- [ ] **Step 2: 同步 README 计数**

- `docs/validation/README.md`：目录新增「TlmUnit 验证」行指向 `./2026-12-20-tlm-unit-v25-verification.md`。
- `docs/README.md`：`validation/` 行计数 `18` → `19`。

- [ ] **Step 3: include/core/AGENTS.md 加两份 guide 指针**

在顶部「作用」行附近加：TlmUnit 开发/示例指南见 `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` / `TLM_UNIT_EXAMPLES.md`；同步压缩同文件冗余措辞使字节数 ≤ 10240 B（`wc -c include/core/AGENTS.md`）。

- [ ] **Step 4: 文档三闸 + 独立提交**

```bash
wc -c include/core/AGENTS.md
bash scripts/test/docs_index_consistency_check.sh
bash scripts/test/docs_sync_check.sh --strict
bash scripts/test/markdown_link_check.sh
git add docs/validation/2026-12-20-tlm-unit-v25-verification.md docs/validation/README.md docs/README.md include/core/AGENTS.md
git commit -m "docs(tlm-unit): V25 验证索引（单真源）+ README 计数 + AGENTS guide 指针（C4/I11）"
```

Expected: 三闸 rc=0；`include/core/AGENTS.md` ≤ 10240 B；提交仅含 4 个文件。

---

### Task 5: 契约校验 + 全套共享门禁

**Files:** 无（验证）

- [ ] **Step 1: `openspec validate` + 主 spec（归档后）**

```bash
openspec validate cpptlm-tlm-unit-spec-doc-hygiene --strict
```

- [ ] **Step 2: `[tlm_unit]` 全量 + 横向门禁**

```bash
nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -5
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
./build/bin/cpptlm_tests "[pcie]" -r compact
./build/bin/cpptlm_tests "[cep]" -r compact        # worktree 缺 ignored 历史 archive 目录时临时软链主仓 archive
./build/bin/cpptlm_tests "[dgpu_soc_timing]" -r compact
./build/bin/cpptlm_tests "[simmodule],[chstream],[phase6]" -r compact
```

Expected: 全绿（`[tlm_unit]` 基线 272 cases / 2742 assertions + 失败 0；横向同基线）。

- [ ] **Step 3: Debug + ASan/LSan**

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DUSE_ASAN=ON
nice -n 10 cmake --build build-asan --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -5
ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact > /tmp/opencode/c4_asan.log 2>&1; echo rc=$?
grep -c "ERROR: AddressSanitizer" /tmp/opencode/c4_asan.log
grep -c "port_manager.hh" /tmp/opencode/c4_asan.log
grep "SUMMARY: AddressSanitizer" /tmp/opencode/c4_asan.log | tail -1
```

Expected: 全过（需临时软链 archive）；ASan ERROR 0；`port_manager.hh` 帧 0；LSan ≤ 261066/1667。

- [ ] **Step 4: 冻结面 + 类型注册表 + 遗留清扫**

```bash
git diff --exit-code <base>..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh
./build/bin/cpptlm_sim --list-types --json | python3 -c "import json,sys; print('count=', json.load(sys.stdin)['count'])"
bash scripts/test/config_type_registration_check.sh
```

Expected: 冻结面零 diff；`count==65`；注册闸通过；新增行扫描 TODO/调试输出 0 命中。
