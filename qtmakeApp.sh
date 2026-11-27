#!/bin/sh
#
# qtmakeApp.sh
#
# Build or clean the project

path_cur=$(cd `dirname $0`; pwd)
cd $path_cur
lib_base_path="$path_cur/src/3rdparty"

# global param #
PLATFORM_335X=1

# 3rdparty 依赖包目录名 (opencv/openssl/libssh2/unilog/spdlog 所在子目录)
# 默认 xinxin, 可用环境变量覆盖: FACTORY=yangchuang ./qtmakeApp.sh release 6SXZ-600G_335X
MYFACTORY=${FACTORY:-xinxin}
# machine type
MACHINE_CG=15

# product type
OPT_PRODUCT_ANCOO_GENERAL=1

# custom req
MYCUSTOM_REQ_TMP=0

# global function
print_usage()
{
	echo "----------------------------------------"
	echo ""
	echo "Please use parameters as follow"
	echo "Clean   Mode: ./qtmakeApp.sh clean   "
	echo "Debug   Mode: ./qtmakeApp.sh debug   [Product List]"
	echo "Release Mode: ./qtmakeApp.sh release [Product List]"
	echo ""
	echo "***** Product List *****"
	echo "6SXZ-600G_335X            	CG	1024x768(IPC335x Serial TS)"
	echo "----------------------------------------"
}

print_conf()
{
	if [ $# -ne 10 ]
	then
		echo "****************************************"
		echo ""
		echo "error : failed to create configure file"
		echo ""
		echo "****************************************"
		exit 1
	fi

	cat <<-!EOF > $1
	[Lcd]
	MYLCD_WID=$2
	MYLCD_HEI=$3

	[Touch]
	MYTSMODE=$4

	[Machine]
	MYMACHINE=$5

	[Product]
	MYPRODUCT=$6

	[Version]
	MYAPP_NAME=$7
	MYAPP_VERSION=$8
	MYAPP_SVN=$9

	[Custom]
	MYCUSTOM_REQ=$MYCUSTOM_REQ_TMP
	!EOF

	until [ -z "$1" ]
	do
		echo "$1"
		shift
	done
}

# check parameter
if [ $# -gt 2 ]
then
	print_usage
	exit 1
fi

# debug && release && clean
case "$1" in
	"clean")
		make distclean;
		exit 1;;
	"debug")
		MYMODEOPT="debug";
		break;;
	"release")
		MYMODEOPT="release";
		if [ "$NO_BUILD" != "1" ]; then
		  make distclean;
		fi
		break;;
	*)
		print_usage
		exit 1;;
esac

# product list
case "$2" in
        "6SXZ-600G_335X")
		MYLCD_WID_TMP=1024;
		MYLCD_HEI_TMP=768;
		MYVERSION_RELEASE="V1.06";
		MYVERSION_TMP="V1.06";
		MYMACHINE_TMP=$MACHINE_CG;
		MYPRODUCT_TMP=$OPT_PRODUCT_ANCOO_GENERAL;
		MYPRDOPT=$2;
        MYCUSTOM_REQ_TMP=0;
		MYAIMODE=0;
		MYTSMODE=0;
		break;;
	*)
		print_usage
		exit 1;;
esac


# platform
#if [[ $2 == *335X* ]]; then

# ====== VM 交叉编译工具链 (Ubuntu gcc-12 aarch64 + Sysroot) ======
SYSROOT=/home/root123/project/Sysroot
ARM_QT_LIBS=$SYSROOT/usr/lib/aarch64-linux-gnu
QMAKE=/usr/bin/qmake
CROSS=aarch64-linux-gnu
GCC_VER=12
APP_DIR=app
REL_DIR=rel

export PATH=$PATH

CC="$CROSS-gcc-$GCC_VER --sysroot=$SYSROOT"
CXX="$CROSS-g++-$GCC_VER --sysroot=$SYSROOT"
AR="$CROSS-ar"
LINK="$CROSS-g++-$GCC_VER --sysroot=$SYSROOT"
STRIP="$CROSS-strip"
OBJCOPY="$CROSS-objcopy"
RANLIB="$CROSS-ranlib"

export CC CXX AR LINK STRIP OBJCOPY RANLIB

# 编译加速: ccache (如已安装)
if command -v ccache >/dev/null 2>&1; then
    export CXX="ccache $CXX"
    export CC="ccache $CC"
    export CCACHE_MAXSIZE=5G
    CCACHE_STR=" ccache=开"
else
    CCACHE_STR=""
fi

# VM 内存有限（3G），并行过高会 OOM 导致虚拟机崩溃
MYJOBS=${MYJOBS:-$(nproc)}
[ "$MYJOBS" -gt 12 ] && MYJOBS=12
echo "========================================"
echo "  VM 交叉编译: Ubuntu gcc-$GCC_VER aarch64$CCACHE_STR"
echo "  FACTORY=$MYFACTORY"
echo "  Sysroot=$SYSROOT"
echo "  CC=$CC"
echo "  并行作业=${MYJOBS}"
echo "========================================"

# set global parameters for qmake (全部命令行传递, VM 交叉编译必须)
$QMAKE \
    FACTORY=$MYFACTORY \
    CROSS_COMPILE=1 \
    MYAPP_DIR=$APP_DIR \
    MYLCD_WID=$MYLCD_WID_TMP \
    MYLCD_HEI=$MYLCD_HEI_TMP \
    MYAIMODE=$MYAIMODE \
    MYPLATFORM=$MYPLATFORM \
    "QMAKE_CC=$CC" \
    "QMAKE_CXX=$CXX" \
    "QMAKE_LINK=$LINK" \
    "QMAKE_LINK_C=$CC" \
    "QMAKE_AR=$AR cqs" \
    "QMAKE_STRIP=$STRIP" \
    "QMAKE_OBJCOPY=$OBJCOPY" \
    "QMAKE_RANLIB=$RANLIB" \
    CONFIG+=$MYMODEOPT

# qmake 验证
QMAKE_RC=$?
echo "qmake EXIT=$QMAKE_RC"
[ $QMAKE_RC -ne 0 ] && echo "❌ qmake 失败" && exit 1
echo "Makefile CC=$(grep '^CC ' Makefile.Release 2>/dev/null | head -1)"
echo "Makefile CXX=$(grep '^CXX ' Makefile.Release 2>/dev/null | head -1)"

# ====== perl 修复: host qmake 写死的 x86_64 Qt 绝对路径 ======
# 必须替换为 ARM Sysroot 路径, 否则链接报 "File in wrong format"
if [ -f Makefile.Release ]; then
  echo "perl 修复 x86_64 Qt 路径..."
  perl -i -pe "s|/usr/lib/x86_64-linux-gnu/lib(Qt5[A-Za-z]+)\.so|-L$ARM_QT_LIBS -l\$1|g" Makefile.Release
  perl -i -pe "s|/usr/lib/x86_64-linux-gnu/lib(GL)\.so|-L$ARM_QT_LIBS -l\$1|g" Makefile.Release
  perl -i -pe "s|-L/usr/lib/x86_64-linux-gnu|-L$ARM_QT_LIBS|g" Makefile.Release
  X86_LEFT=$(grep -c '/usr/lib/x86_64-linux-gnu/libQt' Makefile.Release 2>/dev/null || true)
  X86_LEFT=${X86_LEFT:-0}
  echo "x86_64 Qt 残留: $X86_LEFT"
  [ "$X86_LEFT" -gt 0 ] && echo "❌ 仍有 $X86_LEFT 处 x86_64 Qt 路径未替换" && exit 1
fi

# ------ 备份 app/ 关键文件 ------
# distclean 只删 app/DuySorter 二进制, 其他脚本配置会保留
# NO_BUILD=1 时跳过备份恢复 (根本不会跑 distclean)
if [ "$NO_BUILD" != "1" ]; then
  APP_BACKUP=/tmp/duyi_app_backup_$$
  mkdir -p $APP_BACKUP
  for f in DuySorter.conf mystart.sh myrestart.sh env.sh wifi.sh check_and_mount_usb.sh log.properties norm_train i18n OpenVPN db; do
    if [ -e "$APP_DIR/$f" ]; then
      cp -rf "$APP_DIR/$f" $APP_BACKUP/ 2>/dev/null
    fi
  done
  echo ">> 关键文件已备份到 $APP_BACKUP"
fi

# set global parameters for app
MYCONFFILE="$APP_DIR/DuySorter.conf"
#MYSVN_TMP=`svn info | awk 'BEGIN{FS=": "} $1=="Revision" || $1=="版本" {print $2}'`
MYSVN_TMP=35

MYCONF=`cat <<EOF
${MYCONFFILE}
${MYLCD_WID_TMP}
${MYLCD_HEI_TMP}
${MYTSMODE}
${MYMACHINE_TMP}
${MYPRODUCT_TMP}
${MYPRDOPT}
${MYVERSION_RELEASE}
${MYSVN_TMP}
${MYCUSTOM_REQ_TMP}
EOF`


print_conf $MYCONF

if [ "$NO_BUILD" = "1" ]; then
  echo ">> NO_BUILD=1, 跳过编译, 直接打包"
else
  # build (qmake 已在前面执行, 这里直接 make)
  echo ">> make $MYMODEOPT -j${MYJOBS}"
  make $MYMODEOPT -j${MYJOBS}
  # check compile 
  if [ $? -ne 0 ]
  then
  	echo "complie erro ,Please check program"
  	exit 1
  fi
  
  # strip executable file
  $STRIP $APP_DIR/DuySorter

  # ------ 翻译文件收尾 ------
  # CONFIG += lrelease 让 Makefile 在 make 时自动编 .ts → .qm (产物在 i18n/)
  # 这里只需把 .qm 拷到运行目录 app/i18n/, 再同步 Qt 内置翻译
  echo ">> [i18n] 同步翻译文件到 $APP_DIR/i18n/"
  mkdir -p $APP_DIR/i18n
  cp -f i18n/*.qm $APP_DIR/i18n/ 2>/dev/null
  N_QM=$(ls $APP_DIR/i18n/*.qm 2>/dev/null | wc -l | tr -d ' ')
  echo "   ✅ $N_QM 个项目 .qm"
  # Qt 内置翻译 (qtbase_zh_CN.qm 等) —— 让 QFileDialog/QMessageBox 也翻译
  QT_TRANSLATIONS_DIR=$(dirname $QMAKE)/../translations
  if [ -d "$QT_TRANSLATIONS_DIR" ]; then
    for qt_qm in qtbase_zh_CN.qm qtbase_zh_TW.qm qtbase_en.qm; do
      if [ -f "$QT_TRANSLATIONS_DIR/$qt_qm" ]; then
        cp -f "$QT_TRANSLATIONS_DIR/$qt_qm" $APP_DIR/i18n/
        echo "   + $qt_qm"
      fi
    done
  fi
fi

# ------ 恢复 app/ 关键文件 ------
if [ "$NO_BUILD" != "1" ]; then
  for f in $APP_BACKUP/*; do
    name=$(basename "$f")
    # -s: 不存在或为 0 字节都要恢复, 避免 distclean/qmake 留下的空文件进安装包
    if [ ! -s "$APP_DIR/$name" ]; then
      echo "   恢复: $name"
      cp -rf "$f" "$APP_DIR/"
    fi
  done
  rm -rf $APP_BACKUP
  echo ">> 关键文件已恢复"
fi

# debug mode: exit
#if [ $MYMODEOPT = "debug" ]
#then
#	exit 0
#fi


# release mode: 打包升级包
# 包顶层为 tar_app/，供目标机 mystart.sh 解压后 "mv tar_app/* ." 使用
#

# ------ 第一步：把所有运行时 .so 统一复制到 $APP_DIR/lib/ ------
# 规范: 所有 ARM .so 必须放 src/3rdparty/<name>/arm/lib/
# 现支持: 扁平库 libts + 工厂目录 $MYFACTORY 下的 opencv/openssl/libssh2/unilog/spdlog
# tun.ko / fonts 等非 .so 运行时资源保持在 app/lib/ 不动

echo ">> [1/3] 同步 3rdparty ARM .so -> $APP_DIR/lib/"

# 清空旧 .so, 避免版本残留 (不删 tun.ko/fonts/)
find $path_cur/$APP_DIR/lib -maxdepth 1 -type l -delete
find $path_cur/$APP_DIR/lib -maxdepth 1 -name '*.so*' -type f -delete

# 拷贝规则 (防止同名库互相覆盖):
#   1) 扁平库 <lib>/arm/lib        —— 如 libts, 直接拷贝
#   2) 工厂目录 <factory>/<lib>/arm/lib —— 只展开当前 FACTORY (默认 xinxin),
#      其他工厂目录 (如 yangchuang) 一律跳过, 避免 xinxin/yangchuang 同名 .so 覆盖
for lib in $(ls $lib_base_path); do
  # 情况1: 扁平库
  if [ -d "$lib_base_path/$lib/arm/lib" ]; then
     # -L: 跟随软链拷实体, 避免断裂软链进入包
     echo "   - $lib"
     cp -Lf $lib_base_path/$lib/arm/lib/*.so* $path_cur/$APP_DIR/lib/ 2>/dev/null || true
     continue
  fi
  # 情况2: 工厂目录 (子库形如 <factory>/<lib>/arm/lib)
  OTHER_FACTORY=""
  for sublib in "$lib_base_path/$lib"/*/arm/lib; do
     [ -d "$sublib" ] || continue
     if [ "$lib" = "$MYFACTORY" ]; then
        subname=$(echo "$sublib" | awk -F/ '{print $(NF-2)}')
        echo "   - $lib/$subname"
        cp -Lf $sublib/*.so* $path_cur/$APP_DIR/lib/ 2>/dev/null || true
     else
        OTHER_FACTORY="$lib"
     fi
  done
  [ -n "$OTHER_FACTORY" ] && echo "   - 跳过非当前工厂目录: $OTHER_FACTORY (MYFACTORY=$MYFACTORY)"
done

# 重建软链 (cp -L 后软链信息丢失, 必须按 SOVERSION 重建)
# 规则: 对每个实体 .so 文件, 自动推断:
#   libssh2.so.1.0.1 → libssh2.so.1 (MAJOR=1) → libssh2.so
#   libcrypto.so.1.1 → libcrypto.so.1 (MAJOR=1) → libcrypto.so
#   libts.so.0.10.1  → libts.so.0  (MAJOR=0)  → libts.so
#   libopencv_core.so.405 → libopencv_core.so (两段式, 数字本身就是兼容版本)
cd $path_cur/$APP_DIR/lib

# 先删所有旧软链, 保证干净
find . -maxdepth 1 -type l -delete

# 对每个实体 .so 文件, 自动按 SOVERSION 重建软链
for sofile in $(find . -maxdepth 1 -type f -name '*.so*' -printf '%f\n'); do
  base=$(echo "$sofile" | sed -E 's/\.so\..*$//')   # libssh2, libcrypto, ...

  # 三段+式: libssh2.so.1.0.1 / libcrypto.so.1.1 / libts.so.0.10.1
  # → 先建 libX.so.MAJOR -> 实体, 再建 libX.so -> libX.so.MAJOR
  if echo "$sofile" | grep -qE '\.so\.[0-9]+\.[0-9]+(\.[0-9]+)?$'; then
    major=$(echo "$sofile" | sed -E 's/.*\.so\.([0-9]+)\..*/\1/')
    ln -sf "$sofile"   "${base}.so.${major}"
    ln -sf "${base}.so.${major}" "${base}.so"
    echo "   + ${base}.so.${major} -> ${sofile},  ${base}.so -> ${base}.so.${major}"

  # 两段式: libopencv_core.so.405 / libts.so.0
  # → 只建 libX.so -> 实体 (数字本身就是兼容版本号)
  elif echo "$sofile" | grep -qE '\.so\.[0-9]+$'; then
    ln -sf "$sofile" "${base}.so"
  fi
done

# 校验: 所有 .so 软链必须能 resolve
echo ">> [1.5/3] 软链完整性校验"
LINK_BAD=0
cd $path_cur/$APP_DIR/lib
for f in $(ls -1 *.so* 2>/dev/null); do
  if [ -L "$f" ]; then
    target=$(readlink "$f")
    if [ ! -e "$target" ] && [ ! -e "$(dirname $f)/$target" ]; then
      echo "   !! BROKEN LINK: $f -> $target"
      LINK_BAD=$((LINK_BAD+1))
    fi
  fi
done
if [ $LINK_BAD -eq 0 ]; then
  echo "   ✅ 所有软链 OK"
else
  echo "   ❌ 发现 $LINK_BAD 个断裂软链, 请检查 src/3rdparty!"
  exit 1
fi

# 校验: 关键库必须存在, 防止工厂目录配置错误打出缺库包
MISSING_LIB=""
for need in libopencv_core libopencv_imgproc libopencv_imgcodecs libcrypto libssl libunilog libssh2; do
  if ! ls ${need}.so* >/dev/null 2>&1; then
     MISSING_LIB="$MISSING_LIB $need"
  fi
done
if [ -n "$MISSING_LIB" ]; then
  echo "   ❌ 缺少关键库:$MISSING_LIB (MYFACTORY=$MYFACTORY)"
  exit 1
fi
echo "   ✅ 关键库齐全"

echo ">> lib 概览:"
ls -la $path_cur/$APP_DIR/lib/ | grep -E '\.so|tun\.ko'

# ------ 第二步：组装 tar_app/ ------
cd $path_cur   # 回到项目根目录 (lib 处理环节 cd 过 lib/ 子目录)
rm -rf tar_app
mkdir -p tar_app/userdata/db

cp -rf $path_cur/$APP_DIR/DuySorter      tar_app/
cp -rf $path_cur/$APP_DIR/DuySorter.conf tar_app/
cp -rf $path_cur/$APP_DIR/mystart.sh     tar_app/
cp -rf $path_cur/$APP_DIR/env.sh         tar_app/
cp -rf $path_cur/$APP_DIR/myrestart.sh   tar_app/
cp -rf $path_cur/$APP_DIR/wifi.sh        tar_app/
cp -rf $path_cur/$APP_DIR/check_and_mount_usb.sh tar_app/
cp -rf $path_cur/$APP_DIR/log.properties tar_app/
cp -rf $path_cur/$APP_DIR/norm_train     tar_app/
cp -rf $path_cur/$APP_DIR/i18n           tar_app/
cp -rf $path_cur/$APP_DIR/lib            tar_app/
cp -rf $path_cur/$APP_DIR/OpenVPN        tar_app/

# 方案配置目录 (cnf + cnf.board) —— 初始配置/方案模板，不是运行时生产数据
# 必须打包，否则全新部署的板卡没有初始方案文件
if [ -d "$path_cur/$APP_DIR/cnf" ]; then
  cp -rf $path_cur/$APP_DIR/cnf          tar_app/
fi
if [ -d "$path_cur/$APP_DIR/cnf.board" ]; then
  cp -rf $path_cur/$APP_DIR/cnf.board    tar_app/
fi

# userdata/db —— 把编译机上当前 app/db/sorter.db 打包进去（方案/AI模型/用户配置）
# 全新部署的板卡需要这份初始库，用户升级时手动覆盖即可
if [ -d "$path_cur/$APP_DIR/db" ]; then
  cp -rf $path_cur/$APP_DIR/db/*        tar_app/userdata/db/
fi

# 校验: 关键文件不能缺 (cp 失败时立刻退出, 避免出坏包)
MISSING=""
for f in DuySorter DuySorter.conf mystart.sh myrestart.sh env.sh lib i18n log.properties; do
  [ -e "tar_app/$f" ] || MISSING="$MISSING $f"
done
if [ -n "$MISSING" ]; then
  echo "❌ 关键文件缺失:$MISSING"
  echo "   请确认 $APP_DIR/ 目录完整!"
  rm -rf tar_app
  exit 1
fi

# 确保所有启动脚本有可执行权限（源文件权限可能不是 755）
chmod +x tar_app/DuySorter tar_app/mystart.sh tar_app/myrestart.sh \
         tar_app/env.sh tar_app/wifi.sh tar_app/check_and_mount_usb.sh

mkdir -p $REL_DIR
TAR_NAME="duyiSorter_${MYPRDOPT}_${MYVERSION_RELEASE}_${MYSVN_TMP}.tar.xz"
rm -f $REL_DIR/$TAR_NAME
tar -cJf $REL_DIR/$TAR_NAME tar_app
rm -rf tar_app

# 最终校验: 包不能太小 (正常 > 5MB, 小于 1MB 肯定是坏包)
PKG_SIZE=$(stat -c%s $REL_DIR/$TAR_NAME 2>/dev/null || stat -f%z $REL_DIR/$TAR_NAME 2>/dev/null)
if [ "$PKG_SIZE" -lt 1000000 ]; then
  echo "❌ tar.xz 只有 $PKG_SIZE 字节, 坏包! (正常 > 5MB)"
  exit 1
fi

echo "✅ 打包完成: $REL_DIR/$TAR_NAME ($(( PKG_SIZE / 1024 )) KB)"


#压缩 tar -cvf archive.tar.xz ./资料/ 得到 archive.tar.xz
#解压 tar -xvf archive.tar.xz -C ~/       -C 解压到 ~/ 中

