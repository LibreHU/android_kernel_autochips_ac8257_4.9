# Dalles tactiles de l'UJC201

Jancar monte plusieurs dalles selon les series ; son noyau stock embarque le pilote de chacune et garde celui qui
trouve une puce au demarrage. Inventaire fait sur le noyau stock (`4.9.117+ #25` / `#72` : chemins de sources,
symboles, chaines, `IKCONFIG`), l'overlay `dtbo` stock de l'unite et ses journaux.

## Comment le noyau choisit le pilote
- L'overlay stock (`UJC201_64`) declare la dalle sur le bus I2C 3 : `cap_touch@5d` (`mediatek,cap_touch`) pour le
  cadre tactile MediaTek (TPD), plus `ctp@01` (`goodix,gt928`, liaison TI) pour `goodix.c`. `tpd-resolution`
  720 x 1280, 5 points.
- Le cadre MediaTek (`mtk_tpd.c`) essaie les pilotes TPD **dans l'ordre d'edition de liens** et s'arrete au premier
  qui trouve une puce. Le GT928 est lie en premier, comme dans le stock : sur une unite a dalle GT911 les autres
  pilotes ne sont jamais essayes.
- `goodix.c` sonde d'abord `ctp@01` et abandonne (« Ti link support but noack »), comme dans le stock.

## Dalles connues et pilotes

| Puce (dalle) | Pilote du stock | Dans `LibreHU-main` | Source |
|---|---|---|---|
| **Goodix GT911** (ton unite : ID 911, firmware 1060, 1080 x 600 annonces) | `GT928` MediaTek TPD (`mtk-tpd`, RST GPIO 45, INT GPIO 29) ; `goodix.c` (`gt911`, `gt9110`, `gt912`, `gt927`, `gt9271`, `gt928`, `gt967`) | **oui** (paquet Autochips) ; inversion de X du paquet desactivee, absente du stock | paquet GPL Autochips |
| FocalTech **FT8201** (TDDI) | FocalTech V3.4 20211214 (`fts_ts`, `CONFIG_TOUCHSCREEN_FTS`) | oui : V3.0 20190102 configuree FT8201, `CONFIG_TOUCHSCREEN_FTS` | [MediaTek-Pie/kernel-4.9](https://github.com/MediaTek-Pie/kernel-4.9) `focaltech_hd_touch` |
| ILITEK TDDI (puce non nommee dans les chaines) | ILITEK V3 3.0.12.0.241001 (`ILITEK_TDDI`, `ILITEK_V3/ilitek_v3.c`) | oui : V3 3.0.3.0.200610, I2C | [CartelProject/MT6765-4.9](https://github.com/CartelProject/MT6765-4.9) `ili9881x` |
| Himax **HX83102D / E / J** (TDDI, zero-flash) | Himax 2.1.0.12 (`himax,hxcommon`, `Himax_tp`) | oui : 2.0.0.68, HX83102 A / B / D / **E** (pas **J**) | [gta7lite/android_kernel_samsung_mt6765](https://github.com/gta7lite/android_kernel_samsung_mt6765) `hxchipset_8789p1_8185p3` |
| Hynitron **CST340**, **CJT540** | `Hyn_device` (`mediatek,cap_touch_cst`, firmwares `HYN_CST3_1.bin`, `HYN_CST5_1.bin`) | oui : pilote Linux officiel `hynitron_cstxxx` (CST3xx) retroporte, aussi sur `mediatek,cap_touch_cst` | [torvalds/linux](https://github.com/torvalds/linux/blob/master/drivers/input/touchscreen/hynitron_cstxxx.c) |
| Synaptics TouchComm (TCM2) | `synaptics_tcm_i2c`, `CONFIG_TOUCHSCREEN_SYNA_TCM2` | **non** | seule source publique : celle de Samsung, liee au format de rapport des firmwares Samsung |
| Synaptics RMI4 (DSX) | `synaptics_dsx` (`synaptics_dsx_i2c.c`, `rmi_dev`, `fw_update`, `test_reporting`) | **non** | pilotes generiques Synaptics publics ([synaptics-dsx-v2.1](https://github.com/synaptics-touch/synaptics-dsx-v2.1)), mais pas la variante MediaTek du stock ni son noeud de device tree |
| Sitronix **ST7123** (TDDI) | `sitronix_ts_i2c` / `sitronix_ts_spi` (« MTK_TPD ») | **non** | aucune source publique de la variante MediaTek trouvee ; protocole publie (espp, MIT), voir « Pilotes manquants » |
| Jadard **JD9366T** (TDDI) | `jadard_tp` (`module_jd9366t_flash`) | **non** | aucune source publique trouvee |

TDDI : la meme puce pilote l'ecran et le tactile. Le cote ecran passe par `lcm_driver_common`, configure par la
metazone ; les ajouts Jancar de ce pilote (`jac_*`) manquent au paquet (voir `README_LIBREHU.md`).

## Calibration (`gt9xx_props`)
La dalle GT911 envoie ses coordonnees dans son propre repere (1080 x 600 annonces), pas celui de l'ecran
(1280 x 720). Le noyau stock les corrige avec une matrice que l'espace utilisateur ecrit dans
`/sys/devices/platform/touch/gt9xx_props` (texte `A B C D E F Div`, identite `1 0 0 0 1 0 1` au demarrage) :
`x' = (A·x + B·y + C) / Div`, `y' = (D·x + E·y + F) / Div`, appliquee aux coordonnees lues sur la puce avant de
les envoyer a Android. L'appli d'usine Jancar et LibreHU-service (au demarrage, depuis `pointercal.xml` ou sa
propre calibration) l'ecrivent avec `Div = 65536`.

Le paquet GPL n'a pas ce fichier : sans lui la calibration est perdue et le tactile semble « en portrait ».
`LibreHU-main` le recree dans `GT928/gt9xx_driver.c` (avec `CONFIG_JANCAR_SOLUTION`) : meme format, meme
message `ctp calibration: nr=…` dans `dmesg`, meme formule (lue dans `touch_event_handler` du stock) ; calcul en
64 bits et `Div = 0` refuse (`-EINVAL`). Verification : `cat /sys/devices/platform/touch/gt9xx_props` doit
afficher la matrice de LibreHU-service, pas `1 0 0 0 1 0 1`.

La matrice a appliquer depend de la dalle : l'espace utilisateur (ivi-services, LibreHU-service) la choisit dans
`/jancar/config/pointercal.xml` par l'identifiant de la dalle, les 19 premiers caracteres de `/proc/gt9xx_config`.
Le noyau stock y ecrit d'abord une ligne `VVVV_TTTT_XXXX_YYYY` (version de config, nombre de points, X max, Y max
lus dans la config de la puce, format `%04d_%04d_%04d_%04d` du stock), par exemple `0065_0005_1080_0600` ; le
paquet GPL commence directement par `==== GT9XX config init value====`. Sans cette ligne aucun noeud ne
correspond, rien n'est ecrit et la matrice reste l'identite (premier test sur l'unite : tactile hors cadre).
`LibreHU-main` ajoute la ligne (avec `CONFIG_JANCAR_SOLUTION`). Verification : `head -1 /proc/gt9xx_config`.

## Firmware des dalles
Aucun pilote ajoute n'ecrit dans la puce au demarrage :
- FocalTech : pas de firmware integre (`FTS_AUTO_UPGRADE_EN 0`) ; les modules de mise a jour qui demandent un
  « pramboot » (FT6216, FT7251, FT8006M/P/U, FT8607, FT8613S, FT8716, FT8719, FT8736, FT8739) sont retires, leurs
  fichiers ne sont pas dans les arbres publics ;
- ILITEK : le firmware d'une autre tablette present dans la source n'est pas repris, `BOOT_FW_UPDATE` reste coupe ;
- Himax zero-flash : la puce n'a pas de flash, le pilote charge son firmware **en RAM** a chaque demarrage depuis
  `/vendor/firmware/Himax_firmware.bin` (fichier de la ROM stock pour ces dalles) ; rien n'est ecrit dans la puce.

## Reconnaitre sa dalle
- `dmesg | grep -iE "GTP|FTS_TS|ILITEK|HXTP|HYN|Himax"` : le pilote qui a trouve la puce le dit.
- `getevent -p` : nom du peripherique (`mtk-tpd` pour les pilotes TPD).
- Sur le stock : `cat /proc/bus/input/devices`.

Non teste sur une unite a dalle autre que GT911 : ces pilotes sont la au cas ou, ils compilent en CI et ne
changent rien sur une unite a GT911.

## Moment ou le tactile apparait
`mtk_tpd.c` enregistre ses pilotes dans une file de travail retardee de `CONFIG_DELAY_QUEUE_TIME` secondes apres le
`late_initcall` : avec 5 (valeur de la defconfig), le peripherique `mtk-tpd` n'apparaissait que vers 6 s, apres le
demarrage d'un `/init` comme le menu de demarrage. Le noyau stock le cree vers 2,4 s (`input: mtk-tpd as
/devices/virtual/input/input2` a 2,45 s dans ses journaux) : la defconfig de `LibreHU-main` met 1 s.

## Aucune dalle trouvee au demarrage : nouvel essai

Un demarrage contact coupe trouve la dalle sans alimentation (30/11/2026 : l'unite est repartie juste apres un arret,
contact coupe ; la puce son n'etait pas alimentee non plus). Chaque pilote rate alors son sondage et le code stock
n'essaie plus jamais : pas de tactile jusqu'au prochain demarrage (`no touch driver is loaded!!`, pas de `mtk-tpd`).
Depuis le 01/12/2026, `mtk_tpd.c` essaie de nouveau les pilotes a chaque allumage de l'ecran (1 s apres, le temps que
l'alimentation de la dalle et le reset du controleur se posent) et a la demande, au plus 20 fois ; il enregistre alors
le peripherique `mtk-tpd`, qu'Android prend a chaud, sans redemarrage. Demande : ecrire n'importe quoi dans
`/sys/module/mtk_tpd/parameters/retry_probe` (root ; LibreHU-service le fait a la remise du contact). Le pilote GT9xx
retire son pilote I2C apres un sondage rate, il peut donc etre reessaye ; les autres gardent le leur et ne font
qu'ecrire une erreur au second essai. Le nom `mtk-tpd` est remis avant l'enregistrement (le pilote Himax le change en
`no-use_tpd` quand il est essaye). Journal : `no touch driver at boot: trying the drivers again (n/20)`, puis
`touch driver <nom> loaded on try n`.

## Ecran eteint : tactile actif, reset au rallumage

Le stock endort le Goodix a l'extinction de l'ecran (`mtk_tpd.c`, notification `FB_BLANK_POWERDOWN` ->
`gtp_enter_sleep`) et le reveille au rallumage, avec un reset (`GTP wakeup begin`, `GTP RESET`, `GTP wakeup sleep`).
Sur l'UJC201 (`CONFIG_JANCAR_SOLUTION`), il reste actif ecran eteint : la touche power du panneau (zone hors ecran,
lue par LibreHU-service) doit pouvoir rallumer l'unite verrouillee ; Android ignore les autres touchers tant qu'il
dort. Au rallumage, le Goodix ne repond plus sans le reset (essai du noyau r151, 13/11/2026 : tactile mort) : il passe
alors par un sommeil puis le reveil normal, qui le resette (`touch kept awake while the screen was off: reset`).
L'IRQ du tactile n'est pas une source de reveil. `mtk_tpd.sleep_on_blank=1` (ligne de commande, ou
`/sys/module/mtk_tpd/parameters/sleep_on_blank` a chaud) remet le sommeil du stock.

### GT928 et IRQ en attente

Sur les branches de test 4.9 et 4.19, le pilote GT928 (GT911 de l'UJC201) verifie
`tpd_halt` sous le verrou `i2c_access` avant de desactiver l'IRQ. Si un evenement
attend le verrou quand `tpd_suspend()` le prend, la mise en veille desactive deja
l'IRQ. Une seconde desactivation par le thread la laisserait masquee apres l'unique
`enable_irq()` de `tpd_resume()`. Le thread abandonne maintenant cet evenement
sans toucher a l'IRQ ni au bus I2C.

Correctif preventif inspire de la [PR AC8227L #15](https://github.com/LibreHU/android_kernel_autochips_AC8227L/pull/15).
Le test sur PC reproduit le desequilibre du compteur. Aucun cas confirme sur l'unite.
La rotation, `sleep_on_blank`, le reset et l'alimentation de la dalle restent inchanges.

Essai sur carte : comparer `grep mtk-tpd /proc/interrupts` et `getevent -lt` avant et
apres plusieurs verrouillages et reveils en touchant l'ecran pendant la transition.
Verifier la touche POWER de facade, puis refaire le controle apres une veille au contact.
A chaque reprise, les touchers doivent produire des evenements et faire avancer le compteur.

## Pilotes manquants : pistes (15/12/2026)

- **Noyau stock 2024** (`4.9.117+ #3`, 12/03/2024, unite 1024 x 600 d'un testeur, dalle Goodix) : il contient les
  pilotes Goodix, FocalTech, Hynitron (`cst3xx`) et **Jadard JD9366T** (150 fonctions, `module_jd9366t_*`,
  `jadard_mcu_*` ; detection en mode « backdoor », ID puce `0x9032`). Il n'a ni Synaptics, ni Sitronix, ni Himax, ni
  ILITEK : ceux-la ne sont que dans les noyaux stock plus recents (`#25`, `#72`).
- **Sources publiques trouvees** dans les noyaux Samsung MT6765 (GPL, Linux 4.19) :
  - Jadard : `drivers/input/touchscreen/mediatek/jdchipset` (version 01.01, puce JD9365T, ID `0x9383`, cadre TPD
    MediaTek) de [Tomkun-desu/android_kernel_samsung_a04e](https://github.com/Tomkun-desu/android_kernel_samsung_a04e) :
    132 des 150 fonctions du pilote stock y existent (nom de puce mis a part) ; il manque la partie propre a la
    JD9366T (18 fonctions, ~1 100 instructions : acces « backdoor » et DBIC, sommeil, bords, modes MP) et
    l'enregistrement TPD du stock ;
  - Himax HX83102**J** : `drivers/input/touchscreen/himax/himax_ic_hx83102j` (memes depots) ;
  - Synaptics TouchComm v2 : `drivers/input/touchscreen/synaptics_tcm2` de
    [Halk56855/android_kernel_samsung_a045](https://github.com/Halk56855/android_kernel_samsung_a045).
- Sitronix ST7123 : pas de pilote Linux public, mais le protocole est publie sous licence MIT par Espressif
  ([espp `st7123touch` 1.4.5](https://components.espressif.com/components/espp/st7123touch/versions/1.4.5/readme),
  [code](https://github.com/esp-cpp/espp/blob/main/components/st7123touch/include/st7123touch.hpp)). Verifie sur le
  stock `#72` (desassemblage de `sitronix_ts_i2c_probe`, `_i2c_read`, `_get_max_touches`, `_irq_handler`) : meme
  protocole, voir le tableau plus bas.
- **Mesure sur le noyau stock `#72`** (celui de `prebuilt/kernel` de la branche `twrp` du depot device) : fonctions du
  pilote stock retrouvees par leur nom dans la meilleure source publique (le contenu peut differer) :

  | Puce | Pilote stock | Source publique | Fonctions trouvees | Code restant |
  |---|---|---|---|---|
  | Himax HX83102D / E / J | 226 fonctions | Samsung A04e `himax/` (avec `himax_ic_hx83102j`) | 95 % | 1 % : enregistrement TPD |
  | Synaptics TCM2 | 88 | Samsung A045 `synaptics_tcm2` | 77 % | 8 % : `syna_cdev_*`, TPD, TouchComm |
  | Jadard JD9366T | 148 | Samsung A04e `jdchipset` (JD9365T) | 87 % | 13 %, dont 6 % de test d'usine |
  | FocalTech FT8201 (V3.4) | 116 | `focaltech_touch_v3` (V3.0) | 84 % | 10 % |
  | ILITEK V3 (3.0.12) | 196 | `ILITEK_V3` (3.0.3) | 70 % | 22 % |
  | Synaptics DSX | 237 | `synaptics-dsx-v2.1` | 24 % | 68 % |
  | Sitronix ST7123 | 247 | protocole espp (MIT) | 0 % | toucher : ~10 fonctions ; le reste (firmware, tests, gestes) n'est pas utile |
- **Sitronix ST7123, protocole** (espp + stock `#72`) :

  | Point | Valeur |
  |---|---|
  | Adresse I2C | `0x55` ; registres sur 16 bits, poids fort d'abord |
  | Identifiant | registre `0x00F4`, 1 octet (lu au sondage) |
  | Nombre de doigts | registre `0x0009`, 1 octet |
  | Interruption | lecture de `7 x doigts + 5` octets depuis `0x0010` : en-tete 4 octets, points de 7 octets (depuis `0x0014`), 1 octet de somme |
  | Point | `p0 & 0x80` = doigt pose ; x = `(p0 & 0x3F) << 8 \| p1` ; y = `(p2 & 0x3F) << 8 \| p3` |
  | En-tete, octet 0 | bit 7 = reset demande par la puce ; bit 3 = coordonnees presentes ; bits 4-6 = proximite |
  | Somme | depart `0x5A` ; pour chaque octet `s += b` puis octet bas tourne d'un bit a gauche ; en-tete puis points |
  | Reset (stock) | broche reset TPD a 0, 20 ms, a 1, 20 ms, puis INT en interruption (Espressif dit de ne pas toucher TP_RST : propre a sa carte) |
  | Rapport | protocole B (`ABS_MT_SLOT`, `ABS_MT_POSITION_X/Y`, `ABS_MT_TOUCH_MAJOR` = 1, `ABS_MT_PRESSURE` = 255) |

  Pilote LibreHU (ecrit depuis ce protocole, rien de copie) : `drivers/input/touchscreen/mediatek/sitronix_st7123`
  (`CONFIG_TOUCHSCREEN_MTK_SITRONIX_ST7123`), lie en dernier : il n'est essaye que si aucun autre pilote n'a trouve sa
  dalle, donc il ne change rien sur une unite Goodix. Toucher seulement (protocole B, jusqu'a 10 doigts, somme de
  controle si la puce l'annonce, reset demande par la puce, veille par le bit 1 du registre `0x0002`). Coordonnees
  mises a l'echelle de la resolution de la puce (registre `0x0005`) vers celle de l'ecran ; dalle montee autrement :
  `st7123_tpd.swap_xy=1`, `st7123_tpd.invert_x=1`, `st7123_tpd.invert_y=1` (ligne de commande, ou
  `/sys/module/st7123_tpd/parameters/` a chaud). Sans unite ST7123 connue : teste a la compilation seulement ; le
  journal du noyau dit `st7123 ... Sitronix ST7123 ready` quand la puce est trouvee.
- Calibration : rien a ajouter ; `pointercal*.xml` du stock ne concerne que les Goodix GT9xx (voir plus haut).
