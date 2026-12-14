# SPDX-License-Identifier: GPL-2.0
#!/bin/bash
KERNEL_VERSION=kernel-$1
DEVICE_MODULES_DIR=kernel_device_modules-$1
ROOT_DIR=$(readlink -f $PWD)	# it would be kernel/ when run build.sh
SOURCE_FILE_ROOT_DIR=${ROOT_DIR}
if [[ "${ROOT_DIR}" != */kernel ]]; then
	SOURCE_FILE_ROOT_DIR=${ROOT_DIR}/kernel
fi
KERNEL_VERSION_NUM=$1
kleaf_toolchain=(
		"prebuilts/clang/host/linux-x86"
		"prebuilts/gcc/linux-x86/host/x86_64-linux-glibc2.17-4.8"
		"prebuilts/build-tools"
		"prebuilts/clang-tools"
		"prebuilts/kernel-build-tools"
		"prebuilts/rust"
		"prebuilts/rust-toolchain/linux-x86"
		"tools/mkbootimg"
		"prebuilts/ndk-r26"
		"external/argp-standalone"
		"external/dwarves"
		"external/obstack"
		"external/libcap-ng"
		"external/libcap"
		"external/bazel-contrib-bazel_features"
		"external/bazel-contrib-rules_devicetree"
		"external/bazel-skylib"
		"external/bazelbuild-bazel-central-registry"
		"external/bazelbuild-platforms"
		"external/bazelbuild-rules_cc"
		"external/bazelbuild-rules_license"
		"external/bazelbuild-rules_pkg"
		"external/bazelbuild-rules_python"
		"external/bazelbuild-rules_rust"
		"external/bazelbuild-rules_shell"
		"external/python/absl-py"
		"external/dtc"
		"external/kmod"
		"external/lz4"
		"external/pigz"
		"external/toybox"
		"external/zlib"
		"external/zopfli"
		"build/bazel_mgk_rules"
		"build/bazel_common_rules"
		"external/bazel-contrib-supply-chain"
        ${DEVICE_MODULES_DIR}
        ${KERNEL_VERSION}
	)
kleaf_toolchain_with_async=(
	"build/kernel"
)
vendor_repo="../vendor/mediatek"
build_env=$2
echo 12354 ${KERNEL_VERSION} ${ROOT_DIR} ${build_env} ${SOURCE_FILE_ROOT_DIR}

# kernel-x.x_build_env
if [ ! -d "${build_env}" ]; then
    mkdir -p ${build_env}
    mkdir -p "$(dirname ${ROOT_DIR}/${build_env}/vendor/mediatek)"
    ln -sf "$(readlink -f ${SOURCE_FILE_ROOT_DIR}/${vendor_repo})" ${ROOT_DIR}/${build_env}/vendor/mediatek
    echo "ln -sf "$(readlink -f ${SOURCE_FILE_ROOT_DIR}/${vendor_repo})" ${ROOT_DIR}/${build_env}/vendor/mediatek"
    for folder in "${kleaf_toolchain_with_async[@]}";do
        mkdir -p "$(dirname "${build_env}/${folder}")"
        match=$(ls -d ${SOURCE_FILE_ROOT_DIR}/${folder}-${KERNEL_VERSION_NUM} 2>/dev/null | head -n 1)
        echo match is ${match}
        if [[ -n "$match" && -d "$match" ]]; then
			source_folder=${match}
		else
			source_folder=${SOURCE_FILE_ROOT_DIR}/${folder}
		fi
        rsync -aL "${source_folder}/" "${ROOT_DIR}/${build_env}/${folder}/"
        echo "create rsync link: rsync -aL ${source_folder} ${ROOT_DIR}/${build_env}/${folder}/"
    done
    for folder in "${kleaf_toolchain[@]}";do
        mkdir -p "$(dirname "${build_env}/${folder}")"
        match=$(ls -d ${SOURCE_FILE_ROOT_DIR}/${folder}-${KERNEL_VERSION_NUM} 2>/dev/null | head -n 1)
        echo match is ${match}
        if [[ -n "$match" && -d "$match" ]]; then
			source_folder=${match}
		else
			source_folder=${SOURCE_FILE_ROOT_DIR}/${folder}
		fi
        ln -sf "$(readlink -f ${source_folder})" "${ROOT_DIR}/${build_env}/${folder}"
        echo "create symbol link  ln -sf ${source_folder} ${ROOT_DIR}/${build_env}/${folder}"
    done
    ln -sf ${ROOT_DIR}/${build_env}/build/bazel_mgk_rules/bzlmod/mgk.MODULE.bazel  ${ROOT_DIR}/${build_env}/MODULE.bazel
    ln -sf ${ROOT_DIR}/${build_env}/build/kernel/kleaf/bazel.sh  ${ROOT_DIR}/${build_env}/tools/bazel
fi
