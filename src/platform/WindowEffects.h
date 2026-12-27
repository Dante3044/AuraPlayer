#pragma once

namespace aura
{
    // Blur/Acrylic nativo y esquinas redondeadas. nativeHandle = HWND.
    void applyBackdrop (void* nativeHandle);
    void applyRoundedRegion (void* nativeHandle, int logicalRadius);
}
