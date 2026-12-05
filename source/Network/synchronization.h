#pragma once

#include "../Maths/Vector.h"

#include <stdint.h>
#include <stddef.h>

// wire layouts must stay byte-identical to sa-mp 0.3.7

#pragma pack(push, 1)

struct NetQuaternion
{
    float w, x, y, z;
};
static_assert(sizeof(NetQuaternion) == 16, "NetQuaternion");

// packet ids (raknet user packets)
enum
{
    ID_NET_AUTH_KEY = 12,
    ID_NET_TIMESTAMP = 40,
    ID_NET_VEHICLE_SYNC = 200,
    ID_NET_RCON_COMMAND = 201,
    ID_NET_RCON_RESPONCE = 202,
    ID_NET_AIM_SYNC = 203,
    ID_NET_WEAPONS_UPDATE = 204,
    ID_NET_STATS_UPDATE = 205,
    ID_NET_BULLET_SYNC = 206,
    ID_NET_PLAYER_SYNC = 207,
    ID_NET_MARKERS_SYNC = 208,
    ID_NET_UNOCCUPIED_SYNC = 209,
    ID_NET_TRAILER_SYNC = 210,
    ID_NET_PASSENGER_SYNC = 211,
    ID_NET_SPECTATOR_SYNC = 212,
};

// player states
enum
{
    PLAYER_STATE_NONE = 0,
    PLAYER_STATE_ONFOOT = 1,
    PLAYER_STATE_DRIVER = 2,
    PLAYER_STATE_PASSENGER = 3,
    PLAYER_STATE_EXIT_VEHICLE = 4,
    PLAYER_STATE_ENTER_VEHICLE_DRIVER = 5,
    PLAYER_STATE_ENTER_VEHICLE_PASSENGER = 6,
    PLAYER_STATE_WASTED = 7,
    PLAYER_STATE_SPAWNED = 8,
    PLAYER_STATE_SPECTATING = 9,
};

// special actions
enum
{
    SPECIAL_ACTION_NONE = 0,
    SPECIAL_ACTION_DUCK = 1,
    SPECIAL_ACTION_USEJETPACK = 2,
    SPECIAL_ACTION_ENTER_VEHICLE = 3,
    SPECIAL_ACTION_EXIT_VEHICLE = 4,
    SPECIAL_ACTION_DANCE1 = 5,
    SPECIAL_ACTION_DANCE2 = 6,
    SPECIAL_ACTION_DANCE3 = 7,
    SPECIAL_ACTION_DANCE4 = 8,
    SPECIAL_ACTION_HANDSUP = 10,
    SPECIAL_ACTION_USECELLPHONE = 11,
    SPECIAL_ACTION_SITTING = 12,
    SPECIAL_ACTION_STOPUSECELLPHONE = 13,
    SPECIAL_ACTION_DRINK_BEER = 20,
    SPECIAL_ACTION_SMOKE_CIGGY = 21,
    SPECIAL_ACTION_DRINK_WINE = 22,
    SPECIAL_ACTION_DRINK_SPRUNK = 23,
    SPECIAL_ACTION_CUFFED = 24,
    SPECIAL_ACTION_CARRY = 25,
    SPECIAL_ACTION_URINATE = 68,
};

struct ONFOOT_SYNC_DATA
{
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;
    NetQuaternion quat;
    uint8_t byteHealth, byteArmour;
    uint8_t byteCurrentWeapon; // low 6 bits weapon, high 2 bits key bits
    uint8_t byteSpecialAction;
    CVector vecMoveSpeed, vecSurfOffsets;
    uint16_t wSurfInfo;
    uint32_t iCurrentAnimationID; // low word anim id, high word flags
};
static_assert(sizeof(ONFOOT_SYNC_DATA) == 68, "ONFOOT_SYNC_DATA");
static_assert(offsetof(ONFOOT_SYNC_DATA, vecPos) == 6, "ONFOOT_SYNC_DATA");
static_assert(offsetof(ONFOOT_SYNC_DATA, quat) == 18, "ONFOOT_SYNC_DATA");
static_assert(offsetof(ONFOOT_SYNC_DATA, byteHealth) == 34, "ONFOOT_SYNC_DATA");
static_assert(offsetof(ONFOOT_SYNC_DATA, vecMoveSpeed) == 38, "ONFOOT_SYNC_DATA");
static_assert(offsetof(ONFOOT_SYNC_DATA, vecSurfOffsets) == 50, "ONFOOT_SYNC_DATA");
static_assert(offsetof(ONFOOT_SYNC_DATA, iCurrentAnimationID) == 64, "ONFOOT_SYNC_DATA");

struct INCAR_SYNC_DATA
{
    uint16_t VehicleID, lrAnalog, udAnalog, wKeys;
    NetQuaternion quat;
    CVector vecPos, vecMoveSpeed;
    float fCarHealth;
    uint8_t bytePlayerHealth, bytePlayerArmour;
    uint8_t byteCurrentWeapon;
    uint8_t byteSirenOn, byteLandingGearState;
    uint16_t TrailerID;
    uint32_t fTrainSpeed; // float bits for trains, bike lean / hydra thrust otherwise
};
static_assert(sizeof(INCAR_SYNC_DATA) == 63, "INCAR_SYNC_DATA");
static_assert(offsetof(INCAR_SYNC_DATA, quat) == 8, "INCAR_SYNC_DATA");
static_assert(offsetof(INCAR_SYNC_DATA, vecPos) == 24, "INCAR_SYNC_DATA");
static_assert(offsetof(INCAR_SYNC_DATA, fCarHealth) == 48, "INCAR_SYNC_DATA");
static_assert(offsetof(INCAR_SYNC_DATA, TrailerID) == 57, "INCAR_SYNC_DATA");
static_assert(offsetof(INCAR_SYNC_DATA, fTrainSpeed) == 59, "INCAR_SYNC_DATA");

struct AIM_SYNC_DATA
{
    uint8_t byteCamMode;
    CVector vecAimf1;
    CVector vecAimPos;
    float fAimZ;
    uint8_t byteCamExtZoom : 6;
    uint8_t byteWeaponState : 2;
    uint8_t aspect_ratio;
};
static_assert(sizeof(AIM_SYNC_DATA) == 31, "AIM_SYNC_DATA");
static_assert(offsetof(AIM_SYNC_DATA, fAimZ) == 25, "AIM_SYNC_DATA");

struct TRAILER_SYNC_DATA
{
    uint16_t trailerID;
    CVector vecPos;
    NetQuaternion quat;
    CVector vecMoveSpeed, vecTurnSpeed;
};
static_assert(sizeof(TRAILER_SYNC_DATA) == 54, "TRAILER_SYNC_DATA");

struct PASSENGER_SYNC_DATA
{
    uint16_t VehicleID;
    uint8_t byteSeatID : 6;
    uint8_t byteDriveBy : 1;
    uint8_t byteCuffed : 1;
    uint8_t byteCurrentWeapon, bytePlayerHealth, bytePlayerArmour;
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;
};
static_assert(sizeof(PASSENGER_SYNC_DATA) == 24, "PASSENGER_SYNC_DATA");

struct UNOCCUPIED_SYNC_DATA
{
    uint16_t VehicleID;
    uint8_t byteSeatID;
    CVector vecRoll, vecDirection, vecPos, vecMoveSpeed, vecTurnSpeed;
    float fHealth;
};
static_assert(sizeof(UNOCCUPIED_SYNC_DATA) == 67, "UNOCCUPIED_SYNC_DATA");

struct BULLET_SYNC_DATA
{
    uint8_t byteHitType;
    uint16_t wHitID;
    CVector vecOrigin, vecHitPos, vecOffsets;
    uint8_t byteWeaponID;
};
static_assert(sizeof(BULLET_SYNC_DATA) == 40, "BULLET_SYNC_DATA");

struct SPECTATOR_SYNC_DATA
{
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;
};
static_assert(sizeof(SPECTATOR_SYNC_DATA) == 18, "SPECTATOR_SYNC_DATA");

// bullet hit types
enum
{
    BULLET_HIT_TYPE_NONE = 0,
    BULLET_HIT_TYPE_PLAYER = 1,
    BULLET_HIT_TYPE_VEHICLE = 2,
    BULLET_HIT_TYPE_OBJECT = 3,
    BULLET_HIT_TYPE_PLAYER_OBJECT = 4,
};

#pragma pack(pop)

// unpacked onfoot/incar health byte: high nibble health, low nibble armour, 15 means 100
inline uint8_t NetUnpackHealthNibble(uint8_t nibble)
{
    return nibble == 15 ? 100 : (uint8_t)(nibble * 7);
}
