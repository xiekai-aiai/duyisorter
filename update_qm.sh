#!/bin/bash
# qm 同步脚本：把 i18n/*.qm 复制到 exe 同级的 debug/i18n 目录
# 由 DuySorter.pro 在每次构建后自动调用（--quiet），也可手动运行
#
# 用法:
#   bash update_qm.sh              # i18n/*.qm -> debug/app/i18n/（同时保留 debug/*.qm 供 .pro 钩子拷贝）
#   bash update_qm.sh --app        # 同时同步到 app/i18n/（打包目录）
#   bash update_qm.sh --lrelease   # 不依赖编译，直接从 ts 重新生成到 debug/app/i18n/
#   bash update_qm.sh --quiet      # 静默模式（构建时自动调用）

HERE=$(cd "$(dirname "$0")" && pwd)
SRC_DIR="$HERE/i18n"
# 运行时 x86_64 查找顺序：<exe目录>/i18n/ 优先于 APP_PATH/i18n
# 本工程构建目录为 <项目>/debug，DESTDIR=app，exe 位于 <项目>/debug/app，
# 故 qm 需落到 <项目>/debug/app/i18n/（即 applicationDirPath()/i18n）
OUT_DIR="$HERE/debug/app/i18n"
# 兼容 DuySorter.pro 钩子里的 $$PWD/debug/*.qm 拷贝，保留一份平铺副本
FLAT_DIR="$HERE/debug"

MODE="sync"
SYNC_APP=0
QUIET=0
for arg in "$@"; do
    case "$arg" in
        --lrelease) MODE="lrelease" ;;
        --app)      SYNC_APP=1 ;;
        --quiet)    QUIET=1 ;;
    esac
done

mkdir -p "$OUT_DIR" "$FLAT_DIR"

if [ "$MODE" = "lrelease" ]; then
    # 直接从 ts 生成到 debug/app/i18n/（不依赖 make 产物）
    LRELEASE=""
    for c in /usr/lib/qt5/bin/lrelease "$(command -v lrelease 2>/dev/null)" "$(command -v lrelease-qt5 2>/dev/null)"; do
        if [ -n "$c" ] && [ -x "$c" ]; then
            LRELEASE="$c"
            break
        fi
    done
    if [ -z "$LRELEASE" ]; then
        echo "错误: 未找到 lrelease（Ubuntu: apt install qttools5-dev-tools）"
        exit 1
    fi

    ok=0
    fail=0
    skip=0
    for ts in "$SRC_DIR"/*.ts; do
        [ -e "$ts" ] || continue
        name=$(basename "$ts" .ts)
        qm="$OUT_DIR/$name.qm"
        # 增量：ts 没比 qm 新就跳过，避免每次构建都全量重编
        if [ -f "$qm" ] && [ ! "$ts" -nt "$qm" ]; then
            cp -f "$qm" "$FLAT_DIR/"    # 确保平铺副本存在（可能被单独清理过）
            skip=$((skip + 1))
            continue
        fi
        if "$LRELEASE" "$ts" -qm "$qm" >/dev/null 2>&1; then
            cp -f "$qm" "$FLAT_DIR/"    # 平铺副本，供 .pro 钩子拷贝到打包目录
            [ "$QUIET" = "1" ] || echo "  [OK]   $name.qm"
            ok=$((ok + 1))
        else
            echo "  [FAIL] $name.ts"
            fail=$((fail + 1))
        fi
    done
    echo "lrelease -> $OUT_DIR: 生成 $ok 个, 跳过 $skip 个, 失败 $fail 个"
else
    # 同步模式：把 make 生成的 i18n/*.qm 复制到 debug/app/i18n/
    n=0
    for qm in "$SRC_DIR"/*.qm; do
        [ -e "$qm" ] || continue
        cp -f "$qm" "$OUT_DIR/"
        cp -f "$qm" "$FLAT_DIR/"
        [ "$QUIET" = "1" ] || echo "  $(basename "$qm")"
        n=$((n + 1))
    done
    if [ "$n" -eq 0 ]; then
        echo "未找到 $SRC_DIR/*.qm（请先构建，或运行: bash update_qm.sh --lrelease）"
        exit 1
    fi
    echo "已同步 $n 个 qm -> $OUT_DIR"
fi

if [ "$SYNC_APP" = "1" ]; then
    mkdir -p "$HERE/app/i18n"
    cp -f "$OUT_DIR"/*.qm "$HERE/app/i18n/"
    echo "已同步到 app/i18n/"
fi
