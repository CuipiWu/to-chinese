#!/usr/bin/env bash
set -euo pipefail

# 用法:
#   ./setup-gnome-shortcut.sh                  # 默认绑定 <Alt>q -> to-chinese --capture
#   ./setup-gnome-shortcut.sh '<Control><Alt>q'
#   ./setup-gnome-shortcut.sh '<Alt>q' 'to-chinese --capture --oneshot'

BINDING="${1:-<Alt>q}"
CMD="${2:-to-chinese --capture}"
NAME="to-chinese 框选翻译"

if ! command -v gsettings >/dev/null 2>&1; then
    echo "错误: 未找到 gsettings，请在桌面环境中手动设置快捷键: ${CMD}" >&2
    exit 1
fi

SCHEMA="org.gnome.settings-daemon.plugins.media-keys"
ENTRY_PATH="/org/gnome/settings-daemon/plugins/media-keys/custom-keybindings/to-chinese/"
ENTRY_SCHEMA="org.gnome.settings-daemon.plugins.media-keys.custom-keybinding:${ENTRY_PATH}"

CURRENT="$(gsettings get "${SCHEMA}" custom-keybindings)"

if [[ "${CURRENT}" != *"${ENTRY_PATH}"* ]]; then
    if [[ "${CURRENT}" == "@as []" || "${CURRENT}" == "[]" ]]; then
        NEW_LIST="['${ENTRY_PATH}']"
    else
        # 去掉末尾 ] 后追加新条目
        NEW_LIST="${CURRENT%]}, '${ENTRY_PATH}']"
    fi
    gsettings set "${SCHEMA}" custom-keybindings "${NEW_LIST}"
fi

gsettings set "${ENTRY_SCHEMA}" name "${NAME}"
gsettings set "${ENTRY_SCHEMA}" command "${CMD}"
gsettings set "${ENTRY_SCHEMA}" binding "${BINDING}"

echo "[to-chinese] 已绑定 GNOME 快捷键: ${BINDING} -> ${CMD}"
