#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wbsdk {
namespace ui {

void SetPos(void* widget, float x, float y);
void SetSize(void* widget, float sx, float sy);
void SetTextSize(void* widget, float sx, float sy);
void SetTextFlags(void* widget, uint32_t flags); // 0x10=H-center, 0x01=V-center, 0x11=both
void SetTextColor(void* widget, uint32_t argb);
void SetHighlightColor(void* widget, uint32_t argb);
void SetText(void* widget, const char* text, uint32_t argb);
bool IsClicked(void* widget);
bool IsTypingInTextBox();
std::string GetText(void* widget);
std::string GetTextTrimmed(void* widget);

// moves the buttons below insertY down by 0.04
void* AddMainMenuButton(void* initialWin, const char* id, const char* caption, float insertY = 0.32f);

class ParchmentPanel {
public:
    ParchmentPanel() = default;
    ~ParchmentPanel() { Close(); }
    ParchmentPanel(const ParchmentPanel&) = delete;
    ParchmentPanel& operator=(const ParchmentPanel&) = delete;

    bool Open(const char* name, float x = 0.35f, float y = 0.16f, float w = 0.50f, float h = 0.44f,
              const char* meshName = "message_window");
    void Close();
    // the game cleared the containers. drop the old pointer before closing.
    void DetachAfterClear() { panel_ = nullptr; children_.clear(); }
    bool IsOpen() const { return panel_ != nullptr; }
    void* Raw() const { return panel_; }

    void* AddTitle(const char* id, const char* text, float y = 0.376f, uint32_t color = 0xFF1A0E06u);
    void* AddLabel(const char* id, const char* text, float x, float y, float scale = 0.018f,
                   uint32_t color = 0xFF1A0E06u);
    void* AddTextBox(const char* id, const char* initText, float x, float y, float width,
                     float scale = 0.018f, uint32_t color = 0xFFFFFFFFu);
    void* AddButton(const char* id, const char* caption, float x, float y, float scale = 0.021f,
                    uint32_t color = 0xFF1A0E06u, uint32_t highlight = 0xFF115500u);

private:
    void* panel_ = nullptr;
    std::vector<void*> children_;
};

} // namespace ui
} // namespace wbsdk
