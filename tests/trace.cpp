#include "../src/trace_buffer.h"

#include <cassert>
#include <cstdio>

int main() {
    using namespace wbsdk::vm;
    detail::TraceBuffer t;
    int64_t value = 0;
    auto read = [&](int i) { assert(i == 0); return value; };
    assert(!t.Begin({{}, 2}, read));
    assert(!t.Begin({{0}, 0}, read));
    assert(!t.Begin({{0, 0}}, read));
    assert(!t.Begin({{-1}}, read));
    assert(t.Begin({{0}, 3}, read));
    assert(!t.Begin({{0}, 1}, read));
    Operation op{};
    op.opcode = 2133;
    op.numOperands = 2;
    op.operands[0] = int64_t(2) << 56;
    op.operands[1] = 12;
    int errors = 0;
    t.Observe(op, 42, &errors, read, [&] { value = 12; return true; });
    auto inner = op;
    inner.operands[1] = 34;
    t.Observe(op, 42, &errors, read, [&] {
        t.Observe(inner, 42, &errors, read, [&] { value = 34; return true; });
        value = 0;
        return true;
    });
    auto b = t.Drain();
    assert(b.entries.size() == 3 && b.dispatched == 3 && !b.overwritten);
    assert(b.entries[0].before == 0 && b.entries[0].after == 12 && b.entries[0].frame == 42);
    assert(b.entries[1].before == 12 && b.entries[1].after == 34 && b.entries[1].site != b.entries[0].site);
    assert(b.entries[2].before == 34 && b.entries[2].after == 0);
    value = -1;
    assert(!t.Observe(op, 43, &errors, read, [] { return false; }));
    b = t.Drain();
    assert(b.entries.size() == 1 && b.entries.front().kind == TraceEntry::Between && !b.entries.front().site);
    assert(!t.Observe(op, 43, &errors, read, [&] { ++errors; return false; }));
    assert(t.Drain().entries.front().kind == TraceEntry::Error);
    for (int i = 0; i < 7; ++i) { value = i; t.Sample(44, read); }
    b = t.Drain();
    assert(b.entries.size() == 3 && b.overwritten == 4 && b.entries[0].after == 4 && b.entries[2].after == 6);
    assert(t.Drain().entries.empty());
    t.active = false;
    assert(!t.Begin({{0}, 4, true, 1, 34}, read));
    assert(t.Begin({{0}, 4, true, 0, 34}, read));
    assert(t.Observe(inner, 45, nullptr, read, [&] { value = 34; return true; }));
    assert(!t.active);
    value = 101;
    t.Sample(45, read);
    b = t.Drain();
    assert(b.frozen && b.entries.size() == 1 && b.entries[0].after == 34);
    assert(!t.Drain().frozen);
    assert(t.Begin({{0}, 3, false, 0, 42}, read));
    value = 42;
    bool ran = false;
    t.Observe(op, 46, nullptr, read, [&] { ran = true; return true; });
    b = t.Drain();
    assert(ran && b.frozen && !b.dispatched && b.entries.size() == 1 && b.entries.back().kind == TraceEntry::Between);

    assert(t.Begin({{0}, 3, true}, read));
    auto key = wbsdk::detail::SiteKey(op.opcode, op.operands, 2);
    t.Observe(op, 47, nullptr, read, [&] { ++op.operands[1]; ++value; return true; });
    b = t.Drain();
    assert(b.entries.size() == 2 && b.entries[0].site == key && b.entries[1].site == key);
    std::puts("VM nesting, changes between samples, errors, false conditions and ring wrap passed");
}
