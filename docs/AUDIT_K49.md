# Audit du noyau 4.9 (branche de test) : trouvailles et correctifs

Audit des pilotes compiles avec `ac8257_ujc201_defconfig` sur `test/st7123-tpd` (`b82db203c`) : 1 745 fichiers C de
`drivers/` (1 568 integres, 177 en modules), pris dans le journal de la CI. Methode : constats de l'audit 4.19
(`docs/AUDIT_K419.md` de la branche `rc-4.19.325`) reverifies dans le code 4.9, cppcheck 2.13 avec les options du
defconfig, recherche des entrees utilisateur (`copy_from_user`, `mmap`, `sscanf`, droits des noeuds), relecture du
code LibreHU, des ajouts Jancar et des pilotes AutoChips. Pas d'essai sur l'unite : tout est a verifier (liste a la
fin).

## Corrige

| Id | Gravite | Probleme | Fichier | Correctif |
|---|---|---|---|---|
| A1 | haut | `xt_qtaguid` : 2 use-after-free de `sock_tag` (untag par un autre processus ; chemin paquet sans verrou) | `net/netfilter/xt_qtaguid.c` | les 2 morceaux de l'ACK `android-4.9-p` (comme `ce91282bc` en 4.19) |
| A2 | haut | `Dualarm_Lock` pris sans couper les interruptions, aussi dans les gestionnaires d'IRQ de l'ARM2 ; attente du registre sans limite | `drivers/misc/autochips/dualarm/dual_hal.c` | `spin_lock_irqsave`, attente bornee a 50 ms (comme `cb473a65e`) |
| A3 | haut | Passage de la camera de recul rapide (ARM2) a Android : reveil par n'importe quel message, file d'attente sur la pile, aucun delai maximal | `drivers/misc/autochips/backcar/backcar.c` | file statique et condition (comme `b5e5e02ef`) + delai 10 s (HAL) / 1 s (veille, refusee sinon), pas de 2e `APP_READY` a la relance, pas de verrou d'eveil depuis la veille |
| B1 | moyen | Memoire reservee (zones ARM2, fin du framebuffer) rendue a Linux alors que le M4U la mappe encore | `backcar.c`, `pseudo_m4u_v2.c`, `pseudo_m4u.h`, `mtkfb.c` | demappage avant `free_memblock_runtime()`, tas ION FB limite a la partie gardee (comme `0662a9744`) |
| B2 | moyen | GT928 `/proc/gt9xx_config` : `sscanf("%s")` sans largeur dans `mode_str[15]`, tampon non termine | `GT928/gt9xx_driver.c` | `%14s`, copie bornee |
| B3 | moyen | Outil Goodix `/proc/gmnode*` : longueurs du paquet non verifiees ; lecture qui ecrivait directement dans le pointeur utilisateur (oops avec PAN) ; tampon trop court de 4 octets | `GT928/goodix_tool.c` | en-tete verifie avant usage, tampon noyau pour la lecture, `copy_from_user` pour le nom de firmware, tampon agrandi |
| B4 | moyen | `/dev/rdi0` : `mmap` de toute la memoire physique (alors que `CONFIG_DEVMEM` est coupe) | defconfig | `# CONFIG_MTK_RDI is not set` |
| B5 | moyen (perf) | Detection du pont DS90UB947 par I2C a chaque pas de luminosite ; double `i2c_unregister_device` | `lcm_driver_common.c`, `lcm_i2c_interface.[ch]` | pas d'I2C sans client, resultat garde (echec reessaye toutes les 5 s) (comme `159bb6ec7`) |
| C1 | bas | PSCI : index d'etats MediaTek 4 a 7 lus apres la fin du tableau de 3 etats ; pas de test de table absente | `drivers/firmware/psci.c` | index borne (meme valeur 0 qu'avant), test NULL (comme `bba1fed28`) |
| C2 | bas | `init_ts()` testait `ts` au lieu de `tsd` apres `kmalloc` | `drivers/input/touchscreen/touchscreen_cust.c` | test corrige |
| C3 | bas | DI : `misc_register` non verifie, fuite de `pri_dev` et des timelines sur erreur | `drivers/misc/autochips/di/di/di_drv.c` | chemins d'erreur |
| C4 | bas | Console pstore precoce : boucle infinie si l'en-tete garde a `start == data_size` | `drivers/misc/librehu/early_pstore_console.c` | en-tete refuse |
| C5 | bas | LED : `1 << 32` (comportement indefini) au niveau 32 / 64 | `leds/ac8257/mtk_leds.c` | `0xffffffff` |
| C6 | bas | Statistiques d'affichage : ecriture a l'indice 20 d'un tableau de 20 | `videox/debug.c` | indice max 19 |
| C7 | bas | `disp_lcm` : allocations multipliees par la taille d'un pointeur (8 fois trop) | `videox/disp_lcm.c` | `sizeof(struct ...)` |
| C8 | bas | `eas_plus` : test `val < 1024 \|\| val >= 0` toujours vrai | `sched/eas_plus.c` | `&&` |
| C9 | bas | Veille Jancar : recherche DT et `gpio_request` avec interruptions coupees ; au reveil toutes les broches remises a 1 | `base/power/spm/common/mtk_sleep.c` | init dans `.begin` ; chaque broche reprend son etat d'avant la veille (MCU toujours a 1) |
| C10 | bas | Himax : 4 noeuds `/proc` en 0666 | `hxchipset/himax_common.c` | 0664 |
| C11 | bas | MetaZone : avec une taille 0, le pointeur utilisateur etait passe tel quel et lu comme pointeur noyau (`IOCTL_MZ_FLUSH`, `IOCTL_MZ_FACTORY_REST`) | `drivers/misc/autochips/metazone/metazone_drv.c` | pointeur remis a NULL, taille verifiee |
| P1 | perf | KPTI force sur Cortex-A53 (non touche par Meltdown) des que `CONFIG_RANDOMIZE_BASE=y`, meme sans decalage KASLR | `arch/arm64/kernel/cpufeature.c` | force seulement si `kaslr_offset() > 0` (comme le `kaslr_requires_kpti()` amont) ; `kpti=1` le force toujours |
| P2 | perf | Filtres seccomp (a chaque appel systeme d'une appli) et eBPF de netd interpretes | defconfig, `kernel/bpf/core.c` | `CONFIG_BPF_JIT=y`, JIT actif par defaut (Android 9 n'ecrit pas `net.core.bpf_jit_enable`) ; un programme non traduit reste interprete |

## Wi-Fi (24/12/2026)

Pilote `gen4m` (`drivers/misc/mediatek/connectivity/wlan/core/gen4m`), meme correctif sur les deux branches de test :
4.9 `4bf1ee58b`, `4b3c4d6fc`, `90b3ef252` ; 4.19 `beaeb1618`, `e4ff5391d`, `0ee7a3191`. Defauts d'origine MediaTek :
longueurs recues par radio crues sur parole. Pas encore dans les branches des ROM (`stable-4.9.337`, `rc-4.19.325`).

| Gravite | Probleme | Fichier | Correctif |
|---|---|---|---|
| haut | Demande de mesure 802.11k : plus de 64 canaux ecrits dans une table de 64 (166 octets de trop au maximum) | `mgmt/rrm.c` | nombre borne |
| haut | Meme demande, plusieurs mesures en mode table : un appel imbrique par mesure, pile du noyau epuisee | `mgmt/rrm.c` | mesure suivante par message : pile constante |
| haut | Block Ack Request pour un TID de 8 a 15, table de 8 | `nic/que_mgt.c` | TID refuse |
| moyen | Demande de changement de borne 802.11v : champs annonces mais absents, longueur negative | `mgmt/wnm.c` | champ absent ignore |
| moyen | Liste des bornes voisines tronquee ou trop courte : lecture hors de la trame | `mgmt/ais_fsm.c`, `mgmt/rrm.c` | tailles verifiees avant lecture |
| moyen | Paquet DHCP de moins de 248 octets, option coupee : lecture hors du paquet | `nic/que_mgt.c` | tailles verifiees |
| moyen | Mesure repetee : reprenait au dernier element et s'arretait | `mgmt/rrm.c` | reprise au premier element |
| moyen | Sous-elements vides (rapport de canaux, SSID) : longueur 0 - 1 = 255 | `mgmt/rrm.c` | element ignore |
| moyen | Point d'acces, SA Query (802.11w) : paquet jamais rendu quand la demande est refusee | `mgmt/rsn.c` | verifications avant l'allocation |
| moyen | Minuterie SA Query active apres le depart d'un client | `mgmt/cnm_mem.c` | arretee avec la fiche du client |
| moyen | Balise du point d'acces : donnees de `hostapd` copiees sans limite dans 600 octets | `mgmt/p2p_func.c`, `mgmt/bss.c` | en-tete verifie, fin coupee, element sans place non ajoute |
| bas | Manque de memoire, reponse MSCS courte, rapport de refus ecrit a la mauvaise adresse | `mgmt/rrm.c`, `mgmt/rsn.c`, `mgmt/assoc.c`, `mgmt/mscs.c` | verifies |

Essais sur PC : fonctions du pilote copiees telles quelles, trames fabriquees, AddressSanitizer. Avant : ecritures et
lectures hors limites ; apres : aucune, et meme resultat pour les trames normales. SA Query, minuterie, TID et cas de
manque de memoire : code relu, pas rejoue. Pas d'essai sur l'unite.

## Pas change, et pourquoi

- `CONFIG_JUMP_LABEL` : le noyau est compile avec clang 6 (comme le stock, pour les CRC des modules), qui ne gere pas
  `asm goto` : l'option ne changerait rien.
- `CONFIG_DYNAMIC_DEBUG` : les modules stock de `/vendor/lib/modules` (Wi-Fi, BT, GPS, FM) peuvent utiliser ses
  symboles (`__dynamic_pr_debug`) ; le couper risquerait de les empecher de se charger (`docs/STABLE.md`).
- `trace_printk()` dans des pilotes integres : MediaTek n'agrandit deja plus les tampons de trace pour eux
  (`kernel/trace/trace.c`, `trace_printk_init_buffers`) ; il ne reste que l'enregistrement des noms de taches.
- AUXADC : 5 mesures par lecture, voulu (moyenne Jancar sans extremes).
- `CONFIG_PANIC_ON_OOPS=y` : choix de MediaTek, garde.

## A verifier sur l'unite

1. Demarrage normal puis en marche arriere : camera de recul sans coupure, puis
   `adb shell 'dmesg | grep -i BackCarDrv'` : « wait arm2 interrupt done », « free arm2 reserved memory done », pas de
   « no ARM2 response ».
2. Mise en veille et reveil (contact coupe puis remis), deux fois : son, tactile, ecran, USB, carte SD ;
   `adb shell 'dmesg | grep -i "SLP\|standby pin\|suspend refused"'`.
3. Luminosite : glissement fluide ; ecran normal apres un reveil.
4. Wi-Fi, BT, GPS, FM (modules stock ou zip `librehu_connectivity`), donnees mobiles et partage de connexion.
   Correctifs Wi-Fi : modules de la meme CI (ceux du stock ne les ont pas) ou noyau `lto32` ; connexion a la box,
   telephone sur le point d'acces, Android Auto ou CarPlay sans fil.
5. KPTI : `adb shell 'dmesg | grep -i "page table isolation\|KASLR"'`.
