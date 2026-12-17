# 审稿记录 — `docs/architecture/18-tlm-unit-blueprint-registry-design.md`（D5 / V16-6）

- **产物**: 架构设计文档（v0.2，Draft）
- **档位**: `arch`
- **日期**: 2026-12-17
- **审查者**: metis（gap 分析 · 完成）· oracle（复核 · 对 v0.1 判 **REJECT**，v0.2 未复审）· critic（**未启用：OpenCode Go usage limit / quota**）
- **状态**: ⚠️ **未取得 independent critic 结论**；按「审查者不可用」降级：执行 architect 内置自检清单，文档保持 Draft，待 critic 恢复后补审。

## 一、metis 审查意见处置（v0.1 → v0.2）

| metis 发现 | 处置 |
|---|---|
| V16-6 证据仅靠测试夹具，缺真实生产容器 | 已改为：真实 `CepMeshInterconnect` 两实例同蓝图 + `ComputeCluster cu_count=2` 作为主证据（V16-6c/d），测试夹具仅辅助 |
| 类型默认注册表必须被真实容器消费 | 已选定 `CepMeshInterconnect` 为唯一生产消费点（§3.2）；新增端到端 AC（V16-6b） |
| `#T` 键口径与短名注册不符 | 已改为 JSON `type` 短名 / `get_module_type()` 口径；删除 `REGISTER_BLUEPRINT` `#T` 宏 |
| `params.template` 准入与静态 `param_admission` 矛盾 | 已收敛：D5 不给 `ComputeCluster` 等加 `template`；仅 `CepMeshInterconnect`（已有 `template` 声明）消费；semantic admission 静态 |
| 缺逐容器责任表 / 无路径既有行为 | 已补 §3.3 表（含 `TpcCluster` 无 `cu_template` 抛错、`ComputeCluster` silent no-op 等） |
| `ApuSoC` 单默认注册悬空 | 已明确不消费 `ApuSoC` 单路径注册，并列为 O-1/O-2 开放项；补测试负例 |
| 显式空路径 vs 默认回退 / 递归风险 | v0.2 采用 R2/R3 解耦（R2 不接入 registry）+ 显式空 `template` 抑制默认；补递归/边界说明 |
| 缺 V16-6 正控/双向/负控/卫生 AC | 已补 V16-6a~f + §4.3 变异/负控说明 |
| `REGISTER_BLUEPRINT` 选项未决 / AI slop | 已删除宏；不用独立 helper 过度抽象，仅保留最小 `resolve_blueprint_path` |
| 路径/CWD / 临时蓝图落点 / `--list-types` 对账 | 已在 §3.3 / §4.2 / R-4 明确 |

## 二、oracle 复核处置（v0.1 判 REJECT → v0.2 修订）

| oracle 发现（高影响） | v0.2 处置 |
|---|---|
| 1. R2/R3 混同 + `ComputeCluster` `cu_template=""` 递归陷阱 | §2.1 术语澄清 + §3.2/§3.3：D5 只覆盖 R3；`ComputeCluster`/`TpcCluster`/`GpcCluster`/`GpuCluster` 的 `cu_template` **不接入** registry 回退链 |
| 2. 无生产消费点 + `param_admission` 动态表矛盾 | `CepMeshInterconnect` 作为生产消费点；参数准入静态，`set_config` 仅记录显式性，`simulate_instantiate` 解析 registry；不用可变 map 决定未知键 |
| 3. `#T` 键口径前提不成立 | 改为 JSON 短名键；删 `#T` 宏；V16-6a 明确短名先例 |
| 4. V16-6c/d 假绿/不可观测/夹具落点与 cwd | 补正控（A 对端 == N 先断言）、双向状态/端口断言、对象地址/`getStableId()`、`PacketPool` 归零；临时蓝图放临时目录/绝对路径（`CPPTLM_SOURCE_DIR`） |
| 5. `TpcCluster` 缺 `cu_template` 抛错事实漏写 | §3.3 责任表 + V16-6e 逐条回归补入 |
| 6. 冲突检查前插入 / 静态初始化 terminate / RAII | §3.1/§3.5：先检后插、运行期冲突用例、RAII snapshot/restore、静态初始化冲突说明 |
| 7. 路径 CWD / 全局共享设施 / 夹具单次 instantiate | §3.4 免责 + §3.5 路径口径 + §3.3 单次 `instantiateAll` 合并约束 |
| 8. 跨 DSO 作用域 | §3.1/§3.5/R-3 声明每链接镜像一份 |
| 9. `ApuSoC` 注册悬空 / `params.template` 写法 | §3.2/§3.3/O-1 明示；`params.template` 指模块 `params` 对象内 `template` 键 |

## 三、critic 调用结果

- 调用 `subagent(critic)` 失败：**OpenCode Go usage limit / quota**（未返回审查结论，未进入子会话评审）。
- 按「审查调用失败不重试、不换模型重试」：不重试。
- 按「审查者不可用」降级：下方执行 architect 内置自检清单；**不将不可用视为通过**；文档保持 Draft，待 critic 恢复后补审。

## 四、architect 内置自检清单（审查者不可用降级）

> 对照「architect 产出形态契约」四要素 + `arch` 档审稿判据摘要逐条。

### 4.1 产出形态四要素

- [x] **元数据**：版本/状态/作者/Parent/关联 change/AC 映射/审稿报告指针齐备（文档头部）。
- [x] **选项对比 ≥3 行**：D5-1 注册表落点 4 方案；D5-2 解析优先级 4 方案；§2.1 R2/R3 边界表。
- [x] **独立后果/代价章**：§5 正面 / 负面代价 / 回滚 + 风险表（v0.2 已补）。
- [x] **Verification 前瞻判据**：§4.2 V16-6a~f 可勾选判据 + §4.3 负控/变异。

### 4.2 `arch` 档 BLOCKER 自检

1. **与已签批 ADR 冲突且未走取代流程**：无。D5 在 doc16 §3.6 / D3-α 裁决范围内，不改 ADR-X.17 参数准入、不触碰 X.21 D3b。
2. **决策缺备选方案/取舍理由/回滚路径**：有选项对比、理由与 §5 回滚；R2/R3 边界与默认注册策略均已列出被否方案。
3. **文档自相矛盾**：检查 v0.2：`CepMeshInterconnect` 为唯一 R3 生产消费点；`ComputeCluster`/`ApuSoC` 不接受 `template`；显式空 `template` 抑制默认；R2 不回退 registry；无矛盾。⚠️ O-1 的 `ApuSoC` 注册不消费语义已显式文档化并列入待评审项。
4. **未决问题写成已决**：O-1（ApuSoC named-slot）/O-2（既有容器官方默认）/O-3（R2 通用 template）/O-4（product example）保持开放，未伪装已决。

### 4.3 `arch` 档 SHOULD_FIX 自检

- 决策陈述/正文长度：文档约 200 行；决策/边界集中，无推导日志灌入正文。
- 过程日志：详细审查过程只在本审稿记录；文档 §6 仅留指针与状态（v0.2 已收紧）。
- 后果/代价：§5 已独立成章。
- Verification：全部为前瞻判据 + 变异/负控说明，不是实测日志。
- 元数据头：未承载版本史。
- 单一文档聚焦：D5 注册表 + R3 解析 + V16-6 隔离为同一决策链；未包含 D3-β/P5/P6。

### 4.4 诚实边界

- 内置自检**不替代**独立 critic 审查；设计文档仍为 **Draft**，不得据此宣称 critic 通过或 V16-6 闭合。
- oracle 对 v0.1 的 REJECT 已按意见修订为 v0.2，但 **oracle 尚未对 v0.2 复审**；按流程 v0.2 待 critic 补审（以及如评审要求再走 oracle 复审）。

## 五、critic 补审结果与 v0.3 处置（2026-12-17）

- **critic 结论**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**（首次有效 critic 审查；上次因 quota 未执行）。
- critic 确认：R2/R3 解耦、`CepMeshInterconnect` 唯一消费点、删除 `#T` 宏、显式空抑制、V16-6a~f 判据与代码事实一致；无与已签批 ADR/doc16 D3-α 裁决/ADR-X.17 静态准入的硬冲突。

### SHOULD_FIX 处置（全部落 v0.3）

| # | critic finding | v0.3 处置 |
|---|---|---|
| SF-1 | §3.3 `ApuSoC` 段自相矛盾 + 悬空问句 + O-1 编号碰撞 | 删除「不允许注册/是否拒绝」矛盾句；改为**注册表通用 API、注册成功 ≠ 被消费**；消费方由容器自身解析逻辑决定（不在 registry 参与参数准入）；`ApuSoC` 注册不被消费并测试锁定；新增 **O-5**（消费方 opt-in 标记/白名单，另案） |
| SF-2 | 漏写 exposed external label 顶层全局唯一，V16-6d 装配会被阻断 | §3.4 增补全局约束：同 root 内两实例 external label 必须互异（同名 ⇒ 装配期硬错误）；内部端口解析按容器作用域（机制成立）；V16-6d 新增前置子项「external label 互异；同名 ⇒ 硬错误」 |
| SF-3 | `CepMeshInterconnect::template_path()` 在 D5 后语义未定义，V16-6b 缺观测面 | §3.2 明确 `template_path()` 返回**生效路径**（显式或 registry 默认；无则空串），显式路径语义不变；V16-6b 以之 + `internal_factory` 实例作观测面 |
| SF-4 | 「零生产注册」能力宣称边界未写清 / doc16 §5 D5 回滚单元不一致 | §4.2 回填条目增能力宣称边界（V16-6 闭合 = 多实例隔离已证；生产类型级默认使用不在 V16-6 内 O-2/O-3）；同步 `doc16` §5 D5 回滚列为「注册表 API + CepMeshInterconnect 解析分支（单 change 可 revert；未注册默认时行为等价）」 |
| SF-5 | V16-6c「修改加载副本」无生产可观测面 | 改为「修改 A 的内部实例参数/状态不影响 B」；`copy_blueprint_instances` 值拷贝移至 helper 单元级断言 |
| SF-6 | 审稿过程日志留在决策文档正文 | 文档头部版本行与 §6 收敛为当前状态 + 审稿记录指针；过程只留本审稿记录 |

### NIT 处置

- V16-6e 证据指针改指 `test/test_tlm_unit_blueprint_contract.cc:165-176`（无模板 no-op）；保留 `test_simmodule_gpu_hierarchy.cc:22-36` 带模板正控注。
- §3.5 补明「`./a.json` 与 `a.json` 视为不同 path 并触发冲突」，有意取舍。
- §3.2 补 helper 落 `blueprint_contract.hh` 时按 §1 契约校验 / §2 路径解析分段注释（或独立 `blueprint_path_resolution.hh`）。

### 状态

- **v0.3 收尾完成，critic 条件全部处置；无 BLOCKER，不触发返工复审（审查预算 1 轮用尽，按条件放行）。文档仍为 Draft（待 planner 立项/实施），V16-6 未闭合。**
