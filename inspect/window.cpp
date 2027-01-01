#include "inspect.h"

#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>

#include <algorithm>
#include <cwctype>
#include <cstring>
#include <charconv>

namespace inspect {
namespace {
using wb::Table;
using std::wstring;
using std::to_wstring;

enum { Kind = 100, Search, Symbols, Results, Writes, Copy, Reload, Status, From, PathLabel };

wstring Lower(wstring s) {
    for (auto& ch : s) ch = std::towlower(ch);
    return s;
}

std::filesystem::path ChooseDir() {
    BROWSEINFOW bi{};
    bi.lpszTitle = L"Select a Warband module directory (e.g. Modules\\Native)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    auto* item = SHBrowseForFolderW(&bi);
    if (!item) return {};
    wchar_t buf[MAX_PATH]{};
    SHGetPathFromIDListW(item, buf);
    CoTaskMemFree(item);
    return buf;
}

struct Browser {
    std::filesystem::path dir;
    wb::ModuleIndex db;
    HWND win{}, kinds{}, query{}, symbols{}, results{}, writes{}, status{}, copy{}, reload{};
    HWND from{}, pathLabel{};
    wb::WritePaths paths;
    bool showingPath = false;
    HFONT font{};
    int unit = 96;
    bool busy = false;
    std::vector<wb::Reference> visible;
    wstring selected;
    int Px(int v) const { return MulDiv(v, unit, 96); }

    HWND Control(int id, const wchar_t* cls, const wchar_t* title, DWORD style, DWORD ex = 0) {
        HWND child = CreateWindowExW(ex, cls, title, WS_CHILD | WS_VISIBLE | style,
                                     0, 0, 1, 1, win, reinterpret_cast<HMENU>(INT_PTR(id)), nullptr, nullptr);
        SendMessageW(child, WM_SETFONT, WPARAM(font), FALSE);
        return child;
    }

    void Create(HWND window) {
        win = window;
        HDC dc = GetDC(win);
        unit = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(win, dc);
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
        font = CreateFontIndirectW(&metrics.lfMessageFont);
        kinds = Control(Kind, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL);
        for (auto s : {L"Globals", L"Scripts", L"Parties", L"Troops", L"Factions", L"Missions", L"Menus", L"Presentations"})
            SendMessageW(kinds, CB_ADDSTRING, 0, LPARAM(s));
        SendMessageW(kinds, CB_SETCURSEL, 0, 0);
        query = Control(Search, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, WS_EX_CLIENTEDGE);
        SendMessageW(query, EM_SETCUEBANNER, TRUE, LPARAM(L"Name, number or site=...   (Ctrl+F)"));
        SendMessageW(query, EM_SETLIMITTEXT, 255, 0);
        symbols = Control(Symbols, L"LISTBOX", L"", LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP |
                          WS_VSCROLL | WS_HSCROLL, WS_EX_CLIENTEDGE);
        SendMessageW(symbols, LB_SETHORIZONTALEXTENT, Px(630), 0);
        writes = Control(Writes, L"BUTTON", L"Known writes", BS_AUTOCHECKBOX | WS_TABSTOP);
        copy = Control(Copy, L"BUTTON", L"Copy", BS_PUSHBUTTON | WS_TABSTOP);
        reload = Control(Reload, L"BUTTON", L"Reload", BS_PUSHBUTTON | WS_TABSTOP);
        pathLabel = Control(PathLabel, L"STATIC", L"Path from", SS_CENTERIMAGE);
        from = Control(From, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL);
        SendMessageW(from, CB_SETMINVISIBLE, 14, 0);
        results = Control(Results, WC_LISTVIEWW, L"", LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL |
                          LVS_OWNERDATA | WS_TABSTOP, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(results, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);
        int i = 0;
        for (auto label : {L"File", L"Line", L"Block", L"Op #", L"Operation", L"Use", L"Site key"}) {
            LVCOLUMNW col{};
            col.mask = LVCF_TEXT;
            col.pszText = const_cast<wchar_t*>(label);
            ListView_InsertColumn(results, i++, &col);
        }
        status = Control(Status, L"STATIC", L"", SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS);
    }

    void Layout(int w, int h) {
        int pad = Px(9), row = Px(26), y = 2 * pad + row, left = std::clamp(w / 4, Px(216), Px(390));
        int height = h - y - row - pad;
        MoveWindow(kinds, pad, pad, Px(134), Px(280), TRUE);
        MoveWindow(query, 2 * pad + Px(134), pad, w - 6 * pad - Px(426), row, TRUE);
        MoveWindow(writes, w - Px(292) - 3 * pad, pad, Px(128), row, TRUE);
        MoveWindow(copy, w - Px(164) - 2 * pad, pad, Px(72), row, TRUE);
        MoveWindow(reload, w - Px(92) - pad, pad, Px(92), row, TRUE);
        MoveWindow(symbols, pad, y, left, height, TRUE);
        const int right = left + 2 * pad, width = w - left - 3 * pad;
        MoveWindow(pathLabel, right, y, Px(82), row, TRUE);
        MoveWindow(from, right + Px(82), y, width - Px(82), Px(370), TRUE);
        MoveWindow(results, right, y + row + pad, width, height - row - pad, TRUE);
        MoveWindow(status, pad, y + height + Px(5), w - 2 * pad, row, TRUE);
        int widths[] = {146, 50, std::max(230, MulDiv(w - left - 3 * pad, 96, unit) - 645), 51, 166, 56, 150};
        for (int i = 0; i < 7; ++i) ListView_SetColumnWidth(results, i, Px(widths[i]));
    }

    Table Current() const { return static_cast<Table>(SendMessageW(kinds, CB_GETCURSEL, 0, 0)); }

    void RefreshResults() {
        ListView_SetItemCount(results, static_cast<int>(visible.size()));
        ListView_SetItemState(results, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        if (!visible.empty()) {
            ListView_SetItemState(results, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(results, 0, FALSE);
        }
        InvalidateRect(results, nullptr, TRUE);
        busy = false;
    }

    const wb::Symbol* Selection() const {
        int row = static_cast<int>(SendMessageW(symbols, LB_GETCURSEL, 0, 0));
        if (row < 0) return nullptr;
        return db.Find(Current(), static_cast<int>(SendMessageW(symbols, LB_GETITEMDATA, row, 0)));
    }

    void FillPaths(const wb::Symbol* item) {
        paths = {};
        SendMessageW(from, CB_RESETCONTENT, 0, 0);
        EnableWindow(from, FALSE);
        if (!item || Current() != Table::Global) {
            SendMessageW(from, CB_ADDSTRING, 0, LPARAM(L"Select a global to follow script calls"));
        } else {
            paths = db.PathsToWrite(item->number);
            int count = 0;
            for (const auto& script : db.Symbols(Table::Script)) {
                int calls = paths.CallsFrom(script.number);
                if (calls < 0) continue;
                auto label = to_wstring(script.number) + L"   " + Wide(script.id) + L"   (" +
                             (calls ? to_wstring(calls) + (calls == 1 ? L" call" : L" calls") : L"direct write") + L")";
                auto row = SendMessageW(from, CB_ADDSTRING, 0, LPARAM(label.c_str()));
                SendMessageW(from, CB_SETITEMDATA, row, script.number);
                ++count;
            }
            auto caption = count ? L"Choose a starting script (" + to_wstring(count) + L" available)"
                                 : L"No known script path";
            caption = L"Show references   |   " + caption;
            SendMessageW(from, CB_INSERTSTRING, 0, LPARAM(caption.c_str()));
            EnableWindow(from, count > 0);
        }
        SendMessageW(from, CB_SETCURSEL, 0, 0);
    }

    void Matches(bool keepPaths = false) {
        busy = true;
        auto table = Current();
        bool writesOnly = table == Table::Global && SendMessageW(writes, BM_GETCHECK, 0, 0) == BST_CHECKED;
        visible.clear();
        auto* item = Selection();
        if (!keepPaths) FillPaths(item);
        int row = static_cast<int>(SendMessageW(from, CB_GETCURSEL, 0, 0));
        showingPath = item && table == Table::Global && row > 0;
        EnableWindow(writes, table == Table::Global && !showingPath);
        selected.clear();
        if (item) {
            selected = to_wstring(item->number) + L"  " + Wide(item->id) + L"  " + Wide(item->name);
            if (showingPath) {
                int script = static_cast<int>(SendMessageW(from, CB_GETITEMDATA, row, 0));
                visible = paths.From(script);
                selected = L"Script #" + to_wstring(script) + L"  ->  $" + Wide(item->id);
            } else if (table == Table::Global || table == Table::Script) {
                for (auto r : db.refs) {
                    if (r.table == table && r.number == item->number && (!writesOnly || r.write))
                        visible.push_back(r);
                }
            }
        }
        RefreshResults();
        auto msg = selected.empty() ? wstring(L"No matches") : selected;
        if (showingPath)
            msg += L"   |   Possible path to a known write   |   Ctrl+C copies the full path";
        else if (item && (table == Table::Global || table == Table::Script))
            msg += L"   |   " + to_wstring(visible.size()) + (table == Table::Global ? L" references" : L" call sites");
        else if (item) msg += L"   |   Definition at line " + to_wstring(item->line);
        SetWindowTextW(status, msg.c_str());
        EnableWindow(copy, item != nullptr);
    }

    bool MatchSite(const wstring& text) {
        const auto at = text.find(L"site=");
        auto hex = at == wstring::npos ? text : text.substr(at + 5, 16);
        if (hex.size() != 16 || hex.find_first_not_of(L"0123456789abcdef") != wstring::npos) return false;
        std::string key(hex.begin(), hex.end());
        uint64_t site = 0;
        std::from_chars(key.data(), key.data() + key.size(), site, 16);
        busy = true;
        SendMessageW(symbols, LB_RESETCONTENT, 0, 0);
        EnableWindow(writes, FALSE);
        FillPaths(nullptr);
        showingPath = false;
        visible.clear();
        for (size_t i = 0; i < db.sites.size(); ++i) {
            if (db.sites[i].key == site)
                visible.push_back({static_cast<uint32_t>(i), Table::Count, -1, false});
        }
        selected = L"site=" + hex;
        RefreshResults();
        auto msg = selected + L"   |   " + to_wstring(visible.size()) + L" candidates in these module files";
        SetWindowTextW(status, msg.c_str());
        EnableWindow(copy, !visible.empty());
        return true;
    }

    void Filter(int keep = -1) {
        wchar_t buf[256]{};
        GetWindowTextW(query, buf, 256);
        auto q = Lower(buf);
        if (MatchSite(q)) return;
        if (q.starts_with('$') || q.starts_with('#')) q.erase(0, 1);
        bool number = !q.empty() && q.find_first_not_of(L"0123456789") == wstring::npos;
        SendMessageW(symbols, WM_SETREDRAW, FALSE, 0);
        SendMessageW(symbols, LB_RESETCONTENT, 0, 0);
        int current = 0;
        for (auto& sym : db.Symbols(Current())) {
            auto no = to_wstring(sym.number);
            auto label = no + L"    " + Wide(sym.id);
            if (!sym.name.empty()) label += L"    " + Wide(sym.name);
            if (number ? no != q : Lower(label).find(q) == wstring::npos) continue;
            auto row = SendMessageW(symbols, LB_ADDSTRING, 0, LPARAM(label.c_str()));
            SendMessageW(symbols, LB_SETITEMDATA, row, sym.number);
            if (sym.number == keep) current = static_cast<int>(row);
        }
        SendMessageW(symbols, LB_SETCURSEL, current, 0);
        if (current > 0) SendMessageW(symbols, LB_SETTOPINDEX, std::max(0, current - 3), 0);
        SendMessageW(symbols, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(symbols, nullptr, TRUE);
        Matches();
    }

    bool Load() {
        wb::ModuleIndex next;
        if (!next.Read(dir, true)) {
            MessageBoxW(win, Wide(next.error).c_str(), L"Cannot index module", MB_ICONERROR);
            return false;
        }
        busy = true;
        int keep = -1;
        if (auto* old = Selection()) {
            // Recompiling a module can move a symbol to another slot.
            if (auto* same = next.Find(Current(), old->id)) keep = same->number;
            else if (auto* slot = next.Find(Current(), old->number); slot && slot->id == old->id)
                keep = slot->number;
        } else if (Current() == Table::Global && db.Symbols(Table::Global).empty()) {
            keep = next.FindGlobal("g_encountered_party");
        }
        db = std::move(next);
        auto title = dir.filename().wstring() + L"  —  Warbfuncs Inspect";
        SetWindowTextW(win, title.c_str());
        Filter(keep);
        return true;
    }

    void Cell(NMLVDISPINFOW& info) {
        auto& dst = info.item;
        if (busy || !(dst.mask & LVIF_TEXT) || size_t(dst.iItem) >= visible.size()) return;
        auto& site = db.sites[visible[dst.iItem].site];
        auto& block = db.blocks[site.block];
        wstring s;
        switch (dst.iSubItem) {
            case 0: s = Wide(block.file); break;
            case 1: s = to_wstring(site.line); break;
            case 2:
                if (showingPath) s = L"#" + to_wstring(block.script) + L"  ";
                s += Wide(block.name);
                break;
            case 3: s = to_wstring(site.position); break;
            case 4: s = Wide(Operation(site.opcode)); break;
            case 5: {
                auto r = visible[dst.iItem];
                s = r.table == Table::Count ? L"site" : r.table == Table::Script ? L"call" : r.write ? L"write" : L"ref";
                break;
            }
            case 6: s = Wide(Hex(site.key)); break;
        }
        lstrcpynW(dst.pszText, s.c_str(), dst.cchTextMax);
    }

    void CopyText() {
        auto s = selected;
        int row = ListView_GetNextItem(results, -1, LVNI_SELECTED);
        if (showingPath) {
            for (auto step : visible) s += L"\r\n" + Wide(PathLine(db, step));
        } else if (size_t(row) < visible.size()) s += L"\r\n" + Wide(Location(db, db.sites[visible[row].site]));
        if (s.empty() || !OpenClipboard(win)) return;
        auto bytes = (s.size() + 1) * sizeof(wchar_t);
        auto data = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (void* p = data ? GlobalLock(data) : nullptr) {
            std::memcpy(p, s.c_str(), bytes);
            GlobalUnlock(data);
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data)) data = nullptr;
        }
        if (data) GlobalFree(data);
        CloseClipboard();
    }
};

LRESULT CALLBACK Window(HWND win, UINT msg, WPARAM wp, LPARAM lp) {
    auto* b = reinterpret_cast<Browser*>(GetWindowLongPtrW(win, GWLP_USERDATA));
    if (msg == WM_CREATE) {
        b = static_cast<Browser*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(win, GWLP_USERDATA, LONG_PTR(b));
        b->Create(win);
        return 0;
    }
    if (!b) return DefWindowProcW(win, msg, wp, lp);
    switch (msg) {
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {b->Px(730), b->Px(360)};
            return 0;
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) b->Layout(LOWORD(lp), HIWORD(lp));
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == Search && HIWORD(wp) == EN_CHANGE) b->Filter();
            if (LOWORD(wp) == Kind && HIWORD(wp) == CBN_SELCHANGE) {
                SetWindowTextW(b->query, L"");
                b->Filter();
            }
            if (LOWORD(wp) == Symbols && HIWORD(wp) == LBN_SELCHANGE) b->Matches();
            if ((LOWORD(wp) == From && (HIWORD(wp) == CBN_SELCHANGE || HIWORD(wp) == CBN_CLOSEUP)) ||
                LOWORD(wp) == Writes) b->Matches(true);
            if (LOWORD(wp) == Copy) b->CopyText();
            if (LOWORD(wp) == Reload) b->Load();
            return 0;
        case WM_NOTIFY:
            if (reinterpret_cast<NMHDR*>(lp)->code == LVN_GETDISPINFOW)
                b->Cell(*reinterpret_cast<NMLVDISPINFOW*>(lp));
            return 0;
        case WM_DESTROY:
            DeleteObject(b->font);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(win, msg, wp, lp);
}
}

int Browse(const std::filesystem::path& path) {
    DWORD pids[2]{};
    if (GetConsoleProcessList(pids, 2) == 1) FreeConsole();
    SetProcessDPIAware();
    OleInitialize(nullptr);
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&controls);
    Browser browser;
    browser.dir = path.empty() ? ChooseDir() : path;
    if (browser.dir.empty()) return 0;
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"WarbfuncsInspect";
    wc.lpfnWndProc = Window;
    if (!RegisterClassW(&wc)) return 2;
    HWND win = CreateWindowW(wc.lpszClassName, L"Warbfuncs Inspect", WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1230, 730, nullptr, nullptr, wc.hInstance, &browser);
    if (!win) return 2;
    // Before the first WM_SIZE both lists are one pixel high. Selecting a
    // row at that size scrolls it just outside the viewport.
    RECT client{};
    GetClientRect(win, &client);
    browser.Layout(client.right, client.bottom);
    if (!browser.Load()) {
        DestroyWindow(win);
        return 2;
    }
    ShowWindow(win, SW_SHOW);
    SetFocus(browser.query);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_F5) { browser.Load(); continue; }
            if (GetKeyState(VK_CONTROL) < 0) {
                if (msg.wParam == 'F') {
                    SetFocus(browser.query);
                    SendMessageW(browser.query, EM_SETSEL, 0, -1);
                    continue;
                }
                if (msg.wParam == 'C' && msg.hwnd != browser.query) { browser.CopyText(); continue; }
            }
        }
        if (!IsDialogMessageW(win, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    OleUninitialize();
    return 0;
}

}
