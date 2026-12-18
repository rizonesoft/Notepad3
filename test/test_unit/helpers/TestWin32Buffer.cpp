#include "Helpers.h"
#include <catch_amalgamated.hpp>
#include <algorithm>

namespace {

// AddressSanitizer serves HeapAlloc itself, so HeapWalk sees no block; it reports a double free on its own.
#ifdef __SANITIZE_ADDRESS__
constexpr int walkedBlock = 0;
#else
constexpr int walkedBlock = 1;
#endif

int LiveHeapBlocks(HANDLE heap)
{
    int count = 0;
    PROCESS_HEAP_ENTRY entry = {};
    while (HeapWalk(heap, &entry)) {
        if (entry.wFlags & PROCESS_HEAP_ENTRY_BUSY) { ++count; }
    }
    return count;
}

bool UseHeapMemPtr(bool leaveEarly)
{
    HeapMemPtr<char[]> const buffer(static_cast<char*>(AllocMem(16, HEAP_ZERO_MEMORY)));
    if (!buffer || leaveEarly) { return false; }
    buffer[0] = 'x';
    return true;
}

// Copies value as GetWindowTextW does: truncated to the capacity, returning the copied length.
int CopyTruncated(LPCWSTR value, LPWSTR buffer, int capacity)
{
    int const length = std::min<int>(static_cast<int>(wcslen(value)), capacity - 1);
    wmemcpy(buffer, value, static_cast<size_t>(length));
    buffer[length] = L'\0';
    return length;
}

// Copies value as GetFullPathNameW does: the length, or the required capacity when the buffer is too small.
DWORD CopyRequiredSize(LPCWSTR value, LPWSTR buffer, DWORD capacity)
{
    auto const length = static_cast<DWORD>(wcslen(value));
    if (capacity <= length) { return length + 1; }
    wmemcpy(buffer, value, length + 1);
    return length;
}

}

TEST_CASE("HeapMemPtr frees on every exit and not after release", "[helpers][memory]")
{
    HANDLE const processHeap = Globals.hndlProcessHeap;
    HANDLE const heap = HeapCreate(0, 0, 0);
    REQUIRE(heap != nullptr);
    Globals.hndlProcessHeap = heap;
    int const before = LiveHeapBlocks(heap);
    CHECK(UseHeapMemPtr(false));
    CHECK(LiveHeapBlocks(heap) == before);
    CHECK_FALSE(UseHeapMemPtr(true));
    CHECK(LiveHeapBlocks(heap) == before);
    HeapMemPtr<char[]> buffer(static_cast<char*>(AllocMem(16, HEAP_ZERO_MEMORY)));
    char* const released = buffer.release();
    CHECK(released != nullptr);
    CHECK_FALSE(buffer);
    CHECK(LiveHeapBlocks(heap) == before + walkedBlock);
    CHECK(FreeMem(released));
    CHECK(LiveHeapBlocks(heap) == before);
    Globals.hndlProcessHeap = processHeap;
    HeapDestroy(heap);
}

TEST_CASE("ReadRequiredSizeText sizes, retries and reports errors", "[helpers][win32buffer]")
{
    std::wstring text = L"unchanged";
    int calls = 0;
    std::wstring value = L"C:\\dir";
    auto const requiredSize = [&](LPWSTR buffer, DWORD capacity) {
        ++calls;
        return CopyRequiredSize(value.c_str(), buffer, capacity);
    };

    SECTION("a zero hint queries the size first") {
        CHECK(ReadRequiredSizeText(text, 0, requiredSize) == ERROR_SUCCESS);
        CHECK(text == L"C:\\dir");
        CHECK(calls == 2);
    }
    SECTION("an exact hint reads once") {
        CHECK(ReadRequiredSizeText(text, 7, requiredSize) == ERROR_SUCCESS);
        CHECK(text == L"C:\\dir");
        CHECK(calls == 1);
    }
    SECTION("a value that grows between calls is read again") {
        auto const growing = [&](LPWSTR buffer, DWORD capacity) {
            if (++calls == 2) { value = L"C:\\dir\\grown"; }
            return CopyRequiredSize(value.c_str(), buffer, capacity);
        };
        CHECK(ReadRequiredSizeText(text, 0, growing) == ERROR_SUCCESS);
        CHECK(text == L"C:\\dir\\grown");
        CHECK(calls == 3);
    }
    SECTION("a failure keeps the text and returns the last error") {
        CHECK(ReadRequiredSizeText(text, MAX_PATH, [](LPWSTR, DWORD) -> DWORD { SetLastError(ERROR_FILE_NOT_FOUND); return 0; }) == ERROR_FILE_NOT_FOUND);
        CHECK(text == L"unchanged");
        CHECK(ReadRequiredSizeText(text, MAX_PATH, [](LPWSTR, DWORD) -> DWORD { return 0; }) == ERROR_INVALID_DATA);
        CHECK(text == L"unchanged");
    }
    SECTION("a size that keeps growing gives up after three calls") {
        CHECK(ReadRequiredSizeText(text, MAX_PATH, [&calls](LPWSTR, DWORD capacity) { ++calls; return capacity + 1; }) == ERROR_INSUFFICIENT_BUFFER);
        CHECK(calls == 3);
        CHECK(text == L"unchanged");
    }
    SECTION("an embedded NUL is invalid data") {
        CHECK(ReadRequiredSizeText(text, MAX_PATH, [](LPWSTR buffer, DWORD) -> DWORD { wmemcpy(buffer, L"a\0b", 4); return 3; }) == ERROR_INVALID_DATA);
        CHECK(text == L"unchanged");
    }
}

TEST_CASE("ReadTruncatingText grows until the text fits", "[helpers][win32buffer]")
{
    std::wstring text = L"unchanged";
    int calls = 0;
    std::wstring const value = L"window text";
    auto const truncating = [&](LPWSTR buffer, int capacity) {
        ++calls;
        return CopyTruncated(value.c_str(), buffer, capacity);
    };

    SECTION("an exact or larger hint reads once") {
        size_t const hint = GENERATE(size_t{ 0 }, size_t{ 5 });
        CHECK(ReadTruncatingText(text, value.size() + hint, truncating) == ERROR_SUCCESS);
        CHECK(text == value);
        CHECK(calls == 1);
    }
    SECTION("a short hint reads again") {
        CHECK(ReadTruncatingText(text, value.size() - 3, truncating) == ERROR_SUCCESS);
        CHECK(text == value);
        CHECK(calls == 2);
    }
    SECTION("a failure keeps the text") {
        CHECK(ReadTruncatingText(text, 4, [](LPWSTR, int) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return 0; }) == ERROR_INVALID_WINDOW_HANDLE);
        CHECK(text == L"unchanged");
    }
    SECTION("a large hint and a zero hint") {
        CHECK(ReadTruncatingText(text, 1000, [](LPWSTR buffer, int capacity) { return CopyTruncated(L"0123456789", buffer, capacity); }) == ERROR_SUCCESS);
        CHECK(text == L"0123456789");
        CHECK(ReadTruncatingText(text, 0, [](LPWSTR buffer, int capacity) { return CopyTruncated(L"", buffer, capacity); }) == ERROR_SUCCESS);
        CHECK(text.empty());
    }
    SECTION("text that keeps growing gives up") {
        CHECK(ReadTruncatingText(text, 0, [](LPWSTR buffer, int capacity) { return CopyTruncated(L"text that keeps growing", buffer, capacity); }) == ERROR_INSUFFICIENT_BUFFER);
        CHECK(text == L"unchanged");
    }
}

TEST_CASE("ReadConvertedText sizes the conversion and keeps the text on failure", "[helpers][win32buffer]")
{
    std::wstring text = L"unchanged";
    int calls = 0;
    auto const convert = [&calls](DWORD flags, std::string_view input) {
        return [&calls, flags, input](LPWSTR buffer, int capacity) {
            ++calls;
            return MultiByteToWideChar(CP_UTF8, flags, input.data(), static_cast<int>(input.size()), buffer, capacity);
        };
    };
    std::string_view const utf8 = "a\xc3\xa4";
    CHECK(ReadConvertedText(text, utf8.size(), convert(0, utf8)) == ERROR_SUCCESS);
    CHECK(text == L"a\u00e4");
    CHECK(calls == 2);

    text = L"unchanged";
    CHECK(ReadConvertedText(text, 1, convert(MB_ERR_INVALID_CHARS, "\xff")) == ERROR_NO_UNICODE_TRANSLATION);
    CHECK(text == L"unchanged");
    CHECK(ReadConvertedText(text, 3, [](LPWSTR buffer, int) { return buffer ? 2 : 3; }) == ERROR_INVALID_DATA);
    CHECK(text == L"unchanged");

    calls = 0;
    CHECK(ReadConvertedText(text, 0, convert(0, "")) == ERROR_SUCCESS);
    CHECK(text.empty());
    CHECK(calls == 0);
}
