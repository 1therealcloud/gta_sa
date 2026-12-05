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
#include "netapi.h"
#include "../guiinterface.h"
#include "../audiostream.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void SavePositionTo(const char *file, bool raw, char *params)
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return;
    FILE *out = nullptr;
    fopen_s(&out, file, "a");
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
            fprintf(out, "%u,%.4f,%.4f,%.4f,%.4f,%u,%u ; %s\r\n", vehicle->GetModelIndex(), p.x, p.y, p.z,
                    HeadingDegrees(vehicle), vehicle->m_colour1, vehicle->m_colour2, params);
        else
            fprintf(out, "AddStaticVehicle(%u,%.4f,%.4f,%.4f,%.4f,%u,%u); // %s\r\n", vehicle->GetModelIndex(), p.x, p.y,
                    p.z, HeadingDegrees(vehicle), vehicle->m_colour1, vehicle->m_colour2, params);
        pChatWindow->AddInfoMessage("-> InCar position saved");
    }
    else
    {
        const CVector &p = ped->GetPosition();
        if (raw)
            fprintf(out, "%.4f,%.4f,%.4f,%.4f ; %s\r\n", p.x, p.y, p.z, HeadingDegrees(ped), params);
        else
            fprintf(out, "AddPlayerClass(%u,%.4f,%.4f,%.4f,%.4f,0,0,0,0,0,0); // %s\r\n", ped->GetModelIndex(), p.x,
                    p.y, p.z, HeadingDegrees(ped), params);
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
    pChatWindow->AddInfoMessage("-> Chat page size set to %d", size);
}

void cmdFontSize(char *params)
{
    int size = *params ? atoi(params) : 100;
    if (size < -3 || size > 5)
    {
        pChatWindow->AddDebugMessage("fontsize [-3 to 5] (0 is default)");
        return;
    }
    g_guiSettings.fontSize = size;
    GuiRecreateFonts();
}

void cmdTimestamp(char *)
{
    pChatWindow->SetTimestamps(!pChatWindow->GetTimestamps());
    g_guiSettings.timestamps = pChatWindow->GetTimestamps();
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
    // the head look-at lives with the ped sync, report only
    pChatWindow->AddInfoMessage("-> Head movements are handled by the player sync");
}

void cmdFpsLimit(char *params)
{
    pChatWindow->AddDebugMessage("fpslimit is controlled by the frame limiter option");
}

void cmdMem(char *)
{
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    pChatWindow->AddDebugMessage("Memory: %u%% used, %llu MB free", status.dwMemoryLoad,
                                 status.ullAvailPhys / (1024 * 1024));
}

void cmdInterior(char *)
{
    CPlayerPed *ped = FindPlayerPed();
    if (ped)
        pChatWindow->AddDebugMessage("Current Interior: %u", ped->GetAreaCode());
}

static void cmdAudioMsg(char *)
{
    NetAudioStreamToggleMessages();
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
    pCmdWindow->AddCommand("pagesize", cmdPageSize);
    pCmdWindow->AddCommand("fontsize", cmdFontSize);
    pCmdWindow->AddCommand("timestamp", cmdTimestamp);
    pCmdWindow->AddCommand("nametagstatus", cmdNameTagStatus);
    pCmdWindow->AddCommand("testdw", cmdTestDeathWindow);
    pCmdWindow->AddCommand("headmove", cmdHeadMove);
    pCmdWindow->AddCommand("fpslimit", cmdFpsLimit);
    pCmdWindow->AddCommand("mem", cmdMem);
    pCmdWindow->AddCommand("interior", cmdInterior);
    pCmdWindow->AddCommand("audiomsg", cmdAudioMsg);
}
