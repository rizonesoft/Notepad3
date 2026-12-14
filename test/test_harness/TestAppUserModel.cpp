#include <windows.h>
#include <shobjidl.h>
#include <propkey.h>
#include <strsafe.h>
#include <cstdio>
#include <string>
#include "..\..\src\TypeDefs.h"
#include "TestAppUserModelFakes.h"

static HRESULT idResult = S_OK;
static HRESULT stubCommandResult = S_OK;
static int propertyCalls;
static WCHAR recordedCommand[256];
static WCHAR display[256];
static WCHAR appID[256];
static bool missingExecutable;
static int reportedErrors;
static DWORD reportedError;
static LPCWSTR reportedContext;
static bool reportedAfterRelease;

bool StrIsEmpty(LPCWSTR text) { return !text || !*text; }
bool StrEqualsOrdinalI(LPCWSTR a, LPCWSTR b) { return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL; }
bool Path_GetModuleFilePathText(std::wstring& output) {
    if (missingExecutable) { return false; }
    output = L"C:\\Program Files\\Notepad3.exe";
    return true;
}
HRESULT _SetPropertyString(IPropertyStore*, REFPROPERTYKEY key, PCWSTR value) {
    ++propertyCalls;
    if (IsEqualPropertyKey(key, PKEY_AppUserModel_RelaunchCommand)) {
        StringCchCopyW(recordedCommand, _countof(recordedCommand), value ? value : L"");
        return stubCommandResult;
    } else if (IsEqualPropertyKey(key, PKEY_AppUserModel_RelaunchDisplayNameResource)) {
        StringCchCopyW(display, _countof(display), value ? value : L"");
    } else if (IsEqualPropertyKey(key, PKEY_AppUserModel_ID)) {
        StringCchCopyW(appID, _countof(appID), value ? value : L"");
        return idResult;
    }
    return S_OK;
}
DWORD InfoBoxLastError(LPCWSTR context, DWORD error) {
    ++reportedErrors;
    reportedError = error;
    reportedContext = context;
    reportedAfterRelease = releases > 0;
    return error;
}
#define SHGetPropertyStoreForWindow TestGetPropertyStore
#include "AppUserModel.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main()
{
    InstallPropertyStoreFake();
    HWND const hwnd = reinterpret_cast<HWND>(1);
    CHECK(SetWindowAppUserModelID(hwnd, L"NP3.Test", L"Notepad3") == S_OK);
    CHECK(propertyCalls == 3 && releases == 1);
    CHECK(wcscmp(recordedCommand, L"\"C:\\Program Files\\Notepad3.exe\"") == 0);
    CHECK(wcscmp(display, L"Notepad3") == 0 && wcscmp(appID, L"NP3.Test") == 0);
    CHECK(SetWindowAppUserModelID(nullptr, L"NP3.Test", L"Notepad3") == S_OK);
    CHECK(SetWindowAppUserModelID(hwnd, L"", L"Notepad3") == S_OK);
    CHECK(SetWindowAppUserModelID(hwnd, L"(DEFAULT)", L"Notepad3") == S_OK);
    CHECK(propertyCalls == 3 && releases == 1);
    idResult = E_ACCESSDENIED;
    CHECK(SetWindowAppUserModelID(hwnd, L"NP3.Test", L"Notepad3") == E_ACCESSDENIED);
    CHECK(propertyCalls == 6 && releases == 2);
    storeResult = E_FAIL;
    CHECK(SetWindowAppUserModelID(hwnd, L"NP3.Test", L"Notepad3") == E_FAIL);
    CHECK(propertyCalls == 6 && releases == 2);
    propertyCalls = releases = 0;
    storeResult = idResult = S_OK;
    recordedCommand[0] = display[0] = appID[0] = L'\0';
    missingExecutable = true;
    CHECK(SetWindowAppUserModelID(hwnd, L"NP3.Test", L"Notepad3") == S_OK);
    missingExecutable = false;
    CHECK(propertyCalls == 2 && recordedCommand[0] == L'\0');
    CHECK(reportedErrors == 1 && reportedError == ERROR_PATH_NOT_FOUND);
    CHECK(reportedContext && wcscmp(reportedContext, L"AppUserModelID") == 0 && reportedAfterRelease);
    CHECK(wcscmp(display, L"Notepad3") == 0 && wcscmp(appID, L"NP3.Test") == 0);
    CHECK(releases == 1);
    propertyCalls = releases = reportedErrors = 0;
    stubCommandResult = E_OUTOFMEMORY;
    idResult = E_ACCESSDENIED;
    CHECK(SetWindowAppUserModelID(hwnd, L"NP3.Test", L"Notepad3") == E_ACCESSDENIED);
    CHECK(propertyCalls == 3 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(releases == 1);
    propertyCalls = releases = reportedErrors = 0;
    stubCommandResult = HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY);
    idResult = S_OK;
    CHECK(SetWindowAppUserModelID(hwnd, L"NP3.Test", L"Notepad3") == S_OK);
    CHECK(propertyCalls == 3 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(releases == 1);
    std::printf("AppUserModel checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
