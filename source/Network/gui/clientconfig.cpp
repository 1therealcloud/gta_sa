#include "clientconfig.h"
#include "guibase.h"
#include "../../win/osw.h"
#include "../../skeleton/skeleton.h"
#include "../../Core/Camera.h"
#include "../../Core/player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Ragdoll/IKChain.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

CConfig *g_pConfig;
BOOL g_bHeadMove = TRUE;
static char s_dataDirectory[MAX_PATH];

CConfig::CConfig(const char *file)
{
    memset(m_entries, 0, sizeof(m_entries));
    memset(m_occupied, 0, sizeof(m_occupied));
    m_filename[0] = 0;
    m_upperBound = 0;
    m_loading = m_saveDeferred = false;
    if (file && *file)
    {
        strncpy_s(m_filename, file, _TRUNCATE);
        Load();
    }
}

CConfig::~CConfig()
{
    for (int i = 0; i < MAX_ENTRIES; i++)
        if (m_occupied[i])
            free(m_entries[i].stringValue);
}

void CConfig::FindFirstFree()
{
    int last = 0;
    for (int i = 0; i < MAX_ENTRIES; i++)
        if (m_occupied[i])
            last = i;
    m_upperBound = last + 1;
}

int CConfig::GetIndex(const char *name)
{
    for (int i = 0; i < m_upperBound; i++)
        if (m_occupied[i] && !_stricmp(name, m_entries[i].name))
            return i;
    return -1;
}

bool CConfig::DoesExist(const char *name)
{
    return GetIndex(name) >= 0;
}

int CConfig::CreateEntry(const char *name)
{
    int index = 0;
    while (index < MAX_ENTRIES && m_occupied[index])
        index++;
    if (index == MAX_ENTRIES || strlen(name) > MAX_ENTRY_NAME)
        return -1;
    ConfigEntry &entry = m_entries[index];
    strncpy_s(entry.name, name, _TRUNCATE);
    _strlwr_s(entry.name);
    entry.readOnly = FALSE;
    entry.type = VALUE_TYPE_NONE;
    entry.stringValue = nullptr;
    m_occupied[index] = TRUE;
    FindFirstFree();
    return index;
}

int CConfig::GetIntValue(const char *name)
{
    int i = GetIndex(name);
    if (i < 0 || m_entries[i].type != VALUE_TYPE_INT)
        return 0;
    return m_entries[i].intValue;
}

float CConfig::GetFloatValue(const char *name)
{
    int i = GetIndex(name);
    if (i < 0 || m_entries[i].type != VALUE_TYPE_FLOAT)
        return 0.0f;
    return m_entries[i].floatValue;
}

const char *CConfig::GetStringValue(const char *name)
{
    int i = GetIndex(name);
    if (i < 0 || m_entries[i].type != VALUE_TYPE_STRING)
        return nullptr;
    return m_entries[i].stringValue;
}

int CConfig::GetType(const char *text)
{
    if (!text || !*text)
        return VALUE_TYPE_NONE;
    size_t length = strlen(text);
    if (length > 1 && text[0] == '"' && text[length - 1] == '"')
        return VALUE_TYPE_STRING;
    return strchr(text, '.') ? VALUE_TYPE_FLOAT : VALUE_TYPE_INT;
}

BOOL CConfig::Save()
{
    if (m_loading)
    {
        m_saveDeferred = true;
        return TRUE;
    }
    if (!m_filename[0])
        return FALSE;
    FILE *file = nullptr;
    fopen_s(&file, m_filename, "w");
    if (!file)
        return FALSE;
    for (int i = 0; i < MAX_ENTRIES; i++)
    {
        if (!m_occupied[i])
            continue;
        ConfigEntry &entry = m_entries[i];
        switch (entry.type)
        {
        case VALUE_TYPE_INT:
            fprintf(file, "%s=%d\n", entry.name, entry.intValue);
            break;
        case VALUE_TYPE_STRING:
            if (entry.stringValue)
                fprintf(file, "%s=\"%s\"\n", entry.name, entry.stringValue);
            break;
        case VALUE_TYPE_FLOAT:
            fprintf(file, "%s=%f\n", entry.name, (double)entry.floatValue);
            break;
        }
    }
    fclose(file);
    return TRUE;
}

// read-only entries refuse plain writes, a read-only write locks the entry
int CConfig::PrepareWrite(const char *name, BOOL readOnly)
{
    int i = GetIndex(name);
    if (i < 0)
        i = CreateEntry(name);
    if (i < 0)
        return -1;
    if (!readOnly && m_entries[i].readOnly)
        return -1;
    if (readOnly)
        m_entries[i].readOnly = TRUE;
    return i;
}

BOOL CConfig::Write(const char *name, int value, BOOL readOnly)
{
    int i = PrepareWrite(name, readOnly);
    if (i < 0)
        return FALSE;
    m_entries[i].intValue = value;
    m_entries[i].type = VALUE_TYPE_INT;
    Save();
    return TRUE;
}

BOOL CConfig::Write(const char *name, const char *value, BOOL readOnly)
{
    int i = PrepareWrite(name, readOnly);
    if (i < 0)
        return FALSE;
    char *copy = _strdup(value ? value : "");
    if (!copy)
        return FALSE;
    free(m_entries[i].stringValue);
    m_entries[i].stringValue = copy;
    m_entries[i].type = VALUE_TYPE_STRING;
    Save();
    return TRUE;
}

BOOL CConfig::Write(const char *name, float value, BOOL readOnly)
{
    int i = PrepareWrite(name, readOnly);
    if (i < 0)
        return FALSE;
    m_entries[i].floatValue = value;
    m_entries[i].type = VALUE_TYPE_FLOAT;
    Save();
    return TRUE;
}

void CConfig::WriteRaw(const char *name, char *value)
{
    switch (GetType(value))
    {
    case VALUE_TYPE_FLOAT:
        Write(name, (float)atof(value));
        break;
    case VALUE_TYPE_STRING:
    {
        size_t length = strlen(value);
        memmove(value, value + 1, length - 1);
        value[length - 2] = 0;
        Write(name, value);
        break;
    }
    case VALUE_TYPE_INT:
        Write(name, atoi(value));
        break;
    }
}

BOOL CConfig::Load()
{
    FILE *file = nullptr;
    fopen_s(&file, m_filename, "r");
    if (!file)
        return FALSE;
    m_loading = true;
    char line[260], name[260], value[260];
    while (fgets(line, 256, file))
    {
        char *p = line;
        int nameLength = 0, valueLength = 0;
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p || *p == ';' || *p == '\n' || *p == '[')
            continue;
        while (*p && *p != ' ' && *p != '=' && *p != '\n' && *p != '\t' && *p != ';')
            name[nameLength++] = (char)toupper((unsigned char)*p++);
        if (!nameLength)
            continue;
        name[nameLength] = 0;
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p != '=')
            continue;
        do
            p++;
        while (*p == ' ' || *p == '\t');
        while (*p && *p != '\n')
            value[valueLength++] = *p++;
        if (!valueLength)
            continue;
        value[valueLength] = 0;
        p = value + valueLength - 1;
        while (p >= value && (*p == ' ' || *p == '\t' || *p == '\r'))
            *p-- = 0;
        WriteRaw(name, value);
    }
    fclose(file);
    m_loading = false;
    if (m_saveDeferred)
    {
        m_saveDeferred = false;
        Save();
    }
    return TRUE;
}

const char *ClientGetDataDirectory()
{
    return s_dataDirectory;
}

static bool PathExists(const char *path)
{
    struct _stat info;
    return _stat(path, &info) == 0;
}

static void InitialisePaths()
{
    const char *userFiles = InitUserDirectories();
    if (!userFiles || !*userFiles)
    {
        GetCurrentDirectoryA(sizeof(s_dataDirectory), s_dataDirectory);
        return;
    }
    snprintf(s_dataDirectory, sizeof(s_dataDirectory), "%s\\SAMP", userFiles);
    if (!PathExists(s_dataDirectory))
        CreateDirectoryA(s_dataDirectory, nullptr);
    char screens[MAX_PATH];
    snprintf(screens, sizeof(screens), "%s\\screens", s_dataDirectory);
    if (!PathExists(screens))
        CreateDirectoryA(screens, nullptr);
}

// samp only moves the engine's fps cap, the menu frame limiter still gates it
bool ClientSetFrameLimiter(int fps)
{
    if (fps < 20 || fps > 90)
        return false;
    RsGlobal.maxFPS = fps;
    return true;
}

void ClientConfigInitialise()
{
    if (g_pConfig)
        return;
    InitialisePaths();
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\sa-mp.cfg", s_dataDirectory);
    g_pConfig = new CConfig(path);

    // gui keys samp reads straight from the config
    g_guiSettings.fontSize = g_pConfig->GetIntValue("fontsize");
    g_guiSettings.fontWeight = g_pConfig->GetIntValue("fontweight");
    const char *face = g_pConfig->GetStringValue("fontface");
    if (face && *face)
        strncpy_s(g_guiSettings.fontFace, face, _TRUNCATE);
    g_guiSettings.timestamps = g_pConfig->GetIntValue("timestamp") != 0;
    int pageSize = g_pConfig->GetIntValue("pagesize");
    if (pageSize >= 10 && pageSize <= 20)
        g_guiSettings.pageSize = pageSize;
    g_guiSettings.directMode = g_pConfig->GetIntValue("directmode") != 0;

    int limit = g_pConfig->GetIntValue("fpslimit");
    if (!limit)
    {
        g_pConfig->Write("fpslimit", 48);
        limit = 48;
    }
    ClientSetFrameLimiter(limit);

    if (!g_pConfig->DoesExist("multicore"))
        g_pConfig->Write("multicore", 1);
    if (!g_pConfig->GetIntValue("multicore"))
        SetProcessAffinityMask(GetCurrentProcess(), 1);

    g_bHeadMove = g_pConfig->GetIntValue("disableheadmove") == 0;
}

void ClientConfigShutdown()
{
    delete g_pConfig;
    g_pConfig = nullptr;
}

// samp's head move, the local head tracks a point ahead of the camera
void ClientProcessHeadMove()
{
    static DWORD lastUpdate;
    if (!g_bHeadMove)
        return;
    CPlayerPed *ped = FindPlayerPed();
    if (!ped || ped->m_nPedFlags.bInVehicle)
        return;
    DWORD now = GetTickCount();
    if (now - lastUpdate < 250)
        return;
    lastUpdate = now;
    CVector cameraForward = TheCamera.GetForward();
    CVector lookAtPos = TheCamera.GetPosition() + 20.0f * cameraForward;
    g_ikChainMan.LookAt("ProcHeadMove", ped, nullptr, 3000, -1, &lookAtPos, false, LOOK_AT_DEFAULT_SPEED,
                        LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
}
