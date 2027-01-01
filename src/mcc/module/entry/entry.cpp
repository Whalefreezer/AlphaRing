#include "entry.h"

#include <cassert>

#include <MinHook.h>

Entry::Entry(EntrySet* set, const AlphaRing::Offset& offset, void *pDetour, AlphaRing::Feature* feature) {
    m_pOriginal = nullptr;
    m_pDetour = pDetour;
    m_source = &offset;
    m_feature = feature;
    m_offset = 0;
    m_target = 0;

    if (feature != nullptr) feature->Add(offset);
    set->append(this);
}

bool Entry::update(__int64 hModule) {
    MH_STATUS status;

    if (hModule == 0) return false;

    remove();

    // an MCC build without its offset or one of its feature's (src/offsets/Offsets.h)
    if (auto missing = m_feature ? m_feature->Missing() : (m_source->found() ? nullptr : m_source)) {
        LOG_WARNING("[Offsets] not hooking {}{}{}: {} isn't in this build", m_source->name, m_feature ? " - " : "",
                    m_feature ? m_feature->Name() : "", missing->name);
        return false;
    }

    m_offset = m_source->value;
    m_target = m_offset + hModule;

    status = MH_CreateHook((void*)m_target, (void*)m_pDetour, (void**)&m_pOriginal);

    if (status != MH_OK) return false;

    status = MH_QueueEnableHook((void*)m_target); // EntrySet::update switches them on together

    if (status != MH_OK) return false;

    return true;
}

void Entry::remove() {
    if (m_target == 0) return;
    MH_RemoveHook((void*)m_target, true);
    m_target = 0;
    m_pOriginal = nullptr;
}

void EntrySet::append(Entry *entry) {
    assert(entryCount < MAX_ENTRY);
    entryArray[entryCount++] = entry;
}

bool EntrySet::update(__int64 hModule) {
    bool result = true;

    if (hModule == 0) return false;

    remove_hooks();
    for (int i = 0; i < entryCount; ++i) result &= entryArray[i]->update(hModule);

    if (auto status = MH_ApplyQueued(); status != MH_OK) {
        LOG_ERROR("Switching a game's hooks on: {}", MH_StatusToString(status));
        return false;
    }

    return result;
}

// Off together, then removed: one at a time, each would stop and resume every thread (src/hook/Hook.cpp).
void EntrySet::remove_hooks() {
    bool any = false;
    for (int i = 0; i < entryCount; ++i)
        if (entryArray[i]->m_target) any |= MH_QueueDisableHook((void*)entryArray[i]->m_target) == MH_OK;
    if (any) MH_ApplyQueued();
    for (int i = 0; i < entryCount; ++i) entryArray[i]->remove();
}

void EntrySet::remove() {
    remove_hooks();
    for (int i = 0; i < callbackCount; ++i) callbackArray[i]();
}

void EntrySet::on_remove(void (*callback)()) {
    assert(callbackCount < MAX_CALLBACK);
    callbackArray[callbackCount++] = callback;
}
