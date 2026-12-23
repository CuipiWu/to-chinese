#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"

# 1. 自动收集离线英文 OCR 模型 (eng.traineddata) 以便打进 .deb 做到离线开箱即用
mkdir -p "${ROOT_DIR}/assets/tessdata"
if [[ ! -f "${ROOT_DIR}/assets/tessdata/eng.traineddata" ]]; then
    for candidate in \
        "/usr/share/tesseract-ocr/5/tessdata/eng.traineddata" \
        "/usr/share/tesseract-ocr/4.00/tessdata/eng.traineddata" \
        "/usr/share/tessdata/eng.traineddata"; do
        if [[ -f "${candidate}" ]]; then
            echo "[to-chinese] 复制离线 OCR 模型: ${candidate}"
            cp "${candidate}" "${ROOT_DIR}/assets/tessdata/eng.traineddata"
            break
        fi
    done
fi

# 2. Debian 控制脚本必须具备可执行权限
chmod 0755 "${ROOT_DIR}/packaging/debian/postinst"
chmod 0755 "${ROOT_DIR}/scripts/setup-gnome-shortcut.sh"
chmod 0755 "${ROOT_DIR}/scripts/install-deps-ubuntu24.sh"

# 3. Release 编译
cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr

cmake --build "${BUILD_DIR}" -j"$(nproc)"

# 4. 生成 Ubuntu .deb 安装包
cd "${BUILD_DIR}"
cpack -G DEB

echo ""
echo "[to-chinese] 打包完成！生成的 .deb 位于："
ls -lh "${BUILD_DIR}"/*.deb
echo ""
echo "安装命令：sudo apt install ${BUILD_DIR}/to-chinese_*.deb"
