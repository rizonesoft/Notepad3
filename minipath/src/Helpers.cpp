// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* Helpers.c                                                                   *
*   General helper functions                                                  *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#include <sdkddkver.h>
#if !defined(WINVER)
#define WINVER _WIN32_WINNT_WIN10
#endif
#if !defined(_WIN32_WINNT)
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#endif
#if !defined(NTDDI_VERSION)
#define NTDDI_VERSION NTDDI_WIN10_RS5
#endif
//~#define VC_EXTRALEAN 1
//~#define WIN32_LEAN_AND_MEAN 1
#define NOMINMAX 1
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <strsafe.h>
#pragma comment(lib, "pathcch.lib")
#include <algorithm>
#include <exception>
#include <new>
#include "minipath.h"
#include "..\..\src\Dlapi.h"
#include "config.h"
#include "resource.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Win32Buffer.h"

#ifndef TMT_MSGBOXFONT
#define TMT_MSGBOXFONT 805
#endif

// -----------------------------------------------------------------------------
#pragma warning( disable : 26451 )
// -----------------------------------------------------------------------------

//=============================================================================
//
//  BeginWaitCursor()
//
void BeginWaitCursor()
{
    SetCursor(LoadCursor(nullptr,IDC_WAIT));
}


//=============================================================================
//
//  EndWaitCursor()
//
void EndWaitCursor()
{
    SetCursor(LoadCursor(nullptr,IDC_ARROW));
}


//=============================================================================
//
//  LoadLngStringW()
//
int LoadLngStringW(UINT uID, LPWSTR lpBuffer, int nBufferMax)
{
    const int nLen = LoadStringW(g_hLngResContainer, uID, lpBuffer, nBufferMax);
    return (nLen != 0) ? nLen : LoadStringW(g_hInstance, uID, lpBuffer, nBufferMax);
}

//=============================================================================
//
//  LoadLngStringA()
//
int LoadLngStringA(UINT uID, LPSTR lpBuffer, int nBufferMax)
{
    const int nLen = LoadStringA(g_hLngResContainer, uID, lpBuffer, nBufferMax);
    return (nLen != 0) ? nLen : LoadStringA(g_hInstance, uID, lpBuffer, nBufferMax);
}


//=============================================================================
//
//  FormatLngStringW()
//
int FormatLngStringW(LPWSTR lpOutput, int nOutput, UINT uIdFormat, ...)
{
    std::wstring format(static_cast<size_t>(nOutput), L'\0');
    if (LoadLngStringW(uIdFormat, format.data(), nOutput)) {
        va_list args;
        va_start(args, uIdFormat);
        int const t = vswprintf_s(lpOutput, nOutput, format.c_str(), args);
        va_end(args);
        lpOutput[t] = L'\0';
    }
    return static_cast<int>(wcslen(lpOutput));
}

//=============================================================================
//
//  FormatLngStringA()
//
int FormatLngStringA(LPSTR lpOutput, int nOutput, UINT uIdFormat, ...)
{
    std::string format(static_cast<size_t>(nOutput), '\0');
    if (LoadLngStringA(uIdFormat, format.data(), nOutput)) {
        va_list args;
        va_start(args, uIdFormat);
        int const t = vsprintf_s(lpOutput, nOutput, format.c_str(), args);
        va_end(args);
        lpOutput[t] = '\0';
    }
    return static_cast<int>(strlen(lpOutput));
}


//=============================================================================
//
//  ExeNameFromWnd()
//
extern "C" DWORD WINAPI GetModuleFileNameExW(HANDLE,HMODULE,LPTSTR,DWORD);
extern "C" BOOL WINAPI EnumProcessModules(HANDLE,HMODULE*,DWORD,LPDWORD);

bool ExeNameFromWnd(HWND hwnd, std::wstring& exeName)
{
    //HMODULE hPSAPI;
    DWORD dwProcessId;
    HANDLE hProcess;
    HMODULE hModule;
    DWORD cbNeeded = 0;
    //FARPROC fpCreateToolhelp32Snapshot;
    //FARPROC fpProcess32First;
    //FARPROC fpProcess32Next;
    //HANDLE hProcessList;
    //PROCESSENTRY32 pe;
    //BOOL bMoreEntries;
    //BOOL bFoundMatching = FALSE;

    /*if (IsWindowsNT())
    {
      if (hPSAPI = LoadLibrary(L"PSAPI"))
      {*/
    GetWindowThreadProcessId(hwnd,&dwProcessId);
    hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,FALSE,dwProcessId);
    if (!hProcess) {
        return false;
    }
    /*GetProcAddress(hPSAPI,"EnumProcessModules")*/ EnumProcessModules(hProcess,&hModule,sizeof(HMODULE),&cbNeeded);
    std::wstring name(PATHLONG_MAX_CCH, L'\0');
    /*GetProcAddress(hPSAPI,"GetModuleFileNameExW")*/ DWORD const length = GetModuleFileNameExW(hProcess,hModule,name.data(),PATHLONG_MAX_CCH);
    CloseHandle(hProcess);
    //FreeLibrary(hPSAPI);
    name.resize(length);
    exeName.swap(name);
    return true;
    /*}
    else
      return FALSE;
    }

    else
    {
    fpCreateToolhelp32Snapshot = GetProcAddress(GetModuleHandle(_T("kernel32.dll")),"CreateToolhelp32Snapshot");
    fpProcess32First = GetProcAddress(GetModuleHandle(_T("kernel32.dll")),"Process32First");
    fpProcess32Next = GetProcAddress(GetModuleHandle(_T("kernel32.dll")),"Process32Next");

    if (fpCreateToolhelp32Snapshot)
    {
      GetWindowThreadProcessId(hwnd,&dwProcessId);
      hProcessList = (HANDLE)fpCreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
      pe.dwSize = sizeof(PROCESSENTRY32);
      bMoreEntries = fpProcess32First(hProcessList,&pe);

      while (bMoreEntries)
      {
        if (pe.th32ProcessID == dwProcessId)
        {
          bMoreEntries = FALSE;
          bFoundMatching = TRUE;
          StringCchCopy(szExeName, cchExeName, pe.szExeFile);
        }
        else
          bMoreEntries = fpProcess32Next(hProcessList,&pe);
      }
      CloseHandle(hProcessList);
      return (bFoundMatching);
    }
    else
      return FALSE;
    }*/
}


////=============================================================================
////
////  Is32bitExe()
////
//BOOL Is32bitExe(LPCWSTR lpszExeName)
//{
//  SHFILEINFO shfi;
//  DWORD dwExeType;
//  WCHAR tch[MAX_PATH];
//
//  if (PathIsLnkFile(lpszExeName) &&
//      PathGetLnkPath(lpszExeName,tch,COUNTOF(tch)))
//    dwExeType = SHGetFileInfo(tch,0,&shfi,sizeof(SHFILEINFO),SHGFI_EXETYPE);
//  else
//    dwExeType = SHGetFileInfo(lpszExeName,0,&shfi,sizeof(SHFILEINFO),SHGFI_EXETYPE);
//
//  return (HIWORD(dwExeType) && LOWORD(dwExeType)) ? TRUE : FALSE;
//}


//=============================================================================
//
//  PrivateIsAppThemed()
//
bool PrivateIsAppThemed()
{
    return IsAppThemed();
}


//=============================================================================
//
//  SetTheme()
//
bool SetTheme(HWND hwnd, LPCWSTR lpszTheme)
{
    return (S_OK == SetWindowTheme(hwnd, lpszTheme, nullptr));
}


//=============================================================================
//
//  BitmapMergeAlpha()
//  Merge alpha channel into color channel
//
bool BitmapMergeAlpha(HBITMAP hbmp,COLORREF crDest)
{
    BITMAP bmp;
    if (GetObject(hbmp,sizeof(BITMAP),&bmp)) {

        if (bmp.bmBitsPixel == 32) {

            int x,y;
            auto *prgba = static_cast<RGBQUAD *>(bmp.bmBits);

            for (y = 0; y < bmp.bmHeight; y++) {
                for (x = 0; x < bmp.bmWidth; x++) {
                    BYTE const alpha = prgba[x].rgbReserved;
                    prgba[x].rgbRed = ((prgba[x].rgbRed * alpha) + (GetRValue(crDest) * (255-alpha))) >> 8;
                    prgba[x].rgbGreen = ((prgba[x].rgbGreen * alpha) + (GetGValue(crDest) * (255-alpha))) >> 8;
                    prgba[x].rgbBlue = ((prgba[x].rgbBlue * alpha) + (GetBValue(crDest) * (255-alpha))) >> 8;
                    prgba[x].rgbReserved = 0xFF;
                }
                prgba = reinterpret_cast<RGBQUAD*>(reinterpret_cast<LPBYTE>(prgba) + bmp.bmWidthBytes);
            }
            return true;
        }
    }
    return false;
}


//=============================================================================
//
//  BitmapAlphaBlend()
//  Perform alpha blending to color channel only
//
bool BitmapAlphaBlend(HBITMAP hbmp,COLORREF crDest,BYTE alpha)
{
    BITMAP bmp;
    if (GetObject(hbmp,sizeof(BITMAP),&bmp)) {

        if (bmp.bmBitsPixel == 32) {

            int x,y;
            auto *prgba = static_cast<RGBQUAD *>(bmp.bmBits);

            for (y = 0; y < bmp.bmHeight; y++) {
                for (x = 0; x < bmp.bmWidth; x++) {
                    prgba[x].rgbRed = ((prgba[x].rgbRed * alpha) + (GetRValue(crDest) * (255-alpha))) >> 8;
                    prgba[x].rgbGreen = ((prgba[x].rgbGreen * alpha) + (GetGValue(crDest) * (255-alpha))) >> 8;
                    prgba[x].rgbBlue = ((prgba[x].rgbBlue * alpha) + (GetBValue(crDest) * (255-alpha))) >> 8;
                }
                prgba = reinterpret_cast<RGBQUAD*>(reinterpret_cast<LPBYTE>(prgba) + bmp.bmWidthBytes);
            }
            return true;
        }
    }
    return false;
}


//=============================================================================
//
//  BitmapGrayScale()
//  Gray scale color channel only
//
bool BitmapGrayScale(HBITMAP hbmp)
{
    BITMAP bmp;
    if (GetObject(hbmp,sizeof(BITMAP),&bmp)) {

        if (bmp.bmBitsPixel == 32) {

            int x,y;
            auto *prgba = static_cast<RGBQUAD *>(bmp.bmBits);

            for (y = 0; y < bmp.bmHeight; y++) {
                for (x = 0; x < bmp.bmWidth; x++) {
                    prgba[x].rgbRed = prgba[x].rgbGreen = prgba[x].rgbBlue =
                            ((static_cast<BYTE>((prgba[x].rgbRed * 38 + prgba[x].rgbGreen * 75 + prgba[x].rgbBlue * 15) >> 7) * 0x80) + (0xD0 * (255-0x80))) >> 8;
                }
                prgba = reinterpret_cast<RGBQUAD*>(reinterpret_cast<LPBYTE>(prgba) + bmp.bmWidthBytes);
            }
            return true;
        }
    }
    return false;
}


//=============================================================================
//
//  SetWindowPathTitle()
//
bool SetWindowPathTitle(HWND hwnd,LPCWSTR lpszFile)
{
    std::wstring title;

    if (StrIsNotEmpty(lpszFile)) {
        if (!PathIsRoot(lpszFile)) {
            SHFILEINFO shfi = {};
            if (SHGetFileInfo(lpszFile, 0, &shfi, sizeof(SHFILEINFO), SHGFI_DISPLAYNAME)) {
                title = shfi.szDisplayName;
            } else {
                title = PathFindFileName(lpszFile);
            }

            std::wstring_view const directory = Path_DirectoryViewText(lpszFile);
            title += L" - [";
            title += directory;
            title += directory.ends_with(L'\\') ? L"]" : L"\\]";
        } else {
            title = lpszFile;
        }
    }

    return SetWindowText(hwnd, title.c_str());
}


//=============================================================================
//
//  CenterDlgInParent()
//
void CenterDlgInParent(HWND hDlg)
{

    RECT rcDlg;
    HWND hParent;
    RECT rcParent;
    MONITORINFO mi;
    HMONITOR hMonitor;

    int xMin, yMin, xMax, yMax, x, y;

    GetWindowRect(hDlg,&rcDlg);

    hParent = GetParent(hDlg);
    GetWindowRect(hParent,&rcParent);

    hMonitor = MonitorFromRect(&rcParent,MONITOR_DEFAULTTONEAREST);
    mi.cbSize = sizeof(mi);
    GetMonitorInfo(hMonitor,&mi);

    xMin = mi.rcWork.left;
    yMin = mi.rcWork.top;

    xMax = (mi.rcWork.right) - (rcDlg.right - rcDlg.left);
    yMax = (mi.rcWork.bottom) - (rcDlg.bottom - rcDlg.top);

    if ((rcParent.right - rcParent.left) - (rcDlg.right - rcDlg.left) > 20) {
        x = rcParent.left + (((rcParent.right - rcParent.left) - (rcDlg.right - rcDlg.left)) / 2);
    } else {
        x = rcParent.left + 70;
    }

    if ((rcParent.bottom - rcParent.top) - (rcDlg.bottom - rcDlg.top) > 20) {
        y = rcParent.top  + (((rcParent.bottom - rcParent.top) - (rcDlg.bottom - rcDlg.top)) / 2);
    } else {
        y = rcParent.top + 60;
    }

    SetWindowPos(hDlg,nullptr, ClampAnyBounds(x, xMin, xMax), ClampAnyBounds(y, yMin, yMax),0,0,SWP_NOZORDER|SWP_NOSIZE);

}


//=============================================================================
//
//  MakeBitmapButton()
//
void MakeBitmapButton(HWND hwnd, int nCtlId, HINSTANCE hInstance, WORD uBmpId)
{
    HWND hwndCtl = GetDlgItem(hwnd,nCtlId);
    BITMAP bmp;
    BUTTON_IMAGELIST bi;
    auto hBmp = static_cast<HBITMAP>(LoadImage(hInstance,MAKEINTRESOURCE(uBmpId),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION));
    GetObject(hBmp,sizeof(BITMAP),&bmp);
    bi.himl = ImageList_Create(bmp.bmWidth,bmp.bmHeight,ILC_COLOR32|ILC_MASK,1,0);
    ImageList_AddMasked(bi.himl,hBmp,CLR_DEFAULT);
    DeleteObject(hBmp);
    SetRect(&bi.margin,0,0,0,0);
    bi.uAlign = BUTTON_IMAGELIST_ALIGN_CENTER;
    SendMessage(hwndCtl,BCM_SETIMAGELIST,0,reinterpret_cast<LPARAM>(&bi));
}


//=============================================================================
//
//  DeleteBitmapButton()
//
void DeleteBitmapButton(HWND hwnd,int nCtlId)
{
    HWND hwndCtl = GetDlgItem(hwnd,nCtlId);
    BUTTON_IMAGELIST bi = {};
    if (SendMessage(hwndCtl,BCM_GETIMAGELIST,0,reinterpret_cast<LPARAM>(&bi)) && bi.himl) {
        HIMAGELIST const himl = bi.himl;
        bi.himl = nullptr;
        SendMessage(hwndCtl,BCM_SETIMAGELIST,0,reinterpret_cast<LPARAM>(&bi));
        ImageList_Destroy(himl);
    }
}


//=============================================================================
//
//  SetWindowTransparentMode()
//
void SetWindowTransparentMode(HWND hwnd, bool bTransparentMode, int iOpacityLevel)
{
    if (bTransparentMode) {
        SetWindowLongPtr(hwnd, GWL_EXSTYLE, GetWindowLongPtr(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
        BYTE const bAlpha = static_cast<BYTE>(MulDiv(iOpacityLevel, 255, 100));
        SetLayeredWindowAttributes(hwnd, 0, bAlpha, LWA_ALPHA);
    } else {
        SetWindowLongPtr(hwnd, GWL_EXSTYLE, GetWindowLongPtr(hwnd, GWL_EXSTYLE) & ~WS_EX_LAYERED);
    }
}


//=============================================================================
//
//  StatusSetText()
//
bool StatusSetText(HWND hwnd,UINT nPart,LPCWSTR lpszText)
{
    UINT const uFlags = SBT_OWNERDRAW | nPart;
    return SendMessage(hwnd,SB_SETTEXT,uFlags,reinterpret_cast<LPARAM>(lpszText)) != 0;
}


//=============================================================================
//
//  Toolbar_Get/SetButtons()
//
int Toolbar_GetButtons(HWND hwnd,int cmdBase,LPWSTR lpszButtons,int cchButtons)
{
    WCHAR tchButtons[512];
    WCHAR tchItem[32];
    TBBUTTON tbb;

    StringCchCopy(tchButtons, COUNTOF(tchButtons), L"");
    int const c = std::min(50,static_cast<int>(SendMessage(hwnd,TB_BUTTONCOUNT,0,0)));

    for (int i = 0; i < c; i++) {
        SendMessage(hwnd,TB_GETBUTTON,static_cast<WPARAM>(i),reinterpret_cast<LPARAM>(&tbb));
        StringCchPrintf(tchItem, COUNTOF(tchItem), L"%i ", (tbb.idCommand==0)?0:tbb.idCommand-cmdBase+1);
        StringCchCat(tchButtons, COUNTOF(tchButtons), tchItem);
    }
    TrimStringW(tchButtons);
    (void)StringCchCopy(lpszButtons, cchButtons, tchButtons);
    return(c);
}

int Toolbar_SetButtons(HWND hwnd,int cmdBase,LPCWSTR lpszButtons,void* buttons,int ctbb)
{
    auto const ptbb = static_cast<LPCTBBUTTON>(buttons);
    WCHAR tchButtons[512] = {};
    int i,c;
    int iCmd;

    (void)StringCchCopy(tchButtons, COUNTOF(tchButtons)-2, lpszButtons);
    TrimStringW(tchButtons);
    WCHAR *p = wcsstr(tchButtons, L"  ");
    while (p) {
        MoveMemory(static_cast<WCHAR*>(p), static_cast<WCHAR*>(p) + 1, (wcslen(p) + 1) * sizeof(WCHAR));
        p = wcsstr(tchButtons, L"  ");
    }
    c = static_cast<int>(SendMessage(hwnd,TB_BUTTONCOUNT,0,0));
    for (i = 0; i < c; i++) {
        SendMessage(hwnd,TB_DELETEBUTTON,0,0);
    }

    for (i = 0; i < COUNTOF(tchButtons); i++)
        if (tchButtons[i] == L' ') {
            tchButtons[i] = 0;
        }

    p = tchButtons;
    while (*p) {
        if (swscanf_s(p,L"%i",&iCmd) == 1) {
            iCmd = (iCmd==0)?0:iCmd+cmdBase-1;
            for (i = 0; i < ctbb; i++) {
                if (ptbb[i].idCommand == iCmd) {
                    SendMessage(hwnd,TB_ADDBUTTONS,static_cast<WPARAM>(1),reinterpret_cast<LPARAM>(&ptbb[i]));
                    break;
                }
            }
        }
        p = StrEnd(p)+1;
    }
    return(static_cast<int>(SendMessage(hwnd,TB_BUTTONCOUNT,0,0)));
}


//=============================================================================
//
//  Toolbar_SetButtonImage()
//
void Toolbar_SetButtonImage(HWND hwnd,int idCommand,int iImage)
{
    TBBUTTONINFO tbbi;

    tbbi.cbSize = sizeof(TBBUTTONINFO);
    tbbi.dwMask = TBIF_IMAGE;
    tbbi.iImage = iImage;

    SendMessage(hwnd,TB_SETBUTTONINFO,static_cast<WPARAM>(idCommand),reinterpret_cast<LPARAM>(&tbbi));
}


//=============================================================================
//
//  SendWMSize()
//
LRESULT SendWMSize(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd,&rc);
    return(SendMessage(hwnd,WM_SIZE,SIZE_RESTORED,
                       MAKELPARAM(rc.right,rc.bottom)));
}


///////////////////////////////////////////////////////////////////////////////
//
//
//  Name: PathIsLnkFile()
//
//  Purpose: Determine wheter pszPath is a Windows Shell Link File by
//           comparing the filename extension with L".lnk"
//
//  Manipulates:
//
bool PathIsLnkFile(LPCWSTR pszPath)
{
    if (!pszPath || !*pszPath) {
        return false;
    }
    if (!StrEqualsOrdinalI(PathFindExtension(pszPath),L".lnk")) {
        return false;
    }
    std::wstring target;
    return PathGetLnkPath(pszPath, target);
}


///////////////////////////////////////////////////////////////////////////////
//
//
//  Name: PathGetLnkPath()
//
//  Purpose: Try to get the path to which a lnk-file is linked
//
//
//  Manipulates: resPath, unchanged on failure
//
bool PathGetLnkPath(LPCWSTR pszLnkFile, std::wstring& resPath)
{
    std::wstring target;
    if (!Path_GetLnkPathText(pszLnkFile, &target)) {
        return false;
    }
    (void)Path_ExpandEnvironment(target); // unexpanded on failure
    resPath.swap(target);
    return true;
}


///////////////////////////////////////////////////////////////////////////////
//
//
//  Name: PathIsLnkToDirectory()
//
//  Purpose: Determine wheter pszPath is a Windows Shell Link File which
//           refers to a directory
//
//  Manipulates: resPath, unchanged on failure
//
bool PathIsLnkToDirectory(LPCWSTR pszPath, std::wstring& resPath)
{
    std::wstring target;
    if (!PathIsLnkFile(pszPath) || !PathGetLnkPath(pszPath, target) || !PathIsDirectory(target.c_str())) {
        return false;
    }
    resPath.swap(target);
    return true;
}


///////////////////////////////////////////////////////////////////////////////
//
//
//  Name: PathCreateLnk()
//
//  Purpose: Try to create a lnk-file in the specified directory referring
//           to the specified file or directory
//
//  Manipulates:
//
static std::wstring _NewLinkInfoName(LPCWSTR target, LPCWSTR directory, UINT flags)
{
    std::wstring name(PATHLONG_MAX_CCH, L'\0');
    BOOL mustCopy = FALSE;
    if (!SHGetNewLinkInfo(target, directory, name.data(), &mustCopy, flags)) {
        return {};
    }
    name.resize(wcslen(name.c_str()));
    return name;
}

// The full name of a new link to target in directory; empty on failure.
std::wstring NewLinkFileName(LPCWSTR directory, LPCWSTR target)
{
    std::wstring link = _NewLinkInfoName(target, directory, SHGNLI_PREFIXNAME);
    if (link.empty() || !PathIsRelative(link.c_str())) {
        return link;
    }
    // A directory over MAX_PATH gets a bare name with an empty counter; take the name for the
    // Windows directory instead and number it against directory.
    WCHAR windows[MAX_PATH] = L"";
    if (!GetWindowsDirectory(windows, COUNTOF(windows))) {
        return {};
    }
    std::wstring const name = _NewLinkInfoName(target, windows, SHGNLI_PREFIXNAME | SHGNLI_NOUNIQUE);
    if (name.empty()) {
        return {};
    }
    std::wstring_view const fileName(PathFindFileName(name.c_str()));
    std::wstring_view const extension(PathFindExtension(name.c_str()));
    std::wstring_view const stem = fileName.substr(0, fileName.size() - extension.size());
    for (int number = 1; number < 1000; ++number) {
        link = directory;
        Path_AppendText(link, stem);
        if (number > 1) {
            link += L" (" + std::to_wstring(number) + L')';
        }
        link += extension;
        if (GetFileAttributes(link.c_str()) == INVALID_FILE_ATTRIBUTES) {
            return link;
        }
    }
    return {};
}

bool PathCreateLnk(LPCWSTR pszLnkDir,LPCWSTR pszPath)
{

    IShellLink *psl;
    bool bSucceeded = false;

    // Try to construct a valid filename...
    std::wstring const link = NewLinkFileName(pszLnkDir, pszPath);
    if (link.empty()) {
        return(false);
    }

    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,
                                   CLSCTX_INPROC_SERVER,
                                   IID_IShellLink,reinterpret_cast<void**>(&psl)))) {
        IPersistFile *ppf;

        if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile,reinterpret_cast<void**>(&ppf)))) {
            if (NOERROR == psl->SetPath(pszPath) &&
                    SUCCEEDED(ppf->Save(link.c_str(),TRUE))) {
                bSucceeded = true;
            }

            ppf->Release();
        }
        psl->Release();
    }

    return(bSucceeded);

}


//=============================================================================
//
//  TrimStringW()
//
bool TrimStringW(LPWSTR lpString)
{

    LPWSTR psz;

    if (!lpString || !*lpString) {
        return false;
    }

    // Trim left
    psz = lpString;

    while (*psz == L' ') {
        psz = CharNext(psz);
    }

    MoveMemory(lpString,psz,sizeof(WCHAR)*(wcslen(psz) + 1));

    // Trim right
    psz = StrEnd(lpString);

    while (*(psz = CharPrev(lpString,psz)) == L' ') {
        *psz = L'\0';
    }

    return true;

}


//=============================================================================
//
//  ExtractFirstArgument()
//
static void _TrimSpaces(std::wstring& text)
{
    size_t const last = text.find_last_not_of(L' ');
    text.erase(last == std::wstring::npos ? 0 : last + 1);
    text.erase(0, text.find_first_not_of(L' '));
}

bool ExtractFirstArgument(LPCWSTR lpArgs, std::wstring& arg1, std::wstring& arg2)
{
    std::wstring first(lpArgs);
    std::wstring rest;
    bool const found = !first.empty();

    _TrimSpaces(first);
    bool const bQuoted = first.starts_with(L'\"');
    if (bQuoted) {
        first.erase(0, 1);
        _TrimSpaces(first);
    }

    size_t const end = first.find(bQuoted ? L'\"' : L' ');
    if (end != std::wstring::npos) {
        rest.assign(first, end + 1);
        first.resize(end);
    }
    _TrimSpaces(first);
    _TrimSpaces(rest);

    arg1.swap(first);
    arg2.swap(rest);
    return found;
}


//=============================================================================
//
//  GetFilenameStr()
//
LPWSTR GetFilenameStr(LPWSTR lpFile)
{
    LPWSTR psz = StrEnd(lpFile);

    while (psz != lpFile && *CharPrev(lpFile,psz) != L'\\') {
        psz = CharPrev(lpFile,psz);
    }

    return psz;
}


//=============================================================================
//
//  PrepareFilterStr()
//
void PrepareFilterStr(LPWSTR lpFilter)
{
    LPWSTR psz = StrEnd(lpFilter);
    while (psz != lpFilter) {
        if (*(psz = CharPrev(lpFilter,psz)) == L'\n') {
            *psz = L'\0';
        }
    }
}


//=============================================================================
//
//  StrTab2Space() - in place conversion
//
void StrTab2Space(LPWSTR lpsz)
{
    WCHAR *c = StrChr(lpsz, L'\t');
    while (c) {
        *c = L' ';
        c = StrChr(lpsz, L'\t');
    }
}


//=============================================================================
//
//  SearchPathEx()
//
//  This Expansion also searches the L"Favorites" folder; found is unchanged on failure.
//
static bool _SearchPathIn(LPCWSTR directory, LPCWSTR fileName, std::wstring& found)
{
    return ReadRequiredSizeText(found, MAX_PATH, [directory, fileName](LPWSTR buffer, DWORD capacity) {
        return SearchPathW(directory, fileName, nullptr, capacity, buffer, nullptr);
    }) == ERROR_SUCCESS;
}

bool SearchPathEx(LPCWSTR lpFileName, std::wstring& found)
{
    if ((wcscmp(lpFileName, L"..") == 0) && PathIsRoot(Settings.szCurDir.c_str())) {
        found = L"*.*";
        return true;
    }
    return _SearchPathIn(Settings.szCurDir.c_str(), lpFileName, found) ||
           _SearchPathIn(Settings.tchFavoritesDir.c_str(), lpFileName, found);
}


//=============================================================================
//
//  FormatNumberStr()
//
int FormatNumberStr(LPWSTR lpNumberStr)
{
    WCHAR *c;
    WCHAR szSep[8];
    int  i = 0;

    if (StrIsEmpty(lpNumberStr)) {
        return(0);
    }

    if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, szSep, COUNTOF(szSep))) {
        szSep[0] = L'\'';
    }
    c = StrEnd(lpNumberStr);

    while ((c = CharPrev(lpNumberStr,c)) != lpNumberStr) {
        if (++i == 3) {
            i = 0;
            MoveMemory(c+1,c,sizeof(WCHAR)*(wcslen(c)+1));
            *c = szSep[0];
        }
    }

    return(static_cast<int>(wcslen(lpNumberStr)));
}


// SHFileOperation's pFrom/pTo: a list that ends in a second NUL.
std::wstring FileOpList(std::wstring_view path)
{
    std::wstring list(path);
    list += L'\0';
    return list;
}


//=============================================================================
//
//  GetDefaultFavoritesDir()
//
std::wstring GetDefaultFavoritesDir()
{
    std::wstring folder;
    PWSTR documents = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documents))) {
        folder = documents;
    } else {
        // empty on failure
        (void)ReadRequiredSizeText(folder, MAX_PATH, [](LPWSTR buffer, DWORD capacity) {
            return GetWindowsDirectoryW(buffer, capacity);
        });
    }
    CoTaskMemFree(documents);
    return folder;
}


//=============================================================================
//
//  SystemQuickviewPath()
//
std::wstring SystemQuickviewPath()
{
    WCHAR wchSystem[MAX_PATH] = { L'\0' };
    GetSystemDirectory(wchSystem, COUNTOF(wchSystem));
    std::wstring path(wchSystem);
    Path_AppendText(path, L"Viewers\\Quikview.exe");
    return path;
}


//=============================================================================
//
//  CreateDropHandle()
//
//  Creates a HDROP to generate a WM_DROPFILES message
//
//
HDROP CreateDropHandle(LPCWSTR lpFileName)
{
    HGLOBAL hDrop = GlobalAlloc(GMEM_ZEROINIT | GMEM_MOVEABLE | GMEM_DDESHARE,
                                sizeof(DROPFILES) + sizeof(WCHAR) * (wcslen(lpFileName) + 2));

    if (hDrop) {
        auto lpdf = static_cast<LPDROPFILES>(GlobalLock(hDrop));
        if (lpdf) {
            lpdf->pFiles = sizeof(DROPFILES);
            lpdf->pt.x = 0;
            lpdf->pt.y = 0;
            lpdf->fNC = TRUE;
            lpdf->fWide = TRUE;
            StringCchCopy(reinterpret_cast<WCHAR*>(&lpdf[1]), wcslen(lpFileName) + 2, lpFileName);
        }
        GlobalUnlock(hDrop);
    }
    return static_cast<HDROP>(hDrop);
}


//=============================================================================
//
//  DirList_IsFileSelected()
//
//  Check if a file is selected in the DirList
//
//
bool DirList_IsFileSelected(HWND hwnd)
{
    int i;
    DLITEM dli;

    i = (ListView_GetSelectedCount(hwnd));
    dli.mask = DLI_TYPE;
    dli.ntype = DLE_NONE;
    DirList_GetItem(hwnd,-1,&dli);

    return (i && dli.ntype == DLE_FILE);
}


//=============================================================================
//
//  ExecDDECommand()
//
//  Execute a DDE command (Msg,App,Topic)
//
//

HDDEDATA CALLBACK DdeCallback(UINT uType, UINT uFmt, HCONV hconv, HSZ hsz1, HSZ hsz2,
                              HDDEDATA hdata, ULONG_PTR  dwData1, ULONG_PTR  dwData2) noexcept
{
    switch (uType) {
    case XTYP_ADVDATA:
        return reinterpret_cast<HDDEDATA>(DDE_FACK);

    default:
        return nullptr;
    }
    UNREFERENCED_PARAMETER(uFmt);
    UNREFERENCED_PARAMETER(hconv);
    UNREFERENCED_PARAMETER(hsz1);
    UNREFERENCED_PARAMETER(hsz2);
    UNREFERENCED_PARAMETER(hdata);
    UNREFERENCED_PARAMETER(dwData1);
    UNREFERENCED_PARAMETER(dwData2);
}

bool ExecDDECommand(LPCWSTR lpszCmdLine,
                    LPCWSTR lpszDDEMsg,LPCWSTR lpszDDEApp,LPCWSTR lpszDDETopic)
{

    DWORD idInst=0;
    HSZ hszService, hszTopic;
    HCONV hConv;
    bool bSuccess = true;

    if (StrIsEmpty(lpszCmdLine) || StrIsEmpty(lpszDDEMsg) ||
            StrIsEmpty(lpszDDEApp) || StrIsEmpty(lpszDDETopic)) {
        return false;
    }

    // the first %1 in the message stands for the command line
    std::wstring command(lpszDDEMsg);
    size_t const placeholder = command.find(L"%1");
    if (placeholder != std::wstring::npos) {
        command.replace(placeholder, 2, lpszCmdLine);
    }

    if (DdeInitialize(&idInst, DdeCallback,
                      APPCLASS_STANDARD | APPCMD_CLIENTONLY, 0L) == DMLERR_NO_ERROR) {
        hszService = DdeCreateStringHandle(idInst, lpszDDEApp, CP_WINUNICODE);
        hszTopic = DdeCreateStringHandle(idInst, lpszDDETopic, CP_WINUNICODE);
        if (hszService && hszTopic) {
            hConv = DdeConnect(idInst, hszService, hszTopic, nullptr);
            if (hConv) {
                DdeClientTransaction(reinterpret_cast<LPBYTE>(command.data()),static_cast<DWORD>(sizeof(WCHAR)*(command.size() + 1)),
                                     hConv, nullptr, 0, XTYP_EXECUTE, TIMEOUT_ASYNC, nullptr);
                DdeDisconnect(hConv);
            } else {
                bSuccess = false;
            }
        }

        if (hszTopic) {
            DdeFreeStringHandle(idInst, hszTopic);
        }
        if (hszService) {
            DdeFreeStringHandle(idInst, hszService);
        }
        DdeUninitialize(idInst);
    }

    return bSuccess;
}


//=============================================================================
//
//  History Functions
//
//
bool History_Init(PHISTORY ph)
{
    if (!ph) {
        return false;
    }

    for (auto& item : ph->psz) {
        item.clear();
    }
    ph->iCurItem = (-1);

    return true;
}

bool History_Uninit(PHISTORY ph)
{
    int i;

    if (!ph) {
        return false;
    }

    for (i = 0; i < HISTORY_ITEMS; i++) {
        ph->psz[i].clear();
    }

    return true;
}

bool History_Add(PHISTORY ph,LPCWSTR pszNew)
{
    int i;

    if (!ph) {
        return false;
    }

    // Item to be added is equal to current item
    if ((ph->iCurItem >= 0) && (ph->iCurItem < HISTORY_ITEMS))
        if (Path_StrgComparePathText(pszNew,ph->psz[ph->iCurItem].c_str()) == 0) {
            return false;
        }

    if (ph->iCurItem == (HISTORY_ITEMS-1)) {
        // Shift
        for (i = 0; i < HISTORY_ITEMS - 1; i++) {
            ph->psz[i] = std::move(ph->psz[i + 1]);
        }
    }

    else {
        ph->iCurItem++;
        for (i = ph->iCurItem; i < HISTORY_ITEMS; i++) {
            ph->psz[i].clear();
        }
    }

    if ((ph->iCurItem >= 0) && (ph->iCurItem < HISTORY_ITEMS)) {
        ph->psz[ph->iCurItem] = pszNew;
    }

    return true;
}

bool History_Forward(PHISTORY ph, std::wstring& item)
{
    if (!ph) {
        return false;
    }

    if (ph->iCurItem < (HISTORY_ITEMS-1))
        if (!ph->psz[ph->iCurItem+1].empty()) {
            ph->iCurItem++;
            item = ph->psz[ph->iCurItem];
            return true;
        }

    return false;
}

bool History_Back(PHISTORY ph, std::wstring& item)
{
    if (!ph) {
        return false;
    }

    if (ph->iCurItem > 0)
        if (!ph->psz[ph->iCurItem-1].empty()) {
            ph->iCurItem--;
            item = ph->psz[ph->iCurItem];
            return true;
        }

    return false;
}

bool History_CanForward(PHISTORY ph)
{
    if (!ph) {
        return false;
    }

    if (ph->iCurItem < (HISTORY_ITEMS-1))
        if (!ph->psz[ph->iCurItem+1].empty()) {
            return true;
        }

    return false;
}

bool History_CanBack(PHISTORY ph)
{
    if (!ph) {
        return false;
    }

    if (ph->iCurItem > 0)
        if (!ph->psz[ph->iCurItem-1].empty()) {
            return true;
        }

    return false;
}

void History_UpdateToolbar(PHISTORY ph,HWND hwnd,int cmdBack,int cmdForward)
{
    if (History_CanBack(ph)) {
        SendMessage(hwnd,TB_ENABLEBUTTON,cmdBack,MAKELONG(1,0));
    } else {
        SendMessage(hwnd,TB_ENABLEBUTTON,cmdBack,MAKELONG(0,0));
    }

    if (History_CanForward(ph)) {
        SendMessage(hwnd,TB_ENABLEBUTTON,cmdForward,MAKELONG(1,0));
    } else {
        SendMessage(hwnd,TB_ENABLEBUTTON,cmdForward,MAKELONG(0,0));
    }
}


//=============================================================================
//
//  MRU functions
//
LPMRULIST MRU_Create(LPCWSTR pszRegKey,int iFlags,int iSize)
{

    auto pmru = new (std::nothrow) MRULIST{};
    if (pmru) {
        (void)StringCchCopy(pmru->szRegKey, COUNTOF(pmru->szRegKey), pszRegKey);
        pmru->iFlags = iFlags;
        pmru->iSize = std::min(iSize, MRU_MAXITEMS);
    }
    return(pmru);
}

bool MRU_Destroy(LPMRULIST pmru)
{

    delete pmru;
    return(true);
}

int MRU_Compare(LPMRULIST pmru,LPCWSTR psz1,LPCWSTR psz2)
{

    if (pmru->iFlags & MRU_NOCASE) {
        return Path_StrgComparePathText(psz1,psz2);
    } else {
        return wcscmp(psz1,psz2);
    }
}

bool MRU_Add(LPMRULIST pmru,LPCWSTR pszNew)
{

    int i;
    for (i = 0; i < pmru->iSize; i++) {
        if (MRU_Compare(pmru,pmru->pszItems[i].c_str(),pszNew) == 0) {
            break;
        }
    }
    i = std::min(i,pmru->iSize-1);
    std::wstring item(pszNew); // may alias the entry being replaced
    for (; i > 0; i--) {
        pmru->pszItems[i] = std::move(pmru->pszItems[i-1]);
    }
    pmru->pszItems[0] = std::move(item);
    return(true);
}

bool MRU_Delete(LPMRULIST pmru,int iIndex)
{

    int i;
    if (iIndex < 0 || iIndex > pmru->iSize-1) {
        return(false);
    }
    pmru->pszItems[iIndex].clear();
    for (i = iIndex; i < pmru->iSize-1; i++) {
        pmru->pszItems[i] = std::move(pmru->pszItems[i+1]);
        pmru->pszItems[i+1].clear();
    }
    return(true);
}

bool MRU_Empty(LPMRULIST pmru)
{

    int i;
    for (i = 0; i < pmru->iSize; i++) {
        pmru->pszItems[i].clear();
    }
    return(true);
}

int MRU_Count(LPMRULIST pmru)
{
    int i = 0;
    while ((i < pmru->iSize) && !pmru->pszItems[i].empty()) {
        ++i;
    }
    return(i);
}

std::wstring MRU_Enum(LPMRULIST pmru,int iIndex)
{
    if (iIndex < 0 || iIndex > pmru->iSize-1) {
        return {};
    }
    return pmru->pszItems[iIndex];
}

bool MRU_Load(LPMRULIST pmru)
{

    int i, n = 0;
    WCHAR tchName[32];
    std::wstring item;

    MRU_Empty(pmru);
    {
        IniCacheResetGuard const iniCache;
        LoadIniFileCache(g_wchIniFile.c_str());

        const WCHAR* const RegKey_Section = pmru->szRegKey;

        for (i = 0; i < pmru->iSize; i++) {
            StringCchPrintf(tchName, COUNTOF(tchName), L"%.2i", i + 1);
            if (IniSectionGetString(RegKey_Section, tchName, L"", item)) {
                if ((item.size() >= 2) && item.starts_with(L'"') && item.ends_with(L'"')) {
                    item = item.substr(1, item.size() - 2);
                }
                if (!item.empty()) {
                    pmru->pszItems[n++] = item;
                }
            }
        }
    }
    return(true);
}

bool MRU_Save(LPMRULIST pmru)
{

    {
        IniCacheSaveGuard const iniCache(g_wchIniFile.c_str());
        LoadIniFileCache(g_wchIniFile.c_str());

        WCHAR tchName[32];

        const WCHAR* const RegKey_Section = pmru->szRegKey;
        IniSectionClear(pmru->szRegKey, false);

        for (int i = 0; i < pmru->iSize; i++) {
            if (!pmru->pszItems[i].empty()) {
                StringCchPrintf(tchName, COUNTOF(tchName), L"%.2i", i + 1);
                std::wstring const item = L'"' + pmru->pszItems[i] + L'"';
                IniSectionSetString(RegKey_Section, tchName, item.c_str());
            }
        }
    }
    return true;
}

void MRU_LoadToCombobox(HWND hwnd,LPCWSTR pszKey)
{
    int i;
    LPMRULIST pmru = MRU_Create(pszKey,MRU_NOCASE,8);
    MRU_Load(pmru);
    for (i = 0; i < MRU_Count(pmru); i++) {
        std::wstring const item = MRU_Enum(pmru,i);
        SendMessage(hwnd,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(item.c_str()));
    }
    MRU_Destroy(pmru);
}


void MRU_AddOneItem(LPCWSTR pszKey,LPCWSTR pszNewItem)
{
    if (StrIsNotEmpty(pszNewItem)) {
        LPMRULIST pmru = MRU_Create(pszKey,MRU_NOCASE,8);
        MRU_Load(pmru);
        MRU_Add(pmru,pszNewItem);
        MRU_Save(pmru);
        MRU_Destroy(pmru);
    }
}


//=============================================================================
//
//  IsFontAvailable()
//  Test if a certain font is installed on the system
//
static int CALLBACK EnumFontsProc(CONST LOGFONT* plf, CONST TEXTMETRIC* ptm, DWORD FontType, LPARAM lParam) noexcept
{
    UNREFERENCED_PARAMETER(plf);
    UNREFERENCED_PARAMETER(ptm);
    UNREFERENCED_PARAMETER(FontType);
    *(reinterpret_cast<PBOOL>(lParam)) = TRUE;
    return 0;
}

bool IsFontAvailable(LPCWSTR lpszFontName)
{
    BOOL fFound = FALSE;
    HDC const hDC = GetDC(nullptr);
    EnumFonts(hDC, lpszFontName, EnumFontsProc, reinterpret_cast<LPARAM>(&fFound));
    ReleaseDC(nullptr, hDC);
    return fFound;
}


/*

  Themed Dialogs
  Modify dialog templates to use current theme font
  Based on code of MFC helper class CDialogTemplate

*/

static inline bool IsChineseTraditionalSubLang(LANGID subLang)
{
    return subLang == SUBLANG_CHINESE_TRADITIONAL || subLang == SUBLANG_CHINESE_HONGKONG || subLang == SUBLANG_CHINESE_MACAU;
}

bool GetLocaleDefaultUIFont(LANGID lang, LPWSTR lpFaceName, WORD* wSize)
{
    LPCWSTR font;
    LANGID const subLang = SUBLANGID(lang);
    switch (PRIMARYLANGID(lang)) {
    default:
    case LANG_ENGLISH:
        font = L"Segoe UI";
        *wSize = 9;
        break;
    case LANG_CHINESE:
        font = IsChineseTraditionalSubLang(subLang) ? L"Microsoft JhengHei UI" : L"Microsoft YaHei UI";
        *wSize = 9;
        break;
    case LANG_JAPANESE:
        font = L"Yu Gothic UI";
        *wSize = 9;
        break;
    case LANG_KOREAN:
        font = L"Malgun Gothic";
        *wSize = 9;
        break;
    }
    bool const isAvail = IsFontAvailable(font);
    if (isAvail) {
        StringCchCopy(lpFaceName, LF_FACESIZE, font);
    }
    return isAvail;
}


bool GetThemedDialogFont(LPWSTR lpFaceName, WORD* wSize)
{
    // deprecated:
    LANGID const langID = GetLangIdByLocaleName(g_UsedLngLocaleName);

    bool bSucceed = GetLocaleDefaultUIFont(langID, lpFaceName, wSize);

    HDC hDC = GetDC(nullptr);
    int const iLogPixelsY = GetDeviceCaps(hDC, LOGPIXELSY);
    ReleaseDC(nullptr, hDC);

    if (!bSucceed) {
        HTHEME hTheme = OpenThemeData(nullptr, L"WINDOWSTYLE;WINDOW");
        if (hTheme) {
            LOGFONT lf;
            if (S_OK == GetThemeSysFont(hTheme, TMT_MSGBOXFONT, &lf)) {
                if (lf.lfHeight < 0) {
                    lf.lfHeight = -lf.lfHeight;
                }
                *wSize = static_cast<WORD>(MulDiv(lf.lfHeight, 72, iLogPixelsY));
                if (*wSize < 9) {
                    *wSize = 9;
                }
                StringCchCopy(lpFaceName, LF_FACESIZE, lf.lfFaceName);
                bSucceed = true;
            }
            CloseThemeData(hTheme);
        }
    }

    if (!bSucceed) {
        NONCLIENTMETRICS ncm = {};
        ncm.cbSize = sizeof(NONCLIENTMETRICS);
        SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &ncm, 0, GetDpiForSystem());
        if (ncm.lfMessageFont.lfHeight < 0) {
            ncm.lfMessageFont.lfHeight = -ncm.lfMessageFont.lfHeight;
        }
        *wSize = static_cast<WORD>(MulDiv(ncm.lfMessageFont.lfHeight, 72, iLogPixelsY));
        if (*wSize < 9) {
            *wSize = 9;
        }
        StringCchCopy(lpFaceName, LF_FACESIZE, ncm.lfMessageFont.lfFaceName);
        bSucceed = true;
    }

    return bSucceed;
}


static inline bool DialogTemplate_IsDialogEx(const DLGTEMPLATE* pTemplate)
{

    return (reinterpret_cast<const DLGTEMPLATEEX*>(pTemplate))->signature == 0xFFFF;
}

static inline bool DialogTemplate_HasFont(const DLGTEMPLATE* pTemplate)
{

    return (DS_SETFONT &
            (DialogTemplate_IsDialogEx(pTemplate) ? (reinterpret_cast<const DLGTEMPLATEEX*>(pTemplate))->style : pTemplate->style)) != 0;
}

static inline int DialogTemplate_FontAttrSize(bool bDialogEx)
{

    return static_cast<int>(sizeof(WORD)) * (bDialogEx ? 3 : 1);
}

static inline BYTE* DialogTemplate_GetFontSizeField(DLGTEMPLATE* pTemplate)
{

    bool const bDialogEx = DialogTemplate_IsDialogEx(pTemplate);
    WORD* pw;

    if (bDialogEx) {
        pw = reinterpret_cast<WORD*>(reinterpret_cast<DLGTEMPLATEEX*>(pTemplate) + 1);
    } else {
        pw = reinterpret_cast<WORD*>(pTemplate + 1);
    }

    if (*pw == static_cast<WORD>(-1)) {
        pw += 2;
    } else
        while(*pw++);

    if (*pw == static_cast<WORD>(-1)) {
        pw += 2;
    } else
        while(*pw++);

    while (*pw++);

    return reinterpret_cast<BYTE*>(pw);
}


DLGTEMPLATE* LoadThemedDialogTemplate(LPCTSTR lpDialogTemplateID, HINSTANCE hInstance)
{
    HRSRC const hRsrc = FindResource(hInstance, lpDialogTemplateID, RT_DIALOG);
    if (!hRsrc) {
        return(nullptr);
    }

    HGLOBAL const hRsrcMem = LoadResource(hInstance,hRsrc);
    DLGTEMPLATE const* const pRsrcMem = hRsrcMem ? static_cast<DLGTEMPLATE*>(LockResource(hRsrcMem)) : nullptr;
    if (!pRsrcMem) {
        return nullptr;
    }

    auto const dwTemplateSize = static_cast<size_t>(SizeofResource(hInstance,hRsrc));
    DLGTEMPLATE* const pTemplate = dwTemplateSize ? static_cast<DLGTEMPLATE*>(LocalAlloc(LPTR, dwTemplateSize + LF_FACESIZE * 2)) : nullptr;

    if (!pTemplate) {
        UnlockResource(hRsrcMem);
        FreeResource(hRsrcMem);
        return nullptr;
    }

    CopyMemory(reinterpret_cast<BYTE*>(pTemplate),pRsrcMem,dwTemplateSize);
    UnlockResource(hRsrcMem);
    FreeResource(hRsrcMem);

    WCHAR wchFaceName[LF_FACESIZE] = { L'\0' };
    WORD  wFontSize = 0;
    if (!GetThemedDialogFont(wchFaceName, &wFontSize)) {
        return (pTemplate);
    }

    bool const bDialogEx = DialogTemplate_IsDialogEx(pTemplate);
    bool const bHasFont = DialogTemplate_HasFont(pTemplate);
    size_t const cbFontAttr = DialogTemplate_FontAttrSize(bDialogEx);

    if (bDialogEx) {
        (reinterpret_cast<DLGTEMPLATEEX*>(pTemplate))->style |= DS_SHELLFONT;
    } else {
        pTemplate->style |= DS_SHELLFONT;
    }

    size_t const cbNew = cbFontAttr + ((wcslen(wchFaceName) + 1) * sizeof(WCHAR));
    BYTE const* const pbNew = reinterpret_cast<BYTE*>(wchFaceName);

    BYTE* pb = DialogTemplate_GetFontSizeField(pTemplate);
    size_t const cbOld = (bHasFont ? cbFontAttr + 2 * (wcslen(reinterpret_cast<WCHAR*>(pb + cbFontAttr)) + 1) : 0);

    BYTE const* const pOldControls = reinterpret_cast<BYTE*>((reinterpret_cast<DWORD_PTR>(pb) + cbOld + 3) & ~static_cast<DWORD_PTR>(3));
    BYTE* const pNewControls = reinterpret_cast<BYTE*>((reinterpret_cast<DWORD_PTR>(pb) + cbNew + 3) & ~static_cast<DWORD_PTR>(3));

    WORD const nCtrl = (bDialogEx ? (reinterpret_cast<DLGTEMPLATEEX*>(pTemplate))->cDlgItems : pTemplate->cdit);

    if (cbNew != cbOld && nCtrl > 0) {
        MoveMemory(pNewControls, pOldControls, (dwTemplateSize - (pOldControls - reinterpret_cast<BYTE*>(pTemplate))));
    }

    *reinterpret_cast<WORD*>(pb) = wFontSize;
    MoveMemory(pb + cbFontAttr, pbNew, static_cast<size_t>(cbNew - cbFontAttr));

    return pTemplate;
}


INT_PTR ThemedDialogBoxParam(HINSTANCE hInstance, LPCTSTR lpTemplate, HWND hWndParent,
                             ThemedDlgProc lpDialogFunc, LPARAM dwInitParam)
{

    DLGTEMPLATE* const pDlgTemplate = LoadThemedDialogTemplate(lpTemplate,hInstance);
    INT_PTR const ret = DialogBoxIndirectParam(hInstance, pDlgTemplate, hWndParent, lpDialogFunc, dwInitParam);
    if (pDlgTemplate) {
        LocalFree(pDlgTemplate);
    }
    return ret;
}

/*

  MinimizeToTray - Copyright 2000 Matthew Ellis <m.t.ellis@bigfoot.com>

  Changes made by flo:
   - Commented out: #include "stdafx.h"
   - Moved variable declaration: APPBARDATA appBarData;
   - Declared GetDoAnimateMinimize() as non-static

*/

// MinimizeToTray
//
// A couple of routines to show how to make it produce a custom caption
// animation to make it look like we are minimizing to and maximizing
// from the system tray
//
// These routines are public domain, but it would be nice if you dropped
// me a line if you use them!
//
// 1.0 29.06.2000 Initial version
// 1.1 01.07.2000 The window retains it's place in the Z-order of windows
//     when minimized/hidden. This means that when restored/shown, it doen't
//     always appear as the foreground window unless we call SetForegroundWindow
//
// Copyright 2000 Matthew Ellis <m.t.ellis@bigfoot.com>
/*#include "stdafx.h"*/

// Odd. VC++6 winuser.h has IDANI_CAPTION defined (as well as IDANI_OPEN and
// IDANI_CLOSE), but the Platform SDK only has IDANI_OPEN...

// I don't know what IDANI_OPEN or IDANI_CLOSE do. Trying them in this code
// produces nothing. Perhaps they were intended for window opening and closing
// like the MAC provides...
#ifndef IDANI_OPEN
#define IDANI_OPEN 1
#endif
#ifndef IDANI_CLOSE
#define IDANI_CLOSE 2
#endif
#ifndef IDANI_CAPTION
#define IDANI_CAPTION 3
#endif

#define DEFAULT_RECT_WIDTH 150
#define DEFAULT_RECT_HEIGHT 30

// Returns the rect of where we think the system tray is. This will work for
// all current versions of the shell. If explorer isn't running, we try our
// best to work with a 3rd party shell. If we still can't find anything, we
// return a rect in the lower right hand corner of the screen
static VOID GetTrayWndRect(LPRECT lpTrayRect)
{
    APPBARDATA appBarData;
    // First, we'll use a quick hack method. We know that the taskbar is a window
    // of class Shell_TrayWnd, and the status tray is a child of this of class
    // TrayNotifyWnd. This provides us a window rect to minimize to. Note, however,
    // that this is not guaranteed to work on future versions of the shell. If we
    // use this method, make sure we have a backup!
    HWND hShellTrayWnd=FindWindowEx(nullptr,nullptr,TEXT("Shell_TrayWnd"),nullptr);
    if(hShellTrayWnd) {
        HWND hTrayNotifyWnd=FindWindowEx(hShellTrayWnd,nullptr,TEXT("TrayNotifyWnd"),nullptr);
        if(hTrayNotifyWnd) {
            GetWindowRect(hTrayNotifyWnd,lpTrayRect);
            return;
        }
    }

    // OK, we failed to get the rect from the quick hack. Either explorer isn't
    // running or it's a new version of the shell with the window class names
    // changed (how dare Microsoft change these undocumented class names!) So, we
    // try to find out what side of the screen the taskbar is connected to. We
    // know that the system tray is either on the right or the bottom of the
    // taskbar, so we can make a good guess at where to minimize to
    /*APPBARDATA appBarData;*/
    appBarData.cbSize=sizeof(appBarData);
    if(SHAppBarMessage(ABM_GETTASKBARPOS,&appBarData)) {
        // We know the edge the taskbar is connected to, so guess the rect of the
        // system tray. Use various fudge factor to make it look good
        switch(appBarData.uEdge) {
        case ABE_LEFT:
        case ABE_RIGHT:
            // We want to minimize to the bottom of the taskbar
            lpTrayRect->top=appBarData.rc.bottom-100;
            lpTrayRect->bottom=appBarData.rc.bottom-16;
            lpTrayRect->left=appBarData.rc.left;
            lpTrayRect->right=appBarData.rc.right;
            break;

        case ABE_TOP:
        case ABE_BOTTOM:
            // We want to minimize to the right of the taskbar
            lpTrayRect->top=appBarData.rc.top;
            lpTrayRect->bottom=appBarData.rc.bottom;
            lpTrayRect->left=appBarData.rc.right-100;
            lpTrayRect->right=appBarData.rc.right-16;
            break;
        }

        return;
    }

    // Blimey, we really aren't in luck. It's possible that a third party shell
    // is running instead of explorer. This shell might provide support for the
    // system tray, by providing a Shell_TrayWnd window (which receives the
    // messages for the icons) So, look for a Shell_TrayWnd window and work out
    // the rect from that. Remember that explorer's taskbar is the Shell_TrayWnd,
    // and stretches either the width or the height of the screen. We can't rely
    // on the 3rd party shell's Shell_TrayWnd doing the same, in fact, we can't
    // rely on it being any size. The best we can do is just blindly use the
    // window rect, perhaps limiting the width and height to, say 150 square.
    // Note that if the 3rd party shell supports the same configuraion as
    // explorer (the icons hosted in NotifyTrayWnd, which is a child window of
    // Shell_TrayWnd), we would already have caught it above
    hShellTrayWnd=FindWindowEx(nullptr,nullptr,TEXT("Shell_TrayWnd"),nullptr);
    if(hShellTrayWnd) {
        GetWindowRect(hShellTrayWnd,lpTrayRect);
        if(lpTrayRect->right-lpTrayRect->left>DEFAULT_RECT_WIDTH) {
            lpTrayRect->left=lpTrayRect->right-DEFAULT_RECT_WIDTH;
        }
        if(lpTrayRect->bottom-lpTrayRect->top>DEFAULT_RECT_HEIGHT) {
            lpTrayRect->top=lpTrayRect->bottom-DEFAULT_RECT_HEIGHT;
        }

        return;
    }

    // OK. Haven't found a thing. Provide a default rect based on the current work
    // area
    SystemParametersInfo(SPI_GETWORKAREA,0,lpTrayRect,0);
    lpTrayRect->left=lpTrayRect->right-DEFAULT_RECT_WIDTH;
    lpTrayRect->top=lpTrayRect->bottom-DEFAULT_RECT_HEIGHT;
}

// Check to see if the animation has been disabled
/*static */bool GetDoAnimateMinimize(VOID)
{
    ANIMATIONINFO ai;

    ai.cbSize=sizeof(ai);
    SystemParametersInfo(SPI_GETANIMATION,sizeof(ai),&ai,0);

    return ai.iMinAnimate?true:false;
}

VOID MinimizeWndToTray(HWND hWnd)
{
    if(GetDoAnimateMinimize()) {
        RECT rcFrom,rcTo;

        // Get the rect of the window. It is safe to use the rect of the whole
        // window - DrawAnimatedRects will only draw the caption
        GetWindowRect(hWnd,&rcFrom);
        GetTrayWndRect(&rcTo);

        // Get the system to draw our animation for us
        DrawAnimatedRects(hWnd,IDANI_CAPTION,&rcFrom,&rcTo);
    }

    // Add the tray icon. If we add it before the call to DrawAnimatedRects,
    // the taskbar gets erased, but doesn't get redrawn until DAR finishes.
    // This looks untidy, so call the functions in this order

    // Hide the window
    ShowWindow(hWnd,SW_HIDE);
}

VOID RestoreWndFromTray(HWND hWnd)
{
    if(GetDoAnimateMinimize()) {
        // Get the rect of the tray and the window. Note that the window rect
        // is still valid even though the window is hidden
        RECT rcFrom,rcTo;
        GetTrayWndRect(&rcFrom);
        GetWindowRect(hWnd,&rcTo);

        // Get the system to draw our animation for us
        DrawAnimatedRects(hWnd,IDANI_CAPTION,&rcFrom,&rcTo);
    }

    // Show the window, and make sure we're the foreground window
    ShowWindow(hWnd,SW_SHOW);
    SetActiveWindow(hWnd);
    SetForegroundWindow(hWnd);

    // Remove the tray icon. As described above, remove the icon after the
    // call to DrawAnimatedRects, or the taskbar will not refresh itself
    // properly until DAR finished
}

//=============================================================================
//
//  Find next token in string
//

CHAR* StrNextTokA(CHAR* strg, const CHAR* tokens)
{
    CHAR* n = nullptr;
    const CHAR* t = tokens;
    while (t && *t) {
        CHAR* const f = StrChrA(strg, *t);
        if (!n || (f && (f < n))) {
            n = f;
        }
        ++t;
    }
    return n;
}

WCHAR* StrNextTokW(WCHAR* strg, const WCHAR* tokens)
{
    WCHAR* n = nullptr;
    const WCHAR* t = tokens;
    while (t && *t) {
        WCHAR* const f = StrChrW(strg, *t);
        if (!n || (f && (f < n))) {
            n = f;
        }
        ++t;
    }
    return n;
}


//=============================================================================
//
//  FatalTerminateHandler()
//
void FatalTerminateHandler() noexcept
{
    LPCWSTR text = L"MiniPath encountered an internal error and must close.";
    try {
        if (std::exception_ptr const exception = std::current_exception()) {
            std::rethrow_exception(exception);
        }
    }
    catch (const std::bad_alloc&) {
        text = L"MiniPath ran out of memory and must close.";
    }
    catch (...) {}
    MessageBoxW(nullptr, text, L"MiniPath", MB_OK | MB_ICONERROR | MB_TASKMODAL | MB_SETFOREGROUND);
    RaiseFailFastException(nullptr, nullptr, 0);
}


//=============================================================================
//
//  DiagLog()
//
void DiagLog(const wchar_t* fmt, ...)
{
    DWORD const lastError = GetLastError();
    constexpr WCHAR prefix[] = L"MiniPath: ";
    WCHAR line[2048];
    StringCchCopyW(line, ARRAYSIZE(line), prefix);
    va_list va = nullptr;
    va_start(va, fmt);
    StringCchVPrintfW(line + ARRAYSIZE(prefix) - 1, ARRAYSIZE(line) - (ARRAYSIZE(prefix) - 1), fmt, va); // a cut line is still logged
    va_end(va);
    OutputDebugStringW(line);
    SetLastError(lastError);
}


///   End of Helpers.c   \\\
