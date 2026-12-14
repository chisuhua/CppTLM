## Tasks

- [x] ### Task 1: 实现 —— `collect()` 同名不剪枝（AC-2）
- [x] ### Task 2: `group:` 命中判定按**实例名部分** + 专属消息（AC-2 续）
- [x] ### Task 3: T1 / T2 / T3 判别用例（AC-3）✅ T1（红→绿）· T2（**对象链结构断言通过** + 变体② 仅 T2 红 ⇒ 承载「同来源嵌套剪枝」）· T3（**正控**：`r.ok == true` + 无专属消息 · dst 改 RouterTLM 避 PPR-15）
- [x] ### Task 4: T4 / T5 / T9 / T10（AC-4）✅ T9（红→绿 + 变体①③ 红）· ✅ T4（与 T3 成对夹具 · 契约守卫）· ✅ T5（module↔leaf 同名 · 契约守卫）· ✅ T10（perspective：内层不歧义 / 外层歧义 · 同一组物理重名）
- [x] ### Task 5: T6 / T7 / T8 / T11 / T14 / T15（AC-8）✅ T6（歧义集扩大本身不报错 · 正控）· ✅ T15（退化读法防护 · 正控）· ✅ T7（由 `V22-10` **归位**到 B-7 面 · tag `[b7-ambiguity]` ⇒ `[v22-10]` 计数 3→2）· ✅ T8（wildcard + 字面成员 · 唯一前缀隔离进程级注册表）· ✅ T11（顺序反转 / 重跑 ⇒ 歧义名集合一致）· ✅ T14（发现并修复 T2 的 `ensure_registered()` 缺失 ⇒ 11 例单跑 / 套件跑全一致）
- [x] ### Task 6: 决定性变异 T12（AC-5）✅ 变体①（**T1/T2/T9 红** + T3 绿 ⇒ 与 2026-12-12 SU 表逐条吻合）· ✅ 变体②（仅 T2 红）· ✅ 变体③（**仅 T9 红**）⇒ 三次均绑定 case 名留档 + 变异后 `git diff --stat -- src/ include/` 为空 + `grep MUTATION` 0 命中
- [x] ### Task 7: 零回归差集 T13（AC-6）✅ 回归差集（before PASS \ after PASS）= **0**；新增集 = 4 例（T1/T2/T9/T11）；`group:` 配置 5 份可运行者输出**逐字节相同**；`configs/base.json` 为 `$ref` 片段 ⇒ 不可独立运行（由 `[config]` 覆盖）
- [x] ### Task 8: counterfactual witness 限期调查（AC-9）✅ 四选一 = **no-op**（跨壳形态 W1/W2：连接被**静默丢弃**，stderr 全空）· 子形态如实记录：W3 = **错误绑定**（本层同名实例 ⇒ 绑定落在本层那个）· W4 = **PPR-15**（本层同名实例是 TlmUnit）· 临时探针已删（`grep PROBE` 0 命中）
- [x] ### Task 9: delta 核对 + 落序（AC-1 / AC-10）✅ delta 已写 + `openspec validate --strict` = valid（正文 452 字符 < 500）· 落序 ✅（SU 已于 2026-12-11 落盘）· ⚠️ **归档后**的逐句核对（`:181`/`:195`/`:196` 三句 + F-14 指针 0 命中 + `host_` 句删/留）**不计入本 task** ⇒ 落在 `design.md` §7「归档后核对清单」+ 交接包 §8
- [x] ### Task 10: 收口（AC-11 + 遗留清扫）✅ 登记行已存在（planner 侧）· 分工表 + 交办清单已落 `design.md` §6 + 交接包 §5/§6（architect A1~A4 / planner P1~P2）· 遗留清扫：MUTATION / PROBE / TODO / FIXME 在**本 change 范围内 0 命中**（`grep` 命中的 4 条均在范围外的既有文件）· ⚠️ P2.5（user 裁决）→ P3 归档属**阶段推进**，不计入本 task
