#!/bin/bash

cd kernel
python kernel_device_modules-6.18/scripts/gen_build_config.py --kernel-defconfig mediatek-bazel_defconfig --kernel-defconfig-overlays "mt6835_overlay.config mt6835_teegris_5_overlay.config" --kernel-build-config-overlays "" -m user -o ../out/target/product/a15x/obj/KERNEL_OBJ/build.config


export DEVICE_MODULES_DIR="kernel_device_modules-6.18"
export BUILD_CONFIG="../out/target/product/a15x/obj/KERNEL_OBJ/build.config"
export OUT_DIR="../out/target/product/a15x/obj/KLEAF_OBJ"
export DIST_DIR="../out/target/product/a15x/obj/KLEAF_OBJ/dist"
export DEFCONFIG_OVERLAYS="mt6835_overlay.config mt6835_teegris_5_overlay.config"
export SUPPORT_PLATFORM="mt6835"
export PROJECT="mgk_64_k618"
export ARCH="arm64"
export MODE="user"

./kernel_device_modules-6.18/build.sh
