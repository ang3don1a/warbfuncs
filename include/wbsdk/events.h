#pragma once

#include <cstdint>
#include <functional>

namespace wbsdk {

enum class EventKind { CampaignEnter, CampaignLeave, MissionEnter, MissionLeave, WindowChanged };

struct Event {
    EventKind kind;
    uint64_t campaign; // local session number, not a save slot
    int previousWindow;
    int window;
    int missionTemplate; // -1 outside a mission
};

using Subscription = uint64_t;

// Post-frame observations. The event owns its data, including on exit.
Subscription OnEvent(std::function<void(const Event&)> handler);
bool Unsubscribe(Subscription id);

}
