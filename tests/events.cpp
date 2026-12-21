#include "../src/events_internal.h"

#include <cassert>
#include <cstdio>
#include <vector>

int main() {
    using namespace wbsdk;
    using K = EventKind;
    detail::EventList bus;
    detail::SceneState now{};
    auto tick = [&] { bus.Poll([&] { return now; }); };
    std::vector<K> got;
    std::vector<Event> log;
    bus.Add([&](auto& e) {
        got.push_back(e.kind);
        log.push_back(e);
        tick(); // no recursive dispatch
    });
    now = {1, 0, 6};
    tick();
    now = {1, 2, 10, 17};
    tick();
    now.window = 7;
    tick();
    tick();
    now.window = 10;
    tick();
    now = {3, 0, 6};
    tick();
    assert((got == std::vector{K::CampaignEnter, K::WindowChanged, K::MissionEnter, K::WindowChanged,
                               K::WindowChanged, K::WindowChanged, K::MissionLeave, K::CampaignLeave,
                               K::CampaignEnter, K::WindowChanged}));
    assert(log[6].missionTemplate == 17 && log[7].campaign == 1 && log[8].campaign == 2);
    now = {0, 0, 4};
    tick();
    assert(log.back().campaign == 0 && log.back().previousWindow == 6);
    now = {3, 0, 6};
    tick();
    assert(log.back().campaign == 3);
    bus.Reset();

    int added = 0, stale = 0;
    Subscription first = 0, second = 0;
    first = bus.Add([&](const Event&) {
        assert(bus.Remove(first) && !bus.Remove(first));
        bus.Add([&](const Event&) { ++added; });
        assert(bus.Remove(second));
    });
    second = bus.Add([&](const Event&) { ++stale; });
    tick();
    assert(added == 0 && stale == 0);
    now.window = 7;
    tick();
    assert(added == 1 && stale == 0);
    bus.Reset();
    bus.Add([&](const Event& e) {
        if (e.kind == K::CampaignEnter) now = {0, 0, 3};
    });
    bus.Add([&](const Event& e) { if (e.window == 7) ++stale; });
    tick();
    tick();
    assert(stale == 0 && detail::callbackDepth == 0);
    std::puts("campaign, inventory over mission, same-address reload and unsubscribe passed");
}
