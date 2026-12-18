// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Win32Buffer.h                                                               *
*   Reading Win32 text results into std::wstring                              *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once

#include "TargetVersion.h"
#include <windows.h>
#include <climits>
#include <cwchar>
#include <string>

// One template per family of Win32 functions that write text into a caller's buffer; the families differ in
// how they report the length and truncation. fill makes the call with (buffer, capacity), so a harness's
// macro redirection of the Win32 function still applies at the call site. Each template returns a Win32
// error and leaves output unchanged on failure.

inline DWORD Win32BufferLastError()
{
    DWORD const error = GetLastError();
    return error ? error : ERROR_INVALID_DATA;
}

// GetFullPathNameW, GetLongPathNameW, SearchPathW, GetCurrentDirectoryW, GetTempPathW: success returns the
// length without the terminator, a too small buffer the required capacity with it. A capacity of 0 starts
// with a size query (fill gets nullptr). An empty result is a failure.
template <typename Fill>
DWORD ReadRequiredSizeText(std::wstring& output, DWORD capacity, Fill fill)
{
    std::wstring buffer;
    for (int attempt = 0; attempt < 3; ++attempt) {
        buffer.resize(capacity);
        SetLastError(ERROR_SUCCESS);
        DWORD const length = fill(capacity ? buffer.data() : nullptr, capacity);
        if (!length) {
            return Win32BufferLastError();
        }
        if (length < capacity) {
            if (wcslen(buffer.c_str()) != length) {
                return ERROR_INVALID_DATA;
            }
            buffer.resize(length);
            output.swap(buffer);
            return ERROR_SUCCESS;
        }
        capacity = length; // the result can grow between the calls
    }
    return ERROR_INSUFFICIENT_BUFFER;
}

// GetWindowTextW, GetDlgItemTextW: return the copied length without the terminator and truncate without an
// error. lengthHint (GetWindowTextLengthW) can overstate or go stale, so a result that fills the buffer is
// read again into a larger one. An empty result is valid.
template <typename Fill>
DWORD ReadTruncatingText(std::wstring& output, size_t lengthHint, Fill fill)
{
    size_t capacity = lengthHint + 2; // a full buffer means possible truncation, so an exact fit needs a spare
    std::wstring buffer;
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (capacity > INT_MAX) {
            return ERROR_INSUFFICIENT_BUFFER;
        }
        buffer.resize(capacity);
        SetLastError(ERROR_SUCCESS);
        int const length = fill(buffer.data(), static_cast<int>(capacity));
        if (length <= 0) {
            DWORD const error = GetLastError();
            if (error != ERROR_SUCCESS) {
                return error;
            }
            output.clear();
            return ERROR_SUCCESS;
        }
        if (static_cast<size_t>(length) < capacity - 1) {
            buffer.resize(static_cast<size_t>(length));
            output.swap(buffer);
            return ERROR_SUCCESS;
        }
        capacity *= 2;
    }
    return ERROR_INSUFFICIENT_BUFFER;
}

// MultiByteToWideChar with an explicit input length: fill(nullptr, 0) returns the exact output length, which
// has no terminator, and the conversion must write that many. MultiByteToWideChar rejects a zero input
// length, so empty input gives an empty result without a call.
template <typename Fill>
DWORD ReadConvertedText(std::wstring& output, size_t inputLength, Fill fill)
{
    if (!inputLength) {
        output.clear();
        return ERROR_SUCCESS;
    }
    if (inputLength > INT_MAX) {
        return ERROR_INSUFFICIENT_BUFFER;
    }
    SetLastError(ERROR_SUCCESS);
    int const required = fill(nullptr, 0);
    if (required <= 0) {
        return Win32BufferLastError();
    }
    std::wstring buffer(static_cast<size_t>(required), L'\0');
    SetLastError(ERROR_SUCCESS);
    int const written = fill(buffer.data(), required);
    if (written != required) {
        return written ? ERROR_INVALID_DATA : Win32BufferLastError();
    }
    output.swap(buffer);
    return ERROR_SUCCESS;
}
