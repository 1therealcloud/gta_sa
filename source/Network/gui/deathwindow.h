#pragma once

#include <windows.h>

class CGuiFont;

#define MAX_DISP_DEATH_MESSAGES 5

struct DeathWindowEntry
{
    char killer[25];
    char victim[25];
    DWORD killerColor;
    DWORD victimColor;
    BYTE weapon;
};

class CDeathWindow
{
public:
    BOOL m_bEnabled;
    DeathWindowEntry m_entries[MAX_DISP_DEATH_MESSAGES];
    int m_nLongestNickWidth;
    int m_nWeaponWidth, m_nWeaponHeight;
    CGuiFont *m_pFont;
    CGuiFont *m_pWeaponFont;
    CGuiFont *m_pWeaponBackgroundFont;

    CDeathWindow();
    ~CDeathWindow();

    void ResetFonts();
    void PushBack();
    void AddMessage(const char *killer, const char *victim, DWORD killerColor, DWORD victimColor, BYTE weapon);
    void AddEntry(const char *killer, const char *victim, DWORD killerColor, DWORD victimColor, BYTE weapon)
    {
        AddMessage(killer, victim, killerColor, victimColor, weapon);
    }
    void ToggleEnabled() { m_bEnabled = !m_bEnabled; }
    void Draw();

    static const char *GetWeaponSpriteId(BYTE weapon);

private:
    void DrawText(const char *text, int x, int y, DWORD color);
    void DrawWeaponSprite(const char *glyph, int x, int y, DWORD color);
};

extern CDeathWindow *pDeathWindow;
