// Per board-soc-split design §2 + §2.5 thread model (10 约束)
// Owner: CppTLM Team · Date: 2026-08-31
#include "tlm_legacy/gpu/dgpu_board_shell.hh"
#include <algorithm>
#include <cassert>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <iostream>
#include "bundles/cr_bundles_tlm.hh"
#include "bundles/doorbell_bundles_tlm.hh"
#include "tlm_legacy/cluster/gpu_internal_fabric.hh" // A.5: complete type for dynamic_cast<tlm::cluster::GpuInternalFabric*>
#include "tlm_legacy/cluster/soc_internal_noc.hh" // soc-internal-noc-minimal: complete type for dynamic_cast<tlm::cluster::SocInternalNoc*>
#include "tlm_legacy/gpu/pcie_endpoint_tlm.h"
#include "tlm_legacy/gpu/sdma_engine_tlm.hh"     // 1.3d M6: SdmaEngineTLM::kSdmaFenceVector 单点常量引用
#include "tlm_legacy/pcie/pcie_controller_ip.hh" // P2 PR-B Stage C: facade match_bar in mmio paths
#include "tlm_legacy/vram_controller_tlm.hh" // A.5 (cpptlm-driver-visible-minimal-soc 2026-10-08): complete type for dynamic_cast<VramControllerTLM*>

namespace tlm::gpu {

    using cpptlm::tlm::DGpuSoc;

    // ── 5 职责实现 ──

    DGpuBoard::DGpuBoard(const std::string& name, EventQueue* /*eq*/)
        : name_(name), eq_(std::make_unique<EventQueue>()) // #1 每卡独立,即使外部传 eq 也不复用
    {
        // 若外部传 eq,记录但不直接使用(框架已允许每卡独立 EQ)
        // device_id_ 需从 board_cfg 加载,此处先默认 0
    }

    DGpuBoard::~DGpuBoard() {
        if (!stop_.load()) {
            destroy();
        }
    }

    bool DGpuBoard::load_soc_config(const nlohmann::json& board_cfg) {
        // #3 SOC 装配:实例化 DGpuSoc SimModule 容器
        try {
            // P0 SIGSEGV fix (2026-10-08): destroy() 步骤 5 析构 eq_,
            // 但 destroy→init cycle (test_realip_facade_wiring.cc:118) 需 eq_ 可重入。
            // 在消费点重建,符合 ctor "每卡独立 EQ" 政策 (dgpu_board_shell.cc:23)
            // 与统一析构顺序语义 (destroy 仍清空, load 重建; 现行依据: docs/designs/dgpu-board/architecture.md)。
            if (!eq_) {
                eq_ = std::make_unique<EventQueue>();
            }
            cfg_ = board_cfg; // Phase 4 T5: 保存原始配置供 init_timing_mode 读取
            if (!soc_) {
                soc_ = std::make_unique<DGpuSoc>(name_ + ".soc", eq_.get());
            }
            // 设备 ID 提取
            if (board_cfg.contains("params") && board_cfg["params"].contains("device_id")) {
                std::string dev_id_str = board_cfg["params"]["device_id"].get<std::string>();
                device_id_ = std::stoul(dev_id_str, nullptr, 0); // 支持 0x 前缀
            }
            // quantum 提取
            if (board_cfg.contains("params") && board_cfg["params"].contains("quantum_cycles")) {
                quantum_cycles_ = board_cfg["params"]["quantum_cycles"].get<uint64_t>();
            }
            // SOC instantiate 真实调用 (per D15 fix): 早期 Stage 2 曾临时 defer 此调用,
            // D15 通过 module_factory.cc 6 处 null-guard 修复未注册类型 (TmuDispatchProcessorTLM)
            // 引起的 GpuCluster 嵌套链空指针解引用后重新启用。
            if (!board_cfg.contains("modules") || !board_cfg["modules"].is_array() ||
                board_cfg["modules"].empty()) {
                std::lock_guard<std::mutex> lock(inject_mu_);
                last_exception_ = std::make_exception_ptr(
                    std::runtime_error("board_cfg missing 'modules' array"));
                return false;
            }
            const auto& soc_cfg = board_cfg["modules"][0];
            soc_->simulate_instantiate(soc_cfg);
            if (!soc_->instantiate_succeeded()) {
                // ⚠️ 嵌套装配失败 ⇒ 向上传播（change C2 T0.2 / design D-4）：
                //    此前板级路径丢弃该结果 ⇒ 嵌套参数校验失败会静默通过。
                std::lock_guard<std::mutex> lock(inject_mu_);
                last_exception_ =
                    std::make_exception_ptr(std::runtime_error("board nested assembly failed"));
                return false;
            }
            // Pre-fill device_info_ from pcie_ep params
            uint64_t derived_bar1_size = 0;
            for (const auto& mod : board_cfg["modules"][0].value("modules", json::array())) {
                if (mod.value("name", "") == "pcie_ep") {
                    const auto& pcie_params = mod.value("params", json::object());
                    if (pcie_params.contains("bar_sizes") && pcie_params["bar_sizes"].is_array()) {
                        const auto& bars = pcie_params["bar_sizes"];
                        for (size_t i = 0; i < bars.size() && i < 6; ++i) {
                            device_info_.bar_sizes[i] = bars[i].get<uint64_t>();
                        }
                        if (bars.size() >= 2) {
                            derived_bar1_size = bars[1].get<uint64_t>();
                        }
                    }
                    device_info_.visible_vram_size =
                        pcie_params.value("visible_vram_size", 256ULL * 1024 * 1024);
                    device_info_.invisible_vram_size =
                        pcie_params.value("invisible_vram_size", 15ULL * 1024 * 1024 * 1024);
                    device_info_.va_region_size = pcie_params.value("va_region_size", 1ULL << 48);
                    device_info_.gpu_id = pcie_params.value("gpu_id", 0U);
                    device_info_.gfx_version =
                        pcie_params.value("gfx_version", static_cast<uint16_t>(1100));
                    device_info_.bdf = pcie_params.value("bdf", static_cast<uint16_t>(0x0008));
                    break;
                }
            }

            // 多卡 StatsManager 前缀:为 SOC 内部组件注册(占位)
            // 注: StatsManager::register_group 需要 StatGroup* 指针,这里只验证 get_stats_path 接口

            // D1 v1.1.1: 路由开关从 JSON 顶层读取（防劫持 root cause 4）
            // 默认 false；D1 配置（dgpu_soc_with_pcie_ip.json）显式启用
            if (board_cfg.contains("display_routing_enabled") &&
                board_cfg["display_routing_enabled"].is_boolean()) {
                display_routing_enabled_ = board_cfg["display_routing_enabled"].get<bool>();
            }

            // D2 v1.1: memory_routing_enabled 路由开关（与 D1 v1.1.1 对称）
            if (board_cfg.contains("memory_routing_enabled") &&
                board_cfg["memory_routing_enabled"].is_boolean()) {
                memory_routing_enabled_ = board_cfg["memory_routing_enabled"].get<bool>();
            }

            // Phase B1: storage/gmmu 路由防劫持 flag 加载
            if (board_cfg.contains("storage_routing_enabled") &&
                board_cfg["storage_routing_enabled"].is_boolean()) {
                storage_routing_enabled_ = board_cfg["storage_routing_enabled"].get<bool>();
            }
            if (board_cfg.contains("gmmu_routing_enabled") &&
                board_cfg["gmmu_routing_enabled"].is_boolean()) {
                gmmu_routing_enabled_ = board_cfg["gmmu_routing_enabled"].get<bool>();
            }

            // 顶层 framebuffer_size_bytes 覆盖默认派生值 (per design §1.3 #4).
            if (framebuffer_ptr_ == nullptr) {
                uint64_t final_size = derived_bar1_size;
                if (board_cfg.contains("framebuffer_size_bytes")) {
                    if (board_cfg["framebuffer_size_bytes"].is_number_unsigned()) {
                        uint64_t override_size =
                            board_cfg["framebuffer_size_bytes"].get<uint64_t>();
                        if (derived_bar1_size > 0 && override_size != derived_bar1_size) {
                            DPRINTF(MODULE,
                                    "[DGpuBoard] WARN: framebuffer_size_bytes=%llu != "
                                    "bar_sizes[1]=%llu; "
                                    "BAR1 window and backdoor bounds may diverge.\n",
                                    (unsigned long long)override_size,
                                    (unsigned long long)derived_bar1_size);
                        }
                        constexpr uint64_t kMaxFramebufferSize = 64ULL << 30;
                        if (override_size > kMaxFramebufferSize) {
                            last_exception_ = std::make_exception_ptr(
                                std::runtime_error("framebuffer_size_bytes > 64GB cap"));
                            return false;
                        }
                        final_size = override_size;
                    } else {
                        DPRINTF(
                            MODULE,
                            "[DGpuBoard] WARN: framebuffer_size_bytes not unsigned, ignoring.\n");
                    }
                }
                framebuffer_size_ = final_size;
                vram_size_ = final_size;
            }

            return true;
        } catch (...) {
            last_exception_ = std::current_exception(); // 异常捕获
            return false;
        }
    }

    bool DGpuBoard::init() {
        if (soc_) {
            soc_->init(); // SimModule 递归 init
        }
        // Phase A2/B1: 分配 framebuffer_ (若 framebuffer_size_ 已知且未分配)
        // 顺序 Inv-2: (a) resize → (b) bind → (c) sim_thread
        // framebuffer_storage_ → vram_storage_ (unique_ptr; 命名 owner/injected 两级)
        if (framebuffer_ptr_ == nullptr && framebuffer_size_ > 0) {
            vram_storage_ = std::make_unique<uint8_t[]>(framebuffer_size_);
            framebuffer_ptr_ = vram_storage_.get();
        }
        bind_memory_backings();
        // Oracle bg_14b6dd83 AD-B1/AD-B2: ctrl->attach_endpoint + set_pcie_controller_ip.
        // soc_ null-guard: init() may be called before load_soc_config (eg. tests).
        if (soc_) {
            if (auto* ctrl = dynamic_cast<tlm::pcie::PcieControllerIP*>(
                    soc_->getInternalInstance("pcie_ctrl"))) {
                if (auto* ep = pcie_ep()) {
                    ctrl->attach_endpoint(ep);
                }
                set_pcie_controller_ip(ctrl);
                DPRINTF(MODULE, "[DGpuBoard] facade wired (ep=%p, ctrl=%p)\n",
                        static_cast<void*>(pcie_ep()), static_cast<void*>(ctrl));
            } else {
                DPRINTF(MODULE, "[DGpuBoard] SOC 缺 'pcie_ctrl' 实例, facade 装配跳过\n");
            }
        }
        // D3a-2: display FB backing 注入 (bind_memory_backings 之后, 对称)
        bind_display_backings();
        // Phase 4 T5: 读 simulation_mode 字段 (functional 默认零 diff)
        if (cfg_.contains("simulation_mode") && cfg_["simulation_mode"] == "timing") {
            simulation_mode_ = SimulationMode::Timing;
            init_timing_mode();
        } else {
            simulation_mode_ = SimulationMode::Functional;
        }
        if (!sim_thread_.joinable()) {
            stop_ = false;
            sim_thread_ = std::thread(&DGpuBoard::sim_loop, this);
        }
        return true;
    }

    void DGpuBoard::shutdown() {
        destroy();
    }

    // ── C3 (基础任务 1.2.3): MSI-X 中断合并访问器 ──

    void DGpuBoard::set_msix_coalesce_threshold(uint32_t threshold) {
        std::lock_guard<std::mutex> lock(coalesce_mu_);
        msix_coalesce_threshold_ = threshold;
        coalesce_cv_.notify_all();
    }

    void DGpuBoard::set_msix_coalesce_timeout(std::chrono::microseconds timeout) {
        std::lock_guard<std::mutex> lock(coalesce_mu_);
        msix_coalesce_timeout_ = timeout;
        // 若已有 armed 窗口: 重算 deadline 并唤醒 timer (窗口延长/缩短生效)
        if (coalesce_armed_) {
            coalesce_deadline_ = std::chrono::steady_clock::now() + timeout;
        }
        coalesce_cv_.notify_all();
    }

    // ── C3: 合并器核心 (threshold + timeout) ──
    // 设计选择 (spec §2.5.2 授权 "cancel the timer deadline (extend it)" 变体):
    //   每次新投递都延长 deadline (窗口从最近一次投递起算) → 密集 burst 持续推后窗口,
    //   阈值路径 (无 sleep 的紧连调用) 保持确定性: timer 不可能在 burst 中途触发,
    //   唯一 drain 源是同步的阈值 drain。源静默 timeout 后由 timer flush。
    //   阈值 drain 不取消 deadline — timer 醒来见 armed==false 即 no-op (回到等待)。

    void DGpuBoard::coalesce_arm_or_drain(uint32_t vector) {
        uint32_t rep = 0;
        bool fire = false;
        {
            std::lock_guard<std::mutex> lock(coalesce_mu_);
            ++coalesce_count_;
            if (coalesce_count_ == 1) {
                coalesce_rep_vector_ = vector; // 代表 vector = 窗口内首个投递
                coalesce_armed_ = true;
            }
            coalesce_deadline_ = std::chrono::steady_clock::now() + msix_coalesce_timeout_;
            if (!coalesce_timer_.joinable()) {
                coalesce_timer_ = std::thread(&DGpuBoard::coalesce_timer_loop, this);
            }
            if (coalesce_count_ >= msix_coalesce_threshold_) {
                rep = coalesce_rep_vector_;
                coalesce_count_ = 0;
                coalesce_armed_ = false;
                fire = true;
            }
        }
        coalesce_cv_.notify_all();
        if (fire) {
            trigger_irq_async(rep);
        }
    }

    void DGpuBoard::coalesce_timer_loop() {
        std::unique_lock<std::mutex> lock(coalesce_mu_);
        while (!coalesce_stop_.load()) {
            if (!coalesce_armed_) {
                coalesce_cv_.wait(lock,
                                  [this] { return coalesce_stop_.load() || coalesce_armed_; });
                continue;
            }
            auto deadline = coalesce_deadline_;
            if (coalesce_cv_.wait_until(lock, deadline) == std::cv_status::timeout) {
                if (coalesce_armed_ && coalesce_count_ > 0) {
                    uint32_t rep = coalesce_rep_vector_;
                    coalesce_count_ = 0;
                    coalesce_armed_ = false;
                    lock.unlock(); // trigger 在锁外执行, 不阻塞其他 update_pending
                    trigger_irq_async(rep);
                    lock.lock();
                } else {
                    coalesce_armed_ = false; // 已被阈值 drain 清空 → 仅清 armed
                }
            }
        }
    }

    void DGpuBoard::coalesce_force_flush() {
        // msix_init resize 钩子 (Oracle caveat ①): 合并状态绝不跨 resize 悬空 —
        // 不缓存 MsiXTable::pending_irq_out_ 原始指针; 仅排空任何 armed 窗口
        // (释放累计 pending 计数, 以防丢中断)。
        uint32_t rep = 0;
        bool fire = false;
        {
            std::lock_guard<std::mutex> lock(coalesce_mu_);
            if (coalesce_armed_ && coalesce_count_ > 0) {
                rep = coalesce_rep_vector_;
                coalesce_count_ = 0;
                coalesce_armed_ = false;
                fire = true;
            }
        }
        coalesce_cv_.notify_all(); // timer 若在旧 deadline 上等待 → 见 armed==false → no-op
        if (fire) {
            trigger_irq_async(rep);
        }
    }

    // ── ABI 翻译 ──

    int DGpuBoard::mmio_read(uint8_t bar, uint64_t offset, void* buf, size_t len) {
        if (last_exception_) {
            std::rethrow_exception(last_exception_); // 异常传递
        }
        // null buf 无条件拒绝(避免 memcpy nullptr)
        if (buf == nullptr) {
            return -EINVAL;
        }
        // A-3: INV-A MMIO power-state gate (D3hot → -EIO) — D1 v1.1.1 移到 fast-path 之前
        if (is_mmio_gated()) {
            return -EIO;
        }
        using BT = tlm::pcie::PcieControllerIP::BarTarget;
        auto classify_naive = [&](uint8_t b, uint64_t off) -> BT {
            if (b == 0)
                return BT::Bar0Mmio;
            if (b == 1) {
                // Production: 取 pcie_ep 报告的 BAR1 size (来自 JSON bar_sizes[1])。
                // 测试 seam (pcie_ep 未实例化): 回退到 attach_vram_for_testing 注入的
                // framebuffer_size_, 以让未调 init() 的单元测试走 Bar1FbFastPath 路径。
                uint64_t sz = pcie_ep() ? pcie_ep()->bar_size(1) : 0;
                if (sz == 0)
                    sz = framebuffer_size_;
                return off < sz ? BT::Bar1FbFastPath : BT::Unknown;
            }
            if (b == 2)
                return BT::Bar2VramAperture;
            return BT::Unknown;
        };
        BT verdict;
        uint64_t sub_offset_unused = 0;
        if (controller_ip_ && controller_ip_->endpoint() != nullptr) {
            controller_ip_->match_bar(bar, offset, verdict, sub_offset_unused);
#ifndef NDEBUG
            const BT naive = classify_naive(bar, offset);
            assert(verdict == naive && "DGpuBoard C.2 DEBUG: facade verdict diverges from naive "
                                       "classification (ep_ asymmetry?)");
#endif
        } else {
            verdict = classify_naive(bar, offset);
        }
        switch (verdict) {
        case BT::Bar0Mmio: {
            if (display_routing_enabled_ && bar == 0 && soc_) {
                if (auto* ep = pcie_ep(); ep && ep->has_display_device()) {
                    return ep->display_device().mmio_read(offset, buf, len);
                }
            }
            // Change B (Gap K): GMMU 寄存器读走 CR-Bus (mmio_regs_ write-mirror 替代)
            //   offset < 0x100 + gmmu_routing_enabled_ + gmmu_ → CR-Bus 读
            //   (未知寄存器 → DECERR → -EIO; per B-B4)
            //   同步语义: hub 记录 (wire 层, cr_write 计数) + GMMU CR 处理器同步取 rdata
            //   (既有同步契约; 避免 cr_read future 无 fulfill 泄漏)
            if (gmmu_routing_enabled_ && bar == 0 && offset < 0x100 && gmmu_ && len >= 4) {
                auto cr_tx = bundles::CrBundle::make_read(static_cast<uint32_t>(offset));
                if (lwc_hub_ != nullptr) {
                    lwc_hub_->cr_write(cr_tx); // wire 层记录 (routed++)
                }
                gmmu_->handle_cr_transaction(cr_tx);
                if (cr_tx.error.read() != bundles::CrBundle::ERR_OK) {
                    return -EIO;
                }
                uint32_t rdata = cr_tx.rdata.read();
                std::memcpy(buf, &rdata, std::min(len, sizeof(rdata)));
                return 0;
            }
            break;
        }
        case BT::Bar1FbFastPath:
            if (offset != kBar1DoorbellOffset && storage_routing_enabled_ && framebuffer_ptr_ &&
                framebuffer_size_ > 0) {
                if (offset >= framebuffer_size_ || len > framebuffer_size_ - offset) {
                    return -EINVAL;
                }
                std::memcpy(buf, framebuffer_ptr_ + offset, len);
                return 0;
            }
            break;
        case BT::Bar2VramAperture:
            if (memory_routing_enabled_ && bar == 2 && soc_) {
                if (auto* ep = pcie_ep(); ep && ep->has_memory_device()) {
                    return ep->memory_device().memory_read(offset, buf, len);
                }
            }
            break;
        default:
            break;
        }
        PendingReq req;
        req.bar = bar;
        req.offset = offset;
        req.data.resize(len); // pre-allocate for response
        req.trans_id = next_trans_id_++;
        req.is_mmio_read = true; // drain 时按读路径回填 pending_data_
        auto fut = req.resp.get_future();
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            pending_resp_[req.trans_id] = std::move(fut);
            inject_q_.push_back(std::move(req));
        }
        // 调用线程自 drain 回退: 成功路径不依赖 sim 线程被调度 —
        // 重载主机上外部 drain 线程可能 50ms 内未获调度, 由本线程确定性完成自身读请求.
        // 若另一 drain 线程已 swap 走本请求, 此处队列为空, wait 仍由该线程完成.
        if (mmio_self_drain_enabled) {
            drain_injection_queue();
        }
        // 关键: kMmioWaitTimeout 超时(防 sim 线程死锁; 50ms 吸收一次 sim-tick 调度延迟)
        auto status = pending_resp_[req.trans_id].wait_for(kMmioWaitTimeout);
        if (status != std::future_status::ready) {
            std::lock_guard<std::mutex> lock(inject_mu_);
            pending_resp_.erase(req.trans_id);
            // Oracle Gate E: 超时放弃时同步清理 pending_data_ 残留 — drain 线程可能在超时前已
            // 回填该 trans_id 的 payload (其 future 共享状态仍被 promise 持有, set_value 不抛
            // future_error), 否则 vector 条目永久泄漏. 与下方成功路径的 erase 模式一致.
            pending_data_.erase(req.trans_id);
            return -ETIMEDOUT; // buf 不变
        }
        int32_t rc = pending_resp_[req.trans_id].get();
        // 从 drain 响应 payload 拷贝真实数据到调用方 buf (set_value(0) 占位已真实化)
        std::vector<uint8_t> payload;
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            auto it = pending_data_.find(req.trans_id);
            if (it != pending_data_.end()) {
                payload = std::move(it->second);
                pending_data_.erase(it);
            }
            pending_resp_.erase(req.trans_id);
        }
        if (rc == 0 && !payload.empty()) {
            std::memcpy(buf, payload.data(), std::min(len, payload.size()));
        }
        return rc;
    }

    int DGpuBoard::mmio_write(uint8_t bar, uint64_t offset, const void* buf, size_t len) {
        if (last_exception_) {
            std::rethrow_exception(last_exception_); // 异常传递
        }
        if (buf == nullptr) {
            return -EINVAL;
        }
        // PR-B Phase Gate BLOCKER B2 (per Oracle bg_9c11d0e8 + re-review e59004b9):
        //   Strangler pattern sanity check fires Phase Gate on facade divergence.
        //   - Unconditional — moved here from nested display branch (was B2c).
        //   - expected mirrors controller semantics (pcie_controller_ip.cc):
        //     bar==1 + offset >= bar_size(1) → Unknown (not Bar1FbFastPath) —
        //     was B2d false positive on doorbell/OOB BAR1 writes.
        //   - std::abort (NOT assert) keeps gate live in Release builds — was B2a.
        using BT = tlm::pcie::PcieControllerIP::BarTarget;
        auto classify_naive = [&](uint8_t b, uint64_t off) -> BT {
            if (b == 0)
                return BT::Bar0Mmio;
            if (b == 1) {
                // Production: 取 pcie_ep 报告的 BAR1 size (来自 JSON bar_sizes[1])。
                // 测试 seam (pcie_ep 未实例化): 回退到 attach_vram_for_testing 注入的
                // framebuffer_size_, 以让未调 init() 的单元测试走 Bar1FbFastPath 路径。
                uint64_t sz = pcie_ep() ? pcie_ep()->bar_size(1) : 0;
                if (sz == 0)
                    sz = framebuffer_size_;
                return off < sz ? BT::Bar1FbFastPath : BT::Unknown;
            }
            if (b == 2)
                return BT::Bar2VramAperture;
            return BT::Unknown;
        };
        // A-3: INV-A MMIO power-state gate (D3hot → -EIO, doorbell 例外)
        // doorbell 写保持兼容 (per v1.2 spec Scenario "MMIO write D3 doorbell is allowed")
        // D1 v1.1.1: gate 检查移到 fast-path 之前，保持 INV-A D3 门禁不变量
        const bool is_doorbell = (bar == 1 && offset == kBar1DoorbellOffset);
        if (!is_doorbell && is_mmio_gated()) {
            return -EIO;
        }
        BT verdict;
        uint64_t sub_offset_unused = 0;
        if (controller_ip_ && controller_ip_->endpoint() != nullptr) {
            controller_ip_->match_bar(bar, offset, verdict, sub_offset_unused);
#ifndef NDEBUG
            const BT naive = classify_naive(bar, offset);
            assert(verdict == naive && "DGpuBoard C.2 DEBUG write: facade verdict diverges from "
                                       "naive classification (ep_ asymmetry?)");
#endif
        } else {
            verdict = classify_naive(bar, offset);
        }
        switch (verdict) {
        case BT::Bar0Mmio: {
            if (display_routing_enabled_ && bar == 0 && soc_) {
                if (auto* ep = pcie_ep(); ep && ep->has_display_device()) {
                    return ep->display_device().mmio_write(offset, buf, len);
                }
            }
            if (gmmu_routing_enabled_ && bar == 0 && offset < 0x100 && gmmu_ && len >= 4) {
                uint32_t val32 = 0;
                std::memcpy(&val32, buf, 4);
                // Change B (Gap H): 4 处 set_pt_base_* 直调 → CrBundle (CR-Bus)
                //   hub 存在 → 经 hub 记录 (wire 层) + GMMU CR 处理器同步生效 (既有同步契约)
                //   hub 缺   → 直调 GMMU CR 处理器 (fallback 兼容)
                auto cr_tx = bundles::CrBundle::make_write(static_cast<uint32_t>(offset), val32);
                if (lwc_hub_ != nullptr) {
                    lwc_hub_->cr_write(cr_tx);
                }
                gmmu_->handle_cr_transaction(cr_tx);
            }
            break;
        }
        case BT::Bar1FbFastPath:
            if (offset != kBar1DoorbellOffset && storage_routing_enabled_ && framebuffer_ptr_ &&
                framebuffer_size_ > 0) {
                if (offset >= framebuffer_size_ || len > framebuffer_size_ - offset) {
                    return -EINVAL;
                }
                std::memcpy(framebuffer_ptr_ + offset, buf, len);
            }
            break;
        case BT::Bar2VramAperture:
            if (memory_routing_enabled_ && bar == 2 && soc_) {
                if (auto* ep = pcie_ep(); ep && ep->has_memory_device()) {
                    return ep->memory_device().memory_write(offset, buf, len);
                }
            }
            break;
        default:
            break;
        }
        // 同步存入 BAR-keyed 寄存器映射, 作为 mmio_read roundtrip 的数据源
        std::vector<uint8_t> payload(static_cast<const uint8_t*>(buf),
                                     static_cast<const uint8_t*>(buf) + len);
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            mmio_regs_[std::make_pair(bar, offset)] = payload;
        }

        // 既有 inject_q_ push (sim_loop drain 机制, 所有路径保留)
        PendingReq req;
        req.bar = bar;
        req.offset = offset;
        req.data = std::move(payload);
        req.trans_id = next_trans_id_++;
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            inject_q_.push_back(std::move(req));
        }

        // Stage 1.3a integration (per docs/superpowers/specs/2026-09-13-... §3.2 目标 1):
        //   BAR1+0x10010000 doorbell 路由到 SOC (计数 + 触发 SDMA ring 处理)
        //   非 doorbell 写仍走原路径 (mmio_regs_ + inject_q_)
        if (bar == 1 && offset == kBar1DoorbellOffset) {
            std::lock_guard<std::mutex> lock(callback_mu_);
            ++pcie_ep_doorbell_count_;

            // P0 unblock Task 6: 转发到 SdmaEngineTLM::mmio_write (1.3a 已 ship)
            if (sdma_engine_ != nullptr) {
                std::vector<uint8_t> reg_data;
                {
                    std::lock_guard<std::mutex> lock(inject_mu_);
                    auto it = mmio_regs_.find(std::make_pair(bar, offset));
                    if (it != mmio_regs_.end()) {
                        reg_data = it->second;
                    }
                }
                uint64_t doorbell_wptr = 0;
                if (reg_data.size() >= 4) {
                    doorbell_wptr = *reinterpret_cast<const uint32_t*>(reg_data.data());
                } else if (reg_data.size() >= 8) {
                    doorbell_wptr = *reinterpret_cast<const uint64_t*>(reg_data.data());
                }
                // Change B (Gap J): sdma_engine_->mmio_write() 直调 → DoorbellBundle (DoorbellBus)
                //   hub 存在 → 经 hub 记录 (wire 层) + SDMA doorbell 处理器同步 consume
                //   (既有同步契约)
                auto db_tx =
                    bundles::DoorbellBundle::make_doorbell(static_cast<uint32_t>(doorbell_wptr), 0);
                if (lwc_hub_ != nullptr) {
                    lwc_hub_->doorbell_write(db_tx);
                }
                sdma_engine_->handle_doorbell_transaction(db_tx);
            }
        }

        return 0; // async, no wait (保持异步语义)
    }

    int DGpuBoard::pcie_config_read(uint16_t offset, uint8_t width, uint32_t* val) {
        (void)width;
        if (!val)
            return -EINVAL;
        if (!soc_)
            return -ENOSYS;
        auto* ep = pcie_ep();
        if (!ep || !ep->has_config_space())
            return -ENOSYS;
        *val = ep->config_space().read(offset);
        return 0;
    }

    int DGpuBoard::pcie_config_write(uint16_t offset, uint8_t width, uint32_t val) {
        (void)width;
        if (!soc_)
            return -ENOSYS;
        auto* ep = pcie_ep();
        if (!ep || !ep->has_config_space())
            return -ENOSYS;
        ep->config_space().write(offset, val);
        return 0;
    }

    bool DGpuBoard::is_mmio_gated() const {
        if (!soc_)
            return false;
        auto* ep = pcie_ep();
        return ep && ep->mmio_gated();
    }

    // ── backdoor ABI(per design §2.5 #5 + ADR-SOC-07 Q3) ──

    int DGpuBoard::backdoor_read(uint64_t vram_offset, void* buf, size_t len) {
        if (last_exception_) {
            std::rethrow_exception(last_exception_); // 异常传递
        }
        if (display_routing_enabled_ && soc_) {
            if (auto* ep = pcie_ep()) {
                if (ep->has_display_device()) {
                    return ep->display_device().backdoor_read(vram_offset, buf, len);
                }
            }
        }
        if (memory_routing_enabled_ && soc_) {
            if (auto* ep = pcie_ep()) {
                if (ep->has_memory_device()) {
                    return ep->memory_device().memory_read(vram_offset, buf, len);
                }
            }
        }
        // null buf 无条件拒绝(未初始化 board 也返 -EINVAL, 避免 memcpy 到 nullptr)
        if (buf == nullptr) {
            return -EINVAL;
        }
        // Phase A2: framebuffer_ 优先直读 (per spec/framebuffer-single-backing + design D9)
        // v1.0 单写者契约: 测试内 board 静止时合法
        if (framebuffer_ptr_ && framebuffer_size_ > 0) {
            if (vram_offset >= framebuffer_size_ || len > framebuffer_size_ - vram_offset) {
                return -EINVAL;
            }
            std::memcpy(buf, framebuffer_ptr_ + vram_offset, len);
            return 0;
        }
        // Bounds check仅当 device_info_ 已初始化时生效(bar_sizes[1] > 0);
        // 未初始化的 board(直接构造未调 load_soc_config)走 sync 路径。
        if (device_info_.bar_sizes[1] > 0 &&
            (len == 0 || vram_offset >= device_info_.bar_sizes[1] ||
             len > device_info_.bar_sizes[1] - vram_offset)) {
            return -EINVAL;
        }
        // 同步从 vram_segments_ 读(SOC deferred,shell 本地处理,不依赖 sim_thread drain)
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            auto it = vram_segments_.find(vram_offset);
            if (it == vram_segments_.end()) {
                return -ENOENT; // miss → -ENOENT, 不再伪装成功返 len
            }
            if (it->second.size() != len) {
                return -EINVAL;
            }
            std::memcpy(buf, it->second.data(), len);
        }
        return 0;
    }

    int DGpuBoard::backdoor_write(uint64_t vram_offset, const void* buf, size_t len) {
        if (last_exception_) {
            std::rethrow_exception(last_exception_); // 异常传递
        }
        if (display_routing_enabled_ && soc_) {
            if (auto* ep = pcie_ep()) {
                if (ep->has_display_device()) {
                    return ep->display_device().backdoor_write(vram_offset, buf, len);
                }
            }
        }
        if (memory_routing_enabled_ && soc_) {
            if (auto* ep = pcie_ep()) {
                if (ep->has_memory_device()) {
                    return ep->memory_device().memory_write(vram_offset, buf, len);
                }
            }
        }
        // null buf 无条件拒绝
        if (buf == nullptr) {
            return -EINVAL;
        }
        // Phase A2: framebuffer_ 优先直写
        if (framebuffer_ptr_ && framebuffer_size_ > 0) {
            if (vram_offset >= framebuffer_size_ || len > framebuffer_size_ - vram_offset) {
                return -EINVAL;
            }
            std::memcpy(framebuffer_ptr_ + vram_offset, buf, len);
            return 0;
        }
        // Bounds check仅当 device_info_ 已初始化时生效(bar_sizes[1] > 0)
        if (device_info_.bar_sizes[1] > 0 &&
            (len == 0 || vram_offset >= device_info_.bar_sizes[1] ||
             len > device_info_.bar_sizes[1] - vram_offset)) {
            return -EINVAL;
        }
        // 同步存储数据到 VRAM map(SOC deferred,shell 本地存储)
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            vram_segments_[vram_offset] = std::vector<uint8_t>(
                static_cast<const uint8_t*>(buf), static_cast<const uint8_t*>(buf) + len);
        }
        PendingReq req;
        req.bar = 1;
        req.offset = vram_offset;
        req.data.assign(static_cast<const uint8_t*>(buf), static_cast<const uint8_t*>(buf) + len);
        req.is_backdoor = true;
        req.is_backdoor_read = false; // write
        req.trans_id = next_trans_id_++;
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            inject_q_.push_back(std::move(req));
        }
        return 0; // async
    }

    // Phase A2/B1: 把 framebuffer_ 注入到 SOC 内的 memory/sdma/gmmu 实例 (per
    // spec/sdma-gmmu-translate-injection) v1.0 SOC 内缺 memory/sdma/gmmu 实例时 DPRINTF 警告 (per
    // D13 防静默断链)
    void DGpuBoard::bind_memory_backings() {
        if (!soc_)
            return;
        if (framebuffer_ptr_ == nullptr || framebuffer_size_ == 0)
            return;

        // Phase 3 T4.2 (N12): 条件注入 pcie_memory (minimal_v1 路径) vs legacy memory (MemoryTLM)
        if (auto* pcie_mem = dynamic_cast<tlm::gpu::PcieMemoryDevice*>(
                soc_->getInternalInstance("pcie_memory"))) {
            // v1.4 B7: 单一 VRAM backing 注入 PcieMemoryDevice (board 派生 vram_size_)
            pcie_mem->set_backing_view(framebuffer_ptr_, framebuffer_size_);
            // T1.2 (N12): EP 注入 pcie_memory 引用 (BAR2 fast-path 依赖 has_memory_device)
            if (auto* ep = pcie_ep()) {
                ep->set_memory_device(pcie_mem);
            }
        } else if (auto* mem = dynamic_cast<MemoryTLM*>(soc_->getInternalInstance("memory"))) {
            mem->set_backing_view(framebuffer_ptr_, framebuffer_size_);
        } else {
            DPRINTF(MODULE,
                    "[DGpuBoard] WARN: SOC 缺 'pcie_memory'/'memory' 实例, backing 注入跳过\n");
        }

        // Change C T6: GMMU 先解析 (SDMA translate_target 装配依赖 gmmu_)
        if ((gmmu_ = dynamic_cast<GmmuTLM*>(soc_->getInternalInstance("gmmu"))) != nullptr) {
            gmmu_->set_mem_view(framebuffer_ptr_, framebuffer_size_);
        } else {
            DPRINTF(MODULE, "[DGpuBoard] WARN: SOC 缺 'gmmu' 实例, GMMU 注入跳过\n");
        }

        if (auto* sdma = dynamic_cast<SdmaEngineTLM*>(soc_->getInternalInstance("sdma"))) {
            sdma->set_vram_backdoor(framebuffer_ptr_, framebuffer_size_);
            // Change C T6 (Gap G1): 删旧 lambda callback, 改 programmatic bridge 直连 GMMU
            // (per §0.1 原则 3.1 "无 callback 注入"; SDMA translate 走
            // translate_target_->translate())
            sdma->set_translate_target(gmmu_);
            set_sdma_engine(sdma);
        } else {
            DPRINTF(MODULE, "[DGpuBoard] WARN: SOC 缺 'sdma' 实例, sdma 注入跳过\n");
        }

        // T23C (Phase C 2026-10-07): 注入 vram_ctrl (单一 VRAM 真源; 现行依据: docs/pcie/driver-visible-minimal-soc.md §3.1)
        // VramControllerTLM 继承 MemoryTLM, set_backing_view 是 v2.2 backing-store
        // API 公有方法 (memory_tlm.hh:115), MUST NOT 1 lock: VramControllerTLM
        // 类不动 (per ADR-DGPU-11 决策 4), 仅调继承的 set_backing_view 注入
        // framebuffer_view (与 pcie_memory 共享 vram_storage_)。
        VramControllerTLM* vram_ctrl_seen = nullptr;
        if (auto* vram_ctrl =
                dynamic_cast<VramControllerTLM*>(soc_->getInternalInstance("vram_ctrl"))) {
            vram_ctrl->set_backing_view(framebuffer_ptr_, framebuffer_size_);
            // Change A T6 (cpptlm-vram-controller-functional-integration): functional-mode 装配
            // per ADR-DGPU-11 H2 互斥 — 仅 functional (simulation_mode != "timing") 时:
            //   1. vram_ctrl mode = FunctionalZeroDelay
            //   2. PcieMemoryDevice 注入 vram_controller_ (port0 SDMA 委托)
            // timing 配置保持默认 TimingCycleApproximate + 不 wire pcie_memory → 100% 零回归
            const bool is_functional =
                !(cfg_.contains("simulation_mode") && cfg_["simulation_mode"] == "timing");
            if (is_functional) {
                vram_ctrl->set_mode(tlm::vram::VramControllerMode::FunctionalZeroDelay);
                if (auto* pcie_mem = dynamic_cast<tlm::gpu::PcieMemoryDevice*>(
                        soc_->getInternalInstance("pcie_memory"))) {
                    pcie_mem->set_vram_controller(vram_ctrl);
                }
            }
            vram_ctrl_seen = vram_ctrl;
            // Change C T4 (Gap I): GMMU dedicated memory client → VramControllerTLM functional port
            // programmatic bridge (per design.md §"JSON 修订": GMMU 不走 JSON ChStream connection —
            // GMMU req_out_ 是 PcieTlpBundle, VramControllerTLM 端口是 CacheReqBundle, 类型不兼容;
            // 走 set_vram_target 先例, 仿 fabric↔vram 装配模式). GMMU PTE fetch 直连
            // VramController, 不经 PcieMemoryDevice port 1 / 不经 mesh SocInternalNoc (per NVIDIA
            // H100 GMMU 模式). 仅 functional: timing-mode 保持 mem_view_ → translate_timing TLB
            // path (H-C6)。
            if (is_functional && gmmu_) {
                gmmu_->set_vram_target(vram_ctrl);
                DPRINTF(MODULE,
                        "[DGpuBoard] Change C: gmmu -> vram_ctrl dedicated client wired (Gap I)\n");
            }
            DPRINTF(
                MODULE,
                "[DGpuBoard] T23C+A: vram_ctrl backing injected + mode=%s (ptr=%p, size=%llu)\n",
                vram_ctrl->mode() == tlm::vram::VramControllerMode::FunctionalZeroDelay
                    ? "FunctionalZeroDelay"
                    : "TimingCycleApproximate",
                static_cast<void*>(framebuffer_ptr_),
                static_cast<unsigned long long>(framebuffer_size_));
        } else {
            DPRINTF(MODULE, "[DGpuBoard] T23C: SOC 缺 'vram_ctrl' 实例, backing 注入跳过\n");
        }

        // A.5 (cpptlm-driver-visible-minimal-soc 2026-10-08): programmatic bridge
        // fabric <-> vram_ctrl (per AD-4 + Phase 8 HB/RC tick-forwarding precedent +
        // cpptlm-p2-integration-unblock D7). Momus 修订: 用 soc_->getInternalInstance(name)
        // 而非 modules_by_name(name); 模块名 "fabric" 而非 "gpu_internal_fabric"
        // (per configs/dgpu_soc_v2_realip_p2.json:22); VramControllerTLM 在全局命名空间.
        // 双向桥接 (set_vram_target + set_fabric_source) 保证两端都持有对方指针,
        // 与 Change A 编译期契约 BUNDLE_FIELD_WIDTH 互不依赖运行时验证.
        if (auto* fabric = dynamic_cast<tlm::cluster::GpuInternalFabric*>(
                soc_->getInternalInstance("fabric"))) {
            if (vram_ctrl_seen != nullptr) {
                fabric->set_vram_target(vram_ctrl_seen);
                vram_ctrl_seen->set_fabric_source(fabric);
                DPRINTF(MODULE,
                        "[DGpuBoard] A.5: fabric <-> vram_ctrl programmatic bridge wired\n");
            } else {
                DPRINTF(MODULE, "[DGpuBoard] A.5: fabric 存在但 vram_ctrl 缺, 单向 set 跳过\n");
            }
        } else {
            DPRINTF(MODULE, "[DGpuBoard] A.5: SOC 缺 'fabric' 实例, programmatic bridge 跳过\n");
        }

        // cpptlm-dgpu-soc-internal-noc-minimal (2026-10-08): SoC 内部 NoC
        // 4 target 桥接 (PcieControllerIP / SdmaEngineTLM / GmmuTLM / VramControllerTLM)
        // 通过 soc_noc->set_*_target() 装配, 与 fabric↔vram 桥接并列.
        // 路由逻辑在 SocInternalNoc::route_flit() 按 flit.dst_node 路由.
        // 注: 4 target 若未 inject (nullptr), set_target 跳过 — graceful degradation.
        if (auto* soc_noc =
                dynamic_cast<tlm::cluster::SocInternalNoc*>(soc_->getInternalInstance("soc_noc"))) {
            soc_noc_ = soc_noc; // Change C T4: 缓存供 E2E 观测 (Gap G2)
            if (controller_ip_)
                soc_noc->set_pcie_target(controller_ip_);
            if (sdma_engine_)
                soc_noc->set_sdma_target(sdma_engine_);
            if (gmmu_)
                soc_noc->set_gmmu_target(gmmu_);
            if (vram_ctrl_seen)
                soc_noc->set_vram_target(vram_ctrl_seen);
            DPRINTF(MODULE, "[DGpuBoard] soc-internal-noc: 4-target programmatic bridge wired\n");
        } else {
            DPRINTF(MODULE, "[DGpuBoard] soc-internal-noc: SOC 缺 'soc_noc' 实例, 桥接跳过\n");
        }

        // Change B (cpptlm-lwc-bus-hub-mvp): LWC Bus Hub 装配 (per design §4)
        //   lwc_hub_ 从 soc_ 解析 + 注册 GMMU cr target + SDMA doorbell target
        //   (per v1.0.1 B-B2 修订: hub 同步路由, DGpuBoard::mmio_* host 线程直调)
        if (auto* lwc_hub =
                dynamic_cast<tlm::lwc::LwcBusHub*>(soc_->getInternalInstance("lwc_hub"))) {
            lwc_hub_ = lwc_hub;
            if (gmmu_) {
                lwc_hub->register_cr_target("gmmu", &gmmu_->cr_in());
                DPRINTF(MODULE, "[DGpuBoard] LWC: cr target 'gmmu' registered\n");
            }
            if (sdma_engine_) {
                lwc_hub->register_doorbell_target("sdma", &sdma_engine_->doorbell_in());
                DPRINTF(MODULE, "[DGpuBoard] LWC: doorbell target 'sdma' registered\n");
            }
        } else {
            DPRINTF(MODULE, "[DGpuBoard] LWC: SOC 缺 'lwc_hub' 实例, mmio CR-Bus 路径 fallback\n");
        }
    }

    // ── D3a-2: display FB backing 注入 (镜像 bind_memory_backings; owner/injected 两级) ──
    // owner 端: display_fb_storage_ 分配 (default-init, lazy commit)
    // injected 端: soc_->display_device().set_backing_view() + ep->set_display_device()
    // PcieDisplayDevice 由 DGpuSoc 直接持有 value 对象 (方案 B, design.md §3.3),
    // 非 SimObject 无法经 getInternalInstance 查找, 故走 soc_->display_device() accessor。
    //
    // P1.1 修复: 分配 guard 仅包裹 make_unique, 注入路径每次 init 都执行
    // (shutdown→load_soc_config→init cycle 后 soc_ 重建, 新 display_device
    //  value 对象 backing_view_=nullptr, 需重新注入)
    void DGpuBoard::bind_display_backings() {
        if (!soc_)
            return;

        auto derived_size = display_fb_size();
        if (derived_size == 0) {
            DPRINTF(MODULE, "[DGpuBoard] D3a-2: display_fb_size=0, skip backing allocation\n");
            return;
        }

        if (!display_fb_storage_) {
            display_fb_storage_ = std::make_unique<uint8_t[]>(derived_size);
            DPRINTF(MODULE, "[DGpuBoard] D3a-2: display FB backing allocated (%llu bytes)\n",
                    (unsigned long long)derived_size);
        }

        // 经 soc 内 PcieDisplayDevice value 对象注入 backing (方案 B, 每次 init 重新注入)
        auto& display_dev = soc_->display_device();
        display_dev.set_backing_view(display_fb_storage_.get(), derived_size);

        // EP 注册 display device (对称 set_memory_device, 每次 init 重新注册)
        if (auto* ep = pcie_ep()) {
            ep->set_display_device(&display_dev);
        }
    }

    // ── T-W3-3: msix_* + lookup_register wrappers ──

    int DGpuBoard::msix_init(uint32_t table_size, uint32_t mask) {
        if (table_size > 2048)
            return -EINVAL; // PCI-SIG MSI-X 11-bit cap
        if (!soc_)
            return -ENOSYS; // SOC not instantiated
        auto* ep = pcie_ep();
        if (!ep)
            return -ENOSYS;
        coalesce_force_flush();
        if (!ep->msix().resize(static_cast<uint16_t>(table_size)))
            return -EINVAL;
        ep->msix().init();
        for (uint32_t v = 0; v < table_size && v < ep->msix().num_vectors(); ++v) {
            if (mask & (1u << v)) {
                ep->msix().set_mask(static_cast<uint16_t>(v), true);
            }
        }
        ep->sync_msix_cap_table_size(static_cast<uint16_t>(table_size));
        return 0;
    }

    int DGpuBoard::msix_update_pending(uint32_t vector) {
        if (!soc_)
            return -ENOSYS;
        auto* ep = pcie_ep();
        if (!ep)
            return -ENOSYS;
        if (ep->msix().update_pending(static_cast<uint16_t>(vector))) {
            if (ep->msix().did_deliver_last_update()) {
                if (msix_coalesce_enabled_.load()) {
                    coalesce_arm_or_drain(vector);
                } else {
                    trigger_irq_async(vector);
                }
            }
            return 0;
        }
        return -EINVAL;
    }

    int DGpuBoard::msix_clear_pending(uint32_t vector) {
        if (!soc_)
            return -ENOSYS;
        auto* ep = pcie_ep();
        if (!ep)
            return -ENOSYS;
        return ep->msix().clear_pending(static_cast<uint16_t>(vector)) ? 0 : -EINVAL;
    }

    int DGpuBoard::lookup_register(uint32_t offset, uint32_t* value) {
        if (!value)
            return -EINVAL;
        if ((offset & 0x3) != 0)
            return -EINVAL; // 4-byte align
        if (offset >= 65536)
            return -EINVAL; // BAR0 only
        if (!soc_)
            return -ENOSYS;
        auto* ep = pcie_ep();
        if (!ep)
            return -ENOSYS;
        const auto* entry = ep->bar_router().lookup(offset);
        if (!entry)
            return -ENOSYS;
        *value = entry->value;
        return 0;
    }

    const PcieBarRouter::RegisterEntry* DGpuBoard::lookup_register_entry(uint32_t offset) {
        if ((offset & 0x3) != 0)
            return nullptr;
        if (offset >= 65536)
            return nullptr;
        if (!soc_)
            return nullptr;
        auto* ep = pcie_ep();
        if (!ep)
            return nullptr;
        return ep->bar_router().lookup(offset);
    }

    void DGpuBoard::tick() {
        // Phase 4 T5 (per design.md §6.2 + TInv-3): timing-mode 集中推进 cycle
        //   board 统一 ++current_cycle_ + 广播 advance_cycle() 到 cycle_advance_modules_
        if (simulation_mode_ == SimulationMode::Timing) {
            ++current_cycle_;
            for (auto* mod : cycle_advance_modules_) {
                mod->advance_cycle();
            }
        }
        if (soc_)
            soc_->tick();        // 转发到 SimModule 递归 tick
        drain_injection_queue(); // drain pending backdoor/mmio requests
    }

    // ── Phase 4 T5: timing-mode init 分支 (per design.md §6.2) ──
    void DGpuBoard::init_timing_mode() {
        // Metis bg_03094fec: defensive clear — prevent stale-pointer accumulation on re-init.
        cycle_advance_modules_.clear();

        // 1. 找 internal modules (memory / vram_ctrl / sdma / gmmu; 均非必全)
        auto* mem = dynamic_cast<MemoryTLM*>(soc_->getInternalInstance("memory"));
        auto* vram = dynamic_cast<VramControllerTLM*>(soc_->getInternalInstance("vram_ctrl"));
        auto* sdma = dynamic_cast<SdmaEngineTLM*>(soc_->getInternalInstance("sdma"));
        auto* gmmu = dynamic_cast<GmmuTLM*>(soc_->getInternalInstance("gmmu"));

        // 2. MemoryTLM 或 VramControllerTLM 二选一 (per H2 互斥实例化)
        if ((!mem && !vram) || !sdma) {
            throw std::runtime_error(
                "timing-mode requires (MemoryTLM or VramControllerTLM) + SdmaEngineTLM");
        }

        // 3. 注入时序参数 (从 JSON 读; 无参数字段则跳过)
        const auto& soc_cfg = cfg_["modules"][0];
        const auto& mods = soc_cfg.value("modules", json::array());
        for (const auto& m : mods) {
            const std::string& mname = m.value("name", "");
            const auto& params = m.value("params", json::object());
            if (mname == "memory" && mem) {
                mem->set_timing_params(params.value("read_latency_hit_cycles", 100),
                                       params.value("read_latency_miss_cycles", 200),
                                       params.value("write_latency_cycles", 120),
                                       params.value("use_zero_delay_for_test", false));
            } else if (mname == "vram_ctrl" && vram) {
                vram->set_timing_params(params.value("read_latency_hit_cycles", 100),
                                        params.value("read_latency_miss_cycles", 200),
                                        params.value("write_latency_cycles", 120),
                                        params.value("use_zero_delay_for_test", false));
                vram->set_vram_params(params.value("row_hit_cycles", 30),
                                      params.value("row_miss_cycles", 80),
                                      params.value("bandwidth_gbps", 32));
            } else if (mname == "gmmu" && gmmu) {
                gmmu->set_timing_params(params.value("tlb_miss_latency_cycles", 50));
                gmmu->set_tlb_size(params.value("tlb_size", 32));
            }
        }

        // 4. SDMA cycle accounting (v0.2 简化: 注入 timing translate cb + enable flag)
        if (sdma) {
            // timing wrapper: 单次调 gmmu->translate_timing 记录 latency (per design §4.2)
            if (gmmu) {
                sdma->set_translate_timing_cb(
                    [gmmu](uint64_t iova, uint32_t size, uint64_t& phys, uint64_t& lat) {
                        return gmmu->translate_timing(iova, size, phys, lat);
                    });
            }
            sdma->set_cycle_accounting_enabled(true);
        }

        // 5. cycle advance 目标: [memory, vram_ctrl] (剔除 gmmu per M14, sdma per R10)
        if (mem)
            cycle_advance_modules_.push_back(mem);
        if (vram)
            cycle_advance_modules_.push_back(vram);
    }

    // ── 线程模型 #10 destroy 顺序(严格) ──

    void DGpuBoard::destroy() {
        // Step 1: stop_=true
        stop_.store(true);

        // Step 2: 推 poison pill 唤醒 sim 线程
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            PendingReq poison;
            poison.trans_id = UINT64_MAX; // 标记为 poison
            inject_q_.push_back(std::move(poison));
        }

        // Step 3: join sim 线程
        if (sim_thread_.joinable()) {
            sim_thread_.join();
        }

        // Step 3.5 (C3): stop + notify + join 合并 timer 线程 — 必须在析构任一成员之前,
        // 保证 joinable 线程不泄漏、也不在已析构 board 上运行 (确定性析构 per §2.5 #10:
        // stop_ → poison → join → destruct; 此处 stop 顺序: stop_ → cv notify → join)
        //
        // ⚠️ **必须持 `coalesce_mu_` 再置位**（与 `coalesce_arm_or_drain` /
        //    `set_msix_coalesce_timeout` / `coalesce_force_flush` 的既有纪律一致）:
        //    否则存在**丢唤醒窗口** —— timer 线程可能已判谓词为假、尚未注册等待,
        //    本次 `notify_all()` 无人接收 ⇒ 线程永不被唤醒 ⇒ 下面的 `join()` 永久阻塞。
        //    （实证: 修复前 `[msix]` 用例 ~3% 挂死；根因与本仓任何其它改动无关。）
        {
            std::lock_guard<std::mutex> lock(coalesce_mu_);
            coalesce_stop_.store(true);
        }
        coalesce_cv_.notify_all();
        if (coalesce_timer_.joinable()) {
            coalesce_timer_.join();
        }

        // Step 4: 析构 SOC
        soc_.reset();

        // AD-B4 / Metis bg_03094fec: clear non-owning ptrs (防 mmio_read/write UAF).
        controller_ip_ = nullptr;
        gmmu_ = nullptr;
        sdma_engine_ = nullptr;
        lwc_hub_ = nullptr;
        cycle_advance_modules_.clear();

        // Step 5: 析构 EventQueue
        eq_.reset();
    }

    // ── sim_loop(sim 线程主循环) ──

    void DGpuBoard::sim_loop() {
        // 异常经 exception_ptr 跨线程
        try {
            while (!stop_.load()) {
                // idle 检测用 SQ/CQ 计数器,不是 event_queue.empty()
                eq_->run(quantum_cycles_); // per design §2.5 TickEvent 自续
                drain_injection_queue();   // quantum 边界处理 host→sim 注入
            }
        } catch (...) {
            // sim 线程静默吞异常 = 卡死无诊断。必须捕获并存 exception_ptr
            last_exception_ = std::current_exception();
        }
    }

    // ── drain_injection_queue(quantum 边界服务) ──

    void DGpuBoard::drain_injection_queue() {
        std::deque<PendingReq> drained;
        {
            std::lock_guard<std::mutex> lock(inject_mu_);
            drained.swap(inject_q_);
        }
        for (auto& req : drained) {
            if (req.trans_id == UINT64_MAX) {
                // poison pill,跳过
                continue;
            }
            if (req.is_backdoor) {
                if (req.is_backdoor_read) {
                    // backdoor read: 从 vram_segments_ 取数据存入 last_backdoor_reads_
                    auto it = vram_segments_.find(req.offset);
                    if (it != vram_segments_.end() && it->second.size() == req.data.size()) {
                        std::lock_guard<std::mutex> lock(inject_mu_);
                        last_backdoor_reads_[req.trans_id] = it->second;
                        try {
                            req.resp.set_value(0);
                        } catch (const std::future_error&) {
                        }
                    } else {
                        // offset 未写入或长度不匹配
                        try {
                            req.resp.set_value(-EINVAL);
                        } // EINVAL
                        catch (const std::future_error&) {
                        }
                    }
                } else {
                    // backdoor write: 数据已在 backdoor_write 同步存储到 vram_segments_
                    try {
                        req.resp.set_value(0);
                    } catch (const std::future_error&) {
                    }
                }
            } else if (req.is_mmio_read) {
                // mmio read: 从 mmio_regs_ 取数据存入 pending_data_, 再 set_value
                auto key = std::make_pair(req.bar, req.offset);
                std::vector<uint8_t> payload;
                int32_t rc = 0;
                {
                    std::lock_guard<std::mutex> lock(inject_mu_);
                    auto it = mmio_regs_.find(key);
                    if (it != mmio_regs_.end()) {
                        if (it->second.size() == req.data.size()) {
                            payload = it->second;
                        } else {
                            rc = -EINVAL; // 长度不匹配
                        }
                    }
                    // full miss: rc=0, 未写寄存器按复位值 0 回填(保持既有 mmio_read 语义)
                    if (rc == 0 && payload.empty()) {
                        payload.assign(req.data.size(), 0);
                    }
                    if (rc == 0) {
                        pending_data_[req.trans_id] = std::move(payload);
                    }
                }
                try {
                    req.resp.set_value(rc);
                } catch (const std::future_error&) {
                    // 调用方已超时放弃(future 已销毁): 清理 pending_data_ 防泄漏
                    std::lock_guard<std::mutex> lock(inject_mu_);
                    pending_data_.erase(req.trans_id);
                }
            } else {
                // mmio write: 数据已在 mmio_write 同步存入 mmio_regs_, 无 future 等待
                // (默认构造 promise 无 shared state, 不 set_value)
            }
            // 清理 pending_resp_
            // 注: mmio_read 的 future 由调用方持锁清理,这里不需要重复 erase
        }
    }

    // ── 内部触发接口(供 SOC 组件调用) ──

    // Stage 1.3d: SDMA Fence → MSI-X vector 0 接线
    //   SdmaEngineTLM::process_fence_queue → board->sdma_fence_complete(fence_id)
    //   → DGpuBoard::msix_update_pending(kSdmaFenceVector=0) → trigger_irq_async(0) → UE intr_cb
    void DGpuBoard::sdma_fence_complete(uint64_t /*fence_id*/) {
        // 单点常量引用 (per Oracle R-D 修订); sdma_engine_tlm.hh 已 include
        msix_update_pending(::tlm::gpu::SdmaEngineTLM::kSdmaFenceVector);
    }

    void DGpuBoard::trigger_irq_async(uint32_t vector_id) {
        IrqCallback cb;
        {
            std::lock_guard<std::mutex> lock(callback_mu_);
            cb = irq_cb_;
        }
        if (cb) {
            // 异步执行:立即返回 sim 线程不被阻塞
            std::thread([cb, vector_id]() {
                try {
                    cb(vector_id);
                } catch (...) {
                    // host 端错误不应反向影响 sim 线程
                }
            }).detach();
        }
    }

    void DGpuBoard::trigger_dma_translate_async(uint64_t iova, size_t size) {
        DmaTranslateCallback cb;
        {
            std::lock_guard<std::mutex> lock(callback_mu_);
            cb = dma_translate_cb_;
        }
        if (cb) {
            std::thread([cb, iova, size]() {
                try {
                    cb(iova, size); // host 返回翻译地址(deferred)
                } catch (...) {
                }
            }).detach();
        }
    }

    void DGpuBoard::trigger_error_async(int err_code, const std::string& msg) {
        ErrorCallback cb;
        {
            std::lock_guard<std::mutex> lock(callback_mu_);
            cb = error_cb_;
        }
        if (cb) {
            std::thread([cb, err_code, msg]() {
                try {
                    cb(err_code, msg);
                } catch (...) {
                }
            }).detach();
        }
    }

    // ── T-P12-1: 测试 accessors ──

    uint64_t DGpuBoard::endpoint_bar_store_value(uint8_t bar, uint16_t bdf, uint64_t offset) const {
        auto* ep = pcie_ep();
        if (!ep)
            return 0;
        return ep->bar_store_value(bdf, bar, offset);
    }

} // namespace tlm::gpu