# Copie de common/twrp-common.sh de LibreHU-flashablesZips (memes fonctions que ses zips TWRP).
# Fonctions communes aux zips TWRP audio (incluses dans update-binary par build.sh)
ui_print() { if [ -n "$OUTFD" ] && [ -e /proc/self/fd/$OUTFD ] && [ -z "$UJC_TEST" ]; then echo "ui_print $1" > /proc/self/fd/$OUTFD; echo "ui_print" > /proc/self/fd/$OUTFD; else echo "$1"; fi; }
abort() { ui_print "ERROR: $1"; cleanup; exit 1; }

BYNAME=/dev/block/platform/bootdevice/by-name
SYSMNT=${UJC_SYSMNT:-/system_root}
VENMNT=${UJC_VENMNT:-/vendor}
SDCARD=${UJC_SDCARD:-/data/media/0}
VBMETA=${UJC_VBMETA:-$BYNAME/vbmeta}
MOUNTED_SYS=0; MOUNTED_VEN=0; VERITY_CHECKED=0

cleanup() {
	[ -n "$UJC_TEST" ] && return
	sync
	[ $MOUNTED_VEN = 1 ] && umount $VENMNT 2>/dev/null
	[ $MOUNTED_SYS = 1 ] && umount $SYSMNT 2>/dev/null
}

# system et vendor en lecture-ecriture. dm-verity est verifie AVANT : monter une partition ext4 en ecriture change deja
# son superbloc, donc « rien n'est modifie » serait faux sous verity actif. Vendor est monte d'abord en lecture seule
# (son fstab dit quelles partitions sont verifiees).
mount_rw() {
	[ -n "$UJC_TEST" ] && return
	umount $VENMNT 2>/dev/null
	mkdir -p $VENMNT
	mount -t ext4 -o ro $BYNAME/vendor $VENMNT 2>/dev/null && MOUNTED_VEN=1
	require_no_verity system vendor
	VERITY_CHECKED=1
	for _pm in system:$SYSMNT vendor:$VENMNT; do
		part=${_pm%%:*}; mnt=${_pm#*:}
		umount $mnt 2>/dev/null
		[ $part = system ] && umount /system 2>/dev/null
		mkdir -p $mnt
		blockdev --setrw $BYNAME/$part 2>/dev/null
		mount -t ext4 -o rw $BYNAME/$part $mnt || abort "cannot mount $part read-write"
		[ $part = system ] && MOUNTED_SYS=1 || MOUNTED_VEN=1
	done
}

# Dossier "system" de la partition system (system-as-root : /system_root/system)
sysdir() { [ -d $SYSMNT/system/etc ] && echo $SYSMNT/system || echo $SYSMNT; }

# Fichiers de configuration des effets audio : ceux de vendor (Android 9 les lit en priorite), sinon ceux de system
effect_configs() {
	for _d in $VENMNT/etc $(sysdir)/etc; do
		_found=""
		for _c in $_d/audio_effects*.xml $_d/audio_effects*.conf; do
			[ -f "$_c" ] && [ ! -L "$_c" ] && echo "$_c" && _found=1
		done
		[ -n "$_found" ] && return
	done
}

# --- dm-verity de /vendor (AVB) : modifier vendor sous verity actif = Android ne demarre plus
# Drapeaux fs_mgr d'une partition : fstab du device tree (montage anticipe d'Android 9) ou fstab de vendor.
# $1 = vendor ou system
fsmgr_flags() {
	_dt=${UJC_DT:-/proc/device-tree}/firmware/android/fstab/$1/fsmgr_flags
	[ -f $_dt ] && tr '\0' ' ' < $_dt
	for _fs in $VENMNT/etc/fstab.*; do
		[ -f "$_fs" ] && grep -E "^[^#]*[[:space:]]/$1[[:space:]]" "$_fs" | awk '{print $NF}'
	done
}
# 1 octet (decimal) de vbmeta a l'offset $1
vbmeta_byte() { dd if=$VBMETA bs=1 skip=$1 count=1 2>/dev/null | od -An -tu1 | tr -d ' '; }
vbmeta_ok() { [ "$(dd if=$VBMETA bs=1 count=4 2>/dev/null)" = AVB0 ]; }
# AvbVBMetaImageHeader.flags (offset 120, big-endian) : bit 0 = HASHTREE_DISABLED (adb disable-verity)
hashtree_disabled() { v=$(vbmeta_byte 123); [ -n "$v" ] && [ $((v & 1)) = 1 ]; }

# audio_policy_configuration.xml utilise : meme ordre de recherche que l'AudioPolicyManager d'Android 9
policy_file() {
	for _pf in $VENMNT/etc/audio/audio_policy_configuration.xml $VENMNT/etc/audio_policy_configuration.xml \
		$(sysdir)/etc/audio_policy_configuration.xml; do
		[ -f $_pf ] && echo $_pf && return
	done
}

# Arrete sans rien modifier si une des partitions ($@ : vendor, system) est sous dm-verity actif
require_no_verity() {
	[ "$VERITY_CHECKED" = 1 ] && return  # deja fait par mount_rw, pour system et vendor
	_all=""
	for _p in "$@"; do
		_fl=$(fsmgr_flags $_p | tr '\n' ' ')
		ui_print "fs_mgr /$_p: ${_fl:-(not found)}"
		_all="$_all $_fl"
	done
	if ! echo "$_all" | grep -qE 'avb|verify'; then
		ui_print "partitions not verified (no avb / verify): OK"
	elif vbmeta_ok && hashtree_disabled; then
		ui_print "dm-verity already disabled in vbmeta: OK"
	else
		ui_print " "
		ui_print "dm-verity is active: changing the partition would stop Android from booting."
		ui_print "Nothing was changed. To disable it yourself: back up VBMeta in TWRP,"
		ui_print "then from a PC in fastboot: fastboot --disable-verity flash vbmeta vbmeta.img"
		ui_print "(with the backup renamed), boot Android once, then flash this zip again."
		abort "dm-verity active"
	fi
}

# Partition d'un fichier : vendor ou system
part_of() { case "$1" in $VENMNT/*) echo vendor;; *) echo system;; esac; }

# --- LineageOS LibreHU : SELinux permissif, demande par la ligne de commande de l'en-tete de SON image de boot. Les
# images 4.9 du depot du noyau ne l'ont pas : ecrites telles quelles sur LineageOS, elles la font passer en enforcing.
# Android demarre, mais sans MCU, batterie, FM ni puce MFi (docs/K419.md du depot du noyau, essai du 16/11/2026).
SELINUX_ARG=androidboot.selinux=permissive

# Ligne de commande de l'en-tete d'une image de boot Android v0 / v1 (512 octets a l'offset 64) ; vide sinon
boot_cmdline() {
	[ "$(dd if="$1" bs=8 count=1 2>/dev/null | tr -d '\000')" = "ANDROID!" ] || return
	dd if="$1" bs=64 skip=1 count=8 2>/dev/null | tr -d '\000'
}

# Garde cette option : $1 = image extraite du zip, $2 = partition boot actuelle. Rien ne change si ni le boot actuel ni
# le system monte ne sont ceux de LineageOS (stock).
keep_permissive() {
	_new=$(boot_cmdline "$1")
	[ -n "$_new" ] || return 0
	case " $_new " in *" $SELINUX_ARG "*) return 0;; esac
	case " $(boot_cmdline "$2") " in
		*" $SELINUX_ARG "*) ;;
		*) grep -q '^ro\.lineage\.version=' "$(sysdir)/build.prop" 2>/dev/null || return 0;;
	esac
	_new="$_new $SELINUX_ARG"
	[ ${#_new} -le 511 ] || abort "kernel command line too long: nothing was written"
	{
		dd if="$1" bs=64 count=1 2>/dev/null
		printf '%s' "$_new"
		dd if=/dev/zero bs=1 count=$((512 - ${#_new})) 2>/dev/null
		dd if="$1" bs=576 skip=1 2>/dev/null
	} > "$1.new"
	[ "$(stat -c %s "$1.new")" = "$(stat -c %s "$1")" ] && [ "$(boot_cmdline "$1.new")" = "$_new" ] \
		&& [ "$(dd if="$1.new" bs=576 skip=1 2>/dev/null | sha256sum)" = "$(dd if="$1" bs=576 skip=1 2>/dev/null | sha256sum)" ] \
		|| abort "cannot keep the LineageOS boot option: nothing was written"
	mv -f "$1.new" "$1" || abort "cannot keep the LineageOS boot option: nothing was written"
	ui_print "LineageOS found: $SELINUX_ARG kept"
}

# Modules Wi-Fi / BT / GPS / FM de /vendor faits pour un autre noyau que $1 (ex. 4.9.117) : le dire, sans rien changer
warn_modules() {
	if [ -z "$UJC_TEST" ] && [ ! -d $VENMNT/lib/modules ]; then
		mkdir -p $VENMNT
		mount -t ext4 -o ro $BYNAME/vendor $VENMNT 2>/dev/null && MOUNTED_VEN=1
	fi
	_wm=$VENMNT/lib/modules/wmt_drv.ko
	[ -f $_wm ] || return 0
	grep -q "vermagic=$1" $_wm && return 0
	ui_print " "
	ui_print "WARNING: the Wi-Fi / Bluetooth / GPS / FM modules of /vendor are not for kernel $1:"
	ui_print "none of them will work until you also flash the zip conn-modules-stock-4.9.117."
}

# --- Image de partition du zip (files/<image> + files/<image>.sha256) : $1 = image, $2 = partition (boot...)
# Verifie l'empreinte et la taille, sauvegarde la partition actuelle dans $SDCARD/LibreHU/backup, ecrit, relit.
flash_image() {
	_img=$1; _pn=$2
	eval _part=\${UJC_PART_$_pn:-}  # essais hors autoradio : UJC_PART_boot=<fichier>
	[ -n "$_part" ] || for _p in /dev/block/by-name/$_pn /dev/block/platform/*/by-name/$_pn /dev/block/platform/*/*/by-name/$_pn; do
		[ -e "$_p" ] && { _part=$_p; break; }
	done
	[ -n "$_part" ] || abort "partition $_pn not found"
	_t=${UJC_TMP:-/tmp}/librehu_img_$_pn; rm -rf $_t; mkdir -p $_t
	unzip -o -q "$ZIPFILE" "files/$_img" "files/$_img.sha256" -d $_t || abort "cannot extract the zip"
	_e=$(cut -d' ' -f1 $_t/files/$_img.sha256)
	[ "$(sha256sum $_t/files/$_img | cut -d' ' -f1)" = "$_e" ] || abort "damaged image (checksum)"
	_isz=$(stat -c %s $_t/files/$_img)
	_psz=$(blockdev --getsize64 "$_part" 2>/dev/null)
	[ -z "$_psz" ] && [ -f "$_part" ] && _psz=$(stat -c %s "$_part")
	[ -n "$_psz" ] && [ "$_isz" -le "$_psz" ] || abort "image ($_isz bytes) larger than the partition ($_psz)"
	if [ "$_pn" = boot ]; then
		keep_permissive $_t/files/$_img "$_part"
		_e=$(sha256sum $_t/files/$_img | cut -d' ' -f1)
	fi
	if [ -d $SDCARD ]; then
		mkdir -p $SDCARD/LibreHU/backup
		_b=$SDCARD/LibreHU/backup/$_pn-$(date +%Y%m%d-%H%M%S).img
		dd if="$_part" of="$_b" bs=1048576 2>/dev/null || abort "cannot back up $_pn (storage full?)"
		ui_print "Backup: $_b"
	else
		ui_print "Internal storage not mounted: no backup of $_pn"
	fi
	blockdev --setrw "$_part" 2>/dev/null
	dd if=$_t/files/$_img of="$_part" bs=1048576 2>/dev/null || abort "cannot write $_part"
	sync
	[ "$(head -c $_isz "$_part" | sha256sum | cut -d' ' -f1)" = "$_e" ] || abort "check after writing failed: flash the backup again"
	# Pied AVB (64 derniers octets de l'image, « AVBf ») : libavb le lit a la fin de la PARTITION. Partition plus
	# grande que l'image (boot passe a 32 Mio par le zip boot32, image de 10 Mio) : sans cette copie, le LK lirait
	# le pied de l'image precedente (taille et vbmeta faux). Partition de la meme taille que l'image : rien a faire.
	if [ "$_psz" -gt "$_isz" ] && [ "$(tail -c 64 $_t/files/$_img | head -c 4)" = AVBf ] && [ $((_psz % 64)) -eq 0 ]; then
		tail -c 64 $_t/files/$_img > $_t/avb_footer
		# le dd de certaines TWRP refuse conv=notrunc (il n'ecrit alors rien) : inutile sur une partition, second essai sans
		dd if=$_t/avb_footer of="$_part" bs=64 seek=$((_psz / 64 - 1)) conv=notrunc 2>/dev/null \
			|| { [ -b "$_part" ] && dd if=$_t/avb_footer of="$_part" bs=64 seek=$((_psz / 64 - 1)) 2>/dev/null; } \
			|| abort "cannot write the AVB footer: flash the backup again"
		sync
		[ "$(dd if="$_part" bs=64 skip=$((_psz / 64 - 1)) count=1 2>/dev/null | sha256sum | cut -d' ' -f1)" = \
			"$(sha256sum $_t/avb_footer | cut -d' ' -f1)" ] || abort "AVB footer read back different: flash the backup again"
		ui_print "AVB footer copied to the end of the partition ($_psz bytes)"
	fi
	rm -rf $_t
	ui_print "$_img written to $_part"
}
