## MODIFIED Requirements

### Requirement: cep-flow-support-value-lock

CEP SHALL 对**本仓权威**协议实例（`include/tlm_legacy/cep/protocol_instances.json` 的 `repo_owned_instance_ids`）的 `flow_support` 声明值建立**值层的变更检测义务**：声明值发生变更时 SHALL 同步更新仓内期望表并附台账 Entry；期望表与声明源不一致时 SHALL 判红。

#### Scenario: 边界与依据（说明性限定）

- **WHEN** 对照本 Requirement 的权威边界与依据
- **THEN** 适用以下说明性限定（原文照录，不构成新增判据）：

  > **边界（⛔ 不得过度声称）**：本 Requirement 规定的是**变更检测义务**，**不**赋予本仓对声明值的**独立权威** —— 值的权威仍是声明源 `include/tlm_legacy/cep/protocol_instances.json`；**镜像实例**（`moesi_gpu` / `mesif`）的权威在 ArchForge，**不在本 Requirement 范围内**。
  > **依据**：`ADR-CEP-02 §2`（canonical 10 流清单）· `ADR-CEP-12 §13`（权威分区）· `ADR-CEP-04 §13`（第 6 种 SharerTracker 的追加式修订）。

#### Scenario: 期望表逐键登记 repo_owned 实例的 10 流声明值

- **WHEN** 契约测试加载期望表与声明源 `include/tlm_legacy/cep/protocol_instances.json`
- **THEN** 期望表 SHALL 覆盖 `repo_owned_instance_ids` 的**全部**实例，且两者的实例 id 集合 SHALL **双向相等** ⇒ 新增实例不得「无覆盖且绿」
- **AND** 每个实例的 `flow_support` SHALL 恰含 **10** 键，且键名 SHALL 与 canonical 10 流（`tlm::cep::kCanonicalFlowNames`）**逐名对齐**
- **AND** 每个期望值 SHALL 以**字面量常量**表达（⛔ 不得从声明源推导）⇒ 声明源与期望表不一致时 SHALL 判红
- **AND** 失败消息 SHALL 含 **实例 id + 键名 + 期望值 + 实际值**
- **AND** 域 SHALL 为 `repo_owned_instance_ids` 的**全集**（⛔ 不按 `status` 字段过滤）

#### Scenario: 期望表的出处逐条可核

- **WHEN** 契约测试校验期望表逐实例登记的出处
- **THEN** 每个实例的 `source` SHALL 指向**仓内存在**的文件，且该文件 SHALL 含所引锚点串
- **AND** 仓内**无逐值出处**的实例 SHALL 显式标注「无逐值出处（冻结口径）」
- **AND** ⛔ **不得**以「`ADR-CEP-12` 能力映射」作笼统背书 —— 该 ADR 的 `## Verification` 六条判据中**无**「逐实例 `flow_support` 值」对应项

#### Scenario: 反向控制证明判据有牙

- **WHEN** 对声明源的**内存副本**逐实例轮转翻转 1 个 `flow_support` 布尔值
- **THEN** 翻转后的值 SHALL **不等于**原值（⛔ 防止「true → true」空转）
- **AND** 期望表与副本的比对 SHALL 判否
- **AND** 失败消息 SHALL 含**实例 id + 键名**
- **AND** 被变异的实例数 SHALL 等于 `repo_owned_instance_ids` 的**全集**大小
- **AND** ⛔ **不得**采用「找到目标才断言」形态 —— 目标缺失时 SHALL 判红

#### Scenario: 持久反向 fixture 在脚本侧独立存活

- **WHEN** 仓内执行本 Requirement 的**持久**反向 fixture
- **THEN** 该 fixture SHALL 位于**脚本侧**（⛔ 不在 C++ 测试文件内）⇒ 删除 C++ 用例后 fixture 仍能令判据变红
- **AND** fixture SHALL 仅**写自己的临时目录**（⛔ 不改写仓内任何文件）⇒ 可安全进 ctest 并行运行
- **AND** 毒化态 SHALL 判红、未毒化态 SHALL 判绿
