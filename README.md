# workpin

把「客户 → 项目 → 任务」三层工作清单钉在屏幕边上的 Windows 小工具：托盘常驻，一条任务可以带备注、
绑文件夹、绑打开工具，双击文件夹图标就用指定的 IDE 打开。

- 裸 Win32 + GDI 全自绘，**无框架、无第三方库**，单文件 exe（静态 CRT，约 335 KB）
- 数据是一份纯文本 `%APPDATA%\workpin\board.txt`，可以直接手改、可以进版本库
- 为「窄窗贴在屏幕右缘一直看得见」的用法设计：可置顶、可锁定

## 截图

主界面：三层树、状态圆点、工具徽标、底部详情卡片

![主界面](docs/screenshots/main-window.png)

工具管理窗口：彩色徽标、底部状态条、扫描/关闭

![工具管理](docs/screenshots/tools-window.png)

扫描结果：逐条勾选要添加的 IDE

![扫描结果](docs/screenshots/scan-results.png)

> 截图里是演示数据。

## 功能

### 记录与浏览

- 三层树：客户 / 主题 → 项目 → 任务，缩进 + 展开箭头，父行右侧显示子项数
- 状态圆点：进行中 / 暂停 / 完成，点圆点循环切换
- 拖拽排序：同层内拖动，有插入位置标记
- 筛选：全部 / 未完成 / 进行中 / 暂停 / 完成 / 有变更（最后看过之后又改过）
- 搜索（`Ctrl+F`）：按标题和正文过滤
- 右键菜单：添加子项 / 重命名 / 删除 / 复制标题
- 自绘 overlay 滚动条，滚轮滚动

### 备注与文件夹

- 底部详情卡片：标题 / 文件夹 / 正文，编辑后自动落盘
- 正文是多行编辑器，自动换行；内容超出可视高度时右侧出现细圆角滚动条，可拖动
- 正文默认只读，点「正文」右侧的锁图标才可编辑，切换记录后自动重新上锁
- 文件夹可「选文件夹」，行上的文件夹图标一键打开；绑了工具就用工具打开，没绑走资源管理器

### 打开方式与工具管理

- 每条任务可以绑一个打开工具，行上显示**彩色徽标**（简写名 + 可配置颜色），点之前就能看出会用哪个 IDE
- 详情卡片里的「打开方式」按钮是工具菜单：资源管理器 / 各工具 / 添加 / 编辑 / 删除 / 扫描
- 工具管理窗口（`⋯ 更多 → 工具…`）：`＋ 添加` `✎ 编辑` `× 删除` `↑ 上移` `↓ 下移` `● 颜色` `扫描` `× 关闭`
- 工具参数支持两个占位符：`{path}` = 该条目的文件夹，`{sln}` = 文件夹里唯一的 `.sln`（没有就退回文件夹）；
  按 exe 名给默认值，对话框底部「将执行：」实时预览，不需要记住语法
- 工具颜色：6 个常用色 + 系统调色盘自定义（会记住最近用过的颜色）
- **扫描已安装的 IDE**：找出 VS Code / DevEco Studio / Visual Studio 2017–2022，扫完弹出「扫描结果」
  逐条勾选再添加；工具窗口底部有扫描状态提示（扫描中 / 已添加 N 个 / 没有发现新的工具）

### 外观与常驻

- 三套皮肤：浅色 Ink、深色 Graphite、深色 Midnight，可跟随系统
- 字体：自动（等线优先）+ 7 种候选，跟随 DPI 缩放
- 托盘常驻：左键唤出窗口，右键菜单有 显示 / 开机自启 / 主题 / 退出
- 置顶、锁定两个开关
- 单实例：再次点 exe 会把已有窗口拉回前台；窗口跑到屏幕外会自动移回可见区
- 所有窗口自绘 + 离屏双缓冲，悬停不抖

## 快捷键

| 按键 | 作用 |
| --- | --- |
| `↑` `↓` | 上下移动光标 |
| `←` `→` | 折叠 / 展开当前项 |
| `Ctrl+N` | 新建主题 |
| `Ctrl+F` | 聚焦搜索框 |
| `Ctrl+Z` | 撤销删除 |
| `F2` | 重命名当前项 |
| `Delete` | 删除当前项 |
| `Esc` | 取消重命名 / 关掉搜索内容 |

扫描结果窗口：`↑↓` 移动、`空格` 勾选、`Enter` 添加选中、`Esc` 取消。

## 构建

需要 Visual Studio 2022（MSVC，C++20）。

```bat
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
cl /std:c++20 /utf-8 /EHsc /W4 /O1 /MT /GR- /permissive- /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 ^
   src\main.cpp /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:app.manifest ^
   user32.lib gdi32.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib uxtheme.lib advapi32.lib version.lib ^
   /OUT:build\workpin.exe
```

也可以用 `CMakeLists.txt`：

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## 数据文件

`%APPDATA%\workpin\board.txt`，第一个 `---` 之前是设置区（`key=value`），之后每条记录一块。

- 记录字段：`id` `parent` `sort` `kind`（theme / project / work）`status`（doing / paused / done）
  `collapsed` `updated` `viewed` `title` `body` `folder` `tool`（空 = 用资源管理器打开）
- 工具表在设置区，一行一个，五段用 `|` 分隔：
  `tool=名称|exe 路径|参数模板|简写|#RRGGBB`（后两段可省略）
- `title` / `body` / `folder` 里的换行写成 `\n`，反斜杠写成 `\\`

## 说明

- 只支持 Windows 10/11（用了 DPI 感知、`SetWindowTheme`、`ChooseColorW` 等）
- 主界面文案中文 / English 双语，`⋯ 更多 → 语言` 切换
- 这是个人自用工具，功能取舍以「每天扫一眼就知道哪个客户还有什么没做完」为准
