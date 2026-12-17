# 数据包（data pack）格式 v1

启动器本体不内置 MC；一个 zip 通过 iFile 拷入（如 `/var/mobile/DataPacks/`），启动器扫描导入、解包到固定目录。

## zip 布局
```
pack.zip
├─ pack.json                 # 清单：{"format":1,"name":"1.6.4-opt","mc":"1.6.4","java":["runtime"],"icon":"icon.png"}
├─ icon.png                  # 可选，启动器里显示
├─ runtime/
│   └─ jre/                  # aarch32-port-jdk8u ios6-zero 的 j2re-image 原样
│       ├─ lib/server/libjvm.dylib
│       ├─ lib/rt.jar
│       ├─ lib/libjava.dylib, libzip.dylib, libnio.dylib, libverify.dylib
│       └─ lib/jli/libjli.dylib
└─ mc/
    ├─ versions/1.6.4-opt/1.6.4-opt.json
    ├─ versions/1.6.4-opt/1.6.4-opt.jar        # 优化 jar（8×8贴图/无全景背景/动画冻结）
    ├─ assets/legacy/…                          # 离线资源（sounds 等可裁剪）
    ├─ libraries/…                              # lwjgl-armv7 natives 等
    ├─ mods/*.jar                               # SlashBlade、lowmem164
    ├─ saves/                                   # 可选，自带存档
    └─ options.txt                              # 降级渲染配置
```

## 导入规则
- 解包根 = `<dataDir>/packs/<pack.name>/`（`pack.json.name` 作目录名，重名导入覆盖）
- `runtime/jre` 只解一次并校验 `pack.json` 里记录的 libjvm 大小/版本；多包可共享同一 runtime（存 hash 索引）
- 沙盒外路径可用（`no-sandbox` entitlement），导入对话框直接指向 iFile 拷贝的任意路径
- 启动参数（offline 账号）：
  `-Xmx<按设备> -XX:+UseSerialGC -XX:TieredStopAtLevel=1 -Xverify:none`（iPhone4: 128–160m；iPodT4: 112m）
  `--username <用户输入> --accessToken 0 --userType legacy --assetsDir …/assets --assetIndex legacy --tweakClass cpw.mods.fml.common.launcher.FMLTweaker`

## 来源实例（已验证可跑的内容）
桌面端 `D:\.minecraft\versions\1.6.4-opt\`（json+jar+mods+options+saves 全齐，512MB/128MB 均启动验证）即数据包 `mc/` 层的母本；`E:\mc-dev\jdk8-ios6-artifact\libjvm.dylib` 是 runtime 层第一块已产出件。
