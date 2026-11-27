#!/bin/bash
# qm 同步脚本：把 i18n/*.qm 复制到 debug 目录
# 由 DuySorter.pro 在每次构建后自动调用（--quiet），也可手动运行
#
# 用法:
#   bash update_qm.sh              # i18n/*.qm -> debug/
#   bash update_qm.sh --app        # 同时同步到 app/i18n/（打包目录）
#   bash update_qm.sh --lrelease   # 不依赖编译，直接从 ts 重新生成到 debug/
#   bash update_qm.sh --quiet      # 静默模式（构建时自动调用）

HERE=$(cd "$(dirname "$0")" && pwd)
SRC_DIR="$HERE/i18n"
OUT_DIR="$HERE/debug"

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

mkdir -p "$OUT_DIR"

if [ "$MODE" = "lrelease" ]; then
    # 直接从 ts 生成到 debug/（不依赖 make 产物）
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
            skip=$((skip + 1))
            continue
        fi
        if "$LRELEASE" "$ts" -qm "$qm" >/dev/null 2>&1; then
            [ "$QUIET" = "1" ] || echo "  [OK]   $name.qm"
            ok=$((ok + 1))
        else
            echo "  [FAIL] $name.ts"
            fail=$((fail + 1))
        fi
    done
    echo "lrelease -> $OUT_DIR: 生成 $ok 个, 跳过 $skip 个, 失败 $fail 个"
else
    # 同步模式：把 make 生成的 i18n/*.qm 复制到 debug/
    n=0
    for qm in "$SRC_DIR"/*.qm; do
        [ -e "$qm" ] || continue
        cp -f "$qm" "$OUT_DIR/"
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
