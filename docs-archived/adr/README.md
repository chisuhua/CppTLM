# Archived CppTLM Framework ADRs

> **创建日期**: 2026-08-19
> **范围**: 本目录存放**已被替代 / 反转 / 撤销**的 CppTLM 框架层 ADR(`docs/adr/` 的归档区)
> **关系**: 活跃 ADR 位于 `docs/adr/`;SoC 应用层 ADR 位于 `docs/soc_arch/adr/`

---

## 归档清单

| ADR | 议题 | 归档原因 | 替代者 |
|-----|------|---------|--------|
| [ADR-X.15-cpptlm-v3-dgpu-extract.md](./ADR-X.15-cpptlm-v3-dgpu-extract.md) | cpptlm-v3-dgpu-extract(角色反转 + v3.0.0 BREAKING bump + 11 项删除清单) | 2026-08-19 v0.5 redo 反转(per Status Update 块);11 项删除清单全部撤销 | [`ADR-X.17-cpptlm-v05-mvp.md`](../../adr/ADR-X.17-cpptlm-v05-mvp.md) |
| [ADR-X.16-cpptlm-v05-redo.md](./ADR-X.16-cpptlm-v05-redo.md) | cpptlm-v05-redo(Net-new 取代 v3.0-extract,PTX-EMU submodule + adapter + per-warp precision,8 项决策) | 2026-08-19 MVP 切片(12 周 → 4 阶段 6-10 周);8 项决策保留为 MVP 决策依据 | [`ADR-X.17-cpptlm-v05-mvp.md`](../../adr/ADR-X.17-cpptlm-v05-mvp.md) |
| [ADR-DGPU-01-callback-worker-replaces-detached-threads.md](./ADR-DGPU-01-callback-worker-replaces-detached-threads.md) | CallbackWorker 替代 detached 线程 | 2026-12-24 用户裁决：📋 提案未签发，移入归档（登记 backlog 后续处理） | —（未签发；部分被引作已实施契约，引用面收敛见 backlog） |
| [ADR-DGPU-02-lifecycle-protocol-uniform-destruction.md](./ADR-DGPU-02-lifecycle-protocol-uniform-destruction.md) | LifecycleProtocol 状态机 + 统一析构顺序 + callback nullification 协议 | 同上 | — |
| [ADR-DGPU-03-data-driven-pcie-path-dispatch-registry.md](./ADR-DGPU-03-data-driven-pcie-path-dispatch-registry.md) | DispatchRegistry data-driven 替代 4 态 switch | 同上 | — |
| [ADR-DGPU-04-namespace-unification-ep-cache-test-isolation.md](./ADR-DGPU-04-namespace-unification-ep-cache-test-isolation.md) | DGpuSoc 命名空间统一 + EpCache lazy cache + 测试可访问性隔离 | 同上 | — |
| [ADR-DGPU-05-vram-storage-ownership.md](./ADR-DGPU-05-vram-storage-ownership.md) | VRAM backing 单一所有权归 DGpuBoard (vram_storage_) | 同上 | — |
| [ADR-DGPU-06-axi-mem-bundle-boundary.md](./ADR-DGPU-06-axi-mem-bundle-boundary.md) | AxiMemBundle vs PcieTlpBundle 边界严格分离 | 同上 | — |
| [ADR-DGPU-07-minimal-soc-evolution-seam.md](./ADR-DGPU-07-minimal-soc-evolution-seam.md) | Minimal SoC → 完整 GPU 演进 Seam 设计 (D3-D5 接口零变更) | 同上 | — |
| [ADR-DGPU-08-abi-freeze-policy.md](./ADR-DGPU-08-abi-freeze-policy.md) | ABI 冻结策略 (23 ABI 签名级 + 二进制级 0 diff + 0 新增约束) | 同上 | — |
| [ADR-DGPU-09-driver-visible-minimal-soc-scope.md](./ADR-DGPU-09-driver-visible-minimal-soc-scope.md) | Driver-Visible Minimal SoC 范围定义 (In Scope / Out of Scope) | 同上 | — |
| [ADR-DGPU-10-backing-naming-convention.md](./ADR-DGPU-10-backing-naming-convention.md) | Backing Storage 命名约定 (owner / injected 两级) | 同上 | — |
| [ADR-X.12-python-config-generator.md](./ADR-X.12-python-config-generator.md) | Python 配置生成器设计 | 同上 | — |
| [ADR-X.19-tlm-module-legacy-removal.md](./ADR-X.19-tlm-module-legacy-removal.md) | 移除 Legacy V2 遗留基类 `TLMModule`（2026-12-16 A2 收窄：只删 `TLMModule` + `FragmentBuffer`） | 2026-12-24 用户裁决：**一次性例外**（已实施且 ✅ Accepted，性质不同于「未签发提案」；代码/测试/文档闸已对齐，15/15 AC PASS；因与其他已实施 Accepted ADR 性质不同而单独归档，**不泛化**为通用规则） | —（无取代者；A2 删除面为现行有效实现） |
| [ADR-X.1-transaction-id.md](./ADR-X.1-transaction-id.md) | 事务追踪 ID 分配策略（✅ 已实施） | 2026-12-25 用户显式裁决：Tier 3 归档（ADR-GOV-01 D4）；存储/传播已被 ADR-X.20 D2/D4 部分取代（取代链见该 ADR Status Update + ADR-X.20 §关联） | `ADR-X.20` D2/D4（部分：身份载体/分配机制） |
| [ADR-X.7-transaction-handling.md](./ADR-X.7-transaction-handling.md) | 模块与框架层交易处理职责划分（✅ 已实施） | 2026-12-25 用户显式裁决：Tier 3 归档（ADR-GOV-01 D4）；子事务 id 空间（`g_sub_tid`）已被 ADR-X.20 D2 取代并退役；钩子分层原则保留（载体由 ADR-X.19 A2 删除） | `ADR-X.20` D2（部分：子事务 id 身份空间）/ `ADR-X.19`（钩子载体删除） |

---

## 归档原则

1. **不可变原则**:归档 ADR 的正文内容**保持不变**(per AGENTS.md "ADR 不可变"硬规则)
2. **历史决策追溯**:即使被替代/归档,归档 ADR 是重要的决策史 + Status Update 审计追溯
3. **例外不泛化**:`ADR-X.19` 是经用户裁决的**已实施 Accepted ADR 一次性例外归档**，不改变本目录「已被替代 / 反转 / 撤销 / 未签发提案」的常规归档口径
4. **恢复/复活边界（按 ADR-GOV-02 D3）**:
   - **未签发提案（📋）**：⛔ **不得“签发复活”原文件**；确需采用时须**新立 ADR**走 oracle→critic 双审 + 用户裁决（可引用归档件作为背景，但新 ADR 才承载决策效力）。
   - **已签发且已归档（✅/Accepted 等）**：仅在用户显式裁决下可 `git mv` 回 `docs/adr/`，并在原 ADR/取代链上补齐 Status Update；⛔ 不得绕过裁决静默恢复。
   并在 `docs/adr/README.md` 索引表追加条目 + 更新 `## Status Update` 段

---

## 状态说明

| 状态 | 含义 |
|------|------|
| 🟢 Accepted | 已批准或已实施(位于 `docs/adr/`) |
| 📋 Proposed | 起草中(位于 `docs/adr/`) |
| 🚫 Archived | 已被替代 / 反转 / 撤销(位于本目录) |

---

## 维护

- 新增归档: `git mv docs/adr/ADR-X.N-*.md docs-archived/adr/` + 在本 README 登记
- 复活归档: 同上反向 + 更新 `docs/adr/README.md` 索引表

---

**维护**: CppTLM Team · **最后更新**: 2026-12-25（新增 `ADR-X.1`/`ADR-X.7` Tier 3 归档；用户显式裁决）