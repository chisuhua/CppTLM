## ADDED Requirements

### Requirement: cep-ssp-runtime-l3-consumption

用户自定义 SSP 声明 SHALL 在**生产装配路径**上被真实消费：装配方 SHALL 依据引擎的 `params.ssp_id` 与桥实例 `protocol_version` 的 `user:<ssp-id>` 解析结果，注入 SSP 声明面与事件映射；注入失败 SHALL fail-closed（固定红因签名）并判红。⛔ 注入作用域 SHALL 限定为 **user-defined** 实例 ⇒ 既有 6 协议与 repo-derived SSP 零行为变更。

#### Scenario: 生产接线：user-defined SSP 实例被真实消费

- **WHEN** 装配一条绑定 user-defined SSP 实例的拓扑，其中引擎的 `params.ssp_id` 与该实例的 `user:<ssp-id>` 一致，且 `event_map_ref` 指向的映射文件已登记该 `ssp_id`
- **THEN** 装配方 SHALL 调用 `set_ssp_tables()` 完成注入且引擎 `ready()` 为真；SHALL NOT 出现「参数被静默忽略而配置仍为绿」的状态

### Requirement: cep-ssp-runtime-l3-exit-classes

运行期出口 SHALL 在数据层**逐类可分**：未注入 / 整条 flow 未声明 / 空事件序列 / 不在 L3 作用域，四类各有独立计数且两两不重合。⛔ 洞命中 SHALL 是**唯一**违例族；⛔ 静态不可达分支 SHALL NOT 配族计数。

#### Scenario: 四类出口逐类可分

- **WHEN** 分别构造未注入、flow 未声明、空事件序列、不在作用域四种情形
- **THEN** 四类计数 SHALL 分别递增且互不混淆；洞命中计数 SHALL 与其它计数分属不同族

