#pragma once

#include "wbsdk/trace.h"
#include "wbsdk/vm.h"
#include "site.h"

#include <algorithm>
#include <utility>

namespace wbsdk::vm::detail {

class TraceBuffer {
    struct Instruction {
        uint32_t id;
        uint64_t key;
    };
    struct Watch {
        int index;
        int64_t value;
    };
    std::vector<Watch> watched;
    std::vector<TraceEntry> ring;
    size_t first = 0, used = 0;
    uint64_t overwritten = 0, dispatched = 0;
    bool operations = false, frozen = false;
    int stopGlobal = -1;
    int64_t stopValue = 0;

    void Push(TraceEntry e) {
        if (used == ring.size()) {
            ++overwritten;
            ring[first] = e;
            first = (first + 1) % ring.size();
        } else {
            ring[(first + used++) % ring.size()] = e;
        }
    }

    static uint64_t Key(const vm::Operation& op) {
        return wbsdk::detail::SiteKey(op.opcode, op.operands, std::clamp(op.numOperands, 0, 16));
    }

public:
    bool active = false;
    unsigned depth = 0;

    template<class Read>
    bool Begin(const TraceOptions& opts, Read read) {
        if (active || depth || !opts.capacity || opts.capacity > 65536 || opts.globals.size() > 16 ||
            (opts.globals.empty() && !opts.operations)) return false;

        if (opts.stopGlobal < -1 || (opts.stopGlobal >= 0 &&
            std::find(opts.globals.begin(), opts.globals.end(), opts.stopGlobal) == opts.globals.end()))
            return false;

        std::vector<Watch> next;
        for (int index : opts.globals) {
            if (index < 0 || index >= 0x100000 ||
                std::any_of(next.begin(), next.end(), [=](Watch w) { return w.index == index; }))
                return false;
            next.push_back({index, read(index)});
        }
        ring.resize(opts.capacity);
        watched = std::move(next);
        first = used = overwritten = dispatched = 0;
        operations = opts.operations;
        stopGlobal = opts.stopGlobal;
        stopValue = opts.stopValue;
        frozen = false;
        active = true;
        return true;
    }

    template<class Read>
    void Sample(uint64_t frame, Read read, const Instruction* op = nullptr) {
        if (!active) return;
        for (auto& w : watched) {
            auto value = read(w.index);
            if (value == w.value) continue;
            TraceEntry entry{TraceEntry::Between, frame};
            if (op) {
                entry.kind = TraceEntry::Change;
                entry.opcode = op->id;
                entry.site = op->key;
            }
            entry.global = w.index;
            entry.before = std::exchange(w.value, value);
            entry.after = value;
            Push(entry);
            if (w.index == stopGlobal && value == stopValue) {
                frozen = true;
                active = false;
                return;
            }
        }
    }

    template<class Read, class Run>
    bool Observe(const vm::Operation& op, uint64_t frame, const int* errors, Read read, Run run) {
        Sample(frame, read);
        // A write between calls can freeze the ring before this operation starts.
        if (!active) return run();
        // The callback can run another script or change the operands.
        const Instruction site{op.opcode & 0x0fffffffu, Key(op)};
        const int oldErrors = errors ? *errors : 0;
        ++dispatched;
        ++depth;
        const bool result = run();
        --depth;
        if (!active) return result;
        Sample(frame, read, &site);
        bool error = errors && *errors > oldErrors;
        if (active && (operations || error)) {
            TraceEntry entry{error ? TraceEntry::Error : TraceEntry::Operation, frame, site.key, site.id};
            entry.result = result;
            Push(entry);
        }
        return result;
    }

    TraceBatch Drain() {
        TraceBatch batch;
        batch.entries.reserve(used);
        for (size_t i = 0; i < used; ++i)
            batch.entries.push_back(ring[(first + i) % ring.size()]);
        batch.overwritten = overwritten;
        batch.dispatched = dispatched;
        batch.frozen = std::exchange(frozen, false);
        first = used = overwritten = dispatched = 0;
        return batch;
    }
};

}
