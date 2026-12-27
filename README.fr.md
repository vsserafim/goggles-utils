<div align="center">

<img src="docs/images/icon.png" width="96" alt="">

# Goggles Utils

[![Windows](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml) [![Android](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml) [![MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

[English](README.md) · [Português](README.pt-BR.md) · [Español](README.es.md) · **Français** · [Italiano](README.it.md) · [Polski](README.pl.md) · [Deutsch](README.de.md)

</div>

**Goggles Utils** est une application gratuite et open source qui relie les DJI Goggles 3 à votre PC avec le seul câble USB-C. Elle met l'écran de votre PC dans le casque, affiche et enregistre sur le PC ce que montre le casque et transforme les enregistrements du DVR analogique en belles vidéos. Elle fonctionne avec **Tinkerglass** et **Visor**, et le LiveView fonctionne aussi avec le firmware d'origine de DJI. Sur les **Goggles N3**, le VTX fonctionne aussi, avec Tinkerglass et [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), un mod du même auteur.

<p align="center"><img src="docs/images/vtx.png" width="820" alt="VTX"><br><sub>Le VTX sous Windows. Les images de cette page utilisent un casque simulé et un vol dessiné, avec l'application en anglais.</sub></p>

## Fonctions

### VTX : votre PC dans le casque

- **Que transmettre :** un écran entier ou la fenêtre d'un programme, avec un aperçu du rendu dans le casque.
- **Changement à la volée :** choisissez un autre écran ou une autre fenêtre sans couper la transmission.
- **Images par seconde :** 50, 60, 100 ou 120 ips, en 1080p. Sur les Goggles N3, 60 ou 120.
- **Débit :** de 10 à 50 Mb/s. L'application propose celui qui convient aux ips.
- **Pointeur de la souris :** visible dans le casque, ou non.
- **Barre des tâches :** si vous le voulez, elle se masque toute seule pendant l'envoi d'un écran entier.
- **Contenu de la fenêtre seulement :** sans la barre de titre ni les bordures.
- **Ips et débit dans le casque :** dans le coin de l'image, avec la taille et la couleur de votre choix.
- **Sans déformation :** un écran de n'importe quelle taille tient dans le casque sans être étiré.
- **Chiffres en direct :** avec Tinkerglass, les images arrivées dans le casque, les images perdues et le délai.
- **Performances maximales :** un profil d'alimentation de la carte NVIDIA, réservé à cette application, qui évite les saccades.
- **Destination :** sur les Goggles 3, Tinkerglass (PC Display) ou Visor (PC Sim). Sur les Goggles N3, Tinkerglass (PC Sim N3).

### LiveView : le casque sur votre PC

- **Image complète :** tout ce que montre le casque, avec l'OSD, en 1080p.
- **Plein écran :** avec F11 ou un double-clic.
- **Enregistrement :** en MP4, exactement ce que le casque a envoyé, sans recompression. Si la vidéo s'arrête et revient, l'enregistrement continue dans le même fichier.
- **Source :** Tinkerglass, sans rien à configurer, ou le firmware d'origine de DJI, par le réseau USB du casque.
- **Reconnexion automatique** si la vidéo s'arrête.

### DVR : les enregistrements analogiques en belle image

- **Trois images :** Améliorée, avec moins de bruit et plus de netteté ; Améliorée par IA, deux fois plus grande ; ou Originale de Visor.
- **NTSC et PAL :** vidéo de pleine hauteur, sans entrelacement, à 59,94 ou 50 ips.
- **Taille du fichier :** selon la qualité, jusqu'au sans perte, selon le débit ou selon une taille maximale, de 10 à 500 Mo.
- **Toute une liste d'un coup :** faites glisser les fichiers `VISR_…_UNPROCESSED.mp4` vers la fenêtre. Les originaux ne changent jamais.
- **Limite de puissance** de la carte graphique, pour que la conversion ne surcharge pas un onduleur ou une batterie portable.

### L'application

- **Tout ensemble :** le LiveView, le VTX et le DVR fonctionnent en même temps, dans une seule fenêtre.
- **Dans la zone de notification :** fenêtre fermée, la transmission et la conversion continuent.
- **7 langues :** français, anglais, portugais, espagnol, italien, polonais et allemand.
- **Ligne de commande,** pour les scripts.
- **Ni compte, ni publicité, ni télémétrie.**
- **Android, expérimental :** le LiveView et le VTX sur un téléphone ou une tablette, sans root. L'écran de l'appareil peut devenir noir et servir de pavé tactile. Voir le [guide Android](android/README.md), en anglais.

### Plus d'images

| LiveView | DVR |
|---|---|
| <img src="docs/images/liveview.jpg" alt="LiveView"> | <img src="docs/images/dvr.png" alt="DVR"> |

<p align="center"><img src="docs/images/android-home.png" width="220" alt="Android"> <img src="docs/images/android-vtx.png" width="220" alt="VTX, Android"></p>

## Versions testées

| Sur le casque | Version | Ce qui a été testé |
|---|---|---|
| Firmware DJI, Goggles 3 | 01.00.1600 | Celui que Tinkerglass prend en charge |
| **Tinkerglass** | 0.5.0-dev-965db8e0 | Tout ce qui figure dans les trois lignes suivantes, le 25 décembre 2026, sous Windows 10 |
| Screen Cast | 0.6.1 | LiveView en 1080p à 30 ips pendant près de 7 minutes, sans aucune image perdue |
| PC Display | 0.7.0 | VTX en 1080p à 100 ips : 7 744 images, aucune perdue, 3,6 ms entre l'envoi et l'écran |
| Les deux à la fois | – | Environ une minute, sans perte |
| Source DJI, sans qu'aucun mod intervienne | – | LiveView en 1080p à 30 ips |
| **Visor**, PC Sim | Numéro non relevé, test du 7 décembre 2026 | VTX à 100 ips, mais avec pcsim-vtx, l'application qui a précédé celle-ci. Goggles Utils lui-même n'a transmis qu'à un PC Sim simulé |
| **Visor**, DVR analogique | – | Deux enregistrements NTSC entiers convertis |
| **Goggles N3**, PC Sim N3 | 0.1.2, avec le firmware DJI 01.00.0900 | VTX en 1080p à 120 ips, les 26 et 27 décembre 2026 : 74 461 images en 10 minutes, et le casque n'a signalé aucune perte |

Le casque est celui de l'auteur. Sous Windows 11, tout a fonctionné avec un casque simulé. L'application Android a fonctionné avec Tinkerglass sur ce casque, depuis une tablette sous Android 17, mais rien n'a été mesuré. Si vous essayez quelque chose qui n'est pas ici, [dites-nous comment ça s'est passé](https://github.com/vsserafim/goggles-utils/issues). Le [guide Windows](windows/README.md#measured-results), en anglais, contient tous les chiffres.

## Vous utilisez Visor ?

Goggles Utils a d'abord été écrit pour le mod Visor, parce que c'était celui que j'utilisais. Je suis ensuite passé à Tinkerglass, et **je ne teste donc plus avec Visor**. Le VTX vers PC Sim et la conversion du DVR sont toujours là, et je ne compte pas les retirer, mais une nouvelle version de Visor peut les casser sans que je m'en aperçoive.

**Si vous utilisez Visor et voulez aider à garder Goggles Utils compatible avec ses prochaines versions, votre aide est la bienvenue.** Tester une nouvelle version et raconter ce qui s'est passé aide déjà beaucoup. Pour commencer, [ouvrez une issue](https://github.com/vsserafim/goggles-utils/issues) ou lisez [CONTRIBUTING.md](CONTRIBUTING.md), en anglais.

## Si vous avez une carte AMD ou Intel

VTX peut désormais les utiliser aussi, mais c'est **expérimental, et il faut des gens pour le tester**. Je n'ai pas de carte AMD ni Intel. Je n'ai pu tester ce même chemin qu'avec l'encodeur que le pilote NVIDIA offre à Windows, vers un casque simulé, et il y a fonctionné aussi bien que l'habituel. Sur une carte AMD ou Intel, et sur un vrai casque, personne ne l'a encore essayé.

**Si vous avez une de ces cartes, essayez VTX et [ouvrez une issue](https://github.com/vsserafim/goggles-utils/issues) pour dire comment ça s'est passé**, même si tout a fonctionné. Indiquez la carte, le pilote et le casque, le nombre d'images par seconde, et si l'image était fluide, avec les bonnes couleurs et sans retard. Dans **Diagnostic**, **Copier le journal** contient l'encodeur et ses temps : lisez-le avant de le publier, car les issues sont publiques. Testez au sol, jamais en vol.

Il n'y a rien à choisir : l'application voit de quelle carte il s'agit. LiveView fonctionne avec n'importe quelle carte, et le DVR aussi, sauf en qualité sans perte.

## Avant de l'utiliser

Goggles Utils est un projet indépendant et non officiel. Il n'est ni réalisé, ni approuvé, ni cautionné par DJI.

- **N'utilisez jamais le VTX en vol.** Il remplace l'image du vol dans le casque par votre écran. Il s'utilise au sol, avec
  un simulateur, par exemple.
- **Ne pilotez pas en regardant la fenêtre du LiveView.** Elle est faite pour les spectateurs et pour l'enregistrement, et
  elle peut prendre du retard, se figer ou se couper. L'écran du pilote, c'est le casque.
- Branchez le câble et préparez tout avant le décollage. Voler avec un casque ne remplace pas le contact visuel direct
  avec le drone : respectez les règles en vigueur là où vous volez.
- **Utilisez-le à vos risques et périls**, sur un casque qui vous appartient. Goggles Utils n'y installe rien.
  Tinkerglass et Visor, dont certaines fonctions ont besoin, le modifient, eux : cela peut annuler la garantie, et les
  [conditions de DJI](https://www.dji.com/terms) peuvent autoriser DJI à prendre des mesures contre votre compte. Le
  logiciel est fourni sans aucune garantie.

## Ce qu'il vous faut

Un câble USB-C qui transmet les données, et :

| Fonction | Sur le casque | Sur le PC |
|---|---|---|
| LiveView | [Tinkerglass](https://tinkerglass.org) avec son mod **Screen Cast**, ou rien de plus que le firmware d'origine de DJI | Windows 10 2004 ou plus récent, 64 bits |
| VTX | Tinkerglass avec son mod **PC Display**, ou Visor avec **PC Sim**. Sur les Goggles N3, Tinkerglass avec le mod **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** | Windows 10 2004 ou plus récent, 64 bits, et une carte NVIDIA comme carte graphique principale, avec le pilote 570 ou plus récent. Les cartes AMD et Intel sont [expérimentales](#si-vous-avez-une-carte-amd-ou-intel) |
| DVR | Rien : il travaille sur les fichiers de la carte mémoire | Windows 10 2004 ou plus récent, 64 bits. Les images améliorées utilisent la carte graphique |

Il faut Tinkerglass **0.5.0 ou plus récent**, avec Screen Cast 0.5.0 et PC Display 0.6.0 ou plus récents. Au 25 décembre 2026, son
site installe encore la 0.4.0, qui ne fonctionne pas avec Goggles Utils, et la 0.5.0 n'existe qu'en versions de développement,
comme celle de [dev.tinkerglass.org](https://dev.tinkerglass.org) et celle de sa
[ligne de commande](https://github.com/tinkerglass-org/tinkerglass#quick-start). Le LiveView de DJI et le VTX vers Visor n'ont pas
besoin de Tinkerglass.

Sur les **Goggles N3**, seul le VTX a été testé, depuis Windows, avec PC Sim N3 0.1.2. Le LiveView de DJI n'y fonctionne
pas : leur menu n'a pas l'option dont il a besoin.

L'application Android demande Android 10 ou plus récent, et fonctionne sans root.

## Installation sous Windows

1. Téléchargez `goggles-utils-<version>.exe` depuis la page
   [Releases](https://github.com/vsserafim/goggles-utils/releases) et ouvrez-le. Il ne demande pas les droits
   d'administrateur.
2. L'installateur n'a pas encore de signature numérique, donc Windows peut afficher « Windows a protégé votre ordinateur ».
   Vérifiez que le fichier vient bien de la page Releases et que son SHA-256 correspond à celui de `SHA256SUMS.txt`
   (`Get-FileHash <fichier>` dans PowerShell), puis choisissez **Informations complémentaires** et **Exécuter quand même**.
   Si le Contrôle intelligent des applications est activé, Windows 11 peut bloquer l'installateur, et il n'offre aucun moyen
   d'autoriser une application en particulier.

L'application s'ouvre dans la langue de Windows. La liste, dans le coin supérieur droit, permet d'en changer.

L'application Android est `goggles-utils-<version>.apk`, sur la même page. Le [guide Android](android/README.md#install), en
anglais, explique comment l'installer.

Ce logiciel utilise du code de [FFmpeg](https://ffmpeg.org), sous licence
[LGPLv2.1 ou ultérieure](windows/ffmpeg/COPYING.LGPLv2.1), sous la forme d'un programme séparé. Le code source de
FFmpeg accompagne chaque release.

## Premiers pas

**Avec Tinkerglass sur les Goggles 3**, branchez le casque et attendez qu'il ait fini de démarrer. Sous Windows, cliquez sur **Connecter** dans
le LiveView ou sur **Transmettre** dans le VTX. Sous Android, activez **OTG Wired Connection** sur le casque, dans Settings >
About, et ouvrez **LiveView** ou **VTX**. Screen Cast et PC Display s'ouvrent tout seuls, et il n'y a pas de réseau à
configurer.

**Avec les Goggles N3**, pour le VTX sous Windows :

1. Installez le mod [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), branchez le câble et attendez que le casque ait
   fini de démarrer.
2. Sur le casque, dans la ligne **tinkerglass** du menu, ouvrez **Mods > PC Sim N3 > Open**.
3. Dans le VTX, choisissez **Goggles N3: Tinkerglass (PC Sim)** comme destination. La première fois, cliquez sur
   **Configurer le réseau** et acceptez la demande de droits d'administrateur. Cliquez ensuite sur **Transmettre**. Le bouton
   Retour du casque ferme PC Sim N3.

**Sans Tinkerglass**, sur les Goggles 3 :

1. Branchez le câble et, sur le casque, activez **OTG Wired Connection**, dans Settings > About.
2. Sous Windows, la première fois, cliquez sur **Configurer le réseau** et acceptez la demande de droits d'administrateur.
3. Pour le LiveView, sur le casque, tirez le bouton 5D vers l'arrière et activez
   **Share Liveview to Mobile Device via Wi-Fi** : la vidéo passe par le câble, mais seulement si cette option est activée.
   Sans drone appairé, activez aussi **Camera View Recording**, dans Settings > Camera > Advanced Camera Settings. Ensuite,
   sous Windows, choisissez **DJI (réseau USB)** comme source et cliquez sur **Connecter**. Sous Android, ouvrez **LiveView**.
4. Pour le VTX, fermez VisorSim sur le PC et ouvrez **More > PC Sim** sur le casque. Ensuite, sous Windows, choisissez
   **Goggles 3: Visor (PC Sim)** comme destination et cliquez sur **Transmettre**. Sous Android, ouvrez **VTX** et réglez
   **Destination** sur **Visor (PC Sim)**.

**Pour le DVR**, faites glisser les fichiers de la carte mémoire dans la fenêtre et cliquez sur **Convertir**. Les originaux
ne sont pas modifiés.

Le reste est dans les guides (en anglais) : **[Windows](windows/README.md)** et **[Android](android/README.md)**.

## Confidentialité

Il n'y a ni compte, ni publicité, ni télémétrie, et le logiciel ne recherche pas de mises à jour. Goggles Utils ne communique
qu'avec le casque, en USB, sauf si vous saisissez une autre adresse pour des tests. Les enregistrements, les réglages et le
journal de diagnostic restent sur votre appareil tant que vous ne les partagez pas. Sous Android, le VPN est local et ne
transporte que le trafic entre l'application et le casque, et le service d'accessibilité du pavé tactile ne peut pas lire
l'écran.

## Contribuer

Les retours, les traductions et le code sont les bienvenus, en anglais ou en portugais : voir
[CONTRIBUTING.md](CONTRIBUTING.md). Les changements de chaque version sont dans [CHANGELOG.md](CHANGELOG.md), et pour
signaler un problème de sécurité, suivez [SECURITY.md](SECURITY.md).

| Dossier | Ce qu'il contient |
|---|---|
| `windows/` | L'application et la ligne de commande, en C++, avec le script de compilation, l'installateur et les traductions |
| `android/` | L'application, en Kotlin |
| `testing/` | Un casque simulé, pour tester sans le vrai, en Python et en Go, et un générateur d'enregistrements du DVR |
| `docs/` | Les images de ces pages |

Dans le code, les commentaires sont en anglais. Beaucoup de noms sont encore en portugais, la langue de l'auteur.

## D'où vient le projet

Au départ, le LiveView était une copie modifiée de [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview),
datant de l'époque où ce projet était sous licence MIT, et le VTX était une application séparée, pcsim-vtx, du même auteur
que Goggles Utils. La conversion du DVR est une réécriture en C++ de
[Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder), et les images Améliorée et Améliorée par IA ont été
ajoutées ici. Merci à leurs auteurs, au projet [Tinkerglass](https://github.com/tinkerglass-org), qui documente ses
protocoles, et à [third-eye](https://github.com/wllm-rbnt/third-eye).

## Licence

[MIT](LICENSE). Ce qui provient de tiers, avec les licences, est dans [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), qui
contient aussi des notes sur les brevets liés aux codecs.

Ce travail n'a été ni autorisé, ni sponsorisé, ni approuvé de quelque autre manière par DJI, et il n'est ni affilié à DJI,
à Visor, au projet Tinkerglass ou à NVIDIA, ni cautionné par eux. DJI et les noms des produits DJI sont des marques
commerciales de SZ DJI Technology Co., Ltd. NVIDIA est une marque commerciale et/ou une marque déposée de NVIDIA Corporation
aux États-Unis et dans d'autres pays. Tous les autres noms appartiennent à leurs propriétaires respectifs, et ne sont
utilisés que pour indiquer avec quoi ce logiciel fonctionne.
