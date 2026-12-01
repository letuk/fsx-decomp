struct PanelInputMessage {
    HWND window;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    POINT point;
};
C_ASSERT(offsetof(PanelInputMessage, point) == 0x10);
static const UINT PanelMouseWheelMessage = 0x20a;
static const int PanelMouseWheelDelta = 120;

extern DWORD g_inputCursor; // 2020e078
extern DWORD g_inputHover; // 2020e074
extern BYTE g_inputSuppressPostprocessing; // 2020e084
extern "C" ClipWindowObserved* __cdecl GetAlternatePanelInputWindow(); // window.dll ordinal 23
extern "C" void __stdcall DispatchPanelContextClick(
    ClipGeometryLinkObserved*, const PanelInputMessage*, DWORD, DWORD); // 2012d08c

struct PanelInputHeader {
    HWND window;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
};

struct PanelInteractionContext {
    POINT relative;
    DWORD ownerWord;
    TimerInteractionObserved* record;
    POINT original;
    PanelInputHeader* header;
};
C_ASSERT(sizeof(PanelInteractionContext) == 0x1c);

// 20136e98. Original record in ECX, message in EAX and group on stack.
static bool DispatchCapturedPanelInput(TimerInteractionObserved* record,
    const PanelInputMessage* input, DWORD group)
{
    if (record == NULL) return false;
    PanelInputHeader header = { input->window, input->message, input->wParam, input->lParam };
    PanelInteractionContext context = {
        input->point, g_timerCaptureInputWord, record, input->point, &header
    };
    if (record->releaseOwner != NULL) {
        context.relative.x -= record->releaseOwner->bounds.left;
        context.relative.y -= record->releaseOwner->bounds.top;
        context.ownerWord = record->releaseOwner->contextWord;
    }
    DWORD flags = record->flags;
    if ((flags & 0x400) != 0) {
        g_inputSuppressPostprocessing = 1;
        if (header.message < 0x200 || header.message > 0x20d) return false;
        if (record->callback != NULL) record->callback(&context, 0x400);
        return true;
    }

    switch (header.message) {
    case WM_NCHITTEST: return flags != 0;
    case WM_MOUSEMOVE:
        if (g_timerActivityFirst == record) {
            if (record->callback != NULL) record->callback(&context, g_timerFirstCallbackArgument);
            g_timerFirstCountdown = g_timerFirstReload;
            memcpy(g_timerFirstCallbackContext, &context, sizeof(context));
            return true;
        }
        return DispatchTimerInteraction(record, 0x400000, 0, &context, 0, 3);
    case WM_LBUTTONDOWN: return DispatchTimerInteraction(record, 0x20000000, 0x800000, &context, 1, 2);
    case WM_LBUTTONUP: return DispatchTimerInteraction(record, 0x20000, 0, &context, 0, 2);
    case WM_LBUTTONDBLCLK: return DispatchTimerInteraction(record, 0x4000000, 0, &context, 0, 2);
    case WM_RBUTTONUP: return DispatchTimerInteraction(record, 0x80000, 0, &context, 0, 2);
    case WM_RBUTTONDBLCLK: return DispatchTimerInteraction(record, 0x10000000, 0, &context, 0, 2);
    case WM_MBUTTONDOWN: return DispatchTimerInteraction(record, 0x40000000, 0x1000000, &context, 1, 2);
    case WM_MBUTTONUP: return DispatchTimerInteraction(record, 0x40000, 0, &context, 0, 2);
    case WM_MBUTTONDBLCLK: return DispatchTimerInteraction(record, 0x8000000, 0, &context, 0, 2);
    case 0x468: return DispatchTimerInteraction(record, 0x100000, 0, &context, 0, 1);
    case WM_RBUTTONDOWN:
    case WM_NCRBUTTONDOWN: {
        if (header.message == WM_RBUTTONDOWN) {
            if (DispatchTimerInteraction(record, 0x80000000, 0x2000000, &context, 1, 2)) return true;
            if ((record->flags & 0x12000000) != 0) return false;
        }
        if (group == 0) return false;
        ClipWindowObserved* target = g_timerInputWindow;
        if (target != NULL && (target->flags & 0x100) != 0) target = GetAlternatePanelInputWindow();
        if (target != NULL && target->link != NULL && target->link->geometryLink != NULL)
            DispatchPanelContextClick(target->link->geometryLink, input, group, 1);
        return true;
    }
    case PanelMouseWheelMessage: {
        int delta = static_cast<short>(HIWORD(input->wParam));
        DWORD action = (flags & 0x6000) == 0 ? 0x20000000 : (delta > 0 ? 0x4000 : 0x2000);
        if ((flags & action) == 0) return false;
        int magnitude = delta < 0 ? -delta : delta;
        for (int offset = 0; offset < magnitude; offset += PanelMouseWheelDelta)
            DispatchTimerInteraction(context.record, action, 0, &context, 0, 3);
        return true;
    }
    default: return false;
    }
}

struct PanelInputHitGroup {
    RECT bounds;
    TimerInteractionObserved* records;
};
C_ASSERT(offsetof(PanelInputHitGroup, records) == 0x10);

static PanelInputHitGroup* FindPanelHitGroup(CallbackArrayObserved* groups,
    TimerInteractionObserved* records)
{
    for (int index = 0; index < groups->count; ++index) {
        PanelInputHitGroup* candidate =
            reinterpret_cast<PanelInputHitGroup*>(CallbackArrayRecord(groups, index));
        if (candidate->records == records) return candidate;
    }
    return NULL;
}

extern "C" char g_savedWindowLocation[]; // 2020d770

static void* AllocatePanelHitStorage(SIZE_T bytes)
{
    if (g_heapInitialized == 0) InitializeHeapManager();
    void* memory = HeapAlloc(g_privateHeap, 0, bytes);
    if (memory == NULL) {
        memory = HeapAlloc(g_privateHeap, 0, bytes);
        if (memory == NULL) {
            HMODULE module = g_languageModule;
            if (module == NULL) module = GetModuleHandleA(NULL);
            LoadStringA(module, 8, g_savedWindowLocation, MAX_PATH);
            MessageBoxA(NULL, g_savedWindowLocation, NULL, MB_ICONHAND);
            TerminateProcess(GetCurrentProcess(), 1);
        }
    }
    return memory;
}

C_ASSERT(sizeof(TimerReleaseOwnerObserved) == 0x20);

// 2013670f. The returned count includes the closing or terminating record.
extern "C" int __stdcall BuildPanelHitBounds(ClipWindowObserved* window,
    TimerInteractionObserved* records, LONG originX, LONG originY,
    RECT* groupBounds, DWORD contextWord, int update)
{
    int index = 0;
    for (; records[index].kind != 0 && records[index].kind != 3; ++index) {
        TimerInteractionObserved* record = &records[index];
        if (record->kind == 4) continue;
        TimerReleaseOwnerObserved* owner = record->releaseOwner;
        if (update == 0 || owner == NULL) {
            owner = static_cast<TimerReleaseOwnerObserved*>(AllocatePanelHitStorage(sizeof(*owner)));
            record->releaseOwner = owner;
            owner->hoverText = NULL;
        }
        RECT& bounds = owner->bounds;
        bounds.left = originX + record->x;
        bounds.top = originY + record->y;
        bounds.right = bounds.left + record->width + 1;
        bounds.bottom = bounds.top + record->height + 1;
        owner->originX = originX;
        owner->originY = originY;
        owner->contextWord = contextWord;

        if (groupBounds != NULL) {
            if (bounds.left < groupBounds->left) groupBounds->left = bounds.left;
            if (bounds.top < groupBounds->top) groupBounds->top = bounds.top;
            if (bounds.right > groupBounds->right) groupBounds->right = bounds.right;
            if (bounds.bottom > groupBounds->bottom) groupBounds->bottom = bounds.bottom;
        }
        if (record->kind == 1)
            index += BuildPanelHitBounds(window, record + 1, bounds.left, bounds.top,
                groupBounds, contextWord, update);

        RefreshPanelHoverText(window, reinterpret_cast<DWORD>(record));
    }
    return index + 1;
}

// 20136645. The original window arrives in EAX.
extern "C" int __stdcall RegisterPanelHitGroup(ClipWindowObserved* window,
    TimerInteractionObserved* records, LONG originX, LONG originY, DWORD contextWord, int update)
{
    if (window == NULL || window->link == NULL) return -1;
    ClipWindowLinkObserved* link = window->link;
    if (link->hoverNotificationWindow == NULL) CreatePanelHoverWindow(window);

    CallbackArrayObserved* groups = reinterpret_cast<CallbackArrayObserved*>(&link->field2c);
    PanelInputHitGroup* group = FindPanelHitGroup(groups, records);
    if (update == 0) {
        if (group != NULL) return -1;
        group = static_cast<PanelInputHitGroup*>(AppendCallbackArrayRecord(groups));
    } else {
        if (group == NULL || records->releaseOwner == NULL) return -1;
        originX = records->releaseOwner->originX;
        originY = records->releaseOwner->originY;
    }
    SetRect(&group->bounds, window->surfaceWidth, window->surfaceHeight, 0, 0);
    group->records = records;
    return BuildPanelHitBounds(window, records, originX, originY, &group->bounds, contextWord, update) != 0 ?
        0 : -1;
}

// 201362f6 / 146 and 20136317 / 147.
extern "C" int __stdcall AddPanelHitGroup(ClipWindowObserved* window,
    TimerInteractionObserved* records, LONG x, LONG y)
{
    return RegisterPanelHitGroup(window, records, x, y, 0, 0);
}

extern "C" int __stdcall RefreshPanelHitGroup(ClipWindowObserved* window,
    TimerInteractionObserved* records)
{
    return RegisterPanelHitGroup(window, records, 0, 0, records->releaseOwner->contextWord, 1);
}

// 20136339 / 186 and 2013635c / 187.
extern "C" int __stdcall AddPanelHitGroupWithContext(ClipWindowObserved* window,
    TimerInteractionObserved* records, LONG x, LONG y, DWORD contextWord)
{
    return RegisterPanelHitGroup(window, records, x, y, contextWord, 0);
}

extern "C" int __stdcall RefreshPanelHitGroupWithContext(ClipWindowObserved* window,
    TimerInteractionObserved* records, DWORD contextWord)
{
    return RegisterPanelHitGroup(window, records, 0, 0, contextWord, 1);
}

// 20136b21. Clear a published hover before disposing of its record.
static int ClearRemovedPanelHover(ClipWindowObserved* window, DWORD recordKey)
{
    int result = 0;
    if (g_currentPanelHover == recordKey) {
        if (g_activeClipWindow != NULL) result = SetPanelHoverRecord(g_activeClipWindow, 0);
        g_activeClipWindow = NULL;
        g_currentPanelHover = 0;
    }
    if (window != NULL) {
        ClipWindowLinkObserved* link = window->link;
        if (link == NULL) return -1;
        if (link->hoverRecord == recordKey) {
            result = SetPanelHoverRecord(window, 0);
            link->hoverRecord = 0;
        }
    }
    return result;
}

// 201368ce. The capture and repeat comparisons apply at each recursion entry.
extern "C" int __stdcall ReleasePanelHitBounds(ClipWindowObserved* window,
    TimerInteractionObserved* records)
{
    if (records == g_timerActivityFirst) EndTimerCaptureSource();
    if (records == g_timerActivitySecond) g_timerActivitySecond = NULL;

    int index = 0;
    for (; records[index].kind != 0 && records[index].kind != 3; ++index) {
        TimerInteractionObserved* record = &records[index];
        if (record->kind == 4) continue;
        ClearRemovedPanelHover(window, reinterpret_cast<DWORD>(record));
        TimerReleaseOwnerObserved* owner = record->releaseOwner;
        if (owner != NULL) FreePrivateHeapSlot(&owner->hoverText);
        if (record->releaseOwner != NULL) {
            HeapFree(g_privateHeap, 0, record->releaseOwner);
            record->releaseOwner = NULL;
        }
        if (record->kind == 1) index += ReleasePanelHitBounds(window, record + 1);
    }
    return index + 1;
}

// 20136ab8. The original window arrives in EAX.
extern "C" int __stdcall DestroyPanelHoverWindow(ClipWindowObserved* window)
{
    ClipWindowLinkObserved* link = window->link;
    if (link == NULL) return -1;
    DestroyWindow(link->hoverNotificationWindow);
    link->hoverNotificationWindow = NULL;
    link->hoverRecord = 0;
    return 0;
}

// 2013637b / 148. The original requires an attached link on a nonnull window.
extern "C" int __stdcall RemovePanelHitGroup(ClipWindowObserved* window,
    TimerInteractionObserved* records)
{
    if (window == NULL) return -1;
    CallbackArrayObserved* groups = reinterpret_cast<CallbackArrayObserved*>(&window->link->field2c);
    g_panelHoverReset = 1;
    PanelInputHitGroup* group = FindPanelHitGroup(groups, records);
    if (group == NULL) return -1;
    RemoveCallbackArrayRecord(groups, group);
    if (ReleasePanelHitBounds(window, records) == 0) return -1;
    if (groups->count == 0) DestroyPanelHoverWindow(window);
    return 0;
}

// 20136409 / 214. The first 80 bytes determine whether an update is needed.
extern "C" int __stdcall SetPanelHitHoverText(ClipWindowObserved* window,
    TimerInteractionObserved* record, const char* text)
{
    if (window == NULL || record == NULL || window->link == NULL || record->releaseOwner == NULL)
        return -1;

    TimerReleaseOwnerObserved* owner = record->releaseOwner;
    if (text == NULL) {
        if (owner->hoverText == NULL) return 0;
        FreePrivateHeapSlot(&owner->hoverText);
    } else {
        if (owner->hoverText != NULL && strncmp(text, static_cast<const char*>(owner->hoverText), 0x50) == 0)
            return 0;
        if (owner->hoverText == NULL) owner->hoverText = AllocatePanelHitStorage(0x51);
        CopyResolvedPath(static_cast<char*>(owner->hoverText), text, 0x51);
    }
    RefreshPanelHoverText(window, reinterpret_cast<DWORD>(record));
    return 0;
}

// The alternating cursor kinds distinguish the two directions of a wheel pair.
static int SelectPanelWheelRecord(const TimerInteractionObserved* records, int index, int delta)
{
    if ((records[index].flags & 0x8000) != 0) ++index;
    const TimerInteractionObserved& record = records[index];
    if ((record.flags & 0x6000) != 0 || (record.flags & 0x20000000) == 0) return index;
    if ((record.flags & 0x8000) != 0 || record.kind != 2 ||
        (record.cursorKind != 1 && record.cursorKind != 2)) return -1;
    if ((record.flags & 0x10000) != 0) delta = -delta;
    DWORD direction = delta < 0 ? 2 : 1;
    if (record.cursorKind == direction) return index;
    if (index == 0) return -1;

    bool next = records[index + 1].kind == 2 && records[index + 1].cursorKind == direction;
    bool previous = records[index - 1].kind == 2 && records[index - 1].cursorKind == direction;
    if (!previous) return next ? index + 1 : -1;
    if (!next) return index - 1;
    int distance = 1;
    while (distance < index) {
        const TimerInteractionObserved& prior = records[index - distance];
        DWORD expected = (distance & 1) != 0 ? direction : record.cursorKind;
        if (prior.kind != 2 || prior.cursorKind != expected) break;
        ++distance;
    }
    return (distance & 1) != 0 ? index + 1 : index - 1;
}

// 20137248. The last eligible hit wins within a group.
static void* __stdcall VisitPanelInputHitGroup(void* entry, void* argument)
{
    PanelInputHitGroup* group = static_cast<PanelInputHitGroup*>(entry);
    const PanelInputMessage* input = static_cast<const PanelInputMessage*>(argument);
    if (!PtInRect(&group->bounds, input->point)) return NULL;
    int depth = 0;
    int skippedDepth = 0;
    int selected = -1;
    DWORD inputGroup = 0;
    for (int index = 0; group->records[index].kind != 0; ++index) {
        TimerInteractionObserved* record = &group->records[index];
        if (record->kind == 3) {
            if (--depth < skippedDepth) skippedDepth = 0;
            continue;
        }
        if (record->kind == 1) ++depth;
        if (skippedDepth != 0 || (record->kind != 1 && record->kind != 2)) continue;
        if (record->releaseOwner == NULL || !PtInRect(&record->releaseOwner->bounds, input->point)) {
            if (record->kind == 1) skippedDepth = depth;
            continue;
        }
        selected = index;
        if (record->inputGroup != 0 || record->releaseOwner->hoverText != NULL)
            g_inputHover = reinterpret_cast<DWORD>(record);
        if (record->inputGroup != 0) inputGroup = record->inputGroup;
    }
    if (selected < 0) return NULL;
    TimerInteractionObserved* cursorRecord = input->message == WM_NCHITTEST ? NULL : &group->records[selected];
    if (input->message == PanelMouseWheelMessage)
        selected = SelectPanelWheelRecord(group->records, selected, static_cast<short>(HIWORD(input->wParam)));
    bool handled = selected >= 0 && DispatchCapturedPanelInput(&group->records[selected], input, inputGroup);
    if (cursorRecord != NULL && g_inputCursor == 0)
        g_inputCursor = ReadPanelInteractionCursor(cursorRecord);
    return handled ? group : NULL;
}

// 20137a2c. The first four DWORDs of the release owner also form a RECT.
static void UpdatePanelInputRepeat(ClipWindowObserved* window, POINT point)
{
    if (g_timerActivitySecond == NULL ||
        reinterpret_cast<DWORD>(window) != g_timerSavedRepeatInputWord) return;

    const RECT* bounds = reinterpret_cast<const RECT*>(g_timerActivitySecond->releaseOwner);
    if (bounds != NULL && PtInRect(bounds, point)) {
        POINT relative = { point.x - bounds->left, point.y - bounds->top };
        memcpy(g_timerSecondCallbackContext, &relative, sizeof(relative));
    } else {
        EndTimerRepeatSource();
    }
}

// 2013754f. The original receives hitWindow in EAX.
extern "C" int __stdcall DispatchPanelInput(ClipWindowObserved* window,
    const PanelInputMessage* input, TimerInteractionObserved* interaction,
    ClipWindowObserved* hitWindow)
{
    if (window == NULL || input == NULL || window->link == NULL) return 0;
    UINT message = input->message;
    ClipWindowLinkObserved* sourceLink = window->link;
    ClipWindowLinkObserved* hitLink = hitWindow != NULL ? hitWindow->link : NULL;
    g_inputCursor = 0;
    g_inputHover = 0;
    g_inputSuppressPostprocessing = 0;
    g_timerInputWindow = window;
    g_timerRepeatInputWord = reinterpret_cast<DWORD>(hitWindow);

    if (g_timerActivityFirst != NULL && window == g_timerCapturedInputWindow) {
        interaction = g_timerActivityFirst;
        g_timerCaptureInputWord = g_timerSavedCaptureInputWord;
    }
    bool handled = false;
    bool hitTest = message == WM_NCHITTEST;
    if (interaction != NULL) {
        DispatchCapturedPanelInput(interaction, input, interaction->inputGroup);
        if (!hitTest) g_inputCursor = ReadPanelInteractionCursor(interaction);
        handled = true;
    } else if (hitWindow != NULL) {
        if (!hitTest) UpdatePanelInputRepeat(hitWindow, input->point);
        if (hitLink != NULL)
            handled = VisitCallbackArray(reinterpret_cast<CallbackArrayObserved*>(&hitLink->field2c),
                const_cast<PanelInputMessage*>(input), VisitPanelInputHitGroup, 1) != NULL;
        // 20137a83.
        if (!hitTest && handled && g_inputSuppressPostprocessing == 0 &&
            g_timerActivitySecond != NULL &&
            reinterpret_cast<DWORD>(hitWindow) != g_timerSavedRepeatInputWord)
            EndTimerRepeatSource();
    } else if (!hitTest && g_timerActivitySecond != NULL && g_timerSavedRepeatInputWord != 0xffffffffu) {
        EndTimerRepeatSource();
    }

    g_timerInputWindow = NULL;
    g_timerRepeatInputWord = 0;
    bool rightClick = message == WM_RBUTTONDOWN || message == WM_NCRBUTTONDOWN;
    bool leftClick = message == WM_LBUTTONDOWN || message == WM_NCLBUTTONDOWN;
    if (!handled && (rightClick || leftClick)) {
        ClipWindowObserved* target = (window->flags & 0x100) != 0 ?
            GetAlternatePanelInputWindow() : window;
        if (target != NULL && target->link != NULL) {
            if (rightClick) {
                DispatchPanelContextClick(target->link->geometryLink, input, 0, 0);
                handled = true;
            } else if (input->wParam == 1 || input->wParam == 2) {
                if ((target->flags & 0x40000000) != 0)
                    SetActiveWindow(target->link->auxiliaryWindow);
                else if (g_mainWindowEvent != NULL)
                    g_mainWindowEvent(0x20007, reinterpret_cast<DWORD>(target), 0);
            }
        }
    }
    if (!hitTest && g_inputSuppressPostprocessing == 0) {
        if (sourceLink->inputCursor != g_inputCursor) {
            sourceLink->inputCursor = g_inputCursor;
            PostMessageA(sourceLink->window, WM_SETCURSOR, reinterpret_cast<WPARAM>(sourceLink->window), 1);
        }
        if (interaction == NULL) UpdatePanelHover(hitWindow, g_inputHover);
    }
    g_timerCaptureInputWord = 0;
    return handled;
}
