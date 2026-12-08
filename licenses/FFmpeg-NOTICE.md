# FFmpeg notice

VOID PLAYER's native Lua executable incorporates FFmpeg 9.1 libraries, built by the pinned vcpkg baseline in `vcpkg-configuration.json`.

The build uses the FFmpeg `avcodec`, `avformat`, `swresample` and `swscale` components. The vcpkg manifest disables default features and does not enable FFmpeg's GPL or nonfree features. FFmpeg is licensed primarily under LGPL version 2.1 or later; see [FFmpeg's legal page](https://www.ffmpeg.org/legal.html) and the accompanying `FFmpeg-COPYING.LGPLv2.1`.

Because VOID PLAYER statically links these libraries, a distributable native build must be accompanied by the matching LGPL relinking materials: the exact FFmpeg source used by the build (including vcpkg patches), the static FFmpeg libraries and the application's relocatable object files, plus the build information. The manual Windows and Linux workflows publish these materials as a separate compliance artifact. Do not publish or distribute the native executable without its corresponding compliance materials.

The application remains under its own project license; this notice does not change the license of independent VOID PLAYER source files. This is a technical attribution and packaging note, not legal advice.

Before public distribution, the project's own license/EULA must also permit users to modify the combined work for their own use and reverse-engineer it for debugging those modifications, as required by LGPLv2.1 section 6. The project license is currently marked as to be defined, so maintainers must resolve that before releasing this statically linked build. The 90-day Actions compliance artifact is only a CI handoff. Before publishing a release, mirror the matching archive to a permanent location alongside the executable and keep it available for the full distribution period. Consult qualified legal advice if needed.
