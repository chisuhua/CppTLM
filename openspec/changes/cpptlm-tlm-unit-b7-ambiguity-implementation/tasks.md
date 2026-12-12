## Tasks

- [x] ### Task 1: 实现 —— `collect()` 同名不剪枝（AC-2）
- [x] ### Task 2: `group:` 命中判定按**实例名部分** + 专属消息（AC-2 续）
- [x] ### Task 3: T1 / T2 / T3 判别用例（AC-3）✅ T1（红→绿）· T2（**对象链结构断言通过** + 变体② 仅 T2 红 ⇒ 承载「同来源嵌套剪枝」）· T3（**正控**：`r.ok == true` + 无专属消息 · dst 改 RouterTLM 避 PPR-15）
- [ ] ### Task 4: T4 / T5 / T9 / T10（AC-4）✅ T9（红→绿 + 变体①③ 红）· ✅ T4（与 T3 成对夹具 · 契约守卫）· ✅ T5（module↔leaf 同名 · 契约守卫）· ❌ T10 未落地
- [ ] ### Task 5: T6 / T7 / T8 / T11 / T14 / T15（AC-8）✅ T6（歧义集扩大本身不报错 · 正控）· ✅ T15（退化读法防护 · 正控）· ❌ T7 / T8 / T11 / T14 未落地
- [ ] ### Task 6: 决定性变异 T12（AC-5）◐ 变体②（仅同来源剪枝）✅ **实测：仅 T2 红**（符合 architect 2026-12-12 SU 的修正期望表）· 变体① / ③ 需在 T2/T3 加固后复跑 ⏳
- [ ] ### Task 7: 零回归差集 T13（AC-6）
- [ ] ### Task 8: counterfactual witness 限期调查（AC-9）
- [ ] ### Task 9: delta 核对 + 落序（AC-1 / AC-10）◐ delta 已写 + `openspec validate --strict` = valid（正文 452 字符 < 500）· 归档后逐句核对待 P3 · 落序 ✅（SU 已于 2026-12-11 落盘）
- [ ] ### Task 10: 收口（AC-11 + 遗留清扫）
