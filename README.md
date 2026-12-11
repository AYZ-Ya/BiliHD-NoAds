# BiliHD-NoAds

面向越狱 iPad 的 Bilibili HD 插件，用于过滤带广告标记的推广卡片，并抑制部分商业开屏广告。

**推荐版本：[`v0.1.1`](https://github.com/AYZ-Ya/BiliHD-NoAds/releases/tag/v0.1.1)**

## 兼容性

已在 Bilibili HD **3.71.0**（`tv.danmaku.bilibilihd`）、**iOS 14.3 / Taurine / libhooker** 环境使用。安装包采用传统越狱布局（rootful），内含 ARM64 动态库。包元数据最低要求 iOS 14.0；其他 App 版本、iOS 版本及 rootless 环境未经验证。

| 广告位置 | 0.1.1 的处理范围 |
| --- | --- |
| 视频页推广卡片 | 过滤经 `NSJSONSerialization` 解析、且符合广告字段判定的列表元素 |
| 商业开屏 | 限制已知开屏资源路径的部分读取，并抑制启动时已加载的相关视图控制器 |
| 播放页右侧横幅 | 仍可能出现，0.1.1 未实现独立横幅拦截 |

## 安装与卸载

1. 从 [Releases](https://github.com/AYZ-Ya/BiliHD-NoAds/releases) 下载 `com.codex.bilinoads_0.1.1_iphoneos-arm.deb`。
2. 将包传到 iPad，在越狱环境中以管理员权限执行 `dpkg -i com.codex.bilinoads_0.1.1_iphoneos-arm.deb`。也可使用支持本地 `.deb` 的包管理器安装。
3. 完全退出并重新打开 Bilibili HD，使插件随新进程加载。

卸载可在包管理器中移除 **BiliNoAds**，或以管理员权限执行 `dpkg -r com.codex.bilinoads`，然后重启 App。如安装后卡在启动页，先通过包管理器卸载，再重新打开 App 确认是否恢复。

## 实现

- `BiliNoAds.c` 通过 Objective-C Runtime 替换选定方法。JSON 过滤识别 `is_ad`、`ad_info` 等字段，只在数组中移除命中的条目。
- 开屏资源拦截处理 `NSFileManager` 对 `Documents/Resource/` 和 `Documents/com.bilibili.bbad/topview/` 下路径的部分查询和读取。插件不会主动删除缓存，也不会清空普通视频封面与推广素材共用的图片缓存。
- `BiliNoAds.plist` 将插件的加载目标限定为 Bilibili HD。`control` 保存 Debian 包元数据和依赖声明。

## 从源码构建

以下命令按 macOS 上的 Xcode iPhoneOS SDK、`ldid` 与 `dpkg-deb` 工具链编写。源码构建流程尚未在当前发布环境端到端验证。需要安装与实测版本一致的包时，请使用 Release 附件。

```sh
xcrun --sdk iphoneos clang -arch arm64 -miphoneos-version-min=14.0 \
  -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" -std=c11 -dynamiclib \
  -install_name /Library/MobileSubstrate/DynamicLibraries/BiliNoAds.dylib \
  BiliNoAds.c -lobjc -o BiliNoAds.dylib
ldid -S BiliNoAds.dylib

pkgroot=$(mktemp -d)
tweakdir="$pkgroot/Library/MobileSubstrate/DynamicLibraries"
mkdir -p "$pkgroot/DEBIAN" "$tweakdir"
install -m 0644 control "$pkgroot/DEBIAN/control"
install -m 0755 BiliNoAds.dylib "$tweakdir/"
install -m 0644 BiliNoAds.plist "$tweakdir/"
dpkg-deb --root-owner-group -Zxz --build "$pkgroot" \
  com.codex.bilinoads_0.1.1_iphoneos-arm.deb
```

## 反馈

请在 [Issues](https://github.com/AYZ-Ya/BiliHD-NoAds/issues) 提供 App、iOS、越狱工具和插件版本，并注明问题是开屏、视频页推广卡片还是播放页右侧横幅。插件日志位于 App 数据容器的 `Documents/BiliNoAds.log`，写入失败时回退到 `/tmp/BiliNoAds.log`。分享日志前请移除账号信息、设备标识和会话凭据。

这是独立的第三方项目，与哔哩哔哩无关联。历史版本状态见 [CHANGELOG.md](CHANGELOG.md)。
