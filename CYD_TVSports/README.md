# TVSports · CYD flipboard v0.2

Trois comptes à rebours simultanés sur le CYD 2,8 pouces 320 × 240, avec un affichage rétro de type split-flap (panneaux à clapets).

```text
 TVSPORTS                       ● 12:45
                   JOURS      H      MIN
 DARTS             0 1       0 4     4 5
 PDC WM 13:30

 BIATHLON          0 6       1 2     0 8
 Sprint H Pokljuka

 NASCAR            5 3       0 7     0 4
 Daytona
 GitHub OK | MAJ il y a 0 min
```

*Exemple visuel fictif : les vrais nombres dépendent de l'heure courante et de tes JSON.*

## Nouveautés v0.2
- Deux chiffres pour chaque groupe : JJ / HH / MM, avec un espacement plus large.
- Pour un délai supérieur à 99 jours, les clapets affichent 99 / -- / -- et la ligne de description affiche le nombre total de jours.
- Voyant de connexion à côté de l'heure : rouge si le Wi-Fi est hors ligne (ou en mode démo, sans connexion), jaune pendant la tentative de connexion (20 secondes) ou en attente de l'heure/des données GitHub, vert quand Wi-Fi, NTP et GitHub sont prêts. Un voyant jaune peut aussi signaler une erreur de téléchargement malgré le Wi-Fi connecté.

## Installation avec VS Code + PlatformIO

1. Installer Visual Studio Code et l'extension **PlatformIO IDE**.
2. Télécharger le dépôt [Countdown](https://github.com/lefish06/Countdown) (Code → Download ZIP) ou faire `git pull` dans le clone existant.
3. Décompresser et ouvrir **le dossier CYD_TVSports** dans VS Code, pas la racine du dépôt.
4. Copier `include/secrets.example.h` sous le nom **`include/secrets.h`**. Renseigner localement le SSID du Wi-Fi 2,4 GHz et le mot de passe. Ce fichier est ignoré par Git. Ne jamais le publier.
5. Connecter le CYD à l'ordinateur par son câble USB-C de données.
6. Dans PlatformIO, sélectionner **cyd_st7789** (profil par défaut), puis **Build** et **Upload**. On peut aussi utiliser le terminal :

```sh
pio run -e cyd_st7789
pio run -e cyd_st7789 -t upload
pio device monitor -b 115200
```

Si le LCD ne fonctionne pas, essayer `cyd_ili9341`, car le connecteur USB-C ne garantit pas à lui seul le contrôleur LCD. Les profils correspondent au CYD 2,8 pouces ESP32-2432S028R ; pas au 3,5 pouces. Dans `include/settings.h`, `SCREEN_ROTATION` peut être réglé à 3 pour retourner l'écran, `SCREEN_INVERT` à true si les couleurs sont négatives et `SCREEN_RGB_ORDER` à true si rouge et bleu sont inversés.

## Démo sans réseau

Le profil `cyd_demo` utilise le ST7789 et des durées fictives accélérées 10×, afin de voir le clapet basculer au bout de quelques secondes :

```sh
pio run -e cyd_demo -t upload
```

Si ton écran fonctionne seulement avec ILI9341, remplace `-D CYD_ST7789=1` par `-D CYD_ST7789=0` dans le profil démo. Le bas de l'écran indique clairement « DEMO 10x ». Reflasher le profil normal pour revenir aux données réelles.

## Fonctionnement

- NTP synchronise l'ESP32 ; l'heure française tient compte de l'heure d'été/hiver.
- L'ESP32 télécharge les trois JSON publics via HTTPS (validation de certificat, sans jeton GitHub) dès que le Wi-Fi et NTP sont prêts. Actualisation toutes les 15 minutes ; après échec, nouvelle tentative toutes les minutes.
- La première épreuve future de chaque sport est sélectionnée, toutes les autres restent disponibles en RAM. Après l'heure de départ, le prochain événement prend sa place.
- Les minutes sont arrondies au supérieur ; dès qu'un chiffre change, seulement son clapet est animé. Aucun rafraîchissement intégral à chaque seconde. Le téléchargement est exécuté dans une tâche séparée.
- Une date connue sans heure affiche les jours calendaires et des tirets pour les heures et minutes. Pas de départ inventé. Quand le jour arrive, le compteur indique 000 jours et « HEURE TBC » tant que l'heure n'est pas renseignée. Les événements sans heure sur plusieurs jours restent visibles jusqu'à la fin annoncée.
- Une coupure Wi-Fi ne supprime pas le calendrier en RAM : le CYD continue à décompter si l'heure a été synchronisée. Après redémarrage hors ligne, il doit retrouver Internet. La v0.2 n'a pas encore de stockage flash des événements.
- Les horaires sont des heures de **départ de compétition**, et non nécessairement des heures exactes de début d'émission TV.

### Sources

- [Fléchettes](https://raw.githubusercontent.com/lefish06/Countdown/main/darts_tv_2027.json)
- [Biathlon](https://raw.githubusercontent.com/lefish06/Countdown/main/Biathlon)
- [NASCAR](https://raw.githubusercontent.com/lefish06/Countdown/main/nascar_tv_2027.json)

Les modifications de dates sur GitHub sont récupérées au prochain rafraîchissement. Les chemins NASCAR/fléchettes sont spécifiques à 2027 ; il faudra les adapter lors du changement de saison. Le maximum est de 128 événements par sport (les calendriers actuels sont plus petits). Les erreurs éventuelles sont indiquées à l'écran et dans le moniteur série.

### Assistance

- Écran noir : vérifier le câble et le profil LCD.
- « Configurer include/secrets.h » : créer le fichier privé puis reflasher.
- « Wi-Fi hors ligne » : vérifier SSID, mot de passe et réseau 2,4 GHz.
- « Attente NTP » : vérifier la connexion Internet et l'accès NTP.
- « GitHub: erreur » : consulter le moniteur série. Ne pas désactiver la validation TLS ; une rotation des autorités de certification peut nécessiter la mise à jour des racines publiques dans `include/root_cas.h`.
- Téléversement instable : réduire `upload_speed` à 115200.

### Vérifications

Le cœur du calcul est indépendant d'Arduino et peut être testé sur un ordinateur Linux/macOS :
```sh
g++ -std=c++11 test/test_countdown.cpp -o /tmp/cyd_test
/tmp/cyd_test
```
Tests : comparaison exacte des timestamps des trois fichiers actuels ; changement de jour américain → français ; changements d'heure, heures manquantes, événement passé et arrondi positif.

**Statut v0.2 :** tests unitaires locaux du cœur C++ effectués. Compilation ESP32 et fonctionnement du contrôleur, couleur, animation et réseau à valider sur ton matériel. Touch, son de clapet, stockage flash, OTA et gestion de luminosité nocturne sont prévus pour une version ultérieure.
