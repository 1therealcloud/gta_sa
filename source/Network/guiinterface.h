#pragma once

// the gui classes and globals the netcode calls into, owned by gui/gui.cpp

#include "gui/gui.h"

// chat entry points used by the gui input box (implemented in netgame.cpp)
void NetSendChat(const char *szText);
void NetSendCommand(const char *szCommand);
void NetSendRcon(const char *szCommand);
