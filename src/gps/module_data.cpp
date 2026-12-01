// Module data and an unreconstructed callee that the gps.dll reconstruction references.
// The original translation units of these definitions are not established; this file only
// provides them so the comparison image links. Addresses come from
// scripts/compare-gps-registration.cjs.
#include "registration.h"

extern "C" {

// Provider tables. Their slot contents are not reconstructed yet.
// GLOBAL: GPS 0x208519b0
const GpsProviderTable GpsProviderBaseTable = { 0, 0 };

// GLOBAL: GPS 0x208519e4
const GpsProviderTable GpsProviderTableInstance = { 0, 0 };

// GLOBAL: GPS 0x2086eab0
unsigned int GpsAllocationContext;

// GLOBAL: GPS 0x2086eaa8
unsigned int GpsMultiplayerValue;

// GLOBAL: GPS 0x2086e9f0
GpsOwnedStorage* GpsLegacyStorage;

// GLOBAL: GPS 0x2086e9f8
GpsLegacyRecord GpsLegacyData;

// GLOBAL: GPS 0x2086e940
GpsLegacyRecord GpsLegacyRequest;

// Waypoint entries attached to the legacy request; the range ends at GpsLegacyRequest.
// GLOBAL: GPS 0x2086e140
unsigned char GpsLegacyRequestEntries[0x800];

// Legacy data update callback, not reconstructed yet.
// STUB: GPS 0x2086a520
void __stdcall GpsLegacyDataUpdate(unsigned int, unsigned int)
{
}

}
