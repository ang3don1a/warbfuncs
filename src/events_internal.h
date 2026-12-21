#pragma once

#include "wbsdk/events.h"
#include "callbacks.h"

#include <algorithm>
#include <deque>
#include <memory>

namespace wbsdk::detail {

struct SceneState {
    uintptr_t game = 0;
    uintptr_t mission = 0;
    int window = -1;
    int mst = -1;
    bool operator==(const SceneState&) const = default;
};

class EventList {
    using Handler = std::function<void(const Event&)>;
    struct Slot {
        Subscription id;
        std::shared_ptr<Handler> fn;
    };
    std::deque<Slot> slots;
    SceneState last;
    Subscription next = 1;
    uint64_t campaign = 0;
    bool dispatching = false;

public:
    Subscription Add(Handler fn) {
        if (!fn || stopping) return 0;
        slots.push_back({next++, std::make_shared<Handler>(std::move(fn))});
        return slots.back().id;
    }

    bool Remove(Subscription id) {
        auto it = std::find_if(slots.begin(), slots.end(), [=](const Slot& s) { return s.id == id; });
        if (it == slots.end() || !it->fn) return false;
        if (dispatching) it->fn.reset();
        else slots.erase(it);
        if (slots.empty()) last = {};
        return true;
    }

    void Reset() {
        slots.clear();
        last = {};
        campaign = 0;
    }

    template<class Read>
    void Poll(Read read) {
        if (dispatching || stopping || slots.empty()) return;
        const auto now = read();
        if (now == last) return;
        CallbackScope scope;
        dispatching = true;
        const size_t count = slots.size();
        const int from = last.window;
        auto send = [&](EventKind kind, int mst) {
            Event e{kind, last.game || kind == EventKind::CampaignLeave ? campaign : 0, from, now.window, mst};
            for (size_t i = 0; i < count; ++i) {
                auto fn = slots[i].fn;
                if (!fn) continue;
                (*fn)(e);
                // loading a save from a handler invalidates the rest of the sample
                if (read() != now) return false;
            }
            return true;
        };
        auto changes = [&] {
            bool swapped = last.game != now.game;
            if (last.mission && (swapped || last.mission != now.mission || last.mst != now.mst)) {
                int old = last.mst;
                last.mission = 0;
                last.mst = -1;
                if (!send(EventKind::MissionLeave, old)) return;
            }
            if (swapped && last.game) {
                last.game = 0;
                if (!send(EventKind::CampaignLeave, -1)) return;
            }
            if (swapped && now.game) {
                last.game = now.game;
                ++campaign;
                if (!send(EventKind::CampaignEnter, -1)) return;
            }
            if (now.mission && !last.mission) {
                last.mission = now.mission;
                last.mst = now.mst;
                if (!send(EventKind::MissionEnter, now.mst)) return;
            }
            if (from != now.window) {
                last.window = now.window;
                send(EventKind::WindowChanged, now.mst);
            }
        };
        changes();
        dispatching = false;
        std::erase_if(slots, [](const Slot& s) { return !s.fn; });
        if (slots.empty()) last = {};
    }
};

void PollEvents();
void ResetEvents();

}
