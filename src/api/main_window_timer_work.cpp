typedef void (WINAPI *TimerInteractionCallback)(void*, DWORD);

struct TimerReleaseOwnerObserved {
    RECT bounds;
    LONG originX, originY;
    DWORD contextWord;
    void* hoverText;
};

struct TimerInteractionObserved {
    DWORD kind;
    LONG x, y, width, height;
    DWORD cursorKind;
    DWORD inputGroup;
    DWORD flags;
    DWORD eventCode;
    TimerInteractionCallback callback;
    TimerReleaseOwnerObserved* releaseOwner;
};
C_ASSERT(offsetof(TimerInteractionObserved, callback) == 0x24);
C_ASSERT(offsetof(TimerInteractionObserved, releaseOwner) == 0x28);
C_ASSERT(sizeof(TimerInteractionObserved) == 0x2c);

extern TimerInteractionObserved* g_timerActivityFirst; // 2020e068
extern TimerInteractionObserved* g_timerActivitySecond; // 2020e08c
extern HWND g_timerCaptureWindow; // 2020e070
extern DWORD g_timerFirstCallbackArgument; // 2020e06c
extern DWORD g_timerSecondFlags; // 2020d890
extern DWORD g_timerSecondInitialDelay; // 2020d464
extern DWORD g_timerSecondCountdown; // 201f995c
extern DWORD g_timerSecondReload; // 2020d34c
extern DWORD g_timerFirstCountdown; // 201f7120
extern DWORD g_timerFirstReload; // 2020d898
extern BYTE g_timerFirstCallbackContext[0x1c]; // 2020d89c
extern BYTE g_timerSecondCallbackContext[0x1c]; // 2020d874
extern TimerInteractionObserved* g_timerFirstCallbackRecord; // 2020d8a8
extern int g_cursorSuppressed; // 201f7160
extern "C" void __cdecl EndTimerCaptureSource(); // 20137891
extern "C" void __cdecl EndTimerRepeatSource(); // 201379d1
extern "C" void __stdcall BeginTimerCaptureSource(
    TimerInteractionObserved*, void*, DWORD); // 201378f2
extern "C" void __stdcall BeginTimerRepeatSource(
    TimerInteractionObserved*, DWORD, void*); // 20137988

static DWORD ReadPanelPointerKeys()
{
    static const struct { int key; DWORD normal; DWORD swapped; } keys[] = {
        { VK_LBUTTON, 1, 2 }, { VK_RBUTTON, 2, 1 }, { VK_MBUTTON, 0x10, 0 },
        { 0x05, 0x20, 0 }, { 0x06, 0x40, 0 }, // XBUTTON1/2 are absent from the retained SDK headers.
        { VK_CONTROL, 8, 0 }, { VK_SHIFT, 4, 0 }
    }; // 200f3188
    bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
    DWORD down = 0;
    for (unsigned int i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        if (GetAsyncKeyState(keys[i].key) < 0)
            down |= swapped && keys[i].swapped != 0 ? keys[i].swapped : keys[i].normal;
    }
    return down;
}

// 20137a9a. GetAsyncKeyState reports the physical mouse buttons.
extern "C" void __stdcall ReconcileTimerInteraction(int releaseWithoutButtons)
{
    if (g_timerActivityFirst == NULL && g_timerActivitySecond == NULL) return;
    DWORD down = ReadPanelPointerKeys();
    if (g_timerActivityFirst != NULL && GetCapture() != g_timerCaptureWindow)
        EndTimerCaptureSource();
    if (releaseWithoutButtons != 0 && g_timerActivityFirst != NULL && (down & 0x13) == 0)
        EndTimerCaptureSource();
    if (g_timerActivitySecond != NULL) {
        DWORD flags = g_timerSecondFlags;
        if (((flags & 0x20000000) != 0 && (down & 1) == 0) ||
            ((flags & 0x40000000) != 0 && (down & 0x10) == 0) ||
            ((flags & 0x80000000) != 0 && (down & 2) == 0)) {
            EndTimerRepeatSource();
        }
    }
}

// 20136d48. Only AL of the original result is defined.
extern "C" bool __stdcall DispatchTimerInteraction(TimerInteractionObserved* record,
    DWORD flags, DWORD captureFlags, void* context, BYTE beginRepeat, DWORD eventSource)
{
    if ((record->flags & captureFlags) != 0)
        BeginTimerCaptureSource(record, context, captureFlags);
    if ((record->flags & flags) == 0) return false;

    DWORD event = record->eventCode;
    if (event == 0) {
        if (record->callback != NULL) record->callback(context, flags);
    } else if (((event >= 0x10000 && event <= 0x10547) ||
                (event >= 0x11000 && event <= 0x1ffff) || event - 0x1000 <= 0x700) &&
               g_mainWindowEvent != NULL) {
        g_mainWindowEvent(event, 0, eventSource);
    }
    if (beginRepeat != 0 && (record->flags & 0x200000) != 0)
        BeginTimerRepeatSource(record, flags, context);
    return true;
}

// 20137b6b. Countdown dispatch tests the value before decrementing.
extern "C" void __cdecl ProcessMainWindowTimerWork()
{
    ReconcileTimerInteraction(0);
    if (g_timerActivitySecond != NULL) {
        if (g_timerSecondInitialDelay != 0) {
            --g_timerSecondInitialDelay;
            g_timerSecondCountdown = g_timerSecondReload;
        } else if (g_timerSecondCountdown-- == 0) {
            DispatchTimerInteraction(g_timerActivitySecond, g_timerSecondFlags,
                0, g_timerSecondCallbackContext, 0, 2);
            g_timerSecondCountdown = g_timerSecondReload;
        }
    }
    if (g_timerActivityFirst != NULL && (g_timerActivityFirst->flags & 0x1000) != 0 &&
        g_timerFirstCountdown-- == 0) {
        TimerInteractionCallback callback = g_timerFirstCallbackRecord->callback;
        if (callback != NULL) callback(g_timerFirstCallbackContext, g_timerFirstCallbackArgument);
        g_timerFirstCountdown = g_timerFirstReload;
    }
    g_cursorSuppressed = 100;
}

extern ClipWindowObserved* g_timerInputWindow; // 2020e07c
extern ClipWindowObserved* g_timerCapturedInputWindow; // 2020d8bc
extern DWORD g_timerCaptureInputWord; // 2020e088
extern DWORD g_timerSavedCaptureInputWord; // 2020d8b8
extern DWORD g_timerRepeatInputWord; // 2020e080
extern DWORD g_timerSavedRepeatInputWord; // 2020d894

static void DispatchTimerInteractionRelease(TimerInteractionObserved* record)
{
    if ((record->flags & 0x800) != 0 && record->releaseOwner != NULL) {
        struct {
            DWORD first, second, ownerWord;
            TimerInteractionObserved* record;
            BYTE unknown10[0xc];
        } context;
        context.first = 0;
        context.second = 0;
        context.ownerWord = record->releaseOwner->contextWord;
        context.record = record;
        DispatchTimerInteraction(record, 0x800, 0, &context, 0, 0);
    }
}

// 20137891. Dispatch while the capture record is still published.
extern "C" void __cdecl EndTimerCaptureSource()
{
    if (g_timerActivityFirst == NULL) return;
    DispatchTimerInteractionRelease(g_timerActivityFirst);
    g_timerActivityFirst = NULL;
    ReleaseCapture();
}

// 201379d1.
extern "C" void __cdecl EndTimerRepeatSource()
{
    if (g_timerActivitySecond == NULL) return;
    DispatchTimerInteractionRelease(g_timerActivitySecond);
    g_timerActivitySecond = NULL;
}

// 201378f2. Original record and context arrive in ECX and EDX.
extern "C" void __stdcall BeginTimerCaptureSource(
    TimerInteractionObserved* record, void* context, DWORD flags)
{
    ClipWindowObserved* window = g_timerInputWindow;
    if (record != NULL && window != NULL &&
        (g_timerActivityFirst != record || g_timerCapturedInputWindow != window)) {
        g_timerActivityFirst = record;
        g_timerFirstCallbackArgument = flags;
        DWORD inputWord = g_timerCaptureInputWord;
        memcpy(g_timerFirstCallbackContext, context, sizeof(g_timerFirstCallbackContext));
        g_timerCapturedInputWindow = window;
        ClipWindowLinkObserved* link = window->link;
        g_timerFirstReload = 1;
        g_timerFirstCountdown = 1;
        g_timerSavedCaptureInputWord = inputWord;
        g_timerCaptureWindow = NULL;
        if (link != NULL) {
            g_timerCaptureWindow = link->window;
            SetCapture(g_timerCaptureWindow);
        }
    }
    EndTimerRepeatSource();
}

// 20137988. Original record and flags arrive in EAX and ECX.
extern "C" void __stdcall BeginTimerRepeatSource(
    TimerInteractionObserved* record, DWORD flags, void* context)
{
    if (record == NULL) return;
    g_timerSecondFlags = flags;
    memcpy(g_timerSecondCallbackContext, context, sizeof(g_timerSecondCallbackContext));
    g_timerActivitySecond = record;
    g_timerSavedRepeatInputWord = g_timerRepeatInputWord;
    g_timerSecondInitialDelay = 10;
    g_timerSecondReload = 1;
}
