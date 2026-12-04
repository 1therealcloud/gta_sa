#pragma once

#include <windows.h>

class CVector;

class CPlayerTags
{
public:
    CPlayerTags();
    ~CPlayerTags();

    void BeginHealthBar();
    void EndHealthBar();
    void DrawHealthBar(const CVector *position, float health, float armour, float distance);
    void BeginLabel();
    void EndLabel();
    // status 2 draws the paused badge
    void DrawLabel(const CVector *position, const char *text, DWORD color, float distance, BYTE drawStatus, int status);
};

// walk the player pool and draw tags, called once per frame by the gui
void ClientDrawPlayerTags();
void ClientDrawLabels();

extern CPlayerTags *pPlayerTags;
