# Deepin 顶栏（DDE Shell Panel 插件）

基于 Deepin 官方 `dde-shell 2.x` 插件体系重构的 X11 原生顶栏，项目版本 **1.0 beta**。

- 插件 ID：`org.deepin.ds.topbar`
- 类型：`DPanel`（`ContainmentType: Panel`，`Category: DDE`）
- 后端：C++17 + Qt 6 + DTK6 + DDE Shell
- 界面：QML / Qt Quick + DTK6
- 桌面协议：**X11**
- 配置：DConfig（`org.deepin.dde.shell` / `org.deepin.ds.topbar`）
- 安装位置：`/usr/share/dde-shell/org.deepin.ds.topbar/`、`/usr/lib/x86_64-linux-gnu/dde-shell/org.deepin.ds.topbar.so`

> DDE Shell 官方插件接口由 C++17 类（`DPanel` / `DApplet`）+ QML 组成，并不是纯 C，也不是 Rust。动态库通过 `D_APPLET_CLASS` 注册插件工厂，因此本项目采用官方推荐的 **C++ 薄后端 + QML 界面** 方案。

## 1.0 beta 改造内容

本项目已按 macOS 顶栏的交互方式重构，运行在 DDE Shell 的 Panel 插件体系内：

- **左侧操作区**：左上角菜单按钮和当前焦点应用名称入口
- **活动窗口跟踪**：监听 X11 `_NET_ACTIVE_WINDOW`、`_NET_CLIENT_LIST` 等属性，显示当前应用并列出打开窗口
- **窗口操作**：聚焦/显示、最小化、最大化/还原、关闭当前窗口或列表中任意窗口；打开窗口按应用聚合，可点击应用展开或收起窗口列表
- **右侧状态区**：真实 SNI 托盘图标、输入法状态、网络、蓝牙、音量、电池、搜索、通知中心、控制中心和日期时间
- **应用图标拖动与收起/展开**：可直接在顶栏拖动应用图标排序；拖到箭头左侧即进入常驻区，拖到箭头右侧即进入收起区。箭头默认位于第 3 个应用图标之后，收起区点击箭头展开后可继续拖动调整
- **真实托盘集成**：读取现有 `org.kde.StatusNotifierWatcher`，解析 `a(iiay) IconPixmap`、主题图标、文件图标及 `com.canonical.dbusmenu` 菜单树
- **系统状态面板**：通过系统/会话 D-Bus 获取网络、蓝牙、音量、电池和通知状态；支持滚轮调音量、静音、蓝牙开关和对应设置入口
- **多显示器支持**：每个已连接 X11 显示器各自显示一个独立顶栏，热插拔时自动增删
- **macOS 风格默认外观**：26 px 高度、`#111318` 背景、82% 不透明度、直角、12 px 字号、默认不显示秒
- **弹层外观跟随顶栏**：菜单、设置、日历和状态面板统一跟随顶栏的背景颜色和透明度，并按背景亮度自动切换文字、分隔线和悬停对比度
- **左侧主菜单**：集中提供关于、系统控制中心、顶栏设置、自动隐藏、工作区预留、锁屏和电源菜单入口
- **配置迁移**：检测到旧版默认外观配置时自动迁移到当前默认值

## 功能边界

Linux/X11 没有像 macOS 那样统一的全局菜单协议，因此：

- 左上角菜单按钮打开系统式主菜单；当前焦点应用名称入口打开按应用聚合的打开窗口列表，可展开/收起各应用并执行聚焦、最小化、最大化/还原和关闭
- 声明了 `com.canonical.dbusmenu` 的 StatusNotifier 应用会在托盘菜单中展示应用提供的真实菜单项和子菜单
- 不重复实现 DDE Shell 已有的 Dock 任务管理逻辑；顶栏中的窗口列表只负责当前顶栏的快速切换和操作
- `1.0 beta` 只面向 X11，不保证 Wayland 下的行为；后续如需支持 Wayland，需要按合成器的 layer-shell 与窗口协议单独适配和验证
- 所有显示器共享同一套外观与行为设置；每个显示器拥有独立的顶栏窗口和本地弹层

## 多显示器行为

插件使用 `Qt.application.screens` 枚举所有显示器，并为每个 `QScreen` 创建一个独立的 `TopbarWindow`：

- 每个顶栏窗口绑定到对应屏幕，使用 `DLayerShellWindow` 设置顶部/底部锚点、层级和排他区域；宽度按 XRandR 返回的该屏真实像素尺寸补偿 X11 分数缩放舍入，不依赖特定分辨率或缩放比例
- 每个顶栏拥有独立的弹层容器；日历、左侧主菜单、窗口菜单、状态面板、托盘菜单、设置、关于和电源弹层都会定位在触发它的显示器内
- 同一时刻只显示一个弹层；点击其他显示器顶栏时会自动关闭旧弹层
- 显示器新增、移除或主屏变化时，Qt 的屏幕模型变化会自动重建顶栏列表
- 所有显示器共享同一套 C++ 后端、时钟和 DConfig 配置

## 依赖

构建依赖（Deepin 25 / UOS v25）：

```bash
sudo apt update
sudo apt install -y \
  cmake \
  g++ \
  pkg-config \
  libxcb1-dev \
  libx11-dev \
  libxrandr-dev \
  libdde-shell-dev \
  libdtk6core-dev \
  libdtk6declarative-dev \
  qt6-base-dev \
  qt6-declarative-dev
```

运行时依赖由 `dde-shell`、DTK6/Qt6、`libxcb1`、`libx11-6` 和 `libxrandr2` 提供。

## 构建与测试

```bash
./scripts/build.sh
ctest --test-dir build --output-on-failure
```

测试覆盖 1900–2100 全部 73,384 个可换算公历日、全部 2,400 个日历月网格，以及春节、中秋、除夕、闰月和 2051/2100 边界回归用例；另覆盖常见 1080p/2K/4K 与非 4K 分辨率在 100%/125%/150%/175% 缩放下的贴边宽度计算。

只编译不安装时，产物位于：

```text
build/packages/org.deepin.ds.topbar/
build/plugins/org.deepin.ds.topbar.so
```

## 隔离运行（推荐先验证）

```bash
./scripts/build.sh
./scripts/run-dev.sh
```

`run-dev.sh` 只通过 `DDE_SHELL_PACKAGE_PATH` / `DDE_SHELL_PLUGIN_PATH` 加载当前构建产物，不会修改系统目录，也不会重启当前 DDE Shell。需要停止隔离实例时，在运行它的终端里按 `Ctrl-C`。

也可以手动执行：

```bash
DDE_SHELL_PACKAGE_PATH="$PWD/build/packages" \
DDE_SHELL_PLUGIN_PATH="$PWD/build/plugins" \
dde-shell -p org.deepin.ds.topbar
```

查看 dde-shell 日志：

```bash
ls -lt ~/.cache/deepin/org.deepin.dde-shell/
```

隔离运行时会看到 `DConfig is invalid` 警告，这是正常现象：配置元数据还没有安装到系统路径，界面会回退到内存中的默认值。完整安装后 DConfig 才会持久化设置。

## 安装到系统

```bash
./scripts/build.sh
sudo cmake --install build
```

安装后可以在正常 DDE 会话中由 `dde-shell -C DDE` 自动加载，或在方便时重启当前 Shell 服务：

```bash
systemctl --user restart dde-shell@DDE.service
```

> 重启 `dde-shell` 会短暂重建 Dock/顶栏；请在方便时执行，或者注销后重新登录。不要用本插件的电源菜单或调试流程代替系统服务管理。

验证插件是否被发现：

```bash
dde-shell --list | grep org.deepin.ds.topbar
```

## 打包 Debian

```bash
./scripts/package-deb.sh
sudo dpkg -i dist/deepin-topbar_1.0~beta_amd64.deb
```

## 已验证环境

当前 Deepin 25 环境（`dde-shell 2.0.61.1`、Qt 6.8、DTK 6.7.52、X11）中已完成：

- `./scripts/build.sh` 构建通过
- `ctest --test-dir build --output-on-failure` 通过
- 通过 `DDE_SHELL_PACKAGE_PATH` / `DDE_SHELL_PLUGIN_PATH` 隔离加载成功，`dde-shell --list` 能发现 `org.deepin.ds.topbar`
- X11 双屏环境（eDP-1 `3072x1920+396+2160`、DP-1 `3840x2160+0+0`）中每块显示器各生成一个可见顶栏，几何尺寸与屏幕位置正确
- 每个显示器分别设置了对应屏幕范围的 `_NET_WM_STRUT_PARTIAL` 工作区排他区
- 左侧活动应用随实际活动窗口变化，窗口菜单按应用聚合展示打开窗口，可展开/收起并执行聚焦、最小化、最大化/还原和关闭
- 右侧显示当前 SNI 托盘图标、输入法“拼”、网络、蓝牙、音量、电池、搜索、通知、控制中心和日期时间
- 点击 Wi-Fi、蓝牙、音量、电池等状态图标可打开对应弹层；网络弹层显示当前连接和类型
- 对支持 DBusMenu 的托盘项（例如钉钉）右键可打开真实菜单，包含子菜单和点击事件
- 两个显示器上的弹层均限制在触发屏幕内；跨屏点击其他顶栏时旧弹层会关闭
- `./scripts/package-deb.sh` 成功生成 Debian 包，包含插件 `.so`、QML、元数据和 DConfig 配置

## 配置

配置元数据：`configs/org.deepin.ds.topbar.json`，安装到：

```text
/usr/share/dsg/configs/org.deepin.dde.shell/org.deepin.ds.topbar.json
```

| 键 | 默认值 | 说明 |
| --- | --- | --- |
| `height` | `26` | 顶栏高度 20–96 px |
| `color` | `#111318` | 背景色 `#rrggbb` |
| `opacity` | `0.82` | 背景不透明度 0.15–1.0 |
| `fontSize` | `12` | 时间和应用名称字号 9–22 px |
| `showDate` | `true` | 显示日期 |
| `showWeekday` | `true` | 显示星期 |
| `showSeconds` | `false` | 精确到秒 |
| `clock24Hour` | `true` | 24 小时制 |
| `edge` | `top` | 顶栏停靠在 `top` 或 `bottom` |
| `reserveSpace` | `true` | 预留屏幕工作区 |
| `autoHide` | `false` | 离开后自动收起 |
| `trayCollapsed` | `false` | 收起箭头右侧的应用托盘图标 |
| `trayOrder` | `[]` | 用户拖动后的应用托盘图标顺序（按 SNI item key 保存） |
| `trayResidentCount` | `3` | 箭头左侧常驻图标数量；其余图标位于可收起区 |

## 工程结构

```text
CMakeLists.txt                 DDE Shell 插件构建与安装规则
src/topbarpanel.{h,cpp}        DPanel 插件、DConfig、时钟与 QML 属性
src/lunarcalendar.{h,cpp}      1900–2100 农历换算、节日与月历数据
src/systemactions.{h,cpp}      DDE / logind D-Bus 系统操作
src/x11windowtracker.{h,cpp}   X11 活动窗口、窗口列表、窗口操作与图标跟踪
src/systemstatus.{h,cpp}       网络、蓝牙、音量、电池和通知状态后端
src/statusnotifierclient.{h,cpp} SNI 托盘客户端与 DBusMenu 菜单解析
src/x11screenmetrics.{h,cpp} XRandR 物理屏幕尺寸与分数缩放贴边补偿
package/main.qml               隐藏宿主窗口，按 QScreen 实例化多屏顶栏
package/TopbarWindow.qml       单屏顶栏窗口、左侧操作区、右侧状态区和弹层容器
package/ApplicationMenuPopup.qml 活动应用与按应用聚合的打开窗口菜单
package/MenuPopup.qml         左侧 macOS 风格主菜单
package/StatusPopup.qml        网络、蓝牙、音量、电池状态弹层
package/TrayMenuPopup.qml      SNI DBusMenu 托盘菜单弹层
package/*Popup.qml             日历、主菜单、电源、设置、关于弹层
package/*.qml                  顶栏按钮、开关、滑块、背景等组件
configs/*.json                 DConfig 元数据
scripts/*.sh                   构建、隔离运行与 deb 打包
tests/test_lunarcalendar.cpp   农历算法全范围回归测试
tests/test_x11screenmetrics.cpp X11 常见分辨率与缩放贴边计算测试
```

## 故障排查

- **缺少 XCB 开发包**：确认已安装 `pkg-config` 和 `libxcb1-dev`；`CMakeLists.txt` 会通过 `pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)` 检查。
- **插件未发现**：确认 `dde-shell --list` 中包含 `org.deepin.ds.topbar`，并检查 `.so` 是否位于 `/usr/lib/x86_64-linux-gnu/dde-shell/` 或隔离构建目录 `build/plugins/`。
- **QML 加载失败**：检查 `~/.cache/deepin/org.deepin.dde-shell/org.deepin.dde-shell.log` 中与 `org.deepin.ds.topbar` 相关的报错。
- **隔离运行时 DConfig 警告**：系统安装前属于预期行为；安装 `configs/org.deepin.ds.topbar.json` 后设置才会持久化。隔离运行期间拖动排序和收起状态仍会实时生效，但重启隔离进程后会恢复默认布局。
- **托盘图标为空**：确认 `org.kde.StatusNotifierWatcher` 正在当前会话总线上运行，并检查应用是否实现了 `org.kde.StatusNotifierItem`。
- **窗口菜单与 macOS 不一致**：Linux/X11 没有统一的全局菜单协议，普通应用只能显示窗口级菜单；提供 DBusMenu 的应用可从托盘菜单看到其真实菜单。
- **电源操作失败**：确认 `org.deepin.dde.ShutdownFront1`、`org.deepin.dde.LockFront1` 与 `org.freedesktop.login1` 的 D-Bus 服务正常。调试时不要执行关机、重启或注销。
