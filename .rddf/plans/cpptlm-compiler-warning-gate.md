# cpptlm-compiler-warning-gate — TDD 5-step Plan

## 0. 目标 / 非目标

- 目标：把全量构建 warning 从 4235 降到 <=500；`-Wunused-parameter + -Wunused-value` <=100；CI 接入分级 `-Werror`；注册表语义等价；无回归。
- 非目标：不改 `include/abi/`；不改任何函数签名/行为；不加全局 `-Wno-*`；不处理 `-Wattributes`/`-Wdeprecated-declarations`（C2 已处置本次 3 符号；既有 9 条属 C2 记录的既存债，不在本 change 扩 scope）。
- 冻结面硬约束：`include/abi/cpptlm_emulator.h` 零 diff（AC-9）。⚠️ `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` 按 AGENTS “23 ABI 冻结…零修改（仅可加 [[deprecated]] 属性）”视为**冻结**；improvement 第 2 项列入了该文件（117 条 unused-param）与 AGENTS 冲突 ⇒ **本计划默认排除该文件的参数去名化**，仅记录缺口；是否豁免需用户/architect 明确裁决（见“待裁决”）。

## 0.1 待裁决（阻塞点，不静默绕过）

- [ ] **D1**：`include/tlm_legacy/gpu/pcie_endpoint_tlm.h` 是否允许做“仅去参数名/加 (void)”的机械去警告修改？AGENTS 冻结文案=“零修改（仅可加 [[deprecated]] 属性）”；improvement 把它列为 in-scope（117 条）。若不豁免，则 AC-2 预算需扣除该文件残留（可接受，预算仍充裕），并在验收报告登记。

## 1. 基线（先量后改）

### Task 1 — 警告基线快照（可复现）

**Files:**
- Create: `/tmp/opencode/c3_warn_baseline.txt`（取证，不入库）
- Read: `build/` 构建日志

**Step 1: 全量构建采集日志**
Run: `cd /workspace/main/CppTLM && nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tee /tmp/opencode/c3_build_baseline.log; echo rc=$?`
Expected: rc=0。

**Step 2: 计数基线**
Run: `cd /workspace/main/CppTLM && python3 - <<'PY'
import re,collections,sys
log=open('/tmp/opencode/c3_build_baseline.log',errors='ignore').read().splitlines()
warn=[l for l in log if 'warning:' in l]
cats=collections.Counter()
files=collections.Counter()
for l in warn:
    m=re.search(r'\[-W([^\]]+)\]',l); cats[m.group(1) if m else 'other']+=1
    m2=re.match(r'^([^:]+):\d+:',l); 
    if m2: files[m2.group(1)]+=1
print('TOTAL',len(warn))
for k,v in cats.most_common(): print('CAT',k,v)
print('--- top files ---')
for k,v in files.most_common(20): print('FILE',v,k)
PY`
Expected: 记录 TOTAL / 各类 / top 文件；作为 AC-1/2 before 值。

**Step 3: 保存基线摘要**
Run: 将 Step 2 输出写入 `/tmp/opencode/c3_warn_baseline.txt`。
Expected: 文件存在。

**Step 4: 确认 `-Wattributes`/`-Wdeprecated-declarations` 归属**
Run: `grep -n '\[-Wattributes\]\|\[-Wdeprecated-declarations\]' /tmp/opencode/c3_build_baseline.log | sed 's/:.*\[/ [/; s/\].*/]/' | sort | uniq -c | sort -rn | head`
Expected: 仅既有 C2 范围外符号（framebuffer_storage_ / GmmuTLM set_*）或 0；若出现 PcieEndpointTLM/CoherenceDomain/DomainRegistry 回归 ⇒ 先停下查 C2 回归。

**Step 5: 无提交**

## 2. 大头清零（零行为变更）

### Task 2 — `stream_adapter_base.hh` 默认参数去名化

**Files:**
- Modify: `include/core/stream_adapter_base.hh:71-75`

**Step 1: 定位签名**
Run: `cd /workspace/main/CppTLM && sed -n '65,85p' include/core/stream_adapter_base.hh`
Expected: 看到 `bind_port_pair(unsigned port_idx, MasterPort* req_out, SlavePort* resp_in, MasterPort* resp_out = nullptr, SlavePort* req_in = nullptr)` 默认空实现。

**Step 2: 去名化（保留类型与默认值，参数名注释化）**
Edit 为：
```cpp
virtual void bind_port_pair(
    unsigned    /*port_idx*/,
    MasterPort* /*req_out*/,
    SlavePort*  /*resp_in*/,
    MasterPort* /*resp_out*/ = nullptr,
    SlavePort*  /*req_in*/ = nullptr
) {}
```

**Step 3: 构建受影响目标（快速反馈）**
Run: `cd /workspace/main/CppTLM && nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tee /tmp/opencode/c3_build_t2.log | tail -5; echo rc=${PIPESTATUS[0]}`
Expected: rc=0。

**Step 4: 计数下降**
Run: `grep -c '\[-Wunused-parameter\]' /tmp/opencode/c3_build_t2.log || true`
Expected: 相比基线显著下降（目标 ~-1575，允许 ±因并行增量差异）；`stream_adapter_base.hh` 不再出现。

**Step 5: 无提交（与 Task 3 一起验证后再提交节奏由后续决定）**

### Task 3 — `REGISTER_MODULE` 改为 registrar struct（消 -Wunused-value）

**Files:**
- Modify: `include/modules.hh`（宏定义）
- Modify: `include/modules_cluster.hh`（调用点）
- Modify: `include/chstream_register.hh`（如有 REGISTER_* 调用点受影响）
- Modify: `include/AGENTS.md`（设计意图 5/6 与新形态一致）
- Read: `src/core/module_factory.cc`（确认 registerModule 返回类型/语义）

**Step 1: 确认 registerModule 签名与返回**
Run: `cd /workspace/main/CppTLM && grep -rn 'registerModule<' include/core/module_factory.hh | head -5; grep -rn 'registerModuleScope' include/core/module_factory.hh | head -5`
Expected: 明确返回类型（通常 void/bool）。

**Step 2: 选定等价形态（不破坏全局作用域初始化语义）**
目标形态（示意，按实际签名定稿）：
```cpp
#define REGISTER_MODULE(T) \
    namespace { struct _reg_##T { _reg_##T() { ::ModuleFactory::registerModule<T>(#T); } } _reg_instance_##T; }

#define REGISTER_MODULE_COMPOSITE_ONLY(T) \
    namespace { struct _reg_##T { _reg_##T() { ::ModuleFactory::registerModule<T>(#T); ::ModuleFactory::registerModuleScope(#T, ::ModuleFactory::ModuleInstScope::kCompositeOnly); } } _reg_instance_##T; }
```
约束：保持“main() 前注册完成”语义；不引入跨 TU 初始化顺序依赖（构造体只调用 ModuleFactory 静态方法）；宏在全局作用域可用。⚠️ `##T` 拼接需处理命名空间限定类型（如 `tlm::pcie::PcieEndpointIP`）——调用点传入的 token 含 `::` 不能直接做标识符；需改调用点写法或改宏用 `__LINE__`/唯一名策略。

**Step 3: 先做单点试验（一个模块）并构建**
改 `modules.hh` + `modules_cluster.hh` 中 1 个代表项，构建。
Run: `cd /workspace/main/CppTLM && nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -10`
Expected: rc=0；该注册项仍生效。

**Step 4: 迁移全部 REGISTER_MODULE / REGISTER_MODULE_COMPOSITE_ONLY 调用点**
包括 `modules_cluster.hh` 所有 `_reg_*` 行、`chstream_register.hh` 内使用点（如有）。去掉外层 `const bool _reg_x = (..., true);` 的逗号表达式形态，统一为新宏形态。

**Step 5: 注册表等价验收（AC-4）**
Run: `cd /workspace/main/CppTLM && ./build/bin/cpptlm_sim --list-types --json > /tmp/opencode/c3_types_after.json; echo "---"; python3 - <<'PY'
import json
d=json.load(open('/tmp/opencode/c3_types_after.json'))
print('count=',d['count'])
print('\n'.join(d['types']))
PY`
Expected: 类型集合与改造前一致（改造前先保存 `/tmp/opencode/c3_types_before.json`）。差集非空 ⇒ 判失败，回滚该步。

**Step 6: 构建 + warning 计数**
Run: 构建后 `grep -c '\[-Wunused-value\]' /tmp/opencode/c3_build_t3.log || true`
Expected: -Wunused-value 大幅下降（目标接近 0）。

**Step 7: 同步 `include/AGENTS.md` 设计意图 5/6**

## 3. 剩余 warning 处置

### Task 4 — `-Wunused-parameter` 剩余头文件逐条处置

**Files:**（按基线 top 文件实际名单）
- Modify: `include/tlm_legacy/crossbar_tlm.hh`、`include/utils/module_group.hh`、`include/core/sim_module.hh`、`include/tlm_legacy/arbiter_tlm.hh`、`include/tlm_legacy/cep/tilelink_state_spec.hh`、`include/tlm_legacy/traffic_gen_tlm.hh`、`include/tlm_legacy/cpu_tlm.hh`、`include/chstream_register.hh` 及基线中其它 top 文件
- **Exclude（默认）**: `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`（冻结，待 D1 裁决）；`include/abi/*`（硬冻结）

**Step 1:** 从基线提取每个文件的 unused-param 行号清单。
**Step 2:** 逐处判定：契约签名/override 形参 ⇒ 去名化；真未使用局部形参且非虚接口 ⇒ `(void)x;` 或 `[[maybe_unused]]`（优先去名化，保持一致）。
**Step 3:** 每改一批（一个头）构建一次，确保 rc=0。
**Step 4:** 记录每处理由（契约签名/真未使用）供 AC-5。
**Step 5:** 不提交中间破碎态。

### Task 5 — 其它 warning 类（-Wunused-but-set-variable / -Wcomment / -Wswitch / -Wsign-compare / -Wdangling-reference 等）

**Files:** 按基线清单。

**Step 1:** 逐类列清单（行号+文件）。
**Step 2:** 真债修复；有意为之（如 switch 故意 fallthrough/枚举不全但有 default）用最窄抑制（`[[fallthrough]]` / 显式 default 注释 / 局部 pragma 带理由），⛔ 不用全局 `-Wno-*`。
**Step 3:** 每类修完构建计数。
**Step 4:** 为残留（<=500 预算内）写逐条结论（AC-5）。

## 4. CI / CMake 门禁

### Task 6 — 分级 `-Werror`（先子集）

**Files:**
- Modify: `CMakeLists.txt`（或 cmake/ 片段）
- Modify: `.github/workflows/ci.yml`

**Step 1:** 在 CMake 中引入可控选项（如 `CPPTLM_WERROR` / 分级 flags），默认对 `unused-parameter,unused-value` 开 `-Werror=`（仅当这些类已清零/达标时）。
**Step 2:** 本地四配置验证：Release、Debug、Debug+ASan、PTX-EMU Release（按仓内既有构建方式）—— `-Werror` 生效且 rc=0。
**Step 3:** 更新 CI workflow Build 步骤带 `-Werror=`（与本地一致的子集）。
**Step 4:** 确认无新增全局 `-Wno-*`（AC-7）。

## 5. 收口

### Task 7 — 验收取证 + 文档同步

**Step 1:** 全量构建日志取 AC-1/2/3。
**Step 2:** `--list-types` 前后集合对比（AC-4）。
**Step 3:** `git diff --name-only | grep 'include/abi/'` 空（AC-9）。
**Step 4:** ctest 对比基线（AC-10）。
**Step 5:** 更新 `include/AGENTS.md`（注册宏形态说明）与本 change tasks/proposal 勾选。
**Step 6:** 汇总 AC-5 剩余 warning 逐条结论到验收报告。

## 风险 / 回滚点
- registrar struct 改造若引入静态初始化顺序问题 → AC-4 集合不等或运行期异常；回滚到等价但无逗号表达式的替代形态（如函数内 static / 显式 init 调用），不得为过门禁引入未定义行为。
- 某腿（ASan/PTX-EMU）被外部依赖 warning 卡住 → 记录 deferral + 证据，不宣称通过。
- pcie_endpoint_tlm.h 冻结冲突（D1）未决 → 不改该文件。
