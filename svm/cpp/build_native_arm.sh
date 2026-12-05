#!/bin/bash
set -e

# ===== 在 ARM 板卡上本地编译（无需交叉工具链 / 虚拟机）=====
# 适用: RK3566 板卡自带 g++ 的场合，网络中断或虚拟机不可用时的兜底方案
#
# 用法:
#   ./build_native_arm.sh                 # 默认输出 svm_train_aarch64
#   OUTPUT=svm_train ./build_native_arm.sh  # 自定义输出文件名

CXX="${CXX:-g++}"
OUTPUT="${OUTPUT:-svm_train_aarch64}"

cd "$(dirname "$0")"

FLAGS="-O2 -std=c++11"
# 板端通常没有 libgomp/omp.h，探测通过才启用 OpenMP
if echo '#include <omp.h>' | $CXX -fopenmp -x c++ -E - >/dev/null 2>&1; then
    FLAGS="$FLAGS -fopenmp"
fi

echo "编译器: $($CXX --version | head -1)"
echo "命令:   $CXX $FLAGS -o $OUTPUT train.cpp svm.cpp"
$CXX $FLAGS -o "$OUTPUT" train.cpp svm.cpp

echo
echo "产出: $OUTPUT"
ls -l "$OUTPUT"
file "$OUTPUT" 2>/dev/null || true
