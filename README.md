# Netsurf 3DS

Work in progress homebrew 3DS port of the lightweight [NetSurf web browser](https://www.netsurf-browser.org/).

# Installing

### FBI QR Code (Direct CIA Install on 3DS)

Open **FBI** on your 3DS → **Remote Install** → **Scan QR Code**:

| Standard CIA (New 3DS 124MB / Old 3DS 64MB) | HiMem CIA (Old 3DS 80MB / New 3DS 124MB) |
| :---: | :---: |
| ![NetSurf 3DS Standard CIA QR](https://github.com/Reqrefusion/netsurf-3ds/releases/latest/download/nsfb-cia-qr.png) | ![NetSurf 3DS HiMem CIA QR](https://github.com/Reqrefusion/netsurf-3ds/releases/latest/download/nsfb-himem-cia-qr.png) |
| [Download `nsfb.cia`](https://github.com/Reqrefusion/netsurf-3ds/releases/latest/download/nsfb.cia) | [Download `nsfb_himem.cia`](https://github.com/Reqrefusion/netsurf-3ds/releases/latest/download/nsfb_himem.cia) |

### Homebrew Launcher (`3DSX`)

Download the latest `nsfb.3dsx` (with embedded RomFS resources) from the [releases page](https://github.com/Reqrefusion/netsurf-3ds/releases) and place it in `/3ds/` on your SD card.

> Every push to `main` automatically builds `nsfb.cia`, `nsfb_himem.cia`, `nsfb.3dsx`, and updated FBI QR codes via GitHub Actions (`.github/workflows/build-cia.yml`).

## Why not use the default web browser?

Nintendo's 3DS browser is based on an old version of Apple's WebKit, and only supports SSL up to 1.1, which many websites are already dropping. Even among websites that it *can* load, it often hopelessly mangles them. It also doesn't support downloading anything but JPEG images to the SD card, which is unhelpful for downloading homebrew.

This port, while a work in progress, already supports SSL 1.2, and has the potential to be a much better option than the default browser as development continues.

## Why port NetSurf?

The 3DS (especially the original version) is a very slow, low-memory system (only 64MB is provided to most apps, something more like 80MB to HIMEM apps), so many modern web engines would require an obscene amount of modification to even start running on the handheld. 

This is where NetSurf comes in. It is a lightweight, super fast web browser that already can run on systems with memory requirements as low as 32MB. It has a minimal amount of dependencies, and even has a built-in "framebuffer" backend that doesn't require any external toolkits, and it has fairly good support for modern HTML and CSS standards given the constraints.

## What it can do:
- browse websites with up to SSL 1.2
- browse the SD card and open local text, html, and image files (go to file:///)
- html and css support
- Use the 80MB HiMem mode through `nsfb_himem.cia`

## What it might be able to do soon&trade;:

The NetSurf codebase contains some features that don't work yet on 3DS, but might work soon with further porting efforts.
- Font support (FreeType)
- super basic JavaScript support (via internal "duktape" library)
- SVG and WebP support (requires external libraries to be ported first)
- Webpage zoom (+/-)

Here are some things not in the code base, but are planned to be added:
- Downloading of files to the SD card (perhaps with a "save as" dialog)
- Additional 3DS-specific button controls

## Known issues
- SSL implementation is partially broken (i.e. you can visit SSL websites, but you can't view the SSL certificate information)
- some things (e.g. larger images) distort while scrolling.
- Text is often cut off or wraps incorrectly
- JavaScript support is disabled in the build process
- Support for several media types is disabled. (SVG, WebP)

## What it will probably never do:
NetSurf is a long way off from a Google Chrome replacement, and (given the processing and memory constraints) will never be close. Here are some things that people might ask about that are probably impossible:
- Playing HTML5/WebGL, Java, or Flash games
- Playing YouTube videos or streaming movies (even though NetSurf has experimental video support in the code).
- Loading and running complex Web 2.0 applications like Google Docs, VS Code, Discord, etc.
- super accurate website rendering on par with desktop and mobile phone browsers.

# Building 

Building requires a POSIX-like environment: Linux, or an MSYS2 shell on Windows. Native `cmd`/PowerShell builds are not supported.

You need the DevKitARM toolchain with libctru, citro2d, citro3d, etc. The build also compiles small host tools (`convert_image`, `convert_font`, `split-messages`, `xxd`), so the build machine needs a host C compiler (`cc` or `gcc`), `make`, `perl`, zlib and libpng development files. If libpng is installed in a non-standard prefix, make sure `pkg-config` can find it, or set `BUILD_LIBPNG_CFLAGS`/`BUILD_LIBPNG_LDFLAGS`.

You will also need the following 3DS libraries:

- 3ds-sdl
- 3ds-mbedtls
- 3ds-curl
- 3ds-libpng
- 3ds-libjpeg-turbo
- 3ds-libiconv
- 3ds-freetype (for future font support)

If 3ds-sdl is installed outside `$(DEVKITPRO)/portlibs/3ds`, point `SDL3DS_PKGCONFIG` at the directory containing its `sdl.pc` (normally `<prefix>/lib/pkgconfig`).

You will also need `makerom` ([link](https://github.com/3DSGuy/Project_CTR/releases)) in your `PATH` in order to build with CIA support. Set the variable `NOCIA` to prevent CIAs from being built. `3dsxtool` (required for building the 3dsx version) should be included with the 3DS build environment.

Ensure your environment has the `DEVKITARM` and `DEVKITPRO` variables set, and that DevKitARM's `bin` directory is in your `PATH` (you can probably do all of these things using a command like `source /etc/profile.d/devkit-env.sh`). In MSYS2, use POSIX-style paths such as `/c/devkitPro` and `/c/devkitPro/devkitARM`; do not use backslash-separated Windows paths in Make variables.

You should then be able to build NetSurf using the `make` command in the repository root. Use `make NOCIA=1` to prevent CIAs from being generated. Using multiple jobs (`-j <number of cpu cores>`) is recommended to speed up compilation.

On Windows, run `bash build-msys2.sh` from the MSYS2 shell. The script configures the UCRT64 host compiler and devkitARM paths used by this checkout. Use `NETSURF_DEVKITPRO` / `NETSURF_DEVKITARM` if devkitPro is installed outside `/opt/devkitpro`, and `NETSURF_DEVKIT_TOOLS` if the devkitPro tools are outside `/c/devkitPro/tools`.

## Special thanks

Thanks to the [NetSurf developers](https://www.netsurf-browser.org/) for making such an awesome lightweight and portable browser! Also thanks to [DevKitPro](https://devkitpro.org/) for making the 3DS homebrew toolchain and library ports.
