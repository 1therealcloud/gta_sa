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
    // SAMPAUX3 glyphs for the paused badge over player tags, made on first use
    BOOL m_bAuxiliaryFontsInitialized;
    CGuiFont *m_pAuxiliaryFont;
    CGuiFont *m_pAuxiliaryBackgroundFont;

    CDeathWindow();
    ~CDeathWindow();

    void ResetFonts();
    void CreateAuxiliaryFonts();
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
    void DrawText(const char *text, RECT rect, DWORD color, int format);
    void DrawWeaponSprite(const char *glyph, RECT rect, DWORD color);
    SIZE GetWeaponSpriteRectSize();
};

extern CDeathWindow *pDeathWindow;
