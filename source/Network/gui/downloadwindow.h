#pragma once

#include <windows.h>
#include <vector>
#include <string>

// custom model / texture download progress (artwork downloads)
struct DownloadRecord
{
    BYTE type;  // 0 model, 1 texture
    DWORD id;
    BYTE status;  // 0 queued, 1 downloading, 2 done, 3 failed
    DWORD downloaded, total;
    int error;
    std::string detail;
};

class CDownloadWindow
{
public:
    BOOL m_bVisible;
    DWORD m_dwMode;
    std::vector<DownloadRecord> m_records;

    CDownloadWindow();

    int GetFilesCount() { return (int)m_records.size(); }
    DownloadRecord *GetRecord(DWORD index) { return index < m_records.size() ? &m_records[index] : nullptr; }
    int FindRecord(DWORD id);
    void ClearRecords() { m_records.clear(); }
    void UpdateRecord(BYTE type, DWORD id, BYTE status, DWORD downloaded, DWORD total, int error, const char *detail);
    void Show(DWORD mode);
    void Hide() { m_bVisible = FALSE; }
    void GetRect(RECT *out);
    void Draw();
};

extern CDownloadWindow *pDownloadWindow;
