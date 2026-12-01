#ifndef GPS_REGISTRATION_H
#define GPS_REGISTRATION_H
// Provider, legacy data record and module interfaces shared by the gps.dll sources.
#include <stddef.h>

struct GpsProvider;
typedef unsigned int (__thiscall *GpsProviderRelease)(GpsProvider*);
typedef void (__stdcall *GpsLegacyCallback)(unsigned int eventCode, unsigned int argument);

struct GpsProviderTable {
    void* firstSlot;
    GpsProviderRelease release;
};

struct GpsOwnedStorage {
    int count;
    unsigned int capacity;
    unsigned short field08;
    unsigned short flags;
    void** entries;

    __forceinline void ReleaseBuffer();
};
typedef char GpsOwnedStorageSizeCheck[sizeof(GpsOwnedStorage) == 0x10 ? 1 : -1];

// The observed 24-byte provider layout.
struct GpsProvider {
    const GpsProviderTable* volatile table;
    unsigned int references;
    GpsOwnedStorage storage;

    unsigned int Release();
    __declspec(noinline) void ReleaseEntries();
};
typedef char GpsProviderSizeCheck[sizeof(GpsProvider) == 0x18 ? 1 : -1];

struct GpsLegacyRecord {
    unsigned int size;
    unsigned int field04;
    unsigned char reserved08[0x18];
    double field20;
    double field28;
    double field30;
    double field38;
    unsigned int field40;
    unsigned int field44;
    unsigned int field48;
    unsigned int field4c;
    unsigned char reserved50[0x30];
    double field80;
    unsigned char reserved88[8];
    double field90;
    double field98;
    double fielda0;
    unsigned int fielda8;
    void* waypointEntries;
};
typedef char GpsLegacyRecordSizeCheck[sizeof(GpsLegacyRecord) == 0xb0 ? 1 : -1];
typedef char GpsLegacyRecordPointerCheck[offsetof(GpsLegacyRecord, waypointEntries) == 0xac ? 1 : -1];

extern "C" {
__declspec(dllimport) void __stdcall PanelsOrdinal72(const char* name, void* provider);
__declspec(dllimport) void __stdcall PanelsOrdinal34(GpsLegacyRecord* record, unsigned int selector,
                                                      const char* name);
__declspec(dllimport) void __stdcall PanelsOrdinal38(const char* name);
__declspec(dllimport) void __stdcall ApiOrdinal232(unsigned int slot, GpsLegacyCallback callback);
__declspec(dllimport) void __stdcall ApiOrdinal231(unsigned int slot, GpsLegacyCallback callback);
__declspec(dllimport) void __stdcall ApiOrdinal106(unsigned int kind, unsigned int bytes,
                                                  void* output, unsigned int context);
__declspec(dllimport) void __stdcall ApiOrdinal108(void** allocation);
__declspec(dllimport) unsigned int __stdcall MultiplayerOrdinal4();
__declspec(noinline) void __stdcall DestroyGpsProvider(GpsProvider* provider);
extern const GpsProviderTable GpsProviderBaseTable;
extern const GpsProviderTable GpsProviderTableInstance;
extern unsigned int GpsAllocationContext;
extern unsigned int GpsMultiplayerValue;
extern GpsOwnedStorage* GpsLegacyStorage;
extern GpsLegacyRecord GpsLegacyData;
extern GpsLegacyRecord GpsLegacyRequest;
extern unsigned char GpsLegacyRequestEntries[];
__declspec(noinline) void __stdcall GpsLegacyDataLifecycle(unsigned int eventCode, unsigned int argument);
void __stdcall GpsLegacyDataUpdate(unsigned int eventCode, unsigned int argument);
}

#endif
