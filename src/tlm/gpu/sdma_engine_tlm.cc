// src/tlm/gpu/sdma_engine_tlm.cc
// SdmaEngineTLM 实现：5 端口 PCIe master 引擎（SDMA/copy engine）
// 作者 CppTLM Team / 日期 2026-08-26

#include "tlm_legacy/gpu/sdma_engine_tlm.hh"

// T-P11-2: 在 CppTLM header 之前 include, 避免 cpptlm::tlm namespace 干扰
// (modules_cluster.hh 的 using namespace cpptlm::tlm 导致 tlm::pcie 在
//  namespace cpptlm::pcie 内被解析为 cpptlm::tlm::pcie, 而非全局 ::tlm::pcie)
#include "tlm_legacy/pcie/pcie_requester_engine.hh"

#include "bundles/dma_bundles_tlm.hh"
#include "bundles/pcie_bundles_tlm.hh"
#include "tlm_legacy/gpu/completion_ring_mvp.hh"
#include "tlm_legacy/gpu/dgpu_board_shell.hh"
#include "tlm_legacy/gpu/gmmu_tlm.hh"
#include "tlm_legacy/gpu/gpu_mesh_noc_tlm.hh"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>
#include <thread>

namespace tlm::gpu {

    namespace {

        // 错误消息（per design.md §6）
        constexpr const char* ERR_MSG_TRANSLATE_FAULT = "SDMA: IOMMU translation fault";
        constexpr const char* ERR_MSG_SIZE_ZERO = "SDMA: descriptor size == 0";
        constexpr const char* ERR_MSG_VRAM_OOB = "SDMA: VRAM window out of range";
        constexpr const char* ERR_MSG_NO_TRANSLATE_CB = "SDMA: translate callback not registered";

        // Wire-format 编码辅助（per sdma_engine_tlm.hh "Wire-format 选择" 注释）：
        //   desc_in port  (KIND_DMA_DESC):
        //     kind       = KIND_DMA_DESC (7)
        //     bar_index  = 0
        //     offset[63:32] = host_iova 高 32 位
        //     offset[31:0]  = vram_offset 低 32 位
        //     size       = descriptor.size
        //     data[63:32] = descriptor.tag (32-bit, 居高位)
        //     data[31:0]  = descriptor.dir | (descriptor.tag >> 0? reuse)
        //     requester_id / trans_id = 0
        //
        //   done_out port (KIND_DMA_DONE):
        //     kind       = KIND_DMA_DONE (8)
        //     bar_index  = 0
        //     offset     = task_id
        //     size       = status (signed 32-bit reinterpret as uint32)
        //     data       = tag
        //     requester_id / trans_id = 0
        //
        // 详细编码见 to_pcie_tlp_descriptor / to_pcie_tlp_completion 实现。

    } // namespace

    // ============== Wire-format ↔ DmaDescriptor / CompletionBundle 转换 ==============

    bundles::PcieTlpBundle SdmaEngineTLM::to_pcie_tlp_descriptor(const DmaDescriptor& d) {
        bundles::PcieTlpBundle p;
        p.kind.write(KIND_DMA_DESC);
        p.bar_index.write(0);

        // 64-bit offset = (host_iova << 32) | (vram_offset & 0xFFFFFFFF)
        // 由于 ch_uint<64> 是 64-bit 单字段,我们在内部用 data 字段编码扩展信息
        // (per design.md §2: host_iova 是 64-bit 全字段, 无法塞进 32-bit 偏移)
        // → 重新设计: 把整个 DmaDescriptor 编码到 size + data + offset
        //   offset[63:32] = host_iova[63:32]
        //   offset[31:0]  = host_iova[31:0]  (用全 32 位, 但需要 64-bit)
        // 简化为: host_iova 整个放 data (64-bit), vram_offset 放 offset (64-bit)
        //   offset = vram_offset (64-bit, 截断)
        //   size   = (size 32-bit) | (dir 8-bit << 24)
        //   data   = host_iova (64-bit) | tag (高 32 位? 但 ch_uint<64> 是单字段)
        // → 实际 ch_uint<64>.read() 返回 uint64_t; 我们把整个 64-bit 数据塞进 uint64 字段
        p.offset.write(static_cast<uint64_t>(d.vram_offset));
        p.size.write(static_cast<uint32_t>(d.size) | (static_cast<uint32_t>(d.dir) << 24));
        p.data.write(d.host_iova);
        p.requester_id.write(0);
        p.trans_id.write(static_cast<uint32_t>(d.tag));
        return p;
    }

    DmaDescriptor SdmaEngineTLM::from_pcie_tlp_descriptor(const bundles::PcieTlpBundle& p) {
        DmaDescriptor d;
        const uint8_t k = p.kind.read();
        const uint64_t vram = p.offset.read();
        const uint32_t sz = p.size.read();
        const uint32_t dir_enc = (sz >> 24) & 0xFF;
        const uint64_t iova = p.data.read();
        const uint32_t tag = p.trans_id.read();
        d.dir = static_cast<DmaDescriptor::Dir>(dir_enc & 0xFF);
        d.host_iova = iova;
        d.vram_offset = vram;
        d.size = sz & 0x00FFFFFFu; // 低 24 位是 size, 高 8 位是 dir
        d.tag = tag;
        (void)k; // kind 在调方已校验为 KIND_DMA_DESC
        return d;
    }

    bundles::PcieTlpBundle
    SdmaEngineTLM::to_pcie_tlp_completion(const bundles::CompletionBundle& c) {
        bundles::PcieTlpBundle p;
        p.kind.write(KIND_DMA_DONE);
        p.bar_index.write(0);
        p.offset.write(static_cast<uint64_t>(c.task_id.read()));
        p.size.write(c.status.read());
        p.data.write(static_cast<uint64_t>(c.tag.read()));
        p.requester_id.write(0);
        p.trans_id.write(0);
        return p;
    }

    bundles::CompletionBundle
    SdmaEngineTLM::from_pcie_tlp_completion(const bundles::PcieTlpBundle& p) {
        bundles::CompletionBundle c;
        c.task_id.write(static_cast<uint32_t>(p.offset.read()));
        c.status.write(p.size.read());
        c.tag.write(static_cast<uint32_t>(p.data.read()));
        return c;
    }

    // ============== SdmaEngineTLM 实现 ==============

    SdmaEngineTLM::SdmaEngineTLM(const std::string& name, EventQueue* eq)
        : ChStreamModuleBase(name, eq) {
        inflight_.reserve(64);
    }

    SdmaEngineTLM::~SdmaEngineTLM() = default;

    void SdmaEngineTLM::init() {
        // 初始化 5 个端口
        for (unsigned i = 0; i < NUM_PORTS; i++) {
            req_in[i].reset();
            resp_out[i].reset();
        }
        inflight_.clear();
        completed_count_ = 0;
        error_count_ = 0;
        host_out_tx_count_ = 0; // Stage 1.3b
        fence_queue_.clear();   // Stage 1.3d
        // Stage 1.3a 接入: ring_mode_ 保留 (enable_ring_mode 调用后才启用); 但统计重置
        dropped_desc_in_count_ = 0;
        ring_consumed_count_ = 0;
        last_err_msg_.clear();
    }

    void SdmaEngineTLM::do_reset(const ResetConfig&) {
        for (unsigned i = 0; i < NUM_PORTS; i++) {
            req_in[i].reset();
            resp_out[i].reset();
        }
        inflight_.clear();
    }

    void SdmaEngineTLM::set_stream_adapter(cpptlm::StreamAdapterBase* a) {
        // 单端口回退（向后兼容）：仅处理 port 0
        adapters_[0] = a;
    }

    void SdmaEngineTLM::set_stream_adapter(cpptlm::StreamAdapterBase* adapters[]) {
        // 5 端口多端口注入（per design.md §2.5 Port index ordering lock）
        for (unsigned i = 0; i < NUM_PORTS; i++) {
            adapters_[i] = adapters[i];
        }
    }

    bool SdmaEngineTLM::all_ports_have_adapter() const {
        for (unsigned i = 0; i < NUM_PORTS; i++) {
            if (adapters_[i] == nullptr)
                return false;
        }
        return true;
    }

    void SdmaEngineTLM::on_config_loaded() {
        if (!get_config().is_object())
            return;

        // ── 声明即读取（`ADR-X.17` D-1）────────────────────────────────────
        // 三键都是**可选**（默认值 = 成员初值）⇒ `load_param_opt`（缺失即保持）。
        // 每个 setter 都是**真实消费点**：
        //   · `max_inflight` ⇒ `inflight_` 的准入上限（`submit` 的背压条件）
        //   · `translate_latency` ⇒ 地址翻译的周期数
        //   · `vram_size_bytes` ⇒ `is_vram_window_valid` 的越界判据
        std::uint32_t max_inflight = max_inflight_;
        if (load_param_opt("max_inflight", max_inflight)) {
            set_max_inflight(max_inflight);
        }
        std::uint32_t translate_latency = translate_latency_;
        if (load_param_opt("translate_latency", translate_latency)) {
            set_translate_latency(translate_latency);
        }
        std::uint64_t vram_size = vram_size_bytes_;
        if (load_param_opt("vram_size_bytes", vram_size)) {
            set_vram_size_bytes(vram_size);
        }
    }

    bool SdmaEngineTLM::is_vram_window_valid(uint64_t vram_offset, uint32_t size) const {
        // 防御性 size==0 检查（per design.md §6 + spec.md Scenario "Invalid descriptor rejected"）
        if (size == 0)
            return false;
        // 越界检查：vram_offset + size 不能超过 VRAM 大小
        // 32-bit size + 64-bit offset 加法 → 检查 overflow
        if (vram_offset >= vram_size_bytes_)
            return false;
        const uint64_t end = vram_offset + static_cast<uint64_t>(size);
        if (end < vram_offset) // overflow
            return false;
        if (end > vram_size_bytes_)
            return false;
        return true;
    }

    int SdmaEngineTLM::process_h2d(const DmaDescriptor& d, bundles::CompletionBundle& done) {
        // H2D: host → VRAM (per design.md §4)
        //   1. 检查 size > 0
        //   2. 检查 VRAM 范围
        //   3. 调用 translate_cb (iova → phys)
        //   4. 失败 → RequesterCompleterAbort (errno = -EIO)
        //   5. 成功 → emit host_out MEM_READ + mem_out MEM_WRITE
        //   6. emit done

        // size 检查（防御性，与 is_vram_window_valid 重复但更明确）
        if (d.size == 0) {
            done.status.write(static_cast<uint32_t>(-EINVAL));
            return -EINVAL;
        }

        // VRAM 范围检查（per spec.md Scenario "Invalid descriptor rejected"）
        if (!is_vram_window_valid(d.vram_offset, d.size)) {
            done.status.write(static_cast<uint32_t>(-EINVAL));
            return -EINVAL;
        }

        // translate callback 检查（per spec.md Scenario "IOMMU translation fault"）
        // Phase 4 T3: timing-mode 可仅注入 translate_timing_cb_ (无 translate_cb_)
        // Change C G1: functional 可仅注入 translate_target_ (GmmuTLM 直连, 无 lambda)
        if (!translate_cb_ && !translate_timing_cb_ && !translate_target_) {
            // 未注册 callback → 模拟 fault
            done.status.write(static_cast<uint32_t>(-EIO));
            return -EIO;
        }

        // 调用 translate callback
        // Phase 4 T3 (v0.2): cycle accounting 包装层 — 优先使用 translate_timing_cb_
        // (由 DGpuBoard::init_timing_mode 注入), 单次调 gmmu->translate_timing 记录 latency,
        // 避免二次调 translate() 导致 TLB hit 误读 (per design §4.2)
        // Change C G1: functional 优先 translate_target_ (GmmuTLM 直连, Gap G1 无 lambda 注入)
        uint64_t phys = 0;
        int rc = 0;
        if (cycle_accounting_enabled_ && translate_timing_cb_) {
            uint64_t lat = 0;
            rc = translate_timing_cb_(d.host_iova, d.size, phys, lat);
            last_tlb_latency_ = lat; // 记录供 fence cycle 计算 (H2D 路径)
            // functional 兼容: 无 translate_timing_cb_ 时回退 translate_target_/translate_cb_
        } else if (translate_target_) {
            rc = translate_target_->translate(d.host_iova, d.size, phys);
        } else if (translate_cb_) {
            rc = translate_cb_(d.host_iova, d.size, phys);
        } else {
            rc = -EIO; // 未注册 callback → fault
        }
        if (rc == -EAGAIN) {
            // Phase 3 T3.1 (N3): 异步 GMMU translate pending — 保留 inflight_,
            // 由 retry_inflight() 下 tick 重试 (保 in-order)。不 emit done。
            return -EAGAIN;
        }
        if (rc != 0) {
            done.status.write(static_cast<uint32_t>(-EIO)); // RequesterCompleterAbort
            // T3 (v0.2): translate 失败 → fence err + lat 丢弃 (不记录 cycle)
            last_tlb_latency_ = 0;
            return -EIO;
        }

        // ── Phase 4 T3 (v0.2 简化): cycle accounting (仅 H2D 路径) ──
        // per design §4.2 + TInv-3: SDMA 不自增 cycle;
        //   last_descriptor_complete_cycle_ = 当前仿真 cycle + TLB latency + 描述符处理固定开销
        //   (4 cyc = desc decode + translate + memcpy + done emit pipeline)
        //   board 可经 sdma_fence_complete 覆盖 (= board.current_cycle_, T5 注入)
        if (cycle_accounting_enabled_) {
            constexpr uint64_t kDescriptorBaseCycles = 4;
            // ⚠️ `translate_latency_` = **SDMA 自身的固定翻译开销**（cycles），
            //    叠加在 GMMU 的 TLB 延迟之上（两者独立：前者是 SDMA 侧常量开销，
            //    后者由 callback 按 TLB 命中/未命中给出）。
            //    ⛔ 此前该成员**只有写、没有读** ⇒ 该配置键零效果
            //    （verifier 验收 finding F2）⇒ 本行是它的**唯一消费点**。
            last_descriptor_complete_cycle_ =
                getCurrentCycle() + last_tlb_latency_ + translate_latency_ + kDescriptorBaseCycles;
            last_tlb_latency_ = 0; // 单次消费 (避免重复累加)
        }

        // 数据搬运（per spec.md R3-S1 "VRAM write visibility"）
        //   仅当 host_backdoor + vram_backdoor 都已注入且范围合法时执行。
        //   这是测试 + MVP 数据路径；生产环境由 Board backdoor ABI 替代。
        if (host_backdoor_ && vram_backdoor_) {
            const uint64_t src_end = phys + static_cast<uint64_t>(d.size);
            const uint64_t dst_end = d.vram_offset + static_cast<uint64_t>(d.size);
            if (src_end > phys && src_end <= host_backdoor_size_ && dst_end > d.vram_offset &&
                dst_end <= vram_backdoor_size_) {
                std::memcpy(static_cast<uint8_t*>(vram_backdoor_) + d.vram_offset,
                            static_cast<uint8_t*>(host_backdoor_) + phys, d.size);
            }
            // 越界时不抛错（MVP 容忍：仍 emit TLP，让测试看到 TLP emitted 但数据可能不全）
        }

        // 成功路径：emit host_out MEM_READ TLP
        // (per design.md §4 + ADR-SOC-07 Status Update Q3: descriptor-only TLP, bulk data via
        // backdoor)
        bundles::PcieTlpBundle host_tlp;
        host_tlp.kind.write(bundles::PcieTlpBundle::MEM_READ);
        host_tlp.bar_index.write(0);
        host_tlp.offset.write(phys); // 经 translate 后的 PA
        host_tlp.size.write(d.size);
        host_tlp.data.write(0); // descriptor-only, bulk data via backdoor
        host_tlp.requester_id.write(0);
        host_tlp.trans_id.write(static_cast<uint32_t>(d.tag));
        resp_out[PORT_HOST_OUT].write(host_tlp);
        host_out_tx_count_++; // Stage 1.3b: host_out emit 计数

        // 同步 emit mem_out MEM_WRITE TLP (数据写入 VRAM)
        bundles::PcieTlpBundle mem_tlp;
        mem_tlp.kind.write(bundles::PcieTlpBundle::MEM_WRITE);
        mem_tlp.bar_index.write(1); // BAR1 = VRAM aperture (per pcie_bundles_tlm.hh doc)
        mem_tlp.offset.write(d.vram_offset);
        mem_tlp.size.write(d.size);
        mem_tlp.data.write(0);
        mem_tlp.requester_id.write(0);
        mem_tlp.trans_id.write(static_cast<uint32_t>(d.tag));
        resp_out[PORT_MEM_OUT].write(mem_tlp);

        done.status.write(0); // success
        return 0;
    }

    int SdmaEngineTLM::process_d2h(const DmaDescriptor& d, bundles::CompletionBundle& done) {
        // D2H: VRAM → host (per design.md §4)
        //   1. 检查 size > 0
        //   2. 检查 VRAM 范围
        //   3. emit mem_in MEM_READ (触发下游 VRAM 读响应)
        //   4. emit host_out MEM_WRITE (upstream 写)
        //   5. emit done

        if (d.size == 0) {
            done.status.write(static_cast<uint32_t>(-EINVAL));
            return -EINVAL;
        }

        if (!is_vram_window_valid(d.vram_offset, d.size)) {
            done.status.write(static_cast<uint32_t>(-EINVAL));
            return -EINVAL;
        }

        if (!translate_cb_ && !translate_target_) {
            done.status.write(static_cast<uint32_t>(-EIO));
            return -EIO;
        }

        // 数据搬运：VRAM → host（per spec.md R3 "D2H host write visibility"）
        //   仅当 backdoor ptrs 都已注入且范围合法时执行；与 H2D 同策略。
        if (vram_backdoor_ && host_backdoor_) {
            const uint64_t src_end = d.vram_offset + static_cast<uint64_t>(d.size);
            const uint64_t dst_end = d.host_iova + static_cast<uint64_t>(d.size);
            if (src_end > d.vram_offset && src_end <= vram_backdoor_size_ &&
                dst_end > d.host_iova && dst_end <= host_backdoor_size_) {
                std::memcpy(static_cast<uint8_t*>(host_backdoor_) + d.host_iova,
                            static_cast<uint8_t*>(vram_backdoor_) + d.vram_offset, d.size);
            }
        }

        // emit mem_out MEM_READ (D2H: VRAM → host, 先读 VRAM)
        bundles::PcieTlpBundle mem_tlp;
        mem_tlp.kind.write(bundles::PcieTlpBundle::MEM_READ);
        mem_tlp.bar_index.write(1); // BAR1 = VRAM aperture
        mem_tlp.offset.write(d.vram_offset);
        mem_tlp.size.write(d.size);
        mem_tlp.data.write(0);
        mem_tlp.requester_id.write(0);
        mem_tlp.trans_id.write(static_cast<uint32_t>(d.tag));
        resp_out[PORT_MEM_OUT].write(mem_tlp);

        // emit host_out MEM_WRITE (upstream 写)
        bundles::PcieTlpBundle host_tlp;
        host_tlp.kind.write(bundles::PcieTlpBundle::MEM_WRITE);
        host_tlp.bar_index.write(0);
        host_tlp.offset.write(d.host_iova);
        host_tlp.size.write(d.size);
        host_tlp.data.write(0); // descriptor-only
        host_tlp.requester_id.write(0);
        host_tlp.trans_id.write(static_cast<uint32_t>(d.tag));
        resp_out[PORT_HOST_OUT].write(host_tlp);
        host_out_tx_count_++; // Stage 1.3b: host_out emit 计数

        done.status.write(0); // success
        return 0;
    }

    void SdmaEngineTLM::emit_completion(const bundles::CompletionBundle& done, int err_code,
                                        const std::string& err_msg) {
        // emit done_out TLP (encoded with KIND_DMA_DONE)
        bundles::PcieTlpBundle done_tlp = to_pcie_tlp_completion(done);
        resp_out[PORT_DONE_OUT].write(done_tlp);

        // 调用 board error callback (per design.md §6 + spec.md "IOMMU translation fault")
        if (err_code != 0 && error_cb_) {
            error_cb_(err_code, err_msg);
        }

        // 更新统计
        if (err_code == 0) {
            completed_count_++;
        } else {
            error_count_++;
        }
    }

    void SdmaEngineTLM::handle_desc_in() {
        // 反压：满窗口则不处理 (per design.md §5 R3 缓解)
        if (inflight_.size() >= max_inflight_) {
            return;
        }

        if (!req_in[PORT_DESC_IN].valid())
            return;

        // Stage 1.3a 接入: ring 模式互斥规则
        //   - ring 模式下 desc_in 收到包 → dropped_desc_in_count_++ + error_cb
        //   - 严禁同生命周期双路径产生 inflight (fence/in-order 语义要求单一提交点)
        if (ring_mode_) {
            dropped_desc_in_count_++;
            last_err_msg_ = "desc_in disabled in ring mode (use BAR1+0x10010000 doorbell)";
            if (error_cb_) {
                error_cb_(-EINVAL, last_err_msg_);
            }
            req_in[PORT_DESC_IN].consume();
            return;
        }

        // Stage 1.3b M6: Dir::D2D dispatch (per Oracle 1.3b 复审发现)
        //   - 此前 Dir::D2D 枚举扩展但未兑现 dispatch: 描述符经 desc_in/ring 提交
        //     时被静默当 D2H 处理, 触发 host_out, 违反 "bypassing host_out" 语义
        //   - 修复: 识别 Dir::D2D → d2d_forward + emit done (status=0, 不 emit host_out)
        // 注: 仅 legacy 非 ring 模式 + desc_in 直投路径生效; ring 模式 doorbell 触发时
        //   ring_consume() 内部已走 d2d_forward 路径 (mmio_write doorbell handler)

        const auto& req = req_in[PORT_DESC_IN].data();
        if (req.kind.read() != KIND_DMA_DESC) {
            // 未知 kind 静默丢弃（与 PcieEndpointTLM 一致）
            req_in[PORT_DESC_IN].consume();
            return;
        }

        DmaDescriptor d = from_pcie_tlp_descriptor(req);
        bundles::CompletionBundle done;
        done.task_id.write(static_cast<uint32_t>(d.tag)); // MVP: task_id == tag
        done.tag.write(static_cast<uint32_t>(d.tag));

        int rc = 0;
        bool requester_path = false;
        if (d.dir == DmaDescriptor::Dir::D2D) {
            // Stage 1.3b M6: Dir::D2D → d2d_forward (不 emit host_out)
            //   done_out emit 由既有 fallback 路径统一处理 (emit_completion)
            d2d_forward(d.vram_offset, d.vram_offset, d.size);
            done.status.write(0);
            rc = 0; // success
        } else if (d.dir == DmaDescriptor::Dir::H2D && request_engine_) {
            // T-P11-2: H2D 经 RequesterEngine 发起 MRd (EP→host TLP)
            //   CplD callback 会异步回写 VRAM + 触发 completion
            //   不再同步 emit host_out / mem_out / done_out
            process_h2d_with_requester(d);
            requester_path = true;
        } else if (d.dir == DmaDescriptor::Dir::H2D) {
            rc = process_h2d(d, done);
        } else {
            rc = process_d2h(d, done);
        }

        // T-P11-2: Requester 路径不在此 emit completion (CplD callback 处理)
        if (requester_path) {
            req_in[PORT_DESC_IN].consume();
            return;
        }

        // 错误消息（仅用于 board error callback）
        std::string err_msg;
        int err_code_for_cb = rc;
        if (rc != 0) {
            if (rc == -EINVAL && d.size == 0) {
                err_msg = ERR_MSG_SIZE_ZERO;
            } else if (rc == -EINVAL) {
                err_msg = ERR_MSG_VRAM_OOB;
            } else if (rc == -EIO && !translate_cb_) {
                err_msg = ERR_MSG_NO_TRANSLATE_CB;
            } else {
                err_msg = ERR_MSG_TRANSLATE_FAULT;
            }
        }

        // N3: -EAGAIN 时不 emit done_out（描述符保留在 inflight_ 等下 tick 重试）
        if (rc != -EAGAIN) {
            // emit done_out completion
            emit_completion(done, err_code_for_cb, err_msg);
        }

        // 消费 desc_in
        req_in[PORT_DESC_IN].consume();

        // Phase 3 T3.1 (N3): 记录到 inflight_ 队列
        //   - rc == -EAGAIN (异步 GMMU translate pending): 保留 inflight_, 由 retry_inflight()
        //     下 tick 重试 (保 in-order)
        //   - 其他 (同步完成/错误): 立即弹出 (无异步语义)
        inflight_.push_back({d, getCurrentCycle()});
        if (rc != -EAGAIN) {
            inflight_.pop_back();
        }
    }

    void SdmaEngineTLM::tick() {
        // Phase 3 T3.1 (N3): 先 FIFO 重试 inflight_ 再收新 desc (保 in-order)
        retry_inflight();

        // 1. 处理 desc_in 入口（带反压）
        handle_desc_in();

        // Stage 1.3d: 处理 Fence queue (Fence → CompletionRing → MSI-X vector 0)
        process_fence_queue();

        // 2. 调用各 adapter 的 tick()（如需要）
        for (unsigned i = 0; i < NUM_PORTS; i++) {
            if (adapters_[i])
                adapters_[i]->tick();
        }
    }

    // Phase 3 T3.1 (N3): 重试 inflight_ 中处于 PENDING_TRANSLATE 的描述符
    //   - 同步 backdoor 路径 (vram_backdoor_ 注入): translate_cb 同步返回 0 → 立即 emit
    //   - 异步 MasterPort 路径 (vram_backdoor_==nullptr): translate 返 -EAGAIN → 保留下 tick
    //   - 非 0/-EAGAIN (如 -EIO fault) → 立即 emit done_out status=err + 移除 (B23)
    void SdmaEngineTLM::retry_inflight() {
        auto it = inflight_.begin();
        while (it != inflight_.end()) {
            bundles::CompletionBundle done;
            done.task_id.write(static_cast<uint32_t>(it->desc.tag));
            done.tag.write(static_cast<uint32_t>(it->desc.tag));

            int rc = 0;
            if (it->desc.dir == DmaDescriptor::Dir::D2D) {
                // D2D 走 d2d_forward (mem_out 两拍或 -ENOSYS)
                d2d_forward(it->desc.vram_offset, it->desc.vram_offset, it->desc.size);
                done.status.write(0);
            } else if (it->desc.dir == DmaDescriptor::Dir::H2D) {
                rc = process_h2d(it->desc, done);
            } else {
                rc = process_d2h(it->desc, done);
            }

            if (rc == -EAGAIN) {
                // 异步 pending: 保留下 tick 重试 (N3 不消耗)
                ++it;
                continue;
            }
            if (rc != 0) {
                // B23: 非 EAGAIN 错误 → emit done_out status=err + 移除 inflight
                done.status.write(static_cast<uint32_t>(-EIO));
                std::string err_msg = "SDMA: retry inflight fault";
                emit_completion(done, -EIO, err_msg);
            } else {
                emit_completion(done, 0, "");
            }
            it = inflight_.erase(it);
        }
    }

    // Phase 3 T3.2 (N7): 从 slot 2 (PORT_MEM_OUT 的 req_in) 消费 pcie_memory resp
    bool SdmaEngineTLM::consume_mem_resp() {
        if (!req_in[PORT_MEM_OUT].valid())
            return false;
        const auto& resp = req_in[PORT_MEM_OUT].data();
        req_in[PORT_MEM_OUT].consume();
        return resp.kind.read() == bundles::PcieTlpBundle::CPLD;
    }

    // Stage 1.3b D2D NoC payload forwarding (per openspec/.../2026-09-10-...):
    //   VRAM→VRAM payload 转发, 不经 host_out (bypassing PCIe TLP).
    //   - 依赖 vram_backdoor 注入 (与 H2D/D2H 同策略)
    //   - 若 d2d_noc_ 已注入 → 走 NoC payload 路径 (累加 noc 统计)
    //   - 否则 → 直 memcpy 路径 (MVP fallback)
    //   - 不增加 host_out_tx_count_ (per spec "bypassing host_out")
    void SdmaEngineTLM::d2d_forward(uint64_t src_va, uint64_t dst_va, uint32_t len) {
        if (len == 0)
            return;
        if (vram_backdoor_ == nullptr)
            return; // MVP 容忍: 无 backdoor 不做事
        // 越界检查
        if (src_va + len > vram_backdoor_size_ || dst_va + len > vram_backdoor_size_) {
            return; // MVP 容忍: 越界静默 skip
        }

        // 走 D2D NoC payload 路径 (若已注入)
        if (d2d_noc_ != nullptr) {
            d2d_noc_->d2d_forward_payload(static_cast<uint8_t*>(vram_backdoor_) + dst_va,
                                          static_cast<uint8_t*>(vram_backdoor_) + src_va, len);
        } else {
            // 直拷贝 fallback (测试场景下与 noc 路径等价)。
            // ⚠️ 必须用 `memmove` 而非 `memcpy`:src/dst 同在 VRAM 缓冲内,
            //    区间**可能重叠** → `memcpy` 对重叠区间是 UB
            //    (实证:CI Debug+ASan 腿的 `memcpy-param-overlap`)。
            std::memmove(static_cast<uint8_t*>(vram_backdoor_) + dst_va,
                         static_cast<uint8_t*>(vram_backdoor_) + src_va, len);
        }
    }

    // Stage 1.3a 接入: ring mode 启用 + BAR1 doorbell 触发 ring consume
    void SdmaEngineTLM::enable_ring_mode(::tlm::gpu::SdmaRingBuffer::RingSize size,
                                         ::tlm::gpu::SdmaRingBuffer::EntrySize entry_sz) {
        ring_buffer_ = std::make_unique<::tlm::gpu::SdmaRingBuffer>(size, entry_sz);
        ring_mode_ = true;
        ring_consumed_count_ = 0;
    }

    // Change B (Gap J): DoorbellBus 处理 (per spec sdma-doorbell-in-handling)
    //   ring_id==0 && posted==1 → wdata (wptr count) 触发 ring consume
    //   与 mmio_write(1, kBar1DoorbellOffset, data) 语义逐字节一致 (既有测试兼容)
    void SdmaEngineTLM::handle_doorbell_transaction(const bundles::DoorbellBundle& tx) {
        if (!ring_mode_ || ring_buffer_ == nullptr) {
            return; // 非 ring mode: 接受但 no-op
        }
        if (!tx.posted.read()) {
            return; // non-posted doorbell (本 MVP 仅支持 posted write)
        }
        if (tx.ring_id.read() != 0) {
            return; // 仅 ring 0 (BAR1 doorbell)
        }
        const uint32_t wptr_count = tx.wdata.read();
        if (wptr_count == 0) {
            return; // wptr=0 → no-op (spec: ring 0 stop 由 wptr 语义表达)
        }
        const uint32_t cur_wptr = ring_buffer_->wptr().load();
        for (uint32_t i = 0; i < wptr_count; ++i) {
            const uint32_t idx = cur_wptr + i;
            if (idx >= ring_buffer_->capacity_entries()) {
                break; // 越界 (per spec WPTR 不应越界; 这里防御性)
            }
            auto buf = ring_buffer_->read_entry(idx);
            DmaDescriptor d = SdmaPacket::deserialize_descriptor(buf.data(), buf.size());
            bundles::CompletionBundle done;
            done.task_id.write(static_cast<uint32_t>(d.tag));
            done.tag.write(static_cast<uint32_t>(d.tag));
            int rc = 0;
            if (d.dir == DmaDescriptor::Dir::H2D) {
                rc = process_h2d(d, done);
            } else {
                rc = process_d2h(d, done);
            }
            std::string err_msg;
            int err_code_for_cb = rc;
            emit_completion(done, err_code_for_cb, err_msg);
        }
        ring_buffer_->wptr().fetch_add(wptr_count, std::memory_order_acq_rel);
        ring_consumed_count_ += wptr_count;
    }

    // UE 经 BAR1 窗口写 entry (测试 + 真实路径)
    bool SdmaEngineTLM::ring_write_entry(uint32_t index, const uint8_t* data, size_t len) {
        if (!ring_mode_ || ring_buffer_ == nullptr || data == nullptr) {
            return false;
        }
        return ring_buffer_->write_entry(index, data, len);
    }

    // 公开 ABI: mmio_write (与 PcieEndpointIP::mmio_write 独立; 测试 + UE dlopen ABI 入口)
    bool SdmaEngineTLM::mmio_write(uint32_t bar, uint64_t offset, uint64_t data) {
        if (!ring_mode_ || ring_buffer_ == nullptr) {
            return true; // 非 ring mode, 接受但 no-op (per spec non-doorbell 落入 BAR space)
        }
        // BAR1+0x10010000: doorbell → consume ring[RPTR..WPTR=data]
        if (bar == 1 && offset == 0x10010000ULL) {
            const uint32_t wptr_count = static_cast<uint32_t>(data);
            const uint32_t cur_wptr = ring_buffer_->wptr().load();
            // consume from current wptr to (cur_wptr + wptr_count)
            for (uint32_t i = 0; i < wptr_count; ++i) {
                const uint32_t idx = cur_wptr + i;
                if (idx >= ring_buffer_->capacity_entries()) {
                    break; // 越界 (per spec WPTR 不应越界; 这里防御性)
                }
                auto buf = ring_buffer_->read_entry(idx);
                DmaDescriptor d = SdmaPacket::deserialize_descriptor(buf.data(), buf.size());
                // 处理 (H2D / D2H, 与既有 handle_desc_in 等价)
                bundles::CompletionBundle done;
                done.task_id.write(static_cast<uint32_t>(d.tag));
                done.tag.write(static_cast<uint32_t>(d.tag));
                int rc = 0;
                if (d.dir == DmaDescriptor::Dir::H2D) {
                    rc = process_h2d(d, done);
                } else {
                    rc = process_d2h(d, done);
                }
                // emit completion (KIND_DMA_DONE on done_out)
                std::string err_msg;
                int err_code_for_cb = rc;
                emit_completion(done, err_code_for_cb, err_msg);
            }
            ring_buffer_->wptr().fetch_add(wptr_count, std::memory_order_acq_rel);
            ring_consumed_count_ += wptr_count;
            return true;
        }
        // 其他 BAR/offset: 接受但 no-op (PcieEndpointIP::bar_store_ 已独立处理)
        return true;
    }

    // ========== T-P11-2: read_vram 实现 ==========

    uint64_t SdmaEngineTLM::read_vram(uint64_t offset) const noexcept {
        uint64_t val = 0;
        for (size_t i = 0; i < 8; ++i) {
            auto it = vram_simple_.find(offset + i);
            if (it != vram_simple_.end()) {
                val |= static_cast<uint64_t>(it->second) << (i * 8);
            }
        }
        return val;
    }

    // ========== T-P11-2: process_h2d_with_requester 实现 ==========
    // H2D 描述符经 RequesterEngine 发起 MRd (EP→host TLP), CplD 到达后回写 VRAM

    void SdmaEngineTLM::process_h2d_with_requester(const DmaDescriptor& d) {
        if (!request_engine_ || !dma_translate_cb_simple_) {
            return;
        }

        // IOVA → PA (identity mapping 或 IOMMU 翻译)
        uint64_t pa = dma_translate_cb_simple_(d.host_iova);

        // 延迟注册 completion callback (仅在首次调用时注册一次)
        if (!h2d_callback_registered_) {
            request_engine_->register_completion_callback(
                [this](uint16_t tag, const bundles::PcieTlpBundle& cpld) {
                    auto it = h2d_pending_.find(tag);
                    if (it == h2d_pending_.end()) {
                        return; // 非 SDMA H2D tag, 忽略
                    }

                    // CplD payload 写 VRAM
                    const auto& pending_desc = it->second;
                    const uint64_t data = cpld.data.read();
                    for (size_t i = 0; i < 8 && i < static_cast<size_t>(pending_desc.size); ++i) {
                        vram_simple_[pending_desc.vram_offset + i] =
                            static_cast<uint8_t>((data >> (i * 8)) & 0xFF);
                    }

                    // 递增 completion 计数
                    h2d_completion_count_++;
                    h2d_pending_.erase(it);
                });
            h2d_callback_registered_ = true;
        }

        // 经 RequesterEngine 发起 MRd TLP
        bool sent = request_engine_->mrd_read(
            /*bdf=*/0,
            pa,               // addr (经 translate 后的 PA)
            /*lower_addr=*/0, // reserved
            static_cast<std::size_t>(d.size));

        if (sent) {
            uint16_t tag = request_engine_->last_allocated_tag();
            h2d_pending_[tag] = d;
        }
    }

    // Stage 1.3d: 处理 fence_queue_ 内的所有 Fence descriptor
    //   - push entry 到 CompletionRing (if injected)
    //   - 触发 MSI-X vector 0 (via DGpuBoard 真实路径 或 fence_msix_handler_ mock)
    void SdmaEngineTLM::process_fence_queue() {
        while (!fence_queue_.empty()) {
            FenceDescriptor fence = fence_queue_.front();
            fence_queue_.erase(fence_queue_.begin());

            // 1. push entry 到 CompletionRing (legacy push API 接受 task_id/status)
            if (completion_ring_ != nullptr) {
                bundles::CompletionEntry entry;
                entry.task_id.write(static_cast<uint32_t>(fence.fence_id));
                entry.status.write(0); // Fence 成功 status=0
                entry.tag.write(fence.tag);
                completion_ring_->push(entry);
            }

            // 2. 触发 MSI-X vector kSdmaFenceVector (= 0) 真实链路
            // 优先级: dgpu_board_ (真实 board 路径) > fence_msix_handler_ (mock 路径)
            if (dgpu_board_ != nullptr) {
                // 真实路径: SDMA fence → board → msix_update_pending(0) → trigger_irq_async(0)
                dgpu_board_->sdma_fence_complete(fence.fence_id);
            } else if (fence_msix_handler_) {
                // Mock 路径 (测试用): 直接触发注入的 handler (模拟 sim_loop drain 后延迟)
                FenceMsixHandler h = fence_msix_handler_;
                uint16_t vector = kSdmaFenceVector;
                uint32_t payload = static_cast<uint32_t>(fence.fence_id);
                std::thread([h, vector, payload]() {
                    std::this_thread::sleep_for(std::chrono::microseconds(100));
                    h(vector, payload);
                }).detach();
            }
        }
    }

} // namespace tlm::gpu