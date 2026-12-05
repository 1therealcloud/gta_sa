#pragma once

#include <stdlib.h>
#include <string.h>
#include "dma.h"

#define strcasecmp stricmp

inline int32 align4bytes(int32 value)
{
    return (value + 3) & ~3;
}

class CGeneral
{
public:
    static void SetRandomSeed(uint32 seed) { srand(seed); }
    static int32 GetRandomNumber16() { return rand() & 0xffff; }
    static int32 GetRandomNumber() { return rand(); }
    static bool GetRandomTrueFalse()
    {
        if (GetRandomNumber() < RAND_MAX / 2)
            return true;
        else
            return false;
    }
    static float GetRandomNumberInRange(float min, float max)
    {
        float num = GetRandomNumber() / 32767.0f;
        return (num * (max - min)) + min;
    }
    static int32 GetRandomNumberInRange(int32 min, int32 max)
    {
        float num = GetRandomNumber16() * (1.0f / 32768.0f);
        return (int32)(num * (max - min)) + min;
    }
    static float GetAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float GetRadianAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float LimitAngle(float fLimitAngle);
    static float LimitRadianAngle(float fLimitAngle);
    static float GetATanOfXY(float X, float Y);
    static uint16 GetNodeHeadingFromVector(float x, float y);
    static int faststrcmp(const char *pString1, const char *pString2) { return strcmp(pString1, pString2); }
    static int faststrncmp(const char *pString1, const char *pString2, UInt32 Num)
    {
        return strncmp(pString1, pString2, Num);
    }
    static int faststricmp(const char *pString1, const char *pString2) { return stricmp(pString1, pString2); }
    static bool SolveQuadratic(const float a, const float b, const float c, float &xminus, float &xplus);
};
