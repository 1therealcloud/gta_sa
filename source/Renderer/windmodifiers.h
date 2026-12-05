// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

#define NUM_WINDMODIFIERS 16
// RegisterOne keeps only modifiers this near the camera
#define WINDMODIFIER_REGISTER_RANGE 200.0f
// a helicopter's rotor wash (FindWindModifier): it reaches HELI_HEIGHT_RANGE above and below a point HELI_HEIGHT_OFFSET
// under the rotor, at full strength out to HELI_FULL_DIST and fading to nothing over the next HELI_FADE_DIST, scaled by
// HELI_STRENGTH. Real names unknown
#define WINDMODIFIER_HELI_HEIGHT_OFFSET 15.0f
#define WINDMODIFIER_HELI_HEIGHT_RANGE 40.0f
#define WINDMODIFIER_HELI_RANGE 50.0f
#define WINDMODIFIER_HELI_FULL_DIST 20.0f
#define WINDMODIFIER_HELI_FADE_DIST 30.0f  // WINDMODIFIER_HELI_RANGE - WINDMODIFIER_HELI_FULL_DIST
#define WINDMODIFIER_HELI_STRENGTH 0.2f

class CWindModifier
{
public:
    // the modifier's Type
    enum
    {
        EMPTY,
        HELI,
    };

    CVector Coors;  // 0x0
    Int32 Type;  // 0xc
    float Multiplier;  // 0x10
};

class CWindModifiers
{
public:
    static Int32 Number;
    static CWindModifier Array[NUM_WINDMODIFIERS];

    static void Update() { Number = 0; }
    static void RegisterOne(CVector Coors, Int32 Type, float Multiplier);
    static bool FindWindModifier(CVector Coors, float *pX, float *pY);
};
