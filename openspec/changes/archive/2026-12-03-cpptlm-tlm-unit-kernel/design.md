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

**内存面**（A-9 / A-10 / A-11 / A-25）：`build-asan`（`Debug` + `-DUSE_ASAN=ON`，GCC 14 libasan，`detect_leaks` 默认 **true**）跑 `[tlm_unit]` ⇒ 41 cases / 688 断言**全绿**，且 **0 条 `heap-use-after-free` / `buffer-overflow` / `invalid-free`** 报告 ⇒ A-10（extension 不跨 `release` 存活 + `set_extension` 旧指针由 `replace_txn_block` 的 `delete` 回收）与 A-25（`TxnRecord` 不持裸 `tlm_generic_payload*`：登记 → release Packet → 查记录不崩）成立。
⚠️ **LSan 侧口径**：本 change 用例会报 `1024 byte(s) in 9 allocation(s)`，栈顶全部是 `PacketPool::new_packet()` / `new_payload()`（单例 freelist 在进程退出时不排空）⇒ 属**仓内既有形态**，非本 change 引入。对照取证（同一 ASan binary）：既有标签 `[packet]` = 16 allocations、`[phase6]` = 1043 allocations（33520 B）、既有 ctest 条目 `cep_chi_rnf_subset` **366 断言全过但 `ctest` 判 `Failed`**（仅因 LSan 令进程退出码 = 1）。⇒ 因此 A-10 的「无泄漏」按可判定口径读作「**无本 change 引入的、非 pool-retention 的泄漏**」；根治（`~PacketPool` 排空 freelist / LSAN suppression / ctest `ENVIRONMENT=ASAN_OPTIONS=detect_leaks=0`）另立 improvement（见 §9）。

**并发验证**（A-27）：用例本体 = 「≥4 线程并发 `allocate_handle()` + `upsert()` ⇒ handle 无重复 + 账本条目数一致」（`[tlm_unit][tracker]`，实际取 8 线程）。TSAN 面**已补做**（2026-12-02）：仓内 `USE_TSAN` 只有 `option()` 声明、无接线（见 §9）⇒ 改用**独立 harness** 取证 —— `transaction_tracker.hh` 与 `txn_block.hh` 均 header-only，`g++ -std=c++23 -O1 -g -fsanitize=thread` 直接编译，8 线程 × 400 轮混跑 `allocate_handle` / `upsert` / `with_record` / `contains` / `record` / `link_transactions` / `remove` ⇒ **0 条 ThreadSanitizer 报告**，且 `total=3200 / unique=3200 / next_issued=6401` 与「父 3200 + 子 3200、偶数轮双删」的账本推导一致。⚠️ 该 harness 是**取证件**、不入库（本 change 不新增构建面）。

**`TxnBlock{}` 零值**（A-6③/A-21/V-21）：`sibling_total` 默认 **0**（不是 1）⇒ `TxnBlock{}` 是**全 0 哨兵**，不是合法事务；真实事务由 ingress/父单元显式置 `sibling_total >= 1`。⚠️ 真源 §4.2 代码块中的 `= 1` 初始值以 ADR V-21「全 0」为准。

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

**迁移顺序（硬约束）**：改 Bundle 头 ⇒ 编译器**同时**报出全部调用点 ⇒ 按编译错误逐点迁移 ⇒ 最后跑 `[cep]`/`[pcie]`。⛔ 不得先改使用者再改头（会产生两套字段并存的中间态）。**回滚面**：Bundle 改版 + 使用者 + 测试**同一 commit 收口** ⇒ 回滚 = 一次 revert 整个 change 的 commit 集（回到 `TLM_UNIT_BASELINE_COMMIT`）。

## 3. 两条载荷路径与单 outstanding 前提

| 跳 | 载体 | 原因 |
|---|---|---|
| 外部 `TlmUnit ↔ TlmUnit`（Packet） | `TxnBlockExt`（payload extension） | 该跳**不经过** ChStream adapter ⇒ extension 在 Packet 存活期内可读 |
| 壳内 `TlmUnit → ChStream 叶子` | **Bundle 字段**（8 个） | ChStream 出向**新建** Packet（不搬 extension）、入向处理完**立即 release**（`reset()` 删全部 extension）⇒ extension 必丢（B-1/B-2/B-3） |

**壳内单 outstanding**（A-30，Phase 1~4）：壳同时最多 1 笔在途 ⇒ 期望 `handle`**独立已知** ⇒ A-19 的回声判据**可证伪**。实现：壳持 `std::optional<TxnBlock> outstanding_`；发出时断言 `!outstanding_`（否则 fail-loud），响应处理完后清除。⚠️ **流水化叶子（CEP MSHR 类）禁止包壳**（多笔在途 ⇒ 壳只能靠响应自带 handle 配对 ⇒ 循环论证）。

**壳强制覆写**（A-19）：响应 Bundle 到达壳后、打包成外部 Packet 前，壳用 `outstanding_` 的 8 字段**覆写**响应 Bundle 的身份块；覆写前若叶子写了**非 0 且不等**的 `handle`（或不同 `sibling_index`）⇒ fail-loud（检测叶子错写），覆写后 **`handle` 恒等于请求**（叶子漏写无害）。

**A-4 与 A-19 的方向分工（消歧）**：A-4 的哨兵判据作用于**请求方向**（`encode_shell_request()` 拒绝 `handle == 0`）；A-19 的覆写机制作用于**响应方向**（叶子漏写身份 ⇒ 壳覆盖后通过）。两者不冲突：请求绝不能无身份，响应的身份由壳兜底。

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

`strict` 模式用于 `TlmUnit↔TlmUnit`；`ingress` 模式用于**系统入口 / 尚未改造的 legacy 叶子**（缺 `TxnBlock` 入站 ⇒ 自动分配 `handle`）。

⇒ 必须落**白名单 + 只减不增**：

- 白名单判据：`include/core/tlm_unit_codec.hh` 的 `kIngressWhitelistEntries`（编译期常量）+ 本表。
- **Phase 1 条目数 N = 0**：本 change 不接线 JSON 装配，生产路径**没有** ingress 入口；`[tlm_unit]` 用例中的壳包 ChStream 叶子是**测试替身**，显式 `inboundMode() == ingress`，不构成生产白名单条目。
- 判据：`[tlm_unit]` 测试断言 `kIngressWhitelistEntries == 0`；任何新增入口必须同时改常量与本表（数量只允许随 Phase 递减，Phase 6 后 ingress 需显式 opt-in）。
- ⚠️ **ingress 不写 `flags` 标记**：ADR D2 的「打 flags 标记」与 A-21⑧「`flags != 0` ⇒ fail-loud」冲突 ⇒ 以 AC 为准，ingress 身份由「模式 + 白名单」表达，`flags` 恒 0。
- ⛔ 不得以「任何缺 `TxnBlock` 的入站都走 ingress」实现（那样 A-22 的 strict 判据不可证伪）。

## 9. 已登记的技术债 / 后续

- 叶子组合口（`attachChStreamLeaf`）只在 `CPPTLM_TESTING` 下可用（`addInstanceForTesting` 的门）⇒ PoC 的叶子装配靠测试手工接线；生产装配走 JSON `instantiateAll`（本 change 未接线）。
- `Packet::clone_for_split()` 是**新增**的 deep-copy 入口；既有手抄点（`src/tlm/coherent_xbar_tlm.cc:50-65`）**未迁移** ⇒ backlog。
- `payload_resize` 只**文档化**顺序约束（必须先于写数据），行为未改（B-7）。
- 跨 DSO 共享库句柄（`libtxn_ledger.so` / `-fvisibility=hidden`）⇒ backlog；本 change 只做单写者检查。
- `TransactionContextExt` 的观测能力（`export_path` 现状空实现）随身份退役一并放弃 ⇒ backlog。
- `fragment_id/total` 在 RTL 侧改名 + CppHDL AST 同步 ⇒ 独立 change。
- 聚合（`arrived_mask` 的实际使用）/ 超时扫描 / 取消传播 ⇒ P2。本 change 只在 `TxnRecord` 里预留 `arrived_mask`/`deadline`/`cancelled` 字段（不实现语义）。
- **归档时的路径漂移**（`openspec archive` 会把 `openspec/changes/<name>/` 移到 `openspec/changes/archive/<date>-<name>/`）：本文件的守卫用例已用 `test_tlm_unit_kernel.cc` 的 `resolve_change_doc()` 做**活动/归档双路径回落**；仍需人工同步的是 `docs/architecture/15-tlm-unit-architecture.md` 头部引用、`docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` 正文 2 处（⛔ 正文不可改 ⇒ 只追加 `## Status Update`）、`specs/tlm-unit-kernel/spec.md` 的自引用、`.rddf/plans/cpptlm-tlm-unit-kernel.md` 2 处。
- **`USE_TSAN` 未接线**（本仓既有缺陷，非本 change 引入）：根 `CMakeLists.txt` 只有 `option(USE_TSAN ...)`，**没有** `if(USE_TSAN) add_compile_options(-fsanitize=thread)` ⇒ `-DUSE_TSAN=ON` 静默无效；CI 矩阵也只有 `use-asan`。本 change 不改构建基础设施 ⇒ A-27 的 TSAN 面以**独立 harness** 取证（结果见 §2.2），CMake/CI 接线另立 improvement。
- **ASan 的 LSan 面是仓内既有形态**：`PacketPool` 的 freelist 在单例析构时不排空 ⇒ 任何用到 pool 的进程在 `detect_leaks=1`（默认）下退出码非 0，既有 ctest 条目同样中招（对照：`cep_chi_rnf_subset` 断言全过但被 `ctest` 判 Failed）。本 change 不改 `packet_pool.hh`（不属范围）⇒ 根治（析构排空 / LSAN suppression / ctest `ENVIRONMENT` 关掉 leak 检测）另立 improvement。⚠️ 也即 **CI 的 Debug+ASan 作业在现状下不可能是全绿**，本 change 未新增该失败模式。
- **生产 ChStream 签发方仍写模块私有 id** ⇒ Phase 1 的「唯一真源」**只在 codec 路径成立**：`cpu_tlm.hh` 的 `next_txn_id_`（从 1 起）与本文件 `issued_`（已对齐为**从 1 起写 handle**，`issued_` 本身仍是计数）都不经 `TransactionTracker::allocate_handle()`。迁移进全局 handle 属 P5/P6 的叶子迁移面（ADR D2 的 phased 意图）。⛔ 但任何 **B 空间 id 都不得写进 `TxnBlock.handle`**（`ADR-X.20` 关联章「并存登记，不静默合并」）。
- **`TLMModule::createSubTransaction` 已改走全局 handle**（critic 第 1 轮 BLOCKER 闭合）：原实现用局部 `static std::atomic<uint64_t> g_sub_tid{20000}`（`ADR-X.7` 的 B 空间）签发子事务 id 并写进 `TxnBlock.handle` ⇒ 两个 id 空间被**静默合并**（`ADR-X.20` 关联章明文禁止）。按 `ADR-X.7` `## Status Update`（2026-12-02）的**生效条件**（「新增子事务的 id 走 `ADR-X.20` 的全局 `handle`」），本 change 把它改为 `TransactionTracker::allocate_handle()` + `upsert(block)` + `link_transactions(parent, child)`（双方在账本内才建边）⇒ ① 合法子事务不再被 `decode_external_response` 误判孤儿；② `upsert` 不再把 `next_issued_` 抬到 ≥20001（A-20 三态水位不再对低段 handle 退化恒真）；③ 不存在第二个分配器 ⇒ 无撞号覆盖。⚠️ **`ADR-X.7` 的「正式取代」仍待其自身另行裁决**（本 change 只做实现层合规，不代改 ADR 正文）；`ADR-X.7` 正文与 `## Status Update` 的**路径/条款不动**（真源 3 不可变），此处只登记实现侧事实。
- （critic NIT）`include/rtl/fragment_mapper.hh:66,97` 对 `sibling_total == 0` / `fragment_total == 0` **静默改 1** —— 与本 change 的 fail-loud 原则相悖；属 RTL 拍缝（ADR 明文 Phase 1 不改名）⇒ 随「RTL 拍字段改名 + CppHDL AST 同步」独立 change 一并处置。
- （critic NIT）`include/core/txn_block.hh:120-132` 的 `narrow8` / `narrow16` 抛 `std::runtime_error` 而非 `TlmUnitBoundaryError`：`to_block(bundle)` **没有 `unit_name` 形参** ⇒ 统一异常类型要改**唯一转换对**的签名并波及全部调用点，Phase 1 不做 ⇒ 记 P2 或独立 change。
