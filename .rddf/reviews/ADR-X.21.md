# ADR-X.21 审稿报告 — TlmUnit 外部 Packet 平面契约

> 审查域: 其他审查（非治理面）
> 审查对象: `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`
> 审查者: oracle（2 轮）+ critic（1 轮）
> 日期: 2026-12-03

## 意图陈述
D2 实施前钉死 TlmUnit 外部 Packet 平面契约：是否新造连接键/端口族、失败路径、成功路径跨平面直连、Step 7c 分流、时序、所有权/背压。范围：只做 D2 前置契约，不改 ADR-X.20 已签批决策，不实现代码。

## 轮次与结论

| 轮 | 审查者 | 结论 | 要点 |
|---|---|---|---|
| 1 | oracle | REJECT | BLOCK-1：跨平面「成功路径」无守卫（Step 7a mirror 使 TlmUnitPacketPort↔ChStream 双端可解析被静默建成）+ wildcard/裸名；BLOCK-2：Step 7c 四后缀/顶层 ChStream 规则会判死宿主 exposed 子 TlmUnit（D7 祝福路径不可实施）。 |
| 2 | oracle | APPROVE_WITH_CONDITIONS | B1/B2 闭合（D3b/D7b + V-3e/V-3f）。条件：D4「Step 6 分类后 ∧ Step 5 去重前」字面不可满足（去重物理先于分类）⇒ 改为「分类函数前置到 Step 5 去重循环内」。 |
| 3 | critic | APPROVE_WITH_CONDITIONS（0 BLOCKER，mergeable yes，scope_exceeded false） | D5 曾与 ADR-X.20 D4「一律 deep copy」字面冲突，评审期间已改为「入向/出向分离 + 出向一律副本」⇒ 闭合。SHOULD_FIX：D5 旧标签残留、本地始发 release 责任、D7 孙层 vs X.15 单层口径。 |

## findings 处置

| # | 级别 | 内容 | 处置 |
|---|---|---|---|
| 1 | BLOCK-1 | 跨平面成功路径无守卫 / wildcard / 裸名 | ✅ 新增 D3b 平面守卫 + D3 禁 wildcard/裸名 + 命名约束 + V-3e |
| 2 | BLOCK-2 | Step 7c 判死宿主 exposed 子 TlmUnit | ✅ 新增 D7b 分流（复用 classify_endpoint，先于 ④/⑤）+ V-3f/V-3g |
| 3 | 条件 | D4 检查点顺序不可满足 | ✅ 改为「classify_endpoint 前置到 Step 5 去重循环内」 |
| 4 | SHOULD_FIX | D5 与 X.20 D4 冲突（纯转发不复制） | ✅ 改为「入向接收方释放 / 出向一律副本 / 本地始发始发方释放」 |
| 5 | SHOULD_FIX | D5 旧「三态」标签残留 | ✅ 清除 |
| 6 | SHOULD_FIX | 本地始发原始 Packet release 未指派 | ✅ 新增「本地始发」条 |
| 7 | SHOULD_FIX | D7 孙层 vs X.15 多层硬错误口径 | ✅ 加层数口径注（X.15 仅约束 Step 7c ChStream；TlmUnit 分支不承诺多层，V 仅单层） |
| 8 | NIT | F-12 通配文件名 | ✅ 改全名 |
| 9 | NIT | V-3e 评估时点 | ✅ 注明 7a mirror 之后 |

## 结论
0 BLOCKER；SHOULD_FIX/NITS 已逐条处置；Status 推进为 Proposed。残留（DSO 层数、多层暴露）已显式延后到 D2 change design。
