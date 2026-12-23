# to-chinese

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![C++](https://img.shields.io/badge/C%2B%2B-17-blue)](https://isocpp.org/)
[![Qt](https://img.shields.io/badge/Qt-6.2%2B-green)](https://www.qt.io/)
[![Ubuntu](https://img.shields.io/badge/Ubuntu-24.04-orange)](https://ubuntu.com/)

面向 **Ubuntu 24.04 (X11 / Xorg)** 的超轻量级 **C++17 + Qt6 Widgets** 屏幕框选 OCR & 划词复制英译中实时翻译工具。基于 Tesseract 本地 OCR，接入有道智云、智谱 GLM 等翻译 API，并支持多级自动降级与纯本地离线兜底。

## 核心特性

* **极低待机内存**：
  * **托盘守护模式**（默认，支持划词复制自动翻译 + 托盘菜单 + 秒唤醒）：无常驻弹窗、无常驻 OCR 引擎、无常驻网络连接缓存；翻译窗口关闭后立即销毁 `QWidget`、释放 `QNetworkAccessManager` 并调用 `malloc_trim(0)` 归还空闲堆内存。
  * **零常驻模式**（`to-chinese --capture --oneshot`）：通过 GNOME 系统快捷键直接按需拉起，关闭译文小窗后进程彻底退出，待机占用 **`0 MB`**。
* **零磁盘写入**：框选截图全程在 `QImage` / 内存 PNG 缓冲区流转，通过 `stdin/stdout` 管道交给子进程 `tesseract` 识别，**绝不写入任何临时图片文件**，OCR 结束子进程退出后内核立即回收全部识别内存。
* **多显示器 + 多屏不同缩放比（X11）**：为每个 `QScreen` 独立抓屏并创建全屏蒙版，按物理像素与逻辑尺寸精确映射裁剪，规避 Qt6 X11 多屏偏移与分数缩放裁切错位。
* **清晰文字识别优化**：自动检测暗黑主题终端/IDE 截图并反色，小字号区域自动超分放大 + 白边填充，智能合并 PDF/网页软换行（保留代码缩进与段落）。
* **多级翻译引擎与自动降级**（`auto` 模式按 `fallback_order` 依次尝试）：
  1. `youdao`：有道智云文本翻译（官方 API v3，SHA256 签名，需填 `app_key` / `app_secret`）
  2. `glm`：智谱 **GLM-4.7-Flash**（支持流式输出与关闭思考链加速，1~2 秒出字）
  3. `free_bing`：免 API Key 微软 Edge/Bing 免费翻译（国内直连可用）
  4. `free_mymemory` / `free_google`：免费免 Key 备用源
  5. `local_llm`：支持调用本机 **RTX 4060** 上运行的 Ollama / `llama-server`（如 `qwen2.5:3b`）
  6. `offline`：纯本地无网兜底（支持自定义离线 CLI 如 `argos-translate-cli` + 内置按需加载离线词典 `en_zh_core.tsv`）
* **悬浮小窗体验**：跟随鼠标弹出并自动防越界、英文原文（可编辑并 `Ctrl+Enter` 重译）+ 中文译文对照、一键复制译文（防剪贴板自触发死循环）、实时调节透明度与字号、暗色/亮色主题切换、窗口固定（Pin）。

## 技术栈

`C++17` · `Qt6 (Core / Gui / Widgets / Network)` · `CMake` · `Tesseract OCR` · `CPack / .deb` · `有道智云 API v3` · `智谱 GLM API` · `Ollama`

## 目录结构

```
src/
  app/         应用控制器、单实例 IPC
  capture/     全屏蒙版、多屏抓屏与选区管理
  ocr/         图像预处理、Tesseract 调用、文本清洗
  translate/   翻译引擎调度、有道/GLM/免费源/本地 LLM/离线词典
  clipboard/   剪贴板监听与防自触发
  config/      配置解析与默认配置
  ui/          托盘图标、悬浮译文窗、主题管理
assets/        示例配置、离线词典、SVG 图标、eng.traineddata
packaging/     .desktop 与 postinst 脚本
scripts/       依赖安装、打包、GNOME 快捷键绑定
```

## 快速构建与打包（Ubuntu 24.04）

### 1. 安装依赖

```bash
cd to-chinese
chmod +x scripts/*.sh packaging/debian/postinst
./scripts/install-deps-ubuntu24.sh
```

### 2. 编译并打包 `.deb`（离线打包 `eng.traineddata`）

```bash
./scripts/build-deb.sh
```

### 3. 安装 `.deb`

```bash
sudo apt install ./build/to-chinese_*.deb
```

### 4. 绑定 GNOME 系统快捷键

默认绑定 `Alt+Q` 触发框选截图翻译：

```bash
/usr/share/to-chinese/scripts/setup-gnome-shortcut.sh '<Alt>q'
```

> 如果你不需要后台划词复制监听、希望待机彻底 **`0 MB`**，可以绑定零常驻单次模式：
> ```bash
> /usr/share/to-chinese/scripts/setup-gnome-shortcut.sh '<Alt>q' 'to-chinese --capture --oneshot'
> ```

## 配置说明 (`~/.config/to-chinese/config.toml`)

首次运行后自动生成 `~/.config/to-chinese/config.toml`（也可在托盘菜单直接打开），示例见 `assets/config.example.toml`。所有 API 密钥均不写入代码，仅从配置文件或环境变量读取：

* **有道智云**：在 `[translate.youdao]` 填入 `app_key`（应用 ID）与 `app_secret`（应用密钥）。
* **智谱 GLM-4.7-Flash API Key**：在 `[translate.glm]` 中填入 `api_key = "你的Key"`（或设置环境变量 `BIGMODEL_API_KEY` / `GLM_API_KEY`），然后在托盘菜单点击「重新加载配置」。未填 Key 时会自动跳过并无缝使用免 Key 免费翻译。
* **启用本机 RTX 4060 离线大模型兜底**（可选）：
  ```bash
  ollama pull qwen2.5:3b
  ```
  然后将 `[translate.local_llm]` 中 `enabled = true`。
* **开机自启动**：直接在托盘菜单勾选「开机自启动」（自动管理 `~/.config/autostart/to-chinese.desktop`）。

## 验证清单

1. **多屏不同缩放比截屏测试**：分别在主屏和不同缩放比的副屏上按 `Alt+Q` 框选暗色终端代码与亮色网页英文，确认选区精准无偏移且 `/tmp` 无任何图片残留。
2. **划词复制测试**：在任意编辑器或浏览器选中英文按 `Ctrl+C`，小窗在鼠标旁自动弹出；点击小窗内「复制译文」不会循环触发翻译。
3. **待机内存检查**：关闭翻译小窗 1 秒后执行 `ps -o pid,rss,vsz,comm -C to-chinese` 检查常驻内存（或使用 `--oneshot` 验证待机 0 进程）。

## 许可证

[MIT](LICENSE)
