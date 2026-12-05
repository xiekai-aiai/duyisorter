#!/bin/bash
set -e

# ===== 交叉编译 SVM 训练程序（RK3566 / aarch64）=====
# 目标: aarch64-linux-gnu (ARMv8-A, glibc)，与 DuySorter 主机程序使用同一套工具链
#
# 用法:
#   ./build_rk3568.sh                       # 默认：动态链接 + 静态 libstdc++/libgcc
#   STATIC=1 ./build_rk3568.sh              # 全静态（板端无需任何动态库）
#   OUTPUT=svm_train ./build_rk3568.sh      # 自定义输出文件名
#   TOOLCHAIN_DIR=/path/to/sdk ./build_rk3568.sh   # 指定工具链根目录
#   OPENMP=0 ./build_rk3568.sh              # 关闭 OpenMP

OUTPUT="${OUTPUT:-svm_train_aarch64}"
STATIC="${STATIC:-0}"
OPENMP="${OPENMP:-1}"
TOOLCHAIN_DIR="${TOOLCHAIN_DIR:-}"

# ---- 自动探测当前工程使用过的工具链 ----
CANDIDATES=(
    "$TOOLCHAIN_DIR"
    "/home/root123/project/qt-rk3568"
    "/home/mcgs/sdk/rk3568-arm64-Qt5.15.15"
    "/opt/qt5.15.15"
    "/usr"
)

CXX=""
SYSROOT=""
for d in "${CANDIDATES[@]}"; do
    [ -z "$d" ] && continue
    for c in "$d"/bin/aarch64-linux-gnu-g++ \
             "$d"/bin/aarch64-buildroot-linux-gnu-g++ \
             "$d"/bin/aarch64-none-linux-gnu-g++ \
             "$d"/bin/aarch64-linux-gnu-g++-*; do
        if [ -x "$c" ]; then
            CXX="$c"
            break 2
        fi
    done
done

if [ -z "$CXX" ]; then
    echo "错误: 未找到 aarch64 交叉编译器" >&2
    echo "请用 TOOLCHAIN_DIR=/path/to/sdk 指定工具链根目录" >&2
    exit 1
fi

ROOT="$(dirname "$(dirname "$CXX")")"
for s in "$ROOT/aarch64-buildroot-linux-gnu/sysroot" "$ROOT/sysroot"; do
    if [ -d "$s" ]; then
        SYSROOT="$s"
        break
    fi
done

FLAGS="-O2 -std=c++11"
if [ -n "$SYSROOT" ]; then
    FLAGS="$FLAGS --sysroot=$SYSROOT"
fi
if [ "$STATIC" = "1" ]; then
    FLAGS="$FLAGS -static"
else
    FLAGS="$FLAGS -static-libstdc++ -static-libgcc"
fi
if [ "$OPENMP" = "1" ]; then
    FLAGS="$FLAGS -fopenmp"
fi

cd "$(dirname "$0")"

echo "编译器: $($CXX --version | head -1)"
echo "Sysroot: ${SYSROOT:-（工具链默认）}"
echo "命令:   $CXX $FLAGS -o $OUTPUT train.cpp svm.cpp"

if ! $CXX $FLAGS -o "$OUTPUT" train.cpp svm.cpp; then
    if [ "$OPENMP" = "1" ]; then
        echo "带 -fopenmp 编译失败（工具链可能缺 libgomp），去掉 OpenMP 重试 ..."
        $CXX ${FLAGS% -fopenmp} -o "$OUTPUT" train.cpp svm.cpp
    else
        exit 1
    fi
fi

echo
echo "产出: $OUTPUT"
if command -v file >/dev/null 2>&1; then
    file "$OUTPUT"
elif command -v "$ROOT/bin/aarch64-linux-gnu-readelf" >/dev/null 2>&1; then
    "$ROOT/bin/aarch64-linux-gnu-readelf" -h "$OUTPUT" | head -20
fi
