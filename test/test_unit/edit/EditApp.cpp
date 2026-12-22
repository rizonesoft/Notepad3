// What Edit.cpp calls in product files notepad3_tests does not link, for the edit suite.
#include "Fakes.h"
#include "Edit.h"
#include "EditFakes.h"
#include "Dialogs.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "Notepad3.h"
#include "SciCall.h"
#include "crypto/crypto.h"


WaitCursorGuard::WaitCursorGuard(bool, LPCWSTR) {}

void EditSetDocumentOptions(HWND, DocPosU) { Unexpected(__func__); }
void EditSetDocumentBuffer(const char*, DocPosU, bool) { Unexpected(__func__); }
Fake<bool()> editIsEncryptionRequired("IsEncryptionRequired");
Fake<bool(BYTE*, size_t, HeapMemPtr<char[]>&, size_t*)> editEncryptToBuffer("EncryptToBuffer");
Fake<void()> editSetSaveDone("SetSaveDone");
Fake<LONG(UINT, LPCWSTR, UINT)> editInfoBoxLng("InfoBoxLng");
LONG EditTestInfoBoxLng(UINT type, LPCWSTR setting, UINT message, ...) { return editInfoBoxLng(type, setting, message); }
void SetSaveDone() { editSetSaveDone(); }
void ShowBraceMatchCallTip(DocPos, UINT) { Unexpected(__func__); }
void UndoRedoReset() { Unexpected(__func__); }
void UpdateDocumentReadOnlyState() { Unexpected(__func__); }
bool FileVars_GetFromData(const char*, size_t, LPFILEVARS) { Unexpected(__func__); }
bool FileVars_Apply(LPFILEVARS) { Unexpected(__func__); }
bool FileVars_IsValidEncoding(LPFILEVARS) { Unexpected(__func__); }
cpi_enc_t FileVars_GetEncoding(LPFILEVARS) { Unexpected(__func__); }
ENC_DET_T Encoding_DetectEncoding(LPCWSTR, const char*, const size_t, cpi_enc_t, bool, bool, bool) { Unexpected(__func__); }
const WCHAR* Encoding_GetTitleInfo() { Unexpected(__func__); }
bool IsEncryptionRequired() { return editIsEncryptionRequired(); }
bool EncryptToBuffer(BYTE* data, size_t size, HeapMemPtr<char[]>& output, size_t* outputSize)
{
    return editEncryptToBuffer(data, size, output, outputSize);
}
int DecryptBuffer(HWND, HeapMemPtr<char[]>&, size_t*) { Unexpected(__func__); }
void ResetEncryption() { Unexpected(__func__); }
std::shared_ptr<const EncryptionKeys> CopyEncryptionKeys() { Unexpected(__func__); }
void RestoreEncryptionKeys(const EncryptionKeys&) { Unexpected(__func__); }
extern "C" ptrdiff_t WINAPI RegExFind(const char*, const char*, const bool, int*) { Unexpected(__func__); }
