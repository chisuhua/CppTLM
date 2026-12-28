# ADR-X.26 审稿记录

- **对象**：`docs/adr/ADR-X.26-stream-bundle-leaf-layer.md`（v0.3 · Proposed）· `docs/architecture/21-stream-bundle-leaf-design.md`（v0.2 · 🟡 与 ADR 配套）
- **作者**：architect（build agent · architect mode）
- **审稿日期**：2026-12-28
- **审查链**：metis（意图检查点 gap 分析 1 轮）→ oracle 审查（1 轮 REJECT + 1 轮 BLOCKER 闭合复审 + 2 处文字终审确认 → APPROVE）→ critic（arch 档 1 轮 → APPROVE_WITH_CONDITIONS，0 BLOCKER）
- **意图检查点**：意图陈述由用户 3 轮拍板给定（首个 IP=`ChMemMappedRamSlave`；基类 + backend 组合、同注册类型 + `params.backend`；JSON 验证=参数单测 + 测试 TU 内 ModuleFactory 集成用例；bridge 独立 CMake 选项 + `CPPHDL_ROOT`；Behavioral 与 CppHDL 细粒度周期语义完全对齐；首刀=叶子+bridge+测试夹具直连；8 参考模块提升拆分）。意图明确（无待用户裁决的隐藏意图）⇒ 先 metis 1 轮枚举 gap，再进 oracle。
- **CppHDL 版本锚点**：`af302f192a70f7c053e3c5d8d21591abec952246`（2026-12-28 工作树干净；`build/libcpphdl.a` 存在）。签发前复核 `libcpphdl.a` 由该源码构建的义务归 change design。

## 一、metis（gap 分析，材料）

覆盖 6 节（隐藏意图/歧义/AI slop 风险/缺失验收标准/边界情况/建议修改）。关键输入被设计采纳：
- 5 流若进 JSON `connections[]` 必然改 `core/module_factory.cc` Step 5/6/7a/7b/7c ⇒ 首刀不接 `connections[]`；
- `ChStreamAdapterFactory::create(..., config)` 调用点传 `nullptr` ⇒ backend 选择不走 adapter config；
- 非模板基类持有固定实参的模板 Bundle 合法，真正约束是 CppHDL 模板参数编译期锁死；
- C++17 公共头探针（实测 `-std=c++17 -fsyntax-only -Iinclude -Iinclude/core -Iexternal/json` 编 `core/chstream_module.hh` + `bundles/cpphdl_types.hh` + `bundles/cache_bundles_tlm.hh` rc=0；前提：不 include 含 C++23 `<print>` 的 `core/module_factory.hh`）。

## 二、oracle 审查

### 第 1 轮（审查域: 其他审查）— `判定: REJECT`

**总体**：架构方向（L1/L2/L3 + Backend 组合 + 固定常量 + 独立 CMake 开关 + 首刀不注册 stream-set adapter）保留；v0.1 有 4 类阻塞缺陷 + 判据假绿/ADR 关系漏写。

| 编号 | 根因（摘要） | 处置 |
|---|---|---|
| P0-1 | 流槽被写成「容量 1 内部缓冲队列」与 §6 CppHDL `ready` 状态方程矛盾；§7 步骤 1/3/5 清槽与 §8 post-tick 采样错拍 | **已闭合**：§3.3 改单写者直通信号槽 + 握手公理；拍边界=沿前拍 k 的 `last_beat` 快照；`Idle` 拍 `wr_beat_ready=0`；夹具只读 `last_beat` 结算、未 attach 抛 `std::logic_error` |
| P0-2 | V26-12「逐拍比对 RAM 内容」无公开 API（`Simulator` 无 RAM 读口）；全 payload 比对在 `valid=0` 不成立 | **已闭合**：V26-12 改拍前 `last_beat` 比对（`valid==1` 比 payload、`valid&&!ready` 稳定性）；RAM 改排空后合法 `rd_req` 黑盒扫读 256 字；可选只读 `wr_obs_*` 采样；覆盖计数下限 + 对拍器负控；V26-4 OFF/ON 分支拆分 |
| P0-3 | ON 构建/链接契约不符事实：CppHDL 缓存 `LLVM_DIR=/usr/lib/llvm-18/cmake`（非 LLVM-22）、目录级宏不随 `.a` 传播、include 列表不全、目标归属/工厂链接方式未定 | **已闭合**：D26-7/§2 从缓存解析 `LLVM_DIR`/`CH_JIT_ENABLE`/`CMAKE_CXX_COMPILER` 并 `find_package(LLVM CONFIG)`；宏对齐；双 target（leaf C++17 PUBLIC core / bridge C++23 PRIVATE）；条件 extern 工厂函数拉入桥接 `.o`；独立测试可执行文件 |
| P0-4 | `Simulator` 对线程局部 `ctx_curr_` 的长期占用与非 LIFO 析构悬垂风险；JIT 时机表述不准 | **已闭合**：`Impl` 成员顺序 + 构造/析构包在 `ch::core::ctx_swap(device_.context())` 作用域；非 LIFO 双实例析构测试（V26-11）；JIT 表述改正 |
| P0-5 | Behavioral 语义/接口一致性/参数生命周期多处漏洞（非法读窄成 `len>0`、线性叙述会早一拍输出、掩码与 `burst=Fixed`、`ch_uint` 不截断、`set_stream_adapter` 未限定 `cpptlm::`、`BackendConfig` 空壳、`param_admission` 时序与双调） | **已闭合**：§6 两段式 `comb/advance_edge`；任意非法读 `len+1` 拍（含 `len=0`/`255` 边界）；`burst` 仅 `Incr`；`WrErrDrain` 仅按 `last`；RAM 零初始化/复位保留；掩码显式；L1/L2/L3 职责对齐；删除 `BackendConfig`；§5 步骤 0–9（非 object/9 保留键含 `words`/同 kind 先返回/异 kind tick 后抛/临时替换/reason 含键名）；`business_ticks_` |
| P1-6 | 与既有契约关系漏写（`ADR-X.22` D6 / main spec `spec.md:142`、`ADR-X.25` D25-1/D25-6、doc20）；§9 含虚构 `patch_port_specs` 与不兼容 `PortPair(SimplePort*)` | **已闭合**：Parent 补 X.25/doc20；D26-6 写明 adapter 义务不适用与对用户最初 stream-set 设想的首刀收敛、壳形态不预裁；§9 降为非规范性 3 条待裁问题 |
| P1-7 | 参数/装配测试假绿/冲突（两 backend 在 OFF 必红、漏 `words`、RAM 全 0 测幂等、缺 RAII/栈序/`startAllTicks`/`--list-types` 口径） | **已闭合**：V26-4 按 OFF/ON 分支 + 非零 RAM 幂等 + RAII guard + 栈序 + 外部二进制 `--list-types` |
| P1-8 | V26-1 冻结面漏 `src/{core,framework,tlm}/**` 与全路径冻结头、GLOB/显式源冲突、`agents_md_lint` 需 `--all --strict`、文档索引闸/状态符号 | **已闭合**：V26-1 改基线 diff + 白名单；V26-13 列全 5 条文档闸命令与独立测试 target；V26-2/3/6~12/14 按表重写；design 状态行与 README 登记一致 |

### 第 2 轮（只验 1–8 闭合）— `判定: REJECT`（仅 2 处文字缺口）

- 缺口 1：`design:161` 掩码 `addr & ((1<<32)-1)` 32 位 `int` 移位越界。→ 改为 `addr & 0xFFFFFFFFULL（等价 addr & ((uint64_t{1} << kAddrWidth) - 1)）`。
- 缺口 2：`ADR:147` V26-1 白名单带「等」且未界定核对域（与立项/tasks 勾选流程冲突）。→ 去「等」、写全两份文档路径、补核对域排除 `openspec/changes/<name>/**` 与 `.rddf/` 流水产物。
- 其余 1–4、6、7 均已闭合。

### 第 3 轮（仅核两处修订）— `判定: APPROVE`

两处均闭合，无残留；可移交 critic。

### oracle 不可用/权限说明
- oracle 曾报告两次只读 shell 被权限拒绝（`ls libcpphdl.a/LLVM 库`、`git log -1`）；`LLVM_DIR` 结论取自 `CppHDL/build/CMakeCache.txt:306`；`libcpphdl.a` 存在性由 architect 实测（`/workspace/main/CppHDL/build/libcpphdl.a` 存在）、CppHDL HEAD 与工作树状态由 architect 实测（`af302f19...`，仅 `.rddf/reviews/...` 未跟踪）。

## 三、critic 审查（arch 档）

**结论**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**。

- 三个 focus 均通过：D26-6 不适用内层 leaf adapter 义务成立（X.22 D6 主语为生产 TlmUnit 派生类；main spec 经 V22-18 作用域收窄）；D26-3/D26-5 注册面收敛与 `ADR-X.17`/`param_admission`/`config-type` 闸一致；D26-7 与 `ADR-X.5` 及既有冻结头/23 ABI 无冲突。
- **SHOULD_FIX 1（已修）**：`param_admission` 与内联未知键白名单的收敛缺口未声明 → 已在 D26-6「推迟」补收敛句（壳阶段准入时内联白名单退役或与准入表同源派生）。
- **SHOULD_FIX 2（已修）**：V26-1 允许修改清单未含 `AGENTS.md` 结构调整登记 → 已加入 `AGENTS.md`（仅 STRUCTURE 树/子目录 AGENTS 索引两处）与 `include/AGENTS.md`（仅新文件表）。
- **NIT 1（已修）**：V26-1 白名单通配 `include/tlm_unit/**`/`src/tlm_unit/**` 改为精确逐文件清单。
- **NIT 2（记录）**：Status 行审稿轮次措辞按仓内惯例在签发时处理；现为 `2026-12-28 · v0.3（oracle → critic 双审完成，0 BLOCKER）— Proposed`。

## 四、预算与结论

- 预算：metis 1 轮（意图检查点）；oracle = 首审 1 + BLOCKER 闭合复审 1 + 文字终审确认（不计新轮）；critic 1 轮；均未超预算。
- 机械闸（落盘后复跑）：`gen_adr_index.py --check`、`docs_adr_index_check.sh`、`docs_index_consistency_check.sh`、`docs_sync_check.sh --strict`、`agents_md_lint.py --all --strict`、`adr_pointer_resolution_check.py` 全绿。
- **结论**：双审完成、0 BLOCKER、SHOULD_FIX/NIT 已处置/记录；ADR-X.26 转 `Proposed`，关联 change 以 `backlog: cpptlm-tlm-unit-stream-bundle-leaf` 占位；下一步交 planner 立项，立项后回填 change 路径、AC 映射与 V26-1 基线 SHA。

---

## 2026-12-29 · 增量评审轮（选项 J / D26-8 决策增补）

> **触发**：用户 2026-12-29 裁决「走乙 = 正式评估『L2 流槽模板化』作为 ADR-X.26 新选项」，并**显式批准多轮 metis + oracle + critic**（v0.3 轮 oracle(1+1)/critic(1) 额度已用尽）。
> **评审对象**：`.rddf/reviews/ADR-X.26-l2-templating-option.md`（评估底稿）+ 其规范性增量落盘（ADR 选��� J / D26-8 / Consequences / V26-15 + doc21 §9.1）。
> **预算**：metis 1 轮 + oracle 1 轮 + critic 1 轮（BLOCKER 闭合复审 ≤1 轮）。**只审本轮增量**，不重开 D26-1~D26-7。

### 一、metis（gap 分析，材料）· 1 轮

6 节全部吸收 ⇒ 底稿 §1.1/§3/§4/§5/§6/§7/§8/§9 重构。关键产出：G-2 是**前置裁决**（不裁则 G-1/G-3/G-4/G-5 全部悬空）；G-3「模板化的对象是什么」是 G 成立与否的真正分界线；GAC-1~10 判据草案；「推迟 ≠ 免费」的成本命题。

### 二、oracle（审查域：其他审查）· 1 轮 — ❌ **REJECT**

**判定**：针对「底稿现稿 + 甲档草案结论」整体否决（**非**小修补）。

**根因**：① G-2 未裁即预决下游（Q1 标「已定 L2+Backend 复用」⇒ 排除 G2-d；Q3 标「已定 G3-a」越过依赖序）；② §1.2 把「Backend 接口不复制」设为 G 必要条件，与甲实际形态（G2-d 按族复制）**自相冲突**，且「Backend 复用性 ⟺ L2 访问器可复用性、不可分开裁剪」是**伪因果**（非模板 `OtherLeaf` + 非模板 `OtherBackend::step(OtherLeaf&)` 本就可用强类型访问器）；③ G3-a 切小了问题——多接口组件的天然结构是**接口组组合**（DCache `up+down`、Fabric `M+S`、`up_`/`down_` 端口前缀），扁平 variadic L2 继承与真实下一族结构不匹配；G1-a 漏 `Dir`（方向决定单写者归属，`V26-5` 依赖）；④ GAC-1 判别力被夸大——1 通道标量样例**连已被否决的 G1-b 也能过**，无 `valid=1,ready=0` 负控（杀不掉 `fire=valid` 变异），且不触 CppHDL 桥接；⑤ GAC-3/4/5 技术错误（裸 `is_invocable_v` 对 0 参访问器判不出返回类型错配 / `decltype(accessor_i)` 不可编译 / `sizeof` 锁数组长度 / 引用的「fire[5] ↔ 5 流名」断言**原本不存在**）；⑥ §4 AC 矩阵**伪引文**（improvement 的 `AC-*` 编号被当作 `V26-*`；「33 叶子逐字段比对」在 V26-12/AC-8 **均不存在** ⇒ MemMapped 行为不变则**一行不改**）；AC-3「恰 5 限定在特化」是**自我制造**的需求；⑦ **选项字母 G 已被 `HybridCacheWrapper` 时序选项占用**（ADR 选项表 A~I）⇒ 本选项实为 **J**；⑧ G-5 把 `LastBeat` 拍快照与 payload 内 `last` 字段耦合 ⇒ **伪耦合**（不含 `last` 的流同样产生拍前快照）；⑨ 承诺的「第二族接口骨架」**未交付**；⑩ §6 成本表漏项（improvement 同步成本、评审对首刀 P0 排期的阻塞成本、CI/ASan 维护税、follow-up 测试写两遍的机会成本）。

**额外发现（对本轮窗口直接相关）**：**V26-1 对未入 git 文件存在 `git diff` 假绿** —— ADR-X.26/doc21 当前为 untracked，`git diff --name-only <base>` 对其恒为空、路径清单亦恒不变 ⇒ 「这些文件零改动」不可用裸 `git diff` 证明；须改用 sha256 内容快照，或先把 ADR/doc21 提交入 git。

**最小可行替代动作 = 丙+（修订版丙）**：首刀代码、D26-1~D26-7、V26-1~V26-14、范围外/Non-Goals **全部零改动**；ADR 只加「选项 J + D26-8(a)~(d) + Consequences 一条代价 + V26-15 纯文档判据」；doc21 只加 §9.1 非规范区；backlog 对账。

### 三、落盘（按丙+）

| 载体 | 改动 |
|---|---|
| `docs/adr/ADR-X.26-stream-bundle-leaf-layer.md` | Metadata AC 映射一句同步 · 选项表 **J** 行 · **D26-8(a)~(d)** · Consequences 正面收紧 + 负面加 1 条 · **V26-15（纯文档判据，已勾 `[x]`）** |
| `docs/architecture/21-stream-bundle-leaf-design.md` | **§9.1 协议族扩展缝候选边界（非规范性）** + `EXT-AC-1~6` 判据候选；§1~§8/§10 首刀契约**一字未动** |
| `.rddf/reviews/ADR-X.26-l2-templating-option.md` | 文首 supersede 说明 + 自身 10 条错误逐条修正 + §10 填 oracle REJECT 行 |
| `.rddf/improvement-suggestions.md` | P2 条目「增量裁决对账」段；**废止**误导性的单 `PayloadT` 首选表述；挂接 D26-8 |
| `.rddf/improvements/cpptlm-tlm-unit-stream-bundle-leaf.md` | 「实现约束/交办」补 **sha256 基线取证要求**（**不改 Acceptance/Out of Scope 正文**） |

**零改动核验（sha256 区段快照，⛔ 非裸 `git diff`）**：

> ⚠ **本表曾被 critic 判为取证不完备（SHOULD_FIX），已重出并纠正**（详见 §四）。原表 D26 行的快照命令 `sed -n '/^### D26-1 /,/^### D26-7 /p' | head -n -1` 的区间终点命中的是 **`### D26-7` 标题行本身**，`head -n -1` 再删掉它 ⇒ 实际只覆盖 **D26-1~D26-6**，**D26-7 正文不在证据内**。原文声称的「D26-1~D26-7 逐字一致」当时**未被证明**（结论很可能仍成立，但证据证不出所声称的命题）。
> **纠正方法**：反向重建修订前基线（反向应用本轮 6 处编辑），用 T0 记录的**全文件 sha256** 自校验（ADR `67d6caa8…` / doc21 `745f70f9…` 均**逐字节吻合** ⇒ 重建无误），再对基线与当前文件用**正确锚点**重算区段哈希。重建脚本存 `/tmp/opencode/adrx26-baseline/reconstruct.py`。

| 区段 | 修订前（重建基线） | 修订后（当前） | 覆盖 | 结论 |
|---|---|---|---|---|
| ADR D26-1~**D26-7**（38 行，**含 D26-7 正文**） | `7963eaa18032da5bec7141e7699424e9cec113c545f9578423322b72fb6aeff8` | 同左 | D26-7 在内 ✔ | ✅ 逐字一致 |
| ADR V26-1~**V26-14**（14 行，**含 V26-14**） | `4c632de8dd6673fc54c29b3373a6ef5c5936a4b561c3859372123b5b66640493` | 同左 | V26-14 在内 ✔ | ✅ 逐字一致 |
| ADR Metadata 范围外行（单行） | `18e180cc471ca4fb73d89f6665f1bd3e0da7e996da49ce173f34c24656d09145` | 同左 | 精确单行 ✔ | ✅ 逐字一致 |

**复核命令口径（防再犯）**：

```bash
# D26-1..D26-7（区间止于「### D26-8」之前，含 D26-7 正文）
awk '/^### D26-1 /{f=1} /^### D26-8 /{f=0} f' docs/adr/ADR-X.26-stream-bundle-leaf-layer.md | sha256sum
# V26-1..V26-14（区间止于「- [x] **V26-15」之前，含 V26-14 行）
awk '/^- \[ \] \*\*V26-1/{f=1} /^- \[x\] \*\*V26-15/{f=0} f' docs/adr/ADR-X.26-stream-bundle-leaf-layer.md | sha256sum
# Metadata 范围外行（单行；位置须先确认该行仍在第 18 行）
sed -n '18p' docs/adr/ADR-X.26-stream-bundle-leaf-layer.md | sha256sum
```

> ℹ **对 critic 的一处纠正**：critic 判定「V26-14 不在快照内」——复核发现原 **V26 命令并无 `head -n -1`**（只有 D26 命令有）⇒ V26-1~V26-14 当时**已完整覆盖**，其哈希 `4c632de8…` 本身正确。critic 的**主指控（D26-7 缺口）成立**；V26 部分为误读（现已由重建法独立复证，结论不变）。

### 四、critic（`review_profile: arch`，增量）· ✅ **APPROVE_WITH_CONDITIONS**

**判定**：`mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**。

**8 个 focus 点逐点**：① 选项字母（`\| J.` 与 A~I 格式一致、唯一、既有 `\| G.` 保留）**通过** · ② `D26-8` 与 `D26-1`/`D26-3`/Metadata 范围外/`V26-14` 无正面矛盾、且未把未决写成已决 **通过** · ③ 「一篇 ADR 承载多个独立决策点」**通过（边界情况）**——`D26-8` 与 `D26-6`「推迟项」同性质，ADR 尚为 Proposed 未签发 **通过** · ④ `V26-15` 防偷运 **通过**（附 §四 Finding-1 取证口径修正）· ⑤ doc21 §9.1 非规范性 **通过**（节头三重限定 + 决策真源指向 ADR + §10 未污染 + `EXT-AC-*` 不占 `V26-*`）· ⑥ `D26-8(b)` 技术事实 **通过**（抽查 3 项 CppHDL 实证：`down{"down_"}` 前缀与 up+down 两接口组、`ChStreamMux` 头注释明写无 `rst_n` + `select` sideband、>64-bit 截断在桥接 I/O 入口）· ⑦ 悬空指针 **通过** · ⑧ 过程日志混入 —— ADR 三处新增块**干净** ✅，doc21 §9.1 命中 1 处 **NITS-1**。

**arch 档九项自查**：与已签批 ADR/契约冲突 ✅ · 决策备选与回滚路径 ✅ · 文档内自相矛盾 ✅ · 未决写成已决 ✅ · 过程日志混入 ⚠ NITS-1 · 后果章完整 ✅ · Verification 为前瞻判据 ✅ · 元数据头膨胀 ✅ · 一篇 ADR 多决策点 ✅。

**Finding-1（SHOULD_FIX · 已闭合）**：§三 的零改动核验取证口径不完整（D26-7 缺口）⇒ 已反向重建基线并用全文件 sha256 自校验后重出区段哈希（上表），并把复核命令口径写入本记录。
**NITS-1（已闭合）**：doc21 §9.1 的「经 oracle 判定 REJECT」一句评审轨迹 ⇒ 改为「底稿见 …，结论 = 首刀维持非模板」。
**NITS-2（已闭合）**：ADR Status 行仍为 v0.3 ⇒ 更新为 **v0.4 · 2026-12-29 · 增量评审**；doc21 头部版本 **v0.2→v0.3**。

**结论**：**可放行 builder P0**（无 BLOCKER、无范围外发现、`D26-1`~`D26-7` 未重开、符合本轮预算约束）；无需用户裁决。

### 五、遗留（交 architect 归档后处理，非本轮增量）

- `docs/architecture/README.md:59` 的「决策源 `ADR-X.26` 起草中」为 **2026-12-28 architect 轮遗留的时效性失配**（ADR-X.26 现为 `Proposed`）——不属本轮增量范围，本轮**未动**；与 improvement「其他设计澄清…同归 architect 归档后处理」一致。
- `V26-1` 对**未入 git** 文件的 `git diff` 假绿已由 improvement「实现约束」段的逐文件 sha256 取证要求 + 本记录的区段快照口径封闭；**进一步根治**（先提交 ADR/doc21 入 git 使 P0 的 `<base>` 对其有真实 blob）属 T2 动作，见下。
