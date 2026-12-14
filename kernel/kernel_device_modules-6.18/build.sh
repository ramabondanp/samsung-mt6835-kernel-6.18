# SPDX-License-Identifier: GPL-2.0
#!/bin/bash

set -e

DEVICE_MODULES_DIR=$(basename $(dirname $0))
source "${DEVICE_MODULES_DIR}/kernel/kleaf/_setup_env.sh"

# Generate OGKI files
set -x

src_hash=$(find ../${KERNEL_VERSION} -type f \
        -not -path "*/.git/*" \
        -not -name ".git*" \
        -not -name "workspace_status.json" \
        -print0 \
        | LC_ALL=C sort -z \
        | xargs -0 sha256sum \
        | sha256sum \
        | cut -d' ' -f1)
echo -n "${src_hash}" > ./common_hash
echo "sha256sum of common: ${src_hash}"

SOURCE_DATE_EPOCH=`date "+%s"`
OGKI_SCMVERSION="{\"SCMVERSION\":\"-p${src_hash:0:7}-ab${BUILD_NUMBER}\", \"SOURCE_DATE_EPOCH\":${SOURCE_DATE_EPOCH}}"
echo "${OGKI_SCMVERSION}" > ./kernel-${KERNEL_VERSION_NUM}/workspace_status.json

export SOURCE_DATE_EPOCH=""

if [ "${TARGET_BUILD_VARIANT}" = "user" ]; then
  echo "Create a tarball of the kernel common folder for OGKI approval.."
  tar cvf common.tar.gz -C ../ ${KERNEL_VERSION}
fi

set +x

build_scope=internal
if [ ! -d "vendor/mediatek/tests/kernel" ]
then
  build_scope=customer
fi

if [ -z ${TARGET} ]
then
  TARGET=${build_scope}_modules_install
  KLEAF_BUILD_TARGET=//${DEVICE_MODULES_DIR}:${PROJECT}_${TARGET}.${MODE}
else
  KLEAF_BUILD_TARGET=${TARGET}.${MODE}
fi

KLEAF_DIST_TARGET=//${DEVICE_MODULES_DIR}:${PROJECT}_${build_scope}_dist.${MODE}
KLEAF_OUT=("--output_root=${OUT_DIR} --output_base=${OUT_DIR}/bazel/output_user_root/output_base")
KLEAF_ARGS=("${DEBUG_ARGS} ${SANDBOX_ARGS} \
	--config=stamp --repo_manifest=${ROOT_DIR}/${DEVICE_MODULES_DIR}/fake_manifest.xml \
	--defconfig_fragment=//${KERNEL_VERSION}:galaxy_ogki_defconfig \
	--experimental_writable_outputs --allow_ddk_unsafe_headers=1 \
	--//build/bazel_mgk_rules:kernel_version=${KERNEL_VERSION_NUM} \
	--experimental_optimize_ddk_config_actions \
	--user_ddk_unsafe_headers=//${DEVICE_MODULES_DIR}:mtk_use_gki_unsafe_headers --noincompatible_disallow_empty_glob ")

if [ "${MODE}" != "user" ]; then
KLEAF_ARGS=("${KLEAF_ARGS} \
	--//build/kernel/kleaf:kmi_symbol_list_violations_check=False")
fi

set -x
(
if [[ "${DEFCONFIG_OVERLAYS}" == *mt6886_overlay* ]]; then
  cd ${build_env}
fi
  tools/bazel ${KLEAF_OUT} build ${KLEAF_ARGS} //${DEVICE_MODULES_DIR}:${PROJECT}_kernel_aarch64.${MODE}
  tools/bazel ${KLEAF_OUT} build ${KLEAF_ARGS} ${KLEAF_BUILD_TARGET}
  tools/bazel ${KLEAF_OUT} run ${KLEAF_ARGS} \
	--nokmi_symbol_list_violations_check ${KLEAF_DIST_TARGET} -- --destdir=${OUT_DIR}/dist
)

mgk_aarch64_config=${OUT_DIR}/bazel/output_user_root/output_base/execroot/_main/bazel-out/k8-fastbuild/bin/${DEVICE_MODULES_DIR}/${PROJECT}.${MODE}_config/out_dir/.config
cp ${mgk_aarch64_config} ${OUT_DIR}/${PROJECT}_${MODE}.config

ack_aarch64_config=${OUT_DIR}/bazel/output_user_root/output_base/execroot/_main/bazel-out/k8-fastbuild/bin/${DEVICE_MODULES_DIR}/${PROJECT}_kernel_aarch64.${MODE}_config/out_dir/.config
cp ${ack_aarch64_config} ${OUT_DIR}/${PROJECT}_kernel_aarch64_${MODE}.config

set +x
