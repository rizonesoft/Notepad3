// What Edit.cpp calls in product files notepad3_tests does not link, for the edit suite.
#include "Fakes.h"
#include "Edit.h"
#include "Dialogs.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "Notepad3.h"
#include "SciCall.h"
#include "crypto/crypto.h"

bool s_bFreezeAppTitle = false;

WaitCursorGuard::WaitCursorGuard(bool, LPCWSTR) {}

DocPos EditFindInTarget(LPCWSTR, int, DocPos*, DocPos*, bool) { Unexpected(__func__); }
void EditMarkAllOccurrences(HWND, bool) { Unexpected(__func__); }
void EditClearAllOccurrenceMarkers(HWND) { Unexpected(__func__); }
void EditSetDocumentOptions(HWND, DocPosU) { Unexpected(__func__); }
void EditSetDocumentBuffer(const char*, DocPosU, bool) { Unexpected(__func__); }
void SetAdditionalTitleInfo(LPCWSTR) { Unexpected(__func__); }
void AppendAdditionalTitleInfo(LPCWSTR) { Unexpected(__func__); }
void SetSaveDone() { Unexpected(__func__); }
void ShowBraceMatchCallTip(DocPos, UINT) { Unexpected(__func__); }
void StatusSetText(HWND, BYTE, LPCWSTR) { Unexpected(__func__); }
void UndoRedoReset() { Unexpected(__func__); }
void UpdateDocumentReadOnlyState() { Unexpected(__func__); }
bool FileVars_GetFromData(const char*, size_t, LPFILEVARS) { Unexpected(__func__); }
bool FileVars_Apply(LPFILEVARS) { Unexpected(__func__); }
bool FileVars_IsValidEncoding(LPFILEVARS) { Unexpected(__func__); }
cpi_enc_t FileVars_GetEncoding(LPFILEVARS) { Unexpected(__func__); }
ENC_DET_T Encoding_DetectEncoding(LPCWSTR, const char*, const size_t, cpi_enc_t, bool, bool, bool) { Unexpected(__func__); }
const WCHAR* Encoding_GetTitleInfo() { Unexpected(__func__); }
bool IsEncryptionRequired() { Unexpected(__func__); }
bool EncryptAndWriteFile(HWND, HANDLE, BYTE*, size_t, size_t*) { Unexpected(__func__); }
int ReadAndDecryptFile(HWND, HANDLE, size_t, void**, size_t*) { Unexpected(__func__); }
extern "C" ptrdiff_t WINAPI RegExFind(const char*, const char*, const bool, int*) { Unexpected(__func__); }
