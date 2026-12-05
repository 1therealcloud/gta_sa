#pragma once

// port of the dxut gui samp 0.3.7 ships (third-party/dxut/DXUTgui.cpp with samp's DL controls),
// drawn through rw im2d: sprites from sampgui.png, text through CGuiFont, rects untextured

#include <windows.h>
#include <imm.h>
#include <usp10.h>
#include <rwcore.h>
#include <string.h>

class CGuiFont;
class CDXUTDialogResourceManager;
class CDXUTControl;
class CDXUTEditBox;
class CDXUTIMEEditBox;
class CDXUTScrollBar;
class CDXUTElement;
struct DXUTElementHolder;
struct DXUTTextureNode;
struct DXUTFontNode;

typedef DWORD D3DCOLOR;

// CGrowableArray, only what the gui uses
template <typename TYPE> class CGrowableArray
{
public:
    CGrowableArray() : m_pData(nullptr), m_nSize(0), m_nMaxSize(0) {}
    ~CGrowableArray() { RemoveAll(); }

    TYPE &operator[](int n) { return m_pData[n]; }
    TYPE &GetAt(int n) { return m_pData[n]; }
    int GetSize() const { return m_nSize; }
    HRESULT SetAt(int n, const TYPE &value)
    {
        if (n < 0 || n >= m_nSize)
            return E_INVALIDARG;
        m_pData[n] = value;
        return S_OK;
    }
    HRESULT Add(const TYPE &value) { return Insert(m_nSize, value); }
    HRESULT Insert(int n, const TYPE &value)
    {
        if (n < 0 || n > m_nSize)
            return E_INVALIDARG;
        if (m_nSize == m_nMaxSize)
        {
            int newMax = m_nMaxSize ? m_nMaxSize * 2 : 16;
            TYPE *data = new TYPE[newMax];
            for (int i = 0; i < m_nSize; i++)
                data[i] = m_pData[i];
            delete[] m_pData;
            m_pData = data;
            m_nMaxSize = newMax;
        }
        for (int i = m_nSize; i > n; i--)
            m_pData[i] = m_pData[i - 1];
        m_pData[n] = value;
        ++m_nSize;
        return S_OK;
    }
    HRESULT Remove(int n)
    {
        if (n < 0 || n >= m_nSize)
            return E_INVALIDARG;
        for (int i = n; i < m_nSize - 1; i++)
            m_pData[i] = m_pData[i + 1];
        --m_nSize;
        return S_OK;
    }
    void RemoveAll()
    {
        delete[] m_pData;
        m_pData = nullptr;
        m_nSize = m_nMaxSize = 0;
    }

private:
    TYPE *m_pData;
    int m_nSize, m_nMaxSize;
};

typedef VOID(CALLBACK *PCALLBACKDXUTGUIEVENT)(UINT nEvent, int nControlID, CDXUTControl *pControl, void *pUserContext);

enum DXUT_CONTROL_TYPE
{
    DXUT_CONTROL_BUTTON,
    DXUT_CONTROL_STATIC,
    DXUT_CONTROL_CHECKBOX,
    DXUT_CONTROL_RADIOBUTTON,
    DXUT_CONTROL_COMBOBOX,
    DXUT_CONTROL_SLIDER,
    DXUT_CONTROL_EDITBOX,
    DXUT_CONTROL_IMEEDITBOX,
    DXUT_CONTROL_LISTBOX,
    DXUT_CONTROL_SCROLLBAR,
};

enum DXUT_CONTROL_STATE
{
    DXUT_STATE_NORMAL = 0,
    DXUT_STATE_DISABLED,
    DXUT_STATE_HIDDEN,
    DXUT_STATE_FOCUS,
    DXUT_STATE_MOUSEOVER,
    DXUT_STATE_PRESSED,
};
#define MAX_CONTROL_STATES 6

#define EVENT_BUTTON_CLICKED 0x0101
#define EVENT_BUTTON_PRESSED 0x0102
#define EVENT_EDITBOX_STRING 0x0601
#define EVENT_EDITBOX_CHANGE 0x0602
#define EVENT_LISTBOX_ITEM_DBLCLK 0x0701
#define EVENT_LISTBOX_SELECTION 0x0702

// D3DXCOLOR
struct DXUTColor
{
    float r, g, b, a;
    DXUTColor() : r(0), g(0), b(0), a(0) {}
    DXUTColor(DWORD argb)
        : r(((argb >> 16) & 0xff) / 255.0f), g(((argb >> 8) & 0xff) / 255.0f), b((argb & 0xff) / 255.0f),
          a((argb >> 24) / 255.0f)
    {
    }
    operator DWORD() const;
};

struct DXUTBlendColor
{
    void Init(D3DCOLOR defaultColor, D3DCOLOR disabledColor = 0xc8808080, D3DCOLOR hiddenColor = 0);
    void Blend(UINT iState, float fElapsedTime, float fRate = 0.7f);

    D3DCOLOR States[MAX_CONTROL_STATES];
    DXUTColor Current;
};

class CDXUTElement
{
public:
    void SetTexture(UINT iTexture, RECT *prcTexture, D3DCOLOR defaultTextureColor = 0xffffffff);
    void SetFont(UINT iFont, D3DCOLOR defaultFontColor = 0xffffffff, DWORD dwTextFormat = DT_CENTER | DT_VCENTER);
    void Refresh();

    UINT iTexture;
    UINT iFont;
    DWORD dwTextFormat;
    RECT rcTexture;
    DXUTBlendColor TextureColor;
    DXUTBlendColor FontColor;
};

struct DXUTTextureNode
{
    char strFilename[MAX_PATH];
    RwRaster *pTexture;
    DWORD dwWidth;
    DWORD dwHeight;
    // the raster's real size, d3dx rounds the file up to a power of two
    int nRasterWidth;
    int nRasterHeight;
};

struct DXUTFontNode
{
    char strFace[MAX_PATH];
    CGuiFont *pFont;
    LONG nHeight;
    LONG nWeight;
};

class CDXUTDialogResourceManager
{
public:
    CDXUTDialogResourceManager();
    ~CDXUTDialogResourceManager();

    HRESULT OnCreateDevice();
    void OnDestroyDevice();
    bool MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    int AddFont(const char *face, LONG height, LONG weight);
    int AddTexture(const char *filename);

    DXUTFontNode *GetFontNode(int iIndex) { return m_FontCache.GetAt(iIndex); }
    DXUTTextureNode *GetTextureNode(int iIndex) { return m_TextureCache.GetAt(iIndex); }

protected:
    friend class CDXUTDialog;
    CGrowableArray<DXUTTextureNode *> m_TextureCache;
    CGrowableArray<DXUTFontNode *> m_FontCache;
    bool m_bDevice;

    HRESULT CreateFont(UINT index);
    HRESULT CreateTexture(UINT index);
};

class CDXUTDialog
{
public:
    CDXUTDialog();
    ~CDXUTDialog();

    void Init(CDXUTDialogResourceManager *pManager);
    bool MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    HRESULT AddIMEEditBox(int ID, const char *strText, int x, int y, int width, int height, bool bIsDefault = false,
                          CDXUTIMEEditBox **ppCreated = nullptr);
    HRESULT AddControl(CDXUTControl *pControl);
    HRESULT InitControl(CDXUTControl *pControl);

    CDXUTControl *GetControl(int ID);
    CDXUTControl *GetControl(int ID, UINT nControlType);
    CDXUTControl *GetControlAtPoint(POINT pt);

    HRESULT SetDefaultElement(UINT nControlType, UINT iElement, CDXUTElement *pElement);
    CDXUTElement *GetDefaultElement(UINT nControlType, UINT iElement);

    void SendEvent(UINT nEvent, bool bTriggeredByUser, CDXUTControl *pControl);
    void RequestFocus(CDXUTControl *pControl);

    HRESULT DrawRect(RECT *pRect, D3DCOLOR color);
    HRESULT DrawSprite(CDXUTElement *pElement, RECT *prcDest);
    HRESULT CalcTextRect(LPCWSTR strText, CDXUTElement *pElement, RECT *prcDest, int nCount = -1);
    HRESULT DrawTextW(LPCWSTR strText, CDXUTElement *pElement, RECT *prcDest, bool bShadow = false, int nCount = -1);
    HRESULT DrawTextA(const char *text, CDXUTElement *element, RECT *rect, bool shadow = false, int count = -1);

    bool GetVisible() { return m_bVisible; }
    void SetVisible(bool bVisible) { m_bVisible = bVisible; }
    bool GetMinimized() { return m_bMinimized; }
    void SetMinimized(bool bMinimized) { m_bMinimized = bMinimized; }
    void SetBackgroundColors(D3DCOLOR colorAllCorners)
    {
        SetBackgroundColors(colorAllCorners, colorAllCorners, colorAllCorners, colorAllCorners);
    }
    void SetBackgroundColors(D3DCOLOR colorTopLeft, D3DCOLOR colorTopRight, D3DCOLOR colorBottomLeft,
                             D3DCOLOR colorBottomRight);
    void EnableCaption(bool bEnable) { m_bCaption = bEnable; }
    int GetCaptionHeight() const { return m_nCaptionHeight; }
    void SetCaptionHeight(int nHeight) { m_nCaptionHeight = nHeight; }
    void SetCaptionText(const char *text);
    void GetLocation(POINT &Pt) const
    {
        Pt.x = m_x;
        Pt.y = m_y;
    }
    void SetLocation(int x, int y)
    {
        m_x = x;
        m_y = y;
    }
    void SetSize(int width, int height)
    {
        m_width = width;
        m_height = height;
    }
    int GetWidth() { return m_width; }
    int GetHeight() { return m_height; }

    static CDXUTControl *GetNextControl(CDXUTControl *pControl);
    static CDXUTControl *GetPrevControl(CDXUTControl *pControl);

    void RemoveControl(int ID);
    void RemoveAllControls();

    void SetCallback(PCALLBACKDXUTGUIEVENT pCallback, void *pUserContext = nullptr);
    void EnableNonUserEvents(bool bEnable) { m_bNonUserEvents = bEnable; }
    void EnableKeyboardInput(bool bEnable) { m_bKeyboardInput = bEnable; }
    void EnableMouseInput(bool bEnable) { m_bMouseInput = bEnable; }

    void Refresh();
    HRESULT OnRender(float fElapsedTime);

    HRESULT SetFont(UINT index, const char *face, LONG height, LONG weight);
    DXUTFontNode *GetFont(UINT index);
    HRESULT SetTexture(UINT index, const char *filename);
    DXUTTextureNode *GetTexture(UINT index);
    CDXUTDialogResourceManager *GetManager() { return m_pManager; }

    static void ClearFocus();
    void FocusDefaultControl();
    // samp's ClientRefreshGuiFonts reaches into this
    void InitFont();

    bool m_bNonUserEvents;
    bool m_bKeyboardInput;
    bool m_bMouseInput;

private:
    int m_nDefaultControlID;
    static double s_fTimeRefresh;
    double m_fTimeLastRefresh;

    void InitDefaultElements();
    void OnMouseMove(POINT pt);
    void OnMouseUp(POINT pt);
    bool OnCycleFocus(bool bForward);

    static CDXUTControl *s_pControlFocus;
    static CDXUTControl *s_pControlPressed;
    CDXUTControl *m_pControlMouseOver;

    bool m_bVisible;
    bool m_bCaption;
    bool m_bMinimized;
    char m_wszCaption[256];

    int m_x;
    int m_y;
    int m_width;
    int m_height;
    int m_nCaptionHeight;

    D3DCOLOR m_colorTopLeft;
    D3DCOLOR m_colorTopRight;
    D3DCOLOR m_colorBottomLeft;
    D3DCOLOR m_colorBottomRight;

    CDXUTDialogResourceManager *m_pManager;
    PCALLBACKDXUTGUIEVENT m_pCallbackEvent;
    void *m_pCallbackEventUserContext;

    CGrowableArray<int> m_Textures;
    CGrowableArray<int> m_Fonts;
    CGrowableArray<CDXUTControl *> m_Controls;
    CGrowableArray<DXUTElementHolder *> m_DefaultElements;

    CDXUTElement m_CapElement;

    CDXUTDialog *m_pNextDialog;
    CDXUTDialog *m_pPrevDialog;
};

class CDXUTControl
{
public:
    CDXUTControl(CDXUTDialog *pDialog = nullptr);
    virtual ~CDXUTControl();

    virtual HRESULT OnInit() { return S_OK; }
    virtual void Refresh();
    virtual void Render(float fElapsedTime) {}

    virtual bool MsgProc(UINT uMsg, WPARAM wParam, LPARAM lParam) { return false; }
    virtual bool HandleKeyboard(UINT uMsg, WPARAM wParam, LPARAM lParam) { return false; }
    virtual bool HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam) { return false; }

    virtual bool CanHaveFocus() { return false; }
    virtual void OnFocusIn() { m_bHasFocus = true; }
    virtual void OnFocusOut() { m_bHasFocus = false; }
    virtual void OnMouseEnter() { m_bMouseOver = true; }
    virtual void OnMouseLeave() { m_bMouseOver = false; }
    virtual void OnHotkey() {}

    virtual BOOL ContainsPoint(POINT pt) { return PtInRect(&m_rcBoundingBox, pt); }

    virtual void SetEnabled(bool bEnabled) { m_bEnabled = bEnabled; }
    virtual bool GetEnabled() { return m_bEnabled; }
    virtual void SetVisible(bool bVisible) { m_bVisible = bVisible; }
    virtual bool GetVisible() { return m_bVisible; }

    UINT GetType() const { return m_Type; }
    int GetID() const { return m_ID; }
    void SetID(int ID) { m_ID = ID; }
    void SetLocation(int x, int y)
    {
        m_x = x;
        m_y = y;
        UpdateRects();
    }
    void SetSize(int width, int height)
    {
        m_width = width;
        m_height = height;
        UpdateRects();
    }
    void SetHotkey(UINT nHotkey) { m_nHotkey = nHotkey; }
    UINT GetHotkey() { return m_nHotkey; }
    void SetUserData(void *pUserData) { m_pUserData = pUserData; }
    void *GetUserData() const { return m_pUserData; }

    virtual void SetTextColor(D3DCOLOR Color);
    CDXUTElement *GetElement(UINT iElement) { return m_Elements.GetAt(iElement); }
    HRESULT SetElement(UINT iElement, CDXUTElement *pElement);

    bool m_bVisible;
    bool m_bMouseOver;
    bool m_bHasFocus;
    bool m_bIsDefault;

    int m_x, m_y;
    int m_width, m_height;

    CDXUTDialog *m_pDialog;
    UINT m_Index;

    CGrowableArray<CDXUTElement *> m_Elements;

    virtual void UpdateRects();

protected:
    int m_ID;
    DXUT_CONTROL_TYPE m_Type;
    UINT m_nHotkey;
    void *m_pUserData;
    bool m_bEnabled;
    RECT m_rcBoundingBox;
};

struct DXUTElementHolder
{
    UINT nControlType;
    UINT iElement;
    CDXUTElement Element;
};

class CDXUTScrollBar : public CDXUTControl
{
    friend class CDXUTListBoxDL;

public:
    CDXUTScrollBar(CDXUTDialog *pDialog = nullptr);
    virtual ~CDXUTScrollBar();

    virtual bool HandleKeyboard(UINT uMsg, WPARAM wParam, LPARAM lParam);
    virtual bool HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam);
    virtual void Render(float fElapsedTime);
    virtual void UpdateRects();

    void SetTrackRange(int nStart, int nEnd);
    int GetTrackPos() { return m_nPosition; }
    void SetTrackPos(int nPosition)
    {
        m_nPosition = nPosition;
        Cap();
        UpdateThumbRect();
    }
    int GetPageSize() { return m_nPageSize; }
    void SetPageSize(int nPageSize)
    {
        m_nPageSize = nPageSize;
        Cap();
        UpdateThumbRect();
    }
    void Scroll(int nDelta);
    void ShowItem(int nIndex);

protected:
    enum ARROWSTATE
    {
        CLEAR,
        CLICKED_UP,
        CLICKED_DOWN,
        HELD_UP,
        HELD_DOWN
    };

    void UpdateThumbRect();
    void Cap();

    bool m_bShowThumb;
    RECT m_rcUpButton;
    RECT m_rcDownButton;
    RECT m_rcTrack;
    RECT m_rcThumb;
    int m_nPosition;
    int m_nPageSize;
    int m_nStart;
    int m_nEnd;
    POINT m_LastMouse;
    ARROWSTATE m_Arrow;
    double m_dArrowTS;
};

class CUniBuffer
{
public:
    CUniBuffer(int nInitialSize = 1);
    ~CUniBuffer();

    int GetBufferSize() { return m_nBufferSize; }
    bool SetBufferSize(int nSize);
    int GetTextSize() { return lstrlenW(m_pwszBuffer); }
    const WCHAR *GetBuffer() { return m_pwszBuffer; }
    const WCHAR &operator[](int n) const { return m_pwszBuffer[n]; }
    WCHAR &operator[](int n);
    DXUTFontNode *GetFontNode() { return m_pFontNode; }
    void SetFontNode(DXUTFontNode *pFontNode) { m_pFontNode = pFontNode; }
    void Clear();

    bool InsertChar(int nIndex, WCHAR wChar);
    // samp: an ansi WM_CHAR byte, dbcs lead bytes are held until the trail arrives
    bool InsertChar(int nIndex, char ch);
    bool OverwriteAnsiChar(int nIndex, char ch);
    bool RemoveChar(int nIndex);
    bool InsertString(int nIndex, const WCHAR *pStr, int nCount = -1);
    bool SetText(LPCWSTR wszText);
    bool SetText(const char *text);

    HRESULT CPtoX(int nCP, BOOL bTrail, int *pX);
    HRESULT XtoCP(int nX, int *pCP, int *pnTrail);
    void GetPriorItemPos(int nCP, int *pPrior);
    void GetNextItemPos(int nCP, int *pPrior);

private:
    HRESULT Analyse();
    bool AnsiCharToWide(char ch, WCHAR *out);

    WCHAR *m_pwszBuffer;
    int m_nBufferSize;
    BYTE m_pendingLeadByte;
    DXUTFontNode *m_pFontNode;
    bool m_bAnalyseRequired;
    SCRIPT_STRING_ANALYSIS m_Analysis;
    bool m_nativeMaskText;

    friend class CDXUTEditBox;
};

class CDXUTEditBox : public CDXUTControl
{
public:
    CDXUTEditBox(CDXUTDialog *pDialog = nullptr);
    virtual ~CDXUTEditBox();

    virtual bool HandleKeyboard(UINT uMsg, WPARAM wParam, LPARAM lParam);
    virtual bool HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam);
    virtual bool MsgProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
    virtual void UpdateRects();
    virtual bool CanHaveFocus() { return (m_bVisible && m_bEnabled); }
    virtual void Render(float fElapsedTime);
    virtual void OnFocusIn();

    void SetText(LPCWSTR wszText, bool bSelected = false);
    void SetText(const char *text, bool bSelected = false);
    const char *GetText();
    void SetPasswordMode(bool enabled);
    int GetTextLength() { return m_Buffer.GetTextSize(); }
    void ClearText();
    virtual void SetTextColor(D3DCOLOR Color) { m_TextColor = Color; }
    void SetSelectedTextColor(D3DCOLOR Color) { m_SelTextColor = Color; }
    void SetSelectedBackColor(D3DCOLOR Color) { m_SelBkColor = Color; }
    void SetCaretColor(D3DCOLOR Color) { m_CaretColor = Color; }
    void SetBorderWidth(int nBorder)
    {
        m_nBorder = nBorder;
        UpdateRects();
    }
    void SetSpacing(int nSpacing)
    {
        m_nSpacing = nSpacing;
        UpdateRects();
    }

protected:
    void PlaceCaret(int nCP);
    void DeleteSelectionText();
    void ResetCaretBlink();
    void CopyToClipboard();
    void PasteFromClipboard();

    CUniBuffer m_Buffer;
    int m_nBorder;
    int m_nSpacing;
    RECT m_rcText;
    RECT m_rcRender[9];
    bool m_bCaretOn;
    int m_nCaret;
    bool m_bInsertMode;
    int m_nSelStart;
    int m_nFirstVisible;
    bool m_nativeFlag126;
    D3DCOLOR m_TextColor;
    D3DCOLOR m_SelTextColor;
    D3DCOLOR m_SelBkColor;
    D3DCOLOR m_CaretColor;

    bool m_bMouseDrag;

    static bool s_bHideCaret;
};

#define MAX_CANDLIST 10
#define MAX_COMPSTRING_SIZE 256

class CDXUTIMEEditBox : public CDXUTEditBox
{
public:
    CDXUTIMEEditBox(CDXUTDialog *pDialog = nullptr);
    virtual ~CDXUTIMEEditBox();

    static void Initialize();
    static void Uninitialize();
    static bool StaticMsgProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
    static void EnableImeSystem(bool bEnable);

    virtual void Render(float fElapsedTime);
    virtual bool MsgProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
    virtual bool HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam);
    virtual void UpdateRects();
    virtual void OnFocusIn();
    virtual void OnFocusOut();

    virtual void RenderCandidateReadingWindow(float fElapsedTime, bool bReading);
    virtual void RenderComposition(float fElapsedTime);
    virtual void RenderIndicator(float fElapsedTime);

    static bool CandidateWindowVisible() { return s_CandList.bShowWindow; }
    static bool ReadingWindowVisible() { return s_bShowReadingWindow; }
    static void ResetDefaultContext(HWND window);

protected:
    static WORD GetLanguage() { return LOWORD(s_hklCurrent); }
    static WORD GetPrimaryLanguage() { return PRIMARYLANGID(LOWORD(s_hklCurrent)); }
    static WORD GetSubLanguage() { return SUBLANGID(LOWORD(s_hklCurrent)); }
    static void SendKey(BYTE nVirtKey);
    static void CheckInputLocale();
    static void CheckToggleState();
    static void SetupImeApi();
    static void ResetCompositionString();
    static DWORD GetImeId(UINT uIndex = 0);
    static void GetReadingWindowOrientation(DWORD dwId);
    static void GetPrivateReadingString();
    void TruncateCompString(bool bUseBackSpace = true, int iNewStrLen = 0);
    void FinalizeString(bool bSend);
    void SendCompString();

protected:
    enum
    {
        INDICATOR_NON_IME,
        INDICATOR_CHS,
        INDICATOR_CHT,
        INDICATOR_KOREAN,
        INDICATOR_JAPANESE
    };
    enum IMESTATE
    {
        IMEUI_STATE_OFF,
        IMEUI_STATE_ON,
        IMEUI_STATE_ENGLISH
    };

    struct CCandList
    {
        WCHAR awszCandidate[MAX_CANDLIST][256];
        CUniBuffer HoriCand;
        int nFirstSelected;
        int nHoriSelectedLen;
        DWORD dwCount;
        DWORD dwSelection;
        DWORD dwPageSize;
        int nReadingError;
        bool bShowWindow;
        RECT rcCandidate;
    };

    struct CInputLocale
    {
        HKL m_hKL;
        WCHAR m_wszLangAbb[3];
        WCHAR m_wszLang[64];
    };

    static HIMC s_hImcDef;
    static HKL s_hklCurrent;
    static bool s_bVerticalCand;
    static LPWSTR s_wszCurrIndicator;
    static WCHAR s_aszIndicator[5][3];
    static bool s_bInsertOnType;
    static IMESTATE s_ImeState;
    static bool s_bEnableImeSystem;
    static POINT s_ptCompString;
    static int s_nCompCaret;
    static int s_nFirstTargetConv;
    static CUniBuffer s_CompString;
    static BYTE s_abCompStringAttr[MAX_COMPSTRING_SIZE];
    static DWORD s_adwCompStringClause[MAX_COMPSTRING_SIZE];
    static WCHAR s_wszReadingString[32];
    static CCandList s_CandList;
    static bool s_bShowReadingWindow;
    static bool s_bHorizontalReading;
    static bool s_bChineseIME;
    static CGrowableArray<CInputLocale> s_Locale;

    D3DCOLOR m_ReadingColor;
    D3DCOLOR m_ReadingWinColor;
    D3DCOLOR m_ReadingSelColor;
    D3DCOLOR m_ReadingSelBkColor;
    D3DCOLOR m_CandidateColor;
    D3DCOLOR m_CandidateWinColor;
    D3DCOLOR m_CandidateSelColor;
    D3DCOLOR m_CandidateSelBkColor;
    D3DCOLOR m_CompColor;
    D3DCOLOR m_CompWinColor;
    D3DCOLOR m_CompCaretColor;
    D3DCOLOR m_CompTargetColor;
    D3DCOLOR m_CompTargetBkColor;
    D3DCOLOR m_CompTargetNonColor;
    D3DCOLOR m_CompTargetNonBkColor;
    D3DCOLOR m_IndicatorImeColor;
    D3DCOLOR m_IndicatorEngColor;
    D3DCOLOR m_IndicatorBkColor;

    int m_nIndicatorWidth;
    RECT m_rcIndicator;
};

// samp's DL controls (DXUTgui.h tail)
class CDXUTDialogDL
{
public:
    static class CDXUTButtonDL *GetButton(CDXUTDialog *dialog, int id);
    static HRESULT AddButton(CDXUTDialog *dialog, int id, const char *text, int x, int y, int width, int height,
                             UINT hotkey = 0, bool isDefault = false, class CDXUTButtonDL **created = nullptr);
};

struct CDXUTStaticDL : CDXUTControl
{
    char text[260];

    CDXUTStaticDL(CDXUTDialog *parent);
    virtual ~CDXUTStaticDL();
    virtual void Render(float elapsed);
    virtual BOOL ContainsPoint(POINT point);
    HRESULT SetText(const char *text);
};

class CDXUTButtonDL : public CDXUTStaticDL
{
public:
    bool pressed;

    CDXUTButtonDL(CDXUTDialog *parent);
    virtual ~CDXUTButtonDL();
    virtual void Render(float elapsed);
    virtual bool HandleKeyboard(UINT message, WPARAM wparam, LPARAM lparam);
    virtual bool HandleMouse(UINT message, POINT point, WPARAM wparam, LPARAM lparam);
    virtual bool CanHaveFocus();
    virtual void OnHotkey();
    virtual BOOL ContainsPoint(POINT point);
};

struct DXUTListBoxItemDL
{
    char text[257];
    char subitems[3][129];
    void *data;
    RECT activeRect;
    bool selected;
    DWORD color;
    bool flag;
};

extern bool g_dxutScrollDragging;
extern int g_dxutScrollThumbOffsetY;
extern bool g_dxutListScrollInitialized;

class CDXUTListBoxDL : public CDXUTControl
{
public:
    int columnCount;
    int columnWidths[3];
    CDXUTScrollBar scrollBar;
    RECT textRect, selectionRect;
    int scrollBarWidth, border, margin, textHeight;
    DWORD style;
    int selected, selectionStart;
    bool drag;
    CGrowableArray<DXUTListBoxItemDL *> items;

    void SetColumnCount(int value) { columnCount = value; }
    int GetColumnCount() { return columnCount; }
    void SetColumnWidth(int column, int value) { columnWidths[column] = value; }
    int GetColumnWidth(int column) { return columnWidths[column]; }

    CDXUTListBoxDL(CDXUTDialog *parent);
    virtual ~CDXUTListBoxDL();
    virtual void Render(float elapsed);
    virtual bool HandleKeyboard(UINT message, WPARAM wparam, LPARAM lparam);
    virtual bool HandleMouse(UINT message, POINT point, WPARAM wparam, LPARAM lparam);
    virtual void UpdateRects();
    virtual HRESULT OnInit();
    virtual bool CanHaveFocus();

    HRESULT AddItem(const char *text, void *data, int row);
    void SetSubItemText(int row, int column, const char *text);
    DXUTListBoxItemDL *GetItem(int row);
    void RemoveAllItems();
    void RemoveItem(int index);
    void SelectItem(int index);
    int GetSelectedIndex(int previous = -1);
    DXUTListBoxItemDL *GetSelectedItem(int previous = -1) { return GetItem(GetSelectedIndex(previous)); }
    CDXUTScrollBar *GetScrollBar() { return &scrollBar; }
};

// DXUTGetHWND, the game window
HWND DXUTGetHWND();

// samp input helpers (DXUTgui.cpp tail)
extern char g_inputAnsiText[2049];
const char *InputWideToAnsi(const wchar_t *text);
void InputBufferAnsiToWide(const char *text, wchar_t *output, int capacity);
extern wchar_t g_inputMaskedText[256];
const wchar_t *InputMaskWideText(const wchar_t *text);
extern DWORD g_inputImeActivityTick;
bool ChatImeActive();
void InputEnableIme(bool enable);
void InputResetIme();
