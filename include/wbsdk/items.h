#pragma once

#include "wbsdk/addresses.h"
#include "wbsdk/types.h"

#include <cstdint>
#include <cstring>

namespace wbsdk {
namespace items {

inline int Count() {
    if (!wb::addr::kNumItemKinds) return 0;
    return *reinterpret_cast<const int*>(wb::addr::kNumItemKinds);
}

inline uint8_t* GetRaw(int itemNo) {
    int n = Count();
    if (itemNo < 0 || itemNo >= n || !wb::addr::kItemKindsPtr) return nullptr;
    auto* base = *reinterpret_cast<uint8_t**>(wb::addr::kItemKindsPtr);
    if (!base) return nullptr;
    return base + static_cast<size_t>(itemNo) * wb::addr::item_kind_off::kStride;
}

inline int FindById(const char* id) {
    if (!id || !id[0]) return -1;
    int n = Count();
    for (int i = 0; i < n; ++i) {
        uint8_t* raw = GetRaw(i);
        if (!raw) continue;
        const char* cur = wb::Field<wb::RglString>(raw, wb::addr::item_kind_off::kId).CStr();
        if (cur && std::strcmp(cur, id) == 0) return i;
    }
    return -1;
}

struct ItemKindView {
    uint8_t* raw = nullptr;

    explicit operator bool() const { return raw != nullptr; }

    const char* Id() const         { return raw ? wb::Field<wb::RglString>(raw, wb::addr::item_kind_off::kId).CStr() : ""; }
    const char* Name() const       { return raw ? wb::Field<wb::RglString>(raw, wb::addr::item_kind_off::kName).CStr() : ""; }
    const char* NamePlural() const { return raw ? wb::Field<wb::RglString>(raw, wb::addr::item_kind_off::kNamePlural).CStr() : ""; }

    uint64_t& Properties()   { return wb::Field<uint64_t>(raw, wb::addr::item_kind_off::kProperties); }
    uint64_t& Capabilities() { return wb::Field<uint64_t>(raw, wb::addr::item_kind_off::kCapabilities); }
    uint64_t& Modifiers()    { return wb::Field<uint64_t>(raw, wb::addr::item_kind_off::kModifiers); }
    int&      Value()        { return wb::Field<int>(raw, wb::addr::item_kind_off::kValue); }
    int&      HitPoints()    { return wb::Field<int>(raw, wb::addr::item_kind_off::kHitPoints); }
    int&      Difficulty()   { return wb::Field<int>(raw, wb::addr::item_kind_off::kDifficulty); }
    int&      SpeedRating()  { return wb::Field<int>(raw, wb::addr::item_kind_off::kSpeedRating); }
    int&      MissileSpeed() { return wb::Field<int>(raw, wb::addr::item_kind_off::kMissileSpeed); }
    int&      HeadArmor()    { return wb::Field<int>(raw, wb::addr::item_kind_off::kHeadArmor); }
    int&      BodyArmor()    { return wb::Field<int>(raw, wb::addr::item_kind_off::kBodyArmor); }
    int&      LegArmor()     { return wb::Field<int>(raw, wb::addr::item_kind_off::kLegArmor); }
    float&    Weight()       { return wb::Field<float>(raw, wb::addr::item_kind_off::kWeight); }
    int&      WeaponLength() { return wb::Field<int>(raw, wb::addr::item_kind_off::kWeaponLength); }
    int&      MaxAmmo()      { return wb::Field<int>(raw, wb::addr::item_kind_off::kMaxAmmo); }
    int&      ThrustDamage() { return wb::Field<int>(raw, wb::addr::item_kind_off::kThrustDamage); }
    int&      SwingDamage()  { return wb::Field<int>(raw, wb::addr::item_kind_off::kSwingDamage); }
    int&      Abundance()    { return wb::Field<int>(raw, wb::addr::item_kind_off::kAbundance); }

    int64_t GetSlot(int slot) const {
        return raw ? wb::SlotMgrGet(raw + wb::addr::item_kind_off::kSlotsMgr, slot) : 0;
    }
    void SetSlot(int slot, int64_t val) {
        if (raw) wb::SlotMgrSet(raw + wb::addr::item_kind_off::kSlotsMgr, slot, val);
    }
};

inline ItemKindView Get(int itemNo) { return ItemKindView{GetRaw(itemNo)}; }
inline ItemKindView GetById(const char* id) { return ItemKindView{GetRaw(FindById(id))}; }

} // namespace items
} // namespace wbsdk
