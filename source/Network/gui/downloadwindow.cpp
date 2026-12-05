#include "downloadwindow.h"
#include "fontrender.h"
#include "guidialog.h"

#include <stdio.h>

CDownloadWindow *pDownloadWindow;

CDownloadWindow::CDownloadWindow() : m_bVisible(FALSE), m_dwMode(0)
{
    m_pDialog = new CGuiDialog;
    m_pDialog->EnableCaption(true);
    m_pDialog->SetCaptionFont(GUI_FONT_SMALL);
    m_pDialog->SetCaptionText("Downloading server files");
    m_pDialog->EnableMouseInput(false);
    m_pDialog->SetVisible(false);
}

CDownloadWindow::~CDownloadWindow()
{
    delete m_pDialog;
}

int CDownloadWindow::FindRecord(DWORD id)
{
    for (size_t i = 0; i < m_records.size(); i++)
        if (m_records[i].id == id)
            return (int)i;
    return -1;
}

void CDownloadWindow::UpdateRecord(BYTE type, DWORD id, BYTE status, DWORD downloaded, DWORD total, int error,
                                   const char *detail)
{
    int index = FindRecord(id);
    if (index < 0)
    {
        m_records.push_back(DownloadRecord());
        index = (int)m_records.size() - 1;
    }
    DownloadRecord &r = m_records[index];
    r.type = type;
    r.id = id;
    r.status = status;
    r.downloaded = downloaded;
    r.total = total;
    r.error = error;
    r.detail = detail ? detail : "";
}

void CDownloadWindow::Show(DWORD mode)
{
    m_dwMode = mode;
    m_bVisible = TRUE;
    m_pDialog->SetVisible(true);
}

void CDownloadWindow::Hide()
{
    m_bVisible = FALSE;
    m_pDialog->SetVisible(false);
}

void CDownloadWindow::GetRect(RECT *out)
{
    int w = 500, h = 300;
    out->left = GuiScreenWidth() / 2 - w / 2;
    out->top = GuiScreenHeight() / 2 - h / 2;
    out->right = out->left + w;
    out->bottom = out->top + h;
}

void CDownloadWindow::Draw()
{
    if (!m_bVisible)
        return;
    RECT r;
    GetRect(&r);
    int lh = pDefaultFont->m_pSmallFont->GetHeight();
    m_pDialog->SetLocation(r.left, r.top);
    m_pDialog->SetSize(r.right - r.left, r.bottom - r.top);
    m_pDialog->SetCaptionHeight(lh + 8);

    // one progress bar per visible record, newest at the bottom
    int rows = (m_pDialog->ClientHeight() - 8) / (lh + 6);
    while (m_pDialog->GetControlCount() < rows)
    {
        int i = m_pDialog->GetControlCount();
        m_pDialog->AddProgressBar(i, 10, 6 + i * (lh + 6), r.right - r.left - 20, lh + 2);
    }
    int first = (int)m_records.size() > rows ? (int)m_records.size() - rows : 0;
    for (int i = 0; i < m_pDialog->GetControlCount(); i++)
    {
        CGuiProgressBar *bar = (CGuiProgressBar *)m_pDialog->GetControlAt(i);
        int index = first + i;
        bar->SetVisible(i < rows && index < (int)m_records.size());
        if (!bar->GetVisible())
            continue;
        const DownloadRecord &rec = m_records[index];
        bar->SetValue(rec.total ? (float)rec.downloaded / rec.total : (rec.status == 2 ? 1.0f : 0.0f));
        bar->m_dwFillColor = rec.status == 3 ? 0xff802020 : 0xff284050;
        char text[256];
        sprintf_s(text, "%s %u/%u KB", rec.detail.c_str(), rec.downloaded >> 10, rec.total >> 10);
        bar->SetText(text);
        bar->SetLocation(10, 6 + i * (lh + 6));
        bar->SetSize(r.right - r.left - 20, lh + 2);
    }
    m_pDialog->OnRender();
}
