# Shell 移植笔记（pojav-ref → armv7s/iOS6.1）

来源：PojavLauncher_iOS-16-openjdk 的 `Natives/`（arm64 / iOS14+）。目标：armv7s、min iOS 6.1、ZERO JDK8。

## 各文件状态与改动点
| 文件 | 用途 | 移植评估 |
|---|---|---|
| `JavaLauncher.c` | dlopen libjvm → `JNI_CreateJavaVM` → 找 MC main | ✅ 核心，逻辑平台无关；路径改数据包布局；JVM 选项加 `-XX:+UseSerialGC` 等 |
| `main.c` | 入口 | 需并入 UIKit 生命周期（yozora：**JIT 相关预留要在 UIKit 之前做**，二期） |
| `egl_bridge_ios.m` | LWJGL GL 调用 → EAGLContext | 🔶 核心硬仗；armv7 上 iOS6 用 OpenGL ES 1.1/2.0 + CAEAGLLayer（无 GLKit 自动相机矩阵需求，1.6.4 固定管线为主） |
| `input_bridge_v3.c` | 触摸→Mouse/Keyboard | ✅ 结构平台无关，回调挂 UIWindow/UIView（iOS6 无 `UIKit/OpenGLES` 差异问题） |
| `utils.c/log.m` | 路径/日志 | ✅ 基本直用 |
| `AppDelegate.m / ViewController.m / UILauncher.m / Info.plist` | UI 骨架 | 🔶 min iOS 6.1 改 storyboard 方式（iOS6 支持箭头导航/自动布局旧 API），或手写 frame |
| `CMakeLists.txt` | 参考构建 | 换成 Makefile + `tools/ios-cc`（CI 用） |

## 链接要点
- `ldid -S../entitlements/launcher.entitlements out`（越狱签名）
- 链接 libjvm.dylib 需 `-Wl,-U,__tlv_bootstrap -Wl,-U,__tlv_atexit …`（同 jdk8 脚本的 IOS61_UNDEF）
- libjvm.dylib 是 `arm_v7s` Mach-O、`LC_VERSION_MIN_IPHONEOS 6.0`——App 主二进制必须同 tag 同 min，否则 dyld 拒载
- iOS6 的 dyld 加载自定义 dylib 无缓存放心；ZERO 无 JIT，无 W+X 依赖

## 音频
1.6.4 用 OpenAL（paulscode + lwjgl openal）。需 armv7 openal-soft（或 iOS 自带 OpenAL.framework —— iOS6 SDK 有系统 OpenAL，优先用系统的，paulscode 兼容 LWJGL 的 AL 接口需要 lwjgl 的 openal natives 桥）。
