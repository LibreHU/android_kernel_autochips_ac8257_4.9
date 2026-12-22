# Mises a jour linux-stable 4.9.y (`stable-4.9.337` et branches `legacy-4.9.*`)

Le paquet Autochips est un Linux **4.9.117** (aout 2018) ; la branche 4.9 s'est arretee a **4.9.337** (7 janvier 2023,
derniere version de Greg Kroah-Hartman). On rattrape les 220 versions par lots, une branche par lot, testee sur
l'unite avant la suivante, puis tout revient dans `LibreHU-main`.

**Depuis le 01/11/2026**, on ne travaille plus que sur `stable-4.9.337` (le dernier lot, qui contient les six
autres), seule branche du noyau compilee par la CI : correctifs, CI a chaque push, zips de l'OTA. Les lots 1 a 6 sont
devenus les branches **`legacy-4.9.<N>`** (`stable-4.9.<N>` renommees) : non maintenues, hors OTA et plus
recompilees, elles servent seulement a retrouver le lot linux-stable
qui a casse quelque chose ([Branches legacy](#branches-legacy)). Le texte des lots plus bas garde les noms de
l'epoque.

## Methode
- **Branches empilees** : `stable-4.9.150` part de `LibreHU-main`, `stable-4.9.200` de `stable-4.9.150`, etc. On ne
  cree la suivante qu'une fois la precedente validee sur l'unite ; une correction dans un lot est fusionnee dans les
  suivants. La CI construit a chaque push `stable-4.9.337`, seule branche compilee depuis le 01/11/2026 (les
  `legacy-4.9.*` ne sont plus recompilees), et publie la prerelease `latest-<branche>` (pas de zip dans LibreHU Apps :
  flashablesZips ne prend que les branches declarees, `stable-4.9.337` seule).
- **Source** : les commits officiels de linux-stable (`git fetch stable` sur
  `https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git`, tags `v4.9.117`..`v4.9.337`), appliques un par
  un dans l'ordre par `tools/stable/apply.py` avec `git am -3` (fusion a trois voies). Auteur et message d'origine
  gardes, avec `(linux-stable commit <hash>)` ajoute ; les commits `Linux 4.9.N` font monter `SUBLEVEL`.
- **Decisions** (journal `docs/stable/lot*.tsv`, une ligne par commit) :
  - conflit dans un fichier **non compile** avec `ac8257_ujc201_defconfig` (`tools/stable/compiled.py`) : notre
    version est gardee, le reste du correctif applique (ou le correctif ignore s'il ne reste rien) ;
  - conflit ou les lignes amont sont **deja presentes** : notre version gardee ;
  - autre conflit : **resolu a la main**, le commit porte `[LibreHU: conflit resolu ... ]` ;
  - correctif deja la sous une autre forme (noyau commun Android, MediaTek) ou sans objet : non applique, raison notee.
- **Controles** : compilation locale complete (meme chaine que la CI) ; `tools/stable/dupaudit.py` cherche les blocs
  qu'un correctif aurait ajoutes une deuxieme fois (code deja present ailleurs dans le fichier) en comparant au
  fichier amont ; comparaison des CRC de `Module.symvers` avec `LibreHU-main` et le noyau stock.

## Modules du vendor : recompiles avec le noyau (module KernelSU ou zip TWRP)
`CONFIG_MODVERSIONS=y` : le numero de version (4.9.117 -> 4.9.150) n'empeche pas le chargement (`same_magic()` ignore
la version quand les CRC sont presents), mais les CRC des symboles, oui. `LibreHU-main` a le CRC du stock pour
9 635 des 9 643 symboles communs ; apres le lot 1, 5 776 seulement : des structures centrales changent pour
genksyms (`sk_buff` : union `sk` / `ip_defrag_offset` ; `net` / `netns_frags` : defragmentation IP passee en
rhashtable, FragmentSmack ; `ctl_table_header`, `kmem_cache`). Les modules Wi-Fi, BT, GPS et FM de
`/vendor/lib/modules` seraient refuses (`disagrees about version of symbol`), et masquer ces changements a genksyms
ne serait pas sur (la disposition de `struct net` change vraiment).

Donc, sur les branches `stable-4.9.*` (`CONFIG_LIBREHU_CONN_MODULES=y`), ces pilotes sont **recompiles avec le
noyau, en modules** : memes sources GPL MediaTek que `connectivity-builtin` (`drivers/misc/mediatek/connectivity`,
`README.librehu`), memes noms que ceux du stock (`wmt_drv`, `wmt_chrdev_wifi`, `wlan_drv_gen4m`, `bt_drv`,
`gps_drv`, `fmradio_drv`). Le noyau ne grossit pas (ils ne sont pas dans la partition `boot`).

La CI publie `librehu_connectivity_ksu.zip` dans la prerelease : un module **KernelSU** (KernelSU Next -> Modules ->
Installer, puis redemarrer). Son `post-fs-data.sh` (etape bloquante, avant le demarrage de `wmt_loader`) charge les
six modules dans l'ordre des dependances, **seulement si `/proc/version` est exactement celui du noyau compile dans
le meme run** : avec un autre noyau (retour a `LibreHU-main`), il ne fait rien et les modules du vendor servent comme
avant. `/vendor` n'est pas touche. Si un script init du vendor charge ses modules plus tard, ils sont refuses (meme
nom deja charge) ; s'il le fait avant, ils echouent sur les CRC et les notres prennent le relais. Journal :
`/data/adb/modules/librehu_connectivity/last.log`. Outil : `tools/stable/conn_ksu_module.sh`.

Corrige le 01/11/2026 (`6060e1ebb`, `r145`) : la CI compilait `Image.gz-dtb` puis lancait un second `make modules`,
qui reliait `vmlinux` une deuxieme fois (chaque `make` reecrit `compile.h` : numero de build et date de la banniere).
L'image restait `#1`, `vmlinux` passait `#2`, et le module KernelSU, qui compare `/proc/version` a la banniere de
`vmlinux`, se croyait sur un autre noyau et ne chargeait rien (« other kernel: nothing loaded »). Les modules eux-memes
allaient avec le noyau (memes symboles et CRC) : les zips TWRP, qui ne comparent pas la banniere, n'etaient pas touches.
Image et modules sont maintenant compiles par un seul `make`.

**Sans KernelSU : zips TWRP** du depot [LibreHU-flashablesZips](https://github.com/LibreHU/LibreHU-flashablesZips)
(LibreHU Apps -> Zips -> Noyau), deux pour la branche `stable-4.9.<N>` suivie (`<N>` = 337 ; ceux des lots 150 a 319
retires le 01/11/2026), faits depuis sa release `latest-stable-4.9.<N>` :
- `kernel-stable-4.9.<N>` : le noyau (`boot_ac8257_bootmenu.img`) **et** ses modules en une fois ; tout est verifie
  avant d'ecrire (empreintes, noyau de l'image = celui des modules, dm-verity, memoire interne), `boot` sauvegarde ;
- `conn-modules-stable-4.9.<N>` : **modules seuls**, une fois ce noyau dans `boot` (`boot_ac8257.img` ou
  `boot_ac8257_bootmenu.img` de la release) ; il remplace les six modules de `/vendor/lib/modules` par ceux-ci.

Pour les modules :
- les modules seuls verifient d'abord que la section noyau de la partition `boot` a l'empreinte de l'une de ces deux images, sinon s'arrete
  sans rien modifier (la methode `recovery_test` ne convient donc pas : utiliser le module KernelSU) ;
- s'arrete si dm-verity est actif sur `/vendor` (`fastboot --disable-verity flash vbmeta vbmeta.img`, a faire soi-meme) ;
- sauvegarde les modules d'origine une seule fois dans `/sdcard/LibreHU/backup/conn-modules-orig` (jamais ecrasee),
  et l'etat d'avant chaque passage dans `conn-modules-<date>` (fichiers, droits, proprietaire, contexte SELinux,
  empreintes) ; ecrit chaque module a cote, relit son empreinte, puis renomme ; marqueur `/vendor/lib/modules/.librehu_conn` ;
- **retour arriere** : zip `conn-modules-stable-restore` (remet les originaux, empreintes verifiees avant toute
  modification), a flasher **avant** de revenir a `LibreHU-main` ou au noyau stock, sinon Wi-Fi, BT, GPS et FM ne
  marchent plus avec ce noyau-la.

Un seul des deux suffit ; ensemble, ils chargent les memes fichiers et le second voit les modules deja charges (sans effet).

`fpsgo` (module de performance du vendor, sans sources ici) ne se chargera pas non plus : pas d'effet attendu hors
regulation des images par seconde du service de performance MediaTek.

## Demarrage tres lent avec les noyaux du 26/10 (corrige le 27/10)

Symptome (4.9.200 installe par le zip `kernel-stable-4.9.200`) : le launcher n'apparait qu'apres des heures, et
c'est pareil a chaque redemarrage. Le journal du noyau est rempli a 99,9 % (674 025 lignes sur 674 440) de :

    SELinux: avc:  seqno 1 < latest_notif 2

Cause : la mise a jour de KernelSU Next du 26/10 (branche legacy 465490a2 + 165b87fa) et non les correctifs
linux-stable ni les modules. Sur 4.9 (pas de `selinux_state`), 165b87fa donne a `avc_ss_reset()` un compteur
local (2, 3...) quand KernelSU applique ses regles SELinux. `latest_granting` du serveur de securite reste a 1 :
chaque `avc_insert()` refuse alors l'entree (`seqno 1 < latest_notif 2`, `security/selinux/avc.c`). Plus de cache
AVC : chaque controle d'acces recalcule la decision dans la politique et ecrit une ligne dans le journal. Le
premier essai au fastboot utilisait encore KernelSU Next v3.4.0-legacy (seqno 0), d'ou la difference.

Correction (`drivers/kernelsu/selinux/rules.c`, toutes les branches, `LibreHU-main` comprise) : seqno 0 sur 4.9,
comme avant la mise a jour. Le cache est vide sans toucher a `latest_notif`. Les modules Wi-Fi / BT / GPS / FM
recompiles ne changent pas : le zip `conn-modules-stable-*` n'est pas a refaire, seul `boot` est a reflasher.

Verification sur l'unite apres le nouveau noyau : `dmesg | grep -c latest_notif` doit donner 0.

## Plan des lots

| Branche | Versions | Etat |
|---|---|---|
| `legacy-4.9.150` (ex `stable-4.9.150`) | 4.9.118 -> 4.9.150 | **valide sur l'unite** (demarrage, Wi-Fi, partage de connexion, Bluetooth, FM ; installation durable) ; legacy |
| `legacy-4.9.200` (ex `stable-4.9.200`) | 4.9.151 -> 4.9.200 | applique, compile (noyau + modules de connectivite) ; demarre sur l'unite (27/10, `r108`) ; legacy |
| `legacy-4.9.225` (ex `stable-4.9.225`) | 4.9.201 -> 4.9.225 | applique, compile ; non teste sur l'unite ; legacy |
| `legacy-4.9.250` (ex `stable-4.9.250`) | 4.9.226 -> 4.9.250 | applique, compile ; non teste sur l'unite ; legacy |
| `legacy-4.9.300` (ex `stable-4.9.300`) | 4.9.251 -> 4.9.300 | applique, compile ; non teste sur l'unite (CVE-2021-0920 af_unix, binder CVE-2021-39686) ; legacy |
| `legacy-4.9.319` (ex `stable-4.9.319`) | 4.9.301 -> 4.9.319 | applique, compile ; non teste sur l'unite (Spectre-BHB arm64) ; legacy |
| `stable-4.9.337` | 4.9.320 -> 4.9.337 | applique, compile (reecriture de `random.c`) ; **teste sur l'unite le 27/10** (`r113`, voir le lot 7) ; seule branche suivie |

## Branches legacy

Le 01/11/2026, `stable-4.9.150`, `-200`, `-225`, `-250`, `-300` et `-319` sont devenues `legacy-4.9.150` ...
`legacy-4.9.319` : meme historique (l'ancienne tete est un ancetre de la nouvelle, rien n'est retire), plus les
correctifs LibreHU de `r126` a `r134` de `stable-4.9.337`, repris par `git cherry-pick -x` (auteur et message
d'origine, `(cherry picked from commit ...)`), et un avertissement en tete du README de chacune. Elles ne sont plus
maintenues ni dans l'OTA (zips retires de flashablesZips) : elles servent seulement a chercher **dans quel lot
linux-stable** un probleme est apparu, en essayant deux lots voisins qui ont les memes correctifs LibreHU.

Correctifs repris differemment selon le lot :
- `e4e853475` (abandon MediaTek d'une enumeration USB avant `address0_mutex`) : `legacy-4.9.300` et `-319`
  seulement ; avant 4.9.292 (« Fix locking issues with address0_mutex »), le defaut qu'il corrige n'existe pas ;
- `ed422b649` (`android_setup()` sous `gi->spinlock`) : a partir de `legacy-4.9.225` ; `gi->spinlock` arrive avec
  le `configfs_composite_setup()` du lot 3 ;
- `a4cfbbb2d` (ports abandonnes pendant la veille re-enumeres a `resume_end`) : adapte sur `legacy-4.9.150` a `-250`,
  ou l'abandon MediaTek est encore a sa place d'origine dans la boucle de `hub_port_connect()` : le port y est
  marque (« Backport notes » et `(backported from commit ...)` dans le message) ;
- documentation : en cas de conflit, le texte de `stable-4.9.337`, qui decrit les memes correctifs.

Compilation : plus aucune (decision du 01/11/2026 : la CI ne compile que `stable-4.9.337`). Les derniers builds
restent : prereleases `latest-legacy-4.9.<N>` des runs 135 a 140 du 01/11/2026 (`boot_ac8257.img`,
`boot_ac8257_bootmenu.img`, `recovery_test_ac8257.img`, `librehu_connectivity_ksu.zip`), avec les correctifs LibreHU
jusqu'a `r134`. Essai d'un lot : methode du lot 1 ([A tester sur l'unite](#a-tester-sur-lunite)) avec cette
prerelease ; avec `recovery_test`, un redemarrage normal revient au noyau de `boot`.

## Lot 1 : `legacy-4.9.150`, ex `stable-4.9.150` (4.9.118 -> 4.9.150)

2178 commits linux-stable : **2086 appliques tels quels**, 11 avec un conflit resolu a la
main, 4 avec un conflit dont les lignes amont etaient deja la,
8 en partie (conflit dans un fichier non compile),
39 deja presents, 23 ignores (conflit
seulement dans du code non compile), 7 non repris volontairement ou sans objet.
Detail complet : [stable/lot1-4.9.118-150.tsv](stable/lot1-4.9.118-150.tsv).

Correctifs utiles a l'unite dans ce lot : fuites d'information du pilote CD-ROM (CVE-2018-10940, CVE-2018-16658,
`cdrom_ioctl_drive_status`), `sr` (ouverture d'un CD-ROM bloquee avec la gestion d'energie, taille du tampon de
sense), use-after-free ION (`ION_IOC_SHARE` / `ION_IOC_MAP`), ashmem (taille du mmap), ext4 (CVE-2018-10880 / 10883
deja presents, les autres appliques), FragmentSmack (CVE-2018-5391), r8152, `protected_fifos` / `protected_regular`.

### Corrections apres application
- `crypto: arm64/sha - avoid non-standard inline asm tricks` (`0a953c058f73`) : applique sans conflit, mais les
  constantes `sha1/sha256_ce_offsetof_*` existaient deja ailleurs dans le fichier (noyau commun Android) : definies
  deux fois, erreur de compilation. Commit retire de la branche (seule duplication trouvee par `dupaudit.py`).
- Makefile : `kbuild: Set KBUILD_CFLAGS before incl. arch Makefile` ajoutait un deuxieme bloc clang (deux cibles
  passees a clang). Un seul bloc, a la place amont, avec le triplet et les avertissements du noyau Android.
- Effet voulu de ce bloc et de `kbuild: fix linker feature test macros when cross compiling with Clang` : les tests
  `ld-option` / `cc-option` marchent enfin avec clang. `--fix-cortex-a53-843419` (erratum du Cortex-A53, notre CPU)
  et `--no-apply-dynamic-relocs` sont reellement passes a l'editeur de liens (ils ne l'etaient pas sur
  `LibreHU-main`), d'ou une image compressee plus petite (9,68 Mo contre 10,11 Mo) ; `-fshort-wchar`,
  `-DCONFIG_AS_LSE=1` (atomiques LSE choisies au demarrage selon le CPU : LL/SC sur l'A53) en plus.

### Conflits resolus a la main
| Commit linux-stable | Correctif | Decision |
|---|---|---|
| `f37486c0a1d0` | cpu/hotplug: Provide knobs to control SMT | cpu.h : idle_notifier (Android) et cpuhp_smt_control gardes tous les deux |
| `3fedc0cd376b` | staging: android: ion: fix ION_IOC_{MAP,SHARE} use-after-free | ION_IOC_SHARE/MAP sous le verrou du client (correctif de securite), journaux et mmprofile MediaTek gardes ; ion_handle_get_by_id() garde pour ion_drv_get_handle() de MediaTek |
| `2679c2231bc3` | xhci: Fix use-after-free in xhci_free_virt_device | xhci : virt_dev->udev = NULL toujours (Autochips le faisait sous CONFIG_ATC_AOSP_ENHANCEMENT) |
| `f5ff43c8837a` | HID: sony: Update device ids | identifiants PS4 deja dans hid_have_special_driver |
| `72386b22d61f` | HID: sony: Support DS4 dongle | identifiant DS4 dongle deja present |
| `e757c1e6e71b` | arm/arm64: smccc-1.1: Make return values unsigned long | SMCCC 1.1 : registres en unsigned long et a0 en (u32), reporte sur les macros SMCCC_REG de l'ACK (clang) |
| `4f689d02c0bf` | arm/arm64: smccc-1.1: Handle function result as parameters | SMCCC 1.1 : resultats de fonction evalues avant les registres (__aN), reporte sur SMCCC_REG (ACK, clang) |
| `b475cf3bf1e8` | net: add rb_to_skb() and other rb tree helpers | rb_to_skb() deja present : seules les macros skb_rb_* ajoutees |
| `2edec22d1875` | Revert "netfilter: ipv6: nf_defrag: drop skb dst before queueing" | annulation stable de nf_defrag drop skb dst (repris dans l'ACK, problematique en 4.9) appliquee |
| `3d26b729ddb2` | ipv6: Fix PMTU updates for UDP/raw sockets in presence of VRF | PMTU VRF : oif = maitre l3mdev si non lie, sk_uid de l'ACK garde |
| `43bc9c671e5e` | usb: xhci: fix timeout for transition from RExit to U0 | delai RExit->U0 en ms (XHCI_MAX_REXIT_TIMEOUT_MS), journal Autochips garde |

### Non repris volontairement ou sans objet
| Commit linux-stable | Correctif | Decision |
|---|---|---|
| `fbf12e19c9f1` | Mark HI and TASKLET softirq synchronous | ksoftirqd_running() absent : le noyau Android a retire le report des softirqs vers ksoftirqd, HI/TASKLET deja synchrones |
| `dbf9a0532e02` | sched/cputime: Convert kcpustat to nsecs | serie 4.9.135 kcpustat en ns : corrige le comptage de ksoftirqd avec CONFIG_IRQ_TIME_ACCOUNTING (desactive chez nous) et fausserait rq_stats, mtk_thermal_platform et blocktag de MediaTek qui lisent kcpustat en cputime |
| `74d6f8eac6ea` | macintosh/rack-meter: Convert cputime64_t use to u64 | serie 4.9.135 kcpustat en ns : corrige le comptage de ksoftirqd avec CONFIG_IRQ_TIME_ACCOUNTING (desactive chez nous) et fausserait rq_stats, mtk_thermal_platform et blocktag de MediaTek qui lisent kcpustat en cputime |
| `034cd8a20fac` | sched/cputime: Increment kcpustat directly on irqtime account | serie 4.9.135 kcpustat en ns : corrige le comptage de ksoftirqd avec CONFIG_IRQ_TIME_ACCOUNTING (desactive chez nous) et fausserait rq_stats, mtk_thermal_platform et blocktag de MediaTek qui lisent kcpustat en cputime |
| `aee0c9e837c2` | sched/cputime: Fix ksoftirqd cputime accounting regression | serie 4.9.135 kcpustat en ns : corrige le comptage de ksoftirqd avec CONFIG_IRQ_TIME_ACCOUNTING (desactive chez nous) et fausserait rq_stats, mtk_thermal_platform et blocktag de MediaTek qui lisent kcpustat en cputime |
| `c466d17e3ab1` | kbuild: drop -Wno-unknown-warning-option from clang options | options de compilation clang validees pour clang 6 (stock) et du code MediaTek en -Werror : -Wno-unknown-warning-option garde |
| `32445bd5c72b` | tty: serial: 8250_mtk: always resume the device in probe. | 8250_mtk tres modifie par MediaTek/Jancar (UART de la MCU, ttyS1) : ordre pm_runtime du probe d'origine garde |

### Deja presents sous une autre forme (noyau commun Android, MediaTek)
| Commit linux-stable | Correctif | Decision |
|---|---|---|
| `50bed434ad9c` | kasan: add no_sanitize attribute for clang builds | KASAN_ABI_VERSION / no_sanitize deja dans compiler-clang.h (ACK) |
| `87a2d84d2ff4` | fix mntput/mntput race | mntput_no_expire deja corrige (avec le smp_mb du correctif suivant) |
| `a96371149006` | arm64: mm: check for upper PAGE_SHIFT bits in pfn_valid() | pfn_valid verifie deja les bits hauts (PFN_MASK) |
| `b469713e0c0c` | ext4: add corruption check in ext4_xattr_set_entry() | CVE-2018-10879 : ext4_xattr_set_entry() verifie deja next >= s->end (ext4 plus recent dans l'ACK) |
| `0050338e0d3c` | ext4: always verify the magic number in xattr blocks | auto : lignes amont deja dans fs/ext4/xattr.c |
| `52f305530ab6` | xhci: Fix USB3 NULL pointer dereference at logical disconnect. | auto : lignes amont deja dans drivers/usb/host/xhci-hub.c |
| `7135c75e00ed` | kbuild: Add better clang cross build support | support clang croise deja dans le Makefile (CLANG_TRIPLE de l'ACK) |
| `85ab13ffcc69` | kbuild: Add support to generate LLVM assembly files | nettoyage *.symversions (ACK) garde en plus des fichiers .ll |
| `ebcc69a97a24` | kbuild: clang: Disable 'address-of-packed-member' warning | auto : lignes amont deja dans Makefile |
| `0a953c058f73` | crypto: arm64/sha - avoid non-standard inline asm tricks | offsetof sha1/sha256 deja exportes en constantes (ACK) : le correctif les dupliquait (erreur de compilation), retire |
| `c0d75dacffb9` | binder: fix proc->files use-after-free | binder MediaTek : files_lock protege deja proc->files (task_get_unused_fd_flags, task_fd_install, task_close_fd, mmap, deferred) |

### Premier essai sur l'unite (26/10/2026)
Noyau `r77` : demarre (methode recovery, puis `boot` avec et sans menu). Pilotes de connectivite : **oops** des que
`wmt_drv` est charge (zip TWRP : boucle de demarrage ; a la main : panique), dans
`mtk_wcn_consys_detect_adie_chipid` appele par `wmt_loader` (`COMBO_IOCTL_DO_MODULE_INIT`) : le `wmt_loader` de
l'AC8257 n'envoie pas `COMBO_IOCTL_CONNSYS_SOC_HW_INIT`, le pilote de plateforme consys n'etait pas enregistre et
un verrou non initialise etait pris. Corrige (`README.librehu`) : enregistrement dans `do_common_drv_init`, arret
propre si la sonde echoue. Le module KernelSU ne s'etait pas active (reste dans `modules_update`) : a revoir.

Comparaison avec les modules stock (symboles et desassemblage des `.ko` de `/vendor/lib/modules`, `wmt_loader`,
`wmt_launcher`, scripts init du vendor ; fichiers non publies) :
- `wmt_loader` stock : `SET_CHIP_ID` (0x8257), `MODULE_CLEANUP`, `DO_MODULE_INIT`, puis
  `vendor.connsys.driver.ready=yes` ; les scripts init chargent alors `wmt_chrdev_wifi`, `wlan_drv_gen4m`,
  `bt_drv`, `gps_drv`, `fmradio_drv`. Commandes `wmt_launcher` (ioctl 5, 7, 12 a 15, 20, 22, 29 a 31 ;
  `open_stp`, `srh_patch`, `srh_rom_patch`), noeuds `/dev/stpbt`, `/dev/stpgps`, `/dev/wmtWifi`, `/dev/fm`,
  commandes Wi-Fi (`0`, `1`, `S`, `P`, `A`) et dependances des modules : identiques ;
- plateforme consys (reset, alimentation, AFE, EMI, broches, decalages EMI `0xf0068000`...) : celle de `mt6761.c` ;
  differences : les registres PMIC `MT6357_LDO_VCN18_OP_EN` / `VCN33_OP_EN` ecrits par le stock (ajoutes) et la
  region MPU EMI du GPS, que le `gps_drv.ko` stock ne programme pas (retiree pour l'AC8257) ;
- `bt_drv`, `wmt_chrdev_wifi`, `fmradio_drv` et `wlan_drv_gen4m` n'avaient **pas de `module_init`** (charges, ils ne
  faisaient rien) et `fmradio_drv` pas de licence : corrige ;
- module KernelSU : `wmt_drv` en post-fs-data, les autres dans `service.sh` une fois `vendor.connsys.driver.ready=yes`
  (meme ordre que le vendor ; le zip TWRP, qui remplace les fichiers, suit deja cet ordre) ;
- `fmradio_drv`, couche 32 bits (`fm_ops_compat_ioctl`, corrige le 02/11/2026, `97311f83a`, `r146`) : elle reecrit
  toute commande d'une appli 32 bits (LibreHU FM et la radio Jancar sont en armeabi-v7a) avec la taille d'argument de
  `FM_IOCTL_POWERUP`, un pointeur (8 octets pour le pilote 64 bits). `FM_IOCTL_PRE_SEARCH`, `FM_IOCTL_RESTORE_SEARCH`
  et `FM_IOCTL_SETMONOSTERO` sont declarees avec un `int32_t` (4 octets) : seule la premiere etait traitee a part.
  Donc la remise en etat apres un balayage (`mt6631_restore_search` : sortie audio I2S, registres `0x9B` et hote
  `0x80101054`) ne se faisait jamais et le mono force etait refuse. Les deux sont transmises comme `PRE_SEARCH`.
  L'eRT, que le pilote ne decode pas, est rebati par l'appli depuis le journal brut (`FM_IOCTL_RDS_GET_LOG`) ; ce
  journal ne garde que la derniere interruption RDS, mais la puce n'en envoie qu'une par paquet de 6 groupes
  (`FM_RDS_CFG0 = 6`, environ 0,5 s) et l'appli le lit toutes les 0,2 s : pas de groupe perdu, pas de changement.
Tant que les pilotes ne sont pas valides a la main (`insmod` un par un, `dmesg -w`), ne pas installer le zip TWRP
`conn-modules-stable` ni le module KernelSU.

### Deuxieme essai (26/10/2026, modules charges a la main, noyau r77)
`insmod` des six modules dans l'ordre du vendor : aucun plantage. Consys allume (version `0x10020300`, HW/FW
`0x8a00`), ROM patch et patch MCU telecharges, calibration faite. **Wi-Fi** : firmware `WIFI_RAM_CODE_soc1_0_1_1.bin`
charge, `wlan0`, scan et connexion WPA2 OK. **Bluetooth** : allume, scan OK. **Radio FM** : OK (appli LibreHU FM).
**Partage de connexion** : ne demarrait pas, interface nommee `swlan0` (nom Samsung) au lieu de `ap0` : corrige.
GPS : pas encore teste (antenne non branchee). Adresse MAC Wi-Fi : generee (`Using dynamically generated MAC
address`), la NVRAM ayant ete envoyee par `wlan_assistant` avant le chargement manuel du pilote : a revoir au
demarrage normal.

### Troisieme essai (26/10/2026, modules `b6dfc1aa88` charges a la main)
**Wi-Fi, partage de connexion (`ap0`, 5 GHz canal 36), Bluetooth et radio FM : OK.** GPS : `mnld` allume la puce
GPS (`g:2`), position a verifier avec l'antenne. Reste : adresse MAC Wi-Fi generee a chaque demarrage
(`00:08:22:...`, la MAC de la NVRAM est vide) ; installation durable (zip TWRP ou module KernelSU).

### Installation durable (26/10/2026)
`boot_ac8257_bootmenu.img` de `r81` + zip TWRP `conn-modules-stable` `r81-b6dfc1aa8` : demarre, pilotes charges par
les scripts du vendor (meme ordre qu'a la main). Lot 1 valide pour la connectivite ; lot 2 lance.

### A tester sur l'unite
Methode sans risque (la partition boot n'est pas touchee) : `recovery_test_ac8257.img` de la prerelease
`latest-stable-4.9.150`, `fastboot flash recovery recovery_test_ac8257.img` puis `fastboot oem reboot-recovery`
([BUILD.md](BUILD.md)). Un redemarrage normal revient au noyau du boot.

- installer `librehu_connectivity_ksu.zip` de la meme prerelease dans KernelSU Next, puis redemarrer (avec la methode
  recovery : redemarrer par `fastboot oem reboot-recovery` pour rester sur ce noyau) ; ou, noyau flashe dans `boot`,
  le zip TWRP `conn-modules-stable` (voir plus haut) ;
- demarrage, `uname -r` = `4.9.150+` ;
- `cat /data/adb/modules/librehu_connectivity/last.log` : six `loaded` ; `lsmod` ; `dmesg | grep -iE "wmt|wlan|disagrees"` ;
- ecran, tactile, son, Wi-Fi, Bluetooth (appairage, A2DP, appel), GPS, radio FM ;
- MCU / CAN (touches volant, marche arriere), camera de recul ;
- USB : cle, Ethernet RTL8152, lecteur CD / DVD (LibreHU Disc), adb ;
- mise en veille / reprise si possible.

Resultat a reporter ici et dans [STATUS.md](STATUS.md).

## Lot 2 : `legacy-4.9.200`, ex `stable-4.9.200` (4.9.151 -> 4.9.200)

Branche empilee sur `stable-4.9.150` (correctifs de connectivite compris). 3043 commits linux-stable :
**2975 appliques tels quels**, 21 avec un conflit resolu a la main, 4 avec un conflit dont les lignes amont etaient
deja la, 2 en partie (conflit dans un fichier non compile), 18 deja presents (9 identiques, 9 sous une forme
Android / MediaTek), 23 ignores (conflit seulement dans du code non compile ou fichier absent du noyau Jancar).
Detail complet : [stable/lot2-4.9.151-200.tsv](stable/lot2-4.9.151-200.tsv).

Securite : la faille binder **CVE-2019-2215** (« Bad Binder ») etait deja corrigee dans le binder MediaTek
(`BINDER_LOOPER_STATE_POLL`, `POLLFREE`, `synchronize_rcu`) ; course coredump / `mmget_not_zero()`
(**CVE-2019-11599**) appliquee, partie binder reportee dans `binder_alloc.c` ; nombreux correctifs reseau (ipv6,
tunnels, netfilter), ext4, f2fs, USB, `mitigations=`.

### Conflits resolus a la main (choix)
- `Makefile` : bloc clang deplace apres le Makefile d'architecture (amont) avec nos options Android, `CLANG_FLAGS`
  (amont) avec le triplet Android `CLANG_TRIPLE`, `GCC_TOOLCHAIN_DIR` depuis `elfedit` (present dans la chaine AOSP) ;
- `arch/arm64/kernel/traps.c` `die()` : logique MediaTek gardee (trylock, `die_owner`, AEE), principe amont reporte
  (etat des IRQ sauvegarde / restaure, deverrouillage apres les `panic()`, attente avec IRQ actives) ;
- `arch/arm64/mm/proc.S` : `osdlr_el1` sauvegarde dans l'emplacement libre, `tpidr_el1` / `sp_el0` Android gardes,
  meme disposition dans `cpu_do_suspend` et `cpu_do_resume` ;
- `drivers/tty/serial/8250/8250_port.c` : annulation amont de « Don't service RX FIFO if interrupts are disabled »
  prise (bloc AutoChips garde). **UART de la MCU : a verifier en priorite** (touches volant, boitier CAN) ;
- `f_fs.c` (gadget USB, adb) : forme MediaTek + attente de la requete annulee ; `fault.c`, `vdso.c`, `sd.c`, `ext4`,
  `fscrypt`, `bpf`, `ip6_tunnel`, `fib_rules` (Android UID gardes) : voir le journal.

### Corrections apres application
`sd.h` : `logical_to_bytes()` ; `f_fs.c` : la completion MediaTek est dans `ffs_data` ; KernelSU : linux-stable a
maintenant son `<linux/overflow.h>` (sans `struct_size()`), repli dans `compat/k49/ksu_k49.h`.

### A tester sur l'unite
Meme methode que le lot 1 (`recovery_test`, puis `boot` + zip des modules de connectivite du meme run), puis :
demarrage ; MCU / CAN et touches au volant (UART 8250) ; mise en veille et reprise (`proc.S`) ; Wi-Fi, partage de
connexion, Bluetooth, FM, GPS ; USB (adb, cle, Ethernet, lecteur CD/DVD) ; camera de recul ; son.

### Essai sur l'unite (27/10/2026, `r108`, zip `kernel-stable-4.9.200`)
Avec le correctif KernelSU (seqno AVC) : `Boot is finished (13805 ms)`, launcher affiche ; modules de connectivite
charges par les scripts du vendor en ~1 s (`wmt_loader: do kernel module init succeed`) ; Wi-Fi (p2p0 connecte),
Bluetooth (firmware configure) et GNSS demarres. Pas encore verifies : MCU / CAN, veille, FM, USB, camera, son.

## Lot 3 : `legacy-4.9.225`, ex `stable-4.9.225` (4.9.201 -> 4.9.225)

Branche empilee sur `stable-4.9.200` (avec la mise a jour KernelSU Next v3.4.2-legacy). 2552 commits linux-stable :
**2529 appliques tels quels**, 12 avec un conflit resolu a la main, 1 avec un conflit dont les lignes amont etaient
deja la, 2 deja presents (1 identique, 1 sous une forme Android), 8 ignores (conflit seulement dans du code non
compile). Detail complet : [stable/lot3-4.9.201-225.tsv](stable/lot3-4.9.201-225.tsv).

Securite (parties compilees chez nous) : ext4 (**CVE-2019-19037**), selection de la console virtuelle
(**CVE-2020-8648**), course `pivot_root` / montages (**CVE-2020-12114**) ; nombreux correctifs USB gadget (adb,
CarPlay en NCM), reseau, f2fs, ALSA, hrtimer, thermal.

### Conflits resolus a la main (choix)
- `drivers/usb/gadget/configfs.c` (gadget USB : adb, MTP, CarPlay) : verrou `gi->spinlock` et drapeau `unbind`
  ajoutes ; avec `CONFIG_USB_CONFIGFS_UEVENT` (notre cas) `android_setup` / `android_disconnect` restent les
  fonctions du gadget, comme dans android-4.9 ; suspend / resume passent par les versions protegees ;
- `drivers/usb/gadget/function/f_ncm.c` (CarPlay) : compteur `notify_count` amont, tests NULL et journaux Jancar
  gardes ;
- `drivers/thermal/thermal_core.c` : version amont (`cancel_delayed_work_sync` a la suppression d'une zone ;
  MediaTek avait mis cet arret en commentaire) ;
- `kernel/time/hrtimer.c` : etat `PINNED` MediaTek garde, ecritures de `timer->state` en `WRITE_ONCE` ;
- `sound/core/rawmidi.c` : `realloc_mutex` Android garde, compteur de reference du tampon amont ;
- `kernel/cpu.c`, `printk.c`, `spidev.c`, `xhci-hub.c`, `mmu.c`, `dm.c`, `ext4.h` : voir le journal.

### Corrections apres application
`configfs.c` : `configfs_composite_setup` / `_disconnect` seulement sans `CONFIG_USB_CONFIGFS_UEVENT` (fonctions
inutilisees sinon, erreur en `-Werror`). `tools/stable/apply.py` cherchait les commits deja appliques dans les 4000
derniers seulement : toute la branche maintenant.

### A tester sur l'unite
Comme le lot 2, en insistant sur l'USB (adb, CarPlay, cle, Ethernet), la mise en veille, la temperature (zones
thermiques) et le son.

## Lot 4 : `legacy-4.9.250`, ex `stable-4.9.250` (4.9.226 -> 4.9.250)

Branche empilee sur `stable-4.9.225`. 1956 commits linux-stable : **1948 appliques tels quels**, 2 avec un conflit
resolu a la main, 1 en partie (conflit dans un fichier non compile), 3 deja presents (1 identique, 2 sous une forme
Android), 2 ignores (conflit seulement dans du code non compile). Detail complet :
[stable/lot4-4.9.226-250.tsv](stable/lot4-4.9.226-250.tsv).

Securite (parties compilees chez nous) : `af_packet` (**CVE-2020-14386**, ecriture hors limites depuis un socket
paquet), `mremap` (**CVE-2020-10757**), clavier de la console virtuelle (**CVE-2020-25656**) ; binder : le
gestionnaire de contexte ne peut plus prendre de reference sur lui-meme.

### Conflits resolus a la main (choix)
- `drivers/android/binder.c` : le correctif amont vise l'ancien binder ; reporte sur le binder MediaTek (nouveau
  binder) comme sa version pour 4.14 : `BC_INCREFS` / `BC_ACQUIRE` sur la reference 0 refuse au gestionnaire de
  contexte lui-meme ; le refus d'une transaction vers son propre gestionnaire existait deja ;
- `drivers/tty/serial/8250/8250_port.c` (**UART de la MCU**) : bloc AutoChips garde, `skip_rx` amont ajoute. Il
  n'agit qu'avec le controle de flux materiel automatique (`UPSTAT_AUTOCTS` / `UPSTAT_AUTORTS`) ;
- serie fscrypt de 4.9.2xx (`fscrypto: move ioctl processing...`, `use EEXIST...`) : deja dans le fscrypt plus
  recent du noyau Android.

### Corrections apres application
`mm/memblock.c` (code MediaTek de mise en ligne de memoire) : `build_all_zonelists()` prend maintenant un troisieme
argument (`mm: Avoid calling build_all_zonelists_init under hotplug context`), `true` comme les autres appels a
chaud.

### A tester sur l'unite
Comme le lot 3, en insistant sur la MCU (touches au volant, CAN : UART 8250) et le Wi-Fi / partage de connexion
(`af_packet`).

## Lot 5 : `legacy-4.9.300`, ex `stable-4.9.300` (4.9.251 -> 4.9.300)

Branche empilee sur `stable-4.9.250`. 2693 commits linux-stable : **2659 appliques tels quels**, 15 avec un conflit
resolu a la main, 3 avec un conflit dont les lignes amont etaient deja la, 1 en partie, 4 deja presents, 11 ignores
(9 conflits seulement dans du code non compile, 2 correctifs d'un pilote absent). Detail complet :
[stable/lot5-4.9.251-300.tsv](stable/lot5-4.9.251-300.tsv).

Securite (parties compilees chez nous) : ramasse-miettes `af_unix` contre `MSG_PEEK` (**CVE-2021-0920**, exploitee
sur Android) ; binder : controles SELinux et euid par les identifiants du processus (**CVE-2021-39686**), reportes a
la main sur le binder MediaTek ; boucle `LDXR/STXR` bornee dans les futex arm64 ; `fget` contre la fermeture
concurrente ; compteur de references utilisateur des handles ION ; `wake_up_pollfree()` (binder, signalfd) ; USB
gadget (ep0). (Les correctifs Bluetooth de ce lot visent la pile Linux `CONFIG_BT`, non compilee ici : le
Bluetooth de l'unite passe par le pilote MediaTek.)

### Conflits resolus a la main (choix)
- `drivers/android/binder.c` (binder MediaTek, nouveau binder) : `proc->cred` pris a l'ouverture et rendu dans
  `binder_free_proc()`, `security_binder_transaction` / `transfer_binder` / `transfer_file` avec les `cred` (comme
  la version amont 4.14+) ; `wake_up_pollfree()` sous le verrou interne ;
- `arch/arm64/include/asm/futex.h` : boucle bornee (`loops`, `-EAGAIN`) avec `uaccess_enable()` / `uaccess_disable()`
  de l'ACK a la place des `ALTERNATIVE` PAN ;
- ION (`ion-ioctl.c`, `ion.c`, `ion_system_heap.c`) : compteur utilisateur des handles et ordre des references
  amont, journaux MediaTek et `ion_handle_get_by_id()` (pour `ion_drv_get_handle()`) gardes ; les ioctl MediaTek ne
  creent pas de handle ;
- `drivers/mmc/core/mmc.c` (**eMMC**) : delai de changement de partition x4 de MediaTek garde, minimum et repli sur
  `GENERIC_CMD6_TIME` amont ;
- `fs/ext4/ioctl.c` : argument `flags` (discard securise, Android) garde ; `fs/crypto/fname.c` : `hash` et
  `minor_hash` toujours copies dans la forme Android ; `include/net/sock.h` : `sk_uid` (Android) et `sk_peer_lock` ;
  `vmlinux.lds.h`, `thread_info.h`, `composite.c`, `configfs.c`, `usbstring.c` : voir le journal.

### Corrections apres application
- `drivers/spi/spi-ac82xx.c` : deux correctifs de `spi-mt65xx.c` (absent ici) avaient ete poses sur le pilote SPI
  AutoChips par la detection de renommage de `git am -3` ; « Fix fifo transfer » cassait la compilation : annule ;
  « Avoid NULL pointer crash in interrupt » garde (sans effet de bord ici). `tools/stable/apply.py` applique
  maintenant sans detection de renommage et s'arrete si un commit touche d'autres fichiers que l'original ;
  `tools/stable/renameaudit.py` verifie une branche (lots 1 a 5 : seul ce cas) ;
- `fs/fs-writeback.c` : appel MediaTek a `block_dump___mark_inode_dirty()` retire avec la fonction ;
- `drivers/block/zram/zram_drv.c` : `pages_compacted` est un `atomic_long_t` (fichier proc MediaTek) ;
- `drivers/usb/core/hub.c` (vu le 30/10/2026, corrige sur `stable-4.9.337` seulement, `e4e853475`) : « Fix locking
  issues with address0_mutex » (4.9.292, applique sans conflit) prend `usb_lock_port()` et `address0_mutex` en tete
  de la boucle de `hub_port_connect()` et ne les rend plus sur le chemin `done:`. L'abandon MediaTek d'une
  enumeration pendant l'entree en veille ou un reboot (`goto done` juste apres `usb_alloc_dev()`) sortait donc avec
  les deux verrous tenus : toute enumeration ou reset-resume suivant sur le bus restait bloque. Le test est fait
  avant les verrous. `stable-4.9.300` et `-319` avaient le meme defaut : corrige sur `legacy-4.9.300` et `-319` lors du
  portage du 01/11/2026 (les lots 1 a 4 n'ont pas ce code).

### A tester sur l'unite
Comme le lot 4, en insistant sur tout ce qui passe par binder et ION (demarrage complet, camera de recul, video,
applications), le stockage eMMC (changement de partition : demarrage, OTA) et l'USB (cles, adb, CarPlay :
voir l'audit du lot 7, `hub.c`).

## Lot 6 : `legacy-4.9.319`, ex `stable-4.9.319` (4.9.301 -> 4.9.319)

Branche empilee sur `stable-4.9.300`. 843 commits linux-stable : **829 appliques tels quels**, 7 avec un conflit
resolu a la main, 1 avec un conflit dont les lignes amont etaient deja la, 1 deja present, 1 non repris (forme
MediaTek gardee), 4 ignores (conflit seulement dans du code non compile). Detail complet :
[stable/lot6-4.9.301-319.tsv](stable/lot6-4.9.301-319.tsv).

Contenu principal : la serie arm64 **Spectre-BHB** (CVE-2022-23960 ; le Cortex-A53 de l'AC8257 n'est pas dans la
liste des coeurs touches, la serie change surtout l'infrastructure des capacites CPU et des vecteurs d'exception),
`exec` avec `argv` vide (noyau, **CVE-2021-4034**), USB gadget `rndis` (verrou de la file de reponses : partage de
connexion USB), dm-verity marque `DM_TARGET_IMMUTABLE` (verity reste actif, rien n'est desactive).

### Conflits resolus a la main (choix)
- `arch/arm64/kernel/entry.S`, `cpufeature.c` : vecteurs et trampoline amont, `__nocfi` (CFI de l'ACK) garde ;
- `drivers/usb/gadget/function/rndis.c` : `resp_lock` amont pose sur les parcours MediaTek de la file ;
- `drivers/md/dm-verity-target.c` : `DM_TARGET_IMMUTABLE` ajoute, version 1.4.0 (Android) gardee ;
- `include/linux/bpf.h` : fonctions Android et `unprivileged_ebpf_enabled()` gardees ;
- `pinctrl-mtk-common.c` (fuite d'une reference `of_node` au demarrage) : version MediaTek gardee.

### Corrections apres application
- `arch/arm64/kernel/cpu_errata.c` : l'entree ACK de l'erratum 855873 (Cortex-A53 r0p0 a r0p4, donc l'AC8257)
  passe a la nouvelle macro `ERRATA_MIDR_REV_RANGE`, meme plage ;
- `drivers/clocksource/Kconfig` : `tools/stable/apply.py` comptait les `Kconfig` / `Makefile` hors du code compile
  et avait laisse de cote le symbole `ARM_ARCH_TIMER_OOL_WORKAROUND` (le code du timer le reference) : ajoute comme en
  amont. `apply.py` traite maintenant les `Kconfig`, `Makefile` et `Kbuild` des repertoires compiles, de `arch/arm64`
  et de `scripts` comme du code compile. Releve des lots precedents : seuls des fichiers x86 / EFI / KASAN et trois
  remaniements de `scripts/` (lot 1, la compilation n'en depend pas) avaient ete laisses ainsi.

### A tester sur l'unite
Comme le lot 5, en insistant sur la mise en veille / reprise (vecteurs d'exception), le partage de connexion USB
(`rndis`) et le demarrage avec dm-verity actif.

## Lot 7 : `stable-4.9.337` (4.9.320 -> 4.9.337, fin de la branche 4.9 amont)

Branche empilee sur `stable-4.9.319`. 1259 commits linux-stable : **1250 appliques tels quels**, 5 avec un conflit
resolu a la main, 1 avec un conflit resolu automatiquement (corrige ensuite, voir l'audit), 3 ignores (conflit
seulement dans du code non compile). Detail complet : [stable/lot7-4.9.320-337.tsv](stable/lot7-4.9.320-337.tsv).

Contenu principal : la **reecriture de `drivers/char/random.c`** (173 commits, BLAKE2s, graine du chargeur de
demarrage par `rng-seed` du device tree) passee sans conflit ; verrou `isec->lock` de SELinux en spinlock ; FDT
mappe en ecriture pendant `early_init_dt_scan()` puis en lecture seule. Les CVE citees par les commits de ce lot
visent surtout Xen, `cls_route` (`CONFIG_NET_CLS_ROUTE4`, non compile) et la pile Bluetooth Linux (non compilee).

### Conflits resolus a la main (choix)
- `security/selinux/hooks.c` : `selinux_inode()` (ACK) garde, variables locales amont ; verrouillage de
  `inode_doinit_with_dentry()` verifie (verrou relache pendant la lecture des attributs etendus) ;
- `arch/arm64/kernel/setup.c` : FDT remappe en lecture seule apres le parcours (il l'etait deja avant),
  `machine_desc_set()` MediaTek garde ;
- `drivers/of/fdt.c` (graine `rng-seed`), `sound/usb/endpoint.c` (tampon en SRAM MediaTek garde),
  `drivers/mmc/core/sdio_bus.c` (`embedded_sdio` Android et quirk amont) : voir le journal.

### Corrections apres application
- `drivers/char/Kconfig` : menu « Character devices » ferme deux fois (resolution automatique) ;
- `mtk_idle.c` : `mtk_cpuidle_framework_init()` est `__init` et etait exportee ; `modpost` en fait maintenant une
  erreur ; son seul appelant est dans le noyau : export retire.

### Essai sur l'unite (27/10/2026, `r113`, zip `kernel-stable-4.9.337`)
`Boot is finished (14030 ms)`, launcher affiche ; `latest_notif` absent du journal ; aucune erreur noyau (BUG,
WARNING, Oops, blocage, erreur mmc / USB / systeme de fichiers) dans le dmesg capture (149 s a 235 s apres le
demarrage) ; modules de connectivite charges en ~1 s, Wi-Fi (p2p0 connecte), Bluetooth et GNSS demarres ; logcat
comparable a 4.9.200 (memes erreurs vendor).

Tests fonctionnels de l'utilisateur (27/10/2026, meme noyau, `/proc/version` = `Linux version 4.9.337+ (dokt@librehu)
... #1 SMP PREEMPT Tue Oct 27 12:09:54 UTC 2026`) : **OK** pour USB (correctif `hub.c` exerce) et mode adb, MCU,
Bluetooth (son, et infos batterie / reseau du telephone remontees par LibreHU Bridge), Wi-Fi, point d'acces Wi-Fi,
KernelSU Next (root), installation par l'OTA via TWRP, radio FM, GPIO marche arriere et frein a main, entrees video
CVBS 1 et 2, camera RCA en mode CVBS.
Ensuite : lecteur CD **OK** ; temperatures 32 a 43 °C sur les capteurs reels (`-127000` = capteur absent de l'AC8257,
valeur fixe de `get_immediate_*_wrap()` dans `thermal/ac8257/src/mtk_tc.c`).
Restent a verifier : GPS avec antenne, mise en veille / reprise, partage de connexion USB (`rndis`), appel
Bluetooth, Ethernet USB. Android Auto sans fil (Wi-Fi Direct) : pas un probleme du noyau. La puce (connsys, pilote
gen4m) n'a qu'une radio sans DBDC : box sur 2462 MHz et groupe Wi-Fi Direct d'Open Headunit sur 5180 MHz = partage
multicanal (MCC, ~95 bascules par reseau en 85 s dans les logs du 27/10). Corrige cote appli (Open Headunit LibreHU
`c77f7d3`, 27/10) : groupe sur le canal du Wi-Fi client quand c'est un canal 5 GHz hors DFS, sinon 5 GHz hors DFS
(Android Auto sans fil demande le 5 GHz). A tester sur l'unite.

## Audit des resolutions automatiques (lots 1 a 7)

`tools/stable/apply.py` resolvait seul un conflit quand toutes les lignes ajoutees par l'amont existaient deja
quelque part dans le fichier, en gardant notre cote. Cela perdait les **suppressions** du commit amont, et une
ligne « deja presente » pouvait l'etre ailleurs dans le fichier. Les 15 cas des 7 lots ont ete relus a la main :

| Commit linux-stable | Lot | Fichier | Constat | Correction |
|---|---|---|---|---|
| `b13daa1c3d42` usb: hub: Fix usb enumeration issue due to address0 race | 5 | `drivers/usb/core/hub.c` | **`hub_port_init()` prenait encore `address0_mutex` deja tenu par ses appelants : blocage a chaque enumeration USB** | verrou retire (`legacy-4.9.300`, `legacy-4.9.319`, `stable-4.9.337`) |
| `32d782808b84` futex: Mark the begin of futex exit explicitly | 5 | `kernel/exit.c` | barriere `PF_EXITING` restee apres `exit_signals()` (redondante) | retiree comme en amont (300 et suivantes) |
| `75b66cc00943` PM / core: Clear the direct_complete flag on errors | 1 | `drivers/base/power/main.c` | `direct_complete = false` manquait quand un reveil est en attente (contexte Android) | ajoute (toutes les branches) |
| `796f458ad791` crypto: asymmetric_keys - select CRYPTO_HASH | 2 | `crypto/asymmetric_keys/Kconfig` | 2 `select` sur 3 manquaient (options non activees) | ajoutes (337) |
| `df13e556eee4` block_dump: remove block_dump feature | 5 | `fs/fs-writeback.c` | appel MediaTek reste | corrige au lot 5 |
| `1e0dacdd9366` random: credit cpu and bootloader seeds by default | 7 | `drivers/char/Kconfig` | `endmenu` en double | corrige (337) |
| `1451b7fe7a36`, `120db145140a` | 6, 3 | `cpufeature.c`, `mmu.c` | contenu amont present (seuls des `#include` inutiles restent) | rien |
| `740f140b5dc4`, `9362c0885a48`, `7601d81506ef` | 1, 2, 2 | `Makefile` | bloc clang reorganise a la main au lot 2, compilation identique a l'amont pour nos options | rien |
| `86e514306bfb`, `8fca3c364683`, `f8c66aba27fa` | 1, 2, 1 | Xen, EFI, UFS | non compiles (`CONFIG_XEN`, `CONFIG_EFI`, `CONFIG_SCSI_UFSHCD` absents) | rien |

`apply.py` ne resout plus rien seul : tout conflit dans un fichier compile arrete l'application.

## Veille et reprise

Etat au 01/11/2026, branche `stable-4.9.337`.

- **Extinction des coeurs** (29/10, toutes les branches stable, `0ac5529bd` sur 337) : le `smpboot_park_threads()`
  d'AutoChips attend que tous les threads smpboot du coeur aient quitte la file d'execution ; depuis 4.9.120
  (« cpu/hotplug: Make bringup/teardown of smp threads symmetric ») il tourne dans `cpuhp/N` lui-meme, qui ne la
  quitte jamais : `echo 0 > cpuN/online` et la veille bloquaient. Le thread appelant n'est plus compte. Valide en
  `r123` (coeurs 3, 2, 1 eteints puis rallumes).
- **Premiere vraie veille** (29/10, `r123`, contact coupe 60 s) : 52,9 s en veille, reveil par l'impulsion PB2 de
  la MCU (EINT PMIC). Au reveil : dalle noire (image presente dans scrcpy, retro-eclairage allume), « GTP wakeup
  sleep failed », DVD USB a rebrancher, son absent.
- **Dalle** (`r126`, `37725299b`) : la dalle est une MIPI DSI dont la table d'init est dans la MetaZone Jancar ; le
  paquet GPL n'a pas les fonctions `jac_*` du pilote LCM : le noyau ne la reinitialisait jamais apres la coupure
  de PB4 par la MCU. `lcm_init()` / `lcm_suspend()` reprennent la sequence du noyau stock #72.
- **Correctifs `r127`** (30/10) :

| Commit | Correctif |
|---|---|
| `4aba1ef04` lcm | coupure de la dalle (GPIO 170 / 164) 80 ms apres la veille en travail differe, annule au debut de `jac_lcm_init()` : un ecran eteint puis rallume vite ne coupe plus la dalle pendant son init |
| `3083afcea` disp | `fast_disp_composer` attend la reprise de l'affichage au lieu d'une VSYNC qui ne vient pas : plus de 10 « wait VSYNC timeout » par seconde ecran eteint |
| `fa8d201e6` gt9xx | un seul reset au reveil : `gtp_send_cfg()` renvoie 2 quand rien n'est envoye (pilote de reference Goodix) ; avant, 5 resets et « GTP wakeup sleep failed » a chaque allumage |
| `e4e853475` usb | abandon MediaTek d'une enumeration (veille, reboot) avant `address0_mutex` (voir le lot 5) |
| `41bff516e` imgsensor | `regulator_put()` meme quand l'alimentation est eteinte : un regulateur fuyait a chaque mise sous tension camera |
| `dfccf2efa` cpufreq | la SSPM recoit les tensions d'overclock relevees ([TUNING.md](TUNING.md)) |
| `f8162dde7` tp9963 | `msleep` au lieu de `mdelay` dans la detection de format (jusqu'a 700 ms de CPU en attente active) |
| `a1df947ca` ppm | commentaire : l'OPP PTPOD de la table OC est l'index 11 |

A tester : ecran eteint quelques minutes puis `dmesg | grep -c "wait VSYNC timeout"` (0 ou 1) ; ecran eteint puis
rallume vite (image) ; un seul « GTP RESET » par allumage ; vraie veille contact coupe 60 s (dalle, tactile, USB),
puis `dmesg` complet. Restent : DVD USB (« runtime PM trying to activate child device host0 but parent
(2-1.4:1.0) is not active » au reveil, journal complet a relire) et son absent (le processeur audio BD37534,
I2C 6 0x40, pilote par LibreHU-service, perd probablement ses registres quand la MCU coupe PB4).

- **Correctifs `r130`** (31/10) :

| Commit | Correctif |
|---|---|
| `630f95d9a` boot_state | si l'espace utilisateur n'ecrit pas `resume_end` 10 s apres une reprise, le noyau l'envoie lui-meme (`/sys/module/boot_state/parameters/resume_end_ms`, 0 = jamais) : sinon l'USB restait dans le mode « veille » d'AutoChips (une seule tentative d'enumeration, erreurs usb-storage non retentees, delais SCSI divises par deux) jusqu'a la veille suivante. QuickBoot l'ecrit deja (dmesg du 29/10) : filet de securite |
| `a4cfbbb2d` usb hub | les ports dont l'enumeration a ete abandonnee pendant la veille (une seule tentative) sont re-enumeres a `resume_end`, avec toutes les tentatives : un peripherique lent a revenir apres la coupure de PB4 n'est plus a rebrancher. Ce n'est pas le correctif du DVD du 29/10 : ce jour-la le hub et le lecteur avaient ete repris (reset-resume), pas abandonnes |
| `ed422b649` usb gadget | `android_setup()` (gadget Android, `CONFIG_USB_CONFIGFS_UEVENT`) sous `gi->spinlock`, comme `configfs_composite_setup()` du lot 3 : une requete SETUP pendant un changement de fonctions USB (adb, MTP, RNDIS, bascule CarPlay) pouvait utiliser la memoire liberee par `configfs_composite_unbind()` |

- **Essai du 01/11 (`r134`, puis `r143`)** : veille d'environ 30 s, reveil par la MCU, `resume_end` envoye par
  `system_server`. USB (hub, cle, lecteur CD : sommaire du disque relu au reveil) **OK**. Dalle noire, retroeclairage
  allume : `jac_lcm_init()` tournait mais envoyait la table LVDS (`interface_client NULL`) au lieu de la table DSI,
  car `r126` lisait la table a des index hors de la MetaZone (`0x101A5` / `0x102DB` ; la MetaZone a 500 valeurs et
  200 entrees binaires). **Corrige en `r143`** (`4f489fde8` : table aux entrees binaires 165 a 199, soit `0x100A5`,
  longueur en `0x101DB` ; verifie sur une copie de la MetaZone de l'unite : 86 commandes, 368 octets, comme le
  journal du noyau stock), **valide sur l'unite le 01/11**.
- **Son absent au reveil** (trace I2C du 01/11, `events/i2c` filtre sur le bus 6) : apres la reprise,
  LibreHU-service renvoie au BD37534 volume, tonalites, faders, loudness, caisson et leve le mute (ecritures
  acquittees), mais pas la sequence de demarrage de la puce ni le choix de l'entree (`0x01`, `0x03`, `0x05`,
  `0x41` / `0x44` / `0x47`), perdus a la coupure de PB4 : la puce n'ecoute plus l'entree Android. Corrige dans
  LibreHU-service (`be5f5cc`, 01/11) : a l'allumage d'ecran qui suit une suspension du SoC, `HeadUnit.reinitAudio()`
  renvoie la sequence de demarrage, l'entree et tous les reglages ; a tester.
- **adb apres la veille** : le port OTG repart en peripherique et le PC le reconnait (`USB_STATE=CONFIGURED`), mais
  pendant qu'Android est encore gele ; adb ne se reconnecte qu'apres une bascule hote / peripherique
  (LibreHU-service). **Corrige en `r144`** (`8c0f114d1`) : a `STATUS_RESUME_END` apres une reprise du noyau, le port
  est deconnecte puis reconnecte dans son role (peripherique : `mt_usb_dev_disconnect()` / `mt_usb_connect()` ;
  hote : `mt_usb_host_disconnect()` / `mt_usb_host_connect()`), comme cette bascule ; duree de la deconnexion :
  `/sys/module/usb20/parameters/otg_replug_ms` (300 ms, 0 = coupe) ; a tester.

## Correctifs du 22/12/2026 (arret, Wi-Fi Direct, cameras, MetaZone)

Trois viennent du noyau d'[ItzHoffe](https://github.com/ItzHoffe/android_kernel_autochips_ac8257_4.9) (KernelSU, Wi-Fi, cameras).
Meme code sur `rc-4.19.325`, `stable-4.9.337`, `test/rc-4.19.325-jancar` et `test/st7123-tpd`. Pas encore essayes sur
une unite.

- **KernelSU** (`pkg_observer.c`) : le chemin de `/data/system` et de `/data/adb` est rendu des que la surveillance est
  posee. Avant, `/data` ne pouvait pas etre demonte a l'arret (« Device or resource busy ») et son journal etait rejoue au
  demarrage. Essai en machine virtuelle (4.9 et 4.19) : memes evenements vus, `umount` reussi.
- **Wi-Fi** (gen4m, `nic.c`) : `p2p0` / `ap0` n'ont plus la meme adresse que `wlan0` quand celle-ci vient du numero de
  serie (bit local deja a 1). L'adresse Wi-Fi Direct / point d'acces change donc une fois : un appareil deja associe peut
  demander une nouvelle association.
- **Cameras** (`imgsensor_i2c.c`) : un bus I2C absent rend une erreur au lieu d'un pointeur NULL ; un verrou par bus. Memes
  transferts qu'avant pour TP2850, TP2854 et TP9963.
- **MetaZone** : une demande de plus de 2 Mio (taille de la zone) est refusee par `ioctl`.
- **GT928** : un echec de `request_irq()` est ecrit dans le journal.
