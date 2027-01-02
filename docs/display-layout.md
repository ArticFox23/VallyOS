# VALLYOS display and layout work

## Source review

VALLYOS is written primarily in freestanding C with assembly entry and context switching code. UEFI GOP supplies the current framebuffer dimensions, stride, pixel format and base address. The kernel uses physical pixels, with coordinates starting at the upper left. The GOP interface is located at boot. No runtime video mode switching is exposed by the current display API.

The framebuffer renderer provides rectangles, lines, circles and bitmap text. Its antialiased text routine samples the built-in bitmap glyphs at twice their base size. The window manager in `kernel/main.c` builds a client view by offsetting the framebuffer base while retaining the physical scanline stride. Pointer input is polled in screen coordinates and must be translated for client hit testing.

The desktop draws its wallpaper from bundled resources and arranges icons in a grid above the taskbar. The top bar is 42 pixels high and the taskbar is 40 pixels high at the current layout. Window chrome, Settings and Start are drawn by the kernel. Keyboard input provides navigation keys and characters. The memory manager allocates physical pages. The framebuffer renderer can allocate a render buffer and a presented buffer and copy changed pixels to the display. These buffers consume memory proportional to the framebuffer size.

## Work in progress

`kernel/ui_scale.h` defines supported percentages, integer conversion from logical units and shared desktop grid geometry. Desktop drawing and hit testing use the same grid at the default 100 percent scale. This preserves current layout while establishing the conversion boundary.

The scale is currently fixed at 100 percent. Application content, fonts, icons, bars and windows still contain physical dimensions. A selectable global scale, confirmation timer, persistent preferences and Display page require further integration. Video mode changes and orientation are unavailable in the current runtime interface.

## Verification

The source changes require a build and boot check. The requested resolution and scale matrix has not yet been verified. In particular, check client coordinate conversion, desktop hit testing and window boundaries at each supported resolution before enabling scale selection.
