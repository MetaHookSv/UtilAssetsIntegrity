# UtilAssetsIntegrity

A Windows x86 utility DLL for checking GoldSrc StudioModel assets, BSP brush files and indexed-color BMP images.
Originally part of [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv/tree/main/PluginLibs/UtilAssetsIntegrity).

The initial migration preserved the original behavior. Studio validation has since
been hardened; see [the validation update](docs/studio-validation.md). The
`UtilAssetsIntegrityAPI_001` interface retains its existing vtable slots and result layouts. See
[中文说明](README.zh-CN.md) and [build details](docs/build.md).

## Build and test

Requirements: Windows, Visual Studio 2022 with the C++ desktop workload and Windows SDK,
CMake 3.21 or newer, and Git. The first configure downloads pinned MetaHook SDK,
FreeImage and ScopeExit sources.
MetaHook's launcher and ScopeExit's examples are not built.

```bat
scripts\build-UtilAssetsIntegrity-x86-Release.bat
scripts\build-UtilAssetsIntegrity-x86-Debug.bat
```

Each script configures, builds, runs CTest, installs, and repeats the public-interface
smoke tests against the installed DLLs. Output is under `build/x86/<Configuration>`
and `install/x86/<Configuration>`. Tests dynamically load the DLL, obtain its factory,
and check StudioModel, BMP and BSP behavior without running a game.

Local source trees can override automatic downloads through CMake cache arguments or
environment variables. Explicit source trees are read-only inputs; CMake cache arguments
take precedence. For example:

```bat
scripts\build-UtilAssetsIntegrity-x86-Release.bat "-DMETAHOOK_SOURCE_PATH=D:/MetaHookSv-org/MetaHook" "-DFREEIMAGE_SOURCE_PATH=D:/MetaHookSv/thirdparty/FreeImage" "-DSCOPEEXIT_SOURCE_PATH=D:/MetaHookSv/thirdparty/ScopeExit"
```

A direct CMake build can set `BUILD_TESTING=OFF`; the convenience scripts require tests to be enabled.

## Install and use

The installed layout is:

```text
svencoop/metahook/dlls/UtilAssetsIntegrity.dll
svencoop/metahook/dlls/UtilAssetsIntegrity.pdb
svencoop/metahook/dlls/FreeImage/FreeImage.dll   (FreeImaged.dll for Debug)
```

Copy the installed `svencoop` directory over the game's mod directory. The host must
make the FreeImage directory available to the Windows DLL loader before loading
`UtilAssetsIntegrity.dll`, as MetaHook's dependency search setup does.

Consumers include the repository's `include/Interface/IUtilAssetsIntegrity.h` (headers are
not shipped in the release archive) plus the MetaHook SDK's `interface.h`, load
the DLL and request `UTIL_ASSETS_INTEGRITY_INTERFACE_VERSION` from its `CreateInterface`
factory. The returned instance is a singleton owned by the DLL. Keep it loaded while
using the interface and do not delete the instance.

- `CheckStudioModel` accepts the existing IDST/IDSQ model formats, version 10.
- `CheckAndNormalizeStudioModel` does the same on a writable copy and repairs a last
  animation span that lost its frame count or whose interpolation would read past the
  kept structure; see
  [the load copy](docs/studio-validation.md#optional-load-copy). Use the copy only on
  success. Deploy the matching DLL when calling this method.
- `CheckStudioSequenceGroup` checks an IDSQ file's animation against its main model.
  It accepts the last frame's interpolation read up to
  `UTIL_ASSETS_INTEGRITY_SEQUENCE_GROUP_TAIL_BYTES` past the group, as stock group
  files need; callers that animate the group keep that many zeroed bytes after it.
- `CheckBSP` checks a version 30 brush file in the given lump layout (GoldSrc or Blue
  Shift) before an engine parses it: lump ranges, every cross-reference, light samples,
  visibility rows and the node graphs. `MaxLeafs` bounds the leaf count with the
  caller's PVS capacity. See [BSP validation](docs/bsp-validation.md).
- `CheckAndNormalizeBSP` validates a writable copy and marks incomplete lightmaps on
  non-turbulent special WAD faces as absent. It also clears end-of-lump visibility
  offsets on leaves outside the world as described above in [BSP validation](docs/bsp-validation.md#optional-load-copy).
  It clears out-of-range face offsets on nodes with no faces and repairs specific
  trigger texture and lightmap records and an invalid last edge that no face uses.
  Use the copy only on success. Deploy the matching DLL when calling this method.
- `Check8bitBMP` checks for FreeImage's indexed-color classification and applies
  `MaxWidth`, `MaxHeight` and `MaxSize` when a result object is supplied.
- `MaxSize` is the decoded pixel count, not the input file size. All three limits
  default to zero; set them before checking a nonempty image. Passing a null result
  pointer skips the size limits.
- A failed check returns a `UtilAssetsIntegrityCheckReason` and fills `ReasonStr`
  when a result object is supplied. The migration retains the original checks;
  see [the project overview](memory/project_overview.md) for their boundaries.

## Builds and releases

GitHub Actions builds and tests x86 Release for main pushes, pull requests and manual
runs. Tags matching `v*` create a release. Only the runtime `svencoop/` tree from the
installed directory is packaged as `UtilAssetsIntegrity-windows-x86.7z`, preserving its
top-level directory, and verified with `7z t`.

## License

The module retains MetaHookSv's [MIT license](LICENSE). Dependencies retain their own
copyright and license notices in their upstream repositories, pinned in
`cmake/Dependencies.cmake`.
