#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#


import common
import non_ab_ota

BOOT_FILES = {
    "kernel": "kernel",
    "exynos4210-i9100.dtb": "exynos4210-i9100.dtb",
    "ramdisk.img": "ramdisk.img",
    "ramdisk-recovery.img": "ramdisk-recovery.img",
    "extlinux.conf": "extlinux/extlinux.conf",
}

PLACEHOLDER_IMAGES = ("boot.img", "recovery.img")

_GetBootableImage = common.GetBootableImage
_CheckSize = common.CheckSize


def _GetBootableImage_i9100(name, prebuilt_name, *args, **kwargs):
  if prebuilt_name in PLACEHOLDER_IMAGES:
    return common.File(name, b"")
  return _GetBootableImage(name, prebuilt_name, *args, **kwargs)


def _CheckSize_i9100(data, target, info_dict):
  if target not in PLACEHOLDER_IMAGES:
    _CheckSize(data, target, info_dict)


common.GetBootableImage = _GetBootableImage_i9100
common.CheckSize = _CheckSize_i9100
non_ab_ota.HasRecoveryPatch = lambda *args, **kwargs: True

if common.OPTIONS.cache_size is None:
  common.OPTIONS.cache_size = 64 * 1024 * 1024


def FullOTA_InstallBegin(info):
  write_raw_image = info.script.WriteRawImage

  def WriteRawImage(mount_point, fn, mapfn=None):
    if mount_point != "/boot":
      write_raw_image(mount_point, fn, mapfn)

  info.script.WriteRawImage = WriteRawImage


def FullOTA_InstallEnd(info):
  for name, path in BOOT_FILES.items():
    common.ZipWriteStr(info.output_zip, "boot/" + path,
                       info.input_zip.read("RADIO/" + name))

  device = info.script.fstab["/boot"].device
  info.script.Print("Updating boot files...")
  info.script.AppendExtra(
      'ifelse(is_mounted("/boot"), unmount("/boot"));\n'
      'mount("ext4", "EMMC", "%s", "/boot") || '
      'abort("Failed to mount /boot");\n'
      'package_extract_dir("boot", "/boot") || '
      'abort("Failed to update boot files");\n'
      'unmount("/boot");' % device)
