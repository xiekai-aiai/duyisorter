#!/bin/bash
set -e

# ===== 本机 x86_64 编译 SVM 训练程序（调试用）=====
# 与目标机 aarch64 版本保持一致，仅编译器不同，便于本机调试
#
# 用法:
#   ./build_x86_64.sh                    # 默认输出 svm_train_x86_64
#   OUTPUT=svm_train ./build_x86_64.sh   # 自定义输出文件名
#   OPENMP=0 ./build_x86_64.sh           # 关闭 OpenMP（无 libgomp 环境时）

CXX="${CXX:-g++}"
OUTPUT="${OUTPUT:-svm_train_x86_64}"
OPENMP="${OPENMP:-1}"

cd "$(dirname "$0")"

FLAGS="-O2 -std=c++11"
if [ "$OPENMP" = "1" ]; then
    FLAGS="$FLAGS -fopenmp"
fi

echo "编译器: $($CXX --version | head -1)"
echo "命令:   $CXX $FLAGS -o $OUTPUT train.cpp svm.cpp"

if ! $CXX $FLAGS -o "$OUTPUT" train.cpp svm.cpp; then
    if [ "$OPENMP" = "1" ]; then
        echo "带 -fopenmp 编译失败，改用无 OpenMP 重试 ..."
        $CXX -O2 -std=c++11 -o "$OUTPUT" train.cpp svm.cpp
    else
        exit 1
    fi
fi

echo
echo "产出: $OUTPUT"
if command -v file >/dev/null 2>&1; then
    file "$OUTPUT"
fi
