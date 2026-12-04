#pragma once

#include <windows.h>

class CNetStats
{
public:
    BOOL m_bVisible;

    CNetStats();
    void Toggle() { m_bVisible = !m_bVisible; }
    void Draw();
};

// the server-side stats window (svrnetstats) shares the layout
class CSvrNetStats
{
public:
    BOOL m_bVisible;
    char m_szText[4096];

    CSvrNetStats();
    void SetText(const char *text);
    void Draw();
};

extern CNetStats *pNetStats;
extern CSvrNetStats *pSvrNetStats;
