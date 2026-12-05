#pragma once

#include <windows.h>
#include <vector>

class CDXUTDialog;
class CDXUTListBoxDL;

// custom model / texture download progress (artwork downloads)
struct DownloadRecord
{
    DWORD row;
    BYTE type;  // 1 model, else texture
    DWORD id;
    BYTE status;  // 0 queued, 1 downloading, 3 failed, 4 done
    DWORD downloaded, total;
};

// samp's download window: a caption with the rate and a type / id / progress list
class CDownloadWindow
{
public:
    std::vector<DownloadRecord> m_records;
    int m_nX, m_nY, m_nWidth, m_nHeight, m_nListHeight;
    CDXUTDialog *m_pDialog;
    CDXUTListBoxDL *m_pList;
    BOOL m_bVisible;
    int m_nColumnCount;
    char m_szColumnTitles[3][129];
    int m_nColumnWidths[3];
    DWORD m_dwCompleted;
    DWORD m_dwMode;
    DWORD m_dwRateTick, m_dwRateBytes;
    float m_fRate;

    CDownloadWindow();
    ~CDownloadWindow();

    void ResetDialogControls(CDXUTDialog *dialog);
    void ResetFonts();
    int GetFilesCount() { return (int)m_records.size(); }
    DownloadRecord *GetRecord(DWORD index) { return index < m_records.size() ? &m_records[index] : nullptr; }
    int FindRecord(DWORD id);
    void ClearRecords();
    void UpdateRecord(BYTE type, DWORD id, BYTE status, DWORD downloaded, DWORD total, int error, const char *detail);
    void Show(DWORD mode);
    void Hide();
    void GetRect(RECT *out);
    void Draw();
};

extern CDownloadWindow *pDownloadWindow;
