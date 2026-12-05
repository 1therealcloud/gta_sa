#pragma once

// samp client gui: entry points the engine calls and the global gui objects

#include <windows.h>

#include "guibase.h"
#include "fontrender.h"
#include "chatwindow.h"
#include "cmdwindow.h"
#include "dialog.h"
#include "scoreboard.h"
#include "spawnscreen.h"
#include "deathwindow.h"
#include "playertags.h"
#include "chatbubble.h"
#include "label.h"
#include "textdraw.h"
#include "textdrawselection.h"
#include "objectedit.h"
#include "objectmaterialtext.h"
#include "netstats.h"
#include "downloadwindow.h"
#include "helpdialog.h"

class CDXUTDialog;
class CDXUTDialogResourceManager;

// samp's shared dxut dialogs, made in GuiInitialise like ClientInitializeGui
extern CDXUTDialogResourceManager *g_pDialogResources;
extern CDXUTDialog *g_pGameUiDialog;      // chat input box and chat scroll bar
extern CDXUTDialog *g_pSpawnDialog;       // class selection buttons
extern CDXUTDialog *g_pScoreboardDialog;
extern CDXUTDialog *g_pServerDialog;      // ShowPlayerDialog
extern CDXUTDialog *g_pDownloadDialog;

// engine hooks
void GuiPreRender();  // before the main camera update, render-to-texture work
void GuiRender();     // end of Render2dStuff, draws every gui element
// MainWndProc, true when the message was consumed by the gui
bool GuiWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void GuiShutdown();

void GuiInitialise();
void GuiRecreateFonts();
bool GuiIsMenuVisible();
// true while a gui element owns the keyboard
bool GuiIsInputActive();
