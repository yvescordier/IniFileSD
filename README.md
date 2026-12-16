# IniFileSD

[![Arduino Library](https://img.shields.io/badge/Arduino-Library-00979D.svg?logo=arduino)](https://www.arduino.cc/)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0)
[![Version](https://img.shields.io/badge/Version-2.3.0-green.svg)]()

Bibliothèque Arduino légère pour lire, analyser et stocker en mémoire des fichiers de configuration au format `.ini` (`CLE=VALEUR`) depuis une carte SD.

Conçue pour les microcontrôleurs à mémoire contrainte (AVR, STM32, ESP32, ESP8266, RP2040, SAMD, etc.), elle évite l'utilisation de `std::string` ou `std::vector` en s'appuyant sur des tampons bornés et une liste chaînée simple.

---

## Fonctionnalités

- **Lecture directe sur carte SD** via la bibliothèque standard `SD.h` avec gestion automatique de l'état d'initialisation (`SD.begin()`).
- **Insensibilité à la casse et aux espaces** : les clés sont automatiquement nettoyées (`trim`) et normalisées en majuscules.
- **Gestion configurable des commentaires** en fin de ligne (ex. `#` ou `;`).
- **Faible empreinte mémoire** : tailles des tampons configurables via macros (`_sizeIdent`, `_sizeVal`, `_sizeLine`).
- **Fonctions utilitaires C-string incluses** :
  - Nettoyage et mise en majuscules : `trimLeft()`, `trimRight()`, `trim()`, `upper()`, `removeComment()`
  - Découpage sans allocation : `parseStringChar()`, `split_in_place()`
  - Validation et décodage d'adresse IPv4 : `parseIP()`

---

## Installation

### 1. Depuis l'IDE Arduino (Gestionnaire de bibliothèques)
1. Ouvrez **Croquis** > **Inclure une bibliothèque** > **Gérer les bibliothèques...**
2. Recherchez **`IniFileSD`** (par *Yves Cordier*).
3. Cliquez sur **Installer**.

### 2. Installation manuelle (ZIP)
1. Téléchargez l'archive `.zip` du dépôt GitHub.
2. Dans l'IDE Arduino : **Croquis** > **Inclure une bibliothèque** > **Ajouter la bibliothèque .ZIP...**
3. Sélectionnez le fichier téléchargé.

---

## Exemple rapide

### Fichier `/config.ini` sur la carte SD
```ini
# Configuration de la station
DEVICE_NAME = StationMeteo_01   # Commentaire ignoré
ip_serveur = 192.168.1.50
ports_actifs = 80,443,8080
```

### Sketch Arduino
```cpp
#include <Arduino.h>
#include <SD.h>
#include <IniFileSD.h>

constexpr uint8_t SD_CS_PIN = 10;

IniTable config;
IniFileSD ini;

void setup() {
  Serial.begin(115200);

  // Associer la table et définir le caractère de commentaire
  ini.setIniTable(config);
  ini.setComment('#');

  // Initialiser la carte SD et charger /config.ini
  if (ini.readIni("/config.ini", SD_CS_PIN)) {
    Serial.println(F("Configuration chargée :"));
    config.printTable(Serial);

    // Lecture insensible à la casse
    String nom = config.getItem("device_name");
    String ipStr = config.getItem("IP_SERVEUR");

    uint8_t ip[4];
    if (parseIP(ipStr.c_str(), ip)) {
      Serial.print(F("Octet 1 de l'IP : "));
      Serial.println(ip[0]); // 192
    }
  } else {
    Serial.println(F("Erreur de lecture de /config.ini"));
  }
}

void loop() {}
```

---

## Configuration mémoire (Optionnel)

Avant d'inclure `<IniFileSD.h>`, vous pouvez redéfinir les tailles maximales des tampons (en octets, caractère nul `'\0'` inclus) :

```cpp
#define _sizeIdent 24  // Défaut : 20 caractères max pour une clé
#define _sizeVal   64  // Défaut : 40 caractères max pour une valeur
#define _sizeLine  120 // Défaut : 80 caractères max par ligne lue
#include <IniFile.h>
```

---

## Limites connues

- Les entêtes de sections `[section]` ne sont pas interprétés (les lignes sans `=` sont ignorées).
- Si une même clé apparaît plusieurs fois, la dernière valeur rencontrée écrase la précédente.

---

## Documentation API (Doxygen)

Le code source (`src/IniFile.h` et `src/IniFile.cpp`) est intégralement documenté au format **Doxygen**. 

---

## Licence

Ce projet est distribué sous licence **GNU General Public License v3.0** (`GPL-3.0-or-later`). Voir le fichier [LICENSE](LICENSE) pour plus de détails.
