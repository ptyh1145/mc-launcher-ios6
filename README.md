# mc-launcher-ios6

Minecraft Java 版启动器，目标平台 **iPhone 4 / iPod touch 4（A4, armv7, iOS 5–6.1, 256–512MB）**。
越狱插件（deb/Cydia）形态，不联网下载，数据包（data pack）经 iFile 本地导入。

> 账号与会话的具体处理方式仅在源代码内部实现，本文档不作描述。

## 总体架构

```
┌─ App Shell (armv7s, min iOS 6.1, ldid 签 entitlements) ─────────────┐
│  main.c → dlopen libjvm.dylib → JNI_CreateJavaVM → 调 MC main      │
│  egl_bridge_ios.m   LWJGL2 GL 调用 → EAGLContext / OpenGL ES 1/2   │
│  input_bridge_v3.c  触摸 → Mouse/Keyboard 事件                     │
│  openal             声音（1.6.4 / 1.7.10 用 OpenAL）               │
└────────────────────────────────────────────────────────────────────┘
          │  dlopen
┌──────────▼─────────────────────────────────────────────────────────┐
│  JRE runtime（数据包内 runtime/jre/）                               │
│  ptyh1145/aarch32-port-jdk8u 分支 ios6-zero                        │
│  JDK8 HotSpot ZERO（解释器，无 JIT 权限需求）armv7 iOS6.1          │
│  libjvm.dylib: Mach-O arm_v7s, LC_VERSION_MIN_IPHONEOS 6.0 ✅ 已产出 │
│  二期：aarch32 JIT 变体（需 os_cpu/bsd_aarch32 移植 + JIT entitlement）│
└────────────────────────────────────────────────────────────────────┘
          │  classpath
┌──────────▼─────────────────────────────────────────────────────────┐
│  数据包 pack/（zip，iFile 导入，启动器解到 /Applications 级目录）    │
│  runtime/jre/  ← CI 的 j2re-image                                  │
│  mc/versions/1.6.4-opt/  json + 优化 jar（8×8 贴图/删背景/动画冻结）│
│  mc/assets/legacy、mc/libraries/、mc/mods/（SlashBlade+lowmem164） │
│  mc/options.txt（viewDistance2 等降级配置）                         │
└────────────────────────────────────────────────────────────────────┘
```

## 实测内存数据（桌面 JVM 同配置验证）
| 场景 | live heap |
|---|---|
| 1.6.4+Forge+SlashBlade 标题 | 70 MB |
| 世界内（viewDistance 2 + 8×8 贴图）| **87–110 MB** → iPhone4(512MB, 堆~160MB) ✅ / iPodT4(256MB) △贴线 |

## 目录
- `tools/ios-cc`, `tools/ios-cxx` — armv7s/iOS6.1 独立交叉 wrapper（从 jdk8 CI 脚本提取；`-arch armv7s` 只是 Mach-O 标签，A4 安全代码生成靠 `-march=armv7-a -mcpu=cortex-a8 -mfpu=vfp3-d16`）
- `entitlements/launcher.entitlements` — **`dynamic-codesigning`**（W+X mmap/JIT，机制同 sqmrak/yozora）+ `no-sandbox`（越狱 deb 数据包随意读写）+ `platform-application`
- `shell/pojav-ref/` — PojavLauncher iOS 的壳层 C/ObjC 全套（JavaLauncher.c、egl_bridge_ios.m、input_bridge_v3.c 等），arm64 版源码，需改 armv7s+min6.1
- `lwjgl-ref/boardwalk/` — Boardwalk JNI 参考；`lwjgl-ref/pojav-android/` — Pojav Android 侧 egl_bridge 参考
- `datapack/` — 数据包格式与打包脚本
- `docs/` — 架构与移植笔记

## 构建（CI，无 Mac 依赖）
- JRE：`ptyh1145/aarch32-port-jdk8u` `ios6-zero` 分支 GH Actions（macos-15-intel + 自备 iPhoneOS6.1 SDK，`build-zero-ios6-v3.sh`，结果回推 `ci-results` 分支免 token 读取）
- Shell/LWJGL natives：本仓库后续加同款 workflow，用 `tools/ios-cc`
- 签名：`ldid -Sentitlements/launcher.entitlements <binary>`（越狱分发，不走 App Store）

## 关键经验（踩过的坑）
- iOS6.1 SDK 的 tbd 是 `platform: (null)`，Xcode15/16 ld64 拒收 → sed 成 `platform: ios`；libc/libm/pthread/dl 需 alias tbd
- SDK 无 `sys/proc_info.h`、`crt_externs.h`、`libproc.h`、`net/route.h`、`objc/objc-runtime.h` → 守卫/桩（见 jdk8 仓库脚本 [2g]–[2l]）
- `_NSGetEnviron` 在 C++ 里必须 `extern "C"`（tbd 导出 `__NSGetEnviron`）
- armv7 JIT 并发编译会崩（yozora 教训）→ 二期 JIT 变体须串行编译
- SDK 无 libc++ 头 → 从宿主 macOS SDK `-isystem` 借头文件
