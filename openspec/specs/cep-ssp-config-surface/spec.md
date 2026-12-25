# cep-ssp-config-surface Specification

## Purpose

让「**声明了一个协议**」与「**把声明放进去就能跑**」之间不再需要改代码：为 SSP 声明面提供**可配置的定位入口**（`cep.ssps` 四形态：文件 / **目录** / 内联 / 缺省），以**10 条布局规则**（固定红因码 `SSPCFG-01..12`）与**目录化冻结边界**（`configs/cep/std/` 逐件受 M1 冻结保护、`configs/cep/user/` 免授权）把「放一个 json」变成合法且可判的动作。本能力只覆盖**定位与登记**（where + what），⛔ 不交付**语义**（状态机 / perm 投影），⛔ 不闭合仿真回环。

## Requirements

### Requirement: cep-ssp-config-surface

CEP SHALL 为 SSP 声明提供**可配置的定位面**：用户把自己的协议声明放进 `configs/cep/user/<id>.json` ⇒ **零代码改动**即被 loader / 解释器 / 装配闸消费（⛔ 现状须改冻结文件 + 编译期常量 + N 处硬编码路径）。该面 SHALL 只交付**定位与登记**（where + what），⛔ SHALL NOT 交付**语义**（状态机 / perm 投影的正确性），⛔ SHALL NOT 闭合仿真回环。

#### Scenario: 用户协议零代码改动即被消费

- **WHEN** 在 `configs/cep/user/` 放置一个合规的 SSP 声明文档
- **THEN** loader SHALL 解析出该声明并纳入**合并后文档**
- **AND** ⛔ SHALL NOT 要求修改任何 C++ 常量、冻结文件或硬编码路径

#### Scenario: 能力边界不被越读

- **WHEN** 审视本能力交付物
- **THEN** 其 SHALL 只覆盖**形态与引用闭环**
- **AND** ⛔ SHALL NOT 被读成「协议语义已验证」或「已闭合仿真回环」

### Requirement: cep-ssp-surface-forms

`cep.ssps` SHALL 支持**四形态**：**文件**（字符串）、**目录**（字符串 ⇒ 扫 `<dir>/std/*.json` + `<dir>/user/*.json` 合并）、**内联**（对象）、**缺省**（键不存在 ⇒ 落 `configs/cep/`）。⛔ 内联**数组** SHALL 红。判定 SHALL 三态：显式给但不可读 / 畸形 / 0 个 ⇒ 红；**缺省**且默认目录不可读 ⇒ **不阻断**；缺省且可读却 0 个 ⇒ 红。

#### Scenario: 四形态各有正例

- **WHEN** 分别以文件 / 目录 / 内联对象 / 缺省四种取值加载
- **THEN** 前三者 SHALL 解析出等价声明
- **AND** 缺省形态 SHALL 落默认目录 `configs/cep/`

#### Scenario: 内联数组判红

- **WHEN** `cep.ssps` 为数组
- **THEN** SHALL 红（`SSPCFG-03`）
- **AND** ⛔ SHALL NOT 静默当作空声明

#### Scenario: 三态语义不混用

- **WHEN** 显式形态加载失败
- **THEN** SHALL 走**红**路径（`source_error`），⛔ SHALL NOT 走「不可用但不阻断」
- **AND** 缺省形态且默认目录不可读时 SHALL **不阻断**

### Requirement: cep-ssp-surface-rules

目录形态 SHALL 强制 **10 条规则**：只认 `std`/`user` 且**不递归** · `realpath` 不得逃出**给定根**（两侧都 realpath 后比较）· 禁 **symlink** · 相对路径相对 CWD · 判等前路径规范化 · `std/` 空或缺失 ⇒ 红（`user/` 可空）· `std/` 条目禁带 `source: user_defined`、`user/` 条目必带 · 其它子目录与根级 `.json` ⇒ 红 · 合并后**跨文件 `id` 重复** ⇒ 红 · 匹配路径含 `.`/`..` 段 ⇒ 红。⛔ 违规 SHALL 按**固定红因码**（`SSPCFG-01..12`）判红。

#### Scenario: 十条规则各有按签名红的反例

- **WHEN** 构造逃逸 / symlink / 非 `std`+`user` 子目录 / 根级 `.json` / 空 `std` / 跨文件 `id` 重复 / `std` 误带 `user_defined` / `user` 缺 `source` / 0 个 SSP / 含 `..` 段的路径
- **THEN** 每种 SHALL **按各自的红因签名**判红
- **AND** ⛔ 判据 SHALL NOT 仅断言「退出码非零」

#### Scenario: 冻结逃逸被封堵

- **WHEN** 匹配路径含 `.` 或 `..` 段
- **THEN** SHALL 红（`SSPCFG-10`）
- **AND** 该件 SHALL NOT 逃出冻结展开集

#### Scenario: 缺省形态与显式形态的红因不失真

- **WHEN** 显式形态失败而缺省形态不可读
- **THEN** 前者 SHALL 归因**红**、后者 SHALL 归因**不阻断**
- **AND** 两者 SHALL NOT 共用同一归因

### Requirement: cep-ssp-surface-merge

loader SHALL 返回**合并后文档**（全部条目 + 其来源文件与所属子目录），⛔ SHALL NOT 只合并 id 列表；所有消费者 SHALL 吃**同一份**合并文档。每件文件 SHALL 是**完整声明文档**（`{schema, ssps:[...]}`）⇒ 现有 `ssp.schema.json` SHALL 继续有效（⛔ 零 schema 变更）。

#### Scenario: 合并后文档与逐件来源

- **WHEN** 目录含 `std/` 与 `user/` 多件声明
- **THEN** 合并文档 SHALL 含**全部**条目
- **AND** 每个条目 SHALL 可追溯到其来源文件与所属子目录

#### Scenario: 跨文件 id 重复判红

- **WHEN** 两个不同文件含**相同 `id`**
- **THEN** SHALL 红（`SSPCFG-09`）
- **AND** ⛔ SHALL NOT 复用「同文档内重复」的既有码语义

### Requirement: cep-ssp-surface-freeze

`configs/cep/std/*.json` SHALL **逐件**进冻结清单（glob SHALL 为字面 `configs/cep/std/*.json`，⛔ 不得用 `**`）；`user/` SHALL **不在**任何冻结 glob；`configs/cep/` 根级 `.json` 计数 SHALL 为 **0**；同名判定 SHALL 按 **`id`**（⛔ 不按文件名）。旧 `include/tlm_legacy/cep/ssps.json` SHALL **物理删除**（⛔ 不留双真源）。冻结 glob SHALL 含**「匹配数 > 0」断言**（显式白名单，⛔ 不得推广为「所有 glob 必须非空」）。

#### Scenario: 逐件在集与空 glob 断言

- **WHEN** 校验冻结清单
- **THEN** `configs/cep/std/` 的每件 SHALL 在清单内
- **AND** 该 glob 展开匹配数为 **0** 时 SHALL 红（⛔ 空匹配不得静默冻结 0 件）

#### Scenario: 旧件退场无双真源

- **WHEN** 迁移完成
- **THEN** 旧路径 SHALL **不存在于磁盘**，且 SHALL **不在**清单内
- **AND** loader SHALL NOT 存在第二默认路径常量

### Requirement: cep-ssp-surface-migration

消费者迁移的完整性判据 SHALL 为**零残留**（代码域内旧路径字面量命中数 **== 0**，豁免清单仅含冻结 ADR/spec 引用），⛔ SHALL NOT 使用「N 处都改了」的计数判据。既有 SSP 判据（`E1~E16` · V-24-2 · `[IAG-09]/[IAG-10]`）SHALL **零回归**。冻结件中逐字引用旧路径的文本 SHALL 同步更新，`ADR-CEP-24` 的 V-24-14/15/17 SHALL 以 **append-only `## Status Update`** 重锚（⛔ 决策正文不动）。

#### Scenario: 迁移完整性零残留

- **WHEN** 扫描代码域内旧路径字面量
- **THEN** 命中数 SHALL 为 **0**（豁免清单逐条列出）
- **AND** ⛔ SHALL NOT 以「已改 N 处」作为通过依据

#### Scenario: 既有判据零回归

- **WHEN** 运行既有 SSP 判据与闸族
- **THEN** `E1~E16` · V-24-2 · `[IAG-09]/[IAG-10]` SHALL 全部保持绿
- **AND** ⛔ SHALL NOT 因迁移改变任一既有判据语义

#### Scenario: 冻结文本同步

- **WHEN** 旧路径从冻结面移出
- **THEN** 引用旧路径的冻结 spec SHALL 同步更新
- **AND** 相关 ADR SHALL 仅追加 `## Status Update`（⛔ 决策正文不改）

### Requirement: cep-ssp-surface-gates

SHALL 有专用闸逐条按**红因签名**断言 10 条规则 + 第 10 条 + 空 glob + 零残留（含 ≥2 条决定性变异）；该闸 SHALL 注册为 ctest 并登记到闸表 / 脚本表 / 目录表。`configs/cep/user/` SHALL **排除**出既有类型注册闸的扫描域 ⇒ 用户写坏的文件 SHALL 只红本能力的闸，⛔ SHALL NOT 红全仓 CI。

#### Scenario: 专用闸按签名判红

- **WHEN** 逐条注入 10 条规则的违规输入
- **THEN** 闸 SHALL **按各自红因签名**判红
- **AND** SHALL 至少含 2 条决定性变异（判别力自检）

#### Scenario: 用户面不污染既有闸

- **WHEN** 在 `configs/cep/user/` 放置一个畸形声明文件
- **THEN** 既有类型注册闸 SHALL **仍为绿**
- **AND** ⛔ SHALL 仅本能力的闸报红

#### Scenario: 载体登记齐全

- **WHEN** 校验新闸的登记
- **THEN** ctest 注册 / 闸表 / 脚本表 / 目录表 / 根目录结构树 SHALL 全部含它
- **AND** ⛔ 过程日志 SHALL NOT 进 AGENTS.md
