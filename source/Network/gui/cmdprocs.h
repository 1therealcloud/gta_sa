#pragma once

// client-side /commands handled without the server

void cmdQuit(char *params);
void cmdSavePos(char *params);
void cmdRawSave(char *params);
void cmdPageSize(char *params);
void cmdFontSize(char *params);
void cmdTimestamp(char *params);
void cmdNameTagStatus(char *params);
void cmdTestDeathWindow(char *params);
void cmdHeadMove(char *params);
void cmdFpsLimit(char *params);
void cmdMem(char *params);
void cmdInterior(char *params);

// registers the commands above; the netcode adds rcon and the chat default itself
void SetupCommands();

extern bool g_bShowNameTagStatus;
