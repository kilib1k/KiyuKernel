#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

OUT=out
ZIP_CLEAN=kiyukernel-blossom.zip
ZIP_NADEKO=kiyukernel-blossom-nadekosu.zip

MAKE_ARGS=(
  O="$OUT"
  ARCH=arm64
  CC=clang
  CLANG_TRIPLE=aarch64-linux-gnu-
  CROSS_COMPILE=aarch64-linux-gnu-
  LD=ld.lld
  AR=llvm-ar
  NM=llvm-nm
  OBJCOPY=llvm-objcopy
  OBJDUMP=llvm-objdump
  STRIP=llvm-strip
)

AK3_DIR=/tmp/AnyKernel3
AK3_STAGE=

cleanup() {
  if [ -n "$AK3_STAGE" ] && [ -d "$AK3_STAGE" ]; then
    rm -rf "$AK3_STAGE"
  fi
}
trap cleanup EXIT

set_config() {
  local variant="$1"

  scripts/config --file "$OUT/.config" -e KALLSYMS
  if [ "$variant" = "nadeko" ]; then
    scripts/config --file "$OUT/.config" \
      -e KSU \
      -e KSU_MANUAL_HOOK \
      -d KSU_TRACEPOINT_HOOK \
      -d KSU_SUSFS \
      -e KSU_MANUAL_HOOK_AUTO_SETUID_HOOK \
      -e KSU_MANUAL_HOOK_AUTO_INITRC_HOOK \
      -e KSU_MANUAL_HOOK_AUTO_INPUT_HOOK
  else
    scripts/config --file "$OUT/.config" -d KSU
  fi

  make "${MAKE_ARGS[@]}" olddefconfig >/dev/null

  if [ "$variant" = "nadeko" ]; then
    grep -q '^CONFIG_KSU=y$' "$OUT/.config"
    grep -q '^CONFIG_KSU_MANUAL_HOOK=y$' "$OUT/.config"
  else
    ! grep -q '^CONFIG_KSU=y$' "$OUT/.config"
  fi
}

package_zip() {
  local variant="$1"
  local zipname="$2"
  local kernel_string="$3"

  if [ ! -d "$AK3_DIR/.git" ]; then
    rm -rf "$AK3_DIR"
    git clone --depth 1 https://github.com/osm0sis/AnyKernel3 "$AK3_DIR"
  fi

  AK3_STAGE=$(mktemp -d /tmp/kiyukernel-ak3.XXXXXX)
  cp -a "$AK3_DIR"/. "$AK3_STAGE"/
  rm -rf "$AK3_STAGE/.git"
  cp "$OUT/arch/arm64/boot/Image.gz" "$AK3_STAGE/Image.gz"

  cat > "$AK3_STAGE/anykernel.sh" <<EOF
### AnyKernel3 Ramdisk Mod Script
## osm0sis @ xda-developers

### AnyKernel setup
# global properties
properties() { '
kernel.string=${kernel_string}
do.devicecheck=0
do.modules=0
do.systemless=1
do.cleanup=1
do.cleanuponabort=0
device.name1=blossom
device.name2=dandelion
device.name3=
device.name4=
device.name5=
supported.versions=
supported.patchlevels=
supported.vendorpatchlevels=
'; } # end properties


### AnyKernel install
## boot files attributes
boot_attributes() {
set_perm_recursive 0 0 755 644 \$RAMDISK/*;
set_perm_recursive 0 0 750 750 \$RAMDISK/init* \$RAMDISK/sbin;
} # end attributes

# boot shell variables
BLOCK=boot;
IS_SLOT_DEVICE=0;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;

# import functions/variables and setup patching - see for reference (DO NOT REMOVE)
. tools/ak3-core.sh;

# boot install
dump_boot;
write_boot;
## end boot install
EOF

  rm -f "$zipname"
  (cd "$AK3_STAGE" && zip -r -9 "$OLDPWD/$zipname" . >/dev/null)

  rm -rf "$AK3_STAGE"
  AK3_STAGE=
}

build_variant() {
  local variant="$1"

  echo "=== Building kiyukernel ($variant) ==="
  make "${MAKE_ARGS[@]}" blossom_defconfig >/dev/null
  set_config "$variant"
  make "${MAKE_ARGS[@]}" -j"$(nproc)"

  if [ "$variant" = "nadeko" ]; then
    package_zip nadeko "$ZIP_NADEKO" "kiyukernel for Redmi 9C NFC (blossom) [NadekoSU]"
  else
    package_zip noksu "$ZIP_CLEAN" "kiyukernel for Redmi 9C NFC (blossom)"
  fi

  echo "=== Done: $variant ==="
}

MODE="${1:-both}"
case "$MODE" in
  both)
    build_variant nadeko
    build_variant noksu
    ;;
  nadeko)
    build_variant nadeko
    ;;
  noksu|clean)
    build_variant noksu
    ;;
  *)
    echo "Usage: $0 [both|nadeko|noksu]"
    exit 1
    ;;
esac

echo
echo "Build finished:"
ls -lh "$ZIP_CLEAN" "$ZIP_NADEKO" "$OUT/arch/arm64/boot/Image.gz" \
       "$OUT/arch/arm64/boot/dts/mediatek/mt6765.dtb" \
       "$OUT/arch/arm64/boot/dts/mediatek/dandelion.dtb"
