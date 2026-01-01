#!/bin/bash

# 修复 contrib/lib 目录下所有损坏的符号链接
# 使用方法: bash fix_symbolic_links.sh

# 获取脚本所在目录
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TARGET_DIR="$SCRIPT_DIR/contrib/lib"

# 检查目标目录是否存在
if [ ! -d "$TARGET_DIR" ]; then
    echo "错误: 找不到目录 $TARGET_DIR"
    echo "请确保在工程根目录下运行此脚本"
    exit 1
fi

# 切换到目标目录
cd "$TARGET_DIR" || exit 1

echo "开始修复符号链接..."
echo "脚本位置: $SCRIPT_DIR"
echo "修复目录: $(pwd)"
echo ""

# 修复函数
fix_link() {
    local link_name=$1
    local target_file=$2
    
    if [ -z "$target_file" ] || [ ! -f "$target_file" ]; then
        echo "  警告: 找不到目标文件 $target_file，跳过 $link_name"
        return 1
    fi
    
    # 删除损坏的文件
    if [ -f "$link_name" ] || [ -L "$link_name" ]; then
        rm -f "$link_name"
    fi
    
    # 创建新的符号链接
    ln -s "$target_file" "$link_name"
    
    if [ $? -eq 0 ]; then
        echo "  ✓ 修复: $link_name -> $target_file"
        return 0
    else
        echo "  ✗ 失败: 无法创建 $link_name"
        return 1
    fi
}

# 手动修复已知的库文件
echo "修复已知的库文件..."

# easymedia
fix_link "libeasymedia.so.1" "libeasymedia.so.1.0.1"
fix_link "libeasymedia.so" "libeasymedia.so.1"

# drm
fix_link "libdrm.so.2" "libdrm.so.2.4.0"
fix_link "libdrm.so" "libdrm.so.2"

# crypto
fix_link "libcrypto.so" "libcrypto.so.1.1"

# ssl
if [ -f "libssl.so.1.1" ]; then
    fix_link "libssl.so" "libssl.so.1.1"
fi

# asound
if [ -f "libasound.so.2.0.0" ]; then
    fix_link "libasound.so.2" "libasound.so.2.0.0"
    fix_link "libasound.so" "libasound.so.2"
fi

# avformat
if [ -f "libavformat.so.58.20.100" ]; then
    fix_link "libavformat.so.58" "libavformat.so.58.20.100"
    fix_link "libavformat.so" "libavformat.so.58"
fi

# avcodec
if [ -f "libavcodec.so.58.35.100" ]; then
    fix_link "libavcodec.so.58" "libavcodec.so.58.35.100"
    fix_link "libavcodec.so" "libavcodec.so.58"
fi

# avutil
if [ -f "libavutil.so.56.22.100" ]; then
    fix_link "libavutil.so.56" "libavutil.so.56.22.100"
    fix_link "libavutil.so" "libavutil.so.56"
fi

# swresample
if [ -f "libswresample.so.3.3.100" ]; then
    fix_link "libswresample.so.3" "libswresample.so.3.3.100"
    fix_link "libswresample.so" "libswresample.so.3"
fi

# avfilter
if [ -f "libavfilter.so.7.40.101" ]; then
    fix_link "libavfilter.so.7" "libavfilter.so.7.40.101"
    fix_link "libavfilter.so" "libavfilter.so.7"
fi

# v4l2
if [ -f "libv4l2.so.0.0.0" ]; then
    fix_link "libv4l2.so.0" "libv4l2.so.0.0.0"
    fix_link "libv4l2.so" "libv4l2.so.0"
fi

# v4lconvert
if [ -f "libv4lconvert.so.0.0.0" ]; then
    fix_link "libv4lconvert.so.0" "libv4lconvert.so.0.0.0"
    fix_link "libv4lconvert.so" "libv4lconvert.so.0"
fi

# rga
if [ -f "librga.so.2.0.0" ]; then
    fix_link "librga.so.2" "librga.so.2.0.0"
    fix_link "librga.so" "librga.so.2"
fi

# sqlite3
if [ -f "libsqlite3.so.0.8.6" ]; then
    fix_link "libsqlite3.so.0" "libsqlite3.so.0.8.6"
    fix_link "libsqlite3.so" "libsqlite3.so.0"
fi

# z
if [ -f "libz.so.1.2.11" ]; then
    fix_link "libz.so.1" "libz.so.1.2.11"
    fix_link "libz.so" "libz.so.1"
fi

# OpenVX
if [ -f "libOpenVX.so.1.2" ]; then
    fix_link "libOpenVX.so.1" "libOpenVX.so.1.2"
    fix_link "libOpenVX.so" "libOpenVX.so.1"
fi

# liveMedia
if [ -f "libliveMedia.so.61.0.0" ]; then
    fix_link "libliveMedia.so.61" "libliveMedia.so.61.0.0"
    fix_link "libliveMedia.so" "libliveMedia.so.61"
fi

# BasicUsageEnvironment
if [ -f "libBasicUsageEnvironment.so.1.0.0" ]; then
    fix_link "libBasicUsageEnvironment.so.1" "libBasicUsageEnvironment.so.1.0.0"
    fix_link "libBasicUsageEnvironment.so" "libBasicUsageEnvironment.so.1"
fi

# UsageEnvironment
if [ -f "libUsageEnvironment.so.3.1.0" ]; then
    fix_link "libUsageEnvironment.so.3" "libUsageEnvironment.so.3.1.0"
    fix_link "libUsageEnvironment.so" "libUsageEnvironment.so.3"
fi

# groupsock
if [ -f "libgroupsock.so.8.1.1" ]; then
    fix_link "libgroupsock.so.8" "libgroupsock.so.8.1.1"
    fix_link "libgroupsock.so" "libgroupsock.so.8"
fi

# iconv
if [ -f "libiconv.so.2.6.0" ]; then
    fix_link "libiconv.so.2" "libiconv.so.2.6.0"
    fix_link "libiconv.so" "libiconv.so.2"
fi

# charset
if [ -f "libcharset.so.1.0.0" ]; then
    fix_link "libcharset.so.1" "libcharset.so.1.0.0"
    fix_link "libcharset.so" "libcharset.so.1"
fi

# onig
if [ -f "libonig.so.5.2.0" ]; then
    fix_link "libonig.so.5" "libonig.so.5.2.0"
    fix_link "libonig.so" "libonig.so.5"
fi

# paho-mqtt3a
if [ -f "libpaho-mqtt3a.so.1.3" ]; then
    fix_link "libpaho-mqtt3a.so.1" "libpaho-mqtt3a.so.1.3"
    fix_link "libpaho-mqtt3a.so" "libpaho-mqtt3a.so.1"
fi

# rockchip_mpp
if [ -f "librockchip_mpp.so.1" ]; then
    fix_link "librockchip_mpp.so" "librockchip_mpp.so.1"
elif [ -f "librockchip_mpp.so.0" ]; then
    fix_link "librockchip_mpp.so" "librockchip_mpp.so.0"
fi

# rockchip_vpu
if [ -f "librockchip_vpu.so.1" ]; then
    fix_link "librockchip_vpu.so" "librockchip_vpu.so.1"
elif [ -f "librockchip_vpu.so.0" ]; then
    fix_link "librockchip_vpu.so" "librockchip_vpu.so.0"
fi

# drm_rockchip
if [ -f "libdrm_rockchip.so.1.0.0" ]; then
    fix_link "libdrm_rockchip.so.1" "libdrm_rockchip.so.1.0.0"
    fix_link "libdrm_rockchip.so" "libdrm_rockchip.so.1"
fi

echo ""
echo "修复完成！"
echo ""
echo "验证修复结果（显示前10个符号链接）："
ls -la *.so 2>/dev/null | head -10
echo ""
echo "如果看到箭头 '->'，说明符号链接创建成功！"

