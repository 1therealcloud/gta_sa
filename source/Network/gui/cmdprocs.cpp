#include "cmdprocs.h"
#include "cmdwindow.h"
#include "chatwindow.h"
#include "deathwindow.h"
#include "fontrender.h"
#include "guibase.h"
#include "gui.h"
#include "../../Core/player.h"
#include "../../Core/Entity.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Maths/Maths.h"
#include "../../Renderer/Streaming.h"
#include "netapi.h"
#include "../guiinterface.h"
#include "clientconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

BOOL g_bShowVehicleInfo;
BOOL g_bCameraTargetLabels;
BOOL g_bHudScaleFix;
BOOL g_bObjectLighting = TRUE;

void cmdQuit(char *)
{
    PostQuitMessage(0);
}

static float HeadingDegrees(CEntity *entity)
{
    float heading = entity->GetHeading() * (180.0f / 3.14159265f);
    if (heading < 0.0f)
        heading += 360.0f;
    return heading;
}

// samp keeps savedpositions/rawpositions in the data dir, rawvehicles in the game dir
static void SavePositionTo(const char *file, bool raw, char *params)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return;
    char path[MAX_PATH];
    if (strcmp(file, "rawvehicles.txt"))
        snprintf(path, sizeof(path), "%s\\%s", ClientGetDataDirectory(), file);
    else
        strcpy_s(path, file);
    FILE *out = nullptr;
    fopen_s(&out, path, "a");
    if (!out)
    {
        pChatWindow->AddDebugMessage("I can't open the %s file for append.", file);
        return;
    }
    CVehicle *vehicle = FindPlayerVehicle();
    if (vehicle)
    {
        const CVector &p = vehicle->GetPosition();
        if (raw)
            fprintf(out, "%u,%.4f,%.4f,%.4f,%.4f,%u,%u ; %s\n", vehicle->GetModelIndex(), p.x, p.y, p.z,
                    HeadingDegrees(vehicle), vehicle->m_colour1, vehicle->m_colour2, params);
        else
            fprintf(out, "AddStaticVehicle(%u,%.4f,%.4f,%.4f,%.4f,%u,%u); // %s\n", vehicle->GetModelIndex(), p.x, p.y,
                    p.z, HeadingDegrees(vehicle), vehicle->m_colour1, vehicle->m_colour2, params);
        if (raw)
            pChatWindow->AddDebugMessage("-> InCar pos saved");
        else
            pChatWindow->AddInfoMessage("-> InCar position saved");
    }
    else
    {
        const CVector &p = ped->GetPosition();
        if (raw)
            fprintf(out, "%.4f,%.4f,%.4f,%.4f ; %s\n", p.x, p.y, p.z, HeadingDegrees(ped), params);
        else
            fprintf(out, "AddPlayerClass(%u,%.4f,%.4f,%.4f,%.4f,0,0,0,0,0,0); // %s\n", ped->GetModelIndex(), p.x,
                    p.y, p.z, HeadingDegrees(ped), params);
        if (raw)
            pChatWindow->AddDebugMessage("-> OnFoot pos saved");
        else
            pChatWindow->AddInfoMessage("-> OnFoot position saved");
    }
    fclose(out);
}

void cmdSavePos(char *params)
{
    SavePositionTo("savedpositions.txt", false, params);
}

void cmdRawSave(char *params)
{
    SavePositionTo(FindPlayerVehicle() ? "rawvehicles.txt" : "rawpositions.txt", true, params);
}

void cmdPageSize(char *params)
{
    int size = *params ? atoi(params) : 0;
    if (size < 10 || size > 20)
    {
        pChatWindow->AddDebugMessage("pagesize [10-20] (lines)");
        return;
    }
    pChatWindow->SetPageSize(size);
    if (g_pConfig)
        g_pConfig->Write("pagesize", size);
}

void cmdFontSize(char *params)
{
    int size = *params ? atoi(params) : 100;
    if (size < -3 || size > 5)
    {
        pChatWindow->AddDebugMessage("Valid fontsize: -3 to 5");
        return;
    }
    g_guiSettings.fontSize = size;
    if (g_pConfig)
        g_pConfig->Write("fontsize", size);
    GuiRecreateFonts();
}

void cmdTimestamp(char *)
{
    pChatWindow->SetTimestamps(!pChatWindow->GetTimestamps());
    g_guiSettings.timestamps = pChatWindow->GetTimestamps();
    if (g_pConfig)
        g_pConfig->Write("timestamp", g_guiSettings.timestamps ? 1 : 0);
}

void cmdNameTagStatus(char *)
{
    if (pNetGame)
        pNetGame->ToggleNameTagStatus();
}

void cmdTestDeathWindow(char *)
{
    if (!pDeathWindow)
        return;
    pDeathWindow->AddMessage("Pooper", "Pooper333", 0xffffffff, 0xffffffff, 1);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 5);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 15);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 14);
    pDeathWindow->AddMessage("Pooper", "Pooper", 0xffffffff, 0xffffffff, 2);
    pDeathWindow->AddMessage(nullptr, "PooperPooperPooper0001", 0xffffffff, 0xffffffff, 5);
    pDeathWindow->AddMessage(nullptr, "Pooper", 0xffffffff, 0xffffffff, 255);
    pDeathWindow->AddMessage("Pooper", "PooperPooperPooper0001", 0xffffffff, 0xffffffff, 0);
}

void cmdHeadMove(char *)
{
    g_bHeadMove = !g_bHeadMove;
    if (g_pConfig)
        g_pConfig->Write("disableheadmove", g_bHeadMove ? 0 : 1);
    pChatWindow->AddInfoMessage(g_bHeadMove ? "-> Head movements enabled" : "-> Head movements disabled");
}

void cmdFpsLimit(char *params)
{
    if (!*params)
        return;
    int value = atoi(params);
    if (!ClientSetFrameLimiter(value))
    {
        pChatWindow->AddInfoMessage("-> Frame Limiter: valid amounts are 20-90");
        return;
    }
    if (g_pConfig)
        g_pConfig->Write("fpslimit", value);
    pChatWindow->AddInfoMessage("-> Frame Limiter: %u", value);
}

// samp prints the streaming budget (CStreaming::ms_memoryAvailable, 0x8a5a80)
void cmdMem(char *)
{
    pChatWindow->AddDebugMessage("Memory: %u", CStreaming::ms_memoryAvailable);
}

void cmdRcon(char *params)
{
    if (params)
        NetSendRcon(params);
}

static void ToggleConfigFlag(const char *key, const char *label, bool offWhenSet)
{
    if (!g_pConfig)
        return;
    int value = g_pConfig->GetIntValue(key) == 1 ? 0 : 1;
    g_pConfig->Write(key, value);
    bool on = offWhenSet ? value == 0 : value == 1;
    pChatWindow->AddInfoMessage("%s: %s", label, on ? "On" : "Off");
}

void cmdAudioMsg(char *)
{
    ToggleConfigFlag("audiomsgoff", "Audio messages", true);
}

void cmdLogUrls(char *)
{
    ToggleConfigFlag("logurls", "URL messages", false);
}

void cmdHudScaleFix(char *)
{
    g_bHudScaleFix = !g_bHudScaleFix;
}

void cmdDebugLabels(char *)
{
    g_bShowVehicleInfo = !g_bShowVehicleInfo;
}

void cmdCameraTargetLabels(char *)
{
    g_bCameraTargetLabels = !g_bCameraTargetLabels;
}

void cmdToggleObjectLight(char *)
{
    g_bObjectLighting = !g_bObjectLighting;
}

// empty in samp too
void cmdCmpStat(char *) {}

void cmdInterior(char *)
{
    CPlayerPed *ped = FindPlayerPed();
    if (ped)
        pChatWindow->AddDebugMessage("Current Interior: %u", ped->GetAreaCode());
}

static void cmdSendChat(char *text)
{
    NetSendChat(text);
}

static void cmdSendCommand(char *text)
{
    NetSendCommand(text);
}

void SetupCommands()
{
    pCmdWindow->SetDefaultCommand(cmdSendChat);
    pCmdWindow->SetSendCommand(cmdSendCommand);
    pCmdWindow->AddCommand("quit", cmdQuit);
    pCmdWindow->AddCommand("q", cmdQuit);
    pCmdWindow->AddCommand("save", cmdSavePos);
    pCmdWindow->AddCommand("rs", cmdRawSave);
    pCmdWindow->AddCommand("rcon", cmdRcon);
    pCmdWindow->AddCommand("mem", cmdMem);
    pCmdWindow->AddCommand("fpslimit", cmdFpsLimit);
    pCmdWindow->AddCommand("pagesize", cmdPageSize);
    pCmdWindow->AddCommand("fontsize", cmdFontSize);
    pCmdWindow->AddCommand("nametagstatus", cmdNameTagStatus);
    pCmdWindow->AddCommand("timestamp", cmdTimestamp);
    pCmdWindow->AddCommand("headmove", cmdHeadMove);
    pCmdWindow->AddCommand("hudscalefix", cmdHudScaleFix);
    pCmdWindow->AddCommand("testdw", cmdTestDeathWindow);
    pCmdWindow->AddCommand("interior", cmdInterior);
    pCmdWindow->AddCommand("togobjlight", cmdToggleObjectLight);
    pCmdWindow->AddCommand("cmpstat", cmdCmpStat);
    pCmdWindow->AddCommand("dl", cmdDebugLabels);
    pCmdWindow->AddCommand("ctd", cmdCameraTargetLabels);
    pCmdWindow->AddCommand("audiomsg", cmdAudioMsg);
    pCmdWindow->AddCommand("logurls", cmdLogUrls);
}
