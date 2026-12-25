# cep-refkind-coverage Specification

## Purpose
统一「证据来自哪一类来源」的标签体系,使跨载体的来源类型可以互相比对;同时不允许标签脱离各载体自己的来源清单自由生长 ⇒ 避免「标签统一了但含义各说各话」。

## Requirements

### Requirement: cep-refkind-coverage

CEP 的**来源类型标签**(`RefKind`)SHALL 覆盖全部**有逐格 `basis`** 的状态载体。`RefKind` SHALL 只作**跨载体统一的类型标签**;各载体的**来源清单 SHALL 自治**(本地 `SourceId` + 逐来源许可表)⇒ 全局注册表与本地清单**不是同一真源**。

载体 SHALL 提供 `ref_kind_of(basis)` 与 `basis_ref_kind_consistent(basis)`,且后者 SHALL 具备**鉴别力**:把 `PublicDirect` 的格指向**非公开来源**(`Derived` / 仓内 ADR 锚点)SHALL 判红。

⚠️ 接入 `RefKind` **不**改变任何载体的 `basis` 取值 / `pending` / 来源枚举 / 许可表(⛔ 零追溯降级);⚠️ 由**公开非规范来源**支撑的族 SHALL **恒不**出现 `spec_clause` ⇒ **不计入 B3b**(per `07 号` SU · 四 D-1)。

#### 载体自足性的**唯一白名单**(准入条件与登记)

载体接入 `RefKind` 时**需要**引用来源类型注册表 ⇒ 与「载体自足性」判据(禁引号形式 include 项目内头)存在**结构性张力**。本 Requirement SHALL 登记该张力的**唯一豁免面**:

- **唯一白名单成员** = `"tlm_legacy/cep/source_registry.hh"`(纯 `constexpr` / `inline constexpr` 的 `RefKind` **四档**类型标签 + 全局来源注册表 + `resolve_explicit()`);
- **准入条件**(SHALL **全部**满足才可进入白名单):① **纯 `constexpr` / `inline constexpr`**(无运行期状态、无构造副作用);② **只依赖标准库**(⛔ 不 include 任何项目内头);③ **不引入**平台标识 / 区域表 / 转移判定 / 协议语义(⇒ 不破坏「载体自足」的实质);
- ⚠️ 白名单集合 SHALL **单一真源** = 本 Requirement ⇒ 各载体的自足性探针 SHALL **不自行扩张**该集合;探针的**实现形态** MAY 不同(如「只允许这一个」/「跳过这一个」),但**成员集合** SHALL 与本 Requirement **一致**;
- ⚠️ 载体自足性探针与**主测试** SHALL **同步**修改(否则二者漂移);
- ⚠️ 契约面 SHALL **不**以研究文档 / 台账的推断编号作为该机制的唯一锚(表述 SHALL 自解释)。

#### Scenario: RKC-01 —— 逐格一致性

- **WHEN** 遍历 `cxl_dcoh` 与 `nvlink_sharp` 的**全部** `basis` 表
- **THEN** 每格 `basis_ref_kind_consistent()` SHALL 为真;公开来源 ⇒ `public_nonnormative`;`Derived` / 仓内 ADR 锚点 ⇒ `repo_derived`

#### Scenario: RKC-02 —— 负控:非公开来源冒充 `PublicDirect` ⇒ 必红

- **WHEN** 构造 `PublicDirect` 且 `source` 为 `Derived`(cxl_dcoh)/ `AdrContract`(nvlink_sharp)的格
- **THEN** `basis_ref_kind_consistent()` SHALL 为**假**;同一格改为公开来源 ⇒ SHALL 为**真**(鉴别力)

#### Scenario: RKC-03 —— deferral 的机器可查登记

- **WHEN** 跑 deferral 登记闸
- **THEN** 4 族(`cxl_2_0` / `cxl_3_0_symmetric` / `nvlink` / `ualink`)SHALL **各有一条**登记,每条 SHALL 含 `disposition` / `blocking_type` / `reason` / `trigger_condition` / `ledger_entry`
- **AND** 每条 `ledger_entry` SHALL 在台账中**可解析**
- **AND** ⚠️ 本登记 SHALL **不**被读作「已达成」⇒ B3b-2 计数仍为 **0/4**

#### Scenario: RKC-04 —— 白名单**唯一**且**三处一致**

- **WHEN** 扫描 `ualink_inc` 的自足性探针(UIS-10)与 `nvlink_sharp` 的自足性探针(CP-05)源码中形如 `"tlm_legacy/cep/*.hh"` 的引号路径
- **THEN** 每处探针的该路径集合 SHALL **恰好** == `{ "tlm_legacy/cep/source_registry.hh" }`(多一个 ⇒ 必红)
- **AND** 契约面 `cep-refkind-coverage` SHALL 登记**同一**白名单路径与**准入条件**(三处一致)

#### Scenario: RKC-05 —— 第 4 档 `user_defined` 的语义与「两轴正交」

- **WHEN** 读取 `RefKind` 的档集合
- **THEN** 档数 SHALL 为**四**:`spec_clause` / `public_nonnormative` / `repo_derived` / **`user_defined`**(第 4 档 · per `ADR-CEP-24` 决策 4 与 SU 2026-11-27);第 4 档语义 = 「**用户自定义声明 · 无外部来源**」⇒ SHALL ⛔ 计入 `Direct` · ⛔ 计入 `B3b`;⚠️ 它是「**无锚点格**的**兜底档**」,⛔ **不是**「用户协议的协议级统一档」—— 逐格 `basis` SHALL 按内容选档,有外部锚点的格仍应挂既有三档(`ADR-CEP-24:117`)
- **WHEN** 以「未登记 id + 调用方**显式声明**『用户自创 · 无外部来源』」调用 `resolve_explicit()`
- **THEN** 结果 SHALL 为 `{kind = user_defined, registered = false}` ⇒ ⛔ **不得**隐式落 `repo_derived`
- **AND** 以「未登记 id + **未**声明」调用 ⇒ SHALL 仍为 `{kind = repo_derived, registered = false}`(既有 fail-closed 语义**零失效**)
- **AND** 以「**已登记** id」调用(不论是否声明)⇒ SHALL 仍按**登记**的档(逐格 `basis` 可挂既有三档)
- **AND** `user_defined` SHALL ⛔ 计入 `Direct` · ⛔ 计入 `B3b`
- **AND** ⚠️ **两轴正交**:`basis_kind`(证据**强度**轴:`primary` / `structural` / `analogical` / `derived`)与 `RefKind`(来源**类型**轴)SHALL 视为**正交**的两个轴 ⇒ 契约面 / 载体 SHALL ⛔ 以 `basis_kind` 的 token 充当来源类型,亦 ⛔ 反之
