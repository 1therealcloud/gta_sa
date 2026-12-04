#include "deathwindow.h"
#include "fontrender.h"
#include "guibase.h"

#include <string.h>

CDeathWindow *pDeathWindow;

// samp ships gtaweap3.ttf for the weapon icons
static const char s_weaponFontFace[] = "GTAWEAPON3";

CDeathWindow::CDeathWindow()
    : m_bEnabled(TRUE), m_nLongestNickWidth(0), m_nWeaponWidth(0), m_nWeaponHeight(0), m_pFont(nullptr),
      m_pWeaponFont(nullptr), m_pWeaponBackgroundFont(nullptr)
{
    memset(m_entries, 0, sizeof(m_entries));
    ResetFonts();
}

CDeathWindow::~CDeathWindow()
{
    delete m_pFont;
    delete m_pWeaponFont;
    delete m_pWeaponBackgroundFont;
}

void CDeathWindow::ResetFonts()
{
    delete m_pFont;
    delete m_pWeaponFont;
    delete m_pWeaponBackgroundFont;
    int height = FontGetDeathWindowHeight();
    m_pFont = new CGuiFont;
    m_pFont->Create(FontGetFace(), height, FontGetWeight());
    m_pWeaponFont = new CGuiFont;
    m_pWeaponFont->Create(s_weaponFontFace, height + 8, 400);
    m_pWeaponBackgroundFont = new CGuiFont;
    m_pWeaponBackgroundFont->Create(s_weaponFontFace, height + 12, 400);
    m_nLongestNickWidth = m_pFont->MeasureText("LONGESTNICKNICK_NICKNICK", -1, false).cx;
    SIZE size = m_pWeaponBackgroundFont->MeasureText("G", -1, false);
    m_nWeaponWidth = size.cx;
    m_nWeaponHeight = size.cy;
}

void CDeathWindow::PushBack()
{
    memmove(m_entries, m_entries + 1, sizeof(DeathWindowEntry) * (MAX_DISP_DEATH_MESSAGES - 1));
}

void CDeathWindow::AddMessage(const char *killer, const char *victim, DWORD killerColor, DWORD victimColor, BYTE weapon)
{
    PushBack();
    DeathWindowEntry *entry = &m_entries[MAX_DISP_DEATH_MESSAGES - 1];
    entry->weapon = weapon;
    entry->killerColor = killerColor;
    entry->victimColor = victimColor;
    strncpy_s(entry->killer, killer ? killer : "", _TRUNCATE);
    strncpy_s(entry->victim, victim ? victim : "", _TRUNCATE);
}

void CDeathWindow::DrawText(const char *text, int x, int y, DWORD color)
{
    m_pFont->DrawText(text, (float)x, (float)y - 1, 0xff000000, false);
    m_pFont->DrawText(text, (float)x, (float)y + 1, 0xff000000, false);
    m_pFont->DrawText(text, (float)x - 1, (float)y, 0xff000000, false);
    m_pFont->DrawText(text, (float)x + 1, (float)y, 0xff000000, false);
    m_pFont->DrawText(text, (float)x, (float)y, color, false);
}

void CDeathWindow::DrawWeaponSprite(const char *glyph, int x, int y, DWORD color)
{
    y -= 5;
    m_pWeaponBackgroundFont->DrawText("G", (float)x, (float)y, 0xff000000, false);
    // the icon is centred inside the background glyph
    SIZE size = m_pWeaponFont->MeasureText(glyph, -1, false);
    float gx = x + (m_nWeaponWidth - size.cx) / 2.0f, gy = y + (m_nWeaponHeight - size.cy) / 2.0f;
    m_pWeaponFont->DrawText(glyph, (float)(int)gx, (float)(int)gy, color, false);
}

void CDeathWindow::Draw()
{
    if (!m_bEnabled || !m_pFont)
        return;
    int y = (int)(GuiScreenHeight() * 0.3f);
    int x = (int)(GuiScreenWidth() * 0.75f);
    int total = m_nWeaponWidth + m_nLongestNickWidth * 2;
    if (x + total > GuiScreenWidth())
        x = GuiScreenWidth() - total;

    for (int i = 0; i < MAX_DISP_DEATH_MESSAGES; i++)
    {
        DeathWindowEntry *entry = &m_entries[i];
        if (entry->killer[0] && entry->victim[0])
        {
            int w = m_pFont->MeasureText(entry->killer, -1, false).cx;
            DrawText(entry->killer, x + m_nLongestNickWidth - w, y, entry->killerColor);
            int ix = x + m_nLongestNickWidth + 3;
            DrawWeaponSprite(GetWeaponSpriteId(entry->weapon), ix, y, 0xffffffff);
            DrawText(entry->victim, ix + m_nWeaponWidth, y, entry->victimColor);
        }
        else if (!entry->killer[0] && entry->victim[0])
        {
            int w = m_pFont->MeasureText(entry->victim, -1, false).cx;
            DrawText(entry->victim, x + m_nLongestNickWidth - w, y, entry->victimColor);
            DWORD color = 0xffffffff;
            if (entry->weapon == 200)
                color = 0xff1111aa;
            else if (entry->weapon == 201)
                color = 0xffaa1111;
            DrawWeaponSprite(GetWeaponSpriteId(entry->weapon), x + m_nLongestNickWidth + 3, y, color);
        }
        y += m_nWeaponHeight + 5;
    }
}

const char *CDeathWindow::GetWeaponSpriteId(BYTE weapon)
{
    switch (weapon)
    {
    case 0: return "%";
    case 1: return "B";
    case 2: return ">";
    case 3: return "(";
    case 4: return "C";
    case 5: return "?";
    case 6: return "&";
    case 7: return "\"";
    case 8: return "!";
    case 9: return "1";
    case 10:
    case 11:
    case 12:
    case 13: return "E";
    case 14: return "$";
    case 15: return "#";
    case 16: return "@";
    case 17: return "D";
    case 22: return "6";
    case 23: return "2";
    case 24: return "3";
    case 25: return "=";
    case 26: return "0";
    case 27: return "+";
    case 28: return "I";
    case 29: return "8";
    case 30: return "H";
    case 31: return "5";
    case 32: return "7";
    case 33: return ".";
    case 34: return "A";
    case 35: return "4";
    case 36: return ")";
    case 37: return "P";
    case 38: return "F";
    case 39: return "<";
    case 40: return ";";
    case 41: return "/";
    case 42: return ",";
    case 46: return ":";
    case 49: return "L";
    case 50: return "R";
    case 51: return "Q";
    case 53: return "J";
    case 54: return "K";
    case 200:
    case 201: return "N";
    }
    return "J";
}
