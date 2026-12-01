#include "heap_boundary.h"
HANDLE g_privateHeap = NULL;
int g_heapInitialized = 0;
int g_heapInitCallCount = 0;
HINSTANCE g_errorResourceInstance = NULL;
char g_heapErrorText[260] = {0};
