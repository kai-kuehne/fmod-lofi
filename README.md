# fmod-lofi

> A tiny FMOD plugin example that shows how to wrap standalone DSP code in a thin FMOD integration layer.

`lofi.c` and `lofi.h` contain the effect itself. `fmod_lofi.c` and `fmod_lofi.h` make that effect available to FMOD.

The point of this repo is not the lo-fi effect. The point is showing how little code you need to expose standalone DSP to FMOD, so you can shape sound dynamically in-game instead of baking everything into your assets upfront.

## What This Is

- A small, working FMOD DSP plugin example.
- A clean split between host-agnostic DSP and FMOD glue code.
- A local source build with `make`.

## What This Is Not

- Not an SDK.
- Not a framework.
- No vendored FMOD files.
- No prebuilt binaries.
- No CI or release automation.

## Files

- `lofi.c`, `lofi.h`: standalone lo-fi DSP.
- `fmod_lofi.c`, `fmod_lofi.h`: FMOD integration layer.
- `Makefile`: local build for the current platform.

## Requirements

- `make`
- A local C compiler
- FMOD Engine headers

Windows builds are supported via MSYS2/MinGW.

## Setup

1. Download FMOD Engine.
2. Extract it into this repository.
3. Rename the extracted directory to `fmodstudioapi`.
4. Run `make`.

The build expects FMOD headers here:

```text
fmodstudioapi/api/core/inc
```

If you download the Linux package, that usually means extracting `fmodstudioapi*.tar.gz` into this repository and renaming the extracted directory to `fmodstudioapi`.

## Build

```sh
make
```

This builds the plugin for your current platform in the repository root.

Useful commands:

```sh
make help
make clean
```

Expected output names:

- Linux: `libfmod_lofi.so`
- macOS: `libfmod_lofi.dylib`
- Windows: `fmod_lofi.dll`

## Using The Plugin

Copy the built plugin into the `Plugins` folder of your FMOD Studio installation. The effect will then appear in the effects list where you can add it to any event or bus chain and tweak its parameters in real time.

To load the plugin from code instead:

```c
FMOD_System_LoadPlugin(system, "libfmod_lofi.dylib", &handle, 0);
```

The exported FMOD plugin entry point lives in `fmod_lofi.c`, while the actual effect processing lives in `lofi.c`.

## Parameters

- `Drive`: soft saturation amount.
- `Tone`: low-pass filter brightness.
- `Wobble Depth`: pitch wobble depth.
- `Wobble Rate`: wobble speed.
- `Noise`: vinyl-style noise level.
- `Mix`: dry/wet blend.

## License

GPLv3. See [LICENSE](LICENSE).
