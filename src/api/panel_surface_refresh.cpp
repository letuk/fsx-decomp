static int g_refreshingPanelSurface; // 2020e434

// 2012b7bd. Each registry member contributes its requested dimensions.
static void* __stdcall AccumulatePanelSurfaceSize(void* record, void* groupRecord)
{
    ClipWindowObserved* window = *static_cast<ClipWindowObserved**>(record);
    PanelPixelsObserved& pixels = static_cast<PanelSurfaceGroupObserved*>(groupRecord)->pixels;
    if (pixels.width <= window->surfaceWidth) pixels.width = window->surfaceWidth;
    if (pixels.height <= window->surfaceHeight) pixels.height = window->surfaceHeight;
    return NULL;
}

// 2012b7fc. Dimensions stay per window. Publish shared backing fields.
static void* __stdcall PublishPanelSurface(void* record, void* groupRecord)
{
    ClipWindowObserved* window = *static_cast<ClipWindowObserved**>(record);
    const PanelPixelsObserved& shared = static_cast<PanelSurfaceGroupObserved*>(groupRecord)->pixels;
    PanelPixelsObserved& target = *reinterpret_cast<PanelPixelsObserved*>(window->unknown78);
    target.format = shared.format;
    target.pixels = shared.pixels;
    target.pitch = shared.pitch;
    target.storageBytes = shared.storageBytes;
    return NULL;
}

struct PanelBitmapInfo {
    BITMAPINFOHEADER header;
    DWORD colors[256];
};
C_ASSERT(sizeof(PanelBitmapInfo) == 0x428);

static LONG DescribePanelBitmap(PanelPixelsObserved& pixels, PanelBitmapInfo& info)
{
    info.header.biSize = sizeof(info.header);
    info.header.biPlanes = 1;
    info.header.biWidth = (pixels.width + 3) & ~3L;
    info.header.biHeight = -pixels.height;
    switch (pixels.format) {
    case 6: info.header.biBitCount = 32; return 4;
    case 5: info.header.biBitCount = 24; return 3;
    case 3:
        info.header.biCompression = BI_BITFIELDS;
        info.colors[0] = 0xf800;
        info.colors[1] = 0x07e0;
        info.colors[2] = 0x001f;
        // Fall through to 16 bits per pixel.
    case 2: info.header.biBitCount = 16; return 2;
    default:
        pixels.format = 1;
        info.header.biBitCount = 8;
        for (DWORD i = 0; i < 256; ++i) {
            DWORD red = ((i >> 5) & 7) * 255 / 7;
            DWORD green = ((i >> 2) & 7) * 255 / 7;
            DWORD blue = (i & 3) * 255 / 3;
            info.colors[i] = (red << 16) | (green << 8) | blue;
        }
        return 1;
    }
}

static void RebuildPrivatePanelBitmap(PanelUpdateContextObserved* context,
    PanelPixelsObserved& pixels, PanelBitmapInfo& info, LONG bytesPerPixel, void* entry)
{
    if (context->link->bitmap != NULL) {
        DeleteObject(context->link->bitmap);
        context->link->bitmap = NULL;
        pixels.pixels = NULL;
    }
    if (entry == NULL && (context->window->flags & 0x40000000) == 0) {
        g_panelGraphicsNotificationPending = 0;
        void* graphics = GetGraphicsControllerSource();
        GraphicsClipSlot<GraphicsClipNotify>(graphics, 0x38)(graphics);
        entry = context->window->cachedGraphicsWindow;
    }
    if (entry != NULL && (context->window->flags & 0x10000000) != 0 &&
        GraphicsClipSlot<GraphicsClipFlag>(entry, 0x4c)(entry)) {
        DWORD index = GraphicsClipSlot<GraphicsClipIndex>(entry, 0x30)(entry);
        context->link->bitmapGraphicsIndex = index;
    } else {
        HDC dc = GetDC(NULL);
        HGDIOBJ* bitmap = &context->link->bitmap;
        if (*bitmap != NULL) {
            DeleteObject(*bitmap);
            *bitmap = NULL;
        }
        void* bits = NULL;
        *bitmap = CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&info), DIB_RGB_COLORS, &bits, NULL, 0);
        pixels.pixels = static_cast<BYTE*>(bits);
        pixels.pitch = info.header.biWidth * bytesPerPixel;
        pixels.storageBytes = pixels.height * pixels.pitch;
        memset(pixels.pixels, 0, pixels.storageBytes);
        ReleaseDC(NULL, dc);
    }
    ClipWindowObserved* window = context->window;
    typedef void (__stdcall *SurfaceCallback)(DWORD, ClipWindowObserved*, DWORD, DWORD);
    SurfaceCallback callback = *reinterpret_cast<SurfaceCallback*>(
        reinterpret_cast<BYTE*>(window) + 0x18);
    if (callback != NULL) callback(6, window, 0, 0);
    DispatchCallbackListSource(&g_mainWindowCommandCallbacks, 0x70, 0);
}

static LONG ClampPanelSurfaceAxis(LONG value, LONG minimum, LONG maximum)
{
    if (minimum != 0 && value < minimum) value = minimum;
    if (maximum != 0 && value > maximum) value = maximum;
    return value;
}

// 2012b9af.
extern "C" void __stdcall RefreshPanelSurfaceSource(PanelUpdateContextObserved* context)
{
    if (g_refreshingPanelSurface != 0) return;
    g_refreshingPanelSurface = 1;
    void* entry = context->window->cachedGraphicsWindow;
    RECT client;
    GetClientRect(context->windowHandle, &client);
    if (client.right < 0 || client.bottom < 0) {
        g_refreshingPanelSurface = 0;
        return;
    }
    PanelPixelsObserved* pixels = reinterpret_cast<PanelPixelsObserved*>(context->window->unknown78);
    LONG previousWidth = pixels->width, previousHeight = pixels->height, previousPitch = pixels->pitch;
    short previousFormat = pixels->format;
    pixels->width = client.right - client.left;
    pixels->height = client.bottom - client.top;
    ReadPanelSizeLimits(context);
    pixels = reinterpret_cast<PanelPixelsObserved*>(context->window->unknown78);
    pixels->width = ClampPanelSurfaceAxis(pixels->width,
        PanelGeometryField(context, 0x28), PanelGeometryField(context, 0x30));
    pixels->height = ClampPanelSurfaceAxis(pixels->height,
        PanelGeometryField(context, 0x2c), PanelGeometryField(context, 0x34));

    PanelSurfaceGroupObserved* group = NULL;
    if (context->window->regionUnionFlag != 0) {
        LONG clipWidth = PanelGeometryField(context, 0x18);
        LONG clipHeight = PanelGeometryField(context, 0x1c);
        group = FindPanelSurfaceGroup(context->window->regionUnionFlag);
        if (group == NULL) {
            g_refreshingPanelSurface = 0;
            return;
        }
        pixels = &group->pixels;
        previousHeight = pixels->height;
        previousPitch = pixels->pitch;
        previousFormat = pixels->format;
        pixels->width = pixels->height = 0;
        VisitCallbackArray(&group->windows, group, AccumulatePanelSurfaceSize, 0);
        if (pixels->width <= clipWidth) pixels->width = clipWidth;
        if (pixels->height <= clipHeight) pixels->height = clipHeight;
        DWORD maximumWidth, maximumHeight, depth;
        ReadPanelGraphicsLimits(context->window, &maximumWidth, &maximumHeight, &depth);
        pixels->format = depth == 16 ? 3 : 2;
    }
    PanelBitmapInfo info = { 0 };
    LONG bytesPerPixel = DescribePanelBitmap(*pixels, info);
    if (group == NULL) {
        if (pixels->width != previousWidth || pixels->height != previousHeight ||
            pixels->format != previousFormat ||
            (entry != NULL && GraphicsClipSlot<GraphicsClipIndex>(entry, 0x30)(entry) !=
                context->link->bitmapGraphicsIndex))
            RebuildPrivatePanelBitmap(context, *pixels, info, bytesPerPixel, entry);
    } else {
        pixels->pitch = info.header.biWidth * bytesPerPixel;
        if (PanelGeometryField(context->window, 0x18) != 0 &&
            (pixels->pitch != previousPitch || pixels->height != previousHeight || pixels->format != previousFormat)) {
            context->bitmapDrawPending = 0;
            pixels->pixels = reinterpret_cast<BYTE*>(0xdeadbeef);
        }
        VisitCallbackArray(&group->windows, group, PublishPanelSurface, 0);
    }
    g_refreshingPanelSurface = 0;
}
