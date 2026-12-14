#include "TestMRUIconSupport.h"
#include <cstdio>
#include <cstdlib>
#include "Dlapi.h"
GLOBALS_T Globals{};

static int diagnostics;
static volatile LONG liveAllocations;
static volatile LONG releases;
static volatile LONG posts;
static HANDLE lookupStarted;
static HANDLE finishLookup;
static LPCWSTR expectedPath;
static bool lookupValid;
static bool failCOM;

void* operator new(size_t size) {
    if (void* memory = std::malloc(size ? size : 1)) {
        InterlockedIncrement(&liveAllocations);
        return memory;
    }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept {
    if (memory) { InterlockedDecrement(&liveAllocations); }
    std::free(memory);
}
void operator delete(void* memory, size_t) noexcept { operator delete(memory); }

void DiagLog(const wchar_t*, ...) { ++diagnostics; }
void FatalTerminateHandler() noexcept {}
DWORD_PTR WINAPI TestMRUGetFileInfo(LPCWSTR path, DWORD, SHFILEINFOW* info, UINT, UINT) {
    lookupValid = path && wcscmp(path, expectedPath) == 0;
    SetEvent(lookupStarted);
    if (WaitForSingleObject(finishLookup, 5000) != WAIT_OBJECT_0) { lookupValid = false; }
    lookupValid = lookupValid && path && wcscmp(path, expectedPath) == 0;
    info->iIcon = 1;
    return 1;
}
static HRESULT TestCoInitializeEx(LPVOID, DWORD) { return failCOM ? E_FAIL : S_OK; }
static void TestCoUninitialize() {}
static BOOL TestPostMessage(HWND, UINT, WPARAM, LPARAM) { InterlockedIncrement(&posts); return TRUE; }
#define CoInitializeEx TestCoInitializeEx
#define CoUninitialize TestCoUninitialize
#undef PostMessage
#define PostMessage TestPostMessage
static constexpr UINT WM_LISTICONSREADY = WM_APP + 1;
#include "MRUTask.inc"

static void ReleaseInput(void* input) {
    InterlockedIncrement(&releases);
    FileMRUFreeIconInput(input);
}
static DWORD WINAPI RunTask(LPVOID task) { return ListIconTask_Run(task); }

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static ListIconTask* NewTask(void* first, void* second) {
    auto* task = new (std::nothrow) ListIconTask{};
    if (!task) { return nullptr; }
    task->entries.reset(new (std::nothrow) ListIconEntry[2]{});
    if (!task->entries) { delete task; return nullptr; }
    task->count = 2;
    task->refs = 2;
    task->lookup = FileMRULookupIcon;
    task->release = ReleaseInput;
    task->noFadeHidden = true;
    task->entries[0].input = first;
    task->entries[1].input = second;
    return task;
}

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    WCHAR executable[MAX_PATH]{};
    CHECK(GetModuleFileNameW(NULL, executable, ARRAYSIZE(executable)) > 0);
    WCHAR original[MAX_PATH]{};
    StringCchCopyW(original, ARRAYSIZE(original), executable);
    expectedPath = original;
    CHECK(FileMRUCreateIconInput(nullptr) == nullptr);
    void* first = FileMRUCreateIconInput(executable);
    void* second = FileMRUCreateIconInput(L"C:\\another\\path.txt");
    CHECK(first && second);
    if (!first || !second) { FileMRUFreeIconInput(first); FileMRUFreeIconInput(second); return 1; }
    executable[0] = L'X';
    lookupStarted = CreateEventW(NULL, TRUE, FALSE, NULL);
    finishLookup = CreateEventW(NULL, TRUE, FALSE, NULL);
    ListIconTask* task = NewTask(first, second);
    CHECK(lookupStarted && finishLookup && task);
    if (!lookupStarted || !finishLookup || !task) { return 1; }
    HANDLE worker = CreateThread(NULL, 0, RunTask, task, 0, NULL);
    CHECK(worker != NULL);
    if (!worker) { return 1; }
    CHECK(WaitForSingleObject(lookupStarted, 5000) == WAIT_OBJECT_0);
    task->cancelled = true;
    ListIconTask_Release(task);
    CHECK(WaitForSingleObject(worker, 0) == WAIT_TIMEOUT && releases == 0);
    SetEvent(finishLookup);
    CHECK(WaitForSingleObject(worker, 5000) == WAIT_OBJECT_0);
    CHECK(lookupValid && releases == 2 && posts == 0);
    CloseHandle(worker);
    CloseHandle(lookupStarted);
    CloseHandle(finishLookup);

    releases = posts = 0;
    lookupStarted = CreateEventW(NULL, TRUE, FALSE, NULL);
    finishLookup = CreateEventW(NULL, TRUE, TRUE, NULL);
    second = FileMRUCreateIconInput(original);
    task = NewTask(nullptr, second);
    CHECK(lookupStarted && finishLookup && second && task);
    if (!lookupStarted || !finishLookup || !second || !task) { return 1; }
    CHECK(ListIconTask_Run(task) == 0);
    CHECK(task->entries[0].result.mask == 0 && (task->entries[1].result.mask & LVIF_IMAGE));
    CHECK(lookupValid && releases == 1 && posts == 1);
    ListIconTask_Release(task);
    CloseHandle(lookupStarted);
    CloseHandle(finishLookup);

    releases = posts = 0;
    first = FileMRUCreateIconInput(original);
    second = FileMRUCreateIconInput(L"C:\\another\\path.txt");
    task = NewTask(first, second);
    CHECK(first && second && task);
    if (!first || !second || !task) { return 1; }
    failCOM = true;
    CHECK(ListIconTask_Run(task) == 0);
    CHECK(releases == 0 && posts == 1);
    ListIconTask_Release(task);
    CHECK(releases == 2);
    if (failures) { return 1; }
    std::puts("MRU icon lifetime tests passed");
    return 0;
}
