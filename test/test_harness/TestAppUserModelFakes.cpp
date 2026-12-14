#define CINTERFACE
#include <windows.h>
#include <shobjidl.h>
#include "TestAppUserModelFakes.h"

HRESULT storeResult = S_OK;
int releases;

static IPropertyStoreVtbl storeVtbl{};
static IPropertyStore store{ &storeVtbl };

static ULONG WINAPI ReleaseStore(IPropertyStore*) { ++releases; return 0; }
HRESULT TestGetPropertyStore(HWND, REFIID, void** output) {
    if (SUCCEEDED(storeResult)) { *output = &store; }
    return storeResult;
}

void InstallPropertyStoreFake()
{
    storeVtbl.Release = ReleaseStore;
}
