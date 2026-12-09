# TlmUnit 契约/判据对齐（B-10）

> **change**: `cpptlm-tlm-unit-contract-alignment`（`openspec/changes/` · proposal 9 AC · delta = 3 份 MODIFIED）
> **来源**: `.rddf/improvements/cpptlm-tlm-unit-contract-alignment.md`（5 段 + 9 AC · metis 1 轮 11 条建议已处置）
> **设计**: `openspec/changes/cpptlm-tlm-unit-contract-alignment/design.md`（本文只排执行顺序，取舍在 design）
> **执行纪律**: 每个 Step 4 前先 `cmake --build build -j2`（避免旧 binary 假绿）；⛔ 无红可写的 Task 走「检查清单」不套 TDD 5 步

## 目标

把 **决策 ↔ 代码 ↔ 契约** 三方的记录失真收口：①三处 main spec 契约文本一起改（POR-01 枚举过时且与第 4 序自相矛盾 · packet-plane 所有权无条件句 + `recvResp` 所有权空白 · POC 判据集用区间记法且不可执行）②POC 判据集与测试侧 P 标签集**逐条相等**（补 `P-5.2` 标签 + 拆分子编号口径）③PPR-18 装配层双环取证 + 五要素裁决请求（不代裁）④交付 **ADR/真源判据对照表 + 回填清单**（architect 侧据以勾选）。

## 关键设计（实施前锁死，详见 design）

1. **契约文本**：POR-01 **删本地枚举**、改引「固定顺序」（`nullptr` 为第 1 序 ⇒ 统一为 5 序，两份 spec 都不再各自数步）；packet-plane ownership 加「**入队成功后**」+ `recvReq`/`recvResp` 同规则；POC 判据集改**集合定义** + **删区间记法**。
2. **三个分母必须分开**：判据集（doc17 §6 的 P 编号集合）/ 测试侧 P 标签集（**只认 `TEST_CASE`/`SECTION` 的首个字符串字面量**，范围 = 两个 POC 测试文件，⛔ **注释不计入**）/ ledger 的 N（`poc_sNN` **用例数**）。⛔ 不得混用；⛔ **含注释的 grep 是伪值**（`P-6.2` 只在注释里）。
3. **两条非恒真判据，锚统一到 doc17 §6**（**不属本 change 写集** ⇒ 非恒真）：①doc17 §6 的**每个** P 编号在测试侧标签集中出现 ≥1 次（漏标签 ⇒ 红）②测试侧标签集不超出「doc17 §6 ∪ 已登记拆分项（`P-6.2a`/`P-6.2b`）」（漂移 ⇒ 红）。⛔ **不用「双向逐条相等」**（a/b 拆分是红绿分离的硬要求 ⇒ 相等恒不成立 ⇒ 会冻一条假 SHALL）；⛔ **不写死数字**；⛔ 断言真源**不取归档 `tasks.md`**。
4. **PPR-18**：只取证（4 实例 req/resp 双不相交环，stderr 用**出现次数**计数）+ 五要素裁决请求 ⇒ ⛔ 不代裁、不改实现语义。
5. **对照表 6 列**：判据要点 · 实现 `文件:行` + 符号名 · 测试载体（未实施写 `—（未实施，属 P<Phase>）`）· **可复跑复核命令** · 判定（三要素口径）· 备注。**「无遗漏」** = V id 集合与 `grep '^- \[ \] \*\*V-'` 抽取集合**双向差集为空** + 命令输出内嵌。
6. **3 处残留重分类**：`FragmentBuffer`/`fragment_buffers_` = **已裁决不覆盖**（`ADR-X.20:291` 不复活）· `Compute*` / `cache_bundles_rtl` 身份族 = **与 V-14/V-15 冲突须裁定**（⛔ 窄字段豁免 = **V-24**，非 V-14）。

---

### Task 0: 基线与口径核实

**Files:**
- Verify: `openspec/specs/tlm-unit-{port-consolidation,packet-plane,poc-verification}/spec.md` · `docs/architecture/17-tlm-unit-poc-verification.md` §6 · `test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_poc_verification.cc`

- [x] **Step 1: 记录基线**（AC-7 前置）

```bash
cmake --build build -j2
./test.sh --mode off                                        # 记 case/assertion 数
./build/bin/cpptlm_tests "[poc]" -r compact                 # 记 POC 基线
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
openspec validate cpptlm-tlm-unit-contract-alignment --strict
```

- [x] **Step 2: 核实三处失真原文**（逐字定位，⛔ 不用行号）

```bash
grep -n '只做这三项' openspec/specs/tlm-unit-port-consolidation/spec.md
grep -n '入向原包由接收方拥有' openspec/specs/tlm-unit-packet-plane/spec.md
grep -n '恰好 45 条\|P-0.1`~`P-6.3' openspec/specs/tlm-unit-poc-verification/spec.md
```

- [x] **Step 3: 核实三个分母**（⚠️ **名抽取**，⛔ 不用含注释 grep —— 那是伪值）

```bash
# 名抽取：从 TEST_CASE( / SECTION( 的首个字符串字面量内抽（注释不计）
grep -hoE '(TEST_CASE|SECTION)\("[^"]*"' test/test_tlm_unit_poc_topology.cc test/test_tlm_unit_poc_verification.cc \
  | grep -oE "P-[0-9]+\.[0-9]+[a-z]?" | sort -u | wc -l
# 判据集：doc17 §6 章节区间
sed -n '/^## 6\. /,/^## 7\. /p' docs/architecture/17-tlm-unit-poc-verification.md \
  | grep -oE "P-[0-9]+\.[0-9]+[a-z]?" | sort -u | wc -l
grep -c 'poc_s' test/test_tlm_unit_poc_verification.cc     # ledger 的 N（另一分母）
```

- [x] **Step 4: 确认基线数**（记录 case/assertion 供 AC-7 对照）

- [x] **Step 5: Defer commit**

---

### Task 1: 三处契约文本一起收口（AC-1）

**Files:**
- Modify（经 delta）: `openspec/specs/tlm-unit-port-consolidation/spec.md` · `openspec/specs/tlm-unit-packet-plane/spec.md` · `openspec/specs/tlm-unit-poc-verification/spec.md`
- 已写: `openspec/changes/<name>/specs/{tlm-unit-port-consolidation,tlm-unit-packet-plane,tlm-unit-poc-verification}/spec.md`

- [x] **Step 1: 核对 delta 与原文**（MODIFIED 整块替换 ⇒ **每个 scenario 都必须保留**，⛔ 不得丢 scenario）

```bash
openspec validate cpptlm-tlm-unit-contract-alignment --strict   # valid
openspec show cpptlm-tlm-unit-contract-alignment --json --deltas-only
```

- [x] **Step 2: 确认 delta 覆盖 3 处失真**（POR-01 枚举 / ownership 所有权句 / POC 区间记法 + 集合定义）

- [x] **Step 3: 确认「所有权结论未被削弱」**（未入队 ⇒ 调用方仍持有；`recvResp` 同规则）

- [x] **Step 4: 验证**：`openspec validate --strict` = valid；`git diff -- openspec/specs/` 预期空（delta 未合入 main spec ⇒ 只在 change 内）

- [x] **Step 5: Defer commit**

---

### Task 2: POC 标签对齐 + 集合相等断言（AC-2）

**Files:**
- Modify: `test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_poc_verification.cc`

- [x] **Step 1: Write the failing test**（断言先行 ⇒ 此时必红：测试侧缺 `P-5.2`/`P-5.9`/`P-6.2` 三个标签 ⇒ 判据①红）

```cpp
// test/test_tlm_unit_poc_verification.cc
// 判据①：doc17 §6 的每个 P 编号在测试侧标签集中出现 ≥1 次
//   （锚 = doc17 §6 ⇒ 不属本 change 写集 ⇒ 非恒真）
// 判据②：测试侧标签集 ⊆ 「doc17 §6 ∪ 已登记拆分项{P-6.2a,P-6.2b}」
// 抽取：从 TEST_CASE(/SECTION( 的首个字符串字面量；⛔ 注释不计
// ⛔ 不与 poc_sNN 用例数（N）混用 —— 那是 ledger 的另一个分母
// ⛔ 不得新增 TEST_CASE（否则既有 tags == manifest 对账会因 [poc_sNN] 集合变化而红）
```

- [x] **Step 2: Run test to verify it fails**（缺三个标签 ⇒ 判据①红）

- [x] **Step 3: Write minimal implementation**（**只补标签，不新增用例**）

```cpp
// test/test_tlm_unit_poc_topology.cc
// ① 「P-1.0/P-6.3 形态 C 冒烟」补挂 P-5.2（其 :73-77 断言 onTickCalls()==8 即该行为载体）
// ② 补挂 P-5.9（行为载体 = self_proved()；现仅出现在 :107 的注释里）
// ③ P-6.2a / P-6.2b 的用例名中同时保留父编号 P-6.2
```

- [x] **Step 4: Run test to verify it passes**

```bash
cmake --build build -j2 && ./build/bin/cpptlm_tests "[poc_ledger]" -r compact   # 两条判据写在既有 [poc_ledger] 用例内 ⇒ 必须用 [poc_ledger]（[poc] 跑不到）
```

- [x] **Step 5: Defer commit**

---

### Task 3: PPR-18 装配层双环取证 + 裁决请求（AC-3）

**Files:**
- Modify: `test/test_tlm_unit_directional_cycle.cc`
- Create（交付物）: 裁决请求（落 `.rddf/reviews/tlm-unit-decision-alignment-audit.md` §PPR-18）

- [x] **Step 1: 取证用例**（复用该文件既有 `run_factory` + `capture_stderr` + `BidiProbe`）

```cpp
// 4 个双端口实例（两端均为 TlmUnitPacketPort* ⇒ 跨平面守卫不触发）：
//   req 2-环：A.req_out→B.req_in + B.req_out→A.req_in
//   resp 2-环：C.resp_out→D.resp_in + D.resp_out→C.resp_in
// 断言 ① instantiateAll == false
//      ② resp 环的实例名（C/D）不出现在 stderr（实现先查 req 桶 ⇒ resp 桶永不被检）
// ⛔ 不用「出现次数」计数：环路径形如 A -> B -> A，同一实例名在路径内出现 2 次 ⇒ 误判
```

- [x] **Step 2: 实测取证**（记录命令 + 输出）

```bash
cmake --build build -j2 && ./build/bin/cpptlm_tests "[tlm_unit][directional-cycle]" -r compact
```

- [x] **Step 3: 写五要素裁决请求**（实测事实 / 两选项成本 / 受影响条款 / 建议 / 归属与时限）⇒ 落审计表

- [x] **Step 4: 验证**（⛔ **不改实现语义**：`git diff --stat -- src/ include/` 必须为空）

- [x] **Step 5: Defer commit**

---

### Task 4: 判据对照表 + 回填清单 + 3 处重分类（AC-4 / AC-5 / AC-6）

**Files:**
- Create: `.rddf/reviews/tlm-unit-decision-alignment-audit.md`
- Read: `docs/adr/ADR-X.{15,18,20}*.md` · `docs/architecture/{15,16,17}-*.md`

- [x] **Step 1: 逐条建表**（6 列：判据要点 · 实现 `文件:行`+符号名 · 测试载体 · **可复跑复核命令** · 判定 · 备注）

```bash
grep '^- \[ \] \*\*V-' docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md | wc -l   # 与表中行数对账
```

- [x] **Step 2: 「无遗漏」机检**（V id 集合与 `grep` 抽取集合**双向差集为空**）+ **命令与输出内嵌文档**

- [x] **Step 3: 写回填清单三分类**（①可勾（附证据）②须标「未实施 + Phase」（附 Phase 与依据）③须裁定（附问题与选项））+ 列入「ADR-X.20 正文称 `V-1~V-26` 而实为更多行」这一失真

- [x] **Step 4: 3 处残留**按「已裁决不覆盖 / 与 V-14·V-15 冲突须裁定 / 登记」**重分类**（⛔ 窄字段豁免 = **V-24**）

- [x] **Step 5: Defer commit**

---

### Task 5: 检查清单（AC-7 / AC-8 / AC-9）

- [x] **检查清单**（⛔ 无红可写，不套 TDD 5 步）

```bash
cmake --build build -j2
# ① AC-7：零回归 + 基线对照
./test.sh --mode off
./build/bin/cpptlm_tests "[poc]" -r compact
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
./build/bin/cpptlm_tests "[cep]" -r compact
openspec validate cpptlm-tlm-unit-contract-alignment --strict      # valid
# ② AC-8：白名单越界检查（**全量** git status 含 untracked，与白名单前缀差集 ⇒ 为空）
git status --porcelain | awk '{print $2}' | grep -vE '^(openspec/specs/tlm-unit-(port-consolidation|poc-verification|packet-plane)/spec\.md|test/test_tlm_unit_poc_(topology|verification)\.cc|test/test_tlm_unit_directional_cycle\.cc|\.rddf/reviews/tlm-unit-decision-alignment-audit\.md|\.rddf/roadmap/objectives/obj-tlm-unit-assembly\.md|\.rddf/plans/cpptlm-tlm-unit-contract-alignment\.md|openspec/changes/cpptlm-tlm-unit-contract-alignment/|\.rddf/state/)' || echo "无越界"
# ③ AC-9：ADR / 真源正文零 diff（architect 侧）
git diff --name-only -- docs/adr/ docs/architecture/
```

## AC → Task 映射

| AC | Task |
|---|---|
| AC-1 | 1（三处契约文本一起收口 + 所有权结论不弱化） |
| AC-2 | 2（补 `P-5.2` 标签 + 集合相等断言 + 删区间记法） |
| AC-3 | 3（取证用例 + 五要素裁决请求 + follow-up 归属） |
| AC-4 | 4（6 列对照表 + 三要素判定口径 + 双向差集机检） |
| AC-5 | 4（回填清单三分类 + ADR 计数失真列入裁定） |
| AC-6 | 4（3 处残留重分类） |
| AC-7 | 0（基线）+ 5（零回归 + 零 diff） |
| AC-8 | 5（白名单越界检查） |
| AC-9 | 5（计数不写死 + KPI slot 声明落 proposal） |
