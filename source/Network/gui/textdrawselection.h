#pragma once

#include <windows.h>

// RPC_ClickTextDraw, 0xffff when the player cancels, set by the netcode
typedef void (*TextDrawClickProc)(WORD textDrawId);

class CTextDrawSelection
{
public:
    BOOL m_bEnabled;
    WORD m_wHoveredId;
    DWORD m_dwHoverColor;
    TextDrawClickProc m_pClickProc;

    CTextDrawSelection();

    // color is rgba as sent by SelectTextDraw
    void Enable(DWORD color);
    void Disable();
    BOOL IsActive() { return m_bEnabled; }
    void ResetTextDraws();
    void UpdateHovered();
    void SendNotification();
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Process();
    void SetClickHandler(TextDrawClickProc proc) { m_pClickProc = proc; }
};

extern CTextDrawSelection *pTextDrawSelection;
