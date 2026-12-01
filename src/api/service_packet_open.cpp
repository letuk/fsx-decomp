struct ServiceOpenRequestObserved {
    ServicePacketHeaderObserved header;
    char name[0x100];
    DWORD reserved;
    DWORD versionFields[5];
};

struct ServiceOpenResponseObserved {
    DWORD length;
    DWORD version;
    DWORD type;
    char name[0x100];
    DWORD productVersion[4];
    DWORD protocolVersion[4];
    DWORD generation;
    DWORD trailing;
};

struct ServiceExceptionResponseObserved {
    DWORD length;
    DWORD version;
    DWORD type;
    DWORD exception;
    DWORD sequence;
    DWORD index;
};
C_ASSERT(sizeof(ServiceOpenRequestObserved) == 0x128);
C_ASSERT(offsetof(ServiceOpenRequestObserved, versionFields) == 0x114);
C_ASSERT(sizeof(ServiceOpenResponseObserved) == 0x134);
C_ASSERT(offsetof(ServiceOpenResponseObserved, generation) == 0x12c);
C_ASSERT(sizeof(ServiceExceptionResponseObserved) == 0x18);

extern "C" BYTE* __stdcall ConstructServicePacketClientSource(void*, DWORD); // 200ff057
extern "C" bool __stdcall ConfigureServicePacketClientSource(
    BYTE*, DWORD, const char*, const DWORD*); // 201003e2
extern "C" void __stdcall DestroyServicePacketClientSource(BYTE*); // 200ff859
extern "C" BYTE** __stdcall FindOrInsertServicePacketClientSlotSource(const DWORD*); // 2010c714
extern "C" DWORD __stdcall ReadServicePacketTransportGenerationSource(DWORD); // 2011639f
extern "C" void __stdcall MarkServicePacketTransportReadySource(DWORD); // 20116417
extern "C" void __stdcall SendServicePacketBufferSource(DWORD, void*, DWORD); // 2011628d

// 200f7d05. Sequence and index arrive in EDI and ESI in the original.
extern "C" void __stdcall SendServicePacketExceptionSource(
    DWORD clientId, DWORD exception, DWORD sequence, DWORD index)
{
    ServiceExceptionResponseObserved* response = static_cast<ServiceExceptionResponseObserved*>(
        AllocateServiceClientMemory(0, 0, sizeof(ServiceExceptionResponseObserved)));
    if (response == NULL) return;
    response->length = sizeof(*response);
    response->version = 4;
    response->type = 1;
    response->exception = exception;
    response->sequence = sequence;
    response->index = index;
    SendServicePacketBufferSource(clientId, response, sizeof(*response));
    if (g_servicePacketLogLevel < 4)
        LogServicePacketSource(clientId, 0x200,
            ">>>>>  EXCEPTION=%d, SendID=%d, Index=%d  <<<<<", exception, sequence, index);
}

// 200f7d7a. The request arrives in ECX in the original.
extern "C" void __stdcall OpenServicePacketClientSource(
    DWORD clientId, const ServicePacketHeaderObserved* packet)
{
    const ServiceOpenRequestObserved* request = reinterpret_cast<const ServiceOpenRequestObserved*>(packet);
    if (memchr(request->name, '\0', sizeof(request->name)) == NULL || request->reserved != 0) {
        SendServicePacketExceptionSource(clientId, 2, g_servicePacketSequence, 0x10);
        return;
    }
    if (g_servicePacketLogLevel < 2)
        LogServicePacketSource(0, 7, "Open: Version=0x%08X  Name=\"%s\"", packet->version, request->name);

    void* memory = AllocateServiceClientMemory(0, 0, 0x3d0);
    if (memory == NULL) return;
    BYTE* client = ConstructServicePacketClientSource(memory, clientId);
    if (client == NULL) return;
    if (!ConfigureServicePacketClientSource(client, packet->version, request->name, request->versionFields)) {
        DestroyServicePacketClientSource(client);
        HeapFree(g_privateHeap, 0, client);
        return;
    }
    *FindOrInsertServicePacketClientSlotSource(&clientId) = client;

    ServiceOpenResponseObserved* response = static_cast<ServiceOpenResponseObserved*>(
        AllocateServiceClientMemory(0, 0, sizeof(ServiceOpenResponseObserved)));
    if (response != NULL) {
        memset(response, 0, sizeof(*response));
        response->length = sizeof(*response);
        response->version = 4;
        response->type = 2;
        const char product[] = "Microsoft Flight Simulator X";
        memcpy(response->name, product, sizeof(product));
        response->productVersion[0] = 10;
        response->productVersion[2] = 0xf0c5;
        response->protocolVersion[0] = 10;
        response->protocolVersion[2] = 0xef4b;
        response->generation = ReadServicePacketTransportGenerationSource(clientId);
        SendServicePacketBufferSource(clientId, response, sizeof(*response));
    }
    MarkServicePacketTransportReadySource(clientId);
}
