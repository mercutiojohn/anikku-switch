# Anikku Switch

**Nintendo Switch 上的独立追番客户端（homebrew）。** 基于 [AnikkuNX](https://github.com/DiGiTaLAnGeL92/AnikkuNX)（作者 DiGiTaLAnGeL92）fork，灵感来自 [Anikku](https://github.com/komikku-app/anikku) / [Aniyomi](https://github.com/aniyomiorg/aniyomi) 的源引擎：不需要电脑或服务器，Switch 直接访问站点，Aniyomi 的 Kotlin 扩展被移植成了 C++。

本项目是 GPL-3.0 的衍生作品，保留上游署名与许可（见 [许可与致谢](#许可与致谢)）。上游 README（英文 / 意大利文）见 [README.upstream.md](README.upstream.md)。

## 功能

- **番剧源**：意大利语（AnimeWorld、AnimeUnity、AnimeSaturn）、英语、中文、日语、西语、葡语、法语、德语、阿语、俄语、印尼语等约 180 个站点；首次启动时自选启用哪些源，之后可在 *设置 → 选择源* 修改。
- **播放器**：mpv + 硬件解码，HLS / 直链 MP4，外挂字幕与音轨，断点续播，自动下一集。
- **离线下载**：每集一个下载按钮，可见队列（一次一集，可暂停、重试），*已下载* 分区可离线观看。
- **收藏与历史**：保存在 SD 卡；启动时检查收藏里的新剧集（“+N” 角标）。
- **应用内更新**：从本仓库的 GitHub Release 检查、下载并替换 `.nro`，带 SHA-256 校验。
- **界面语言**：跟随主机语言，支持中文（简/繁）、英语、意大利语、西语、法语、德语、葡语、荷兰语、俄语、日语、韩语。

## 安装

1. 从 [Releases](../../releases) 下载最新的 `anikku-switch.nro`。
2. 复制到 SD 卡：`sdmc:/switch/anikku-switch/anikku-switch.nro`。
3. 在 Homebrew Menu 里启动（**按住 R 键启动任意游戏**进入 title 模式）。播放需要完整内存，相册的 applet 模式内存不足。

也可以用 [Sphaira](https://github.com/ITotalJustice/sphaira) 创建 forwarder，直接从桌面启动。

> 与上游 AnikkuNX 的路径不同（`sdmc:/switch/AnikkuNX/`），两者可以共存，但**设置不会互相导入**。

## 编译

工具链固定为 devkitPro（`devkitpro/devkita64` 镜像）+ [borealis](https://github.com/xfangfang/borealis) 固定 commit `5f08b286` + [wiliwili](https://github.com/xfangfang/wiliwili) 预编译的 `switch-libmpv 0.36.0-3` / `switch-ffmpeg 7.1` 包；`switch/scripts/setup.sh` 与 `switch/scripts/build_switch.sh` 里写死了这些版本。CI 会把本次实际使用的镜像 digest 与全部包版本写进 `dist/toolchain.txt`，随 Release 一起发布，便于复现。

### Linux / macOS（推荐，一条命令）

```bash
docker run --rm -v "$PWD":/data devkitpro/devkita64 bash /data/switch/scripts/build_switch.sh
```

产物：`dist/anikku-switch.nro`，0.1.0 为 **40,301,396 字节（38.4 MiB）**。版本号默认 `0.1.0`，可用环境变量覆盖：

```bash
docker run --rm -e APP_VERSION_STRING=0.1.0 -v "$PWD":/data devkitpro/devkita64 \
  bash /data/switch/scripts/build_switch.sh
```

### Windows

双击 `compila-switch.bat`。首次运行会自动安装 MSYS2 与 devkitPro 到 `%LOCALAPPDATA%\AnikkuDev`，之后直接编译。

### CI 与发布

`.github/workflows/build.yml`：

- 每次 push / PR：编译 `.nro`，作为 artifact `anikku-switch-nro` 上传。
- 推送 `v*` 标签（如 `v0.1.0`）：除了 `.nro`，还生成更新清单 `update.json`（版本、下载地址、大小、SHA-256），并把 `.nro` + `update.json` + `toolchain.txt` 一起发布到 Release。

## 自动更新

应用启动时（可在设置里关闭）访问稳定地址：

```
https://github.com/mercutiojohn/anikku-switch/releases/latest/download/update.json
```

清单格式：

```json
{
  "version": "0.1.0",
  "tag": "v0.1.0",
  "notes": "本次更新说明（取自 CHANGELOG.md）",
  "nro": {
    "url": "https://github.com/mercutiojohn/anikku-switch/releases/download/v0.1.0/anikku-switch.nro",
    "size": 12345678,
    "sha256": "…"
  }
}
```

下载完成后会校验：NRO0 文件头、文件大小、SHA-256（`.nro` 按块计算，不占内存）。校验不通过会删除临时文件并提示重试。没有 `update.json` 的旧 Release 会自动回退到 GitHub API（`/releases/latest`），仍然可更新。

## 目录结构

```
switch/src/sources/    各站点源引擎移植（每站一个文件，或按主题共用）
switch/src/net/        libcurl 封装（共享 cookie、romfs 里的 CA）、本地 HTTP 代理（hls_proxy）
switch/src/html/       HTML 解析（gumbo）+ 类 Jsoup 的 CSS 选择器
switch/src/util/       加密（AES/MD5/SHA/RC4）、JS 解包、i18n
switch/src/app/        收藏、历史、进度、下载、更新（SD 卡上的 JSON）
switch/src/activity/   borealis 界面；switch/src/view/ 播放器与封面解码
switch/resources/lang/ 界面翻译（11 种语言）
switch/scripts/        setup.sh（拉取并打补丁 borealis）、build_switch.sh（编译 .nro）
.github/workflows/     CI：构建、发布、生成 update.json
```

添加一个源：在 `switch/src/sources/<name>.cpp` 实现 `src::Source`，然后在 `registry.cpp` 注册。

## 已知限制

- **libmpv 没有 TLS。** devkitPro / wiliwili 的 `switch-libmpv` 不带 tls/gnutls/openssl，`https://` 地址无法直接打开。P1 已把“所有 https 走本地代理”设为默认策略：`switch/src/net/hls_proxy.cpp` 用 libcurl 取流，播放器只看到 `http://127.0.0.1:48620/…`——HLS 的 playlist/密钥/分片会完整重写，直链 mp4 按 Range 分块转发。**该路径尚未在真机验证**（见下一条）；关掉 *设置 → 播放 → 本地代理* 会导致所有 https 源无法播放。
- **模拟器无法验证播放。** Ryujinx 的阻塞 socket 实现不完整：代理能监听、能 accept，但读不到请求，mpv 最终报 `Failed to open http://127.0.0.1:…`。因此模拟器里只验证了界面、版本号与“检查更新”，在线播放需在真机复验（P0 报告详见 [docs/poc-report.md](docs/poc-report.md)）。界面可操作的时间：首次运行约 15.6 s、之后约 5.6 s（都含 Ryujinx 自身启动与 shader 编译；真机时间尚未测量）。
- **模拟器还需要额外开关。** Ryujinx 不实现 audctl / lbl 服务，也没有主机固件里的系统字体，`plInitialize` 会直接把模拟器打崩。要做出能在 Ryujinx 里跑的包，必须带 `POC_ROMFS_FONT=ON`（同时作为环境变量传给 `setup.sh`，它会把 `switch/scripts/poc/` 下的字体与 `pl` 初始化替换版拷进 borealis）以及 `POC_NO_AUDCTL` / `POC_NO_LBL`：

  ```bash
  docker run --rm -e APP_VERSION_STRING=0.1.0 -e POC_ROMFS_FONT=ON -v "$PWD":/data devkitpro/devkita64 \
    bash -lc 'cd /data/switch && bash scripts/setup.sh && cmake -B build-switch -DPLATFORM_SWITCH=ON \
      -DCMAKE_BUILD_TYPE=Release -DPOC_NO_AUDCTL=ON -DPOC_NO_LBL=ON -DPOC_ROMFS_FONT=ON && \
      make -C build-switch anikku-switch.nro -j$(nproc)'
  ```

  这个包只能用于界面/更新检查的验证：**不要发布它**，也不要拷到真机（它跳过了系统字体与亮度、音量服务）。正式发布版三个开关全关。
- **DASH（`.mpd`）暂未适配。** 代理能取到清单，但清单里的相对分片地址无法被重写；目前稳定可用的是 HLS 与直链 mp4。
- **Cloudflare 拦站点未处理。** 部分中文源（iyf、xiaoxintv）返回 403，属于后续阶段（P3）。
- **`zh.xfani` 站点已改版**，解析失效，重写安排在 P3。
- 上游约 180 个源里只有一部分通过在线测试，其余默认隐藏；站点换域名时可在设置里直接改，无需重新编译。

## 许可与致谢

本项目以 **GNU GPL v3** 发布，见 [LICENSE](LICENSE)。作为衍生作品，它保留上游的作者署名与许可：

- [AnikkuNX](https://github.com/DiGiTaLAnGeL92/AnikkuNX) — 原作者 **DiGiTaLAnGeL92**，GPL-3.0。本项目的源引擎、界面与播放器移植均来自该项目。
- 各源引擎是 [Aniyomi 扩展](https://github.com/yuzono/aniyomi-extensions)（Apache-2.0）的 C++ 移植。
- [borealis](https://github.com/xfangfang/borealis)（Apache-2.0）、[gumbo-parser](https://github.com/google/gumbo-parser)（Apache-2.0）、[nlohmann/json](https://github.com/nlohmann/json)（MIT）。
- [mpv](https://mpv.io) 与 [FFmpeg](https://ffmpeg.org)（LGPL/GPL），使用 [wiliwili](https://github.com/xfangfang/wiliwili) 提供的 Switch 预编译包。
- [libnx](https://github.com/switchbrew/libnx) / devkitPro，[Material Icons](https://fonts.google.com/icons)（Apache-2.0）。
- [GNU FreeFont](https://www.gnu.org/software/freefont/) FreeSans（GPL-3.0 + 字体例外）与 [Noto Naskh Arabic](https://fonts.google.com/noto/specimen/Noto+Naskh+Arabic)（SIL OFL 1.1）。

## 免责声明

本应用不托管、不存储、不分发任何内容，只读取第三方站点公开提供的页面，与这些站点及任天堂无关。使用者需自行遵守所在国家/地区的法律。
