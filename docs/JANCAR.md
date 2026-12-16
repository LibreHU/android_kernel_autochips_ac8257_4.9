# Modifications Jancar reprises dans le noyau LibreHU

Jancar a envoye le 04/12/2026 une partie des sources de son noyau 4.9 (branche `autochips-gpl-jancar` de ce depot,
commit `1a901912b`, posee sur `autochips-gpl`). Ce document dit ce que chaque modification fait, ce que LibreHU en
a repris, ce qui a ete corrige au passage et comment le verifier sur l'unite.

Etat : tout est sur les branches de test **`test/st7123-tpd`** (noyau 4.9, CI verte) et
**`test/rc-4.19.325-jancar`** (noyau 4.19, meme contenu, voir `K49_K419.md`), **pas encore** dans `stable-4.9.337`,
`rc-4.19.325` ni dans l'OTA. Chaque point a ete compare au noyau stock de l'UJC201 (firmware 1.1.68) et au noyau stock `#72` :
la source Jancar est un peu plus ancienne que ces firmwares, le binaire stock fait foi en cas d'ecart.

| # | Domaine | Fichier(s) | Ce que ca fait |
|---|---|---|---|
| 1 | Veille | `base/power/spm/common/mtk_sleep.c` | GPIO de la carte a 0 et **GPIO150 = 0 vers la MCU** quand le SoC s'endort ; au reveil GPIO150 = 1 et les autres reprennent leur etat d'avant |
| 2 | Veille | `base/power/spm/ac8257/mtk_spm_suspend.c` | 5 alimentations du PMIC coupees pendant la veille |
| 3 | Veille | `i2c/busses/i2c-mtk.c`, `pinctrl/mediatek/pinctrl-mtk-common.c` | broches I2C en GPIO pendant la veille ; `gpio_get_mode` / `gpio_set_mode` |
| 4 | Carte SD | `mmc/host/mediatek/ComboA/ac8257/msdc_cust.c` | alimentations de la carte toujours allumees (sauf en veille) |
| 5 | Ecran | `video/common/pwm10/ddp_pwm.c` | PWM du retroeclairage desactive avant la coupure de ses horloges |
| 6 | Ecran | `leds/led-class.c`, `led-core.c`, `leds.h` | luminosite min / max reglable, gardee dans la MetaZone |
| 7 | Ecran | `video/ac8257/dispsys/ddp_dsi.c`, `lcm/lcm_driver_common/lcm_driver_common.c` | cas DSI `0x7A` / `0xC1` ; table LVDS vers le bon client I2C |
| 8 | Mesures | `auxadc/mtk_auxadc.c` | lectures AUXADC moyennees |
| 9 | Memoire | `staging/android/lowmemorykiller.c` | le tueur de memoire epargne des processus choisis |
| 10 | Touches | `include/uapi/linux/input-event-codes.h` | codes `KEY_JERRY_*` |
| 11 | Cameras | `imgsensor/.../tp2850_yuv/` | recepteur AHD **TP9951** ; TP2850 a l'adresse 0x8A ou 0x88 |
| 12 | Cameras | `imgsensor/src/ac8257/camera_hw/regulator/regulator.c` | surintensite des alimentations camera sans rapport AEE |
| 13 | Tactile | voir [TOUCH.md](TOUCH.md) | Sitronix ST7123, Himax HX83102J, ILITEK 3.0.7 (pas dans le zip Jancar : ajoutes par LibreHU) |
| 14 | Cameras | `imgsensor/.../tp2854_yuv/` | emplacement `tp2854_yuv` = recepteur AHD **TP2855** (4 voies), format des reglages Jancar |
| 15 | Tactile | `input/touchscreen/mediatek/mtk_tpd.c` | 5 correctifs de robustesse du chargeur des pilotes tactiles |
| 16 | Cameras | `misc/autochips/backcar/backcar.c` | marche arriere lue comme le stock ; broches absentes du DT ignorees |

Chemins relatifs a `drivers/misc/mediatek/` sauf `i2c/`, `pinctrl/`, `mmc/`, `leds/`, `staging/`, `input/`, `misc/autochips/` (sous `drivers/`)
et `include/`.

## 1. Veille : GPIO de la carte et signal vers la MCU
Quand le SoC entre vraiment en veille (fin de la suspension, `slp_suspend_ops_enter`), le noyau met a 0 les GPIO
45, 101, 10, 169, 151, 82, 83, 174, 163 a 167, 172, 0, 8, 9, 11 et 46 (alimentations et resets de peripheriques),
puis **GPIO150 = 0** : la MCU sait que le SoC dort. Au reveil (`slp_suspend_ops_finish`) : GPIO150 = 1, puis les
autres reprennent la direction et le niveau qu'elles avaient avant la veille (Jancar les mettait toutes a 1). Les broches sont les entrees `ac8227l_pin_<N>` du noeud DT `mediatek,ac8227l-gpio-ioctl` (le meme que
`/dev/gpios_ioctl`).

C'est la couche noyau du stock, sous la veille de LibreHU-service (`F1 n` a la MCU, mode avion, GPS) : elle ne
sert que quand le SoC dort (mode SLEEP). Piste n° 1 du bug « 2e mise en veille en echec ».

Corrige par rapport a Jancar :
- broches 10 et 45 listees deux fois chez Jancar ;
- broche 8 absente du DT de l'UJC201 (c'est la broche « power down » des cameras 1 et 2, tenue par le pilote
  camera) : Jancar provoquait un avertissement gpiolib avec trace a chaque veille et reveil ; elle est sautee
  tant qu'aucun DT ne la declare ;
- recherche DT et `gpio_request` faites une seule fois (Jancar : a chaque veille, noeud jamais relache), dans
  `slp_suspend_ops_begin` (contexte normal) et plus dans `slp_suspend_ops_enter` (interruptions coupees) ;
- au reveil, chaque broche reprend son etat d'avant la veille (entree, ou sortie a 0 ou a 1) : Jancar les remettait
  toutes a 1, ce qui rallumait aussi ce qui etait eteint ;
- une broche trouvee dans un mode de fonction (pas GPIO) retrouve ce mode au reveil ;
- plus de banniere `@@@@` dans le journal.

A noter : GPIO174 (reset du hub USB) passe a 0 pendant la veille puis reprend son niveau (1 en marche normale), comme
le stock : les appareils USB se reconnectent a chaque reveil.

## 2. Veille : 5 alimentations du PMIC
Pendant la veille, `spm_go_to_sleep` coupe `vmc` et `vmch` (carte SD), `vcamio`, `vcama` et `vcamd` (cameras /
recepteurs AHD), puis les rallume au reveil. Repris tel quel.

## 3. Veille : broches I2C
A la suspension (`mt_i2c_suspend_noirq`), les broches SCL / SDA de chaque bus passent en mode GPIO pour ne pas
alimenter les puces eteintes par les resistances de tirage ; au reveil elles reprennent leur mode I2C.
`gpio_get_mode` / `gpio_set_mode` (pinctrl) lisent et changent le mode d'une broche.

Corrige par rapport a Jancar : le mode de chaque broche est sauvegarde puis remis (Jancar remet toujours le mode 1) ;
rien n'est change si la suspension du bus echoue (Jancar laissait alors le bus en GPIO : I2C mort jusqu'au
redemarrage) ; un bus sans `scl-gpio-id` / `sda-gpio-id` est laisse tranquille ; plus de dump des registres a
chaque veille. Le code Jancar qui coupait les pull-up (`pu_cfg`, `pu_shift`) est en `#if 0` chez eux : pas repris.

## 4. Carte SD
`msdc_sd_power` ne commande plus les alimentations de la carte (VMCH pour la carte, VMC pour les entrees / sorties)
ni l'alerte de surintensite VMCH : elles restent allumees, et seule la veille (point 2) les coupe et les rallume.
C'est ce que fait le stock (la fonction n'y regle que les signaux de la carte). Avec le point 2, l'etat du pilote
SD et celui du PMIC restent d'accord.

## 5. PWM du retroeclairage
`ddp_pwm_power_off` desactive le PWM (`disp_pwm_set_enabled(NULL, id, 0)`) avant de couper ses horloges, comme le
stock. Effet de bord utile : le drapeau logiciel `g_pwm_en` repasse a 0 ; avant, il restait a 1 apres l'extinction
et le rallumage suivant pouvait sauter l'ecriture du registre d'activation (piste pour un ecran noir au reveil).

## 6. Luminosite min / max
Le niveau de luminosite demande par Android (1 a 255) est ramene lineairement entre un minimum et un maximum
materiel, pour le retroeclairage de l'ecran (`lcd-backlight`) seulement. Valeurs par defaut LibreHU : **max 255,
min 10** (Jancar : 202 et 0) ; le niveau 0 eteint toujours l'ecran. Les bornes choisies sur le firmware stock sont
gardees dans la MetaZone (`0x101D7` = `0x51525354` si reglees, `0x101D8` = max, `0x101D9` = min) et ont la
priorite.

Reglage (sens Jancar, en pourcentage, inverse) :

```bash
adb shell 'echo 96 > /sys/class/leds/lcd-backlight/max_brightness'
```

fixe le **minimum** a 255 - 96 x 255 / 100 = 11 ;

```bash
adb shell 'echo 0 > /sys/class/leds/lcd-backlight/min_brightness'
```

fixe le **maximum** a 255. Lire `min_brightness` donne le maximum en cours (comme Jancar). Lire `max_brightness`
donne la valeur standard (255) : Jancar y renvoyait le minimum, ce qui faussait la mise a l'echelle d'Android.

Corrige par rapport a Jancar : seulement `lcd-backlight` (Jancar : toutes les LED) ; 0 reste 0 (Jancar : ecran
jamais eteint si min > 0) ; `brightness` relit la valeur demandee ; bornes verifiees (min <= max <= 255) ; MetaZone
relue tant qu'elle n'est pas prete ; nouvelles bornes appliquees tout de suite.

## 7. DSI et LCM
- DSI : quand la table d'init d'une dalle envoie la commande `0x7A` avec le seul parametre `0xC1`, toutes les
  commandes suivantes sous `0xB0` partent en paquet generique au lieu de DCS (present dans le stock). Notre
  correctif `const` (panne au 2e allumage en 4.19) est garde.
- LCM : notre pilote (reconstruit depuis le stock) fait deja tout ce que fait la source Jancar (table MIPI et
  reglages lus dans la MetaZone, alimentation et reset `jac_rst`, coupure 80 ms apres l'extinction), en plus sur.
  Un ecart corrige : pour une dalle LVDS sans table MIPI, la table du pont part vers `lcm_id` 0, comme le stock ;
  le DT de l'UJC201 n'a qu'un client pont (`lcm_bridge_ic@2d`, `lcm_id = 0`).

## 8. AUXADC
Chaque lecture est la moyenne de 5 mesures sans la plus basse ni la plus haute. Sert aussi a l'identification de la
carte (`/sys/devices/virtual/mtk-adc-cali/mtk-adc-cali/jancar_board_id`, deja dans le noyau : 24 cartes du
firmware 1.1.68 ; le zip Jancar n'en a que 6). Corrige : types, valeurs inchangees si aucune mesure n'a reussi.

## 9. Tueur de memoire (lowmemorykiller)
Les processus dont le nom (les 15 derniers caracteres du nom du processus, regle d'Android 9) est dans la liste du
parametre `protect` ne sont jamais tues. Defaut : `librehu.service,jancar.services` (Jancar : `jancar.services` en
dur). Lire ou changer :

```bash
adb shell cat /sys/module/lowmemorykiller/parameters/protect
```

```bash
adb shell 'echo librehu.service > /sys/module/lowmemorykiller/parameters/protect'
```

Les processus epargnes ne sont journalises qu'avec `debug_level` 2.

## 10. Codes touches `KEY_JERRY_*`
`KEY_JERRY_POWER` 0x290, `HOME` 0x291, `BACK` 0x292, `VOLUME_UP` 0x293, `VOLUME_DOWN` 0x294, `MENU` 0x295,
`WAKEUP` 0x2a0. Definitions seules. Libres jusqu'a Linux 4.19 (4.9 et 4.19.325 verifies) : a partir de Linux 4.20 ce sont les
`KEY_MACRO*`, a ne pas reprendre au-dela.

## 11. Cameras : TP9951 et TP2850
- Le pilote TP2850 cherche la puce a l'adresse I2C 0x8A (Jancar) puis 0x88 (notre ancienne valeur) et reconnait le
  **TP9951** (identifiant `0x2860`) ; les deux sont annonces au HAL camera comme un TP2850, comme le stock.
- Le format AHD choisi dans les reglages du stock (MetaZone `0x10045`) est utilise s'il existe ; sinon le TP2850 le
  detecte. Le TP9951 ne sait pas le detecter : sans format dans la MetaZone il n'est pas initialise (comme Jancar).
  Les formats TVI sont acceptes pour le TP9951 (la source Jancar les refusait).
- Signal pret = registre `0x01` egal a `0x7a` (comme Jancar) ; luminosite, contraste et saturation transmis sans
  division par 2 (comme Jancar, pour le HAL du stock).

## 12. Cameras : surintensite des alimentations
Une surintensite sur `vcama`, `vcamd` ou `vcamio` tue le processus camera et ecrit une ligne dans le journal noyau,
sans rapport AEE (`aee_kernel_warning`), comme le stock. Corrige : le processus est cherche proprement (le code
d'origine plantait le noyau si le processus camera avait deja quitte) et la reference `struct pid` est rendue.
Les sequences d'alimentation des capteurs compiles (TP2850, TP2854 / TP2855, TP9963) etaient deja celles du stock.

## 13. Cameras : TP2855 dans l'emplacement TP2854
Dans la source Jancar et dans les noyaux stock de l'UJC201 (`#25`, `#72`), le fichier `tp2854_yuv_sensor.c` est en
fait un pilote **TP2855** (fonctions `TP2855_*`, identifiant `0x2855`) branche sur l'entree `tp2854_yuv` de la liste
des capteurs. Le HAL camera voit toujours `tp2854_yuv` ; c'est la puce a l'adresse I2C 0x88 qui doit repondre `0x2855`.
Notre noyau avait le pilote TP2854 d'origine d'Autochips (identifiant `0x2854`) : sur une unite equipee d'un TP2855,
cette camera ne marchait pas. Repris :
- sequences de registres de Jancar (720p25, 720p30, 1080p25, 1080p30, puis sortie MIPI 4 voies), identiques au binaire
  stock ;
- format lu dans la MetaZone `0x101e2` (reglages Jancar : 0 = 720p25, 1 = 1080p25, 2 = 720p30, 3 = 1080p30) ;
- MetaZone `0x1019d` mise a 0 quand un TP2855 repond (le pilote TP9963 la met a 1) ;
- etat du signal des 4 voies (registre `0x01` = `0x7a`), luminosite, contraste, saturation et teinte par voie.

Corrige : la taille 720p revient quand le format repasse de 1080p a 720p (le stock gardait 1080p jusqu'au
redemarrage) ; la lecture de la MetaZone est toujours compilee (Jancar la soumettait a une variable de son
environnement de build, sinon 720p30 force) ; fonctions `static`, lecture inutile du registre `0xf5` en 1080p retiree.
Sur une unite avec un TP9963, rien ne change : la puce 0x2855 ne repond pas
et le pilote TP9963 prend la main, comme avant.

Le pilote TP9963 a aussi ete compare a la source Jancar : memes sequences de registres et meme sortie MIPI ; notre
version (reconstruite depuis le binaire stock `#25`) correspond au stock, plus recent que la source. Rien a reprendre.

## 14. Tactile : chargeur des pilotes (`mtk_tpd`)
La file qui reveille le tactile a l'allumage de l'ecran est celle d'AutoChips, chez nous comme chez Jancar. Jancar a
ajoute 5 correctifs de robustesse, absents des noyaux stock `#25` et `#72` ; ils sont repris, et nos ajouts restent
(nouvel essai des pilotes quand aucun n'a repondu au demarrage, controleur garde eveille pour la touche power de la
facade) :
- `tpd_driver_remove` saute les entrees vides : l'entree 0 est vide sans pilote « generic » et `strcmp` sur son nom
  (NULL) plantait le noyau (appele seulement a la sortie d'un pilote, ou si l'ajout du pilote ILITEK echoue) ;
- `tpd_gpio_as_int` / `tpd_gpio_output` ne passent plus un etat pinctrl absent (lecture du DT ratee, pas d'etats de
  reset avec `tpd-use-ext-gpio`) a pinctrl ;
- `of_node_put` du noeud `mediatek,touch` (une reference perdue par pilote tactile au demarrage) ;
- echec de `tpd_get_gpio_info` journalise ; `tpd` remis a NULL apres sa liberation.

Corrige en plus par LibreHU :
- `tpd_driver_add` : un pilote deja present est cherche dans toute la liste (une entree liberee laissait entrer le
  meme pilote deux fois) et une liste pleine renvoie une erreur (avant : 0, pilote oublie sans message) ;
- notification d'ecran sans donnees ignoree (deja le cas pour la relance des pilotes) ;
- file `touch_resume` : si sa creation echoue, la file du systeme sert (avant : plantage au premier allumage) ;
- hauteur de l'ecran lue dans la mauvaise variable quand elle vient de `CONFIG_LCM_HEIGHT` (bug MediaTek ; pas
  compile pour l'UJC201, qui prend la taille de l'ecran) et plus de fuite memoire si cette lecture echoue ;
- pilote FocalTech V3 : apres une sonde ratee, le pointeur global et les donnees du client I2C ne pointent plus sur
  la memoire liberee.

FocalTech : on garde `focaltech_touch_v3`. Le dossier `focaltech_touch` du zip est la V2.0 d'AutoChips (2017) avec 4
correctifs ; le zip ne peut pas le compiler (son Kconfig n'a pas `TOUCHSCREEN_FTS`). Le stock a une V3.x plus recente
(« V3.4 20211214 ») : 92 de ses 111 fonctions `fts_*` sont dans notre V3.0, 66 dans la V2.0. Les 19 qui manquent :
mise a jour du firmware des FT8201AB et noeuds de reglage (stylet, taille du toucher, mode TA, controle des points).
Le toucher lui-meme n'en depend pas. Source de la V3.4 introuvable.

## 15. Cameras : marche arriere (`backcar`)
Le HAL `backcar` du vendor (celui du stock) demande l'etat de la marche arriere par `IOCTL_BC_DETECTGPIO`. Dans les
noyaux stock `#25` et `#72` comme dans la source Jancar, la reponse est : bit 0 = 1 quand la broche SDBC (GPIO2 dans le
dtbo de l'UJC201) est a 0, rien d'autre. Notre noyau ne passait pas par le cas Jancar (`BUILD_JAC_BSP` n'est pose que
pour le projet `ac8257_jac` ; le noyau de l'UJC201 est le projet `ac8257_demo`) et renvoyait 3 broches brutes (GPIO2,
GPIO1, GPIO4), donc la polarite inverse. Avec `CONFIG_JANCAR_SOLUTION`, la reponse est maintenant celle du stock ; les
autres cartes gardent le code d'AutoChips.

Corrige aussi (le stock a les memes defauts) :
- broches absentes du DT ignorees : `backcar_mcu_notify_gpio` est en commentaire dans le dtbo de l'UJC201 et chaque
  `IOCTL_BC_GPIOINIT` / `IOCTL_MCU_BC_START_*` provoquait des avertissements gpiolib « invalid GPIO -2 » avec pile
  d'appels (meme correctif que le noyau AC8227L) ; une broche SDBC absente donne « pas de marche arriere » ;
- chaque broche n'est demandee qu'une fois (un HAL relance ecrivait 4 erreurs `-EBUSY`) ;
- copie vers l'appli : `-EFAULT` en cas d'echec (avant : un nombre d'octets, pris pour un succes) ; plus de copie
  vers l'adresse 0 a chaque mise en veille (appel interne depuis `backcar_suspend`) ;
- memoire reservee de l'ARM2 : une lecture ratee du DT gardait les valeurs du noeud precedent (meme zone liberee
  deux fois) ; seules les zones lues sont liberees ; reference du noeud `atc-wchdi-disp` rendue.

Corrige ensuite (audit du noyau, `docs/AUDIT_K49.md`) : passage de la camera de recul rapide (ARM2) a Android
(`IOCTL_FSC_NOTIFY_APP_READY`) :
- file d'attente statique et reveil seulement par la reponse de l'ARM2 (`MSG_ARM2_RESPONSE`) : avant, n'importe quel
  message de l'ARM2 terminait l'attente (horloges coupees et memoire rendue pendant que l'ARM2 affichait encore), et
  une interruption tardive pouvait reveiller une file deja sortie de la pile ;
- delai maximal : 10 s pour l'appel du HAL (reponse normale en 50 a 100 ms), 1 s pendant la mise en veille (la veille
  est alors refusee au lieu de rester bloquee) ; sans reponse, rien n'est coupe ni libere et l'appel suivant attend la
  meme reponse sans renvoyer `APP_READY` ;
- plus de verrou d'eveil pris depuis `backcar_suspend` (il annulait cette mise en veille) ;
- les zones de l'ARM2 sont retirees du M4U avant d'etre rendues a Linux ;
- `Dualarm_Lock` pris interruptions coupees et attente du registre bornee a 50 ms (`dualarm/dual_hal.c`).

A tester sur l'unite : camera de recul en marche arriere, puis retour a l'image normale au point mort.

## Pas repris (a decider)
- overlay `UJC201_64.dts` (partition `dtbo`) : on garde celui de la partition stock.

## Verifier sur l'unite
Apres une mise en veille et un reveil (contact coupe puis remis, mode SLEEP) :

```bash
adb shell 'dmesg | grep -i "standby pin\|i2c\|PM: suspend"'
```

```bash
adb shell cat /sys/kernel/debug/gpio
```

Attendu : pas d'avertissement « invalid GPIO », I2C qui repond au reveil (son, tactile), ecran et retroeclairage
qui reviennent, carte SD lisible.
