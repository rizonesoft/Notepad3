#include "DialogsFakes.h"
#include "DialogsInternal.h"
#include "Config/Config.h"
#include "PathLib.h"
#include <knownfolders.h>
#include <catch_amalgamated.hpp>
#include <shellapi.h>
#include <shobjidl.h>
#include <algorithm>
#include <initializer_list>
#include <mutex>
#include <utility>

DialogsFakes dialogs;

void ResetDialogsFakes()
{
    dialogs = DialogsFakes{};
    Globals.hInstance = GetModuleHandleW(nullptr);
    Globals.hLngResContainer = Globals.hInstance;
}

INT_PTR WINAPI DialogsDialogBoxIndirectParam(HINSTANCE instance, LPCDLGTEMPLATEW dialog, HWND parent, DLGPROC proc, LPARAM param)
{
    if (!dialogs.dialogScript) {
        dialogs.messages.emplace_back(reinterpret_cast<LPINFOBOXLNG>(param)->lpstrMessage);
        if (dialogs.onMessage) { dialogs.onMessage(); }
        return dialogs.messageResult;
    }
    // Taken first, so the dialog's own message boxes take the branch above.
    auto const script = std::exchange(dialogs.dialogScript, nullptr);
    size_t const ends = dialogs.ended.size();
    HWND const hwnd = CreateDialogIndirectParamW(instance, dialog, parent, proc, param);
    REQUIRE(hwnd);
    script(hwnd);
    DestroyWindow(hwnd);
    if (dialogs.ended.size() == ends) {
        FAIL_CHECK("The dialog script did not end the dialog");
        return -1;
    }
    // The modal loop ends at the first EndDialog.
    return dialogs.ended[ends];
}

HIMAGELIST WINAPI DialogsImageListCreate(int cx, int cy, UINT flags, int initial, int grow)
{
    HIMAGELIST const himl = ImageList_Create(cx, cy, flags, initial, grow);
    if (himl) { ++dialogs.imageLists; }
    return himl;
}

BOOL WINAPI DialogsImageListDestroy(HIMAGELIST himl)
{
    BOOL const destroyed = ImageList_Destroy(himl);
    if (destroyed) { --dialogs.imageLists; }
    return destroyed;
}

DWORD_PTR WINAPI DialogsGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags)
{
    // The recent-files dialog's icon worker calls it as well.
    static std::mutex calls;
    {
        std::scoped_lock const lock(calls);
        dialogs.fileInfoCalls.push_back({ path, flags });
    }
    DWORD_PTR const result = SHGetFileInfoW(path, attributes, info, size, flags);
    if (dialogs.shellAttributes) { info->dwAttributes = *dialogs.shellAttributes; }
    return result;
}

BOOL WINAPI DialogsEndDialog(HWND, INT_PTR result)
{
    dialogs.ended.push_back(result);
    return TRUE;
}

BOOL WINAPI DialogsMessageBeep(UINT)
{
    ++dialogs.beeps;
    return TRUE;
}

void DialogsDiagLog(const wchar_t*, ...) { ++dialogs.diagnostics; }

BOOL WINAPI DialogsSetWindowText(HWND hwnd, LPCWSTR text)
{
    dialogs.windowTexts.emplace_back(text ? text : L"");
    return SetWindowTextW(hwnd, text);
}

HRESULT WINAPI DialogsParseDisplayName(PCWSTR name, IBindCtx*, PIDLIST_ABSOLUTE* pidl, SFGAOF, SFGAOF*)
{
    dialogs.parsed.emplace_back(name);
    static ITEMIDLIST_ABSOLUTE parsed{};
    *pidl = dialogs.parseSucceeds ? &parsed : nullptr;
    return dialogs.parseSucceeds ? S_OK : E_FAIL;
}

HRESULT WINAPI DialogsOpenFolderAndSelectItems(PCIDLIST_ABSOLUTE, UINT, PCUITEMID_CHILD_ARRAY, DWORD)
{
    ++dialogs.selections;
    return dialogs.selectResult;
}

void WINAPI DialogsILFree(PIDLIST_RELATIVE) { ++dialogs.pidlsFreed; }

HINSTANCE WINAPI DialogsShellExecute(HWND, LPCWSTR operation, LPCWSTR file, LPCWSTR, LPCWSTR, INT)
{
    if (std::wstring_view(operation) != L"explore") { Unexpected(__func__); }
    dialogs.explored.emplace_back(file);
    return reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(dialogs.exploreSucceeds ? 33 : SE_ERR_ACCESSDENIED));
}

bool DialogsSetClipboardText(HWND, LPCWSTR text, size_t length)
{
    dialogs.clipboard.emplace_back(text, length);
    return true;
}

namespace {

// A COM object of the fakes, counted in dialogs.shellObjects while it lives.
template <class Interface>
class FakeShellObject : public Interface {
public:
    FakeShellObject() { ++dialogs.shellObjects; }
    virtual ~FakeShellObject() { --dialogs.shellObjects; }
    FakeShellObject(const FakeShellObject&) = delete;
    FakeShellObject& operator=(const FakeShellObject&) = delete;
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG const left = --references;
        if (!left) { delete this; }
        return left;
    }

protected:
    HRESULT Query(REFIID iid, std::initializer_list<IID> supported, void** object)
    {
        if (iid != IID_IUnknown && std::find(supported.begin(), supported.end(), iid) == supported.end()) {
            *object = nullptr;
            return E_NOINTERFACE;
        }
        *object = static_cast<Interface*>(this);
        AddRef();
        return S_OK;
    }

private:
    ULONG references = 1;
};

// A shell item of a path; its display name fails with ResultFault::Name.
class FakeShellItem final : public FakeShellObject<IShellItem> {
public:
    explicit FakeShellItem(std::wstring path) : path(std::move(path)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override { return Query(iid, { IID_IShellItem }, object); }
    HRESULT STDMETHODCALLTYPE GetDisplayName(SIGDN, LPWSTR* name) override
    {
        *name = nullptr;
        if (dialogs.resultFault == DialogsFakes::ResultFault::Name) { return E_OUTOFMEMORY; }
        size_t const bytes = (path.size() + 1) * sizeof(WCHAR);
        *name = static_cast<LPWSTR>(CoTaskMemAlloc(bytes));
        if (!*name) { return E_OUTOFMEMORY; }
        memcpy(*name, path.c_str(), bytes);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE BindToHandler(IBindCtx*, REFGUID, REFIID, void**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetParent(IShellItem**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetAttributes(SFGAOF, SFGAOF*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Compare(IShellItem*, SICHINTF, int*) override { return E_NOTIMPL; }

private:
    std::wstring const path;
};

// A shell file dialog that shows nothing: Show returns dialogs.fileDialogResult as a shell item.
class FakeFileDialog final : public FakeShellObject<IFileDialog> {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override
    {
        return Query(iid, { IID_IModalWindow, IID_IFileDialog }, object);
    }
    HRESULT STDMETHODCALLTYPE Show(HWND) override
    {
        ++dialogs.fileDialogs;
        if (dialogs.onFileDialog) { dialogs.onFileDialog(); }
        return dialogs.fileDialogResult ? S_OK : HRESULT_FROM_WIN32(ERROR_CANCELLED);
    }
    HRESULT STDMETHODCALLTYPE GetResult(IShellItem** item) override
    {
        using enum DialogsFakes::ResultFault;
        *item = (dialogs.resultFault == Result || dialogs.resultFault == NoItem) ? nullptr : new FakeShellItem(*dialogs.fileDialogResult);
        return dialogs.resultFault == Result ? E_OUTOFMEMORY : S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFileName(LPCWSTR name) override
    {
        dialogs.fileDialogNames.emplace_back(name);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetOptions(FILEOPENDIALOGOPTIONS* options) override
    {
        *options = 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetOptions(FILEOPENDIALOGOPTIONS) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFileTypes(UINT, const COMDLG_FILTERSPEC*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetDefaultExtension(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFolder(IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFileTypeIndex(UINT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFileTypeIndex(UINT*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Advise(IFileDialogEvents*, DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Unadvise(DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetDefaultFolder(IShellItem*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFolder(IShellItem**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetCurrentSelection(IShellItem**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFileName(LPWSTR*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetTitle(LPCWSTR) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetOkButtonLabel(LPCWSTR) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetFileNameLabel(LPCWSTR) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE AddPlace(IShellItem*, FDAP) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Close(HRESULT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetClientGuid(REFGUID) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE ClearClientData() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetFilter(IShellItemFilter*) override { return E_NOTIMPL; }
};

}

HRESULT WINAPI DialogsCoCreateInstance(REFCLSID clsid, LPUNKNOWN, DWORD, REFIID iid, LPVOID* object)
{
    if (clsid != CLSID_FileOpenDialog && clsid != CLSID_FileSaveDialog) { Unexpected(__func__); }
    auto* const dialog = new FakeFileDialog;
    HRESULT const result = dialog->QueryInterface(iid, object);
    dialog->Release();
    return result;
}

HRESULT WINAPI DialogsCreateItemFromParsingName(PCWSTR path, IBindCtx*, REFIID iid, void** item)
{
    dialogs.fileDialogFolders.emplace_back(path);
    auto* const created = new FakeShellItem(path);
    HRESULT const result = created->QueryInterface(iid, item);
    created->Release();
    return result;
}

DWORD DialogsQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    *data = {};
    if (dialogs.failQueryPath == path) { return dialogs.failQueryError; }
    auto const listed = [path](std::vector<std::wstring> const& paths) {
        return std::find(paths.begin(), paths.end(), path) != paths.end();
    };
    data->dwFileAttributes = listed(dialogs.directories) ? FILE_ATTRIBUTE_DIRECTORY
                           : listed(dialogs.files) ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
    return ERROR_SUCCESS;
}

bool DialogsIsDirectoryWritable(LPCWSTR path)
{
    return std::find(dialogs.directories.begin(), dialogs.directories.end(), path) != dialogs.directories.end();
}

DWORD DialogsGetKnownFolder(REFKNOWNFOLDERID folder, std::wstring& output)
{
    if (folder == FOLDERID_RoamingAppData) {
        output = dialogs.appData;
        return dialogs.appDataError;
    }
    if (folder != FOLDERID_Documents) { Unexpected(__func__); }
    output = dialogs.documents;
    return ERROR_SUCCESS;
}

bool DialogsModuleFilePath(std::wstring& output)
{
    return !dialogs.moduleMissing && Path_GetModuleFilePathText(output);
}

DWORD DialogsBrowseDirectory(HWND, LPCWSTR, std::wstring& directory)
{
    dialogs.browseStarts.push_back(directory);
    if (dialogs.browseError == ERROR_SUCCESS) { directory = dialogs.browsed; }
    return dialogs.browseError;
}

int DialogsMRUCount(LPMRULIST) { return static_cast<int>(dialogs.mru.size()); }

std::wstring DialogsMRUEnum(LPMRULIST, int index) { return dialogs.mru.at(index); }

bool DialogsDirListInit(HWND, LPCWSTR)
{
    if (!dialogs.initResult) { SetLastError(dialogs.initError); }
    return dialogs.initResult;
}

int DialogsDirListFill(HWND, LPCWSTR directory, DWORD, LPCWSTR, bool, bool, int, bool)
{
    dialogs.filled.emplace_back(directory);
    return dialogs.fillResult;
}

void DialogsDirListStartIconThread(HWND) { ++dialogs.iconThreads; }

int DialogsDirListGetItem(HWND, int, LPDLITEM item)
{
    if (dialogs.dirListItemType == DLE_NONE) { return -1; }
    if (item->mask & DLI_FILENAME) {
        REQUIRE(SUCCEEDED(StringCchCopyW(item->pthFileName, PATHLONG_MAX_CCH, dialogs.dirListItem.c_str())));
    }
    if (item->mask & DLI_TYPE) { item->ntype = dialogs.dirListItemType; }
    return 0;
}

BOOL WINAPI DialogsShellExecuteEx(SHELLEXECUTEINFOW* info)
{
    auto const text = [](LPCWSTR value) { return std::wstring(value ? value : L""); };
    std::optional<std::wstring> directory;
    if (info->lpDirectory) { directory = info->lpDirectory; }
    dialogs.launches.push_back({ text(info->lpFile), text(info->lpParameters), directory, info->fMask, info->nShow });
    info->hInstApp = reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(dialogs.launchSucceeds ? 33 : SE_ERR_NOASSOC));
    if (!dialogs.launchSucceeds) { SetLastError(ERROR_NO_ASSOCIATION); }
    return dialogs.launchSucceeds;
}

DWORD WINAPI DialogsSearchPath(LPCWSTR, LPCWSTR, LPCWSTR, DWORD capacity, LPWSTR buffer, LPWSTR*)
{
    if (dialogs.searchPathGrows) { return capacity + 1; }
    if (!dialogs.searchPathResult) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return 0;
    }
    std::wstring const& found = *dialogs.searchPathResult;
    if (found.size() >= capacity) { return static_cast<DWORD>(found.size() + 1); }
    REQUIRE(SUCCEEDED(StringCchCopyW(buffer, capacity, found.c_str())));
    return static_cast<DWORD>(found.size());
}
