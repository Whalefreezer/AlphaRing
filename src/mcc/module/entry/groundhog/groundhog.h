#pragma once

#include <groundhog.h>

#include "mcc/module/entry/entry.h"

extern EntrySet g_pGroundHogEntrySet;
inline EntrySet* GroundHogEntrySet() {return &g_pGroundHogEntrySet;};

// The hooks CModule installs. Those above (engine, render, world) were never switched on, so these have a set of their own.
extern EntrySet g_GroundHogSplitscreenEntrySet;
inline EntrySet* GroundHogSplitscreenEntrySet() {return &g_GroundHogSplitscreenEntrySet;};

#define GroundHogSplitscreenEntry(name, offset, returnType, pDetour, ...) \
    returnType pDetour(__VA_ARGS__); \
    typedef returnType (*pDetour##_t)(__VA_ARGS__); \
    ::Entry name(GroundHogSplitscreenEntrySet(), offset, pDetour, entry_feature); \
    returnType pDetour(__VA_ARGS__)

#define GroundHogEntry(name, offset, returnType, pDetour, ...) \
    returnType pDetour(__VA_ARGS__); \
    typedef returnType (*pDetour##_t)(__VA_ARGS__); \
    ::Entry name(GroundHogEntrySet(), offset, pDetour, entry_feature); \
    returnType pDetour(__VA_ARGS__)

