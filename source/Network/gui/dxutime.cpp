#include "dxutgui.h"
#include "fontrender.h"

#include <immdev.h>
#include <assert.h>
#include <stdlib.h>
#include <wctype.h>
#include <strsafe.h>

// imm32 and version are linked directly instead of dxut's GetProcAddress dummies
#pragma comment(lib, "imm32.lib")
#pragma comment(lib, "version.lib")

// ime constants
#define CHT_IMEFILENAME1 "TINTLGNT.IME" // new phonetic
#define CHT_IMEFILENAME2 "CINTLGNT.IME" // new chang jie
#define CHT_IMEFILENAME3 "MSTCIPHA.IME" // phonetic 5.1
#define CHS_IMEFILENAME1 "PINTLGNT.IME" // mspy1.5/2/3
#define CHS_IMEFILENAME2 "MSSCIPYA.IME" // mspy3 for officexp

#define LANG_CHT MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL)
#define LANG_CHS MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED)
#define _CHT_HKL ((HKL)(INT_PTR)0xE0080404)  // new phonetic
#define _CHT_HKL2 ((HKL)(INT_PTR)0xE0090404) // new chang jie
#define _CHS_HKL ((HKL)(INT_PTR)0xE00E0804)  // mspy
#define MAKEIMEVERSION(major, minor) ((DWORD)(((BYTE)(major) << 24) | ((BYTE)(minor) << 16)))

#define IMEID_CHT_VER42 (LANG_CHT | MAKEIMEVERSION(4, 2))
#define IMEID_CHT_VER43 (LANG_CHT | MAKEIMEVERSION(4, 3))
#define IMEID_CHT_VER44 (LANG_CHT | MAKEIMEVERSION(4, 4))
#define IMEID_CHT_VER50 (LANG_CHT | MAKEIMEVERSION(5, 0))
#define IMEID_CHT_VER51 (LANG_CHT | MAKEIMEVERSION(5, 1))
#define IMEID_CHT_VER52 (LANG_CHT | MAKEIMEVERSION(5, 2))
#define IMEID_CHT_VER60 (LANG_CHT | MAKEIMEVERSION(6, 0))
#define IMEID_CHS_VER41 (LANG_CHS | MAKEIMEVERSION(4, 1))
#define IMEID_CHS_VER42 (LANG_CHS | MAKEIMEVERSION(4, 2))
#define IMEID_CHS_VER53 (LANG_CHS | MAKEIMEVERSION(5, 3))

// locale invariant id, missing before winxp
#define LCID_INVARIANT MAKELCID(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), SORT_DEFAULT)

// traditional chinese ime reading string api, loaded from the current ime module
static HINSTANCE s_hDllIme;
static UINT(WINAPI *_GetReadingString)(HIMC, UINT, LPWSTR, PINT, BOOL *, PUINT);
static BOOL(WINAPI *_ShowReadingWindow)(HIMC, BOOL);
static bool s_bImeInitialized;

HKL CDXUTIMEEditBox::s_hklCurrent;
bool CDXUTIMEEditBox::s_bVerticalCand;
WCHAR CDXUTIMEEditBox::s_aszIndicator[5][3] = {
    L"En", L"\x7B80", L"\x7E41", L"\xAC00", L"\x3042",
};
LPWSTR CDXUTIMEEditBox::s_wszCurrIndicator = CDXUTIMEEditBox::s_aszIndicator[0];
bool CDXUTIMEEditBox::s_bInsertOnType;
HIMC CDXUTIMEEditBox::s_hImcDef;
CDXUTIMEEditBox::IMESTATE CDXUTIMEEditBox::s_ImeState = IMEUI_STATE_OFF;
bool CDXUTIMEEditBox::s_bEnableImeSystem;
POINT CDXUTIMEEditBox::s_ptCompString;
int CDXUTIMEEditBox::s_nCompCaret;
int CDXUTIMEEditBox::s_nFirstTargetConv;
CUniBuffer CDXUTIMEEditBox::s_CompString = CUniBuffer(0);
BYTE CDXUTIMEEditBox::s_abCompStringAttr[MAX_COMPSTRING_SIZE];
DWORD CDXUTIMEEditBox::s_adwCompStringClause[MAX_COMPSTRING_SIZE];
WCHAR CDXUTIMEEditBox::s_wszReadingString[32];
CDXUTIMEEditBox::CCandList CDXUTIMEEditBox::s_CandList;
bool CDXUTIMEEditBox::s_bShowReadingWindow;
bool CDXUTIMEEditBox::s_bHorizontalReading;
bool CDXUTIMEEditBox::s_bChineseIME;
CGrowableArray<CDXUTIMEEditBox::CInputLocale> CDXUTIMEEditBox::s_Locale;

DWORD g_inputImeActivityTick;

CDXUTIMEEditBox::CDXUTIMEEditBox(CDXUTDialog *pDialog)
{
    CDXUTIMEEditBox::Initialize();

    m_Type = DXUT_CONTROL_IMEEDITBOX;
    m_pDialog = pDialog;

    // samp: every new ime box switches the ime system off until InputEnableIme
    s_bEnableImeSystem = false;
    m_nIndicatorWidth = 0;
    m_ReadingColor = 0xf0ffffff;
    m_ReadingWinColor = 0xf0000000;
    m_ReadingSelColor = 0xffff0000;
    m_ReadingSelBkColor = 0xf0505050;
    m_CandidateColor = 0xffc8c8c8;
    m_CandidateWinColor = 0xf0000000;
    m_CandidateSelColor = 0xffffffff;
    m_CandidateSelBkColor = 0xf09e9e9e;
    m_CompColor = 0xffc8c8ff;
    m_CompWinColor = 0xf0000000;
    m_CompCaretColor = 0xffffffff;
    m_CompTargetColor = 0xffffffff;
    m_CompTargetBkColor = 0xff969696;
    m_CompTargetNonColor = 0xffffff00;
    m_CompTargetNonBkColor = 0xff969696;
    m_IndicatorImeColor = 0xffc8c8ff;
    m_IndicatorEngColor = 0xffffffff;
    m_IndicatorBkColor = 0xffffffff;
    ZeroMemory(&m_rcIndicator, sizeof(m_rcIndicator));
}

CDXUTIMEEditBox::~CDXUTIMEEditBox() {}

void CDXUTIMEEditBox::SendKey(BYTE nVirtKey)
{
    keybd_event(nVirtKey, 0, 0, 0);
    keybd_event(nVirtKey, 0, KEYEVENTF_KEYUP, 0);
}

void CDXUTIMEEditBox::UpdateRects()
{
    if (!s_bEnableImeSystem)
    {
        CDXUTEditBox::UpdateRects();
        return;
    }
    // make room for the indicator button
    int nWidth = m_width;
    m_width -= m_nIndicatorWidth + m_nBorder * 2;
    CDXUTEditBox::UpdateRects();
    m_width = nWidth;

    SetRect(&m_rcIndicator, m_rcBoundingBox.right, m_rcBoundingBox.top, m_x + m_width, m_rcBoundingBox.bottom);
    m_rcBoundingBox.right = m_rcBoundingBox.left + m_width;
}

// 0 for non chinese / old chinese ime, else version | language (index 0) or dwFileVersionLS (index 1)
DWORD CDXUTIMEEditBox::GetImeId(UINT uIndex)
{
    static HKL hklPrev = 0;
    static DWORD dwID[2] = {0, 0};

    DWORD dwVerSize;
    DWORD dwVerHandle;
    LPVOID lpVerBuffer;
    LPVOID lpVerData;
    UINT cbVerData;
    char szTmp[1024];

    if (uIndex >= sizeof(dwID) / sizeof(dwID[0]))
        return 0;

    if (hklPrev == s_hklCurrent)
        return dwID[uIndex];

    hklPrev = s_hklCurrent;

    if (!((s_hklCurrent == _CHT_HKL) || (s_hklCurrent == _CHT_HKL2) || (s_hklCurrent == _CHS_HKL)))
    {
        dwID[0] = dwID[1] = 0;
        return dwID[uIndex];
    }

    if (!ImmGetIMEFileNameA(s_hklCurrent, szTmp, (sizeof(szTmp) / sizeof(szTmp[0])) - 1))
    {
        dwID[0] = dwID[1] = 0;
        return dwID[uIndex];
    }

    // ime without the reading string api
    if (!_GetReadingString)
    {
        if ((CompareStringA(LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, CHT_IMEFILENAME1, -1) != CSTR_EQUAL) &&
            (CompareStringA(LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, CHT_IMEFILENAME2, -1) != CSTR_EQUAL) &&
            (CompareStringA(LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, CHT_IMEFILENAME3, -1) != CSTR_EQUAL) &&
            (CompareStringA(LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, CHS_IMEFILENAME1, -1) != CSTR_EQUAL) &&
            (CompareStringA(LCID_INVARIANT, NORM_IGNORECASE, szTmp, -1, CHS_IMEFILENAME2, -1) != CSTR_EQUAL))
        {
            dwID[0] = dwID[1] = 0;
            return dwID[uIndex];
        }
    }

    dwVerSize = GetFileVersionInfoSizeA(szTmp, &dwVerHandle);
    if (dwVerSize)
    {
        lpVerBuffer = HeapAlloc(GetProcessHeap(), 0, dwVerSize);
        if (lpVerBuffer)
        {
            if (GetFileVersionInfoA(szTmp, dwVerHandle, dwVerSize, lpVerBuffer))
            {
                if (VerQueryValueA(lpVerBuffer, "\\", &lpVerData, &cbVerData))
                {
                    DWORD dwVer = ((VS_FIXEDFILEINFO *)lpVerData)->dwFileVersionMS;
                    dwVer = (dwVer & 0x00ff0000) << 8 | (dwVer & 0x000000ff) << 16;
                    if (_GetReadingString ||
                        (GetLanguage() == LANG_CHT &&
                         (dwVer == MAKEIMEVERSION(4, 2) || dwVer == MAKEIMEVERSION(4, 3) ||
                          dwVer == MAKEIMEVERSION(4, 4) || dwVer == MAKEIMEVERSION(5, 0) ||
                          dwVer == MAKEIMEVERSION(5, 1) || dwVer == MAKEIMEVERSION(5, 2) ||
                          dwVer == MAKEIMEVERSION(6, 0))) ||
                        (GetLanguage() == LANG_CHS && (dwVer == MAKEIMEVERSION(4, 1) ||
                                                       dwVer == MAKEIMEVERSION(4, 2) ||
                                                       dwVer == MAKEIMEVERSION(5, 3))))
                    {
                        dwID[0] = dwVer | GetLanguage();
                        dwID[1] = ((VS_FIXEDFILEINFO *)lpVerData)->dwFileVersionLS;
                    }
                }
            }
            HeapFree(GetProcessHeap(), 0, lpVerBuffer);
        }
    }

    return dwID[uIndex];
}

void CDXUTIMEEditBox::CheckInputLocale()
{
    static HKL hklPrev = 0;
    s_hklCurrent = GetKeyboardLayout(0);
    if (hklPrev == s_hklCurrent)
        return;

    hklPrev = s_hklCurrent;
    switch (GetPrimaryLanguage())
    {
    case LANG_CHINESE:
        s_bVerticalCand = true;
        switch (GetSubLanguage())
        {
        case SUBLANG_CHINESE_SIMPLIFIED:
            s_wszCurrIndicator = s_aszIndicator[INDICATOR_CHS];
            s_bVerticalCand = GetImeId() == 0;
            break;
        case SUBLANG_CHINESE_TRADITIONAL:
            s_wszCurrIndicator = s_aszIndicator[INDICATOR_CHT];
            break;
        default:
            s_wszCurrIndicator = s_aszIndicator[INDICATOR_NON_IME];
            break;
        }
        break;
    case LANG_KOREAN:
        s_wszCurrIndicator = s_aszIndicator[INDICATOR_KOREAN];
        s_bVerticalCand = false;
        break;
    case LANG_JAPANESE:
        s_wszCurrIndicator = s_aszIndicator[INDICATOR_JAPANESE];
        s_bVerticalCand = true;
        break;
    default:
        s_wszCurrIndicator = s_aszIndicator[INDICATOR_NON_IME];
    }

    // non ime: the language abbreviation
    if (s_wszCurrIndicator == s_aszIndicator[INDICATOR_NON_IME])
    {
        WCHAR wszLang[5];
        GetLocaleInfoW(MAKELCID(LOWORD(s_hklCurrent), SORT_DEFAULT), LOCALE_SABBREVLANGNAME, wszLang, 5);
        s_wszCurrIndicator[0] = wszLang[0];
        s_wszCurrIndicator[1] = towlower(wszLang[1]);
    }
}

void CDXUTIMEEditBox::CheckToggleState()
{
    CheckInputLocale();
    bool bIme = ImmIsIME(s_hklCurrent) != 0;
    s_bChineseIME = (GetPrimaryLanguage() == LANG_CHINESE) && bIme;

    HIMC hImc;
    if (nullptr != (hImc = ImmGetContext(DXUTGetHWND())))
    {
        if (s_bChineseIME)
        {
            DWORD dwConvMode, dwSentMode;
            ImmGetConversionStatus(hImc, &dwConvMode, &dwSentMode);
            s_ImeState = (dwConvMode & IME_CMODE_NATIVE) ? IMEUI_STATE_ON : IMEUI_STATE_ENGLISH;
        }
        else
        {
            s_ImeState = (bIme && ImmGetOpenStatus(hImc) != 0) ? IMEUI_STATE_ON : IMEUI_STATE_OFF;
        }
        ImmReleaseContext(DXUTGetHWND(), hImc);
    }
    else
        s_ImeState = IMEUI_STATE_OFF;
}

void CDXUTIMEEditBox::EnableImeSystem(bool bEnable)
{
    s_bEnableImeSystem = bEnable;
}

// called whenever the input locale changes
void CDXUTIMEEditBox::SetupImeApi()
{
    char szImeFile[MAX_PATH + 1];

    _GetReadingString = nullptr;
    _ShowReadingWindow = nullptr;
    if (ImmGetIMEFileNameA(s_hklCurrent, szImeFile, sizeof(szImeFile) / sizeof(szImeFile[0]) - 1) == 0)
        return;

    if (s_hDllIme)
        FreeLibrary(s_hDllIme);
    s_hDllIme = LoadLibraryA(szImeFile);
    if (!s_hDllIme)
        return;
    _GetReadingString =
        (UINT(WINAPI *)(HIMC, UINT, LPWSTR, PINT, BOOL *, PUINT))(GetProcAddress(s_hDllIme, "GetReadingString"));
    _ShowReadingWindow = (BOOL(WINAPI *)(HIMC, BOOL))(GetProcAddress(s_hDllIme, "ShowReadingWindow"));
}

void CDXUTIMEEditBox::ResetCompositionString()
{
    s_nCompCaret = 0;
    s_CompString.SetText(L"");
    ZeroMemory(s_abCompStringAttr, sizeof(s_abCompStringAttr));
}

// truncates the composition string by sending keystrokes to the window
void CDXUTIMEEditBox::TruncateCompString(bool bUseBackSpace, int iNewStrLen)
{
    if (!s_bInsertOnType)
        return;

    HWND window = DXUTGetHWND();
    int cc = lstrlenW(s_CompString.GetBuffer());
    assert(iNewStrLen == 0 || iNewStrLen >= cc);

    // caret to the end of the composition string
    for (int i = 0; i < cc - s_nCompCaret; ++i)
        SendMessageA(window, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageA(window, WM_KEYUP, VK_RIGHT, 0);

    if (bUseBackSpace || m_bInsertMode)
        iNewStrLen = 0;

    // overwrite mode with a shorter new string: delete down to its length
    if (iNewStrLen < cc)
    {
        for (int i = 0; i < cc - iNewStrLen; ++i)
        {
            SendMessageA(window, WM_KEYDOWN, VK_BACK, 0);
            SendMessageW(window, WM_CHAR, VK_BACK, 0);
        }
        SendMessageA(window, WM_KEYUP, VK_BACK, 0);
    }
    else
        iNewStrLen = cc;

    // caret back to the beginning
    for (int i = 0; i < iNewStrLen; ++i)
        SendMessageA(window, WM_KEYDOWN, VK_LEFT, 0);
    SendMessageA(window, WM_KEYUP, VK_LEFT, 0);
}

void CDXUTIMEEditBox::SendCompString()
{
    for (int i = 0; i < lstrlenW(s_CompString.GetBuffer()); ++i)
        MsgProc(WM_CHAR, (WPARAM)s_CompString[i], 0);
}

void CDXUTIMEEditBox::FinalizeString(bool bSend)
{
    HIMC hImc;
    if (nullptr == (hImc = ImmGetContext(DXUTGetHWND())))
        return;

    static bool bProcessing = false;
    if (bProcessing)
    {
        ImmReleaseContext(DXUTGetHWND(), hImc);
        return;
    }
    bProcessing = true;

    if (!s_bInsertOnType && bSend)
    {
        LONG lLength = lstrlenW(s_CompString.GetBuffer());
        // cht ime: drop the trailing double byte space
        if (GetLanguage() == LANG_CHT && s_CompString[lLength - 1] == 0x3000)
            s_CompString[lLength - 1] = 0;
        SendCompString();
    }

    ResetCompositionString();
    ImmNotifyIME(hImc, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
    // korean ime keeps the candidate list open otherwise
    ImmNotifyIME(hImc, NI_CLOSECANDIDATE, 0, 0);
    ImmReleaseContext(DXUTGetHWND(), hImc);
    bProcessing = false;
}

void CDXUTIMEEditBox::GetReadingWindowOrientation(DWORD dwId)
{
    s_bHorizontalReading = (s_hklCurrent == _CHS_HKL) || (s_hklCurrent == _CHT_HKL2) || (dwId == 0);
    if (!s_bHorizontalReading && (dwId & 0x0000FFFF) == LANG_CHT)
    {
        char szRegPath[MAX_PATH];
        HKEY hKey;
        DWORD dwVer = dwId & 0xFFFF0000;
        StringCchCopyA(szRegPath, MAX_PATH, "software\\microsoft\\windows\\currentversion\\");
        StringCchCatA(szRegPath, MAX_PATH, (dwVer >= MAKEIMEVERSION(5, 1)) ? "MSTCIPH" : "TINTLGNT");
        LONG lRc = RegOpenKeyExA(HKEY_CURRENT_USER, szRegPath, 0, KEY_READ, &hKey);
        if (lRc == ERROR_SUCCESS)
        {
            DWORD dwSize = sizeof(DWORD), dwMapping, dwType;
            lRc = RegQueryValueExA(hKey, "Keyboard Mapping", nullptr, &dwType, (PBYTE)&dwMapping, &dwSize);
            if (lRc == ERROR_SUCCESS)
            {
                if ((dwVer <= MAKEIMEVERSION(5, 0) && ((BYTE)dwMapping == 0x22 || (BYTE)dwMapping == 0x23)) ||
                    ((dwVer == MAKEIMEVERSION(5, 1) || dwVer == MAKEIMEVERSION(5, 2)) && (BYTE)dwMapping >= 0x22 &&
                     (BYTE)dwMapping <= 0x24))
                {
                    s_bHorizontalReading = true;
                }
            }
            RegCloseKey(hKey);
        }
    }
}

// reading string on WM_IME_NOTIFY / IMN_PRIVATE
void CDXUTIMEEditBox::GetPrivateReadingString()
{
    DWORD dwId = GetImeId();
    if (!dwId)
    {
        s_bShowReadingWindow = false;
        return;
    }

    HIMC hImc = ImmGetContext(DXUTGetHWND());
    if (!hImc)
    {
        s_bShowReadingWindow = false;
        return;
    }

    DWORD dwReadingStrLen = 0;
    DWORD dwErr = 0;
    WCHAR *pwszReadingStringBuffer = nullptr;
    WCHAR *wstr = 0;
    bool bUnicodeIme = false;
    INPUTCONTEXT *lpIC = nullptr;

    if (_GetReadingString)
    {
        UINT uMaxUiLen;
        BOOL bVertical;
        dwReadingStrLen = _GetReadingString(hImc, 0, nullptr, (PINT)&dwErr, &bVertical, &uMaxUiLen);
        if (dwReadingStrLen)
        {
            wstr = pwszReadingStringBuffer =
                (LPWSTR)HeapAlloc(GetProcessHeap(), 0, sizeof(WCHAR) * dwReadingStrLen);
            if (!pwszReadingStringBuffer)
            {
                ImmReleaseContext(DXUTGetHWND(), hImc);
                return;
            }
            dwReadingStrLen = _GetReadingString(hImc, dwReadingStrLen, wstr, (PINT)&dwErr, &bVertical, &uMaxUiLen);
        }

        s_bHorizontalReading = !bVertical;
        bUnicodeIme = true;
    }
    else
    {
        // old imes: dig the string out of the private context
        lpIC = ImmLockIMC(hImc);

        LPBYTE p = 0;
        switch (dwId)
        {
        case IMEID_CHT_VER42:
        case IMEID_CHT_VER43:
        case IMEID_CHT_VER44:
            p = *(LPBYTE *)((LPBYTE)ImmLockIMCC(lpIC->hPrivate) + 24);
            if (!p)
                break;
            dwReadingStrLen = *(DWORD *)(p + 7 * 4 + 32 * 4);
            dwErr = *(DWORD *)(p + 8 * 4 + 32 * 4);
            wstr = (WCHAR *)(p + 56);
            bUnicodeIme = true;
            break;

        case IMEID_CHT_VER50:
            p = *(LPBYTE *)((LPBYTE)ImmLockIMCC(lpIC->hPrivate) + 3 * 4);
            if (!p)
                break;
            p = *(LPBYTE *)((LPBYTE)p + 1 * 4 + 5 * 4 + 4 * 2);
            if (!p)
                break;
            dwReadingStrLen = *(DWORD *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4 + 16);
            dwErr = *(DWORD *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4 + 16 + 1 * 4);
            wstr = (WCHAR *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4);
            bUnicodeIme = false;
            break;

        case IMEID_CHT_VER51:
        case IMEID_CHT_VER52:
        case IMEID_CHS_VER53:
            p = *(LPBYTE *)((LPBYTE)ImmLockIMCC(lpIC->hPrivate) + 4);
            if (!p)
                break;
            p = *(LPBYTE *)((LPBYTE)p + 1 * 4 + 5 * 4);
            if (!p)
                break;
            dwReadingStrLen = *(DWORD *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4 + 16 * 2);
            dwErr = *(DWORD *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4 + 16 * 2 + 1 * 4);
            wstr = (WCHAR *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4);
            bUnicodeIme = true;
            break;

        case IMEID_CHS_VER41:
        {
            int nOffset = (GetImeId(1) >= 0x00000002) ? 8 : 7;
            p = *(LPBYTE *)((LPBYTE)ImmLockIMCC(lpIC->hPrivate) + nOffset * 4);
            if (!p)
                break;
            dwReadingStrLen = *(DWORD *)(p + 7 * 4 + 16 * 2 * 4);
            dwErr = *(DWORD *)(p + 8 * 4 + 16 * 2 * 4);
            dwErr = __min(dwErr, dwReadingStrLen);
            wstr = (WCHAR *)(p + 6 * 4 + 16 * 2 * 1);
            bUnicodeIme = true;
            break;
        }

        case IMEID_CHS_VER42:
        {
            // every supported windows is nt, dxut asks GetVersionEx here
            int nTcharSize = sizeof(WCHAR);
            p = *(LPBYTE *)((LPBYTE)ImmLockIMCC(lpIC->hPrivate) + 1 * 4 + 1 * 4 + 6 * 4);
            if (!p)
                break;
            dwReadingStrLen = *(DWORD *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4 + 16 * nTcharSize);
            dwErr = *(DWORD *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4 + 16 * nTcharSize + 1 * 4);
            wstr = (WCHAR *)(p + 1 * 4 + (16 * 2 + 2 * 4) + 5 * 4);
            bUnicodeIme = true;
        }
        }
    }

    // the reading string goes into the candidate list first
    s_CandList.awszCandidate[0][0] = 0;
    s_CandList.awszCandidate[1][0] = 0;
    s_CandList.awszCandidate[2][0] = 0;
    s_CandList.awszCandidate[3][0] = 0;
    s_CandList.dwCount = dwReadingStrLen;
    s_CandList.dwSelection = (DWORD)-1;
    if (bUnicodeIme)
    {
        UINT i;
        for (i = 0; i < dwReadingStrLen; ++i)
        {
            if (dwErr <= i && s_CandList.dwSelection == (DWORD)-1)
                s_CandList.dwSelection = i;
            s_CandList.awszCandidate[i][0] = wstr[i];
            s_CandList.awszCandidate[i][1] = 0;
        }
        s_CandList.awszCandidate[i][0] = 0;
    }
    else
    {
        char *p = (char *)wstr;
        DWORD i, j;
        for (i = 0, j = 0; i < dwReadingStrLen; ++i, ++j)
        {
            if (dwErr <= i && s_CandList.dwSelection == (DWORD)-1)
                s_CandList.dwSelection = j;
            WCHAR wszCodePage[8];
            UINT uCodePage = CP_ACP;
            if (GetLocaleInfoW(MAKELCID(GetLanguage(), SORT_DEFAULT), LOCALE_IDEFAULTANSICODEPAGE, wszCodePage,
                               sizeof(wszCodePage) / sizeof(wszCodePage[0])))
            {
                uCodePage = wcstoul(wszCodePage, nullptr, 0);
            }
            MultiByteToWideChar(uCodePage, 0, p + i, IsDBCSLeadByteEx(uCodePage, p[i]) ? 2 : 1,
                                s_CandList.awszCandidate[j], 1);
            if (IsDBCSLeadByteEx(uCodePage, p[i]))
                ++i;
        }
        s_CandList.awszCandidate[j][0] = 0;
        s_CandList.dwCount = j;
    }
    if (!_GetReadingString)
    {
        ImmUnlockIMCC(lpIC->hPrivate);
        ImmUnlockIMC(hImc);
        GetReadingWindowOrientation(dwId);
    }
    ImmReleaseContext(DXUTGetHWND(), hImc);

    if (pwszReadingStringBuffer)
        HeapFree(GetProcessHeap(), 0, pwszReadingStringBuffer);

    s_bShowReadingWindow = s_CandList.dwCount > 0;
    if (s_bHorizontalReading)
    {
        s_CandList.nReadingError = -1;
        s_wszReadingString[0] = 0;
        for (UINT i = 0; i < s_CandList.dwCount; ++i)
        {
            if (s_CandList.dwSelection == i)
                s_CandList.nReadingError = lstrlenW(s_wszReadingString);
            StringCchCatW(s_wszReadingString, 32, s_CandList.awszCandidate[i]);
        }
    }

    s_CandList.dwPageSize = MAX_CANDLIST;
}

void CDXUTIMEEditBox::OnFocusIn()
{
    CDXUTEditBox::OnFocusIn();

    if (!s_bEnableImeSystem)
        return;
    ImmAssociateContext(DXUTGetHWND(), s_hImcDef);
    CheckToggleState();

    HIMC hImc;
    if (nullptr != (hImc = ImmGetContext(DXUTGetHWND())))
    {
        if (!s_bEnableImeSystem)
            s_ImeState = IMEUI_STATE_OFF;

        ImmReleaseContext(DXUTGetHWND(), hImc);
        CheckToggleState();
    }
}

void CDXUTIMEEditBox::OnFocusOut()
{
    CDXUTEditBox::OnFocusOut();

    if (!s_bEnableImeSystem)
        return;

    // the comp string is dropped like richedit does
    FinalizeString(false);

    ImmAssociateContext(DXUTGetHWND(), nullptr);
}

bool CDXUTIMEEditBox::StaticMsgProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    HIMC hImc;

    if (!s_bEnableImeSystem)
        return false;

    switch (uMsg)
    {
    case WM_ACTIVATEAPP:
        if (wParam)
        {
            // list of installed keyboard layouts
            UINT cKL = GetKeyboardLayoutList(0, nullptr);
            s_Locale.RemoveAll();
            HKL *phKL = new HKL[cKL];
            if (phKL)
            {
                GetKeyboardLayoutList(cKL, phKL);
                for (UINT i = 0; i < cKL; ++i)
                {
                    CInputLocale Locale;

                    // east asian layouts without an ime are skipped
                    if ((PRIMARYLANGID(LOWORD(phKL[i])) == LANG_CHINESE ||
                         PRIMARYLANGID(LOWORD(phKL[i])) == LANG_JAPANESE ||
                         PRIMARYLANGID(LOWORD(phKL[i])) == LANG_KOREAN) &&
                        !ImmIsIME(phKL[i]))
                        continue;

                    // dxut stops at the first duplicate language instead of skipping it
                    bool bBreak = false;
                    for (int e = 0; e < s_Locale.GetSize(); ++e)
                        if (LOWORD(s_Locale.GetAt(e).m_hKL) == LOWORD(phKL[i]))
                        {
                            bBreak = true;
                            break;
                        }
                    if (bBreak)
                        break;

                    Locale.m_hKL = phKL[i];
                    WCHAR wszDesc[128] = L"";
                    switch (PRIMARYLANGID(LOWORD(phKL[i])))
                    {
                    case LANG_CHINESE:
                        switch (SUBLANGID(LOWORD(phKL[i])))
                        {
                        case SUBLANG_CHINESE_SIMPLIFIED:
                            StringCchCopyW(Locale.m_wszLangAbb, 3, s_aszIndicator[INDICATOR_CHS]);
                            break;
                        case SUBLANG_CHINESE_TRADITIONAL:
                            StringCchCopyW(Locale.m_wszLangAbb, 3, s_aszIndicator[INDICATOR_CHT]);
                            break;
                        default:
                            GetLocaleInfoW(MAKELCID(LOWORD(phKL[i]), SORT_DEFAULT), LOCALE_SABBREVLANGNAME, wszDesc,
                                           128);
                            Locale.m_wszLangAbb[0] = wszDesc[0];
                            Locale.m_wszLangAbb[1] = towlower(wszDesc[1]);
                            Locale.m_wszLangAbb[2] = L'\0';
                            break;
                        }
                        break;
                    case LANG_KOREAN:
                        StringCchCopyW(Locale.m_wszLangAbb, 3, s_aszIndicator[INDICATOR_KOREAN]);
                        break;
                    case LANG_JAPANESE:
                        StringCchCopyW(Locale.m_wszLangAbb, 3, s_aszIndicator[INDICATOR_JAPANESE]);
                        break;
                    default:
                        GetLocaleInfoW(MAKELCID(LOWORD(phKL[i]), SORT_DEFAULT), LOCALE_SABBREVLANGNAME, wszDesc, 128);
                        Locale.m_wszLangAbb[0] = wszDesc[0];
                        Locale.m_wszLangAbb[1] = towlower(wszDesc[1]);
                        Locale.m_wszLangAbb[2] = L'\0';
                        break;
                    }

                    GetLocaleInfoW(MAKELCID(LOWORD(phKL[i]), SORT_DEFAULT), LOCALE_SLANGUAGE, wszDesc, 128);
                    StringCchCopyW(Locale.m_wszLang, 64, wszDesc);

                    s_Locale.Add(Locale);
                }
                delete[] phKL;
            }
        }
        break;

    case WM_INPUTLANGCHANGE:
    {
        UINT uLang = GetPrimaryLanguage();
        CheckToggleState();
        // korean ime always inserts on keystroke
        if (uLang != GetPrimaryLanguage())
            s_bInsertOnType = (GetPrimaryLanguage() == LANG_KOREAN);

        SetupImeApi();
        if (_ShowReadingWindow)
        {
            if (nullptr != (hImc = ImmGetContext(DXUTGetHWND())))
            {
                _ShowReadingWindow(hImc, false);
                ImmReleaseContext(DXUTGetHWND(), hImc);
            }
        }
    }
        return true;

    case WM_IME_SETCONTEXT:
        // dxut clears lparam here, a no-op since it is passed by value
        lParam = 0;
        return false;

    // kept from the default ime handler while the game runs fullscreen
    case WM_IME_STARTCOMPOSITION:
        ResetCompositionString();
        // the comp string has its own caret
        s_bHideCaret = true;
        return true;

    case WM_IME_COMPOSITION:
        return true;
    }

    return false;
}

bool CDXUTIMEEditBox::HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    switch (uMsg)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        DXUTFontNode *pFont = m_pDialog->GetFont(m_Elements.GetAt(9)->iFont);

        // click on the composition string
        int nCompStrWidth;
        s_CompString.CPtoX(s_CompString.GetTextSize(), FALSE, &nCompStrWidth);

        if (s_ptCompString.x <= pt.x && s_ptCompString.y <= pt.y && s_ptCompString.x + nCompStrWidth > pt.x &&
            s_ptCompString.y + pFont->nHeight > pt.y)
        {
            int nCharBodyHit, nCharHit;
            int nTrail;

            s_CompString.XtoCP(pt.x - s_ptCompString.x, &nCharBodyHit, &nTrail);
            if (nTrail && nCharBodyHit < s_CompString.GetTextSize())
                nCharHit = nCharBodyHit + 1;
            else
                nCharHit = nCharBodyHit;

            // move the comp caret with keypresses, close the candidate window first
            HIMC hImc = ImmGetContext(DXUTGetHWND());
            if (!hImc)
                return true;

            ImmNotifyIME(hImc, NI_CLOSECANDIDATE, 0, 0);
            ImmReleaseContext(DXUTGetHWND(), hImc);

            switch (GetPrimaryLanguage())
            {
            case LANG_JAPANESE:
                // converted: move by clause
                if (s_nFirstTargetConv != -1)
                {
                    int nClauseClicked = 0;
                    while ((int)s_adwCompStringClause[nClauseClicked + 1] <= nCharBodyHit)
                        ++nClauseClicked;

                    int nClauseSelected = 0;
                    while ((int)s_adwCompStringClause[nClauseSelected + 1] <= s_nFirstTargetConv)
                        ++nClauseSelected;

                    BYTE nVirtKey = nClauseClicked > nClauseSelected ? VK_RIGHT : VK_LEFT;
                    int nSendCount = abs(nClauseClicked - nClauseSelected);
                    while (nSendCount-- > 0)
                        SendKey(nVirtKey);

                    return true;
                }
                // not converted yet, same as chinese
                [[fallthrough]];

            case LANG_CHINESE:
            {
                BYTE nVirtKey = nCharHit > s_nCompCaret ? VK_RIGHT : VK_LEFT;
                int nSendCount = abs(nCharHit - s_nCompCaret);
                while (nSendCount-- > 0)
                    SendKey(nVirtKey);
                break;
            }
            }

            return true;
        }

        // click on the candidate window
        if (s_CandList.bShowWindow && PtInRect(&s_CandList.rcCandidate, pt))
        {
            if (s_bVerticalCand)
            {
                int nRow = (pt.y - s_CandList.rcCandidate.top) / pFont->nHeight;

                if (nRow < (int)s_CandList.dwCount)
                {
                    switch (GetPrimaryLanguage())
                    {
                    case LANG_CHINESE:
                    case LANG_KOREAN:
                        SendKey((BYTE)('0' + nRow + 1));
                        break;

                    case LANG_JAPANESE:
                    {
                        // move the selection, then right + left closes the window without ending composition
                        BYTE nVirtKey;
                        if (nRow > (int)s_CandList.dwSelection)
                            nVirtKey = VK_DOWN;
                        else
                            nVirtKey = VK_UP;
                        int nNumToHit = abs(int(nRow - s_CandList.dwSelection));
                        for (int nStrike = 0; nStrike < nNumToHit; ++nStrike)
                            SendKey(nVirtKey);

                        SendKey(VK_RIGHT);
                        SendKey(VK_LEFT);
                        break;
                    }
                    }
                }
            }
            else
            {
                // horizontal window: find the entry the character belongs to
                int nCharHit;
                int nTrail;
                s_CandList.HoriCand.XtoCP(pt.x - s_CandList.rcCandidate.left, &nCharHit, &nTrail);

                int nCandidate = s_CandList.dwCount - 1;

                int nEntryStart = 0;
                for (UINT i = 0; i < s_CandList.dwCount; ++i)
                {
                    if (nCharHit >= nEntryStart)
                    {
                        nEntryStart += lstrlenW(s_CandList.awszCandidate[i]) + 1;
                    }
                    else
                    {
                        nCandidate = i - 1;
                        break;
                    }
                }

                switch (GetPrimaryLanguage())
                {
                case LANG_CHINESE:
                case LANG_KOREAN:
                    SendKey((BYTE)('0' + nCandidate + 1));
                    break;
                }
            }

            return true;
        }
    }
    }

    return CDXUTEditBox::HandleMouse(uMsg, pt, wParam, lParam);
}

bool CDXUTIMEEditBox::MsgProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    bool trapped = false;
    HIMC hImc;
    HWND window = DXUTGetHWND();

    static LPARAM lAlt = 0x80000000;
    static LPARAM lCtrl = 0x80000000;
    static LPARAM lShift = 0x80000000;

    if (!s_bEnableImeSystem)
        return CDXUTEditBox::MsgProc(uMsg, wParam, lParam);

    switch (uMsg)
    {
    case WM_IME_COMPOSITION:
    {
        LONG lRet;
        WCHAR wszCompStr[MAX_COMPSTRING_SIZE];

        trapped = true;
        if (nullptr == (hImc = ImmGetContext(window)))
            break;

        if (lParam & GCS_CURSORPOS)
        {
            s_nCompCaret = ImmGetCompositionStringW(hImc, GCS_CURSORPOS, nullptr, 0);
            if (s_nCompCaret < 0)
                s_nCompCaret = 0;
        }

        // the result string goes first, cht sends result and comp together on enter
        if (lParam & GCS_RESULTSTR)
        {
            lRet = ImmGetCompositionStringW(hImc, GCS_RESULTSTR, wszCompStr, sizeof(wszCompStr));
            if (lRet > 0)
            {
                lRet /= sizeof(WCHAR);
                wszCompStr[lRet] = 0;
                TruncateCompString(false, (int)wcslen(wszCompStr));
                s_CompString.SetText(wszCompStr);
                SendCompString();
                ResetCompositionString();
            }
        }

        if (lParam & GCS_COMPSTR)
        {
            lRet = ImmGetCompositionStringW(hImc, GCS_COMPSTR, wszCompStr, sizeof(wszCompStr));
            if (lRet > 0)
            {
                lRet /= sizeof(WCHAR);
                wszCompStr[lRet] = 0;
                TruncateCompString(false, (int)wcslen(wszCompStr));

                s_CompString.SetText(wszCompStr);

                // older cht ime uses the composition string as reading string
                if (GetLanguage() == LANG_CHT && !GetImeId())
                {
                    if (lstrlenW(s_CompString.GetBuffer()))
                    {
                        s_CandList.dwCount = 4;
                        s_CandList.dwSelection = (DWORD)-1;

                        for (int i = 3; i >= 0; --i)
                        {
                            if (i > lstrlenW(s_CompString.GetBuffer()) - 1)
                                s_CandList.awszCandidate[i][0] = 0;
                            else
                            {
                                s_CandList.awszCandidate[i][0] = s_CompString[i];
                                s_CandList.awszCandidate[i][1] = 0;
                            }
                        }
                        s_CandList.dwPageSize = MAX_CANDLIST;
                        ZeroMemory((LPVOID)s_CompString.GetBuffer(), 4 * sizeof(WCHAR));
                        s_bShowReadingWindow = true;
                        GetReadingWindowOrientation(0);
                        if (s_bHorizontalReading)
                        {
                            s_CandList.nReadingError = -1;
                            s_wszReadingString[0] = 0;
                            for (UINT i = 0; i < s_CandList.dwCount; ++i)
                            {
                                if (s_CandList.dwSelection == i)
                                    s_CandList.nReadingError = lstrlenW(s_wszReadingString);
                                StringCchCatW(s_wszReadingString, 32, s_CandList.awszCandidate[i]);
                            }
                        }
                    }
                    else
                    {
                        s_CandList.dwCount = 0;
                        s_bShowReadingWindow = false;
                    }
                }

                if (s_bInsertOnType)
                {
                    // send it to the edit box, then put the caret back
                    SendCompString();
                    int nCount = lstrlenW(s_CompString.GetBuffer() + s_nCompCaret);
                    for (int i = 0; i < nCount; ++i)
                        SendMessageA(window, WM_KEYDOWN, VK_LEFT, 0);
                    SendMessageA(window, WM_KEYUP, VK_LEFT, 0);
                }
            }

            ResetCaretBlink();
        }

        if (lParam & GCS_COMPATTR)
        {
            lRet = ImmGetCompositionStringW(hImc, GCS_COMPATTR, s_abCompStringAttr, sizeof(s_abCompStringAttr));
            if (lRet > 0)
                s_abCompStringAttr[lRet] = 0;
        }

        if (lParam & GCS_COMPCLAUSE)
        {
            lRet = ImmGetCompositionStringW(hImc, GCS_COMPCLAUSE, s_adwCompStringClause, sizeof(s_adwCompStringClause));
            s_adwCompStringClause[lRet / sizeof(DWORD)] = 0;
        }

        ImmReleaseContext(window, hImc);
    }
    break;

    case WM_IME_ENDCOMPOSITION:
        TruncateCompString();
        ResetCompositionString();
        s_bHideCaret = false;
        s_bShowReadingWindow = false;
        // samp: chat enter / escape are ignored for 300 ms after ime activity
        g_inputImeActivityTick = GetTickCount();
        break;

    case WM_IME_NOTIFY:
        switch (wParam)
        {
        case IMN_SETCONVERSIONMODE:
        case IMN_SETOPENSTATUS:
            CheckToggleState();
            break;

        case IMN_OPENCANDIDATE:
        case IMN_CHANGECANDIDATE:
        {
            s_CandList.bShowWindow = true;
            g_inputImeActivityTick = GetTickCount();
            trapped = true;
            if (nullptr == (hImc = ImmGetContext(window)))
                break;

            LPCANDIDATELIST lpCandList = nullptr;
            DWORD dwLenRequired;

            s_bShowReadingWindow = false;
            dwLenRequired = ImmGetCandidateListW(hImc, 0, nullptr, 0);
            if (dwLenRequired)
            {
                lpCandList = (LPCANDIDATELIST)HeapAlloc(GetProcessHeap(), 0, dwLenRequired);
                dwLenRequired = ImmGetCandidateListW(hImc, 0, lpCandList, dwLenRequired);
            }

            // dxut leaks the context when there is no list, kept
            if (lpCandList)
            {
                s_CandList.dwSelection = lpCandList->dwSelection;
                s_CandList.dwCount = lpCandList->dwCount;

                int nPageTopIndex = 0;
                s_CandList.dwPageSize = __min(lpCandList->dwPageSize, MAX_CANDLIST);
                if (GetPrimaryLanguage() == LANG_JAPANESE)
                {
                    // japanese pages the list differently
                    nPageTopIndex = (s_CandList.dwSelection / s_CandList.dwPageSize) * s_CandList.dwPageSize;
                }
                else
                    nPageTopIndex = lpCandList->dwPageStart;

                s_CandList.dwSelection =
                    (GetLanguage() == LANG_CHS && !GetImeId()) ? (DWORD)-1 : s_CandList.dwSelection - nPageTopIndex;

                ZeroMemory(s_CandList.awszCandidate, sizeof(s_CandList.awszCandidate));
                for (UINT i = nPageTopIndex, j = 0; (DWORD)i < lpCandList->dwCount && j < s_CandList.dwPageSize;
                     i++, j++)
                {
                    // vertical: index space string, horizontal: index string space
                    LPWSTR pwsz = s_CandList.awszCandidate[j];
                    *pwsz++ = (WCHAR)(L'0' + ((j + 1) % 10));
                    if (s_bVerticalCand)
                        *pwsz++ = L' ';
                    WCHAR *pwszNewCand = (LPWSTR)((LPBYTE)lpCandList + lpCandList->dwOffset[i]);
                    while (*pwszNewCand)
                        *pwsz++ = *pwszNewCand++;
                    if (!s_bVerticalCand)
                        *pwsz++ = L' ';
                    *pwsz = 0;
                }

                s_CandList.dwCount = lpCandList->dwCount - lpCandList->dwPageStart;
                if (s_CandList.dwCount > lpCandList->dwPageSize)
                    s_CandList.dwCount = lpCandList->dwPageSize;

                HeapFree(GetProcessHeap(), 0, lpCandList);
                ImmReleaseContext(window, hImc);

                // korean and old chinese ime have no selection
                if (GetPrimaryLanguage() == LANG_KOREAN || (GetLanguage() == LANG_CHT && !GetImeId()))
                    s_CandList.dwSelection = (DWORD)-1;

                if (!s_bVerticalCand)
                {
                    WCHAR wszCand[256] = L"";

                    s_CandList.nFirstSelected = 0;
                    s_CandList.nHoriSelectedLen = 0;
                    for (UINT i = 0; i < MAX_CANDLIST; ++i)
                    {
                        if (s_CandList.awszCandidate[i][0] == L'\0')
                            break;

                        WCHAR wszEntry[32];
                        StringCchPrintfW(wszEntry, 32, L"%s ", s_CandList.awszCandidate[i]);
                        if (s_CandList.dwSelection == i)
                        {
                            s_CandList.nFirstSelected = lstrlenW(wszCand);
                            s_CandList.nHoriSelectedLen = lstrlenW(wszEntry) - 1;
                        }
                        StringCchCatW(wszCand, 256, wszEntry);
                    }
                    wszCand[lstrlenW(wszCand) - 1] = L'\0';
                    s_CandList.HoriCand.SetText(wszCand);
                }
            }
            break;
        }

        case IMN_CLOSECANDIDATE:
            s_CandList.bShowWindow = false;
            g_inputImeActivityTick = GetTickCount();
            if (!s_bShowReadingWindow)
            {
                s_CandList.dwCount = 0;
                ZeroMemory(s_CandList.awszCandidate, sizeof(s_CandList.awszCandidate));
            }
            trapped = true;
            break;

        case IMN_PRIVATE:
        {
            if (!s_CandList.bShowWindow)
                GetPrivateReadingString();

            // trap the messages that would show the ime's own reading window
            DWORD dwId = GetImeId();
            switch (dwId)
            {
            case IMEID_CHT_VER42:
            case IMEID_CHT_VER43:
            case IMEID_CHT_VER44:
            case IMEID_CHS_VER41:
            case IMEID_CHS_VER42:
                if ((lParam == 1) || (lParam == 2))
                    trapped = true;
                break;

            case IMEID_CHT_VER50:
            case IMEID_CHT_VER51:
            case IMEID_CHT_VER52:
            case IMEID_CHT_VER60:
            case IMEID_CHS_VER53:
                if ((lParam == 16) || (lParam == 17) || (lParam == 26) || (lParam == 27) || (lParam == 28))
                    trapped = true;
                break;
            }
        }
        break;

        default:
            trapped = true;
            break;
        }
        break;

    // with tsf the first released key of alt+shift / ctrl+shift sends no keyup, synthesise it
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (!(lAlt & 0x80000000) && wParam != VK_MENU && (GetAsyncKeyState(VK_MENU) & 0x8000) == 0)
            PostMessageW(GetFocus(), WM_KEYUP, (WPARAM)VK_MENU, (lAlt & 0x01ff0000) | 0xC0000001);
        else if (!(lCtrl & 0x80000000) && wParam != VK_CONTROL && (GetAsyncKeyState(VK_CONTROL) & 0x8000) == 0)
            PostMessageW(GetFocus(), WM_KEYUP, (WPARAM)VK_CONTROL, (lCtrl & 0x01ff0000) | 0xC0000001);
        else if (!(lShift & 0x80000000) && wParam != VK_SHIFT && (GetAsyncKeyState(VK_SHIFT) & 0x8000) == 0)
            PostMessageW(GetFocus(), WM_KEYUP, (WPARAM)VK_SHIFT, (lShift & 0x01ff0000) | 0xC0000001);
        [[fallthrough]];
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        switch (wParam)
        {
        case VK_MENU:
            lAlt = lParam;
            break;
        case VK_SHIFT:
            lShift = lParam;
            break;
        case VK_CONTROL:
            lCtrl = lParam;
            break;
        }
        [[fallthrough]];
    default:
        return CDXUTEditBox::MsgProc(uMsg, wParam, lParam);
    }

    return trapped;
}

void CDXUTIMEEditBox::RenderCandidateReadingWindow(float fElapsedTime, bool bReading)
{
    RECT rc;
    UINT nNumEntries = bReading ? 4 : MAX_CANDLIST;
    D3DCOLOR TextColor, TextBkColor, SelTextColor, SelBkColor;
    int nX, nXFirst, nXComp;
    m_Buffer.CPtoX(m_nCaret, FALSE, &nX);
    m_Buffer.CPtoX(m_nFirstVisible, FALSE, &nXFirst);

    if (bReading)
    {
        TextColor = m_ReadingColor;
        TextBkColor = m_ReadingWinColor;
        SelTextColor = m_ReadingSelColor;
        SelBkColor = m_ReadingSelBkColor;
    }
    else
    {
        TextColor = m_CandidateColor;
        TextBkColor = m_CandidateWinColor;
        SelTextColor = m_CandidateSelColor;
        SelBkColor = m_CandidateSelBkColor;
    }

    // japanese aligns with the first converted char, the others with the caret
    if (GetLanguage() == LANG_CHT && !GetImeId())
        nXComp = 0;
    else if (GetPrimaryLanguage() == LANG_JAPANESE)
        s_CompString.CPtoX(s_nFirstTargetConv, FALSE, &nXComp);
    else
        s_CompString.CPtoX(s_nCompCaret, FALSE, &nXComp);

    int nWidthRequired = 0;
    int nHeightRequired = 0;
    int nSingleLineHeight = 0;

    if ((s_bVerticalCand && !bReading) || (!s_bHorizontalReading && bReading))
    {
        for (UINT i = 0; i < nNumEntries; ++i)
        {
            if (s_CandList.awszCandidate[i][0] == L'\0')
                break;
            SetRect(&rc, 0, 0, 0, 0);
            m_pDialog->CalcTextRect(s_CandList.awszCandidate[i], m_Elements.GetAt(1), &rc);
            nWidthRequired = __max(nWidthRequired, rc.right - rc.left);
            nSingleLineHeight = __max(nSingleLineHeight, rc.bottom - rc.top);
        }
        nHeightRequired = nSingleLineHeight * nNumEntries;
    }
    else
    {
        SetRect(&rc, 0, 0, 0, 0);
        if (bReading)
            m_pDialog->CalcTextRect(s_wszReadingString, m_Elements.GetAt(1), &rc);
        else
            m_pDialog->CalcTextRect(s_CandList.HoriCand.GetBuffer(), m_Elements.GetAt(1), &rc);
        nWidthRequired = rc.right - rc.left;
        nSingleLineHeight = nHeightRequired = rc.bottom - rc.top;
    }

    // samp keeps the window below the composition line even past the dialog bottom, only the right edge is clamped
    SetRect(&rc, s_ptCompString.x + nXComp, s_ptCompString.y + m_rcText.bottom - m_rcText.top,
            s_ptCompString.x + nXComp + nWidthRequired,
            s_ptCompString.y + m_rcText.bottom - m_rcText.top + nHeightRequired);
    if (rc.right > m_pDialog->GetWidth())
    {
        rc.left -= rc.right - m_pDialog->GetWidth();
        rc.right = m_pDialog->GetWidth();
    }

    // kept for mouse hit tests
    if (!bReading)
        s_CandList.rcCandidate = rc;

    m_pDialog->DrawRect(&rc, TextBkColor);
    if ((s_bVerticalCand && !bReading) || (!s_bHorizontalReading && bReading))
    {
        for (UINT i = 0; i < nNumEntries; ++i)
        {
            rc.bottom = rc.top + nSingleLineHeight;
            if (s_CandList.dwSelection == i)
            {
                m_pDialog->DrawRect(&rc, SelBkColor);
                m_Elements.GetAt(1)->FontColor.Current = SelTextColor;
            }
            else
                m_Elements.GetAt(1)->FontColor.Current = TextColor;

            m_pDialog->DrawTextW(s_CandList.awszCandidate[i], m_Elements.GetAt(1), &rc);

            rc.top += nSingleLineHeight;
        }
    }
    else
    {
        m_Elements.GetAt(1)->FontColor.Current = TextColor;
        if (bReading)
            m_pDialog->DrawTextW(s_wszReadingString, m_Elements.GetAt(1), &rc);
        else
            m_pDialog->DrawTextW(s_CandList.HoriCand.GetBuffer(), m_Elements.GetAt(1), &rc);

        // the selected entry on top
        if (!bReading)
        {
            int nXLeft, nXRight;
            s_CandList.HoriCand.CPtoX(s_CandList.nFirstSelected, FALSE, &nXLeft);
            s_CandList.HoriCand.CPtoX(s_CandList.nFirstSelected + s_CandList.nHoriSelectedLen, FALSE, &nXRight);

            rc.right = rc.left + nXRight;
            rc.left += nXLeft;
            m_pDialog->DrawRect(&rc, SelBkColor);
            m_Elements.GetAt(1)->FontColor.Current = SelTextColor;
            m_pDialog->DrawTextW(s_CandList.HoriCand.GetBuffer() + s_CandList.nFirstSelected, m_Elements.GetAt(1),
                                 &rc, false, s_CandList.nHoriSelectedLen);
        }
    }
}

void CDXUTIMEEditBox::RenderComposition(float fElapsedTime)
{
    RECT rcCaret = {0, 0, 0, 0};
    int nX, nXFirst;
    m_Buffer.CPtoX(m_nCaret, FALSE, &nX);
    m_Buffer.CPtoX(m_nFirstVisible, FALSE, &nXFirst);
    CDXUTElement *pElement = m_Elements.GetAt(1);

    RECT rc = {m_rcText.left + nX - nXFirst, m_rcText.top, m_rcText.left + nX - nXFirst, m_rcText.bottom};
    m_pDialog->CalcTextRect(s_CompString.GetBuffer(), pElement, &rc);

    // too long for the text area: below the current line like the default ime
    if (rc.right > m_rcText.right)
        OffsetRect(&rc, m_rcText.left - rc.left, rc.bottom - rc.top);

    RECT rcFirst = rc;

    // used by RenderCandidateReadingWindow
    s_ptCompString.x = rc.left;
    s_ptCompString.y = rc.top;

    D3DCOLOR TextColor = m_CompColor;
    pElement->FontColor.Current = TextColor;
    const WCHAR *pwszComp = s_CompString.GetBuffer();
    int nCharLeft = s_CompString.GetTextSize();
    for (;;)
    {
        // last character that fits the line
        int nLastInLine;
        int bTrail;
        s_CompString.XtoCP(m_rcText.right - rc.left, &nLastInLine, &bTrail);
        int nNumCharToDraw = __min(nCharLeft, nLastInLine);
        m_pDialog->CalcTextRect(pwszComp, pElement, &rc, nNumCharToDraw);

        // korean blinks the background as a caret
        if (GetPrimaryLanguage() == LANG_KOREAN)
        {
            if (m_bCaretOn)
                m_pDialog->DrawRect(&rc, m_CompWinColor);
            else
                TextColor = m_Elements.GetAt(0)->FontColor.States[DXUT_STATE_NORMAL];
        }
        else
        {
            m_pDialog->DrawRect(&rc, m_CompWinColor);
        }

        pElement->FontColor.Current = TextColor;
        m_pDialog->DrawTextW(pwszComp, pElement, &rc, false, nNumCharToDraw);

        nCharLeft -= nNumCharToDraw;
        pwszComp += nNumCharToDraw;
        if (nCharLeft <= 0)
            break;

        OffsetRect(&rc, m_rcText.left - rc.left, rc.bottom - rc.top);
    }

    rc = rcFirst;

    // highlight target converted / not converted characters
    int nCharFirst = 0;
    nXFirst = 0;
    s_nFirstTargetConv = -1;
    BYTE *pAttr;
    const WCHAR *pcComp;
    for (pcComp = s_CompString.GetBuffer(), pAttr = s_abCompStringAttr; *pcComp != L'\0'; ++pcComp, ++pAttr)
    {
        D3DCOLOR bkColor;

        int nXLeft, nXRight;
        s_CompString.CPtoX(int(pcComp - s_CompString.GetBuffer()), FALSE, &nXLeft);
        s_CompString.CPtoX(int(pcComp - s_CompString.GetBuffer()), TRUE, &nXRight);

        // wrap to the next line
        if (nXRight - nXFirst > m_rcText.right - rc.left)
        {
            OffsetRect(&rc, m_rcText.left - rc.left, rc.bottom - rc.top);
            nCharFirst = int(pcComp - s_CompString.GetBuffer());
            s_CompString.CPtoX(nCharFirst, FALSE, &nXFirst);
        }

        if (s_nCompCaret == int(pcComp - s_CompString.GetBuffer()))
        {
            rcCaret = rc;
            rcCaret.left += nXLeft - nXFirst - 1;
            rcCaret.right = rcCaret.left + 2;
        }

        if (*pAttr == ATTR_TARGET_CONVERTED)
        {
            pElement->FontColor.Current = m_CompTargetColor;
            bkColor = m_CompTargetBkColor;
        }
        else if (*pAttr == ATTR_TARGET_NOTCONVERTED)
        {
            pElement->FontColor.Current = m_CompTargetNonColor;
            bkColor = m_CompTargetNonBkColor;
        }
        else
        {
            continue;
        }

        RECT rcTarget = {rc.left + nXLeft - nXFirst, rc.top, rc.left + nXRight - nXFirst, rc.bottom};
        m_pDialog->DrawRect(&rcTarget, bkColor);
        m_pDialog->DrawTextW(pcComp, pElement, &rcTarget, false, 1);

        if (-1 == s_nFirstTargetConv)
            s_nFirstTargetConv = int(pAttr - s_abCompStringAttr);
    }

    // composition caret
    if (m_bCaretOn)
    {
        // at the very end the loop above did not place it
        if (s_nCompCaret == s_CompString.GetTextSize())
        {
            s_CompString.CPtoX(s_nCompCaret, FALSE, &nX);
            rcCaret = rc;
            rcCaret.left += nX - nXFirst - 1;
            rcCaret.right = rcCaret.left + 2;
        }

        m_pDialog->DrawRect(&rcCaret, m_CompCaretColor);
    }
}

void CDXUTIMEEditBox::RenderIndicator(float fElapsedTime)
{
    CDXUTElement *pElement = m_Elements.GetAt(9);
    pElement->TextureColor.Blend(DXUT_STATE_NORMAL, fElapsedTime);

    m_pDialog->DrawSprite(pElement, &m_rcIndicator);
    RECT rc = m_rcIndicator;
    InflateRect(&rc, -m_nSpacing, -m_nSpacing);
    pElement->FontColor.Current =
        s_ImeState == IMEUI_STATE_ON && s_bEnableImeSystem ? m_IndicatorImeColor : m_IndicatorEngColor;
    RECT rcCalc = {0, 0, 0, 0};
    // ime system off: english indicator
    WCHAR *pwszIndicator = s_bEnableImeSystem ? s_wszCurrIndicator : s_aszIndicator[0];

    m_pDialog->CalcTextRect(pwszIndicator, pElement, &rcCalc);
    m_pDialog->DrawTextW(pwszIndicator, pElement, &rc);
}

void CDXUTIMEEditBox::Render(float fElapsedTime)
{
    if (m_bVisible == false)
        return;

    // indicator width once, then the rects follow it
    if (!m_nIndicatorWidth)
    {
        for (int i = 0; i < 5; ++i)
        {
            RECT rc = {0, 0, 0, 0};
            m_pDialog->CalcTextRect(s_aszIndicator[i], m_Elements.GetAt(9), &rc);
            m_nIndicatorWidth = __max(m_nIndicatorWidth, rc.right - rc.left);
        }
        UpdateRects();
    }

    CDXUTEditBox::Render(fElapsedTime);

    CDXUTElement *pElement = GetElement(1);
    if (pElement)
    {
        s_CompString.SetFontNode(m_pDialog->GetFont(pElement->iFont));
        s_CandList.HoriCand.SetFontNode(m_pDialog->GetFont(pElement->iFont));
    }

    if (s_bEnableImeSystem)
    {
        RenderIndicator(fElapsedTime);

        // also updates s_ptCompString for the candidate window
        RenderComposition(fElapsedTime);

        if (s_bShowReadingWindow)
            RenderCandidateReadingWindow(fElapsedTime, true);
        else if (s_CandList.bShowWindow)
            RenderCandidateReadingWindow(fElapsedTime, false);
    }
}

void CDXUTIMEEditBox::Initialize()
{
    if (s_bImeInitialized)
        return;
    s_bImeInitialized = true;
    g_inputImeActivityTick = GetTickCount();

    s_CompString.SetBufferSize(MAX_COMPSTRING_SIZE);
}

void CDXUTIMEEditBox::Uninitialize()
{
    if (s_hDllIme)
    {
        _GetReadingString = nullptr;
        _ShowReadingWindow = nullptr;
        FreeLibrary(s_hDllIme);
        s_hDllIme = nullptr;
    }
    s_bImeInitialized = false;
}

// dxut's StaticOnCreateDevice, samp calls it through InputResetIme
void CDXUTIMEEditBox::ResetDefaultContext(HWND window)
{
    ImmDisableTextFrameService((DWORD)-1);
    s_hImcDef = ImmGetContext(window);
    ImmReleaseContext(window, s_hImcDef);
}

// samp input helpers

void InputResetIme()
{
    CDXUTIMEEditBox::ResetDefaultContext(DXUTGetHWND());
}

void InputEnableIme(bool enable)
{
    CDXUTIMEEditBox::EnableImeSystem(enable);
}

// a candidate / reading window is up or the ime was busy within the last 300 ms
bool ChatImeActive()
{
    if (CDXUTIMEEditBox::CandidateWindowVisible())
        return true;
    if (CDXUTIMEEditBox::ReadingWindowVisible())
        return true;
    const DWORD now = GetTickCount();
    if ((LONG)(now - g_inputImeActivityTick) < 300)
        return true;
    return false;
}
