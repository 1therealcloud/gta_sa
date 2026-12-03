#include "cheat.h"

// Keep legacy storage symbols for SA-MP's fixed-address patch ABI; cheat entry/effects are removed.
bool8 CCheat::m_aCheatsActive[NUM_CHEATS];
bool8 CCheat::m_bHasPlayerCheated = false;
int CCheat::m_nLastScriptBypasstime = 0;
char CCheat::m_CheatString[30];
