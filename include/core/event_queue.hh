#ifndef EVENT_QUEUE_HH
#define EVENT_QUEUE_HH

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "sim_core.hh"

/// 时间层相位（ADR-X.20 D5 / R2）：同 (fire_time) 下 DELIVERY 先于 TICK
enum class EventPhase : uint8_t {
    DELIVERY = 0,
    TICK = 1,
};

class Event {
public:
    uint64_t fire_time = 0;
    /// 相位：0=DELIVERY, 1=TICK（ADR-X.20 R2）
    uint8_t phase_rank = static_cast<uint8_t>(EventPhase::DELIVERY);
    /// 稳定逻辑身份（模块装配路径 / 端口路径）；空 = 匿名事件（R5）
    std::string stable_id;
    /// 单元内确定性序号（端口索引 / 事件种类 / 确定性事件序，⛔ 非插入序）
    uint64_t intra_id = 0;
    /// 单调插入序号（仅作为最后 tiebreak，⛔ 不得作为确定性来源）
    uint64_t seq = 0;
    virtual ~Event() = default;
    virtual void process() = 0;
};

class SimObject;  // 前向声明

class TickEvent : public Event {
public:
    SimObject* obj;
    explicit TickEvent(SimObject* o) : obj(o) {  // 定义构造函数
        phase_rank = static_cast<uint8_t>(EventPhase::TICK);
    }
    void process() override;
};

struct LambdaEvent : public Event {
    std::function<void()> func;
    LambdaEvent(std::function<void()> f) : func(std::move(f)) {}
    void process() override { func(); }
};

class EventQueue {
private:
    struct EventKey {
        uint64_t fire_time = 0;
        uint8_t phase_rank = 0;
        std::string stable_id;
        uint64_t intra_id = 0;
        bool operator<(const EventKey& o) const {
            if (fire_time != o.fire_time) return fire_time < o.fire_time;
            if (phase_rank != o.phase_rank) return phase_rank < o.phase_rank;
            if (stable_id != o.stable_id) return stable_id < o.stable_id;
            return intra_id < o.intra_id;
        }
    };

    struct EventCompare {
        bool operator()(const Event* a, const Event* b) const {
            // R2：排序键 (fire_time, phase_rank, stable_id, intra_id, seq)
            if (a->fire_time != b->fire_time) return a->fire_time > b->fire_time;
            if (a->phase_rank != b->phase_rank) return a->phase_rank > b->phase_rank;
            if (a->stable_id != b->stable_id) return a->stable_id > b->stable_id;
            if (a->intra_id != b->intra_id) return a->intra_id > b->intra_id;
            return a->seq > b->seq;
        }
    };

    std::priority_queue<Event*, std::vector<Event*>, EventCompare> event_queue;
    uint64_t cur_cycle = 0;
    uint64_t next_seq_ = 1;
    std::set<EventKey> live_keys_;
    std::map<std::pair<uint64_t, uint8_t>, uint32_t> live_slots_;
    std::map<std::pair<uint64_t, uint8_t>, uint32_t> live_anonymous_;

    static EventKey key_of(const Event* ev) {
        return EventKey{ev->fire_time, ev->phase_rank, ev->stable_id, ev->intra_id};
    }

    void untrack(const Event* ev) {
        live_keys_.erase(key_of(ev));
        const auto slot = std::make_pair(ev->fire_time, ev->phase_rank);
        auto sit = live_slots_.find(slot);
        if (sit != live_slots_.end() && sit->second > 0) {
            if (--sit->second == 0) live_slots_.erase(sit);
        }
        if (ev->stable_id.empty()) {
            auto ait = live_anonymous_.find(slot);
            if (ait != live_anonymous_.end() && ait->second > 0) {
                if (--ait->second == 0) live_anonymous_.erase(ait);
            }
        }
    }

public:
    EventQueue() = default;
    ~EventQueue() {
        while (!event_queue.empty()) {
            Event* ev = event_queue.top();
            event_queue.pop();
            delete ev;
        }
    }
    EventQueue(const EventQueue&) = delete;
    EventQueue& operator=(const EventQueue&) = delete;

    /// 调度事件（接管 `ev` 所有权；失败时释放 `ev` 并 fail-loud）
    ///
    /// - R2：同一完整排序键 (fire_time, phase_rank, stable_id, intra_id) 已有
    ///   在队列事件 ⇒ fail-loud
    /// - R5：空 `stable_id` 的匿名事件不得与同 (fire_time, phase_rank) 的任何事件竞争
    ///   ⇒ 调度期 fail-loud
    void schedule(Event* ev, uint64_t delay) {
        if (!ev) throw std::runtime_error("EventQueue::schedule: 事件指针为 null");
        ev->fire_time = cur_cycle + delay;
        ev->seq = next_seq_++;
        const auto slot = std::make_pair(ev->fire_time, ev->phase_rank);

        if (ev->stable_id.empty()) {
            auto sit = live_slots_.find(slot);
            if (sit != live_slots_.end() && sit->second > 0) {
                delete ev;
                throw std::runtime_error(
                    "EventQueue::schedule: 无 stable_id 的匿名事件不得参与同 (fire_time, phase_rank) 竞争");
            }
        } else {
            auto ait = live_anonymous_.find(slot);
            if (ait != live_anonymous_.end() && ait->second > 0) {
                delete ev;
                throw std::runtime_error(
                    "EventQueue::schedule: 匿名事件已占用同 (fire_time, phase_rank)，不得竞争");
            }
        }

        const EventKey key = key_of(ev);
        if (!live_keys_.insert(key).second) {
            delete ev;
            throw std::runtime_error(
                "EventQueue::schedule: 同一完整排序键 (fire_time, phase_rank, stable_id, intra_id) 出现两个事件");
        }
        live_slots_[slot]++;
        if (ev->stable_id.empty()) live_anonymous_[slot]++;
        event_queue.push(ev);
    }

    void run(uint64_t num_cycles) {
        uint64_t end_cycle = cur_cycle + num_cycles;
        while (!event_queue.empty() && event_queue.top()->fire_time < end_cycle) {
            Event* raw = event_queue.top();
            event_queue.pop();
            untrack(raw);
            std::unique_ptr<Event> ev(raw);
            cur_cycle = ev->fire_time;
            ev->process();
            // R3 / F-14：处理完即释放（此前不 delete ⇒ 每拍泄漏一个 TickEvent）
        }
        cur_cycle = end_cycle;
    }

    uint64_t getCurrentCycle() const { return cur_cycle; }
    std::size_t pending_count() const { return event_queue.size(); }
};


#endif // EVENT_QUEUE_HH
