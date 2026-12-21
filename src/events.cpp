#include "events_internal.h"
#include "wbsdk/types.h"

namespace wbsdk {
namespace {
detail::EventList listeners;

detail::SceneState Current() {
    using Window = wb::GameWindowType;
    detail::SceneState s;
    s.window = wb::GetTopWindowType();
    auto top = static_cast<Window>(s.window);
    if (s.window < 0 || top == Window::Initial || top == Window::Starting || top == Window::Loading) return s;

    auto* game = wb::GetCurGame();
    if (game && wb::GetMetaMissionScene() && wb::Field<int>(game, wb::addr::game_off::kStarted) &&
        wb::GetPartiesNumCreated(game))
        s.game = reinterpret_cast<uintptr_t>(game);

    // opening the inventory in a tavern leaves Tactical further down the stack
    if (wb::IsWindowOpen(Window::Tactical)) {
        if (auto* mission = wb::GetCurMission()) {
            s.mission = reinterpret_cast<uintptr_t>(mission);
            s.mst = wb::Field<int>(mission, wb::addr::mission_off::kCurMissionTemplateNo);
        }
    }
    return s;
}
}

Subscription OnEvent(std::function<void(const Event&)> handler) {
    if (!detail::running || !detail::frames) return 0;
    return listeners.Add(std::move(handler));
}

bool Unsubscribe(Subscription id) { return listeners.Remove(id); }
void detail::PollEvents() { listeners.Poll(Current); }
void detail::ResetEvents() { listeners.Reset(); }

}
