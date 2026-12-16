# Noyau AC8257 LibreHU (branche `LibreHU-main`, base Autochips)

Documentation du noyau de travail de l'UJC201 (Jancar, Autochips AC8257) construit sur les **sources GPL
officielles d'Autochips** (branche `autochips-gpl`), auxquelles on rapporte les modifications utiles du noyau
reconstruit (branche `reverse-engineering`).

| Document | Contenu |
|---|---|
| [BUILD.md](BUILD.md) | compiler (CI, en local), particularites de l'arbre Autochips, tester sur l'unite |
| [STATUS.md](STATUS.md) | etat par fonction sur l'unite (rien n'est encore teste avec ce noyau) |
| [TUNING.md](TUNING.md) | frequences et tensions CPU / GPU (overclock, sous-tension), parametres |
| [TOUCH.md](TOUCH.md) | dalles tactiles : references, pilotes du stock et de LibreHU, sources |
| [VIDEO.md](VIDEO.md) | camera AHD (TP9963), CVBS IN, VIDEO OUT, ARM2 ; reconstruction du pilote TP9963 |
| [STABLE.md](STABLE.md) | mises a jour linux-stable 4.9.118 -> 4.9.337 par lots (branche `stable-4.9.337`, lots 1 a 6 en branches `legacy-4.9.*`) : methode, plan, bilan et decisions de chaque lot, tests |
| [JANCAR.md](JANCAR.md) | modifications du noyau Jancar (sources du 04/12/2026) reprises par LibreHU : veille, SD, ecran, luminosite, AUXADC, tueur de memoire, cameras ; corrections, verification sur l'unite |
| [AUDIT_K49.md](AUDIT_K49.md) | audit des pilotes du noyau 4.9 (16/12/2026) : correctifs, points non retenus, essais |
| [K49_K419.md](K49_K419.md) | alignement des patchs du noyau 4.9 et du 4.19 : porte dans chaque sens, non porte et pourquoi |
| [PORTING.md](PORTING.md) | modifications de `reverse-engineering` : deja natives chez Autochips, a verifier, a reprendre ; suivi |
| [../README.md](../README.md) | presentation, branches, roadmap |
| [../README_LIBREHU.md](../README_LIBREHU.md) | les trois branches, provenance du paquet Autochips et ce qui y manque |

## Les trois branches
| Branche | Role |
|---|---|
| `autochips-gpl` | paquet GPL Autochips tel que recu (SIXWIN / Jancar, 19/10/2026), jamais modifie |
| `reverse-engineering` | noyau reconstruit (base publique MediaTek MT6761 + reverse engineering) ; reference |
| `LibreHU-main` | `autochips-gpl` + nos modifications ; plus de travail ni de compilation depuis le 01/11/2026 (son dernier build reste dans l'OTA) |
| `stable-4.9.337` | **branche de travail** depuis le 01/11/2026, seule compilee par la CI : `LibreHU-main` + correctifs linux-stable jusqu'a 4.9.337 ; les lots 1 a 6 sont en `legacy-4.9.*` (non maintenus, hors OTA, plus recompiles, pour la bisection seulement) ([STABLE.md](STABLE.md)) |

Un nouvel envoi de Jancar (pilotes manquants) est ajoute tel quel sur `autochips-gpl`, puis
`git merge autochips-gpl` sur `LibreHU-main`.

## Ce qui manque encore aux sources Autochips
Pilotes et modifications Jancar (`CONFIG_JANCAR_SOLUTION`, `CONFIG_JANCAR_GPIOS`, pilote LCM `jac_*`,
`lowmemorykiller` `jancar.services`, telecommande `rc-jancar` (recreee depuis le stock)), overlay `UJC201_64`, capteur `tp9963` (reconstruit en attendant, [VIDEO.md](VIDEO.md)), tactiles
d'autres ecrans, modules hors arbre (`wmt_drv`, `bt_drv`, `gps_drv`, `fmradio_drv`, `wmt_chrdev_wifi`,
`wlan_drv_gen4m`, `met`, `fpsgo`) : redemandes a Jancar le 19/10/2026. Detail dans `README_LIBREHU.md` ;
analyse complete et sources de remplacement : `docs/ujc201/kernel_gpl.md` de `reverse-engineering`.

## Regles
- Rien n'est ecrit sous dm-verity et vbmeta n'est jamais desactive automatiquement ; si besoin, a la main :
  `fastboot --disable-verity flash vbmeta vbmeta.img`.
- Ne pas publier ses propres partitions `nvram`, `nvdata`, `proinfo`, `persist`, `metazone`.
- Tester d'abord depuis la partition recovery (voir [BUILD.md](BUILD.md)), jamais directement le boot.
