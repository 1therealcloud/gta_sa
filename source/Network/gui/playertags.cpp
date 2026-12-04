#include "playertags.h"
#include "cmdprocs.h"
#include "fontrender.h"
#include "guibase.h"
#include "netapi.h"
#include "../../Core/Camera.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Animation/AnimManagerData.h"

#include <stdio.h>

CPlayerTags *pPlayerTags;

static const float s_distanceHeight = 0.0475f;
static const float s_heightLift = 0.2f;
static const float s_fillScale = 0.38461539f;

CPlayerTags::CPlayerTags()
{
}

CPlayerTags::~CPlayerTags()
{
}

void CPlayerTags::BeginHealthBar()
{
}

void CPlayerTags::EndHealthBar()
{
}

void CPlayerTags::BeginLabel()
{
}

void CPlayerTags::EndLabel()
{
}

static bool ProjectTag(const CVector *position, float distance, float *x, float *y)
{
    RwV3d point = {position->x, position->y, position->z + distance * s_distanceHeight + s_heightLift};
    float sx, sy;
    if (!GuiWorldToScreen(point, &sx, &sy))
        return false;
    *x = (float)(int)sx;
    *y = (float)(int)sy;
    return true;
}

void CPlayerTags::DrawHealthBar(const CVector *position, float health, float armour, float distance)
{
    float x, y;
    if (!ProjectTag(position, distance, &x, &y))
        return;
    if (health > 100.0f)
        health = 100.0f;
    if (armour > 100.0f)
        armour = 100.0f;

    // health sits under the armour bar when the player has armour
    float healthY = armour > 0.0f ? y + 8.0f : y;
    GuiDrawRect(x - 20.0f, healthY + 18.0f, 41.0f, 6.0f, 0xff000000);
    GuiDrawRect(x - 19.0f, healthY + 19.0f, 38.0f, 4.0f, 0xff4b0b14);
    GuiDrawRect(x - 19.0f, healthY + 19.0f, health * s_fillScale, 4.0f, 0xffb92228);
    if (armour > 0.0f)
    {
        GuiDrawRect(x - 20.0f, y + 18.0f, 41.0f, 6.0f, 0xff000000);
        GuiDrawRect(x - 19.0f, y + 19.0f, 38.0f, 4.0f, 0xff282828);
        GuiDrawRect(x - 19.0f, y + 19.0f, armour * s_fillScale, 4.0f, 0xffc8c8c8);
    }
}

void CPlayerTags::DrawLabel(const CVector *position, const char *text, DWORD color, float distance, BYTE drawStatus,
                            int status)
{
    float x, y;
    if (!ProjectTag(position, distance, &x, &y))
        return;
    SIZE size = pDefaultFont->MeasureSmallerText(text);
    RECT rect = {(LONG)x - size.cx / 2, (LONG)y + 17 - size.cy, (LONG)x + size.cx / 2 + 1, (LONG)y};
    pDefaultFont->RenderSmallerText(text, rect, color, TRUE);
    if (drawStatus && status == 2)
    {
        // paused badge left of the name, samp drew it with the SAMPAUX3 glyphs
        float bx = x - 22.0f - size.cx / 2.0f - 10.0f, by = y + 17.0f - size.cy;
        GuiDrawRect(bx, by, 10.0f, (float)size.cy, 0xff000000);
        GuiDrawRect(bx + 2.0f, by + 2.0f, 2.0f, size.cy - 4.0f, 0xffe3e1e3);
        GuiDrawRect(bx + 6.0f, by + 2.0f, 2.0f, size.cy - 4.0f, 0xffe3e1e3);
    }
}

// shared walk over visible remote players
template <typename F> static void ForEachTaggedPlayer(F draw)
{
    if (!pNetGame || !pNetGame->GetSettings()->bShowNameTags || !pPlayerTags)
        return;
    CPlayerPool *players = pNetGame->GetPlayerPool();
    if (!players || !FindPlayerPed())
        return;
    CVector camera = TheCamera.GetPosition();
    float drawDistance = pNetGame->GetSettings()->fNameTagDrawDistance;
    for (int id = 0; id <= players->GetLastPlayerId() && id < MAX_PLAYERS; id++)
    {
        CRemotePlayer *remote = players->GetSlotState((WORD)id) ? players->GetAt((WORD)id) : nullptr;
        if (!remote)
            continue;
        CPed *ped = (CPed *)remote->GetPlayerPed();
        if (!ped || !remote->GetState())
            continue;
        float distance = (ped->GetPosition() - camera).Magnitude();
        if (!(distance <= drawDistance))
            continue;
        RwV3d bone;
        ped->GetBonePosition(bone, BONETAG_HEAD, false);
        CVector position(bone.x, bone.y, bone.z);
        if (!CWorld::GetIsLineOfSightClear(camera, position, true, false, false, true, false, true, false))
            continue;
        draw(id, players, remote, position, distance);
    }
}

void ClientDrawPlayerTags()
{
    pPlayerTags->BeginHealthBar();
    ForEachTaggedPlayer([](int, CPlayerPool *, CRemotePlayer *remote, const CVector &position, float distance) {
        pPlayerTags->DrawHealthBar(&position, remote->GetReportedHealth(), remote->GetReportedArmour(), distance);
    });
    pPlayerTags->EndHealthBar();
}

void ClientDrawLabels()
{
    pPlayerTags->BeginLabel();
    ForEachTaggedPlayer([](int id, CPlayerPool *players, CRemotePlayer *remote, const CVector &position, float distance) {
        char name[64];
        sprintf_s(name, "%s (%d)", players->GetPlayerName((WORD)id), id);
        pPlayerTags->DrawLabel(&position, name, remote->GetPlayerColorAsARGB(), distance, pNetGame->ShowNameTagStatus(),
                               remote->IsPaused() ? 2 : 0);
    });
    pPlayerTags->EndLabel();
}
