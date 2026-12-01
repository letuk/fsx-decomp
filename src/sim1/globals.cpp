// Module-level values that the reconstructed sim1 functions read and write.
// The original translation unit that defines them is not established; this file only
// collects their definitions so the comparison image links. Users declare them extern.

namespace sim1 {

// Loader-owned gravity value.
// GLOBAL: SIM1 0x20c7c180
double gravityAcceleration;

// High-alpha reference corrections published by the airplane model update.
// GLOBAL: SIM1 0x20c7b92c
double highAlphaReferenceXShift;

// GLOBAL: SIM1 0x20c7b934
double highAlphaReferenceMiddleShift;

// GLOBAL: SIM1 0x20c7b93c
double highAlphaReferenceZShift;

// Flap group coefficients published at sim1.dll 0x20c00840.
// GLOBAL: SIM1 0x20c7b948
double flapGroupYawCoefficient;

// GLOBAL: SIM1 0x20c7b950
double flapGroupRollCoefficient;

// GLOBAL: SIM1 0x20c7b958
double flapGroupPitchCoefficient;

// GLOBAL: SIM1 0x20c7b960
double firstWingFlapDrag;

// GLOBAL: SIM1 0x20c7b968
double secondWingFlapDrag;

// GLOBAL: SIM1 0x20c7b970
double firstInnerWingFlapLift;

// GLOBAL: SIM1 0x20c7b978
double secondInnerWingFlapLift;

// Wing lift terms consumed by the roll moment.
// GLOBAL: SIM1 0x20c7b980
double wingLiftMultiplierSum;

// GLOBAL: SIM1 0x20c7b988
double secondOuterWingLiftMultiplier;

// GLOBAL: SIM1 0x20c7b990
double secondInnerWingLiftMultiplier;

// GLOBAL: SIM1 0x20c7b998
double firstInnerWingLiftMultiplier;

// GLOBAL: SIM1 0x20c7b9a0
double firstOuterWingLiftMultiplier;

// GLOBAL: SIM1 0x20c7b9a8
double secondOuterWingLift;

// GLOBAL: SIM1 0x20c7b9b0
double secondInnerWingLift;

// GLOBAL: SIM1 0x20c7b9b8
double firstInnerWingLift;

// GLOBAL: SIM1 0x20c7b9c0
double firstOuterWingLift;

} // namespace sim1
