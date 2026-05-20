# 一键编译例程固件

本目录提供批量编译 `0_example` 下 CMake 例程的脚本。脚本会自动扫描带 `CMakePresets.json` 的工程，依次调用 CMake/Ninja 编译，并把生成的 `.elf` 转换为 `.hex` 和 `.bin`。

## 本地使用

进入 `0_example` 目录后双击：

```text
build_all_examples.bat
```

默认使用 `Release` preset，生成文件会放到：

```text
0_example/artifacts/firmware/Release
```

每个工程会单独生成一个目录，例如：

```text
0_example/artifacts/firmware/Release/I2C__i2c-aht20-temp-humi-project/
```

目录中包含：

- `.elf`
- `.hex`
- `.bin`
- `.map`，如果该工程生成了 map 文件

同时会生成一个总压缩包：

```text
0_example/artifacts/firmware/firmware-Release.zip
```

## 常用命令

只编译某一个工程：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File 0_example/tools/build_all_examples.ps1 -Preset Release -Include i2c-aht20
```

编译 Debug：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File 0_example/tools/build_all_examples.ps1 -Preset Debug
```

清理对应 preset 的 build 目录后重新编译：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File 0_example/tools/build_all_examples.ps1 -Preset Release -Clean
```

如果 CMake、Ninja 或 `arm-none-eabi-objcopy` 不在 PATH 中，可以手动指定：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File 0_example/tools/build_all_examples.ps1 `
  -CMakePath "C:\Program Files\JetBrains\CLion 2025.1.1\bin\cmake\win\x64\bin\cmake.exe" `
  -NinjaPath "C:\Program Files\JetBrains\CLion 2025.1.1\bin\ninja\win\x64\ninja.exe" `
  -ObjcopyPath "C:\Users\你的用户名\.eide\tools\gcc_arm\bin\arm-none-eabi-objcopy.exe"
```

## GitHub Actions

仓库中已经提供：

```text
.github/workflows/build-firmware.yml
```

触发方式：

- push 到 `main` 或 `master`
- 提交 Pull Request
- 手动运行 workflow
- 推送 `v*` tag，例如 `v1.0.0`

普通构建会上传 Actions artifact；如果是 `v*` tag，还会把 `firmware-Release.zip`、`.hex`、`.bin`、`.elf`、`.map` 上传到 GitHub Release。
