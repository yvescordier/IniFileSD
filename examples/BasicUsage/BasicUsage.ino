/**
 * @file BasicUsage.ino
 * @brief Exemple complet d'utilisation de la bibliothèque IniFileSD (v2.3.2 - 18/12/2026).
 * @details Couvre :
 *  - IniTable : IniTable(), setComment(), getComment(), addItem(),
 *               getItem(const char[], char[]), getItem(const char[]),
 *               getItem(const String&), printTable(), getSize(),
 *               emptyTable(), ~IniTable()
 *  - IniFileSD : IniFileSD(), setIniTable(), setComment(),
 *                open(const char*, ...), open(const String&, ...), close(),
 *                readIni(const char[], uint8_t), readIni(const String&, uint8_t),
 *                readIni(const char[]), readIni(const String&), ~IniFileSD()
 *  - Utilitaires : trimRight(), trimLeft(), trim(), upper(), removeComment(),
 *                  parseStringChar(char[], ...), parseStringChar(const char*, ...),
 *                  split_in_place(), parseIP(), parseMac()
 *
 * Contenu à placer dans `/config.ini` à la racine de la carte SD :
 * @code{.ini}
 * # Fichier de configuration exemple pour IniFileSD v2.3.2 (18/12/2026)
 *   DEVICE_NAME = StationMeteo_01   # Commentaire en fin de ligne
 * ip_serveur = 192.168.1.50
 * mac_serveur = AA:BB:CC:DD:EE:FF
 * ports_actifs = 80,443,8080,,
 * tags = nord,salle1,capteur-a,extra
 * @endcode
 */

#include <Arduino.h>
#include <SD.h>
#include <IniFileSD.h>

// Broche CS (Chip Select) de la carte SD (à adapter selon votre carte : 4, 10, 5...)
constexpr uint8_t SD_CS_PIN = 10;

// Création de la table en mémoire et de l'objet lecteur IniFileSD
IniTable configTable;
IniFileSD iniReader;

// -----------------------------------------------------------------------------
// Démonstration des fonctions utilitaires de chaînes et d'analyse IP / MAC
// -----------------------------------------------------------------------------
void testerFonctionsUtilitaires() {
  Serial.println(F("=== Test des fonctions utilitaires ==="));

  // 1. trimLeft, trimRight, trim, upper, removeComment
  char texte[80] = "   \t  bonjour monde  # commentaire ignore \r\n  ";
  int longueurSansCom = removeComment(texte, '#');
  Serial.print(F("Apres removeComment (len="));
  Serial.print(longueurSansCom);
  Serial.print(F(") : ["));
  Serial.print(texte);
  Serial.println(F("]"));

  trimLeft(texte);
  Serial.print(F("Apres trimLeft : ["));
  Serial.print(texte);
  Serial.println(F("]"));

  trimRight(texte);
  Serial.print(F("Apres trimRight : ["));
  Serial.print(texte);
  Serial.println(F("]"));

  char mixte[40] = "  Cle_Test_01  ";
  trim(mixte);
  upper(mixte);
  Serial.print(F("Apres trim + upper : ["));
  Serial.print(mixte);
  Serial.println(F("]"));

  // 2. parseStringChar sur chaîne modifiable (char[])
  char paire[40] = "HOTE=10.0.0.1";
  char *avant = nullptr;
  char *apres = nullptr;
  if (parseStringChar(paire, '=', avant, apres)) {
    Serial.print(F("parseStringChar (char[]) -> avant='"));
    Serial.print(avant);
    Serial.print(F("', apres='"));
    Serial.print(apres);
    Serial.println(F("'"));
  }

  // 3. parseStringChar sur const char* avec tampon fourni par l'appelant
  const char *litt = "ZONE:EST";
  char tamponParse[24];
  char *gauche = nullptr;
  char *droite = nullptr;
  if (parseStringChar(litt, ':', tamponParse, sizeof(tamponParse), gauche, droite)) {
    Serial.print(F("parseStringChar (const char*) -> gauche='"));
    Serial.print(gauche);
    Serial.print(F("', droite='"));
    Serial.print(droite);
    Serial.println(F("'"));
  }

  // 4. split_in_place avec limit = 0 (supprime les chaînes vides finales)
  char liste0[40] = "a,b,,";
  char *jetons0[6];
  int nb0 = split_in_place(liste0, ',', jetons0, 6, 0);
  Serial.print(F("split_in_place (limit=0), nb="));
  Serial.print(nb0);
  Serial.print(F(" : "));
  for (int i = 0; i < nb0; i++) {
    Serial.print(F("["));
    Serial.print(jetons0[i]);
    Serial.print(F("] "));
  }
  Serial.println();

  // 5. split_in_place avec limit > 0 (au plus limit-1 coupes ; le reste dans le dernier jeton)
  char listePos[40] = "un,deux,trois,quatre";
  char *jetonsPos[4];
  int nbPos = split_in_place(listePos, ',', jetonsPos, 4, 2);
  Serial.print(F("split_in_place (limit=2), nb="));
  Serial.print(nbPos);
  Serial.print(F(" : "));
  for (int i = 0; i < nbPos; i++) {
    Serial.print(F("["));
    Serial.print(jetonsPos[i]);
    Serial.print(F("] "));
  }
  Serial.println();

  // 6. split_in_place avec limit < 0 (conserve toutes les chaînes vides, y compris finales)
  char listeNeg[40] = "x,,z,";
  char *jetonsNeg[6];
  int nbNeg = split_in_place(listeNeg, ',', jetonsNeg, 6, -1);
  Serial.print(F("split_in_place (limit=-1), nb="));
  Serial.print(nbNeg);
  Serial.print(F(" : "));
  for (int i = 0; i < nbNeg; i++) {
    Serial.print(F("["));
    Serial.print(jetonsNeg[i]);
    Serial.print(F("] "));
  }
  Serial.println();

  // 7. parseIP : décodage d'une chaîne IPv4 en 4 octets
  uint8_t ip[4] = {0};
  if (parseIP("192.168.10.25", ip)) {
    Serial.print(F("parseIP OK : "));
    Serial.print(ip[0]); Serial.print('.');
    Serial.print(ip[1]); Serial.print('.');
    Serial.print(ip[2]); Serial.print('.');
    Serial.println(ip[3]);
  } else {
    Serial.println(F("parseIP invalide"));
  }

  // 8. parseMac : décodage d'une chaîne MAC en 6 octets (sans séparateurs mixtes)
  uint8_t mac[6] = {0};
  if (parseMac("AA:BB:CC:DD:EE:FF", mac)) {
    Serial.print(F("parseMac OK : "));
    for (int i = 0; i < 6; i++) {
      if (i > 0) Serial.print(':');
      if (mac[i] < 0x10) Serial.print('0');
      Serial.print(mac[i], HEX);
    }
    Serial.println();
  } else {
    Serial.println(F("parseMac invalide"));
  }
}

// -----------------------------------------------------------------------------
// Démonstration de IniTable et IniFileSD
// -----------------------------------------------------------------------------
void testerIniFileEtTable() {
  Serial.println(F("\n=== Test de IniTable et IniFileSD ==="));

  // Associe la table à IniFileSD et configure le caractère de commentaire '#'
  iniReader.setIniTable(configTable);
  iniReader.setComment('#');
  Serial.print(F("Caractere commentaire actif : "));
  Serial.println(static_cast<char>(configTable.getComment()));

  // Ajout / mise à jour manuelle d'entrées dans IniTable (normalisation auto en majuscules)
  configTable.addItem("manuel_cle", "ValeurInitiale");
  configTable.addItem("MANUEL_CLE", "ValeurMiseAJour"); // Met à jour la clé existante

  // Lecture du fichier INI avec surcharge (const char[], uint8_t broche)
  const char *fichierChar = "/config.ini";
  if (iniReader.readIni(fichierChar, SD_CS_PIN)) {
    Serial.println(F("Lecture reussie via readIni(const char[], broche)"));
  } else {
    Serial.println(F("Echec lecture /config.ini (verifiez la carte SD et le fichier)"));
  }

  // Relecture via surcharge (const String&, uint8_t broche) — SD déjà prête
  String fichierStr = "/config.ini";
  iniReader.readIni(fichierStr, SD_CS_PIN);

  // Relecture via surcharges sans broche (SD supposée déjà initialisée)
  iniReader.readIni("/config.ini");
  iniReader.readIni(String("/config.ini"));

  // Affichage de la taille et du contenu complet de la table sur Serial
  Serial.print(F("Nombre d'elements dans configTable : "));
  Serial.println(configTable.getSize());
  configTable.printTable(Serial);

  // Récupération via getItem(const char key[], char item[]) (insensible à la casse)
  char valBuf[_sizeVal];
  if (configTable.getItem("device_name", valBuf)) {
    Serial.print(F("getItem(char[]) DEVICE_NAME : "));
    Serial.println(valBuf);
  }

  // Récupération via getItem(const char key[]) -> String
  String ipStr = configTable.getItem("IP_SERVEUR");
  Serial.print(F("getItem(const char[]) IP_SERVEUR : "));
  Serial.println(ipStr);

  uint8_t ipServeur[4];
  if (parseIP(ipStr.c_str(), ipServeur)) {
    Serial.print(F("IP serveur analysee : "));
    Serial.print(ipServeur[0]); Serial.print('.');
    Serial.print(ipServeur[1]); Serial.print('.');
    Serial.print(ipServeur[2]); Serial.print('.');
    Serial.println(ipServeur[3]);
  }

  // Accès direct bas niveau open() / close() sur IniFileSD (surcharges char* et String)
  if (iniReader.open("/config.ini", FILE_READ)) {
    Serial.println(F("Ouverture directe open(const char*) OK"));
    iniReader.close();
  }

  String cheminDirect = "/config.ini";
  if (iniReader.open(cheminDirect, FILE_READ)) {
    Serial.println(F("Ouverture directe open(const String&) OK"));
    iniReader.close();
  }

  // Désactivation temporaire des commentaires puis réactivation
  configTable.setComment(-1);
  Serial.print(F("Commentaires desactives, getComment() = "));
  Serial.println(configTable.getComment());
  iniReader.setComment('#');

  // Vidage complet de la table
  configTable.emptyTable();
  Serial.print(F("Apres emptyTable(), taille = "));
  Serial.println(configTable.getSize());
}

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    ; // Attente du port série (utile sur cartes USB natives)
  }

  testerFonctionsUtilitaires();
  testerIniFileEtTable();
}

void loop() {
  // Rien à répéter en boucle pour ce test unitaire
}