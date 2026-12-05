#include "gui.h"
#include "guidialog.h"
#include "cmdprocs.h"
#include "clientconfig.h"
#include "netapi.h"
#include "../../FrontEnd/Frontend.h"
#include "../../Renderer/font.h"

static bool s_initialised;
static int s_fontScreenWidth;

bool GuiIsMenuVisible()
{
    return FrontEndMenuManager.m_field5c != 0;
}

bool GuiIsInputActive()
{
    return (pCmdWindow && pCmdWindow->IsActive()) || (pDialog && pDialog->IsActive()) ||
           (pScoreBoard && pScoreBoard->m_bToggle);
}

void GuiInitialise()
{
    if (s_initialised)
        return;
    s_initialised = true;

    // fonts samp installs next to the game for the death window and tag badges
    AddFontResourceExA("gtaweap3.ttf", FR_PRIVATE, nullptr);
    AddFontResourceExA("sampaux3.ttf", FR_PRIVATE, nullptr);

    ClientConfigInitialise();
    char chatLog[MAX_PATH];
    snprintf(chatLog, sizeof(chatLog), "%s\\chatlog.txt", ClientGetDataDirectory());

    s_fontScreenWidth = GuiScreenWidth();
    pDefaultFont = new CFontRender;
    pChatWindow = new CChatWindow(pDefaultFont, chatLog);
    pCmdWindow = new CCmdWindow;
    pDialog = new CDialog;
    pScoreBoard = new CScoreBoard;
    pSpawnScreen = new CSpawnScreen;
    pDeathWindow = new CDeathWindow;
    pPlayerTags = new CPlayerTags;
    pLabel = new CLabel;
    pChatBubble = new CChatBubble;
    pTextDrawSelection = new CTextDrawSelection;
    pObjectSelection = new CObjectSelection;
    pObjectEdit = new CObjectEdit;
    pObjectMaterialText = new CObjectMaterialText;
    pNetStats = new CNetStats;
    pSvrNetStats = new CSvrNetStats;
    pDownloadWindow = new CDownloadWindow;
    pHelpDialog = new CHelpDialog;
    SetupCommands();

    // samp's ClientInstallWindowProcedure: dxut wants double clicks
    HWND window = GuiGetWindow();
    if (window)
        SetClassLongA(window, GCL_STYLE, GetClassLongA(window, GCL_STYLE) | CS_DBLCLKS);
}

void GuiShutdown()
{
    if (!s_initialised)
        return;
    TextDrawShutdownPreviews();
    delete pHelpDialog;
    delete pDownloadWindow;
    delete pSvrNetStats;
    delete pNetStats;
    delete pObjectMaterialText;
    delete pObjectEdit;
    delete pObjectSelection;
    delete pTextDrawSelection;
    delete pChatBubble;
    delete pLabel;
    delete pPlayerTags;
    delete pDeathWindow;
    delete pSpawnScreen;
    delete pScoreBoard;
    delete pDialog;
    delete pCmdWindow;
    delete pChatWindow;
    delete pDefaultFont;
    pHelpDialog = nullptr;
    pDownloadWindow = nullptr;
    pSvrNetStats = nullptr;
    pNetStats = nullptr;
    pObjectMaterialText = nullptr;
    pObjectEdit = nullptr;
    pObjectSelection = nullptr;
    pTextDrawSelection = nullptr;
    pChatBubble = nullptr;
    pLabel = nullptr;
    pPlayerTags = nullptr;
    pDeathWindow = nullptr;
    pSpawnScreen = nullptr;
    pScoreBoard = nullptr;
    pDialog = nullptr;
    pCmdWindow = nullptr;
    pChatWindow = nullptr;
    pDefaultFont = nullptr;
    RemoveFontResourceExA("gtaweap3.ttf", FR_PRIVATE, nullptr);
    RemoveFontResourceExA("sampaux3.ttf", FR_PRIVATE, nullptr);
    s_initialised = false;
}

void GuiRecreateFonts()
{
    if (!s_initialised)
        return;
    s_fontScreenWidth = GuiScreenWidth();
    pDefaultFont->CreateFonts();
    pDeathWindow->ResetFonts();
    pChatWindow->RecalcFontSize();
    pScoreBoard->Recalc();
}

void GuiPreRender()
{
    if (!s_initialised)
        return;
    TextDrawPrepareModelPreviews();
}

static void GuiEndRender()
{
    GuiDrawCursor();
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
}

// samp's present hook (IDirect3DDevice9Hook::Present) in its order, the order decides the cursor mode
void GuiRender()
{
    GuiInitialise();
    if (GuiScreenWidth() != s_fontScreenWidth)
        GuiRecreateFonts();

    // samp calls it where the game called Render2dStuff, ahead of the present
    GuiProcessInputEnabling();

    GuiUpdateMouse();
    if (GuiIsMenuVisible())
        return;
    CGuiDialog::ProcessMouse();

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    #pragma todo("sa-mp's present sets the hud every frame: off for the scoreboard, F5, F10 and drunk > 5000, else on with the chat mode")
    if (pNetGame)
    {
        // samp draws the textdraws after Render2dStuff, the tags and labels ahead of the scoreboard
        CTextDrawPool *textDraws = pNetGame->GetTextDrawPool();
        if (textDraws)
        {
            textDraws->Draw();
            CFont::RenderFontBuffer();
        }
        ClientDrawPlayerTags();
        ClientDrawLabels();
        ClientDrawDebugLabels();

        // the scoreboard, or the stats while F5 or F10 is held, is all that gets drawn
        if (pScoreBoard->m_bToggle)
        {
            pScoreBoard->Draw();
            GuiEndRender();
            return;
        }
        pNetStats->m_bVisible = GetAsyncKeyState(VK_F5) && pNetGame->GetGameState() == GAMESTATE_CONNECTED;
        if (pNetStats->m_bVisible)
        {
            pNetStats->Draw();
            GuiEndRender();
            return;
        }
        pSvrNetStats->m_bVisible = GetAsyncKeyState(VK_F10) != 0;
        if (pSvrNetStats->m_bVisible)
        {
            pSvrNetStats->Draw();
            GuiEndRender();
            return;
        }
        if (GetAsyncKeyState(VK_F1))
            pHelpDialog->Show();

        pChatBubble->Draw();
        CLabelPool *labels = pNetGame->GetLabelPool();
        if (labels)
            labels->Draw();
    }

    pChatWindow->Draw();
    pCmdWindow->EnableCursor();
    pDeathWindow->Draw();
    if (pNetGame)
    {
        pDialog->Draw();
        pDownloadWindow->Draw();
    }
    pCmdWindow->Draw();
    pSpawnScreen->Draw();
    pObjectEdit->Process();
    pObjectSelection->Process();
    pTextDrawSelection->Process();
    GuiEndRender();
}

// a press outside the chat input or the scoreboard closes it on the release
static bool s_inputOutsideClick, s_scoreboardOutsideClick;

// samp's ClientHandleCharacter
static void GuiHandleCharacter(WPARAM character)
{
    if (pCmdWindow->IsActive())
    {
        if (character == VK_ESCAPE)
            pCmdWindow->Close();
    }
    else if (pScoreBoard->m_bToggle)
    {
        if (character == VK_ESCAPE)
            pScoreBoard->Close(true);
    }
    else if (pDialog->IsActive())
    {
        if (character == VK_ESCAPE)
            pDialog->Close(0);
    }
    else if ((character == 'T' || character == 't' || character == '`') && !GuiIsMenuVisible())
        pCmdWindow->Open();
}

// samp's ClientHandleKeyRelease; ime composition never blocks here, there is no ime
static void GuiHandleKeyRelease(WPARAM key)
{
    switch (key)
    {
    case VK_RETURN:
        if (pDialog->IsActive())
            pDialog->Close(1);
        break;
    case VK_ESCAPE:
        if (pCmdWindow->IsActive())
            pCmdWindow->Close();
        break;
    case VK_PRIOR:
        if (pNetGame)
            pChatWindow->PageUp();
        break;
    case VK_NEXT:
        if (pNetGame)
            pChatWindow->PageDown();
        break;
    case VK_UP:
        if (pCmdWindow->IsActive())
            pCmdWindow->RecallUp();
        break;
    case VK_DOWN:
        if (pCmdWindow->IsActive())
            pCmdWindow->RecallDown();
        break;
    case VK_F6:
        if (!pCmdWindow->IsActive())
            pCmdWindow->Open();
        else
            pCmdWindow->Close();
        break;
    case VK_F7:
        pChatWindow->SwitchMode();
        break;
    case VK_F8:
        #pragma todo("sa-mp takes a screenshot on F8 (ClientCaptureScreenshot, screens\\sa-mp-%03i.png)")
        break;
    case VK_F9:
        pDeathWindow->ToggleEnabled();
        break;
    }
}

// samp's ClientWindowProcedure, true where it returns 0 instead of calling the game's procedure
bool GuiWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!s_initialised)
        return false;
    bool menu = GuiIsMenuVisible();

    // the dxut dialogs see every mouse message, the gui builds its frame mouse from them
    GuiMouseMessage(message, wparam, lparam);

    if (message == WM_ACTIVATEAPP && wparam == 1 && !menu && !GuiGetCursorMode())
        GuiShowCursor(false);

    // the chat input while open, else the scoreboard's tab and list
    if (pCmdWindow->IsActive() && !menu)
    {
        if (pCmdWindow->MsgProc(message, wparam, lparam))
            return true;
        if ((message == WM_KEYUP || message == WM_KEYDOWN) && wparam == VK_RETURN)
            return true;
        if (message == WM_CHAR && wparam == 10)
            return true;
    }
    else
    {
        if (!menu && message == WM_KEYUP && wparam == VK_TAB)
        {
            if (!pScoreBoard->m_bToggle)
            {
                // samp's scoreboard is drawn only with a netgame
                if (pNetGame)
                    pScoreBoard->Enable();
            }
            else
                pScoreBoard->Close(true);
        }
        // its result is ignored, the game keeps the keys
        if (pScoreBoard->m_bToggle && !menu)
            pScoreBoard->MsgProc(message, wparam, lparam);
    }
    if (pSpawnScreen->IsVisible() && !menu)
        pSpawnScreen->MsgProc(message, wparam, lparam);
    if (pDialog->IsActive() && !pScoreBoard->m_bToggle && !pCmdWindow->IsActive() && !menu &&
        pDialog->MsgProc(message, wparam, lparam))
    {
        // the input box takes escape's character, the dialog closes on it here
        if (message == WM_CHAR && wparam == VK_ESCAPE)
            pDialog->Close(0);
        return true;
    }
    if (pObjectEdit->MsgProc(message, wparam, lparam))
        return true;
    if (pObjectEdit->IsActive() && message == WM_CHAR && wparam == VK_ESCAPE)
    {
        pObjectEdit->Disable(FALSE);
        return true;
    }
    if (pObjectSelection->MsgProc(message, wparam, lparam))
        return true;
    if (pObjectSelection->IsActive() && message == WM_CHAR && wparam == VK_ESCAPE)
    {
        pObjectSelection->Enable(FALSE);
        return true;
    }
    if (pTextDrawSelection->MsgProc(message, wparam, lparam))
        return true;
    if (pTextDrawSelection->IsActive() && message == WM_CHAR && wparam == VK_ESCAPE)
    {
        pTextDrawSelection->Disable();
        return true;
    }

    switch (message)
    {
    case WM_KILLFOCUS:
        pScoreBoard->Close(true);
        pCmdWindow->Close();
        if (pSpawnScreen->IsVisible())
            GuiSetCursorMode(0, TRUE);
        GuiProcessInputEnabling();
        break;
    case WM_KEYDOWN:
        // escape would open the pause menu
        if (wparam == VK_ESCAPE &&
            (pCmdWindow->IsActive() || pScoreBoard->m_bToggle || pDialog->IsActive() || pSpawnScreen->IsVisible() ||
             pObjectEdit->IsActive() || pObjectSelection->IsActive() || pTextDrawSelection->IsActive()))
            return true;
        break;
    case WM_KEYUP:
        GuiHandleKeyRelease(wparam);
        break;
    case WM_CHAR:
        GuiHandleCharacter(wparam);
        break;
    case WM_LBUTTONUP:
        if (s_inputOutsideClick)
        {
            pCmdWindow->Close();
            s_inputOutsideClick = false;
            return true;
        }
        if (s_scoreboardOutsideClick)
        {
            pScoreBoard->Close(true);
            s_scoreboardOutsideClick = false;
            return true;
        }
        break;
    case WM_LBUTTONDOWN:
    {
        POINT point = GuiMessagePoint(lparam);
        RECT rect;
        if (pScoreBoard->m_bToggle)
        {
            pScoreBoard->GetRect(&rect);
            if (point.x < rect.left || point.x > rect.right || point.y < rect.top || point.y > rect.bottom)
            {
                s_scoreboardOutsideClick = true;
                return true;
            }
        }
        else if (pCmdWindow->IsActive() && !pObjectEdit->IsActive() && !pObjectSelection->IsActive())
        {
            pCmdWindow->GetRect(&rect);
            if (point.x < rect.left || point.x > rect.right || point.y < rect.top || point.y > rect.bottom)
            {
                s_inputOutsideClick = true;
                return true;
            }
        }
        break;
    }
    case WM_MOUSEWHEEL:
        if (pCmdWindow->IsActive() && pChatWindow->GetMode())
        {
            pChatWindow->Scroll((short)HIWORD(wparam) / WHEEL_DELTA);
            return true;
        }
        break;
    }
    return false;
}
