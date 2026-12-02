# cpptlm-tlm-unit-kernel — Design

> 决策源：`docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（**Accepted**，2026-12-02 修订版）。
> 本文只记**实施形态**与**边界声明**；决策本身以 ADR 为准（D1~D9），实施细节以真源 `docs/architecture/15-tlm-unit-architecture.md` §4 为准。
> AC 编号以 `proposal.md` 的 `## Acceptance` + AC↔V 映射表为**唯一真源**（ADR 正文内的内联标注不作编号依据，偏差已在 proposal 登记）。

## 1. 范围与 Phase 归属

本 change = ADR-X.20 **Phase 1（PoC）**，三条主线：

1. **身份收敛**：唯一真源（全局 `TransactionTracker`）+ 唯一线上投影（POD `TxnBlock`），三载体共用；旧载体退役。
2. **边界单元**：`TlmUnit : SimModule`（容器/节点统一）+ 边界 codec（`strict` / `ingress` 双模式 + 回声 + 三态水位）。
3. **载荷元数据**：`payload_type_registry`（单一定义单元）+ `type_id`/`len` 并入 `TxnBlock`。

**不在本 change 内**：账本聚合（P2）· `TxnBoundary` 机械拆分（P3）· 时间层 tiebreak / Event 泄漏（P4）· 流水化叶子的独立关联 token（P5 前置）· 容器迁移（P6）· RTL 拍字段改名（独立 change，牵动 submodule）。逐条与 `proposal.md` 的 Out of Scope 一致。

## 2. 载体分层（实施形态）

```
                        ┌── 唯一真源 ──────────────────────────────┐
                        │ TransactionTracker（进程级单例 + mutex）  │
                        │   map<handle, TxnRecord> · next_issued_   │
                        └──────────────────────────────────────────┘
                              ▲                         ▲
               upsert/with_record                  to_block/from_block（唯一转换对）
                              │                         │
       外部 Packet 跳（不经 adapter）        壳内 ChStream 跳（adapter 重建 Packet）
       payload extension                    Cache*Bundle 8 个扁平字段
              │                                   │
    TxnBlockExt : tlm_extension<TxnBlockExt>   txn_handle/parent_handle/sibling_*/…
              └────────── 同一个 POD `TxnBlock`（同字段集，语义零有损）──────────┘
```

| 载体 | 形态 | 落点 |
|---|---|---|
| **真源** | `TxnRecord { TxnBlock id; uint64_t arrived_mask; uint64_t deadline; bool cancelled; bool is_complete; std::vector<...> hop_log; }` | `include/framework/transaction_tracker.hh` |
| **线上投影** | POD `TxnBlock`（8 字段，全默认初始化器 ⇒ `TxnBlock{}` 全 0） | `include/core/txn_block.hh`（新建） |
| **extension 包装** | `TxnBlockExt : tlm_extension<TxnBlockExt> { TxnBlock block; }` + `clone` / `copy_from` + `get_txn_block()` / `replace_txn_block()` | `include/ext/txn_block_ext.hh`（新建）—— ⚠️ 它**依赖 `tlm/`** ⇒ 依 `include/core/AGENTS.md:87` 必须落 `ext/`（`include/core/*.hh` 现状零 `#include "tlm/"`） |
| **Bundle 字段** | `txn_handle` / `parent_handle` / `sibling_index` / `sibling_total` / `completion` / `type_id` / `payload_len` / `flags` | `include/bundles/cache_bundles_tlm.hh` |

### 2.1 为什么 `TxnBlock` 不能直接继承 `tlm_extension`（实施形态澄清，非决策变更）

真源 §4.2 把 extension 载体写作「`tlm_extension<TxnBlock>`」。**实现上不可直接继承**：

- `TxnBlock` 必须 **trivially copyable**（Bundle 侧要逐字段 memcpy 语义、账本要能值拷贝、`clone_for_split` 要能整体复制）；
- `tlm_extension<T>` 带虚函数（`clone` / `copy_from`）⇒ 继承后 `is_trivially_copyable` 为 false。

⇒ 拆成两层：**POD `TxnBlock`（数据）** + **`TxnBlockExt`（唯一 extension 包装）**。判据 A-6 的「唯一 extension」指 `TxnBlockExt` 是仓内**唯一**的事务身份 extension，`TxnBlock` 是其载荷。⚠️ 这不是决策变更（D2 的「唯一线上投影」不变），属实现形态落定。

### 2.2 `handle` 分配与账本 API（替换现状）

现状 `TransactionTracker` 的 `create_transaction(payload, ...)` 以 payload 为锚 + 存裸指针（B-18）⇒ 全部改造：

| 现状 API | 处理 |
|---|---|
| `create_transaction(payload, module, type)`（`:99`） | **改为** `allocate_handle()` + `upsert(const TxnBlock&)`。`allocate_handle()` 只发号；`upsert` 只登记（**不改** `handle`） |
| `get_transaction(tid) → const TransactionRecord*`（`:205`） | **改为** `with_record(handle, fn)` 回调 / 值拷贝 —— ⛔ 不外泄 `map` 内指针（配「完成即删」= UAF） |
| `TransactionRecord::payload_`（`:31`） | **删**（A-25） |
| `reset_for_testing()`（`:296`） | **二选一**（A-24③）：采用 **(a) 账本非空 ⇒ fail-loud**（拒绝 reset）。理由：epoch 方案要给每条记录加 epoch 字段并与 `next_issued_` 水位耦合，对 PoC 是净复杂度；`(a)` 的代价是测试必须显式清账本，可控 |
| `record_hop` / `link_transactions` / `set_fragment_info` / `check_parent_completion` | 保留语义，键改 `handle`；`set_fragment_info` 落到 `TxnRecord::id.sibling_*`；`check_parent_completion` 本 change 不强依赖（P2 聚合用） |
| — | **新增** `next_issued_`（单调水位）· `remove(handle)`（完成即真删）· `contains(handle)` |

**并发**：`std::mutex` 保护 `transactions_` / `parent_child_map_` / `next_issued_` / 计数器（B-20：`DGpuBoard::sim_loop` 在 `std::thread`）。所有公开 API 内部加锁；**回调式** `with_record` 在锁内调用 `fn`（`fn` 不得回调 tracker —— 文档写明，避免自死锁）。

**单写者**（A-31）：`allocate_handle()` 入口比较「当前 DSO 身份」与「定义 DSO 身份」。实现取**可注入判据**（测试钩子）：`static std::atomic<const void*> s_owner_tag` 缺省 = `&s_owner_tag`（本 DSO 地址），提供 `set_owner_tag_for_testing(tag)` ⇒ 传入不同 tag 即模拟「跨 DSO」⇒ fail-loud。⛔ 不写「启动 dlopen 插件」（单进程测试造不出来）。

**上界**（A-24④）：`kMaxHandle = (1ULL << 62) - 1`；`allocate_handle()` 触顶 ⇒ 抛异常（不 `return 0`、不回绕）。测试钩子 `set_next_handle_for_testing(v)` 用于把计数器置到上界。

### 2.3 三态水位（A-20 的核心）

```
请求入：handle = allocate_handle(); next_issued_ = max(next_issued_, handle + 1); upsert(block)
响应入：if (tracker.contains(h))            → 正常配对（完成后 remove(h)）
        else if (h < next_issued_)          → 合法迟到 / 已完成 / 过期 ⇒ 不 fail-loud
        else /* h >= next_issued_ */        → 未知 ⇒ 孤儿 ⇒ TlmUnitBoundaryError
```

⚠️ 判据必须**成对**（A-20①/②）：正向用例「先完成一笔，再投同 `handle` 的迟到响应 ⇒ 不抛」与负向用例「凭空大 `handle` ⇒ 抛」**都要有**；只测负向 ⇒ 「一律抛」也能过。

### 2.4 Bundle 改版（D9 + 映射表）

`CacheReqBundle` / `CacheRespBundle`：

| 旧字段 | 新字段 | 动作 |
|---|---|---|
| `transaction_id`（`ch_uint<64>`） | `txn_handle`（`ch_uint<64>`） | 改名 |
| `parent_id`（`ch_uint<64>`） | `parent_handle`（`ch_uint<64>`） | 改名（语义同：0 = 根） |
| `fragment_id`（`ch_uint<8>`） | `sibling_index`（`ch_uint<8>`） | 改名 + **语义纠正**（原注释是「拍序号」⇒ 现在是「同父序号」） |
| `fragment_total`（`ch_uint<8>`） | `sibling_total`（`ch_uint<8>`） | 改名 + 语义纠正 |
| — | `completion`（`ch_uint<8>`） | 新增 |
| — | `type_id`（`ch_uint<8>`） | 新增 |
| — | `payload_len`（`ch_uint<16>`） | 新增 |
| — | `flags`（`ch_uint<8>`） | 新增 |
| `first` / `last`（`CacheRespBundle`） | **保留** | 拍语义（B-24）⇒ 分片谓词改由它们承担 |

**谓词迁移**：`is_first_fragment()` / `is_last_fragment()` 原按 `fragment_id/fragment_total` ⇒ 改为按 `first`/`last`（响应）与 `sibling_index/sibling_total`（请求）。`is_root()` 改为 `parent_handle == 0`（⛔ 不再要求 `fragment_total == 1` —— 那正是「同名两义」的残留）。

**迁移顺序（硬约束）**：改 Bundle 头 ⇒ 编译器**同时**报出全部调用点 ⇒ 按编译错误逐点迁移 ⇒ 最后跑 `[cep]`/`[pcie]`。⛔ 不得先改使用者再改头（会产生两套字段并存的中间态）。

## 3. 两条载荷路径与单 outstanding 前提

| 跳 | 载体 | 原因 |
|---|---|---|
| 外部 `TlmUnit ↔ TlmUnit`（Packet） | `TxnBlockExt`（payload extension） | 该跳**不经过** ChStream adapter ⇒ extension 在 Packet 存活期内可读 |
| 壳内 `TlmUnit → ChStream 叶子` | **Bundle 字段**（8 个） | ChStream 出向**新建** Packet（不搬 extension）、入向处理完**立即 release**（`reset()` 删全部 extension）⇒ extension 必丢（B-1/B-2/B-3） |

**壳内单 outstanding**（A-30，Phase 1~4）：壳同时最多 1 笔在途 ⇒ 期望 `handle`**独立已知** ⇒ A-19 的回声判据**可证伪**。实现：壳持 `std::optional<TxnBlock> outstanding_`；发出时断言 `!outstanding_`（否则 fail-loud），响应处理完后清除。⚠️ **流水化叶子（CEP MSHR 类）禁止包壳**（多笔在途 ⇒ 壳只能靠响应自带 handle 配对 ⇒ 循环论证）。

**壳强制覆写**（A-19）：响应 Bundle 到达壳后、打包成外部 Packet 前，壳用 `outstanding_` 的 8 字段**覆写**响应 Bundle 的身份块；覆写前若叶子写了**非 0 且不等**的 `handle`（或不同 `sibling_index`）⇒ fail-loud（检测叶子错写），覆写后 **`handle` 恒等于请求**（叶子漏写无害）。

## 4. 生命周期铁律

`PacketPool::release()` 把 payload 放回 freelist；下一次 `acquire()` 对 payload 做 `reset()` ⇒ **delete 全部 extension**（B-3）。

⇒ **禁止**：
- 把 `TxnBlockExt` 指针（或任何 extension 指针）存进跨 `release` 的结构；
- 把入站 `Packet*` 存起来延后使用（入站后随时被回收 ⇒ UAF）。

⇒ codec **入站即拷贝成 `TxnRecord`**（值语义），不持有 `Packet*`/extension 指针。`set_extension` 返回的**旧指针**由调用方 `delete`（B-13）—— `TxnBlockExt` 的替换点统一走一个 `replace_txn_block(payload, block)` 小函数，避免多点手写。

## 5. `run()` 的异常传播行为（A-5 显式声明）

`EventQueue::run()` **全文无 try/catch**（B-8）。因此：

- `TlmUnitBoundaryError` 若在 `tick()` 内抛出，会**穿出 `run()`**，并留下：已出队但未重新调度的 `TickEvent`（该对象后续 tick 永久停摆）；因 `run()` 中途退出而未被处理的事件（队列半推进）。
- **本 change 的 PoC 不依赖 `run()` 包裹 codec**：边界解码在**单元入口处直接调用**（`TlmUnit::decode_request` / `decode_response`），测试也直接调 codec，不经事件循环。
- 「`run()` 如何在异常下保持队列一致」属 **Phase 4** 议题，**不在本 change 内**。

## 6. 注册表

`payload_type_registry`（`include/core/payload_type_registry.hh` + `src/core/payload_type_registry.cc`）：

- **定义不在 header** ⇒ 同一链接单元内唯一（`cpptlm_core` 是 STATIC 库，B-17）。
- 单例用 **Meyers singleton**（函数内 `static`）⇒ 静态初始化顺序安全（A-8）。
- 容量：合法 `type_id` = `0..255`（共 256 个，与 V-13「`type_id > 255` ⇒ fail-loud」同口径）；**第 257 个注册** ⇒ 抛 `std::runtime_error`（A-7③，不得静默回绕）。
- **不设「未注册哨兵值」**：`type_id` 的「未设置」只在 `TxnBlock{}`（全 0）这一层由 `handle == 0` 表达（A-21 零值语义），不在注册表内引入第二个哨兵（否则与「合法 id 0..255」冲突）。
- 命名刻意避开 `ModuleFactory` 的**模块类型**注册表（`--list-types` 导出的是后者，B-16）。

## 7. 范围/冻结守卫（为什么钉基线）

`git diff HEAD` 在 commit 落地后**恒为空** ⇒ 守门恒绿 = 没有守门。
⇒ 守卫用例钉**基线 commit**（`TLM_UNIT_BASELINE_COMMIT`，缺省 `git merge-base origin/main HEAD`），`run_git` 在 git 失败时**抛异常**（不得把「git 出错」判成「未改动」）。范式照抄 `test/test_cep_module_factory_seam.cc:39-65`。

⚠️ **本 change 的 A-13 是「正反两面」**：`event_queue.hh` / `pcie_endpoint_ip.hh` / 4 个冻结头 ⇒ **零 diff**；`transaction_context_ext.hh` / `cache_bundles_tlm.hh` / `packet.hh` ⇒ **必须**有 diff（初版的「零 diff」已被 ADR D2/D9 推翻）。

## 8. `ingress` 模式白名单（A-22 的可证伪前提）

`strict` 模式用于 `TlmUnit↔TlmUnit`；`ingress` 模式用于**系统入口 / 尚未改造的 legacy 叶子**（缺 `TxnBlock` 入站 ⇒ 自动分配 `handle` + `flags` 打标记）。

⇒ 必须落**白名单 + 只减不增**：

- 白名单落点：`include/core/tlm_unit.hh` 的 `InboundMode::ingress` 使用点**枚举**（一个 `switch` 或表），且每个使用点带注释说明「为什么这个入口还没法带 `TxnBlock`」。
- 判据：测试断言「白名单条目数为 N」，N 只允许随 Phase 递减（本 change 落地时 N = 系统入口数，具体值由实施时点数并写入本文件 §8 的表格）。
- ⛔ 不得以「任何缺 `TxnBlock` 的入站都走 ingress」实现（那样 A-22 的 strict 判据不可证伪）。

## 9. 已登记的技术债 / 后续

- 叶子组合口（`attachChStreamLeaf`）只在 `CPPTLM_TESTING` 下可用（`addInstanceForTesting` 的门）⇒ PoC 的叶子装配靠测试手工接线；生产装配走 JSON `instantiateAll`（本 change 未接线）。
- `Packet::clone_for_split()` 是**新增**的 deep-copy 入口；既有手抄点（`src/tlm/coherent_xbar_tlm.cc:50-65`）**未迁移** ⇒ backlog。
- `payload_resize` 只**文档化**顺序约束（必须先于写数据），行为未改（B-7）。
- 跨 DSO 共享库句柄（`libtxn_ledger.so` / `-fvisibility=hidden`）⇒ backlog；本 change 只做单写者检查。
- `TransactionContextExt` 的观测能力（`export_path` 现状空实现）随身份退役一并放弃 ⇒ backlog。
- `fragment_id/total` 在 RTL 侧改名 + CppHDL AST 同步 ⇒ 独立 change。
- 聚合（`arrived_mask` 的实际使用）/ 超时扫描 / 取消传播 ⇒ P2。本 change 只在 `TxnRecord` 里预留 `arrived_mask`/`deadline`/`cancelled` 字段（不实现语义）。
