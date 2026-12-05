#include "gui.h"
#include "dxutgui.h"
#include "cmdprocs.h"
#include "clientconfig.h"
#include "netapi.h"
#include "../netpedstate.h"
#include "../../FrontEnd/Hud.h"
#include "../../Peds/PlayerPed.h"
#include "../../Scripts/ScriptState.h"
#include "../../FrontEnd/Frontend.h"
#include "../../Renderer/font.h"

static bool s_initialised;
static int s_fontScreenWidth;

CDXUTDialogResourceManager *g_pDialogResources;
CDXUTDialog *g_pGameUiDialog;
CDXUTDialog *g_pSpawnDialog;
CDXUTDialog *g_pScoreboardDialog;
CDXUTDialog *g_pServerDialog;
CDXUTDialog *g_pDownloadDialog;

// samp's dialog callbacks (gui.cpp ClientGui*Event)

static void CALLBACK GuiScoreboardEvent(UINT event, int id, CDXUTControl *control, void *context)
{
    if (event == EVENT_LISTBOX_ITEM_DBLCLK && pScoreBoard)
        pScoreBoard->SendNotification();
}

static void CALLBACK GuiInputEvent(UINT event, int id, CDXUTControl *control, void *context)
{
    if (id == 1 && event == EVENT_EDITBOX_STRING && pCmdWindow && !pCmdWindow->IsImeActive())
        pCmdWindow->ProcessInput();
}

static void CALLBACK GuiSpawnEvent(UINT event, int id, CDXUTControl *control, void *context)
{
    if (event == EVENT_BUTTON_CLICKED && pSpawnScreen)
        pSpawnScreen->OnButton(id);
}

static void CALLBACK GuiDialogEvent(UINT event, int id, CDXUTControl *control, void *context)
{
    if (!pDialog)
        return;
    switch (id)
    {
    case 19:
        if (event == EVENT_EDITBOX_STRING)
        {
            if (!(pCmdWindow && pCmdWindow->IsImeActive()))
                pDialog->Close(1);
            return;
        }
        break;
    case 20:
        if (event == EVENT_BUTTON_CLICKED)
        {
            pDialog->Close(1);
            return;
        }
        break;
    case 21:
        if (event == EVENT_BUTTON_CLICKED)
        {
            pDialog->Close(0);
            return;
        }
        break;
    }
    if (event == EVENT_LISTBOX_ITEM_DBLCLK)
        pDialog->Close(1);
}

static void CALLBACK GuiDownloadEvent(UINT event, int id, CDXUTControl *control, void *context)
{
}

static CDXUTDialog *GuiCreateDialog(PCALLBACKDXUTGUIEVENT callback, int width, int height, D3DCOLOR background,
                                    bool keyboard, bool visible)
{
    CDXUTDialog *dialog = new CDXUTDialog;
    dialog->Init(g_pDialogResources);
    dialog->SetCallback(callback, nullptr);
    dialog->SetLocation(0, 0);
    dialog->SetSize(width, height);
    if (background)
        dialog->SetBackgroundColors(background);
    dialog->EnableMouseInput(true);
    dialog->EnableKeyboardInput(keyboard);
    dialog->SetVisible(visible);
    return dialog;
}

// samp's ClientInitializeDialogResources and ClientInitializeGui
static void GuiInitialiseDialogs()
{
    g_pDialogResources = new CDXUTDialogResourceManager;
    g_pDialogResources->OnCreateDevice();
    g_pScoreboardDialog = GuiCreateDialog(GuiScoreboardEvent, 640, 480, 0x960a0a0a, true, false);
    pScoreBoard->ResetDialogControls(g_pScoreboardDialog);
    g_pGameUiDialog = GuiCreateDialog(GuiInputEvent, GuiScreenWidth(), GuiScreenHeight(), 0, true, true);
    g_pSpawnDialog = GuiCreateDialog(GuiSpawnEvent, 310, 40, 0x960a0a0a, false, false);
    pSpawnScreen->ResetDialogControls(g_pSpawnDialog);
    pChatWindow->ResetDialogControls(g_pGameUiDialog);
    pCmdWindow->ResetDialogControls(g_pGameUiDialog);
    g_pServerDialog = GuiCreateDialog(GuiDialogEvent, 600, 300, 0xdc050505, true, false);
    pDialog->ResetDialogControls(g_pServerDialog);
    g_pDownloadDialog = GuiCreateDialog(GuiDownloadEvent, 500, 160, 0xdc050505, false, false);
    pDownloadWindow->ResetDialogControls(g_pDownloadDialog);
}

static void GuiShutdownDialogs()
{
    CDXUTDialog::ClearFocus();
    delete g_pScoreboardDialog;
    delete g_pGameUiDialog;
    delete g_pSpawnDialog;
    delete g_pServerDialog;
    delete g_pDownloadDialog;
    delete g_pDialogResources;
    g_pScoreboardDialog = g_pGameUiDialog = g_pSpawnDialog = g_pServerDialog = g_pDownloadDialog = nullptr;
    g_pDialogResources = nullptr;
    CDXUTIMEEditBox::Uninitialize();
}

// samp's ClientRefreshGuiFonts
static void GuiRefreshDialogFonts()
{
    CDXUTDialog *dialogs[] = {g_pScoreboardDialog, g_pGameUiDialog, g_pSpawnDialog, g_pServerDialog, g_pDownloadDialog};
    for (CDXUTDialog *dialog : dialogs)
        if (dialog)
            dialog->InitFont();
    if (pDownloadWindow)
        pDownloadWindow->ResetFonts();
}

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
    pDefaultFont = new CFonts;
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
    GuiInitialiseDialogs();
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
    GuiShutdownDialogs();
    GuiReleaseCursor();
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
    pDefaultFont->Reset();
    pDeathWindow->ResetFonts();
    pChatWindow->RecalcFontSize();
    pChatWindow->UpdateScrollbar();
    GuiRefreshDialogFonts();
    if (g_pGameUiDialog)
        g_pGameUiDialog->SetSize(GuiScreenWidth(), GuiScreenHeight());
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
// sa-mp's CGame::EnableHUD calls (present hook, spawn screen, class selection, spectating, dancing, textdraw
// selection) rewrite the hud and radar flags every frame, here the hud asks for the same state instead
bool NetHook_HudHidden()
{
    if (!pNetGame)
        return false;
    if (pScoreBoard->m_bToggle || pNetStats->m_bVisible || pSvrNetStats->m_bVisible)
        return true;
    if (pChatWindow->GetMode() == 0 || NetGetDrunkLevel() > 5000)
        return true;
    if (pNetGame->GetGameState() != GAMESTATE_CONNECTED || pTextDrawSelection->IsActive())
        return true;
    CLocalPlayer *pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (pLocal->m_bClassSelectionActive || pLocal->IsSpectating())
        return true;
    CPed *pPed = pLocal->GetPed();
    return pPed && NetPedIsDancing(pPed);
}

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

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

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
    if (g_pGameUiDialog)
        g_pGameUiDialog->OnRender(10.0f);
    if (g_pSpawnDialog && g_pSpawnDialog->GetVisible())
        g_pSpawnDialog->OnRender(10.0f);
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

// samp's ClientHandleKeyRelease
static void GuiHandleKeyRelease(WPARAM key)
{
    switch (key)
    {
    case VK_RETURN:
        if (pDialog->IsActive())
            pDialog->Close(1);
        break;
    case VK_ESCAPE:
        if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
            pCmdWindow->Close();
        break;
    case VK_PRIOR:
        if (pNetGame && !pCmdWindow->IsImeActive())
            pChatWindow->PageUp();
        break;
    case VK_NEXT:
        if (pNetGame && !pCmdWindow->IsImeActive())
            pChatWindow->PageDown();
        break;
    case VK_UP:
        if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
            pCmdWindow->RecallUp();
        break;
    case VK_DOWN:
        if (pCmdWindow->IsActive() && !pCmdWindow->IsImeActive())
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

    // the gui builds its frame mouse from the window's mouse messages
    GuiMouseMessage(message, wparam, lparam);
    // the dxut dialogs lay out in gui coordinates
    LPARAM dialogLparam = lparam;
    if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)
    {
        POINT point = GuiMessagePoint(lparam);
        dialogLparam = MAKELPARAM(point.x, point.y);
    }

    if (message == WM_ACTIVATEAPP && wparam == 1 && !menu && !GuiGetCursorMode())
        GuiShowCursor(false);

    // samp's CInput and CDialog MsgProc both run the ime's static MsgProc, here once
    CDXUTIMEEditBox::StaticMsgProc(message, wparam, lparam);

    // the chat input while open, else the scoreboard's tab and list
    if (pCmdWindow->IsActive() && !menu)
    {
        if (pCmdWindow->MsgProc(message, wparam, dialogLparam))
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
            pScoreBoard->MsgProc(message, wparam, dialogLparam);
    }
    if (pSpawnScreen->IsVisible() && !menu)
        pSpawnScreen->MsgProc(message, wparam, dialogLparam);
    if (pDialog->IsActive() && !pScoreBoard->m_bToggle && !pCmdWindow->IsActive() && !menu &&
        pDialog->MsgProc(message, wparam, dialogLparam))
    {
        // the input box takes escape's character, the dialog closes on it here
        if (message == WM_CHAR && wparam == VK_ESCAPE && !pDialog->IsInputHidden())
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
