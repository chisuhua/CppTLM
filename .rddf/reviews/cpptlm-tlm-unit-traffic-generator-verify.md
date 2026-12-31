# cpptlm-tlm-unit-traffic-generator 验收报告（第 1 轮）

> 机读判决（唯一权威）：`.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-traffic-generator.json`
> `codebase_commit = 2d4553131c8b628ba5b351e6b89e5b8be6956ad3`（分支 `openspec/cpptlm-tlm-unit-traffic-generator` tip = HEAD）
> `verification_state = passed` · `failed_acs = []` · `ac_count = 24`
> 说明：本轮由 verifier 角色按 rdd-verifier LLM Verification Protocol 执行（OFF 环境；无 `build-on`/`CPPHDL_ROOT`，ON 条件分支按 AC 口径记录为 conditional）。

## 判据来源

- change：`openspec/changes/cpptlm-tlm-unit-traffic-generator/proposal.md` `## Acceptance`（AC-1 ~ AC-24，24 条）
- design：`openspec/changes/cpptlm-tlm-unit-traffic-generator/design.md`（白名单/锁定命名/机械闸/探针口径）
- delta：`openspec/changes/cpptlm-tlm-unit-traffic-generator/specs/tlm-unit-kernel/spec.md`
- 计划/任务：`.rddf/plans/cpptlm-tlm-unit-traffic-generator.md`（Task 1~8 勾选）、`openspec/changes/cpptlm-tlm-unit-traffic-generator/tasks.md`（8/8）
- 实现提交：`cea3d316`（M1~M5）+ `401d6357`（AC-22 双二进制取证补齐）+ `2d455313`（Task 8 勾选）

## 环境 / 取证基线

- worktree：`/workspace/main/CppTLM/.rddf/wt/cpptlm-tlm-unit-traffic-generator`（分支 `openspec/cpptlm-tlm-unit-traffic-generator`）
- 构建：`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`；`nice -n 10 cmake --build build --target cpptlm_traffic_generator_tests cpptlm_sim -j$($HOME/.config/opencode/scripts/build-budget.sh)`；`cpptlm_tests` 后台全量构建完成（产物存在）。
- 条件：`CPPHDL_ROOT=<unset>`，无 `build-on`；AC-17/AC-24 中 ON 跨模型对拍为 conditional（测试已编码 ON/OFF 分支）。

## 自动化证据（实跑）

| 命令 | 结果 |
|---|---|
| `ctest --test-dir build -R "traffic_generator\|tlm_unit_packet_business_neutral\|config_type_registration" --output-on-failure` | **8/8 Passed**（`traffic_generator_ext`、`_registry_in_cpptlm_tests`、`_master`、`_shell`、机械闸 check/selftest、`config_type_registration_check`、`config_type_registration`） |
| `./build/bin/cpptlm_traffic_generator_tests "[traffic_gen]" -r compact` | **58 cases / 768 assertions PASS**（dev/real build 均全绿；本轮最终复跑 `[ext]` 8/81、`[master]` 11/127、`[shell]` 39/560） |
| `./build/bin/cpptlm_tests "[traffic_gen][ext]" -r compact` | **8 cases / 81 assertions PASS**（双二进制进程内注册表断言） |
| `./build/bin/cpptlm_tests "[tlm_unit]" -r compact` | **260 cases / 2705 assertions PASS**（回归） |
| `./build/bin/cpptlm_tests "[config][type-registry]" -r compact` | **4 cases / 154 assertions PASS**（回归） |
| `./build/bin/cpptlm_sim --list-types --json` | count=67，含 `MemMappedTargetShell`、`MemMappedTrafficGeneratorShell` |
| `bash scripts/test/config_type_registration_check.sh` | PASS（75 配置 / 46 type / 注册表 67；反向自测必红） |
| `bash scripts/test/tlm_unit_packet_business_neutral_check.sh --selftest` + 默认目标 | PASS（禁词红/字符串内禁词红/注释内禁词绿/干净绿/大小写敏感绿；仓内现状绿） |
| 7 条文档闸 + `openspec validate --strict` | 全 PASS（`gen_adr_index --check`、`docs_adr_index_check`、`docs_index_consistency_check`、`docs_sync_check --strict`、`agents_md_lint --all --strict`、`adr_pointer_resolution_check`、`docs_adr_revision_check`、`openspec validate`） |
| 白名单/冻结面/TODO/disabled | `git diff --name-only 6aba57f7`=20 路径全在 design 白名单；未跟踪=0；冻结面 diff=0；无 TODO/FIXME（仅 mktemp XXXXXX 模板与 plan 说明文本）/无新增 `.disabled` |
| AC-16 头探针（手工复核） | 非壳头（master L2/L3、mem_mapped_protocol_exts.hh）`-fsyntax-only` OK 且 `-M` forbidden-dep-count=0；壳头 syntax OK，`-M` 仅含 `module_factory.hh`+`<print>`（豁免），CppHDL/CPPHDL_ROOT=0 |

## AC 逐条判定

| AC | 判定 | 证据（摘要） |
|---|---:|---|
| AC-1 M1 typed-slot 三相/同壳中间态 | PASS | `mem_mapped_master_leaf.hh`：5 FlowSlot+LastBeat+kStreamSpecs 方向反转+reset 清槽；`traffic_generator_master` 11/127（valid&&!ready≥2 拍+同拍同 fire、相①全量重写、reset 无残留、桩叶）；shell 侧断言 unique_ptr 组合/不重复 reset 子叶/无 internal_factory/inline modules。 |
| AC-2 M2 master FSM | PASS | `mem_mapped_master_gen_leaf.hh/.cc`：五态 State+comb()/settle_from_fire()/tick()；fire 取 last_beat().fire；beginSelfTxn 单一路径（无重复 beginLocalTxn）；无 backend 键；master 测试覆盖迁移/串行/同拍互斥。 |
| AC-3 M2 激励单源+U8 | PASS | SplitMix64（0x9E3779B97F4A7C15ULL）仅许可消费步进；无 uniform_int_distribution/random_device；U8 键/域/默认/边界（addr_span 4/1024、addr_base 0x3FC、reg_block 禁 addr_span）+ inject_illegal 五类轮转不耗 PRNG；master 测试通过。 |
| AC-4 M2 id 租约池+并发收窄 | PASS | 16 槽 id_leased_/id_to_handle_+handle_to_id_；许可下发拍分配、fire 拍绑 handle；allocateLeaseId 避开 next_issued&0xF 且 fire 拍二次断言；max_outstanding [1,1]；shell 测试覆盖两阶段/已租冲突/⛔handle&0xF 负例。 |
| AC-5 M3 业务 extension | PASS | `mem_mapped_protocol_exts.hh` 仅 stub+cstdint；Req/Resp 字段集（无 TxnBlock8/addr/data）；clone/copy_from override；二值 response_status；注册值复用；`traffic_generator_ext` 8/81（含纪律机判/clone_for_split/set_extension 回收/空 ext fail-loud）。 |
| AC-6 M3 Packet 业务无关机械闸 | PASS | `tlm_unit_packet_business_neutral_check.sh`：剥 //+/**/（不剥字符串）、大小写敏感、\b 词表；--selftest 双向 fixture；仓内默认目标 0 命中；ctest 2 项通过。 |
| AC-7 M4 target 壳+两叶+守卫 | PASS | `mem_mapped_target_shell.*`：唯一 `req_in` + 同 pair send(rsp)，无 rsp_out；dut_model 选 RAM/RegBlock；单服务槽/guardIncomingRequest/相①全量重写/壳化前后语义一致；既有越壳守卫回归 `[tlm_unit][leaf-shell]` 415 assertions、`[json-assembly]` 366 assertions PASS。 |
| AC-8 M4 落点/注册/准入 | PASS | leaf 库落点（非 core）；static registrar + ensure_* std::once_flag；param_admission 登记两壳；sim list-types + tests 进程内注册表 + config_type_registration_check 全通过；无 modules_cluster.hh。 |
| AC-9 M5 生成器壳+装配面 | PASS | 唯一 `req_out` Initiator；JSON 1 条 connections 装配成功；无 registerLogicEdge；collectExternalPairs 无复用项；角色错配报错回归通过。 |
| AC-10 M5 跨壳端到端事务闭环 | PASS | Ram/RegBlock E2E：handle/id 保真、事务层字段+回读副作用、同配置 hash 稳定、0/1 拍同拍构造；OFF `cpphdl` 抛 ParamValidationError；diff 无新桥/ch-verif/CMake ON 桥变更。 |
| AC-11 M5 复位角色分工+handle 四分支 | PASS | 生成器壳 cleanupRootLocalTxns() 先于 TlmUnit::do_reset；对端壳仅清本地（无三收口 API）；四分支+回执异常+Late 不抛+FIFO 非空复位不残留+reset 可重入均有测试。 |
| AC-12 M2/M5 参数面与转发 | PASS | 白名单拆包/unknown+window_* 禁用键拒绝；max_outstanding [1,1]；max_cycles 默认10000、首 permit 起算、触达清理+fail-loud；inject_illegal 负控（SlaveErr+GENERIC）；Retry/Denied/SlaveErr/DecErr 终结计错测试通过。 |
| AC-13 治理 spec delta + ADR-X.22 SU | PASS | `tlm-unit-kernel/spec.md` MODIFIED：TUK-01/09 正文收窄 + 保留 grep 禁令 + TUK-01a/09a；ADR-X.22 仅纯 SU append（无四横幅/无 §6.1/不改正文）；openspec validate + docs_adr_revision_check 通过。 |
| AC-14 白名单/文档闸/冻结面 | PASS | 20 路径全白名单、无未跟踪；冻结面 0 diff；无 TODO/FIXME/.disabled；7 条文档闸+openspec validate 全绿。 |
| AC-15 U2/U12 首刀口径 | PASS | wr_beat.last 显式 1；请求侧 3 ready 与响应侧 ready 恒 1（相①/叶 comb）；beat_len 首刀 0（fire 取 last_beat payload）；专项测试 + inject_illegal 负控通过。 |
| AC-16 公共头探针 | PASS | 非壳头 `-fsyntax-only`/`-M` 零 forbidden 依赖；壳头仅豁免 module_factory.hh+print，CppHDL=0；测试 `T5: AC-16 公共头探针` 通过。 |
| AC-17 master 无 backend + 跨模型序列一致 | PASS（OFF conditional） | master L3 无 backend 键（白名单不含 backend）；测试编码 ON behavioral==cpphdl 请求序列逐笔一致、OFF 断言 cpphdl ParamValidationError；本轮 OFF 分支通过，ON 未执行（无 CPPHDL_ROOT/build-on）。 |
| AC-18 num_requests drain / max_cycles 兜底 | PASS | num_requests 达量停新 permit 排空不抛；未传 max_cycles 默认 10000；>=max_cycles 触达 fail-loud+清理；专项测试通过。 |
| AC-19 id 分配时机两阶段 | PASS | 许可下发拍 allocate+issuePermitWithId；fire 拍绑定 handle 并二次校验 id!=handle&0xF；两阶段/强制冲突/负例测试通过。 |
| AC-20 saved_cmd / cmd 来源 | PASS | beginSelfTxn 默认 saved_cmd=CMD_INVALID（LocalTxn 默认）；目标壳 side table 记录 service_cmd_ 并 encode_external_response 3 参还原；测试断言通过。 |
| AC-21 last / 拍数一致性 | PASS | 壳侧校验 last!=1 ⇒ fail_error_path 清理+fail-loud；不静默截断；违例/写响应 last==0 测试通过。 |
| AC-22 ensure_* 幂等 + --list-types 双二进制 | PASS | sim list-types 含两壳；cpptlm_tests 进程内 getRegisteredTypes 断言 + ensure 幂等 + 无 poc；config_type_registration_check 通过；ctest 注册通过。 |
| AC-23 业务 extension 纪律可机判 | PASS | 头仅 stub+cstdint；clone/copy_from override；无 TxnBlock8/addr/data；register_type 返回值复用；type_id 幂等/多实例不耗尽槽位测试通过。 |
| AC-24 V30-3 跨模型硬约束 | PASS（OFF conditional） | E2E 以 num_requests 窗口计数并断言事务层字段（payload/resp/corrupt/id 回显/回读序列/完成）；不跨型号；无 SE 比对；ON 对拍分支编码但本轮未执行（OFF 环境）。 |

## 遗留 / 风险（非阻塞）

- **ON 跨模型对拍未实跑**（AC-17/AC-24 的 ON 分支）：当前 worktree 无 `CPPHDL_ROOT`、无 `build-on`。OFF 口径与测试条件分支已验证；若需 ON 证据，需在具备 CppHDL 的环境执行 `[traffic_gen][shell]`（含 `ccpphdl 跨模型请求序列一致（ON conditional）`）。
- **`.rddf/state/iteration.json` 的 `tasks_done` 仍为 0/8**（状态账本未同步）；但磁盘 `tasks.md` 已 8/8 勾选，`rddf rdd-verify --dry-run` 已能发现该 change。归档前建议由归档流程/维护者确认状态账本一致性。
- **`cpptlm_tests` 全量 ctest 未在本轮跑完**（仅跑了 traffic_generator + tlm_unit + config/type-registry 子集）；新增代码已通过相关回归，且构建无告警失败。

## 结论

- AC-1~AC-24：**24/24 PASS**（AC-17/AC-24 含 OFF-conditional 说明）。
- 证据充分性：每条 AC 均有命令/代码定位/测试结果证据；机读 verdict cache 已写入。
- 建议下一步：进入 P2.5 review / P3 archive（按 rdd-builder 流程）；归档前若要补 ON 证据再跑一次 ON 条件测试。
