# AnikkuNX Switch 移植 POC 报告（MERC-344）

日期：2026-12-09 · 执行：Claude Code · 上游：AnikkuNX 0.6.4（GPL-3.0）

## 1. 结论（Go / No-Go）

| 验收项 | 结果 | 说明 |
| --- | --- | --- |
| `.nro` 能在 Ryujinx 启动、UI 可操作 | **Go** | 冷启动约 20 s（含模拟器），首页/源/搜索/详情/播放器/下载页全部可达并可操作 |
| 4 个中文源中 ≥3 个可搜可播 | **No-Go（现状）** | 仅 `zh.nivod` 可用（列表+详情正常）；`zh.xfani` 站点改版失效，`zh.iyf`、`zh.xiaoxintv` 被 Cloudflare 拦截（403）。且即使源可用，**在线播放被 libmpv 无 TLS 阻断**（见 §7 Blocker A） |
| HLS 下载成功 | **部分成功** | 下载管线跑通：`ep2.part` 在约 25 分钟内从 0 增长到 54,823,936 B（36–80 KB/s），未在时间盒内下完 |
| 下载文件离线播放 + 外挂字幕 | **未验证** | 代码路径与 UI 条目录入已确认（合成样片），模拟器内输入自动化无法把焦点移入「已下载」网格，播放画面未截到 → 真机复验 |
| 1080p 连续播放 10 分钟不崩溃 | **未验证** | 被 Blocker A/B 阻断（模拟器内无法起播） |

**总判定：基座 Go，内容层 No-Go。** 编译/打包/运行/UI/源引擎/下载管线的移植是成立的；「≥3 源可播」这条在当前环境达不到，原因分三类（站点侧、TLS、模拟器），其中只有 TLS 一项是移植本身要解决的问题。建议进入 P1 前先落地 Blocker A 的修法并在**真机**上复验。

## 2. 环境

| 项 | 值 |
| --- | --- |
| 主机 | macOS 27.0（Darwin 27.0.0）arm64，Apple M1 / 16 GB |
| 工具链 | Docker `devkitpro/devkita64:latest`（linux/amd64，Rosetta） |
| 构建系统 | CMake + make，`-DPLATFORM_SWITCH=ON -DCMAKE_BUILD_TYPE=Release` |
| UI 库 | borealis（xfangfang fork，commit `5f08b286f3df737f3321d2247a6fe633fcead03c`） |
| 播放器 | mpv 0.39.0 / FFmpeg 7.1（wiliwili 预编译包 `switch-libmpv-0.36.0-3` + `switch-ffmpeg-7.1-1`），libplacebo v6.338.2 |
| 网络 | libcurl（静态）、gumbo（HTML5 解析）、nlohmann/json |
| 模拟器 | Ryujinx Canary 1.3.31（Ryubing），Vulkan / Apple M1 GPU |
| 上游代码 | `main` @ `c7dfcfd` "AnikkuNX 0.6.4" |

mpv 启动横幅（`evidence/mpv.log`）确认的启用特性列表：

```
build-date egl ffmpeg gl gpl hos-audio jpeg libarchive libass libplacebo
memrchr pthread-condattr-setclock sdl2 sdl2-audio sdl2-gamepad sdl2-video
vector zlib
```

**没有 tls / gnutls / openssl / curl** —— 这是 Blocker A 的直接证据。

## 3. 构建命令与产物

```bash
# 1) 依赖（borealis / gumbo 等）拉取
bash switch/scripts/setup.sh

# 2) Switch 交叉编译（镜像内执行，等价于 scripts/build_switch.sh）
docker run --rm -v "$PWD":/data -w /data/switch/build-switch \
  -e CMAKE_HOME_DIRECTORY=/data/switch \
  devkitpro/devkita64:latest \
  bash /data/switch/scripts/build_switch.sh
```

POC 验证构建额外开启（默认全部 OFF，发行版构建不受影响）：

```bash
cmake -B build-switch -DPLATFORM_SWITCH=ON -DCMAKE_BUILD_TYPE=Release \
      -DPOC_NO_AUDCTL=ON -DPOC_NO_LBL=ON -DPOC_FORCE_PROXY=ON -DPOC_ROMFS_FONT=ON
make -C build-switch AnikkuNX.nro -j$(nproc)
```

| 产物 | 大小 | MD5 |
| --- | --- | --- |
| `dist/AnikkuNX.nro`（默认选项） | 40,921,966 B | `b7a496d09a808605494b079abf0dd262` |
| `dist/AnikkuNX-poc-ryujinx.nro`（POC 选项，测试用） | 64,200,026 B | `9694789ca660f4810c927ea37e90eed0` |

桌面构建（Linux/macOS）用同一份 CMake，`PLATFORM_SWITCH=OFF` 时链接系统 mpv + libcurl，未纳入本次验收（模拟器验证已覆盖 UI 层）。

## 4. 运行与 UI 覆盖

- 启动：`open -a Ryujinx --args dist/AnikkuNX-poc-ryujinx.nro`，冷启动到首页约 20 s。
- 键盘映射（Ryujinx 手柄映射）：方向键 = 十字键，Enter = A，Backspace = B，F6 = X，F7 = Y。
- 已截图验证的界面（均在 `evidence/`）：
  - 源列表（4 个中文源均启用）：`ryu-sources-4zh.png`
  - 全站搜索：`ryu-search-everywhere.png`
  - nivod 热门列表：`ryu-nivod-popular.png`
  - 详情页（乐高航海王，1080P / 2 集）：`ryu-nivod-details.png`
  - 播放器（起播卡在 Loading，见 §6.1）：`ryu-player-loading.png`
  - 下载进度环（10%）：`ryu-download-progress.png`
  - 已下载页（合成离线样片）：`ryu-downloads-synthetic.png`

## 5. 四个中文源测试结果

主机侧探测与主机 UA 一致（Chrome 124），应用内使用同一 UA。

| 源 | 站点可达性（主机） | 应用内搜索/列表 | 详情页 | 能否播放 | 最高分辨率 | 备注 |
| --- | --- | --- | --- | --- | --- | --- |
| `zh.nivod`（www.nivod.cc） | 200 / 1.07 s | ✅ 热门列表正常（乐高航海王、忧国的莫里亚蒂、越狱兔 第四季、凡人修仙传、仙逆…） | ✅ 1080P、分集正确 | ❌ 被 Blocker A/B 阻断 | 1080P | 解析逻辑有效；应用内偶发 30 s TLS 超时（同一网络主机侧 1–2 s 返回 200），重试可恢复 |
| `zh.xfani`（anime.xifanacg.com） | 301 → `next.xifanacg.com` | ❌ 请求返回 `HTTP 400 Invalid Server Action request` | ❌ | ❌ | — | 站点已迁移到 Next.js 新版，旧的 `POST /index.php/api/vod`（time+md5 签名）接口作废，需重写解析器 |
| `zh.iyf`（www.iyf.tv） | 403，Cloudflare **Error 1009**（地区封锁） | ❌ | ❌ | ❌ | — | 本机网络所在地区被封，换出口 IP 才可能可用；非代码问题 |
| `zh.xiaoxintv`（www.xiaoxintv.com） | 403，Cloudflare **"Just a moment..."** JS 挑战 | ❌ | ❌ | ❌ | — | 需要在 curl 侧过 JS 挑战（或改用可绕过的镜像域），非代码问题 |

因此「4 源 × 3 部当季番」只完整走通了 nivod 一条链路（列表 → 详情 → 取流），其余三源在**搜索阶段**即失败，失败原因均已定位到站点侧而非解析崩溃。

## 6. 播放、下载与离线

### 6.1 在线播放：两个独立阻断

**Blocker A — devkitPro/wiliwili 的 libmpv 没有 TLS。**
选中的视频地址是 https，mpv 直接报：

```
No protocol handler found to open URL https://...
```

特性列表（§2）确认无 tls/gnutls/openssl/curl。影响范围：**所有 https 源的全部在线播放**，与具体站点无关；真机同样存在（这是二进制能力缺失，不是模拟器差异）。

**Blocker B — Ryujinx 的阻塞式 socket 未实现。**
为此加了 POC 开关 `POC_FORCE_PROXY`：把所有 HLS 交给应用内置的本地 HTTP 代理（libcurl 取流，mpv 只吃 `http://127.0.0.1:48620/...`）。代理进程能监听、能 accept，但取不到请求数据，mpv 在 100 s 后 `Failed to open http://127.0.0.1:48620/p/1/...`。Ryujinx 日志：

```
ServiceBsd : Blocking socket operations are not yet working properly. Expect network errors.
ServiceBsd WriteBsdResult: Operation failed with error EPIPE / EPROTOTYPE
```

见 `evidence/ryujinx-socket-warning.txt`。代理代码用的是阻塞 accept/recv/send，在模拟器里必然失败；**真机不受此限**，所以 Blocker B 只影响模拟器验证手段，不影响产品判断。

### 6.2 HLS 下载

下载走应用自己的 libcurl + 文件写入，不经过 mpv，因此不受 Blocker A 影响：

- 选择 nivod「乐高航海王」第 02 集 → 下载：`ep2.part` 从 0 增长到 **54,823,936 B**（约 25 分钟，36–80 KB/s，受模拟器 TLS 抖动影响）。
- `downloads.json` 状态 `downloading`，UI 显示 10% 进度环（`ryu-download-progress.png`）。
- 时间盒内未完成，故「下载文件可播 + 外挂字幕随片」未能用真实下载验证。已清理该半成品。

### 6.3 离线播放 + 外挂字幕（未完成验证）

代码路径已确认：`player_activity.cpp` 在离线分支用 `downloads::localFile(sourceId, ep.url)` 取本地文件与字幕数组；下载器成功时把 `<base>.part` 改名为 `<base>.<kind>`，外挂字幕另存 `<base>.sub<N>.<ext>`。

为验证渲染，注入了一份**合成样片**（非站点下载，仅用于验证播放通路）：1080p H.264、2 fps、600 s、273,536 B，外挂 3 条中文/英文 SRT。应用「已下载」页正确列出该条目（`ryu-downloads-synthetic.png`），但模拟器内键盘自动化无法把焦点从左侧导航移入下载网格，**没有截到实际出画 + 字幕**。此项留待真机复验，不据此判定通过或失败。

## 7. Blocker 清单

| # | Blocker | 影响 | 真机是否同样 | P0 内是否处理 |
| --- | --- | --- | --- | --- |
| A | libmpv 无 TLS（https 无法打开） | **所有 https 源的在线播放全部不可用**（当前 4 源均 https） | 是 | 否（仅标记） |
| B | Ryujinx 阻塞 socket 未实现 | 仅影响模拟器：内置 HTTP 代理与任何阻塞网络代码在 Ryujinx 下不可用 | 否 | 否 |
| C | `zh.xfani` 站点迁移（next.xifanacg.com，Server Action API） | 该源完全不可用 | 是 | 否（需重写解析器） |
| D | `zh.iyf` Cloudflare 1009 地区封锁、`zh.xiaoxintv` JS 挑战 | 两源在本网络不可用 | 取决于出口 IP | 否 |
| E | 模拟器内无法验证起播/长播/离线播放 | 验收项 3、5 缺证据 | — | 否 |

### Blocker A 候选修法（P0 不实施，供 P1 决策）

1. **扩展本地 HTTP 代理（改动最小，推荐先试）**：现有 `src/net/hls_proxy.cpp` 已经能用 libcurl 取流并重写 playlist，把 `POC_FORCE_PROXY` 转正为默认策略（https 一律走代理，mpv 只见 http://127.0.0.1）。真机上阻塞 socket 正常，理论上可直接工作。风险：多一层转发、密钥/分片 URL 需要完整重写、CPU 占用上升。
2. **自编带 TLS 的 mpv/FFmpeg**：给 `switch-ffmpeg` 打开 mbedtls/gnutls 后端并重编 libmpv。一次解决、无转发开销，但要维护 devkitPro 侧的 FFmpeg/mpv 构建链，工作量最大。
3. **换用带 TLS 的预编译包**：先确认 wiliwili 新版 release 或其它 Switch 前端是否已发布启用 TLS 的 `switch-ffmpeg`/`switch-libmpv`；有则直接替换包，成本最低。注意：当前构建脚本用的**已经是** wiliwili 的包（`switch-libmpv-0.36.0-3`），所以这条路要先验证「是否存在更新的带 TLS 版本」，不能默认它可用。

## 8. POC 本机补丁（不进入发行版）

全部为 CMake 选项，默认 `OFF`：

| 选项 | 作用 | 原因 |
| --- | --- | --- |
| `POC_NO_AUDCTL` | 不调用 `audctl` 系统音量服务 | Ryujinx 未实现该服务，调用即中止 |
| `POC_NO_LBL` | 不调用系统亮度服务 | 同上 |
| `POC_FORCE_PROXY` | 所有 m3u8 走本地 HTTP 代理 | mpv 无 TLS，用 libcurl 代取（见 Blocker A/B） |
| `POC_ROMFS_FONT` | 字幕字体从 romfs 的 `font/PocCJK.ttf` 读取，不调用 `plGetSharedFontByType` | Ryujinx 没有系统共享字体（也是 POC 包 40.9 MB → 64.2 MB 的原因） |

另有一处为通过编译做的改名（`src/sources/lang_ar_tr_ru_pl.cpp`）：`aincrad()` 里局部常量 `DOMAIN` 与宏冲突导致编译失败，改为 `ANIZM_DOMAIN`，纯改名无行为变化。

发行构建保持上游行为：四个 `POC_*` 选项默认全 `OFF`，关闭时走的是上游原始代码路径。

## 9. 合规

- 保持 **GPL-3.0**，保留上游 AnikkuNX / borealis / wiliwili 署名与版权头。
- 未复制 **izuko（AGPL-3.0）** 的任何代码；中文源解析按 Aniyomi 扩展的公开接口重写，未引入 AGPL 代码。

## 10. 后续建议（P1 输入）

1. 先落地 Blocker A 修法 1（代理转正），在**真机**上验证 nivod 起播 + 1080p 连续 10 分钟。
2. 真机复验离线播放与外挂字幕（本报告 §6.3 的缺口）。
3. `zh.xfani` 重写解析器（新版 Server Action 接口）；`zh.iyf` / `zh.xiaoxintv` 先做可达性判定，不可达则在源列表标注而不是报错。
4. 模拟器内不要再用「内置 HTTP 代理」做验收，改用真机或换模拟器（Blocker B）。

## 附：证据清单（`evidence/`）

| 文件 | 内容 |
| --- | --- |
| `ryu-sources-4zh.png` | 源列表，4 个中文源均启用 |
| `ryu-search-everywhere.png` | 全站搜索页 |
| `ryu-nivod-popular.png` | nivod 热门列表（当季番） |
| `ryu-nivod-details.png` | 详情页：乐高航海王，1080P，2 集 |
| `ryu-player-loading.png` | 播放器页（起播被 Blocker A/B 阻断） |
| `ryu-download-progress.png` | 下载进度 10% |
| `ryu-downloads-synthetic.png` | 已下载页（合成离线样片） |
| `mpv.log` | mpv 启动横幅（无 TLS）+ 打开代理 URL 失败记录 |
| `ryujinx-socket-warning.txt` | Ryujinx 阻塞 socket 警告与 EPIPE/EPROTOTYPE |
