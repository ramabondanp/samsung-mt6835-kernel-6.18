# SPDX-License-Identifier: GPL-2.0
#!/bin/bash

set -e

DEVICE_MODULES_DIR=$(basename $(dirname $0))
source "${DEVICE_MODULES_DIR}/kernel/kleaf/_setup_env.sh"

build_scope=internal
if [ ! -d "vendor/mediatek/tests/kernel" ]
then
  build_scope=customer
fi

KLEAF_OUT=("--output_root=${OUT_DIR} --output_base=${OUT_DIR}/bazel/output_user_root/output_base")
KLEAF_ARGS=("${DEBUG_ARGS} ${SANDBOX_ARGS} --experimental_writable_outputs --allow_ddk_unsafe_headers=1 \
            --config=stamp --repo_manifest=$(readlink -f ${DEVICE_MODULES_DIR}/fake_manifest.xml) \
            --//build/bazel_mgk_rules:kernel_version=${KERNEL_VERSION_NUM} \
            --experimental_optimize_ddk_config_actions \
            --user_ddk_unsafe_headers=//${DEVICE_MODULES_DIR}:mtk_use_gki_unsafe_headers --noincompatible_disallow_empty_glob ")

set -x

OGKI_ARGS=("--defconfig_fragment=//${KERNEL_VERSION}:galaxy_ogki_defconfig")
export SOURCE_DATE_EPOCH=""

(
  tools/bazel ${KLEAF_OUT} run ${KLEAF_ARGS} ${OGKI_ARGS} //${KERNEL_VERSION}:kernel_aarch64_abi_dist \
    -- --destdir=${DIST_DIR}/abi
)

abi_stg_path=${OUT_DIR}/dist/abi/abi.stg
cp ${abi_stg_path} ${OUT_DIR}/.

gki_info_path=${OUT_DIR}/dist/${DEVICE_MODULES_DIR}/${PROJECT}_kernel_aarch64_gki_artifacts.${MODE}/gki-info.txt
cp ${gki_info_path} ${OUT_DIR}/.

