# Dark Mode and Rendering

When to read: Dark mode, rendering, theme-change redraw

- `src\DarkMode\` implements Windows 10/11 dark mode with undocumented `uxtheme.dll` exports (by ordinal) and `user32.dll`'s `SetWindowCompositionAttribute`. `_LoadDarkModeApi` looks them up with `GetProcAddress` after a build check, because a direct import of a missing ordinal would stop the loader on older Windows 10 builds; dark mode needs all of them. The only hook is `FixDarkScrollBar`, which patches comctl32's delay-load thunk for `OpenNcThemeData`.
- ARM64 defaults to `SC_TECHNOLOGY_DIRECTWRITERETAIN` in `src\Config\Config.cpp:LoadSettings`; its source comment records an Adreno/Windows 11 25H2 flicker workaround, not a general guarantee of flicker-free rendering. The ARM64 main window uses `WS_EX_COMPOSITED` in `src\Notepad3.cpp`; the ARM64 status bar deliberately omits it to avoid a nested compositor, so do not add it there to chase flicker. Users can override via `RenderingTechnology` / the View menu; assessing the workaround's effect requires testing on the affected hardware.
- `MsgThemeChanged()` wraps bar recreation, lexer reset, and restyling in `WM_SETREDRAW FALSE/TRUE`, then calls `RedrawWindow()` once. DarkMode's `RedrawWindow()` in `ListViewUtil.hpp` omits `RDW_ERASE`.
