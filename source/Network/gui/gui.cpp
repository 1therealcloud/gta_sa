#include "gui.h"
#include "guidialog.h"
#include "cmdprocs.h"
#include "clientconfig.h"
#include "netapi.h"
#include "../../FrontEnd/Frontend.h"
#include "../../Renderer/font.h"

static bool s_initialised;
static int s_fontScreenWidth;

const char *GuiGetVersionString()
{
    return "0.3.DL-R1";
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

void GuiRender()
{
    GuiInitialise();
    if (GuiScreenWidth() != s_fontScreenWidth)
        GuiRecreateFonts();

    GuiUpdateMouse();
    if (GuiIsMenuVisible())
        return;
    bool wheelUsed = CGuiDialog::ProcessMouse();

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    // world space first, the windows draw over them
    if (pNetGame)
    {
        pObjectEdit->Process();
        pObjectSelection->Process();
        pTextDrawSelection->Process();
        CLabelPool *labels = pNetGame->GetLabelPool();
        if (labels)
            labels->Draw();
        pChatBubble->Draw();
        ClientDrawPlayerTags();
        ClientDrawLabels();
        ClientDrawDebugLabels();
        CTextDrawPool *textDraws = pNetGame->GetTextDrawPool();
        if (textDraws)
        {
            textDraws->Draw();
            CFont::RenderFontBuffer();
        }
    }

    pDeathWindow->Draw();
    pSpawnScreen->Draw();

    // mouse wheel scrolls the chat while typing
    if (pCmdWindow->IsActive() && g_guiMouse.wheel != 0.0f && !wheelUsed)
        pChatWindow->Scroll((int)g_guiMouse.wheel);
    pChatWindow->Draw();
    pCmdWindow->Draw();
    pScoreBoard->Draw();
    pNetStats->Draw();
    pSvrNetStats->Draw();
    pDialog->Draw();
    pDownloadWindow->Draw();
    GuiDrawCursor();

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
}

bool GuiWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!s_initialised || GuiIsMenuVisible())
        return false;

    // modal elements first, in samp's order
    if (pDialog->MsgProc(message, wparam, lparam))
        return true;
    if (pCmdWindow->MsgProc(message, wparam, lparam))
        return true;
    if (pScoreBoard->MsgProc(message, wparam, lparam))
        return true;
    if (pObjectEdit->MsgProc(message, wparam, lparam))
        return true;
    if (pObjectSelection->MsgProc(message, wparam, lparam))
        return true;
    if (pTextDrawSelection->MsgProc(message, wparam, lparam))
        return true;
    if (pSpawnScreen->MsgProc(message, wparam, lparam))
        return true;

    if (message == WM_KEYDOWN)
    {
        switch (wparam)
        {
        case VK_PRIOR:
            pChatWindow->PageUp();
            return false;
        case VK_NEXT:
            pChatWindow->PageDown();
            return false;
        case VK_TAB:
            if (pNetGame && !pDialog->IsActive())
                pScoreBoard->Show(TRUE);
            return false;
        }
    }
    else if (message == WM_KEYUP)
    {
        switch (wparam)
        {
        case 'T':
        case VK_F6:
            // opened on release so the key's WM_CHAR does not land in the box
            if (!pDialog->IsActive() && pChatWindow->GetMode())
            {
                pCmdWindow->Open();
                return true;
            }
            return false;
        case VK_F1:
            pHelpDialog->Show();
            return false;
        case VK_F5:
            pNetStats->Toggle();
            return false;
        case VK_F7:
            pChatWindow->SwitchMode();
            return false;
        case VK_F9:
            pDeathWindow->ToggleEnabled();
            return false;
        }
    }
    return false;
}
