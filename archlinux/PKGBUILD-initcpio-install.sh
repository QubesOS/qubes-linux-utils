#!/usr/bin/bash

build() {

  add_module "xen-blkfront"
  add_binary "/usr/bin/sfdisk"
  add_binary "/usr/bin/mkswap"
  add_binary "/usr/bin/swapon"
  add_binary "/usr/bin/dmsetup"
  add_binary "/usr/bin/gptfix"
  add_binary "/usr/lib/qubes/scrub_pages.sh"
  add_binary "/usr/lib/qubes/qubes_cow_setup.sh"

  map add_module \
    'dm-mod' \
    'dm-snapshot'

  # The runscript only runs with the busybox init. With the systemd hook
  # (in the default HOOKS of Arch Linux), run the same scripts from a unit.
  if declare -F add_systemd_unit &>/dev/null; then
    build_systemd
  else
    add_runscript
  fi

  # Mark it's safe to add scrub_pages=0 to the kernel cmdline now
  echo 1 > /var/lib/qubes/initramfs-updated
}

build_systemd() {
  local tool

  # The "base" hook provides these through busybox, but it is optional
  # together with "systemd".
  for tool in sh cat grep ln mkdir sleep sort tail; do
    [[ -e "$BUILDROOT/usr/bin/$tool" ]] || add_binary "$tool"
  done

  # systemd waits for the /dev/mapper/dmroot device unit, so udev has to
  # know the dm-snapshot that qubes_cow_setup.sh creates for an AppVM.
  map add_udev_rule \
    '10-dm.rules' \
    '13-dm-disk.rules' \
    '95-dm-notify.rules'

  printf '%s\n' \
    '[Unit]' \
    'Description=Qubes root and swap device setup' \
    'DefaultDependencies=no' \
    'After=systemd-udevd.service' \
    'Before=initrd-root-device.target sysroot.mount' \
    'OnFailure=emergency.target' \
    'OnFailureJobMode=replace-irreversibly' \
    '[Service]' \
    'Type=oneshot' \
    'RemainAfterExit=yes' \
    'StandardOutput=journal+console' \
    'ExecStart=/usr/lib/qubes/scrub_pages.sh' \
    'ExecStart=/usr/lib/qubes/qubes_cow_setup.sh' \
  | add_file - '/usr/lib/systemd/system/qubes-cow-setup.service' 644
  add_symlink '/usr/lib/systemd/system/initrd-root-device.target.wants/qubes-cow-setup.service' \
    '/usr/lib/systemd/system/qubes-cow-setup.service'

  # Since mkinitcpio 41, the systemd hook copies unit drop-ins into the
  # image, including sysinit.target.d/30_qubes.conf from qubes-vm-core, but
  # not the units those drop-ins require. Without systemd-random-seed.service
  # the initrd fails with "Failed to isolate default target". The service is
  # skipped in the initrd (ConditionPathExists=!/etc/initrd-release).
  add_systemd_unit 'systemd-random-seed.service'
}

help() {
  cat <<HELPEOF
This hook enables Qubes COW Setup (using lvm) in initramfs. It works with
both the busybox ("base udev") and the systemd based initramfs.
HELPEOF
}

