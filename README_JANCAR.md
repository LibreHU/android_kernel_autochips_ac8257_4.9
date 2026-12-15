# Noyau AC8257 : paquet GPL AutoChips + couche Jancar (branche `autochips-gpl-jancar`)

Cette branche est une copie de `autochips-gpl` (paquet GPL AutoChips AC8257, Linux 4.9.117, tel que reçu de SIXWIN le
19/10/2026), plus **un seul commit** : les fichiers du noyau envoyés par Jancar le 15/12/2026, copiés par-dessus sans
autre modification. `autochips-gpl` reste intacte (paquet AutoChips seul, aucun fichier Jancar).

## Provenance

- Archive reçue de Jancar (UJC201) en réponse à la demande de sources GPL : `8257kernel2.zip`, 991 137 octets,
  SHA-256 `19c3f68e7747ee30eb0d71d2bea61d0c5257460d3f20ba90e6903c594a697834`, fichiers datés du 04/12/2026.
- 190 entrées, dont 101 fichiers, sous `8257-kernel/` : ce dossier correspond à la racine de cette branche.
- Ce n'est pas un noyau complet : c'est la **couche Jancar** (fichiers que Jancar a ajoutés ou modifiés, plus les
  autres fichiers des dossiers qu'ils ont touchés).

## Ce que la couche change par rapport à `autochips-gpl`

- **16 fichiers ajoutés** : `drivers/misc/jancar/` (Kconfig, Makefile, `gpios/` : périphérique `/dev/gpios_ioctl`),
  `drivers/media/rc/keymaps/rc-jancar.c`, `drivers/misc/mediatek/auxadc/jancar_boardid.h`,
  `arch/arm64/boot/dts/mediatek/UJC201_64.dts`, `arch/arm64/configs/UJC201_64{,_debug}_defconfig`, capteurs AHD
  `tp9963_yuv/` (3 fichiers), `tp2850_yuv/TP9951_yuv_sensor.c`, `tp2854_yuv/` (`tp9963_yuv_sensor.c`,
  `tp2855_yuv_sensor.h`, `tp9963_yuv_sensor .h`).
- **50 fichiers modifiés**, entre autres :
  - veille : `base/power/spm/common/mtk_sleep.c` (GPIO mises à 0 et GPIO150 vers la MCU),
    `base/power/spm/ac8257/mtk_spm_suspend.c` (5 LDO du PMIC coupés) ;
  - I2C et broches : `drivers/i2c/busses/i2c-mtk.{c,h}`, `drivers/pinctrl/mediatek/pinctrl-mtk-common.c`
    (`gpio_get_mode` / `gpio_set_mode`) ;
  - écran : `lcm/lcm_driver_common/`, `video/ac8257/dispsys/ddp_dsi.c`, `video/common/pwm10/ddp_pwm.c` ;
  - LED et luminosité : `drivers/leds/` (5 fichiers), `leds/ac8257/mtk_leds.c` ;
  - caméras : `imgsensor/` (TP2850, TP2854, liste des capteurs, alimentation), `autochips/backcar/backcar.c` ;
  - tactile : `mtk_tpd.c`, `GT928/gt9xx_driver.c`, `focaltech_touch/focaltech_core.c` ;
  - divers : `autochips/metazone/metazone_drv.c`, `auxadc/mtk_auxadc.c`, `usb20/ac8257/carplay.c`,
    `msdc_cust.c`, `lowmemorykiller.c`, `fs/proc/meminfo.c`, `rc-map.h`, `input-event-codes.h`, Makefiles du son,
    `ac8257.dts`, `ac8257_demo.dts`, `ac8257_demo{,_debug}_defconfig`, `drivers/misc/{Kconfig,Makefile}`.
- **35 fichiers identiques** au paquet (dossiers GT928, FocalTech, CLI, `usb20/ac8257/Makefile`) : sans effet dans
  le commit.

## Fichiers reçus verrouillés

19 des 101 fichiers sont arrivés chiffrés par E-SafeNet, l'outil anti-fuite des postes de travail de Jancar (en-tête
`62 14 23 65 … E-SafeNet … LOCK`). Ils sont ici en clair, rendus avec le format décrit par une étude publique
(Laan et Van Bockhaven, OS3 Amsterdam, 2014 : https://github.com/c3c/E-Safenet). Contrôles : taille identique au
fichier reçu, texte valide sans octet parasite, un fichier identique à une copie déchiffrée par une autre voie.

Fichiers concernés : `fs/proc/meminfo.c`, `msdc_cust.c`, `leds/ac8257/mtk_leds.c`, les 6 fichiers TP de
`tp9963_yuv/` et `tp2854_yuv/`, `usb20/ac8257/carplay.c`, `ddp_dsi.c`, `ddp_pwm.c`, `lcm_driver_common.c`,
`pinctrl-mtk-common.c`, `drivers/soc/cli/cli.{c,h}`, `lowmemorykiller.c`, `include/media/rc-map.h`,
`include/uapi/linux/input-event-codes.h`.

## Particularités, tels que reçus

- `drivers/misc/mediatek/imgsensor/src/common/v1/tp2854_yuv/tp9963_yuv_sensor .h` : espace dans le nom.
- `drivers/misc/mediatek/auxadc/jancar_boardid.h` : dans le commentaire d'en-tête, chaque « h » est remplacé par
  « A » (« CopyrigAt ») ; le code est intact.
- `fs/proc/meminfo.c` : MemTotal remplacé par une valeur lue dans la MetaZone (octet `0x101E3`), sinon arrondi au
  Gio supérieur. LibreHU ne reprend pas ce changement.
- L'archive est plus ancienne que le noyau du firmware Jancar `4.9.117+ #72` : le calibrage tactile GT928
  (`gt9xx_props`) de ce firmware n'y est pas.

## Utilisation

- Branche de référence, à ne pas modifier : elle montre les sources telles que fournies (AutoChips + Jancar).
- Pas compilée telle quelle.
- Le noyau LibreHU est sur `stable-4.9.337` (ROM 16.0) et `rc-4.19.325` (ROM 17.1) ; les morceaux utiles de cette
  couche y sont portés à part, commit par commit.
