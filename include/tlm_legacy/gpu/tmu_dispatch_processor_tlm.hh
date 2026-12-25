// tmu_dispatch_processor_tlm.hh
// TMU Dispatch Processor (TmuDispatchProcessorTLM) - 3 端口 ChStreamModuleBase:
//   dispatch_in / cta_out / done_in. 反压停 fetch + dep 链推进.
// Author: CppTLM Team
// Date: 2026-08-26 (命名提升 2026-08-29 per T-bs-2c-TMU)
//
// s2 W3 阶段: 骨架编译通过即可 (back-pressure stub + set_handler injection)
// s3 W6 阶段: 填充 dep chain + 反压退避 + 派发路径经 handler (S3SubmitQueueHandler)
#ifndef CPPTLM_TMU_DISPATCH_PROCESSOR_TLM_H
#define CPPTLM_TMU_DISPATCH_PROCESSOR_TLM_H

#include "tlm_legacy/gpu/tmu_types_mvp.hh"
#include "tlm_legacy/gpu/tmu_handler_mvp.hh"
#include <memory>
#include <unordered_map>

namespace tlm::gpu {

    class TmuDispatchProcessor {
    public:
        static constexpr size_t MAX_ACTIVE_TASKS = 32;  // per Phase F-D.2 H5

        TmuDispatchProcessor();
        ~TmuDispatchProcessor();

        TmuDispatchProcessor(const TmuDispatchProcessor&) = delete;
        TmuDispatchProcessor& operator=(const TmuDispatchProcessor&) = delete;

        // 提交 dispatch record
        // @param out_evicted [out] (s3 will fill: evicted task_id if LIFO eviction triggered)
        // @return SUBMITTED / BACKPRESSURED / DEP_LATCH_MISMATCH / SUBMIT_QUEUE_REJECTED / INTERNAL_ERROR
        TmuSubmitResult submit(TmuDispatchRecord record, uint32_t* out_evicted = nullptr);

        // 反向流: warp 完成时调
        void on_complete(uint32_t task_id, int32_t status);

        // 链式推进: 扫描注册任务, 找到等待当前 latch 的任务
        // s2 skeleton: no-op
        void try_chain_dependent(const TmuDispatchRecord& completed_record);

        // 状态查询
        size_t inflight_count() const { return inflight_count_; }

        // 计数器 (诊断/测试)
        uint64_t backpressure_count() const { return backpressure_count_; }
        uint64_t submitted_count() const { return submitted_count_; }
        uint64_t completed_count() const { return completed_count_; }
        uint64_t dep_latch_mismatch_count() const { return dep_latch_mismatch_count_; }
        uint64_t sq_rejected_count() const { return sq_rejected_count_; }

        // s3 注入 handler
        void set_handler(std::unique_ptr<TmuHandlerInterface> handler);

    private:
        std::unique_ptr<TmuHandlerInterface> handler_;
        size_t inflight_count_ = 0;

        uint64_t backpressure_count_ = 0;
        uint64_t submitted_count_ = 0;
        uint64_t completed_count_ = 0;
        uint64_t dep_latch_mismatch_count_ = 0;
        uint64_t sq_rejected_count_ = 0;

        // s3: dep chain 跟踪 — task_id → TmuDispatchRecord (s4 再实现 advance)
        std::unordered_map<uint32_t, TmuDispatchRecord> scheduler_cache_;
    };

    // D.5 (cpptlm-dgpu-realip-pin-contract Change D, 2026-10-08):
    // 命名对齐: 头文件命名约定 *_tlm.hh, JSON 配置文件 (dgpu_board_v1.json) 也用
    // TmuDispatchProcessorTLM 作为 type 字符串 (per naming convention in
    // SdmaEngineTLM / SubmitQueueTLM / CommandProcessorTLM / CompletionRingTLM)。
    // 但类本身命名滞后, 沿用 TmuDispatchProcessor (per 2026-08-29 T-bs-2c-TMU 命名
    // 升级 范围仅头文件, 类名未跟进)。添加 alias 让 JSON 字符串 + 既有 C++ 测试
    // (test_tmu_dispatch_processor_tlm.cc) 都可工作, 避免 breaking change。
    // 后续 D.x 若全量 rename, 移除此 alias + 更新 test/JSON 即可。
    using TmuDispatchProcessorTLM = TmuDispatchProcessor;

} // namespace tlm::gpu

#endif // CPPTLM_TMU_DISPATCH_PROCESSOR_TLM_H
