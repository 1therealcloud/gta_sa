#pragma once

#include "../Maths/Vector.h"
#include "netwire.h"

// wire layouts must stay byte-identical to sa-mp 0.3.7

// CVector is three packed floats inside every sync record
NET_WIRE_SIZE(CVector, 12);
NET_WIRE_OFFSET(CVector, x, 0);
NET_WIRE_OFFSET(CVector, y, 4);
NET_WIRE_OFFSET(CVector, z, 8);

#pragma pack(push, 1)

struct NetQuaternion
{
    float w, x, y, z;
};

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

// sa-mp packs zoom and weapon state by hand (zoom & 0x3f, weapon << 6), no bitfields on the wire
#define AIM_ZOOM_MASK 0x3F
#define AIM_WEAPONSTATE_SHIFT 6

struct AIM_SYNC_DATA
{
    uint8_t byteCamMode;
    CVector vecAimf1;
    CVector vecAimPos;
    float fAimZ;
    uint8_t byteZoomWeaponState; // bits 0-5 camera extended zoom, bits 6-7 weapon state
    uint8_t aspect_ratio;

    uint8_t GetCamExtZoom() const { return (uint8_t)(byteZoomWeaponState & AIM_ZOOM_MASK); }
    uint8_t GetWeaponState() const { return (uint8_t)(byteZoomWeaponState >> AIM_WEAPONSTATE_SHIFT); }
    void SetCamExtZoom(uint8_t zoom)
    {
        byteZoomWeaponState = (uint8_t)((byteZoomWeaponState & ~AIM_ZOOM_MASK) | (zoom & AIM_ZOOM_MASK));
    }
    void SetWeaponState(uint8_t state)
    {
        byteZoomWeaponState = (uint8_t)((byteZoomWeaponState & AIM_ZOOM_MASK) | ((state & 3) << AIM_WEAPONSTATE_SHIFT));
    }
};

struct TRAILER_SYNC_DATA
{
    uint16_t trailerID;
    CVector vecPos;
    NetQuaternion quat;
    CVector vecMoveSpeed, vecTurnSpeed;
};

// sa-mp: seat & 0x3f, drive-by 0x40, cuffed 0x80
#define PASSENGER_SEAT_MASK 0x3F
#define PASSENGER_DRIVEBY_BIT 0x40
#define PASSENGER_CUFFED_BIT 0x80

struct PASSENGER_SYNC_DATA
{
    uint16_t VehicleID;
    uint8_t byteSeatFlags; // bits 0-5 seat, bit 6 drive-by, bit 7 cuffed
    uint8_t byteCurrentWeapon, bytePlayerHealth, bytePlayerArmour;
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;

    uint8_t GetSeatID() const { return (uint8_t)(byteSeatFlags & PASSENGER_SEAT_MASK); }
    bool GetDriveBy() const { return (byteSeatFlags & PASSENGER_DRIVEBY_BIT) != 0; }
    bool GetCuffed() const { return (byteSeatFlags & PASSENGER_CUFFED_BIT) != 0; }
    void SetSeatFlags(uint8_t seat, bool driveBy, bool cuffed)
    {
        byteSeatFlags = (uint8_t)((seat & PASSENGER_SEAT_MASK) | (driveBy ? PASSENGER_DRIVEBY_BIT : 0) |
                                  (cuffed ? PASSENGER_CUFFED_BIT : 0));
    }
};

struct UNOCCUPIED_SYNC_DATA
{
    uint16_t VehicleID;
    uint8_t byteSeatID;
    CVector vecRoll, vecDirection, vecPos, vecMoveSpeed, vecTurnSpeed;
    float fHealth;
};

struct BULLET_SYNC_DATA
{
    uint8_t byteHitType;
    uint16_t wHitID;
    CVector vecOrigin, vecHitPos, vecOffsets;
    uint8_t byteWeaponID;
};

struct SPECTATOR_SYNC_DATA
{
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;
};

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

NET_WIRE_SIZE(NetQuaternion, 16);
NET_WIRE_OFFSET(NetQuaternion, w, 0);
NET_WIRE_OFFSET(NetQuaternion, x, 4);
NET_WIRE_OFFSET(NetQuaternion, y, 8);
NET_WIRE_OFFSET(NetQuaternion, z, 12);

NET_WIRE_SIZE(ONFOOT_SYNC_DATA, 68);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, lrAnalog, 0);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, udAnalog, 2);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, wKeys, 4);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, vecPos, 6);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, quat, 18);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, byteHealth, 34);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, byteArmour, 35);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, byteCurrentWeapon, 36);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, byteSpecialAction, 37);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, vecMoveSpeed, 38);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, vecSurfOffsets, 50);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, wSurfInfo, 62);
NET_WIRE_OFFSET(ONFOOT_SYNC_DATA, iCurrentAnimationID, 64);

NET_WIRE_SIZE(INCAR_SYNC_DATA, 63);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, VehicleID, 0);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, lrAnalog, 2);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, udAnalog, 4);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, wKeys, 6);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, quat, 8);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, vecPos, 24);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, vecMoveSpeed, 36);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, fCarHealth, 48);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, bytePlayerHealth, 52);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, bytePlayerArmour, 53);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, byteCurrentWeapon, 54);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, byteSirenOn, 55);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, byteLandingGearState, 56);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, TrailerID, 57);
NET_WIRE_OFFSET(INCAR_SYNC_DATA, fTrainSpeed, 59);

NET_WIRE_SIZE(AIM_SYNC_DATA, 31);
NET_WIRE_OFFSET(AIM_SYNC_DATA, byteCamMode, 0);
NET_WIRE_OFFSET(AIM_SYNC_DATA, vecAimf1, 1);
NET_WIRE_OFFSET(AIM_SYNC_DATA, vecAimPos, 13);
NET_WIRE_OFFSET(AIM_SYNC_DATA, fAimZ, 25);
NET_WIRE_OFFSET(AIM_SYNC_DATA, byteZoomWeaponState, 29);
NET_WIRE_OFFSET(AIM_SYNC_DATA, aspect_ratio, 30);

NET_WIRE_SIZE(TRAILER_SYNC_DATA, 54);
NET_WIRE_OFFSET(TRAILER_SYNC_DATA, trailerID, 0);
NET_WIRE_OFFSET(TRAILER_SYNC_DATA, vecPos, 2);
NET_WIRE_OFFSET(TRAILER_SYNC_DATA, quat, 14);
NET_WIRE_OFFSET(TRAILER_SYNC_DATA, vecMoveSpeed, 30);
NET_WIRE_OFFSET(TRAILER_SYNC_DATA, vecTurnSpeed, 42);

NET_WIRE_SIZE(PASSENGER_SYNC_DATA, 24);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, VehicleID, 0);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, byteSeatFlags, 2);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, byteCurrentWeapon, 3);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, bytePlayerHealth, 4);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, bytePlayerArmour, 5);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, lrAnalog, 6);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, udAnalog, 8);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, wKeys, 10);
NET_WIRE_OFFSET(PASSENGER_SYNC_DATA, vecPos, 12);

NET_WIRE_SIZE(UNOCCUPIED_SYNC_DATA, 67);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, VehicleID, 0);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, byteSeatID, 2);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, vecRoll, 3);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, vecDirection, 15);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, vecPos, 27);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, vecMoveSpeed, 39);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, vecTurnSpeed, 51);
NET_WIRE_OFFSET(UNOCCUPIED_SYNC_DATA, fHealth, 63);

NET_WIRE_SIZE(BULLET_SYNC_DATA, 40);
NET_WIRE_OFFSET(BULLET_SYNC_DATA, byteHitType, 0);
NET_WIRE_OFFSET(BULLET_SYNC_DATA, wHitID, 1);
NET_WIRE_OFFSET(BULLET_SYNC_DATA, vecOrigin, 3);
NET_WIRE_OFFSET(BULLET_SYNC_DATA, vecHitPos, 15);
NET_WIRE_OFFSET(BULLET_SYNC_DATA, vecOffsets, 27);
NET_WIRE_OFFSET(BULLET_SYNC_DATA, byteWeaponID, 39);

NET_WIRE_SIZE(SPECTATOR_SYNC_DATA, 18);
NET_WIRE_OFFSET(SPECTATOR_SYNC_DATA, lrAnalog, 0);
NET_WIRE_OFFSET(SPECTATOR_SYNC_DATA, udAnalog, 2);
NET_WIRE_OFFSET(SPECTATOR_SYNC_DATA, wKeys, 4);
NET_WIRE_OFFSET(SPECTATOR_SYNC_DATA, vecPos, 6);

// unpacked onfoot/incar health byte: high nibble health, low nibble armour, 15 means 100
inline uint8_t NetUnpackHealthNibble(uint8_t nibble)
{
    return nibble == 15 ? 100 : (uint8_t)(nibble * 7);
}
