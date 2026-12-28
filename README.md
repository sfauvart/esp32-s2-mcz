# ESP Home commande d'un poele à pellet MCZ

Ce projet permet de contrôler un poele à pellet MCZ à distance via ESP Home.
Dans mon cas il s'agit d'un modèle MCZ EGO 2.0 Air et est de base pilotable grâce à une télécommande 433Mhz propriétaire.

J'ai utilisé une carte esp32 S2 Mini ainsi qu'un émetteur 433 MHz FS1000A.
On les trouves très facilement sur le marché pour à peine quelques euros.

Le boitier est imprimé en 3D, j'ai pris celui déjà conçu par Les Frères Poulain pour un autre projet (Boitier pour détecteur de présence) : https://www.thingiverse.com/thing:6314326/files

C'est une adaptation d'un autre projet github https://github.com/KerberRF/APPLI_MCZ/

## Protocole de communication

Si vous voulez impérativement conserver votre télécommande actuelle, vous pouvez utiliser un raspberry pi et un récepteur 433Mhz.
Avec l'application piscope il est possible d'analyser les octets transmis par la télécommande et de récupérer l'identifiant.

Le protocole de communication entre le système à pellet MCZ (insert et poele) est basé sur un envoie de données sur 7 octets en mode half-duplex unidirectionelle.
D'une télécommande vers le système MCZ par lien RF 433 MHz codé en manchester.
L'intégrité des données (5 premiers octets) est vérifié par un CRC16 type CCITT 16 xmodem (2 derniers octets).

### Structure des Octets

|  | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Octet 1** | <---| <---| <--- | **ID Télécommande (MSB)** | ---> | ---> | ---> | ---> |
| **Octet 2** | <---| <---| <--- | **ID Télécommande** | ---> | ---> | ---> | ---> |
| **Octet 3** | <---| <---| <--- | **ID Télécommande (LSB)** | ---> | ---> | ---> | ---> |
| **Octet 4** | Vitesse Vent. 1 | Vitesse Vent. 1 | Vitesse Vent. 1 | Puiss. Chauffe | Puiss. Chauffe | Puiss. Chauffe | Modes | Modes |
| **Octet 5** | User | User | Vitesse Vent. 2 | Vitesse Vent. 2 | Vitesse Vent. 2 | RESV | RESV | RESV |
| **Octet 6** | <---| <---| <--- | **CRC MSB** | ---> | ---> | ---> | ---> |
| **Octet 7** | <---| <---| <--- | **CRC LSB** | ---> | ---> | ---> | ---> |

Chaque octet est encapsulé dans un mot de 12bits :

| bit de start  |   7   |   6   |   5   |   4   |   3   |   2   |   1   |   0   | bit début de trame | bit de parité | bit de stop |

Ce mot est ensuite envoyé par codage manchester en trame répétée 5 fois en RF433 au système MCZ.
Celui-ci interprète les valeurs des paramètres :

- Vitesse Ventilateur 1 => 0 à 5, 6 pour auto
- Vitesse Ventilateur 2 => 0 à 5, 6 pour auto, 7 si le ventilateur n'est pas présent
- Modes => 0 OFF | 1 ON | 2 AUTO | 3 ECO
- User => 0 à 3  par defaut = 2
- Puissance de Chauffe => 1 à 5

### Câblage électronique

- FS1000A **VCC** -> **5V** (Le FS1000A a plus de portée en 5V, le pin data accepte la logique 3.3V de l'ESP32 sans problème).
- FS1000A **GND** -> **GND**.
- FS1000A **DATA** -> **GPIO 15** (Ou le pin que vous avez choisi dans le YAML). J'ai choisi le 15 car il y a la petite led bleu qui clignote lorsqu'une transmission est envoyée.

![schema](photos/schema.png)

![s2 mini + fs1000A](photos/s2mini_1.jpg)

![boitier](photos/s2mini_2.jpg)

### Comment utiliser ce setup

Pour le build de l'image esphome et l'upload vers la carte, j'utilise podman (possible avec docker aussi).

Le plus simple est de cloner le projet sur votre ordinateur et de créer un fichier contenant vos secrets:

```shell
git clone https://github.com/sfauvart/esp32-s2-mcz
cp secrets.yaml.template secrets.yaml
```

Renseignez dans `secrets.yaml` vos accès WiFi, le mot de passe du point d'accès de secours, la clé de chiffrement de l'API (qui sécurise aussi les mises à jour OTA) l'identifiant de votre télécommande (`mcz_remote_id`), le code du garage (`garage_code`) et les identifiants de la page web (`web_username`, `web_password`).

La configuration demande ESPHome 2026.12 ou plus récent : pensez à mettre à jour l'image (`sudo podman pull ghcr.io/esphome/esphome`).

puis de lancer la commande suivante si c'est la toute première configuration (en USB en appuyant sur le bouton lors du branchement):

```shell
sudo podman run --rm -v "${PWD}":/config --group-add keep-groups --privileged --device=/dev/ttyACM0 -it ghcr.io/esphome/esphome run esp32-s2-mczcontrol.yaml
```

les commandes `journalctl` et `lsusb` permettent de voir les périphériques USB connectés (dans mon cas /dev/ttyACM0).

Au besoin, les prochains flash peuvent être fait en wifi :

```shell
sudo podman run --rm -v "${PWD}":/config -it ghcr.io/esphome/esphome run esp32-s2-mczcontrol.yaml --device 192.168.1.150
```

### Intégration dans Home Assistant

![home assistant](photos/homeassistant.png)

Le module expose :

- **MCZ Mode** (OFF / ON / AUTO / ECO), **MCZ Puissance** (1 à 5), **MCZ Ventilateur 1** et **MCZ Ventilateur 2** (0 à 5, Auto, Absent pour le 2) ;
- les boutons **MCZ Envoyer la commande**, **MCZ Allumer** et **MCZ Éteindre** (ils envoient les réglages courants avec le mode ON ou OFF) ;
- l'action `esphome.esp32_s2_mcz_bridge_send_rf_code` (paramètres `identifier`, `modes`, `user`, `power`, `fan1`, `fan2`) pour les automatisations ;
- le bouton **Garage Actionner**, le champ **Garage Code** et l'action `esphome.esp32_s2_mcz_bridge_send_garage_code` (paramètre `code`), voir ci-dessous ;
- des capteurs de diagnostic : mémoire libre, plus grand bloc libre, durée de boucle, uptime, signal WiFi et raison du dernier reset.

Les réglages sont conservés après un redémarrage. Ils ne sont envoyés au poêle que sur appui d'un bouton ou appel de l'action : un redémarrage du module n'envoie jamais de commande.

Il est alors possible de programmer les allumages et éxtinction du poêle depuis Home Assistant, et donc même depuis son téléphone.

Couplé avec une prise de courant intelligente avec surveillance de l'énergie (SONOFF S60ZBTPF par exemple) il est possible de savoir si le poele a bien reçu les instructions d'allumage ou d'extinction et permet d'avoir une solution de secours pour éteindre le feu en cas de problème.

## Télécommande de garage

Le même émetteur FS1000A peut envoyer le code d'une télécommande de garage 433 MHz à **code fixe** de 24 bits (EV1527 / rc-switch protocole 1). Les télécommandes à code tournant ne sont pas prises en charge.

- Le code s'écrit en hexadécimal, sur 6 chiffres (`123ABC` par exemple).
- `garage_code` dans `secrets.yaml` fournit la valeur initiale. Le champ **Garage Code** permet ensuite de la changer sans reflasher ; la valeur saisie est conservée et devient prioritaire sur `secrets.yaml`.
- Les durées (T = 365 µs) et le nombre de répétitions (12) se règlent dans le script `garage_send` du YAML.

La page web du module est protégée par mot de passe, car elle permet d'actionner le garage. Ne publiez jamais votre code.

## Fonctionnement du driver

Le composant `components/mcz_rf_driver` encode les trames (`mcz_protocol.cpp`, sans dépendance à ESPHome) et les confie au composant `remote_transmitter` d'ESPHome.
Le signal est généré par le périphérique RMT de l'ESP32 : le CPU, les interruptions et le WiFi restent disponibles pendant l'émission (environ 0,5 s par commande).

Les tests de l'encodage s'exécutent sur PC :

```shell
g++ -std=c++17 -Wall -Wextra -I components/mcz_rf_driver tests/test_protocol.cpp components/mcz_rf_driver/mcz_protocol.cpp -o /tmp/test_mcz && /tmp/test_mcz
```

## Migration depuis la première version

- Le framework passe d'Arduino à ESP-IDF : faites de préférence ce premier flash en USB.
- Les entités de réglage ont été renommées et le mode ainsi que les ventilateurs sont devenus des listes de choix : mettez à jour vos tableaux de bord Home Assistant. L'action `send_rf_code` est inchangée.
- Ajoutez `mcz_remote_id` dans votre `secrets.yaml`.
- Les mises à jour OTA sont désormais chiffrées avec la clé de l'API (`api_encryption_key`) : `ota_esphome_password` n'est plus utilisé. Un module qui tourne encore avec l'ancien firmware attend le mot de passe : flashez-le en USB pour cette migration.
