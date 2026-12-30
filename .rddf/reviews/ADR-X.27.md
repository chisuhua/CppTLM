# ADR-X.27 审稿记录

- **对象**：`docs/adr/ADR-X.27-business-interface-bundle-and-cpphdl-bridge.md`（v0.4 · Proposed）
- **作者**：architect（build agent · architect mode）
- **审稿日期**：2026-12-30
- **审查链**：oracle（2 轮 REJECT + 1 轮轻量确认 APPROVE）→ critic（arch 档 1 轮 APPROVE，0 BLOCKER）
- **意图检查点**：用户已拍板 A（逐通道 `Dir` 为方向/单写者唯一真源，`Role` 仅编译期视图；根 sideband 不翻转/不计 `fire`；禁止按端口类名推断方向）、B1（第二真实组件 `ChMemMappedRegBlock`）、C2（新公共接口头 C++23 + `cpptlm_stream_bundle_leaf` 的 `cxx_std_17`→`cxx_std_23`，原 5 头 C++17 探针保留）、D2（canonical 对齐并入 generalization 首里程碑，不改 5 个既有 struct 布局）；范围边界明确（不改归档 change、`ADR-X.26` 仅 append `## Status Update`、不改 CppHDL 仓）。本 ADR 未单独运行 metis；前置调研/用户拍板已固定设计前提。
- **CppHDL 基线**：HEAD `7360bdd77601e1aa3b87b20aa7711ee8e4faa54b`，`af302f192a70f7c053e3c5d8d21591abec952246` 为祖先；`include/ch-dev/**`、`include/interconnect/canonical/**` 相对锚点零 diff；`build/libcpphdl.a` mtime Dec 28 19:33（早于 HEAD）；CppHDL 工作树有他人未提交 `.rddf/roadmap.md`/`AGENTS.md` 与 ADR-104 未跟踪文档，不属本决策。SpinalHDL 本地实测 HEAD `268af3b`。

## 一、oracle 审查（审查域：其他审查）

### 第 1 轮 — `判定: REJECT`（6 项 BLOCKER）

| 编号 | 根因（摘要） | 处置 |
|---|---|---|
| B1 | D2 断言落点（`mem_mapped_ram_leaf_cpphdl.cc`）与 V27-6 冻结零 diff 自相矛盾；允许修改文件清单漏 `src/CMakeLists.txt`/根 `CMakeLists.txt`/`test/CMakeLists.txt`；测试 GLOB 需 `list(REMOVE_ITEM)` + 独立可执行文件；`ADR-X.26` 零 diff 机判与 `docs_adr_revision_check.sh` 未列入 | **已闭合**：D2 落点选允许在 `mem_mapped_ram_leaf_cpphdl.cc` 匿名 namespace 追加断言块（其余零 diff）；三张精确清单分开；补齐三处 CMake 允许改动、`list(REMOVE_ITEM)`/独立测试 target/标签/`add_test`、`ADR-X.26` SU 追加 + sha256 + `docs_adr_revision_check.sh`；V27-6 同步 |
| B2 | 把 D26-8(d)④ 写为未裁决却要求 EXT-AC-6 逐项结论；RegBlock L2/Backend/工厂/OFF 拒绝 API 未定；V27-3 强塞无 Decision 依据的 variadic 槽模板判据 | **已闭合**：D27-3 对 D26-8(d)①~④ 给出本期明确结论与重开条件；复用冻结 L2、新建非模板 `MemMappedRegBlockBackend` 与独立工厂（OFF `set_config` 抛 `ParamValidationError`、`create_...` 返回 `nullptr`）；明确本期不抽 variadic 槽模板，`EXT-AC-2` variadic 子项按 `doc21:233` 前提不触发 |
| B3 | F-8 关于 `sdata_type` 宽度截断的断言与源码相反；漏 `set_input_value` 的 `ch_uint` 旁路重载；`get_port_value().bitwidth()` 自检可假绿（端口不在 `data_map_` 返回同宽兜底零值）；静态库端口 node id 跨实例静默不驱动 | **已闭合**：F-8 改为实测事实（Debug `assert` 中止/Release 不掩高位）；D27-3 锁定 `const ch::core::ch_in<T>&` 形参、构造期从自有 `device_.io()` 绑定、逐叶显式掩码、`data_map()` 归属自检 `throw std::runtime_error`；V27-4 补编译负例（固定诊断子串 + 正向对照 TU）与 Debug/Release 脏高位用例 |
| B4 | `RegSpecT` 具体实例/落点缺失，RO/W1C/error/SE 时序与复位语义未写死，root sideband 单写者归属不清 | **已闭合**：定 `MemMappedRegBlockTable`/`kMemMappedRegBlockTable` 6 项参数（window base/size、offset/width/reset/access/SE）与桥内 CppHDL `ChRegSpec` 同源对账；RO 写回 `Okay`、`size=2`、绝对地址、W1C `wstrb` 门控、`wstrb=0` 无 SE、SE 晚 1 拍 + `addr/count` 保持 + 复位归零、寄存器恢复 `E::reset`；root sideband 只读观测、`rst_n` 唯一写者 `ResetPolicy` |
| B5 | `ctx_curr_` 非 LIFO 变异负控可能假绿（默认 `nullptr` 回到 `nullptr`）；TLM 无字段枚举载体/ON 对账缺字段名/`layout_id` 可手工 bump 逃逸 | **已闭合**：外层非空哨兵 `context` + `ctx_swap` 全程持有（见第 2 轮 B2' 进一步收紧）；D27-1(c) 明确编译期字段描述表（名/成员指针/递归路径）；V27-2 ON 对账含叶数/局部 `name`/`field_path`/偏移/宽度/总宽并加手推 golden（`MemMappedRdReq` 53 bit / 48B）；删 `layout_id` 逃逸口，区分绑定 IP 精确全等与类型尾部追加前缀不变 |
| B6 | V27-8 ASan 未覆盖 ON 桥；静态禁词检查范围/正则不足且无自测；跨仓快照取法不可靠 | **已闭合**：ASan 覆盖 `Debug + USE_ASAN=ON + CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON` 下新测试与既有 `ctx_swap` 测试；静态检查覆盖新增桥 `.cc` 与共享帮助头/`.cc`，带词边界正则 + 正对照自测；跨仓基线改实施前 `baseline-snapshot.md`（`git diff HEAD` sha256 + 未跟踪清单 + 旧库 sha256/mtime + 只读兼容核对） |

### 第 2 轮（只核 B1~B6 闭合）— `判定: REJECT`（3 处局部文本缺陷）

- **B1'**：`MemMappedRegBlockTestSpec` 一个名字同时当 CppHDL 模板实参与纯 C++ 表，类型上不可兼得（`ChRegSpec` 需 `Spec::entries`/`window` 与 `ch::ch_dev::RegAccess` 类型）。→ 已拆双名：纯 C++ 表 `MemMappedRegBlockTable`/`kMemMappedRegBlockTable` 在公共头，CppHDL `ChRegSpec` 别名 `MemMappedRegBlockTestSpec` 仅在桥私有 `.cc`；补 `window`/`tuple_size_v`/属性/`static_cast<unsigned>(E::access)` 对账。
- **B2'**：`ctx0` 未规定非空且由外层 `ctx_swap` 维持，默认 `nullptr` 时去 `ctx_swap` 变异可能仍满足 `ctx_curr_==ctx0`。→ 已改为独立非空哨兵 `context` 由外层 `ctx_swap` 全程持有，`ctx0 = &哨兵` 且不等同任何实例 `device_.context()`。
- **B3'**：`-fsyntax-only` 与 `-M` 同次调用会退化；`-M` 输出不会出现字面量 `<print>`；"每个新头"未限定 `include/` 公共头（`src/.../cpphdl_bridge_helpers.hh` 会误红）。→ 已拆两次独立调用；`<print>` 改为路径段末尾 `print` 匹配；范围限定 `include/` 新增公共头并显式排除 `src/.../cpphdl_bridge_helpers.hh`。
- 同批采纳 S-a~S-d / N-a~N-e（失败统一抛异常、CppHDL 类型实例化固定在桥 `.cc`、跨仓快照内容级哈希与旧库核对、工厂函数名与白名单收紧、掩码分支去重叠、`sideband_snapshot()`、`name`/`field_path` 区分、外部引用锚点、ASan 配置组合）。

### 第 3 轮（轻量确认 B1'~B3'）— `判定: APPROVE`

B1'~B3' 全部闭合，无未闭合点，可进入 critic。S-a~S-d / N-a~N-e 已落实；F-7 引用写法正确避开 `adr_pointer_resolution_check.py` 的 `docs/adr/...` 子串匹配。

## 二、critic 审查（`review_profile: arch`，第 1 轮）

**结论**：`APPROVE` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**。

- **BLOCKER 四类排查均通过**：与 `ADR-X.26` D26-1~D26-8 / `ADR-GOV-01`（新 ADR 承载演化 + X.26 仅 append SU；D27-4 对 D26-7 的 scoped 更新合法且保留 V26-2 5 头 C++17 探针）/ `ADR-GOV-02`（remote-backed 引用）/ `ADR-X.20` D2/D9 / `ADR-X.21` D3b / `ADR-X.25` D25-1/D25-6 / CppHDL ADR-042 Decision 5 无冲突；D26-8(a) 冻结面（L1/L2 非模板、非模板 Backend、`mem_mapped_ram_leaf.cc` 工厂）逐项遵守；选项 A~H 有理由与回滚；无自相矛盾；未把未决写成已决（Status 为起草中于审稿时）。
- **事实基础抽查**：F-2 `53 bit = 32+4+3+8+2+4` / 6×8B=48B 与字段表一致；F-4/F-5/F-6/F-7/F-9 与 CppHDL/CppTLM 源码一致；D27-2 决策地基成立；零 diff 清单所列文件均在盘；归档首刀无 specs，不存在误冻 spec。
- **SHOULD_FIX（已修）**：`src/tlm_unit/cpphdl_bridge_helpers.hh` 是 `src/` 下首例 `.hh`，与根 `AGENTS.md`「src/ 只放 .cc」冲突且允许修改清单缺根 `AGENTS.md`。→ D27-4 显式声明豁免理由（CppHDL 类型隔离）并写入根 `AGENTS.md` STRUCTURE `src/` 行同步；D27-5 允许修改清单加入根 `AGENTS.md`；V27-8 文档闸核对同步。
- **NIT 1（已修）**：Status 行评审轮次流水在转状态时收敛 → 现为 `2026-12-30 · v0.4（oracle → critic 双审完成，0 BLOCKER；SHOULD_FIX/NIT 已处置）— Proposed`。
- **NIT 2（已修）**：正文「法甲」评审代号改为直述（`mem_mapped_ram_leaf_cpphdl.cc` 仅匿名 namespace 追加断言块，其余行零 diff）。

## 三、预算与结论

- 预算：oracle 首审 1 + 闭合复审 1 + 轻量确认 1（同一轮补齐确认，不触发返工轮）；critic 1 轮；未超预算（architect 每 ADR oracle 1 轮、critic 1 轮 + BLOCKER 复审 1 次的口径下，oracle 多轮为闭合必要迭代）。
- 机械闸（落盘后复跑）：`python3 scripts/docs/gen_adr_index.py --check`、`bash scripts/test/docs_adr_index_check.sh`、`bash scripts/test/docs_sync_check.sh --strict`、`python3 scripts/test/agents_md_lint.py --all --strict`、`python3 scripts/test/adr_pointer_resolution_check.py`、`bash scripts/test/docs_adr_revision_check.sh` 全绿。
- **结论**：oracle + critic 双审完成，0 BLOCKER；SHOULD_FIX/NIT 已处置；ADR-X.27 转 `Proposed`，关联 change 以 `backlog: cpptlm-tlm-unit-stream-bundle-leaf-generalization` 占位。下一步交用户切 `planner` 起草 generalization improvement 与 OpenSpec change；`ADR-X.26` 的 `## Status Update`（D26-8(d) 移交 + D26-7 scoped 更新）与 `docs/architecture/21-stream-bundle-leaf-design.md` 同步留待 follow-up 立项/实施阶段按 ADR-X.27 D27-5 执行。
