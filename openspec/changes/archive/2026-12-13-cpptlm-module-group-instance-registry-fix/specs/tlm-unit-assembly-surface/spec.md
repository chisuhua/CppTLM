## MODIFIED Requirements

### Requirement: tlm-unit-assembly-hook-failure

钩子失败 SHALL 由装配后阶段 `try/catch (const std::exception&)` 捕获 ⇒ `instantiateAll` 返回 false + stderr 含壳实例名与组件名；⛔ 异常 SHALL NOT 穿出。

- 失败路径 SHALL 撤销本层 `registerInstance`；撤销粒度为**按 `(owner, generation)` 整批**撤销（装配域 `AssemblyContext`，per `ADR-X.24` D2 清理点 2）—— 撤销范围**不少于**单名撤销；全量悬垂修复 SHALL NOT 作为本契约判据。
- 装配期吞并的异常与运行期 `TlmUnitBoundaryError` 的抛出语义 SHALL NOT 混同。
- JSON 拓扑接线 SHALL NOT 依赖 `init()`。

#### Scenario: 钩子失败转装配失败并撤销注册

- **WHEN** `on_assembled()` 抛异常
- **THEN** `instantiateAll` SHALL 返回 false，stderr SHALL 含壳名与组件名，进程 SHALL NOT 崩溃；本层 `registerInstance` SHALL 被撤销，重跑合法配置 SHALL 仍成功（变异：去 `catch` ⇒ 必红）

#### Scenario: JSON 接线不依赖 init

- **WHEN** 装配 JSON 拓扑且工厂不调用 `init()`
- **THEN** 接线 SHALL 仍成立
