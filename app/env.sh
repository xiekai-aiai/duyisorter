export QTEDIR=/opt/qt5.15.15
export LD_LIBRARY_PATH=/opt/app/lib:/opt/qt5.15.15/lib:$LD_LIBRARY_PATH
export QT_QPA_PLATFORM_PLUGIN_PATH=$QTEDIR/plugins
export QT_QPA_FONTDIR=/opt/app/lib/fonts
export QT_QPA_PLATFORM=xcb
export QT_PLUGIN_DEBUG=1           # 插件加载日志
export QT_IMAGE_DEBUG=1            # 图片加载/渲染日志（专属JPG问题）

# ====================== 图形会话环境（2026-11-25 root 运行适配）======================
# 系统与程序均以 root 启动。通过 SSH/服务方式拉起时 DISPLAY 可能为空，
# XAUTHORITY 在 root 下也常为空，直接跑 xcb 会报 "cannot connect to display :0"
export DISPLAY="${DISPLAY:-:0}"
if [ -z "$XAUTHORITY" ]; then
    for f in "/var/run/lightdm/root/:0" "/var/run/lightdm/$(id -un)/:0" "$HOME/.Xauthority"; do
        if [ -r "$f" ]; then
            export XAUTHORITY="$f"
            break
        fi
    done
fi
# root 下 XDG_RUNTIME_DIR 默认未设置，Qt5 会打印 QStandardPaths 警告并可能影响 socket
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/tmp/runtime-$(id -u)}"
if [ ! -d "$XDG_RUNTIME_DIR" ]; then
    mkdir -p "$XDG_RUNTIME_DIR" 2>/dev/null
    chmod 700 "$XDG_RUNTIME_DIR" 2>/dev/null
fi

# 确保 SVM 训练程序有可执行权限
# （OTA 升级包/上位机 SFTP 拷贝可能丢失执行位，导致 AIClassComputer 调用返回 126）
if [ -f /opt/app/norm_train ]; then
    chmod 755 /opt/app/norm_train 2>/dev/null
fi
