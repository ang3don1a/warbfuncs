#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace wbsdk::vm {

struct TraceOptions {
    std::vector<int> globals; // indices in variables.txt, up to 16
    size_t capacity = 1024;
    bool operations = false;  // also keep the last dispatched instructions
    int stopGlobal = -1;       // freeze on a change to stopValue
    int64_t stopValue = 0;
};

struct TraceEntry {
    enum Kind { Change, Between, Operation, Error } kind = Change;
    uint64_t frame = 0;
    uint64_t site = 0; // match candidates with warbfuncs-inspect, not a unique address
    uint32_t opcode = 0;
    int global = -1;
    int64_t before = 0;
    int64_t after = 0;
    bool result = false;
};

struct TraceBatch {
    std::vector<TraceEntry> entries;
    uint64_t overwritten = 0;
    uint64_t dispatched = 0;
    bool frozen = false;
};

// Game thread. Drain between scripts. StopTrace leaves the last batch readable.
bool StartTrace(const TraceOptions& options);
TraceBatch DrainTrace();
void StopTrace();
bool Tracing();

}
