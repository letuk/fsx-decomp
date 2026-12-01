#include <windows.h>
typedef BOOL (WINAPI *DiskSpaceQuery)(LPCSTR, PULARGE_INTEGER,
                                          PULARGE_INTEGER, PULARGE_INTEGER);
extern "C" DiskSpaceQuery g_diskSpaceQuery;
extern "C" BOOL WINAPI DiskSpaceFallback(LPCSTR, PULARGE_INTEGER,
                                               PULARGE_INTEGER, PULARGE_INTEGER);
extern "C" BOOL WINAPI ResolveDiskSpaceQuery(LPCSTR path,
    PULARGE_INTEGER available, PULARGE_INTEGER total, PULARGE_INTEGER freeBytes)
{
    HMODULE module = GetModuleHandleA("KERNEL32");
    DiskSpaceQuery query = reinterpret_cast<DiskSpaceQuery>(
        GetProcAddress(module, "GetDiskFreeSpaceExA"));
    if (query != NULL) {
        BOOL result = query(path, available, total, freeBytes);
        if (!result && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED) {
            g_diskSpaceQuery = DiskSpaceFallback;
            return DiskSpaceFallback(path, available, total, freeBytes);
        }
        g_diskSpaceQuery = query;
        return result;
    }
    g_diskSpaceQuery = DiskSpaceFallback;
    return DiskSpaceFallback(path, available, total, freeBytes);
}
