# Tasks — cep-ssp-e2e-demo

> 由 `.rddf/plans/cep-ssp-e2e-demo.md` 的 TDD 5 步派生；每步均可独立执行与勾选。

## Task 1: 生成器写面收窄（`tools/ssp_gen_topology.py`）

**Files:**
- Modify: `tools/ssp_gen_topology.py`
- Test: `test/test_cep_ssp_gen_topology.sh`

- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

## Task 2: 生成闸扩展（G1/G11 关系式 + G17 入库生成物未漂移）

**Files:**
- Modify: `test/test_cep_ssp_gen_topology.sh`
- Modify: `configs/cep_ssp_soc_minimal.json`（重生成）

- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

## Task 3: 通用 `ExperimentSink` + `src/main.cpp --experiment-dir`

**Files:**
- Create: `include/experiment/experiment_sink.hh`
- Create: `test/test_cep_experiment_sink.cc`
- Modify: `src/main.cpp`
- Modify: `include/AGENTS.md`（子域清单加 `experiment`）

- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

## Task 4: CEP collector（`include/tlm/cep/e2e_metrics.hh`）

**Files:**
- Create: `include/tlm/cep/e2e_metrics.hh`
- Modify: `include/chstream_register.hh`（末尾注册 sink）
- Test: `test/test_cep_experiment_sink.cc`（追加一节）

- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

## Task 5: 洞检 CLI（`examples/cep_ssp_hole_check.cc`）

**Files:**
- Create: `examples/cep_ssp_hole_check.cc`
- Modify: `examples/CMakeLists.txt`
- Test: `test/test_cep_ssp_hole_check.sh`

- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

## Task 6: 声明面资产（user SSP / 实例源 / 模板 / 生成物）

**Files:**
- Create: `configs/cep/user/mesh_cap_ssp.json`
- Create: `configs/cep_e2e_instances.json`
- Create: `configs/cep_templates/ssp_e2e_mesh.template.json`
- Create: `configs/cep_ssp_e2e.json` + `.provenance.json`（生成器产出）
- Modify: `scripts/CMakeLists.txt`（C6 清单）

- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

## Task 7: 一条命令（`scripts/cep/ssp_e2e_run.sh` 三模式）

**Files:**
- Create: `scripts/cep/ssp_e2e_run.sh`
- Create: `scripts/test/cep_ssp_e2e_check.sh`（断言片段，供 ctest 复用）
- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

## Task 8: 台账与档位 + 退役标注 + 可抄走文档

**Files:**
- Modify: `test/cep_e2e_runs.jsonl` · `test/cep_e2e_run_tiers.json`
- Modify: `test/test_cep_ssp_experiment_emit.cc` · `scripts/test/cep_experiment_run.sh`
- Create: `docs/guide/cep-ssp-e2e-demo.md`
- Modify: `scripts/README.md` · `docs/ONBOARDING.md` · `docs/REPO-MAP.md`

- [ ] **Step 1: Write the failing test**
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**
