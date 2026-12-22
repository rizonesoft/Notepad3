#pragma once
#include "Helpers.h"
#include <functional>
#include <string>

// The document the fake Scintilla direct function serves.
struct FakeDocument {
    const char* text = "";
    DocPos length = 0;
    DocPos selectionStart = 0;
    DocPos selectionEnd = 0;
    DocPos caret = 0;
    bool failRange = false;
};
extern FakeDocument document;
void SetDocument(const char* text, DocPos length, DocPos selectionStart, DocPos selectionEnd, DocPos caret);
void SetSelectedDocument(const char* text);

// The nth MultiByteToWideChar call from Helpers.cpp fails; 0 fails none.
extern int failConversionCall;

// InfoBoxLastError reports.
extern int reportedErrors;
extern DWORD reportedError;
extern LPCWSTR reportedContext;

// Path_QueryAttributesPath fails with this error; 0 queries the file system.
extern DWORD queryError;
// Path_GetModuleFilePathText fails.
extern bool missingExecutable;

// The last OutputDebugStringW message; a hook runs inside the call.
extern int debugMessages;
extern std::wstring debugMessage;
extern void (*debugMessageHook)();

extern std::function<BOOL(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED)> writeFileHook;
extern std::function<BOOL(HANDLE)> flushFileBuffersHook;

// The property store SHGetPropertyStoreForWindow hands out.
struct FakePropertyStore {
    HRESULT storeResult = S_OK;
    HRESULT commandResult = S_OK;
    HRESULT idResult = S_OK;
    int setCalls = 0;
    int releases = 0;
    bool reportedAfterRelease = false;
    std::wstring command;
    std::wstring displayName;
    std::wstring appID;
};
extern FakePropertyStore propertyStore;

// Resets every fake above to its default.
void ResetFakes();
