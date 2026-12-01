#include "heap_boundary.h"
#include "window_controller.h"
#include <malloc.h>
#include <stddef.h>
#include <string.h>

// API-side observations. The graphics receivers remain external.
extern "C" void* __cdecl GetGraphicsControllerSource(); // 200e1338, g2d.dll ordinal 4

template<class Method>
static Method GraphicsClipSlot(void* receiver, unsigned int byteOffset)
{
    void** table = *static_cast<void***>(receiver);
    return reinterpret_cast<Method>(table[byteOffset / sizeof(void*)]);
}

struct ClipGeometryObserved {
    BYTE unknown00[8];
    DWORD flags;
    BYTE unknown0c[0x24];
    LONG left, top;
    BYTE unknown38[0x44];
    LONG width, height;
};
struct ClipGeometryLinkObserved {
    BYTE unknown00[8];
    ClipGeometryObserved* geometry;
};
struct ClipWindowLinkObserved {
    HWND window;
    HWND auxiliaryWindow;
    HWND hoverNotificationWindow;
    ClipGeometryLinkObserved* geometryLink;
    DWORD contextState;
    DWORD hoverRecord;
    HGDIOBJ bitmap;
    DWORD bitmapGraphicsIndex;
    DWORD inputCursor;
    HRGN updateRegion;
    HRGN overlapRegion;
    DWORD field2c, field30;
    BYTE unknown34[0x10];
    void* allocation44;
};
struct ClipWindowObserved {
    DWORD unknown00;
    DWORD panelKind;
    DWORD flags;
    BYTE unknown0c[0x24];
    LONG left, top, width, height;
    BYTE unknown40[0x30];
    DWORD groupKey;
    DWORD regionUnionFlag;
    BYTE unknown78[4];
    LONG surfaceWidth, surfaceHeight;
    BYTE unknown84[0x14];
    ClipWindowLinkObserved* link;
    BYTE unknown9c[4];
    void* cachedGraphicsWindow;
    LONG relatedWidth, relatedHeight;
};
struct ClipWindowGroupObserved {
    ClipWindowObserved** entries;
    DWORD capacity;
    DWORD count;
    DWORD key;
};
C_ASSERT(offsetof(ClipGeometryObserved, left) == 0x30);
C_ASSERT(offsetof(ClipGeometryObserved, width) == 0x7c);
C_ASSERT(offsetof(ClipGeometryLinkObserved, geometry) == 8);
C_ASSERT(offsetof(ClipWindowLinkObserved, geometryLink) == 0xc);
C_ASSERT(offsetof(ClipWindowLinkObserved, bitmap) == 0x18);
C_ASSERT(offsetof(ClipWindowLinkObserved, inputCursor) == 0x20);
C_ASSERT(offsetof(ClipWindowLinkObserved, hoverRecord) == 0x14);
C_ASSERT(offsetof(ClipWindowLinkObserved, updateRegion) == 0x24);
C_ASSERT(offsetof(ClipWindowLinkObserved, overlapRegion) == 0x28);
C_ASSERT(offsetof(ClipWindowLinkObserved, allocation44) == 0x44);
C_ASSERT(offsetof(ClipWindowObserved, groupKey) == 0x70);
C_ASSERT(offsetof(ClipWindowObserved, width) == 0x38);
C_ASSERT(offsetof(ClipWindowObserved, surfaceWidth) == 0x7c);
C_ASSERT(offsetof(ClipWindowObserved, regionUnionFlag) == 0x74);
C_ASSERT(offsetof(ClipWindowObserved, link) == 0x98);
C_ASSERT(offsetof(ClipWindowObserved, cachedGraphicsWindow) == 0xa0);
C_ASSERT(offsetof(ClipWindowObserved, relatedWidth) == 0xa4);
C_ASSERT(sizeof(ClipWindowGroupObserved) == 0x10);

ClipWindowGroupObserved* g_clipWindowGroups; // 2020de34
DWORD g_clipWindowGroupCapacity; // 2020de38
DWORD g_clipWindowGroupCount; // 2020de3c
HRGN g_sharedClipRegionFirst; // 2020de40
HRGN g_sharedClipRegionSecond; // 2020de44
extern int g_messageQuitRequested; // 2020e044
extern ClipWindowObserved* g_activeClipWindow; // 2020e060
static int g_reorderingClipWindows; // 2020e2d8

// 2011da64. Original group receiver in ESI.
extern "C" void __stdcall PrependClipWindowInGroup(
    ClipWindowGroupObserved* group, ClipWindowObserved* window)
{
    for (DWORD i = 0; i < group->count; ++i) {
        if (group->entries[i] == window) return;
    }
    if (group->count != group->capacity) {
        for (DWORD i = group->count; i != 0; --i) group->entries[i] = group->entries[i - 1];
        group->entries[0] = window;
        ++group->count;
        return;
    }
    DWORD capacity = group->capacity + 15;
    void* memory;
    AllocatePrivateHeapMemory(1, capacity * sizeof(*group->entries), &memory, 0);
    ClipWindowObserved** entries = static_cast<ClipWindowObserved**>(memory);
    for (DWORD i = 0; i < group->count; ++i) entries[i + 1] = group->entries[i];
    entries[0] = window;
    if (group->entries != NULL) {
        HeapFree(g_privateHeap, 0, group->entries);
        group->entries = NULL;
    }
    ++group->count;
    group->entries = entries;
    group->capacity = capacity;
}

// 2011db97. Group keys are ordered from largest to smallest.
extern "C" void __stdcall RegisterClipWindow(ClipWindowObserved* window)
{
    DWORD slot = 0;
    for (; slot < g_clipWindowGroupCount; ++slot) {
        DWORD key = g_clipWindowGroups[slot].key;
        if (key == window->groupKey) {
            PrependClipWindowInGroup(&g_clipWindowGroups[slot], window);
            return;
        }
        if (key < window->groupKey) break;
    }
    if (g_clipWindowGroupCount == g_clipWindowGroupCapacity) {
        DWORD capacity = g_clipWindowGroupCapacity + 8;
        void* memory;
        AllocatePrivateHeapMemory(1, capacity * sizeof(ClipWindowGroupObserved), &memory, 0);
        ClipWindowGroupObserved* groups = static_cast<ClipWindowGroupObserved*>(memory);
        for (DWORD i = 0; i < g_clipWindowGroupCount; ++i) groups[i] = g_clipWindowGroups[i];
        if (g_clipWindowGroups != NULL) HeapFree(g_privateHeap, 0, g_clipWindowGroups);
        g_clipWindowGroupCapacity = capacity;
        g_clipWindowGroups = groups;
    }
    for (DWORD i = g_clipWindowGroupCount; i > slot; --i)
        g_clipWindowGroups[i] = g_clipWindowGroups[i - 1];
    ++g_clipWindowGroupCount;
    ClipWindowGroupObserved& group = g_clipWindowGroups[slot];
    group.entries = NULL;
    group.capacity = group.count = 0;
    group.key = window->groupKey;
    PrependClipWindowInGroup(&group, window);
}

// 2011dd5d. Unregister the first matching pointer, even if its key changed.
extern "C" void __stdcall UnregisterClipWindow(ClipWindowObserved* window)
{
    for (DWORD slot = 0; slot < g_clipWindowGroupCount; ++slot) {
        ClipWindowGroupObserved& group = g_clipWindowGroups[slot];
        for (DWORD index = 0; index < group.count; ++index) {
            if (group.entries[index] != window) continue;
            for (DWORD i = index + 1; i < group.count; ++i) group.entries[i - 1] = group.entries[i];
            if (--group.count != 0) return;
            if (group.entries != NULL) {
                HeapFree(g_privateHeap, 0, group.entries);
                group.entries = NULL;
            }
            for (DWORD i = slot + 1; i < g_clipWindowGroupCount; ++i)
                g_clipWindowGroups[i - 1] = g_clipWindowGroups[i];
            if (--g_clipWindowGroupCount != 0) return;
            if (g_clipWindowGroups != NULL) {
                HeapFree(g_privateHeap, 0, g_clipWindowGroups);
                g_clipWindowGroups = NULL;
            }
            g_clipWindowGroupCapacity = 0;
            if (g_sharedClipRegionFirst != NULL) {
                DeleteObject(g_sharedClipRegionFirst);
                g_sharedClipRegionFirst = NULL;
            }
            if (g_sharedClipRegionSecond != NULL) {
                DeleteObject(g_sharedClipRegionSecond);
                g_sharedClipRegionSecond = NULL;
            }
            return;
        }
    }
}

typedef DWORD (__thiscall *GraphicsClipIndex)(void*);
typedef void* (__thiscall *GraphicsClipLookup)(void*, DWORD);
typedef void (__thiscall *GraphicsClipWord)(void*, DWORD);
typedef bool (__thiscall *GraphicsClipFlag)(void*);
typedef HRGN (__thiscall *GraphicsClipRegion)(void*);
typedef void (__thiscall *GraphicsClipRect)(void*, RECT*);
typedef HWND (__thiscall *GraphicsClipWindow)(void*);
typedef void (__thiscall *GraphicsClipNotify)(void*);

// 2011ee18 / 262. Lookup is retried on future calls after a null result.
extern "C" DWORD __stdcall ReadClipWindowGraphicsIndex(ClipWindowObserved* window)
{
    if (window == NULL) return 0xffffffff;
    if (window->cachedGraphicsWindow == NULL) {
        ClipWindowLinkObserved* link = window->link;
        if (link == NULL || GetGraphicsControllerSource() == NULL) return 0xffffffff;
        void* graphics = GetGraphicsControllerSource();
        void* entry = GraphicsClipSlot<GraphicsClipLookup>(graphics, 0x20)(
            graphics, reinterpret_cast<DWORD>(link->window));
        if (entry == NULL) return 0xffffffff;
        GraphicsClipSlot<GraphicsClipWord>(entry, 0x50)(entry, reinterpret_cast<DWORD>(link->window));
        window->cachedGraphicsWindow = entry;
    }
    void* entry = window->cachedGraphicsWindow;
    return GraphicsClipSlot<GraphicsClipIndex>(entry, 0x30)(entry);
}

// 2011d836. Graphics slots are typed by the API call sites.
extern "C" void __cdecl RefreshControllerClipRegionsSource()
{
    HRGN scratch = CreateRectRgn(0, 0, 0, 0);
    void* graphics = GetGraphicsControllerSource();
    DWORD count = GraphicsClipSlot<GraphicsClipIndex>(graphics, 0xc)(graphics);
    for (DWORD index = 0; index < count; ++index) {
        graphics = GetGraphicsControllerSource();
        void* entry = GraphicsClipSlot<GraphicsClipLookup>(graphics, 0)(graphics, index);
        if (!GraphicsClipSlot<GraphicsClipFlag>(entry, 0x40)(entry)) continue;

        HRGN output = GraphicsClipSlot<GraphicsClipRegion>(entry, 0x5c)(entry);
        SetRectRgn(output, 0, 0, 0, 0);
        RECT base;
        GraphicsClipSlot<GraphicsClipRect>(entry, 0xc)(entry, &base);
        HRGN remaining = CreateRectRgnIndirect(&base);
        for (LONG groupIndex = static_cast<LONG>(g_clipWindowGroupCount - 1); groupIndex >= 0; --groupIndex) {
            ClipWindowGroupObserved* group = &g_clipWindowGroups[groupIndex];
            for (LONG itemIndex = static_cast<LONG>(group->count - 1); itemIndex >= 0; --itemIndex) {
                ClipWindowObserved* window = group->entries[itemIndex];
                ClipWindowLinkObserved* link = window->link;
                if (ReadClipWindowGraphicsIndex(window) != index || link == NULL ||
                    link->geometryLink == NULL) continue;

                DWORD flags = window->flags;
                if ((flags & 0x80000000) == 0 || (flags & 0x100) != 0) continue;
                const ClipGeometryObserved* geometry = link->geometryLink->geometry;
                LONG left = 0, top = 0;
                if ((geometry->flags & 0x60000000) == 0) {
                    left = geometry->left;
                    top = geometry->top;
                }
                LONG right = static_cast<LONG>(static_cast<DWORD>(left) + geometry->width);
                LONG bottom = static_cast<LONG>(static_cast<DWORD>(top) + geometry->height);
                if ((flags & 0x800) != 0) left = top = right = bottom = 0;
                SetRectRgn(scratch, left, top, right, bottom);
                if ((window->flags & 0x40004000) == 0)
                    CombineRgn(remaining, remaining, scratch, RGN_DIFF);
                if (window->regionUnionFlag != 0) CombineRgn(output, output, scratch, RGN_OR);
            }
        }
        RECT bounds;
        GetRgnBox(remaining, &bounds);
        GraphicsClipSlot<GraphicsClipRect>(entry, 0x64)(entry, &bounds);
        GraphicsClipSlot<GraphicsClipWord>(entry, 0x68)(entry, 1);
        HRGN boundsRegion = CreateRectRgnIndirect(&bounds);
        CombineRgn(output, output, boundsRegion, RGN_OR);
        DeleteObject(boundsRegion);
        DeleteObject(remaining);
    }
    DeleteObject(scratch);
}

// 2011d580. Each group is visited twice, first with flag 0x100 clear.
extern "C" void __cdecl ReorderClipWindows()
{
    if (g_messageQuitRequested != 0 || GetGraphicsControllerSource() == NULL ||
        g_clipWindowGroupCount == 0 || g_reorderingClipWindows != 0) return;
    g_reorderingClipWindows = 1;
    void* graphics = GetGraphicsControllerSource();
    DWORD count = GraphicsClipSlot<GraphicsClipIndex>(graphics, 0xc)(graphics);
    for (DWORD index = 0; index < count; ++index) {
        graphics = GetGraphicsControllerSource();
        void* entry = GraphicsClipSlot<GraphicsClipLookup>(graphics, 0)(graphics, index);
        if (!GraphicsClipSlot<GraphicsClipFlag>(entry, 0x40)(entry)) continue;
        HWND parent = GraphicsClipSlot<GraphicsClipWindow>(entry, 0x10)(entry);
        HDWP batch = BeginDeferWindowPos(1);
        HWND after = g_idleController->QueryField38() ? parent : NULL;
        if (g_sharedClipRegionFirst == NULL)
            g_sharedClipRegionFirst = CreateRectRgn(0, 0, 0, 0);
        else
            SetRectRgn(g_sharedClipRegionFirst, 0, 0, 0, 0);

        for (DWORD groupIndex = 0; groupIndex < g_clipWindowGroupCount; ++groupIndex) {
            ClipWindowGroupObserved* group = &g_clipWindowGroups[groupIndex];
            for (DWORD pass = 0; pass < 2; ++pass) {
                DWORD requiredFlag = pass * 0x100;
                for (DWORD itemIndex = 0; itemIndex < group->count; ++itemIndex) {
                    ClipWindowObserved* window = group->entries[itemIndex];
                    DWORD flags = window->flags;
                    if ((flags & 0x100) != requiredFlag || (flags & 0x80000000) == 0) continue;
                    ClipWindowLinkObserved* link = window->link;
                    if (GetParent(link->window) != parent) continue;
                    HWND child = link->window;
                    batch = DeferWindowPos(batch, child, after, 0, 0, 0, 0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    after = child;
                    if (window->regionUnionFlag != 0 || (window->flags & 0x4100) != 0) continue;

                    CombineRgn(link->overlapRegion, g_sharedClipRegionFirst, NULL, RGN_COPY);
                    RECT rect;
                    GetWindowRect(child, &rect);
                    MapWindowPoints(NULL, parent, reinterpret_cast<POINT*>(&rect), 2);
                    if ((window->flags & 0x800) != 0)
                        SetRectRgn(g_sharedClipRegionFirst, 0, 0, 0, 0);
                    else
                        SetRectRgn(g_sharedClipRegionFirst, rect.left, rect.top, rect.right, rect.bottom);
                    CombineRgn(g_sharedClipRegionFirst, g_sharedClipRegionFirst, link->overlapRegion, RGN_OR);
                }
            }
        }
        EndDeferWindowPos(batch);
    }
    g_reorderingClipWindows = 0;
}

// 2011d315 / 28. Both region paths share the scratch HRGN at 2020de40.
extern "C" void __stdcall AddClipWindowUpdateRectangle(
    ClipWindowObserved* window, const RECT* rect)
{
    if (window == NULL || (window->flags & 0x80000000) == 0 || window->link == NULL) return;
    ClipWindowLinkObserved* link = window->link;
    if (g_sharedClipRegionFirst == NULL)
        g_sharedClipRegionFirst = CreateRectRgn(0, 0, 0, 0);
    SetRectRgn(g_sharedClipRegionFirst, rect->left, rect->top, rect->right, rect->bottom);
    CombineRgn(link->updateRegion, link->updateRegion, g_sharedClipRegionFirst, RGN_OR);
}

// 2011d37f / 29. An existing entry at index zero still requests reordering.
extern "C" int __stdcall RaiseClipWindowInGroup(ClipWindowObserved* window)
{
    if (window == NULL || (window->flags & 0x1000) != 0) return -1;
    for (DWORD groupIndex = 0; groupIndex < g_clipWindowGroupCount; ++groupIndex) {
        ClipWindowGroupObserved& group = g_clipWindowGroups[groupIndex];
        if (group.key != window->groupKey) continue;
        for (DWORD index = 0; index < group.count; ++index) {
            if (group.entries[index] != window) continue;
            for (; index > 0; --index) group.entries[index] = group.entries[index - 1];
            group.entries[0] = window;
            ReorderClipWindows();
            return 0;
        }
    }
    return -1;
}

// 2011cec9 / 20. Releases the native window resources and link allocation.
extern "C" void __stdcall DestroyClipWindowLinks(ClipWindowObserved* window)
{
    if (window == NULL) return;
    if (g_activeClipWindow == window) g_activeClipWindow = NULL;
    ClipWindowLinkObserved* link = window->link;
    UnregisterClipWindow(window);
    if (link != NULL) {
        DestroyWindow(link->window);
        DestroyWindow(link->auxiliaryWindow);
        DeleteObject(link->updateRegion);
        DeleteObject(link->overlapRegion);
        if (link->allocation44 != NULL) {
            HeapFree(g_privateHeap, 0, link->allocation44);
            link->allocation44 = NULL;
        }
        link->field2c = 0;
        link->field30 = 0;
        if (window->link != NULL) {
            HeapFree(g_privateHeap, 0, window->link);
            window->link = NULL;
        }
    }
    if (g_messageQuitRequested == 0 && GetGraphicsControllerSource() != NULL) {
        ReorderClipWindows();
        void* graphics = GetGraphicsControllerSource();
        GraphicsClipSlot<GraphicsClipNotify>(graphics, 0x38)(graphics);
    }
}

static void OffsetPanelUpdateRegion(HRGN region, const ClipWindowObserved* window)
{
    OffsetRgn(region, static_cast<LONG>(0u - static_cast<DWORD>(window->left)),
        static_cast<LONG>(0u - static_cast<DWORD>(window->top)));
}

// 2011e6cb. The original window receiver is in ESI.
extern "C" void __stdcall RebuildPanelUpdateRegion(ClipWindowObserved* window)
{
    RECT graphicsBounds = {0, 0, 0, 0};
    if (window == NULL || window->link == NULL) return;
    ClipWindowLinkObserved* link = window->link;
    DWORD index = ReadClipWindowGraphicsIndex(window);
    if (index == 0xffffffff) return;
    void* graphics = GetGraphicsControllerSource();
    void* entry = GraphicsClipSlot<GraphicsClipLookup>(graphics, 0)(graphics, index);
    if ((window->flags & 0x20000000) != 0)
        GraphicsClipSlot<GraphicsClipRect>(entry, 0xc)(entry, &graphicsBounds);
    if (g_sharedClipRegionFirst == NULL)
        g_sharedClipRegionFirst = CreateRectRgn(0, 0, 0, 0);

    if (GraphicsClipSlot<GraphicsClipFlag>(entry, 0x14)(entry)) {
        LONG width = window->width, height = window->height;
        if ((window->flags & 0x20000000) != 0) {
            width = static_cast<LONG>(static_cast<DWORD>(graphicsBounds.right) - graphicsBounds.left);
            height = static_cast<LONG>(static_cast<DWORD>(graphicsBounds.bottom) - graphicsBounds.top);
        }
        SetRectRgn(link->updateRegion, 0, 0, width, height);
    } else {
        if (g_sharedClipRegionSecond == NULL) {
            g_sharedClipRegionSecond = CreateRectRgn(0, 0, 0, 0);
            if (g_sharedClipRegionSecond == NULL) return;
        }
        HRGN graphicsRegion = GraphicsClipSlot<GraphicsClipRegion>(entry, 0x5c)(entry);
        if (graphicsRegion != NULL) {
            CombineRgn(g_sharedClipRegionFirst, graphicsRegion, NULL, RGN_COPY);
            CombineRgn(g_sharedClipRegionSecond, graphicsRegion, NULL, RGN_COPY);
        }
        if ((window->flags & 0x20000000) == 0) {
            OffsetPanelUpdateRegion(g_sharedClipRegionFirst, window);
            OffsetPanelUpdateRegion(g_sharedClipRegionSecond, window);
        }
        CombineRgn(link->updateRegion, link->updateRegion, g_sharedClipRegionFirst, RGN_OR);
        if ((window->flags & 0x20000000) != 0) {
            LONG width = static_cast<LONG>(static_cast<DWORD>(graphicsBounds.right) - graphicsBounds.left);
            LONG height = static_cast<LONG>(static_cast<DWORD>(graphicsBounds.bottom) - graphicsBounds.top);
            SetRectRgn(g_sharedClipRegionFirst, 0, 0, width, height);
            CombineRgn(link->updateRegion, link->updateRegion, g_sharedClipRegionFirst, RGN_AND);
        } else {
            SetRectRgn(g_sharedClipRegionFirst, 0, 0, window->width, window->height);
            CombineRgn(link->updateRegion, link->updateRegion, g_sharedClipRegionFirst, RGN_AND);
            CombineRgn(link->updateRegion, g_sharedClipRegionSecond, link->updateRegion, RGN_AND);
        }
    }
    CombineRgn(g_sharedClipRegionFirst, link->overlapRegion, NULL, RGN_COPY);
    if ((window->flags & 0x20000000) == 0)
        OffsetPanelUpdateRegion(g_sharedClipRegionFirst, window);
    CombineRgn(link->updateRegion, link->updateRegion, g_sharedClipRegionFirst, RGN_DIFF);
}

struct PanelUpdateContextObserved {
    DWORD unknown00;
    HWND windowHandle;
    ClipWindowObserved* window;
    ClipWindowLinkObserved* link;
    BYTE unknown10[0x31];
    BYTE bitmapDrawPending;
    BYTE skipNextPaint;
    BYTE unknown43;
    DWORD contextField44;
};
C_ASSERT(sizeof(PanelUpdateContextObserved) == 0x48);
C_ASSERT(offsetof(PanelUpdateContextObserved, window) == 8);
C_ASSERT(offsetof(PanelUpdateContextObserved, bitmapDrawPending) == 0x41);
C_ASSERT(offsetof(PanelUpdateContextObserved, skipNextPaint) == 0x42);
struct PanelPixelsObserved {
    short format;
    BYTE unknown02[2];
    LONG width, height, pitch;
    DWORD unknown10;
    DWORD storageBytes;
    BYTE* pixels;
};
C_ASSERT(sizeof(PanelPixelsObserved) == 0x1c);
C_ASSERT(offsetof(PanelPixelsObserved, pixels) == 0x18);
extern "C" char g_configurationFile[];
extern "C" int __stdcall BeginGraphicsPanelUpdateSource(ClipWindowObserved*, DWORD, void*); // g2d ordinal 68
extern "C" void __stdcall EndGraphicsPanelUpdateSource(ClipWindowObserved*, DWORD); // g2d ordinal 69
extern "C" void __stdcall TransferPanelUpdateSource(
    ClipWindowObserved*, PanelPixelsObserved*, const PanelPixelsObserved*,
    const RECT*, const RECT*); // 2011f7d3
static DWORD g_usePartialPanelUpdate = 0xfffffffe; // 201f9958

// 2012d7ac. Original context in ECX, optional bounds in EAX and state on stack.
extern "C" void __stdcall PreparePanelUpdateTransfer(
    PanelUpdateContextObserved* context, const RECT* bounds, void* state)
{
    ClipWindowObserved* window = context->window;
    RECT destination, source;
    if (bounds == NULL) {
        destination.left = destination.top = source.left = source.top = 0;
        destination.right = window->width;
        destination.bottom = window->height;
        source.right = window->surfaceWidth;
        source.bottom = window->surfaceHeight;
    } else {
        destination.left = bounds->left > 0 ? bounds->left : 0;
        destination.top = bounds->top > 0 ? bounds->top : 0;
        destination.right = bounds->right < window->width ? bounds->right : window->width;
        destination.bottom = bounds->bottom < window->height ? bounds->bottom : window->height;
        source = destination;
    }
    if ((window->flags & 0x40000000) == 0) OffsetRect(&destination, window->left, window->top);
    window = context->window;
    TransferPanelUpdateSource(window, static_cast<PanelPixelsObserved*>(state),
        reinterpret_cast<const PanelPixelsObserved*>(reinterpret_cast<BYTE*>(window) + 0x78),
        &destination, &source);
}

// 2012d584. The original catches stack overflow only around the stack probe.
extern "C" void __fastcall RunPanelUpdateSource(PanelUpdateContextObserved* context)
{
    ClipWindowObserved* window = context->window;
    void* entry = window->cachedGraphicsWindow;
    if (entry == NULL) return;
    if (window->width != window->surfaceWidth || window->height != window->surfaceHeight) {
        typedef void (__thiscall *Fill)(void*, LONG, LONG, LONG, LONG, DWORD);
        LONG left = window->left, top = window->top, width = window->width, height = window->height;
        LONG right = static_cast<LONG>(static_cast<DWORD>(left) + width - 1);
        LONG bottom = static_cast<LONG>(static_cast<DWORD>(top) + height - 1);
        GraphicsClipSlot<Fill>(entry, 0x70)(entry, left, top, width, height, 0xff000000);
        GraphicsClipSlot<Fill>(entry, 0x70)(entry, left, top, width, 1, 0xffffffff);
        GraphicsClipSlot<Fill>(entry, 0x70)(entry, left, top, 1, height, 0xffffffff);
        GraphicsClipSlot<Fill>(entry, 0x70)(entry, left, bottom, width, 1, 0xffffffff);
        GraphicsClipSlot<Fill>(entry, 0x70)(entry, right, top, 1, height, 0xffffffff);
        return;
    }

    DWORD updateState[9]; // Opaque storage written through ordinal 68.
    if (BeginGraphicsPanelUpdateSource(window, 0, updateState) != 0) return;
    window = context->window;
    ClipWindowLinkObserved* link = window->link;
    bool partial = (window->flags & 0x40000000) == 0 && link != NULL;
    if (partial && g_usePartialPanelUpdate == 0xfffffffe) {
        g_usePartialPanelUpdate = GetPrivateProfileIntA("DISPLAY", "UsePartialPanelUpdate",
            -1, g_configurationFile);
    }
    if (partial && g_usePartialPanelUpdate != 0) {
        RebuildPanelUpdateRegion(context->window);
        DWORD bytes = GetRegionData(link->updateRegion, 0, NULL);
        if (bytes != 0) {
            RGNDATA* data;
            __try {
                data = static_cast<RGNDATA*>(_alloca(bytes));
            } __except (GetExceptionCode() == EXCEPTION_STACK_OVERFLOW ?
                EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
                _resetstkoflw();
                return;
            }
            if (GetRegionData(link->updateRegion, bytes, data) != 0 &&
                data->rdh.dwSize == 0x20 && data->rdh.iType == 1) {
                RECT bounds = {0, 0, 0, 0};
                GetRgnBox(link->updateRegion, &bounds);
                PreparePanelUpdateTransfer(context, &bounds, updateState);
            }
        }
    } else {
        PreparePanelUpdateTransfer(context, NULL, updateState);
    }
    EndGraphicsPanelUpdateSource(context->window, 0);
}
