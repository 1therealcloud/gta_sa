#include "netstats.h"
#include "fontrender.h"
#include "guibase.h"
#include "netapi.h"

#include <psapi.h>
#include <stdio.h>
#include <string.h>

#pragma comment(lib, "psapi.lib")

CNetStats *pNetStats;
CSvrNetStats *pSvrNetStats;

static char s_netStatsDisplay[16384];

static void DrawStatsBox(const char *title, const char *body)
{
    SIZE size = pDefaultFont->MeasureText(body);
    int right = GuiScreenWidth() - 150;
    int lh = pDefaultFont->m_nFontHeight;
    GuiDrawRect(5, 5, (float)(right - 5 > size.cx + 20 ? size.cx + 20 : right - 5), (float)(size.cy + lh + 20), 0x96000000);
    RECT rtitle = {10, 10, right, 10 + lh};
    pDefaultFont->RenderText(title, rtitle, 0xff8888ee, TRUE);
    RECT rbody = {10, 15 + lh, right, 15 + lh + size.cy};
    pDefaultFont->RenderText(body, rbody, 0xffffffff, TRUE);
}

CNetStats::CNetStats() : m_bVisible(FALSE)
{
}

void CNetStats::Draw()
{
    if (!m_bVisible)
        return;
    s_netStatsDisplay[0] = 0;
    char line[512];
    PROCESS_MEMORY_COUNTERS memory;
    memset(&memory, 0, sizeof(memory));
    if (GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory)))
    {
        sprintf_s(line, "Process Mem: %uKB Working Set: %uKB\n", (unsigned)(memory.PagefileUsage >> 10),
                  (unsigned)(memory.WorkingSetSize >> 10));
        strcat_s(s_netStatsDisplay, line);
    }
    // rates and raknet counters come from the netcode
    char net[8192];
    NetGetStatisticsString(net, sizeof(net));
    strncat_s(s_netStatsDisplay, net, _TRUNCATE);
    DrawStatsBox("Client Network Stats", s_netStatsDisplay);
}

CSvrNetStats::CSvrNetStats() : m_bVisible(FALSE)
{
    m_szText[0] = 0;
}

void CSvrNetStats::SetText(const char *text)
{
    strncpy_s(m_szText, text ? text : "", _TRUNCATE);
}

void CSvrNetStats::Draw()
{
    if (m_bVisible)
        DrawStatsBox("Server Network Stats", m_szText);
}
