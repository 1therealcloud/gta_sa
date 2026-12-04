#include <string.h>
#include "ScriptDraw.h"
#include "../Control/script.h"
#include "../FrontEnd/Frontend.h"
#include "../Core/General.h"
#include "../FrontEnd/hud.h"
#include "../Renderer/font.h"
#include "../RwStuff/TxdStore.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"

// for now the lines and rectangles go through the interpreter's per-frame arrays, which CHud::DrawScriptText draws
// and CTheScripts::Process clears while UseTextCommands is set

static void UseTextCommands()
{
    if (CTheScripts::UseTextCommands == 0)
        CTheScripts::UseTextCommands = 1;
}

static bool CanShowHelp()
{
    // a brain is never a mini game script
    return CTheScripts::bDisplayNonMiniGameHelpMessages || !CTheScripts::bMiniGameInProgress;
}

void CScriptDraw::PrintHelp(const char *pKey, bool bForever)
{
    char *pString = TheText.Get(pKey);
    if (CanShowHelp())
    {
        CHud::SetHelpMessage(pString, false, bForever, false);
        if (CTheScripts::bAddNextMessageToPreviousBriefs)
            CMessages::AddToPreviousBriefArray(pString, -1, -1, -1, -1, -1, -1, NULL);
    }
    CTheScripts::bAddNextMessageToPreviousBriefs = true;
}

void CScriptDraw::ClearHelp()
{
    CHud::SetHelpMessage(NULL, true, false, false);
}

void CScriptDraw::PrintNow(const char *pKey, int Time, int Flag)
{
    char *pString = TheText.Get(pKey);
    // "~z~" lines are subtitles
    if (!pString || pString[0] != '~' || pString[1] != 'z' || pString[2] != '~' ||
        FrontEndMenuManager.m_PrefsShowSubtitles)
        CMessages::AddMessageJumpQ(pString, Time, Flag, CTheScripts::bAddNextMessageToPreviousBriefs != FALSE);
    CTheScripts::bAddNextMessageToPreviousBriefs = true;
}

void CScriptDraw::PrintBig(const char *pKey, int Time, int Style)
{
    CMessages::AddBigMessage(TheText.Get(pKey), Time, Style - 1);
}

intro_text_line &CScriptDraw::TextStyle()
{
    static intro_text_line Overflow;
    UseTextCommands();
    if (CTheScripts::NumberOfIntroTextLinesThisFrame >= NUM_INTRO_TEXT_LINES)
        return Overflow;
    return CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame];
}

void CScriptDraw::Text(float x, float y, const char *pKey, int Number1, int Number2)
{
    if (CTheScripts::NumberOfIntroTextLinesThisFrame >= NUM_INTRO_TEXT_LINES)
        return;
    intro_text_line &Line = TextStyle();
    Line.ScriptTextAtX = x;
    Line.ScriptTextAtY = y;
    strncpy(Line.ScriptTextLabel, pKey, SCRIPT_TEXT_LABEL_LENGTH);
    Line.NumberToInsert1 = Number1;
    Line.NumberToInsert2 = Number2;
    CTheScripts::NumberOfIntroTextLinesThisFrame++;
}

void CScriptDraw::LoadTextureDictionary(const char *pName)
{
    char FileName[64];
    strcpy(FileName, "models\\txd\\");
    strncat(FileName, pName, SCRIPT_TEXT_LABEL_LENGTH);
    strcat(FileName, ".txd");
    int32 txdIndex = CTxdStore::FindTxdSlot("script");
    if (txdIndex == -1)
        txdIndex = CTxdStore::AddTxdSlot("script");
    CTxdStore::LoadTxd(txdIndex, FileName);
    CTxdStore::AddRef(txdIndex);
}

void CScriptDraw::LoadSprite(int Slot, const char *pName)
{
    char FileName[16];
    int i;
    for (i = 0; i < 15 && pName[i]; i++)
        FileName[i] = (pName[i] >= 'A' && pName[i] <= 'Z') ? pName[i] + ('a' - 'A') : pName[i];
    FileName[i] = '\0';

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("script"));
    CTheScripts::ScriptSprites[Slot - 1].SetTexture(FileName);
    CTxdStore::PopCurrentTxd();
}

void CScriptDraw::RemoveTextureDictionary()
{
    CTheScripts::RemoveScriptTextureDictionary();
}

static intro_script_rectangle *NextRectangle(float MinX, float MinY, float MaxX, float MaxY)
{
    if (CTheScripts::NumberOfIntroRectanglesThisFrame >= NUM_INTRO_RECTANGLES)
        return NULL;
    UseTextCommands();
    intro_script_rectangle *pRect = &CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame++];
    pRect->ScriptRectMinX = MinX * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH));
    pRect->ScriptRectMinY = MinY * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));
    pRect->ScriptRectMaxX = MaxX * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH));
    pRect->ScriptRectMaxY = MaxY * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT));
    pRect->ScriptRectRotation = 0.0f;
    pRect->ScriptSpriteIndex = -1;
    pRect->pTitle[0] = '\0';
    return pRect;
}

void CScriptDraw::Sprite(int Slot, float CentreX, float CentreY, float Width, float Height, CRGBA Colour)
{
    Width *= 0.5f;
    Height *= 0.5f;
    intro_script_rectangle *pRect = NextRectangle(CentreX - Width, CentreY - Height, CentreX + Width, CentreY + Height);
    if (pRect == NULL)
        return;
    pRect->eWindowType = WINDOW_SPRITE_NO_ROTATION;
    pRect->ScriptSpriteIndex = Slot - 1;
    pRect->ScriptRectColour = Colour;
}

void CScriptDraw::Rect(float CentreX, float CentreY, float Width, float Height, CRGBA Colour)
{
    Width *= 0.5f;
    Height *= 0.5f;
    intro_script_rectangle *pRect = NextRectangle(CentreX - Width, CentreY - Height, CentreX + Width, CentreY + Height);
    if (pRect == NULL)
        return;
    pRect->eWindowType = WINDOW_SOLID_COLOUR;
    pRect->ScriptRectColour = Colour;
}

void CScriptDraw::Window(float MinX, float MinY, float MaxX, float MaxY, const char *pTitleKey, int Swirl)
{
    intro_script_rectangle *pRect = NextRectangle(MinX, MinY, MaxX, MaxY);
    if (pRect == NULL)
        return;
    pRect->eWindowType = WINDOW_HEADER_NO_TEXT;
    pRect->ScriptRectColour = CRGBA(0, 0, 0, 190);
    if (pTitleKey && strcasecmp(pTitleKey, "DUMMY") != 0)
        strncpy(pRect->pTitle, pTitleKey, sizeof(pRect->pTitle) - 1);
    pRect->pTitle[sizeof(pRect->pTitle) - 1] = '\0';
    pRect->pMessage[0] = '\0';
    pRect->nAlignment = FO_LEFT;
    pRect->nSwirl = Swirl;
}
