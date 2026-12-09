#!/bin/sh
#
# qtmakeApp.sh
#
# Build or clean the project


path_cur=$(cd `dirname $0`; pwd)
cd $path_cur
lib_base_path="$path_cur/src/3rdparty"

#  显示命令参数 
usage()
{
    echo "----------------------------------------"
	  echo ""
	  echo "Please use parameters as follow"
	  echo "Clean   Mode: ./qtmakeApp.sh clean   "
	  echo "Debug   Mode: ./qtmakeApp.sh debug   [Product List] [Factory List]"
	  echo "Release Mode: ./qtmakeApp.sh release [Product List] [Factory List]"
	  echo ""
    echo ""
	  echo "***** Product List *****"
	  echo "----- 6SXZ-600G_335X   CG	  1024x768(IPC335x Serial TS) -----"
    echo ""
    echo ""
    echo "##### Factory List #####"
    echo "----- yangchuang   -----"
    echo "----- xinxin       -----"
	  echo "----------------------------------------"
}

# 校验参数
parse_args()
{
    # 至少需要一个参数
    if [ $# -lt 1 ]; then
        echo "Error: Missing mode parameter!"
        usage
        exit 1
    fi
    
    # 校验第一个参数
    case "$1" in
        clean)
          break;;
        debug|release)
          # Product 校验
          case "$2" in
                6SXZ-600G_335X)
                    break;;
                *)
                    echo "Error: Invalid Product: $2"
                    usage
                    exit 1;;
          esac

          # Factory 校验
          case "$3" in
                yangchuang|xinxin)
                break;;
                *)
                  echo "Error: Invalid Factory: $3"
                  usage
                  exit 1;;
                esac
          break;;
    *)
        usage
        exit 1;;
    esac
}

# 根据不同的厂家，设置不同的环境变量
config_env()
{
    case $3 in
        yangchuang)
           APP_DIR=app
	         REL_DIR=rel
           CC=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/bin/aarch64-linux-gnu-gcc
           CXX=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/bin/aarch64-linux-gnu-g++
           AR=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/bin/aarch64-linux-gnu-ar
           OBJCOPY=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/bin/aarch64-linux-gnu-objcopy
           RANLIB=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/bin/aarch64-linux-gnu-ranlib
           STRIP=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/bin/aarch64-linux-gnu-strip
	         QMAKE=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/sysroot/usr/local/qt5.15.15/bin/qmake
           PATH=/home/mcgs/sdk/rk3568-arm64-Qt5.15.15/sysroot/usr/local/qt5.15.15/bin/:$PATH
           lib_base_path=$lib_base_path/yangchuang
           break;;
        xinxin)
           APP_DIR=app
           REL_DIR=rel
           SYSROOT=/home/root123/project/Sysroot
           CC="aarch64-linux-gnu-gcc-12 --sysroot=$SYSROOT"
           CXX="aarch64-linux-gnu-g++-12 --sysroot=$SYSROOT"
           AR=aarch64-linux-gnu-ar
           OBJCOPY=aarch64-linux-gnu-objcopy
           RANLIB=aarch64-linux-gnu-ranlib
           STRIP=aarch64-linux-gnu-strip
           QMAKE=/home/root123/project/qt-rk3568/bin/qmake
           lib_base_path=$lib_base_path/xinxin
           break;;
    esac     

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
    MYJOBS=${MYJOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null)}
    # 获取失败时默认使用 4 个并行任务
    [ -n "$MYJOBS" ] || MYJOBS=4
    [ "$MYJOBS" -gt 12 ] && MYJOBS=12
}

# 编译
build()
{
    # 执行qmake
    $QMAKE "FACTORY=$3"             \
           "CROSS_COMPILE=1"        \
           "MYAPP_DIR=$APP_DIR"     \
           "QMAKE_CC=$CC"           \
           "QMAKE_CXX=$CXX"         \
           "QMAKE_AR=$AR cqs"       \
           "QMAKE_STRIP=$STRIP"     \
           "QMAKE_OBJCOPY=$OBJCOPY" \
           "QMAKE_RANLIB=$RANLIB"   \
           CONFIG+=$1

    QMAKE_RC=$?
    [ $QMAKE_RC -ne 0 ] && echo "qmake 失败" && exit 1

    make $1 -j${MYJOBS}
    $STRIP $APP_DIR/DuySorter

    if [ ! -f "$APP_DIR/DuySorter" ]; then
        echo "---编译上位机失败----!";
        exit 1
    fi
}

# 打包
package()
{
   echo "-------- begin package ---------------"
   mkdir -p $path_cur/$APP_DIR/lib/
   libdirs=`ls $lib_base_path`
   # 拷贝所有依赖的so库到app目录下
   for lib in $libdirs
   do
     if [ -d "$lib_base_path/$lib/arm/lib" ]; then
        cp -rf $lib_base_path/$lib/arm/lib/* $path_cur/$APP_DIR/lib/
     fi
   done

   # 给所有文件执行权限 
   chmod +x $path_cur/$APP_DIR/*

   # 删除静态库
   rm -rf $path_cur/$APP_DIR/lib/lib*.a
   
   if [ -d  "$path_cur/config/$2/" ]; then
      cp -rf $path_cur/config/$2/* $path_cur/$APP_DIR/
   else
      echo "$path_cur/config/$2/ 不存在! 打包失败!"
      exit 1
   fi

   # 版本号
   version=$(grep '^MYAPP_VERSION=' $path_cur/config/$2/DuySorter.conf | cut -d '=' -f2 |  tr -d '\r\n')
   pkg_name=duyiSorter_$2_$version.tar.gz
   rm -rf $pkg_name
   tar -czvf $pkg_name app
   echo "-------- end package, package name:$pkg_name ---------------"
}

# 校验参数
parse_args "$@"

# 设置环境
config_env "$@"

# 执行
case "$1" in
	clean)
		make distclean;
		exit 1;;
	debug|release)
		build "$@"
		break;;
	*)
		usage
		exit 1;;
esac

# 打包
package "$@"
