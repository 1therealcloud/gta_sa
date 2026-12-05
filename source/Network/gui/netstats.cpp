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

// samp: title then one DrawText per newline terminated line, no backdrop
static void DrawStatsBox(const char *title, const char *body)
{
    static char line[16384];
    FontSize probe = pDefaultFont->GetTextScreenSize("Y", 0);
    int right = GuiScreenWidth() - 150;
    RECT rtitle = {10, 10, right, 10 + probe.cy};
    pDefaultFont->DrawText(title, rtitle, 0xff8888ee, TRUE);
    int top = 10 + probe.cy, bottom = 10 + probe.cy * 2;
    int used = 0;
    for (const char *text = body; *text && used < (int)sizeof(line) - 1; ++text)
    {
        line[used] = *text;
        if (*text == '\n')
        {
            line[used] = 0;
            RECT rline = {10, top, right, bottom};
            pDefaultFont->DrawText(line, rline, 0xffffffff, TRUE);
            top += probe.cy;
            bottom += probe.cy;
            used = 0;
        }
        else
            ++used;
    }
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
