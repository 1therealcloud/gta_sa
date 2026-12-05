#include "loadingscreen.h"
#include "hud_colour.h"
#include "../Core/Camera.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../Renderer/font.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

CSprite2d CLoadingScreen::m_aSplashes[NUM_LOADING_SPLASHES];
float CLoadingScreen::m_timeSinceLastScreen;
bool CLoadingScreen::m_bReadyToDelete;
volatile bool CLoadingScreen::m_bSignalDelete;
float CLoadingScreen::m_TimeBarAppeared;
float CLoadingScreen::m_TimeStartedLoading;
float CLoadingScreen::m_PercentLoaded;
float CLoadingScreen::m_PauseTime;
float CLoadingScreen::m_ClockTimeOnPause;
float CLoadingScreen::m_StartFadeTime;
uint8 CLoadingScreen::m_FadeAlpha;
bool CLoadingScreen::m_bFadeOutCurrSplashToBlack;
bool CLoadingScreen::m_bFadeInNextSplashFromBlack;
bool CLoadingScreen::m_bLegalScreen;
bool CLoadingScreen::m_bFading;
volatile bool CLoadingScreen::m_bForceShutdown;
volatile bool CLoadingScreen::m_bPaused;
volatile bool CLoadingScreen::m_bWantToPause;
volatile bool CLoadingScreen::m_bActive;
char CLoadingScreen::m_LoadingGxtMsg1[80];
char CLoadingScreen::m_LoadingGxtMsg2[80];
char CLoadingScreen::m_PopUpMessage[16];
int32 CLoadingScreen::m_currDisplayedSplash = -1;
int CLoadingScreen::m_numChunksLoaded = -1;
int CLoadingScreen::m_chunkBarAppeared = -1;

void CLoadingScreen::Shutdown(bool bForce)
{
    m_bActive = false;

    for (int32 i = 0; i < NUM_LOADING_SPLASHES; i++)
    {
        if (m_aSplashes[i].mpTexture)
            m_aSplashes[i].Delete();
    }

    Int32 txdId = CTxdStore::FindTxdSlot("loadscs");
    if (txdId != -1)
    {
        CTxdStore::RemoveTxd(txdId);
        CTxdStore::RemoveTxdSlot(txdId);
    }
}

void CLoadingScreen::NewChunkLoaded()
{
    if (!m_bActive)
        return;

    m_numChunksLoaded++;

    if (m_chunkBarAppeared != -1)
        m_PercentLoaded = (m_numChunksLoaded - m_chunkBarAppeared) * 100.0f / (LOADING_NUM_CHUNKS - m_chunkBarAppeared);

    float time = GetClockTime(true);
    float timeSince = time - m_timeSinceLastScreen;

    if (m_numChunksLoaded == LOADING_NUM_CHUNKS)
    {
        DoPCScreenChange(true);
        return;
    }

#if defined(GTA_FIXES)
    if (m_currDisplayedSplash < NUM_LOADING_SPLASHES - 1 &&
        ((m_currDisplayedSplash == 0 && timeSince >= LOADING_FIRST_SPLASH_TIME) ||
         (m_currDisplayedSplash != 0 && timeSince >= LOADING_SPLASH_TIME)))
#else
    if ((m_currDisplayedSplash == 0 && timeSince >= LOADING_FIRST_SPLASH_TIME) || (m_currDisplayedSplash != 0 && timeSince >= LOADING_SPLASH_TIME))
#endif
    {
        DoPCScreenChange(false);
        m_timeSinceLastScreen = time;

        if (m_chunkBarAppeared == -1)
            m_chunkBarAppeared = m_numChunksLoaded;
    }
    else
    {
        DisplayPCScreen();
    }
}

void CLoadingScreen::RenderSplash()
{
    CSprite2d::InitPerFrame();

    CRect ScreenRect(-5.0f, -5.0f, RsGlobal.screenWidth + 5, RsGlobal.screenHeight + 5);
    CRGBA ScreenColor(255, 255, 255, 255);

    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    // Keep the single title image; never index into the random/legal splash sequence.
#pragma todo("patched by SA-MP: display only title during loading")
    if (m_aSplashes[0].mpTexture)
        m_aSplashes[0].Draw(ScreenRect, ScreenColor);
}

void CLoadingScreen::LoadSplashes(bool8 use_splash_id, uint8 id)
{
#pragma todo("patched by SA-MP: load only title from loadscs.txd")
    (void)use_splash_id;
    (void)id;

    CFileMgr::SetDir("MODELS\\TXD\\");

    Int32 txdId = CTxdStore::AddTxdSlot("loadscs");
    CTxdStore::LoadTxd(txdId, "loadscs.txd");
    CTxdStore::AddRef(txdId);
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(txdId);
    m_aSplashes[0].SetTexture("title");
    CTxdStore::PopCurrentTxd();

    CFileMgr::SetDir("");
}

void CLoadingScreen::DisplayMessage(const char *pMsg)
{
    strcpy(m_PopUpMessage, pMsg);
}

void CLoadingScreen::SetLoadingBarMsg(const char *pMsg, const char *pMsg2)
{
    if (pMsg)
        AsciiToGxtChar(pMsg, m_LoadingGxtMsg1);
    else
        m_LoadingGxtMsg1[0] = 0;

    if (pMsg2)
        AsciiToGxtChar(pMsg2, m_LoadingGxtMsg2);
    else
        m_LoadingGxtMsg2[0] = 0;
}

float CLoadingScreen::GetClockTime(bool bRealTime)
{
    float time = (RsTimer() / 1000.0f);

    if (bRealTime)
        return time;
    else
        return time - m_PauseTime;
}

void CLoadingScreen::Init(bool bLegalScreen, bool dont_reload)
{
    if (m_bActive)
        return;

    if (!dont_reload)
        LoadSplashes(false, 0);

    m_currDisplayedSplash = -1;
    m_timeSinceLastScreen = GetClockTime(true);

    m_bActive = true;
}

void CLoadingScreen::Pause()
{
}

void CLoadingScreen::Continue()
{
    if (!m_bActive)
        return;

    m_bWantToPause = false;

    if (m_bPaused)
    {
        m_bPaused = false;
        m_PauseTime += GetClockTime(true) - m_ClockTimeOnPause;
    }
}

void CLoadingScreen::RenderLoadingBar()
{
#pragma todo("patched by SA-MP: do not render the loading progress bar")
}

void CLoadingScreen::DisplayNextSplash()
{
    // The game's seven-image sequence and loading bar are intentionally suppressed.
#pragma todo("patched by SA-MP: suppress random splashes and progress bar")
    DisplayPCScreen();
}

void CLoadingScreen::StartFading()
{
    m_bFading = true;
    m_FadeAlpha = 0;
    m_StartFadeTime = GetClockTime(false);
}

void CLoadingScreen::DisplayPCScreen()
{
    // Render the same title texture for startup fades and throughout loading.
#pragma todo("patched by SA-MP: keep only title on the loading screen")
    if (RwCameraBeginUpdate(Scene.camera))
    {
        DefinedState2d();
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RenderSplash();
        RwCameraEndUpdate(Scene.camera);
        RsCameraShowRaster(Scene.camera);
    }
}

void CLoadingScreen::Update()
{
    if (m_TimeBarAppeared > 0.0f)
    {
        float clockTime = GetClockTime(false);
        m_PercentLoaded =
            (clockTime - m_TimeBarAppeared) * 100.0f / (LOADING_ESTIMATED_TIME - (m_TimeBarAppeared - m_TimeStartedLoading));
        if (m_PercentLoaded > 100.0f)
            m_PercentLoaded = 100.0f;
    }

    if (!m_bReadyToDelete)
    {
        if (m_bLegalScreen)
        {
            if (GetClockTime(false) - m_TimeStartedLoading > LOADING_FIRST_SPLASH_TIME)
                DisplayNextSplash();
        }
        else if (m_currDisplayedSplash * (100.0f / (NUM_LOADING_SPLASHES - 1)) < m_PercentLoaded)
        {
            DisplayNextSplash();
        }

        if (m_bSignalDelete && !m_bFading && m_PercentLoaded >= 100.0f)
        {
            m_bReadyToDelete = true;
            m_bFadeOutCurrSplashToBlack = true;
            StartFading();
        }
    }

    if (m_bFading)
    {
        float timePassed = GetClockTime(false) - m_StartFadeTime;
        float fadeTime = LOADING_FADE_TIME;
        if (m_currDisplayedSplash >= 0 && (m_bLegalScreen || m_bFadeInNextSplashFromBlack))
            fadeTime = LOADING_FAST_FADE_TIME;

        if (timePassed > fadeTime)
        {
            m_bFading = false;
            m_FadeAlpha = 255;

            if (m_bLegalScreen && m_bFadeOutCurrSplashToBlack)
            {
                m_bFadeOutCurrSplashToBlack = false;
                m_bFadeInNextSplashFromBlack = true;
                m_bLegalScreen = false;
                DisplayNextSplash();
            }
            else
            {
                m_bFadeInNextSplashFromBlack = false;
                m_bFadeOutCurrSplashToBlack = false;
            }
        }
        else
        {
            m_FadeAlpha = timePassed / fadeTime * 255.0f;
        }
    }
    else
    {
        m_FadeAlpha = 255;
    }

}

void CLoadingScreen::DoPCTitleFadeIn()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < LOADING_FADE_FRAMES; i++)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;
        DisplayPCScreen();
    }

    m_FadeAlpha = 255;
    DisplayPCScreen();

    m_bFading = false;
}

void CLoadingScreen::DoPCTitleFadeOut()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < LOADING_TITLE_HOLD_FRAMES; i++)
    {
        m_FadeAlpha = 255;
        DisplayPCScreen();
    }

    for (i = LOADING_FADE_FRAMES; i > 0; i--)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;
        DisplayPCScreen();
    }

    m_bFadeInNextSplashFromBlack = true;
}

void CLoadingScreen::DoPCScreenChange(Bool bLastOne)
{
    UInt32 i;

    m_bFading = true;

    if (bLastOne)
        m_bFadeOutCurrSplashToBlack = true;
    else
        m_currDisplayedSplash++;

    for (i = 0; i < LOADING_CHANGE_BLACK_FRAMES; i++)
    {
        m_FadeAlpha = 0;
        DisplayPCScreen();
    }

    for (i = 0; i < LOADING_FADE_FRAMES; i++)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;

        DisplayPCScreen();
    }

    m_FadeAlpha = 255;
    DisplayPCScreen();

    m_bFadeInNextSplashFromBlack = false;
    m_bFading = false;

    if (bLastOne)
        Shutdown(false);
}
