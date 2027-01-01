# UtilAssetsIntegrity

用于检查 GoldSrc StudioModel、BSP 地图文件和索引色 BMP 图像的 Windows x86 工具 DLL。
源码来自 [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv/tree/main/PluginLibs/UtilAssetsIntegrity)，
保留 `CreateInterface("UtilAssetsIntegrityAPI_001", ...)` 的既有虚表槽位和结果布局。
Studio 校验已修正边界错误并补充结构与动画检查，详见[校验更新](docs/studio-validation.md)。

## 构建与测试

需要 Windows、Visual Studio 2022 的 C++ 桌面开发组件和 Windows SDK、CMake 3.21 以上、Git。
首次配置自动获取固定版本的 MetaHook SDK、FreeImage、ScopeExit。仅使用 MetaHook 的 SDK，不构建启动器。

```bat
scripts\build-UtilAssetsIntegrity-x86-Release.bat
scripts\build-UtilAssetsIntegrity-x86-Debug.bat
```

脚本依次配置、构建、运行 CTest、安装，并对安装目录重复 DLL 加载与接口测试。
构建结果位于 `build/x86/<Configuration>`，安装结果位于 `install/x86/<Configuration>`。
测试无需启动游戏。

可通过 CMake 参数或同名环境变量指定 `METAHOOK_SOURCE_PATH`、`FREEIMAGE_SOURCE_PATH`、
`SCOPEEXIT_SOURCE_PATH`。CMake 缓存参数优先于环境变量，外部源码树保持只读。
详见[构建说明](docs/build.md)。

## 安装与调用

将安装结果中的 `svencoop` 目录覆盖到游戏的同名 mod 目录。
`UtilAssetsIntegrity.dll` 和 PDB 位于 `svencoop/metahook/dlls`；FreeImage 位于其 `FreeImage`
子目录，Release 使用 `FreeImage.dll`，Debug 使用 `FreeImaged.dll`。
加载前，宿主需要将 FreeImage 目录加入 DLL 搜索范围，或先加载对应的运行库。

公共头文件位于仓库的 `include/Interface/IUtilAssetsIntegrity.h`（不随发布压缩包分发），
调用方还需 MetaHook SDK 的 `interface.h`。从 DLL 的 `CreateInterface` 请求
`UTIL_ASSETS_INTEGRITY_INTERFACE_VERSION`。
返回对象由 DLL 持有，使用期间保持 DLL 已加载，不要删除该对象。

- `CheckStudioModel` 检查原有 IDST/IDSQ、版本 10 的模型格式。
- `CheckAndNormalizeStudioModel` 对可写副本做同样的检查，并修复丢失帧数、或插值前瞻会越过保留结构的最后一段动画，详见
  [加载副本](docs/studio-validation.md#optional-load-copy)。仅在校验成功后使用副本。调用该方法时需同步部署配套的 DLL。
- `CheckStudioSequenceGroup` 依据主模型检查 IDSQ 文件的动画数据。原版序列组文件需要
  最后一帧的插值前瞻读取越过文件末尾，因此允许其最多越过
  `UTIL_ASSETS_INTEGRITY_SEQUENCE_GROUP_TAIL_BYTES` 字节；对序列组做动画的调用方需在数据后保留同样多的零字节。
- `CheckBSP` 按调用方给出的 lump 布局（GoldSrc 或 Blue Shift），在引擎解析之前检查版本 30 的
  地图文件：lump 范围、所有交叉引用、光照采样、可见性行和节点图。`MaxLeafs` 以调用方的 PVS
  容量限制叶子数。详见 [BSP 校验](docs/bsp-validation.md)。
- `CheckAndNormalizeBSP` 校验可写副本，将使用外部 WAD 纹理的非湍流特殊面上不完整的光照贴图标为缺失。
  两种引擎模式都可将世界模型不使用且指向可见性数据末尾的叶子偏移改为 `-1`，详见[加载副本](docs/bsp-validation.md#optional-load-copy)。
  对于没有面的节点，若起始面索引超过面总数，则将该索引清零。
  同时修正特定触发器纹理的尺寸、调色板计数和光照偏移，以及没有面引用的末尾无效边。仅在校验成功后使用副本。调用该方法时需同步部署配套的 DLL。
- `Check8bitBMP` 使用 FreeImage 的索引色分类检查图像，传入结果对象时应用
  `MaxWidth`、`MaxHeight` 和 `MaxSize` 限制。
- `MaxSize` 指解码后的像素数量，三项限制默认为零，检查非空图像前需要设置；
  传入空结果指针时跳过尺寸限制。
- 失败通过 `UtilAssetsIntegrityCheckReason` 和结果对象的 `ReasonStr` 返回。
  校验边界见[工程概览](memory/project_overview.md)。

## CI 与发布

main push、PR 和手动触发执行 x86 Release 构建测试，`v*` 标签触发发布。
仅将安装目录中的运行时 `svencoop/` 目录打包为 `UtilAssetsIntegrity-windows-x86.7z`，
保留该顶层目录，上传前执行 `7z t` 校验。

## 许可证

模块沿用原始 [MIT 许可证](LICENSE)。依赖保留各自上游仓库中的版权与许可证声明，
其固定版本见 `cmake/Dependencies.cmake`。
