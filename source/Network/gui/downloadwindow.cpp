#include "downloadwindow.h"
#include "fontrender.h"
#include "guibase.h"

#include <stdio.h>

CDownloadWindow *pDownloadWindow;

CDownloadWindow::CDownloadWindow() : m_bVisible(FALSE), m_dwMode(0)
{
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
    CGuiFont *font = pDefaultFont->m_pSmallFont;
    GuiDrawRect((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top), 0xdc000000);
    int lh = font->GetHeight();
    font->DrawText("Downloading server files", (float)r.left + 10, (float)r.top + 6, 0xffa9c4e4);

    // newest records at the bottom, as many as fit
    int rows = (r.bottom - r.top - lh - 20) / (lh + 6);
    int first = (int)m_records.size() > rows ? (int)m_records.size() - rows : 0;
    float y = (float)r.top + lh + 14;
    for (int i = first; i < (int)m_records.size(); i++)
    {
        const DownloadRecord &rec = m_records[i];
        float pct = rec.total ? (float)rec.downloaded / rec.total : (rec.status == 2 ? 1.0f : 0.0f);
        float bw = (float)(r.right - r.left - 20);
        GuiDrawRect((float)r.left + 10, y, bw, (float)lh + 2, 0xff202020);
        GuiDrawRect((float)r.left + 10, y, bw * pct, (float)lh + 2, rec.status == 3 ? 0xff802020 : 0xff284050);
        char text[256];
        sprintf_s(text, "%s %u/%u KB", rec.detail.c_str(), rec.downloaded >> 10, rec.total >> 10);
        font->DrawText(text, (float)r.left + 14, y + 1, 0xffffffff);
        y += lh + 6;
    }
}
