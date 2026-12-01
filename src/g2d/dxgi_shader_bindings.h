#pragma once

struct G2dShaderBinding {
    std::string name;
    UINT bindPoint;
    UINT bindCount;
    UINT type;
    UINT constantBufferSize;
};
C_ASSERT(sizeof(G2dShaderBinding) == 0x2c);

struct G2dShaderBindingEntry {
    std::string key;
    G2dShaderBinding binding;
};
C_ASSERT(sizeof(G2dShaderBindingEntry) == 0x48);

struct G2dShaderBindings {
    DWORD count;
    DWORD capacity;
    short growth;
    WORD flags;
    G2dShaderBindingEntry* entries;
};
C_ASSERT(sizeof(G2dShaderBindings) == 0x10);
C_ASSERT(offsetof(G2dShaderBindings, entries) == 0x0c);

// A miss yields the insertion index.
// FUNCTION: G2D 0x206807c0
static DWORD FindG2dShaderBindingIndex(const G2dShaderBindings& bindings,
                                           const std::string& key)
{
    DWORD first = 0;
    DWORD last = bindings.count;
    while (first < last) {
        const DWORD middle = first + (last - first) / 2;
        if (bindings.entries[middle].key < key) first = middle + 1;
        else last = middle;
    }
    return first;
}

// The caller only reads the value during this lookup.
// FUNCTION: G2D 0x20680590
static const G2dShaderBinding* FindG2dShaderBinding(
    const G2dShaderBindings& bindings, const std::string& key)
{
    const DWORD index = FindG2dShaderBindingIndex(bindings, key);
    if (index == bindings.count || bindings.entries[index].key != key) return NULL;
    return &bindings.entries[index].binding;
}

static void FreeG2dShaderBindingEntries(G2dShaderBindingEntry* entries, DWORD count)
{
    for (DWORD i = 0; i < count; ++i) entries[i].~G2dShaderBindingEntry();
    void* storage = entries;
    FreeG2dHeapSlotBoundary(&storage);
}

static const DWORD kG2dShaderBindingLimit = 0x1c71c71;

// Growth for the shader collection initialized with flag 4.
// FUNCTION: G2D 0x20680880
static void GrowG2dShaderBindings(G2dShaderBindings& bindings)
{
    DWORD capacity = bindings.capacity ? bindings.capacity * 2 : bindings.growth;
    if (capacity > kG2dShaderBindingLimit) capacity = kG2dShaderBindingLimit;
    G2dShaderBindingEntry* entries = static_cast<G2dShaderBindingEntry*>(
        AllocateG2dWindowStorage(capacity * sizeof(*entries)));
    if (!entries) throw std::bad_alloc();
    DWORD copied = 0;
    try {
        for (; copied < bindings.count; ++copied)
            new (entries + copied) G2dShaderBindingEntry(bindings.entries[copied]);
    } catch (...) {
        FreeG2dShaderBindingEntries(entries, copied);
        throw;
    }
    if (bindings.entries && (bindings.flags & 1))
        FreeG2dShaderBindingEntries(bindings.entries, bindings.count);
    bindings.entries = entries;
    bindings.capacity = capacity;
    bindings.flags |= 1;
}

// Preserve the first value when the key is repeated.
// FUNCTION: G2D 0x20680710
static void InsertG2dShaderBinding(G2dShaderBindings& bindings,
                                       const G2dShaderBinding& binding)
{
    const DWORD index = FindG2dShaderBindingIndex(bindings, binding.name);
    if (index < bindings.count && bindings.entries[index].key == binding.name) return;
    if (bindings.count == kG2dShaderBindingLimit) throw std::bad_alloc();

    const G2dShaderBindingEntry entry = {binding.name, binding};
    if (bindings.count == bindings.capacity) GrowG2dShaderBindings(bindings);
    G2dShaderBindingEntry* entries = bindings.entries;
    new (entries + bindings.count) G2dShaderBindingEntry(entry);
    for (DWORD i = bindings.count; i > index; --i) {
        G2dShaderBindingEntry& right = entries[i];
        G2dShaderBindingEntry& left = entries[i - 1];
        right.key.swap(left.key);
        right.binding.name.swap(left.binding.name);
        std::swap(right.binding.bindPoint, left.binding.bindPoint);
        std::swap(right.binding.bindCount, left.binding.bindCount);
        std::swap(right.binding.type, left.binding.type);
        std::swap(right.binding.constantBufferSize, left.binding.constantBufferSize);
    }
    ++bindings.count;
}

static void ClearG2dShaderBindings(G2dShaderBindings& bindings)
{
    if (!bindings.entries || !(bindings.flags & 1)) return;
    FreeG2dShaderBindingEntries(bindings.entries, bindings.count);
    bindings.entries = NULL;
    bindings.capacity = bindings.count = 0;
}
