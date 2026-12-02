## Tasks

> 判据真源 = `proposal.md` 的 `## Acceptance`（A-1~A-31）+ AC↔V 映射表；实施形态 = `design.md`。
> 顺序不可调：**T1 → T2 → T3**（身份层）先于 **T4 → T5**（边界层）；T1 是 T2/T3/T5 的编译前提。
> **基线 commit**：`TLM_UNIT_BASELINE_COMMIT`（A-12/A-13 的判据依赖）。实施首日回填一行：
> `- 基线（base）: origin/main → <40 位 sha>`（取 `git rev-parse origin/main` 或 `git rev-parse main`），此后不再改。

- [ ] ### Task 1: `TxnBlock`（唯一投影）+ `TransactionTracker` 升级（唯一真源）
  - 新增 `include/core/txn_block.hh`：POD `TxnBlock`（8 字段 + 默认初始化器）+ `to_block()/from_block()` 唯一转换对 + `validate_block()`（A-21）—— 该文件**不依赖** `tlm/`。
  - 新增 `include/ext/txn_block_ext.hh`：`TxnBlockExt : tlm_extension<TxnBlockExt>`（唯一 extension）+ `get_txn_block()/replace_txn_block()` —— **依赖 `tlm/` ⇒ 落 `ext/`**（`include/core/AGENTS.md:87`）。
  - 升级 `include/framework/transaction_tracker.hh`：`TransactionRecord` → `TxnRecord`（收 `TxnBlock`）· **删 `payload_`** · 内部 `std::mutex` · `allocate_handle()` / `upsert()` / `with_record()` / `remove()` / `contains()` / `next_issued_` · `reset_for_testing()` 取 **(a) 账本非空 ⇒ fail-loud** · 上界 `< 2^62` · 单写者检查 + 测试钩子（`set_owner_tag_for_testing` / `set_next_handle_for_testing`）。
  - 判据：A-6③ / A-21 / A-24 / A-25 / A-27 / A-31。

- [ ] ### Task 2: `Cache*Bundle` 身份字段改版 + 全仓使用者迁移
  - `include/bundles/cache_bundles_tlm.hh`：删 `parent_id` · 改名 3（`transaction_id`→`txn_handle` / `fragment_id`→`sibling_index` / `fragment_total`→`sibling_total`）· 新增 5（`parent_handle`/`completion`/`type_id`/`payload_len`/`flags`）· 谓词迁移（`is_root` 改判 `parent_handle == 0`；分片谓词改由 `first`/`last` 与 `sibling_*` 承担）。
  - 按编译错误逐点迁移**全部** `Cache*Bundle` 使用者（51 文件）与 `FragmentMapper`（57 处）；**同一 commit** 收口（⛔ 不留两套字段并存的中间态）。
  - 判据：A-23（映射表逐项 + 禁词 + 双向往返 + 拍语义保留）/ A-29（其余族不得出现 `txn_handle`）。

- [ ] ### Task 3: 旧载体退役（唯一真源判据）
  - `include/ext/transaction_context_ext.hh` 身份四字段移除（`trace_log` 归账本 `hop_log`）；`include/core/sim_object.hh` 的 `TransactionInfo` 同批处置。
  - `include/core/packet.hh`：6 个身份 helper 改指向 `TxnBlock`（或删）；**取消两处静默回退**（`:88` / `:161`）；`set_transaction_id()` 不再自动建 `TransactionContextExt`。
  - `include/rtl/fragment_mapper.hh` 改向 `TxnBlock → beat_*`（RTL 拍字段不改名）。
  - 判据：A-22（§4.6 逐项处置表逐行取证）+ A-13（`transaction_context_ext.hh` **必须有 diff**）。

- [ ] ### Task 4: `TlmUnit` 基类（容器/节点统一）
  - 新增 `include/core/tlm_unit.hh`：`tick()` **非 final** + `on_tick()` 默认钩子；叶子形态 A（壳包 ChStream）/ B（Packet 直连）/ C（纯壳）。
  - `include/core/tlm_unit_error.hh`：`TlmUnitBoundaryError`，消息模板 `"[TlmUnit:<name>] <what>"`。
  - 判据：A-1（编译期 `static_assert` + `TickOverrideProbe`）/ A-18（零子单元 / 嵌套深度 / 装配路径）。

- [ ] ### Task 5: 边界 codec（4 条分水岭 + 三态水位 + 单 outstanding）
  - `include/core/tlm_unit_codec.hh`：`strict` / `ingress` 双模式（ingress 白名单见 `design.md` §8）；外部跳缺 `TxnBlock`/`handle==0` ⇒ fail-loud（A-3）；壳内跳哨兵 `txn_handle==0` ⇒ fail-loud（A-4）；回声校验 + 壳强制覆写（A-19）；三态水位（A-20）；`send()` 返回 false ⇒ fail-loud（A-26）；单 outstanding 断言（A-30）。
  - 测试：一个**共享断言函数**被两个 `TEST_CASE`（壳包 ChStream / Packet 直连）调用（A-2）。
  - 判据：A-2 / A-3 / A-4 / A-5 / A-19 / A-20 / A-26 / A-30。

- [ ] ### Task 6: 载荷注册表 + 构建接线
  - `include/core/payload_type_registry.hh` + `src/core/payload_type_registry.cc`：Meyers singleton、`0..255`、第 257 个 ⇒ 抛（A-7/A-8）。
  - `src/CMakeLists.txt` 的 `CORE_SOURCES` **显式列举** `core/payload_type_registry.cc`；`test/CMakeLists.txt` 的 ctest 表**显式注册** `[tlm_unit]`。
  - 判据：A-7 / A-8 / A-14。

- [ ] ### Task 7: `clone_for_split()` + `payload_resize` 顺序约束 + extension 生命周期
  - `include/core/packet.hh` 新增 `clone_for_split()`（含 `TxnBlock` 克隆）；`payload_resize` **只加注释**（不改行为）+ 1 个「先 resize 再写」单测。
  - extension 生命周期用例：`acquire → attach → release → acquire ⇒ nullptr`（+ 同 Packet 存活期可读的正向面）；`set_extension` 旧指针处理（ASan 干净）。
  - 判据：A-9 / A-10 / A-11 / A-25（UAF 面）。

- [ ] ### Task 8: 范围/冻结守卫 + 文档同步 + 全量回归
  - 守卫用例钉基线（`TLM_UNIT_BASELINE_COMMIT` + `run_git` fail-loud）：4 个冻结头零 diff（A-12）；`event_queue.hh` / `pcie_endpoint_ip.hh` 零 diff，而 `transaction_context_ext.hh` / `cache_bundles_tlm.hh` / `packet.hh` **必须有 diff**（A-13）。
  - 文档：`docs/architecture/15-tlm-unit-architecture.md` 的 P1 行加固定标记；`docs/architecture/02-transaction-architecture.md` §10 交叉引用更新。
  - 回归：`./build.sh && ./test.sh --mode off` 全绿；`[cep]` / `[pcie]` / `[dgpu_soc_timing]` 无回归；`--list-types` 输出不变；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过。
  - 判据：A-12 / A-13 / A-15 / A-16 / A-17（回滚面声明）。
