#include "WindowEffects.h"
#include <windows.h>

namespace aura
{
namespace
{
    // API no documentada de user32; es la que funciona con ventanas "layered" sin marco
    struct AccentPolicy { int state; int flags; unsigned int gradient; int animation; };
    struct CompositionData { int attribute; void* data; SIZE_T size; };
    using SetCompositionFn = BOOL (WINAPI*) (HWND, CompositionData*);
    using RtlGetVersionFn = LONG (WINAPI*) (OSVERSIONINFOW*);

    DWORD windowsBuild()
    {
        OSVERSIONINFOW info {};
        info.dwOSVersionInfoSize = sizeof (info);
        if (auto ntdll = GetModuleHandleW (L"ntdll.dll"))
            if (auto fn = reinterpret_cast<RtlGetVersionFn> (GetProcAddress (ntdll, "RtlGetVersion")))
                fn (&info);
        return info.dwBuildNumber;
    }
}

void applyBackdrop (void* nativeHandle)
{
    auto user32 = GetModuleHandleW (L"user32.dll");
    if (user32 == nullptr || nativeHandle == nullptr)
        return;
    auto fn = reinterpret_cast<SetCompositionFn> (GetProcAddress (user32, "SetWindowCompositionAttribute"));
    if (fn == nullptr)
        return;

    // Windows 11: Acrylic (4). Windows 10: Blur Behind (3), porque allí Acrylic arrastra con lag.
    const bool win11 = windowsBuild() >= 22000;
    AccentPolicy accent { win11 ? 4 : 3, 0, 0x40201A1A /* AABBGGRR */, 0 };
    CompositionData data { 19 /* WCA_ACCENT_POLICY */, &accent, sizeof (accent) };
    fn (static_cast<HWND> (nativeHandle), &data);
}

void applyRoundedRegion (void* nativeHandle, int logicalRadius)
{
    auto hwnd = static_cast<HWND> (nativeHandle);
    RECT r {};
    if (hwnd == nullptr || ! GetWindowRect (hwnd, &r))
        return;

    HDC dc = GetDC (hwnd);
    const int dpi = dc != nullptr ? GetDeviceCaps (dc, LOGPIXELSX) : 96;
    if (dc != nullptr)
        ReleaseDC (hwnd, dc);

    const int diameter = MulDiv (logicalRadius * 2, dpi, 96);
    // El sistema pasa a ser dueño de la región: no hay que borrarla
    SetWindowRgn (hwnd, CreateRoundRectRgn (0, 0, r.right - r.left + 1, r.bottom - r.top + 1, diameter, diameter), TRUE);
}
}
