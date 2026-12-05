#include "downloadwindow.h"
#include "dxutgui.h"
#include "fontrender.h"
#include "gui.h"

#include <stdio.h>
#include <string.h>

CDownloadWindow *pDownloadWindow;

static const char s_title[] = "Updating models..";

CDownloadWindow::CDownloadWindow()
{
    m_nX = m_nY = 0;
    m_nWidth = 640;
    m_nHeight = 300;
    m_nListHeight = 0;
    m_pDialog = nullptr;
    m_pList = nullptr;
    m_bVisible = FALSE;
    m_nColumnCount = 3;
    memset(m_szColumnTitles, 0, sizeof(m_szColumnTitles));
    strcpy_s(m_szColumnTitles[0], "Type");
    strcpy_s(m_szColumnTitles[1], "ID");
    strcpy_s(m_szColumnTitles[2], "Progress");
    m_nColumnWidths[0] = 180;
    m_nColumnWidths[1] = 220;
    m_nColumnWidths[2] = 0;
    m_dwCompleted = 0;
    m_dwMode = 0xffffffff;
    m_dwRateTick = GetTickCount();
    m_dwRateBytes = 0;
    m_fRate = 0.0f;
}

CDownloadWindow::~CDownloadWindow()
{
}

void CDownloadWindow::ResetDialogControls(CDXUTDialog *dialog)
{
    m_pDialog = dialog;
    if (!dialog)
        return;
    m_pList = new CDXUTListBoxDL(dialog);
    dialog->AddControl(m_pList);
    m_pList->SetLocation(2, 2);
    m_pList->SetSize(m_nWidth - 4, m_nHeight - 35);
    m_pList->OnInit();
    m_pList->GetElement(0)->TextureColor.Init(0xc8ffffff, 0xc8808080, 0);
    m_pList->SetEnabled(false);
    m_pList->SetVisible(false);
    m_pList->columnCount = 2;
    m_pList->columnWidths[0] = m_nColumnWidths[0];
    m_pList->columnWidths[1] = m_nColumnWidths[1];
}

void CDownloadWindow::ResetFonts()
{
    if (!m_pDialog)
        return;
    m_pDialog->SetSize(m_nWidth, m_nHeight);
    m_nX = GuiScreenWidth() / 2 - m_nWidth / 2;
    m_nY = GuiScreenHeight() / 2 - m_nHeight / 2;
    m_pDialog->SetLocation(m_nX, m_nY);
    m_nListHeight = m_nHeight - m_pDialog->GetCaptionHeight();
    FontSize measured = pDefaultFont->GetLittleTextScreenSize("Y", 0);
    m_pList->SetLocation(2, measured.cy + 2);
    m_pList->SetSize(m_nWidth - 4, m_nListHeight - measured.cy - 4);
}

void CDownloadWindow::GetRect(RECT *out)
{
    out->left = m_nX;
    out->right = m_nX + m_nWidth;
    out->top = m_nY;
    out->bottom = m_nY + m_nHeight;
}

void CDownloadWindow::Show(DWORD mode)
{
    if (!m_pDialog)
        return;
    m_dwMode = mode;
    FontSize measured = pDefaultFont->GetTextScreenSize("Y", 0);
    m_pDialog->SetCaptionText(s_title);
    m_pDialog->EnableCaption(true);
    m_pDialog->SetCaptionHeight(measured.cy + 4);
    m_pDialog->EnableKeyboardInput(false);
    m_pDialog->EnableMouseInput(false);
    m_pDialog->SetVisible(true);
    m_pList->SetVisible(true);
    m_pList->SetEnabled(true);
    ResetFonts();
    m_bVisible = TRUE;
}

void CDownloadWindow::Hide()
{
    if (m_pDialog)
        m_pDialog->SetVisible(false);
    m_bVisible = FALSE;
    ClearRecords();
    m_dwCompleted = 0;
    m_dwMode = 0xffffffff;
}

void CDownloadWindow::Draw()
{
    if (!m_bVisible)
        return;
    if (m_pDialog)
        m_pDialog->OnRender(10.0f);
    RECT rect;
    GetRect(&rect);
    rect.top += m_pDialog->GetCaptionHeight() + 3;
    rect.left += 16;
    for (int i = 0; i < m_nColumnCount; i++)
    {
        pDefaultFont->DrawLittleText(m_szColumnTitles[i], rect, DT_NOCLIP | DT_SINGLELINE, 0xffa9c4e4, TRUE);
        rect.left += m_nColumnWidths[i];
    }
}

int CDownloadWindow::FindRecord(DWORD id)
{
    for (size_t i = 0; i < m_records.size(); i++)
        if (m_records[i].id == id)
            return (int)i;
    return -1;
}

void CDownloadWindow::ClearRecords()
{
    m_records.clear();
    if (m_pList)
        m_pList->RemoveAllItems();
}

void CDownloadWindow::UpdateRecord(BYTE type, DWORD id, BYTE status, DWORD downloaded, DWORD total, int error,
                                   const char *detail)
{
    if (!m_pList)
        return;
    char text[68];
    DWORD delta;
    int index = FindRecord(id);
    if (index == -1)
    {
        DownloadRecord record;
        record.type = type;
        record.id = id;
        record.status = status;
        record.downloaded = downloaded;
        record.total = total;
        delta = downloaded;
        snprintf(text, 64, type == 1 ? "Model" : "Texture");
        m_pList->AddItem(text, (void *)(INT_PTR)-1, -1);
        record.row = (DWORD)m_records.size();
        m_records.push_back(record);
        snprintf(text, 64, "0x%X", id);
        m_pList->SetSubItemText(record.row, 0, text);
        m_pList->SelectItem(record.row);
        m_pList->GetItem(record.row)->flag = true;
        index = (int)record.row;
    }
    else
    {
        DownloadRecord &record = m_records[index];
        record.status = status;
        delta = downloaded - record.downloaded;
        record.downloaded = downloaded;
    }
    DownloadRecord &record = m_records[index];
    float percentage = 0.0f;
    if (downloaded > 0 && record.total > 0)
        percentage = (float)downloaded * 100.0f / (float)record.total;
    m_dwRateBytes += delta;
    if ((LONG)(GetTickCount() - m_dwRateTick) > 1000)
    {
        m_dwRateTick = GetTickCount();
        m_fRate = m_dwRateBytes > 0 ? m_dwRateBytes * 0.0009765625f : 0.0f;
        m_dwRateBytes = 0;
    }
    text[0] = 0;
    if (status == 0)
        snprintf(text, 64, "0%%");
    else if (status == 1)
        snprintf(text, 64, "%.0f%%", (double)percentage);
    else if (status == 3)
    {
        if (detail)
            snprintf(text, 64, "{CC8888}(%d) %.16s..", error, detail);
        else
            snprintf(text, 64, "{CC8888}Error(%d) %d/%d", error, record.downloaded, record.total);
    }
    else if (status == 4)
    {
        m_dwCompleted++;
        snprintf(text, 64, "{77AA77}%.0f%%", (double)percentage);
    }
    // samp sets stale stack text for other statuses, they get an empty cell here
    m_pList->SetSubItemText(record.row, 1, text);
    if ((LONG)m_dwMode > 0)
    {
        char title[68];
        snprintf(title, 64, "Updating models.. [%d/%d] (%.2f KB/s)", m_dwCompleted, m_dwMode, (double)m_fRate);
        m_pDialog->SetCaptionText(title);
    }
}
