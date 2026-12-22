#include "HelpersFakes.h"
#include "Fakes.h"
#include "PathLib.h"
#include <propkey.h>
#include <propsys.h>
#include <cstring>

DWORD GetWindowsBuildNumber(LPDWORD, LPDWORD) { Unexpected(__func__); }

FakeDocument document;
int failConversionCall;
static int conversionCalls;
int reportedErrors;
DWORD reportedError;
LPCWSTR reportedContext;
DWORD queryError;
bool missingExecutable;
int debugMessages;
std::wstring debugMessage;
void (*debugMessageHook)();
FakePropertyStore propertyStore;
std::function<BOOL(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED)> writeFileHook;
std::function<BOOL(HANDLE)> flushFileBuffersHook;

BOOL WINAPI TestWriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped)
{
    return writeFileHook ? writeFileHook(file, buffer, size, written, overlapped) : WriteFile(file, buffer, size, written, overlapped);
}

BOOL WINAPI TestFlushFileBuffers(HANDLE file)
{
    return flushFileBuffersHook ? flushFileBuffersHook(file) : FlushFileBuffers(file);
}

void SetDocument(const char* text, DocPos length, DocPos selectionStart, DocPos selectionEnd, DocPos caret)
{
    document.text = text;
    document.length = length;
    document.selectionStart = selectionStart;
    document.selectionEnd = selectionEnd;
    document.caret = caret;
}

void SetSelectedDocument(const char* text)
{
    auto const length = static_cast<DocPos>(std::strlen(text));
    SetDocument(text, length, 0, length, 0);
}

static LRESULT DocumentScintilla(UINT message, WPARAM wparam, LPARAM lparam);
static DWORD ReportError(LPCWSTR message, DWORD error);

void ResetFakes()
{
    scintilla.Install(DocumentScintilla);
    infoBoxLastError.Install(ReportError);
    document = {};
    failConversionCall = 0;
    conversionCalls = 0;
    reportedErrors = 0;
    reportedError = ERROR_SUCCESS;
    reportedContext = nullptr;
    queryError = ERROR_SUCCESS;
    missingExecutable = false;
    debugMessages = 0;
    debugMessage.clear();
    debugMessageHook = nullptr;
    propertyStore = {};
    writeFileHook = nullptr;
    flushFileBuffersHook = nullptr;
}

static LRESULT DocumentScintilla(UINT message, WPARAM wparam, LPARAM lparam)
{
    auto const position = static_cast<DocPos>(wparam);
    switch (message) {
    case SCI_GETSELECTIONEMPTY: return document.selectionStart == document.selectionEnd;
    case SCI_GETSELECTIONSTART: return document.selectionStart;
    case SCI_GETSELECTIONEND: return document.selectionEnd;
    case SCI_GETCURRENTPOS: return document.caret;
    case SCI_LINEFROMPOSITION: return 0;
    case SCI_POSITIONFROMLINE: return 0;
    case SCI_GETLINEENDPOSITION: return document.length;
    case SCI_GETCHARAT:
        if (position >= 0 && position < document.length) { return static_cast<unsigned char>(document.text[position]); }
        break;
    case SCI_GETRANGEPOINTER:
        if (document.failRange) { return 0; }
        if (position >= 0 && lparam >= 0 && position + lparam <= document.length) { return reinterpret_cast<LRESULT>(document.text + position); }
        break;
    default:
        break;
    }
    Unexpected(__func__);
}

int WINAPI TestMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength, LPWSTR output, int outputLength)
{
    if (++conversionCalls == failConversionCall) {
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return 0;
    }
    return MultiByteToWideChar(codePage, flags, input, inputLength, output, outputLength);
}

static DWORD ReportError(LPCWSTR message, DWORD error)
{
    if (!message || (std::wcscmp(message, L"ResolveSelectionToPath") != 0 &&
                     std::wcscmp(message, L"Path_CanonicalizeWithDocAnchor") != 0 &&
                     std::wcscmp(message, L"ExtractSelectionOrTokenAtCaret") != 0 &&
                     std::wcscmp(message, L"AppUserModelID") != 0)) {
        Unexpected(__func__);
    }
    ++reportedErrors;
    reportedError = error;
    reportedContext = message;
    propertyStore.reportedAfterRelease = propertyStore.releases > 0;
    return error;
}

DWORD TestQueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    if (queryError != ERROR_SUCCESS) {
        *data = {};
        return queryError;
    }
    return Path_QueryAttributesPath(path, data);
}

bool TestGetModuleFilePathText(std::wstring& output)
{
    if (missingExecutable) { return false; }
    output = L"C:\\Program Files\\Notepad3.exe";
    return true;
}

// Sets the last error, so DiagLog's restore of the caller's error is observable.
void WINAPI TestOutputDebugStringW(LPCWSTR message)
{
    ++debugMessages;
    if (debugMessageHook) {
        auto const hook = debugMessageHook;
        debugMessageHook = nullptr;
        hook();
    }
    debugMessage = message;
    SetLastError(ERROR_ACCESS_DENIED);
}

namespace {
class PropertyStore final : public IPropertyStore {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { Unexpected(__func__); }
    ULONG STDMETHODCALLTYPE AddRef() override { Unexpected(__func__); }
    ULONG STDMETHODCALLTYPE Release() override { ++propertyStore.releases; return 0; }
    HRESULT STDMETHODCALLTYPE GetCount(DWORD*) override { Unexpected(__func__); }
    HRESULT STDMETHODCALLTYPE GetAt(DWORD, PROPERTYKEY*) override { Unexpected(__func__); }
    HRESULT STDMETHODCALLTYPE GetValue(REFPROPERTYKEY, PROPVARIANT*) override { Unexpected(__func__); }
    HRESULT STDMETHODCALLTYPE Commit() override { Unexpected(__func__); }
    HRESULT STDMETHODCALLTYPE SetValue(REFPROPERTYKEY key, REFPROPVARIANT value) override
    {
        ++propertyStore.setCalls;
        std::wstring const text = (value.vt == VT_LPWSTR && value.pwszVal) ? value.pwszVal : L"";
        if (IsEqualPropertyKey(key, PKEY_AppUserModel_RelaunchCommand)) {
            propertyStore.command = text;
            return propertyStore.commandResult;
        }
        if (IsEqualPropertyKey(key, PKEY_AppUserModel_RelaunchDisplayNameResource)) {
            propertyStore.displayName = text;
            return S_OK;
        }
        if (IsEqualPropertyKey(key, PKEY_AppUserModel_ID)) {
            propertyStore.appID = text;
            return propertyStore.idResult;
        }
        Unexpected(__func__);
    }
};
PropertyStore store;
}

HRESULT TestGetPropertyStore(HWND, REFIID, void** output)
{
    if (SUCCEEDED(propertyStore.storeResult)) { *output = static_cast<IPropertyStore*>(&store); }
    return propertyStore.storeResult;
}
