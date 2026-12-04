#pragma once

class RakClientInterface;

// core rpcs (join, players, vehicles, chat, spawn...)
void RegisterRPCs(RakClientInterface *pRakClient);
void UnRegisterRPCs(RakClientInterface *pRakClient);
