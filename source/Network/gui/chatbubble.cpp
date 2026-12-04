#include "chatbubble.h"
#include "label.h"
#include "netapi.h"
#include "../../Core/Camera.h"
#include "../../Core/player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Animation/AnimManagerData.h"

#include <string.h>

CChatBubble *pChatBubble;

// wraps at width chars on a space, hard break when the word is too long
static int FormatChatBubbleText(char *text, int width, int tolerance)
{
    int length = (int)strlen(text);
    int remaining = length, base = 0, cursor = width, rows = 1;
    while (remaining > width)
    {
        int boundary = width;
        while (boundary && text[base + boundary] != ' ')
            --boundary;
        if (cursor - base - boundary > tolerance)
        {
            if (length + 1 >= 256)
                return rows;
            memmove(text + cursor + 1, text + cursor, length - cursor + 1);
            text[cursor] = '\n';
            ++length;
            remaining -= width;
            base = cursor + 1;
            cursor = base + width;
        }
        else
        {
            base += boundary;
            text[base] = '\n';
            remaining -= boundary;
            cursor = base + width;
        }
        ++rows;
    }
    return rows;
}

CChatBubble::CChatBubble()
{
    memset(m_entries, 0, sizeof(m_entries));
}

void CChatBubble::Add(WORD player, const char *text, DWORD color, float drawDistance, int lifespan)
{
    if (player >= MAX_CHAT_BUBBLES)
        return;
    ChatBubbleEntry *entry = &m_entries[player];
    memset(entry, 0, sizeof(*entry));
    if (strlen(text) > 144)
        return;
    strcpy_s(entry->text, text);
    entry->rows = FormatChatBubbleText(entry->text, 36, 12);
    entry->color = (color >> 8) | 0xff000000;
    entry->drawDistance = drawDistance;
    entry->lifespan = (DWORD)lifespan;
    entry->created = GetTickCount();
    entry->active = TRUE;
}

void CChatBubble::Draw()
{
    CPlayerPed *local = FindPlayerPed();
    CPlayerPool *players = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!local || !players || !pLabel)
        return;
    DWORD now = GetTickCount();
    for (int player = 0; player < MAX_CHAT_BUBBLES; player++)
    {
        ChatBubbleEntry *entry = &m_entries[player];
        if (!entry->active)
            continue;
        if (now > entry->created + entry->lifespan)
        {
            entry->active = FALSE;
            continue;
        }
        CRemotePlayer *remote = players->GetSlotState((WORD)player) ? players->GetAt((WORD)player) : nullptr;
        CPed *ped = remote ? (CPed *)remote->GetPlayerPed() : nullptr;
        if (!ped)
            continue;
        if ((ped->GetPosition() - local->GetPosition()).Magnitude() > entry->drawDistance)
            continue;
        RwV3d bone;
        ped->GetBonePosition(bone, BONETAG_HEAD, false);
        float camDist = (ped->GetPosition() - TheCamera.GetPosition()).Magnitude();
        int extra = entry->rows - 1;
        CVector position(bone.x, bone.y,
                         bone.z + camDist * (extra * 0.0125f + 0.065f) + extra * 0.02f + 0.2f);
        pLabel->Draw(&position, entry->text, entry->color, TRUE, FALSE);
    }
}
