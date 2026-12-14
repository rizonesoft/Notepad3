/*
  Resample

  Carlo Pallini, Dec. 2007

  Original Source: https://www.codeproject.com/Articles/22271/Plain-C-Resampling-DLL

  The following two functions allow quality resampling of true color bitmaps
  (1) CreateResampledBitmap
  (2) CreateUserFilterResampledBitmap
  Function (1) Creates a resampled bitmap (HBITMAP) given the original one , the new dimensions
  and the choosen filter (13 'default' filters are provided) (a HDC is needed too).
  Functon (2) accepts  a custom filter (a function pointer) and related radius to perform a similar
  task.
  In both cases, the new HBITMAP is returned on success (NULL on failure). When such a HBITMAP is
  no longer need,  call DeleteObject on it.


 * AKNOWLEDGMENTS:

  This work is based on the Libor Tinka's article "Image Resizing - outperform GDI+" that
  may be found at CodeProject:
  https://www.codeproject.com/KB/GDI-plus/imgresizoutperfgdiplus.aspx
  I've ported his original algo to 100% pure unmanaged C code.
  There are some modification and the resulting code (thought not optimized)
  is a bit faster than the original one.

  Dec. 17th 2007
*/

#include "TypeDefs.h"


/* Stock (i.e. already defined) filters */
inline constexpr int STOCK_FILTER_BELL               = 0x00000000;
inline constexpr int STOCK_FILTER_BOX                = 0x00000001;
inline constexpr int STOCK_FILTER_CATMULLROM         = 0x00000002;
inline constexpr int STOCK_FILTER_COSINE             = 0x00000003;
inline constexpr int STOCK_FILTER_CUBICCONVOLUTION   = 0x00000004;
inline constexpr int STOCK_FILTER_CUBICSPLINE        = 0x00000005;
inline constexpr int STOCK_FILTER_HERMITE            = 0x00000006;
inline constexpr int STOCK_FILTER_LANCZOS3           = 0x00000007;
inline constexpr int STOCK_FILTER_LANCZOS8           = 0x00000008;
inline constexpr int STOCK_FILTER_MITCHELL           = 0x00000009;
inline constexpr int STOCK_FILTER_QUADRATIC          = 0x0000000A;
inline constexpr int STOCK_FILTER_QUADRATICBSPLINE   = 0x0000000B;
inline constexpr int STOCK_FILTER_TRIANGLE           = 0x0000000C;

inline constexpr int STOCK_FILTERS                   = 0x0000000D;


/* Errors */
inline constexpr int E_INVALID_BITMAP                = 0x20000001;
inline constexpr int E_INVALID_BITMAP_DATA           = 0x20000002;
inline constexpr int E_UNABLE_TO_LOAD_BITMAP_BITS    = 0x20000003;
inline constexpr int E_UNABLE_TO_CREATE_BITMAP       = 0x20000004;
inline constexpr int E_INVALID_OUT_BITMAP_DATA      = 0x20000005;
inline constexpr int E_MEMORY_ERROR                  = 0x20000006;
inline constexpr int E_RESAMPLE_ERROR                = 0x20000007;
inline constexpr int E_UNABLE_TO_SET_BITMAP          = 0x20000008;
inline constexpr int E_UNABLE_TO_SET_FILTER          = 0x20000009;

HBITMAP CreateResampledBitmap(HDC hdc, HBITMAP hBmpSource, DWORD dwWidth, DWORD dwHeight, DWORD dwFilter);
HBITMAP CreateUserFilterResampledBitmap(HDC hdc, HBITMAP hBmpSource, DWORD dwWidth, DWORD dwHeight, double (*CustomFilterFunc)(double), double dRadius);

