#include "TypeDefs.h"
#include "Resample.h"
#include <catch_amalgamated.hpp>
#include <array>
#include <memory>
#include <type_traits>

namespace {

struct BitmapDeleter {
    void operator()(HBITMAP bitmap) const { DeleteObject(bitmap); }
};
using Bitmap = std::unique_ptr<std::remove_pointer_t<HBITMAP>, BitmapDeleter>;
using Pixels = std::array<DWORD, 9>;

constexpr std::array<DWORD, 4> sourcePixels = { 0x00102030, 0x00f06020, 0x0020d080, 0x00c040f0 };
constexpr Pixels lanczos8Pixels = {
    0x00102030, 0x00a54a25, 0x00ff741a,
    0x001a9565, 0x00926293, 0x00f632b3,
    0x0025ff99, 0x00817afd, 0x00ed00ff
};
constexpr Pixels trianglePixels = {
    0x00102030, 0x00a54a25, 0x00f05f20,
    0x001a9565, 0x00936393, 0x00cf4aaa,
    0x0020d080, 0x008a70ca, 0x00bf40f0
};

int customCalls;

double TriangleFilter(double x)
{
    ++customCalls;
    if (x < 0.0) {
        x = -x;
    }
    return x < 1.0 ? 1.0 - x : 0.0;
}

BITMAPINFO BitmapInfo(int width, int height)
{
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    return info;
}

bool HasSize(HBITMAP bitmap, int width, int height)
{
    BITMAP info = {};
    return GetObject(bitmap, sizeof(info), &info) == sizeof(info) && info.bmWidth == width && info.bmHeight == height;
}

// A memory DC with a 2x2 reference bitmap selected, and the 2x2 source bitmap.
struct ResampleFixture {
    HDC dc = nullptr;
    Bitmap reference;
    Bitmap source;
    HGDIOBJ oldBitmap = nullptr;

    ResampleFixture()
    {
        Globals.hndlProcessHeap = GetProcessHeap();
        dc = CreateCompatibleDC(nullptr);
        REQUIRE(dc != nullptr);
        BITMAPINFO const info = BitmapInfo(2, 2);
        void* referenceBits = nullptr;
        void* sourceBits = nullptr;
        reference.reset(CreateDIBSection(dc, &info, DIB_RGB_COLORS, &referenceBits, nullptr, 0));
        source.reset(CreateDIBSection(dc, &info, DIB_RGB_COLORS, &sourceBits, nullptr, 0));
        REQUIRE(reference);
        REQUIRE(source);
        REQUIRE(sourceBits != nullptr);
        oldBitmap = SelectObject(dc, reference.get());
        REQUIRE(oldBitmap != nullptr);
        REQUIRE(oldBitmap != HGDI_ERROR);
        memcpy(sourceBits, sourcePixels.data(), sizeof(sourcePixels));
    }
    ~ResampleFixture()
    {
        if (oldBitmap && oldBitmap != HGDI_ERROR) { SelectObject(dc, oldBitmap); }
        source.reset();
        reference.reset();
        if (dc) { DeleteDC(dc); }
    }
    template <size_t N>
    std::array<DWORD, N> Read(HBITMAP bitmap, int width, int height) const
    {
        std::array<DWORD, N> pixels = {};
        BITMAPINFO info = BitmapInfo(width, height);
        CHECK(GetDIBits(dc, bitmap, 0, static_cast<UINT>(height), pixels.data(), &info, DIB_RGB_COLORS) == height);
        return pixels;
    }
};

}

TEST_CASE_METHOD(ResampleFixture, "Resampling to the same size keeps the pixels", "[resample]")
{
    Bitmap const same(CreateResampledBitmap(dc, source.get(), 2, 2, STOCK_FILTER_LANCZOS8));
    REQUIRE(same);
    CHECK(HasSize(same.get(), 2, 2));
    CHECK(Read<4>(same.get(), 2, 2) == sourcePixels);
}

TEST_CASE_METHOD(ResampleFixture, "Every stock filter resamples, its wrapped variant alike", "[resample]")
{
    DWORD const filter = GENERATE(range(DWORD{ 0 }, DWORD{ STOCK_FILTERS }));
    Bitmap const resized(CreateResampledBitmap(dc, source.get(), 3, 3, filter));
    Bitmap const wrapped(CreateResampledBitmap(dc, source.get(), 3, 3, filter + STOCK_FILTERS));
    REQUIRE(resized);
    REQUIRE(wrapped);
    CHECK(HasSize(resized.get(), 3, 3));
    Pixels const pixels = Read<9>(resized.get(), 3, 3);
    CHECK(pixels == Read<9>(wrapped.get(), 3, 3));
    if (filter == STOCK_FILTER_LANCZOS8) {
        CHECK(pixels == lanczos8Pixels);
    } else if (filter == STOCK_FILTER_TRIANGLE) {
        CHECK(pixels == trianglePixels);
    }
}

TEST_CASE_METHOD(ResampleFixture, "A user filter equal to a stock filter gives the same result", "[resample]")
{
    customCalls = 0;
    Bitmap const stock(CreateResampledBitmap(dc, source.get(), 3, 3, STOCK_FILTER_TRIANGLE));
    Bitmap const custom(CreateUserFilterResampledBitmap(dc, source.get(), 3, 3, TriangleFilter, 1.0));
    REQUIRE(stock);
    REQUIRE(custom);
    CHECK(customCalls > 0);
    CHECK(Read<9>(stock.get(), 3, 3) == Read<9>(custom.get(), 3, 3));
}

TEST_CASE_METHOD(ResampleFixture, "The target size is clamped to 1..4096", "[resample]")
{
    Bitmap const small(CreateResampledBitmap(dc, source.get(), 0, 0, STOCK_FILTER_LANCZOS8));
    REQUIRE(small);
    CHECK(HasSize(small.get(), 1, 1));
    Bitmap const large(CreateResampledBitmap(dc, source.get(), 4097, 1, STOCK_FILTER_LANCZOS8));
    REQUIRE(large);
    CHECK(HasSize(large.get(), 4096, 1));
}

TEST_CASE_METHOD(ResampleFixture, "Invalid input fails with its error code", "[resample]")
{
    // The last error is read before an assertion can change it.
    HBITMAP result = CreateResampledBitmap(dc, nullptr, 1, 1, STOCK_FILTER_LANCZOS8);
    DWORD error = GetLastError();
    CHECK(result == nullptr);
    CHECK(error == E_INVALID_BITMAP);

    double const radius = GENERATE(-0.1, 16.1);
    result = CreateUserFilterResampledBitmap(dc, source.get(), 1, 1, TriangleFilter, radius);
    error = GetLastError();
    CHECK(result == nullptr);
    CHECK(error == E_UNABLE_TO_SET_FILTER);

    result = CreateUserFilterResampledBitmap(dc, source.get(), 1, 1, nullptr, 1.0);
    error = GetLastError();
    CHECK(result == nullptr);
    CHECK(error == E_UNABLE_TO_SET_FILTER);

    Bitmap const monochrome(CreateBitmap(2, 2, 1, 1, nullptr));
    REQUIRE(monochrome);
    result = CreateResampledBitmap(dc, monochrome.get(), 1, 1, STOCK_FILTER_LANCZOS8);
    error = GetLastError();
    CHECK(result == nullptr);
    CHECK(error == E_INVALID_BITMAP_DATA);
}

// ASan serves HeapAlloc itself and ignores the cap.
#ifndef __SANITIZE_ADDRESS__
TEST_CASE_METHOD(ResampleFixture, "A weight table that does not fit the heap fails the resampling", "[resample]")
{
    // Downsampling 4096 -> 4 with Lanczos8 needs a 512 KiB horizontal weight table; the
    // capped heap refuses it while the smaller horizontal buffers still fit.
    BITMAPINFO const wideInfo = BitmapInfo(4096, 1);
    void* wideBits = nullptr;
    Bitmap const wide(CreateDIBSection(dc, &wideInfo, DIB_RGB_COLORS, &wideBits, nullptr, 0));
    HANDLE const cappedHeap = HeapCreate(0, 0, 400 * 1024);
    REQUIRE(wide);
    REQUIRE(cappedHeap != nullptr);
    Globals.hndlProcessHeap = cappedHeap;
    HBITMAP const result = CreateResampledBitmap(dc, wide.get(), 4, 1, STOCK_FILTER_LANCZOS8);
    DWORD const error = GetLastError();
    Globals.hndlProcessHeap = GetProcessHeap();
    HeapDestroy(cappedHeap);
    CHECK(result == nullptr);
    CHECK(error == E_RESAMPLE_ERROR);
}
#endif
