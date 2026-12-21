# AGENTS.md - device/samsung/i9100_mainline

Agents must read this file before touching anything in this repository.

Part of the mainline repository set. Map of all repos: `vendor/mainline/docs/REPOSITORIES.md`.

Samsung Galaxy S II (GT-I9100), Exynos 4210, 32-bit ARM, ACK `android17-6.18`.

## Read first

| Task | Read |
|------|------|
| Anything about bringup, kernel, boot, init, SELinux | `device/mainline/common/docs/README.md` |
| Commits, style, review | `code-style`, `git-commit-style`, `general` skills; `hardware/mainline/common/docs/REVIEW.md` |

## Hard rules

- Never mount, format or trim the internal eMMC: some of these chips corrupt
  themselves on erase. Android runs from the microSD card. Only EFS is
  mounted, `ro,noload`; keep it that way.
- Do not run `saveenv` in U-Boot: its environment is on the eMMC.

## References

| What | Where |
|------|-------|
| Kernel | `kernel/samsung/exynos4` |
| U-Boot | `hardware/samsung/u-boot`: `https://github.com/me-cafebabe-aosp-mainline/android_hardware_samsung_u-boot`, branch `lineage-24.0` |
| Downstream | `LineageOS/android_device_samsung_i9100`, `LineageOS/android_device_samsung_galaxys2-common`, branch `lineage-17.0` |
| postmarketOS port | `https://gitlab.nura.eco/nura/pmaports.git`: `device-samsung-i9100`, `linux-postmarketos-exynos4` |
