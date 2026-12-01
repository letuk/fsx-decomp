#include "registration.h"

extern "C" {

// FUNCTION: GPS 0x20855f20
void __cdecl RegisterGpsProvider()
{
    GpsProvider* allocation;
    ApiOrdinal106(1, sizeof(GpsProvider), &allocation, GpsAllocationContext);
    GpsProvider* const provider = allocation;
    if (provider == 0)
        return;

    provider->table = &GpsProviderBaseTable;
    provider->table = &GpsProviderTableInstance;
    provider->storage.entries = 0;
    provider->storage.count = 0;
    provider->storage.capacity = 0;
    provider->storage.field08 = 5;
    provider->storage.flags = 4;
    provider->references = 1;
    PanelsOrdinal72("FS9GPS", provider);
    provider->table->release(provider);
    ApiOrdinal231(0x10, GpsLegacyDataLifecycle);
    ApiOrdinal231(2, GpsLegacyDataUpdate);
    GpsMultiplayerValue = MultiplayerOrdinal4();
}

// FUNCTION: GPS 0x20855fb0
void __cdecl UnregisterGpsProvider()
{
    PanelsOrdinal72("FS9GPS", 0);
    ApiOrdinal232(2, GpsLegacyDataUpdate);
    ApiOrdinal232(0x10, GpsLegacyDataLifecycle);
}
}

void GpsOwnedStorage::ReleaseBuffer()
{
    void* allocation = entries;
    if (allocation != 0 && (flags & 1) != 0 && capacity != 0) {
        count = count > 0 ? 0 : count;
        ApiOrdinal108(&allocation);
        flags |= 1;
        entries = 0;
        capacity = 0;
    }
}

// FUNCTION: GPS 0x208561b0
void GpsProvider::ReleaseEntries()
{
    for (int index = 0; index < storage.count; ++index) {
        void* entry = storage.entries[index];
        ApiOrdinal108(&entry);
    }
    storage.count = 0;
}

struct GpsStorageCleanup {
    GpsOwnedStorage* storage;

    __forceinline ~GpsStorageCleanup() { storage->ReleaseBuffer(); }
};

// FUNCTION: GPS 0x208560e0
void __stdcall DestroyGpsProvider(GpsProvider* provider)
{
    provider->table = &GpsProviderTableInstance;
    GpsStorageCleanup cleanup = { &provider->storage };
    (void)cleanup;
    provider->ReleaseEntries();
}

// FUNCTION: GPS 0x2086a4c0
extern "C" __declspec(noinline) void __cdecl ReleaseGpsLegacyStorageBody(GpsOwnedStorage* storage)
{
    storage->ReleaseBuffer();
    void* allocation = storage;
    ApiOrdinal108(&allocation);
}

// The original caller passes the pointer in ESI and expects it back in EAX.
extern "C" __declspec(naked) void ReleaseGpsLegacyStorage()
{
    __asm {
        push esi
        call ReleaseGpsLegacyStorageBody
        add esp, 4
        mov eax, esi
        ret
    }
}

// FUNCTION: GPS 0x2086aa10
extern "C" __declspec(noinline) void __fastcall InitializeGpsLegacyDataBody(
    GpsLegacyRecord* record, unsigned int, void* entries)
{
    record->field20 = 0.0;
    record->field04 = 0;
    record->field28 = 0.0;
    record->field40 = 0;
    record->field30 = 0.0;
    record->field44 = 0;
    record->field38 = 0.0;
    record->field48 = 0;
    record->field80 = 0.0;
    record->field4c = 0;
    record->field90 = 0.0;
    record->fielda8 = 0;
    record->field98 = 0.0;
    record->fielda0 = 0.0;
    record->size = sizeof(GpsLegacyRecord);
    record->waypointEntries = entries;
}

// The original initializer receives its record in EAX and pops one stack argument.
extern "C" __declspec(naked) void InitializeGpsLegacyData()
{
    __asm {
        mov ecx, eax
        jmp InitializeGpsLegacyDataBody
    }
}

// FUNCTION: GPS 0x2086a380
void __stdcall GpsLegacyDataLifecycle(unsigned int eventCode, unsigned int)
{
    if (eventCode == 0x36) {
        GpsOwnedStorage* storage = GpsLegacyStorage;
        if (storage == 0) {
            GpsOwnedStorage* allocation;
            ApiOrdinal106(1, sizeof(GpsOwnedStorage), &allocation, GpsAllocationContext);
            storage = allocation;
            if (storage != 0) {
                storage->flags = 4;
                storage->entries = 0;
                storage->count = 0;
                storage->capacity = 0;
                storage->field08 = 5;
            }
            GpsLegacyStorage = storage;
        }

        // The original reads the initialized storage directly after allocation.
        void* entries = storage->entries;
        __asm {
            push entries
            mov eax, offset GpsLegacyData
            call InitializeGpsLegacyData
        }

        GpsLegacyRequest.field20 = 0.0;
        GpsLegacyRequest.field28 = 0.0;
        GpsLegacyRequest.field30 = 0.0;
        GpsLegacyRequest.size = sizeof(GpsLegacyRecord);
        GpsLegacyRequest.field38 = 0.0;
        GpsLegacyRequest.field04 = 0;
        GpsLegacyRequest.field80 = 0.0;
        GpsLegacyRequest.field40 = 0;
        GpsLegacyRequest.field90 = 0.0;
        GpsLegacyRequest.field44 = 0;
        GpsLegacyRequest.field98 = 0.0;
        GpsLegacyRequest.field48 = 0;
        GpsLegacyRequest.fielda0 = 0.0;
        GpsLegacyRequest.field4c = 0;
        GpsLegacyRequest.fielda8 = 0;
        GpsLegacyRequest.waypointEntries = GpsLegacyRequestEntries;
        GpsLegacyDataUpdate(0, 0);
        PanelsOrdinal34(&GpsLegacyData, 0x26, "FS2002 GPS DATA");
        PanelsOrdinal34(&GpsLegacyRequest, 0x26, "FS2002 GPS DATA REQUEST");
    } else if (eventCode == 0x37) {
        PanelsOrdinal38("FS2002 GPS DATA REQUEST");
        PanelsOrdinal38("FS2002 GPS DATA");
        GpsOwnedStorage* const storage = GpsLegacyStorage;
        if (storage != 0) {
            __asm {
                mov esi, storage
                call ReleaseGpsLegacyStorage
            }
            GpsLegacyStorage = 0;
        }
    }
}

// FUNCTION: GPS 0x20856050
unsigned int GpsProvider::Release()
{
    const unsigned int remaining = --references;
    if (remaining == 0) {
        DestroyGpsProvider(this);
        void* allocation = this;
        ApiOrdinal108(&allocation);
    }
    return remaining;
}
