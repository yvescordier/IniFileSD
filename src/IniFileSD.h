/**
 * @file IniFileSD.h
 * @brief Lecture, analyse et stockage en mémoire de paires clé/valeur issues d'un fichier INI sur carte SD.
 * @details Fournit :
 *          - La classe `IniTable` : liste chaînée simplement liée en mémoire, sans allocation dynamique
 *            excessive hors nœuds de table.
 *          - La classe `IniFile` : lecture ligne par ligne sur carte SD via `SD.h`.
 *          - Des fonctions utilitaires légères opérant sur des chaînes C terminées par `'\0'`.
 *
 * @author Yves Cordier (Altituduino)
 * @version 2.3.2
 * @date 2026-12-18
 * @copyright Copyright (c) 2026 Yves Cordier - Altituduino.com
 * @license GPL-3.0-or-later
 *
 * @warning Les noms de clés sont normalisés en majuscules lors de l'insertion via `readIni()`
 *          et lors des recherches via `getItem()`.
 * @note Les sections `[nom_section]` ne sont pas gérées : chaque ligne contenant `'='` est traitée
 *       comme une paire `CLE=VALEUR` globale.
 */

#ifndef INIFILESD_H
#define INIFILESD_H

#include <Arduino.h>  /**< Types et fonctions de base Arduino (`boolean`, `String`, `Stream`, `delay`, etc.) */
#include <SD.h>       /**< Accès à la carte SD et type `File` */
#include <stddef.h>   /**< Définition de `size_t` */
#include <stdint.h>   /**< Types entiers à largeur fixe (`uint8_t`, etc.) */

/**
 * @defgroup IniConfig Constantes de dimensionnement mémoire
 * @brief Tailles maximales des tampons internes (peuvent être redéfinies avant `#include <IniFileSD.h>`).
 * @{
 */

/**
 * @def _sizeIdent
 * @brief Longueur maximale d'un nom de clé (incluant le caractère nul final `'\0'`).
 */
#ifndef _sizeIdent
#define _sizeIdent 20
#endif

/**
 * @def _sizeVal
 * @brief Longueur maximale d'une valeur associée à une clé (incluant le caractère nul final `'\0'`).
 */
#ifndef _sizeVal
#define _sizeVal 40
#endif

/**
 * @def _sizeLine
 * @brief Longueur maximale d'une ligne lue dans le fichier `.ini` (incluant le caractère nul final `'\0'`).
 */
#ifndef _sizeLine
#define _sizeLine 80
#endif

/** @} */ // fin de IniConfig

/**
 * @struct tableElem
 * @brief Nœud d'une liste chaînée représentant une entrée clé/valeur dans `IniTable`.
 * @details Alloué dynamiquement via `new` lors d'un ajout et libéré via `delete` dans
 *          `IniTable::emptyTable()` et `IniTable::~IniTable()`.
 */
struct tableElem {
	char ident[_sizeIdent]; /**< Nom de la clé, normalisé en majuscules et terminé par `'\0'` */
	char val[_sizeVal];     /**< Valeur associée à la clé, terminée par `'\0'` */
	tableElem *next;        /**< Pointeur vers l'élément suivant de la liste, ou `nullptr` en fin de liste */
};

/**
 * @class IniTable
 * @brief Stockage en mémoire des paires clé/valeur sous forme de liste chaînée simplement liée.
 * @details Permet d'ajouter ou mettre à jour des entrées, de rechercher des valeurs de manière
 *          insensible à la casse, de configurer un caractère de commentaire et d'afficher le contenu
 *          sur un flux `Stream` (ex. `Serial`).
 * @note La classe n'effectue pas de tri et conserve l'ordre d'insertion des nouvelles clés.
 */
class IniTable {
public:
	/**
	 * @brief Construit une table INI vide sans caractère de commentaire actif.
	 */
	IniTable();

	/**
	 * @brief Détruit la table et libère tous les éléments de la liste chaînée.
	 */
	~IniTable();

	/**
	 * @brief Supprime tous les éléments de la liste chaînée et réinitialise la tête à `nullptr`.
	 * @note Maintenance : à appeler avant de recharger un fichier INI dans une table déjà remplie
	 *       si l'on souhaite purger les anciennes clés (sinon `addItem()` met à jour les clés existantes
	 *       et conserve les autres).
	 */
	void emptyTable();

	/**
	 * @brief Retourne le nombre d'entrées actuellement présentes dans la table.
	 * @return Nombre d'éléments (`>= 0`) dans la liste chaînée.
	 */
	int getSize() const;

	/**
	 * @brief Définit le caractère déclenchant un commentaire en ligne lors de l'analyse.
	 * @param[in] c Code ASCII du caractère de commentaire (ex. `'#'` ou `';'`), ou valeur `< 0`
	 *              pour désactiver la suppression des commentaires.
	 */
	void setComment(int c);

	/**
	 * @brief Retourne le caractère de commentaire actuellement configuré.
	 * @return Code ASCII du caractère de commentaire, ou une valeur négative si désactivé.
	 */
	int getComment() const;

	/**
	 * @brief Ajoute une nouvelle paire clé/valeur ou met à jour la valeur d'une clé existante.
	 * @details Normalise automatiquement la clé en majuscules et supprime ses espaces périphériques
	 *          avant recherche ou insertion, garantissant la cohérence avec `getItem()`.
	 *          Si la clé existe déjà, sa valeur `val` est mise à jour sur place (tronquée à `_sizeVal - 1`).
	 *          Sinon, un nouveau nœud est inséré en fin de liste.
	 * @param[in] key  Nom de clé (non nul et non vide après nettoyage).
	 * @param[in] item Valeur associée à la clé (non nulle ; peut être vide `""`).
	 * @return `true` si l'ajout ou la mise à jour a réussi, `false` en cas de paramètre invalide
	 *         ou d'échec d'allocation mémoire (`new` retournant `nullptr`).
	 */
	boolean addItem(const char key[], const char item[]);

	/**
	 * @brief Recherche une clé (insensible à la casse) et copie sa valeur dans un tampon fourni.
	 * @param[in]  key  Nom de la clé recherchée (espaces périphériques et casse ignorés).
	 * @param[out] item Tampon de destination d'au moins `_sizeVal` octets (initialisé à `""`
	 *                  au début de l'appel).
	 * @return `true` si la clé est trouvée et que sa valeur associée n'est pas vide,
	 *         `false` si la clé est absente, invalide ou si sa valeur est vide.
	 * @warning Maintenance : le code appelant doit garantir que `item` peut recevoir au moins
	 *          `_sizeVal` caractères (`'\0'` inclus).
	 */
	boolean getItem(const char key[], char item[]) const;

	/**
	 * @brief Recherche une clé et retourne sa valeur sous forme d'objet `String` Arduino.
	 * @param[in] key Nom de la clé recherchée (insensible à la casse).
	 * @return La valeur associée si trouvée et non vide, ou une chaîne `String("")` sinon.
	 */
	String getItem(const char key[]) const;

	/**
	 * @brief Surcharge de `getItem(const char[])` acceptant un objet `String`.
	 * @param[in] key Nom de la clé recherchée (insensible à la casse).
	 * @return La valeur associée si trouvée et non vide, ou une chaîne `String("")` sinon.
	 */
	String getItem(const String &key) const;

	/**
	 * @brief Affiche toutes les paires `CLE=VALEUR` de la table sur un flux de sortie.
	 * @param[in,out] Ser Flux de sortie (`Stream`, par exemple `Serial`).
	 * @note Maintenance : les entrées dont la valeur est vide ne sont pas affichées.
	 */
	void printTable(Stream &Ser) const;

private:
	int carComment;      /**< Caractère de commentaire en ligne (`< 0` pour désactiver) */
	tableElem *contents; /**< Pointeur vers le premier élément de la liste chaînée (`nullptr` si vide) */
};

/**
 * @class IniFile
 * @brief Gère l'ouverture, la lecture ligne par ligne et l'analyse d'un fichier INI sur carte SD.
 * @details Associe une instance de `IniTable` (non possédée) pour y enregistrer les paramètres lus.
 *          Inclut une gestion de la disponibilité de la carte SD afin d'éviter des appels répétés
 *          à `SD.begin()` lorsque le support répond déjà.
 */
class IniFileSD {
public:
	/**
	 * @brief Construit un objet `IniFile` sans table associée et avec une ligne courante vide.
	 */
	IniFileSD();

	/**
	 * @brief Détruit l'objet `IniFile` et ferme le fichier ouvert si nécessaire.
	 */
	~IniFileSD();

	/**
	 * @brief Associe une instance de `IniTable` destinée à recevoir les entrées lues.
	 * @param[in,out] Id Référence vers la table `IniTable` cible (la durée de vie reste à la
	 *                   charge de l'appelant).
	 */
	void setIniTable(IniTable &Id);

	/**
	 * @brief Configure le caractère de commentaire sur la `IniTable` associée.
	 * @param[in] c Code ASCII du caractère de commentaire (ou valeur négative pour désactiver).
	 * @return `true` si une table est associée et mise à jour, `false` si `table == nullptr`.
	 */
	boolean setComment(int c);

	/**
	 * @brief Ouvre un fichier sur la carte SD après avoir fermé tout fichier précédemment ouvert.
	 * @details Effectue jusqu'à 10 tentatives espacées de 100 ms en cas d'échec ponctuel d'accès SD.
	 * @param[in] filename Chemin du fichier sur la carte SD (ex. `"/config.ini"`).
	 * @param[in] mode     Mode d'ouverture `SD.h` (par défaut `FILE_READ`).
	 * @return `true` si le fichier est ouvert avec succès, `false` après 10 échecs.
	 * @warning Maintenance : chaque tentative attend `100 ms` (`delay(100)`), soit jusqu'à `1 s`
	 *          de blocage en cas de carte absente.
	 */
	boolean open(const char *filename, uint8_t mode = FILE_READ);

	/**
	 * @brief Surcharge de `open(const char*, uint8_t)` acceptant un `String` Arduino.
	 * @param[in] filename Chemin du fichier sur la carte SD.
	 * @param[in] mode     Mode d'ouverture `SD.h` (par défaut `FILE_READ`).
	 * @return `true` si le fichier est ouvert avec succès, `false` sinon.
	 */
	boolean open(const String &filename, uint8_t mode = FILE_READ);

	/**
	 * @brief Ferme le fichier courant s'il est actuellement ouvert.
	 */
	void close();

	/**
	 * @brief Lit et analyse un fichier INI (en supposant la carte SD déjà initialisée).
	 * @details Parcourt chaque ligne, supprime les commentaires éventuels, découpe au premier `'='`,
	 *          normalise la clé en majuscules, supprime les espaces superflus et insère dans `table`.
	 * @param[in] nom Chemin du fichier INI sur la carte SD.
	 * @return `true` si une table est associée et que le fichier a pu être ouvert et lu,
	 *         `false` sinon.
	 */
	boolean readIni(const char nom[]);

	/**
	 * @brief Surcharge de `readIni(const char[])` acceptant un `String` Arduino.
	 * @param[in] nom Chemin du fichier INI sur la carte SD.
	 * @return `true` en cas de succès, `false` sinon.
	 */
	boolean readIni(const String &nom);

	/**
	 * @brief Vérifie ou initialise la carte SD sur `broche` puis lit le fichier INI.
	 * @details Si la SD est déjà accessible (`isSdAccessible()`), évite de rappeler `SD.begin()`.
	 *          Sinon, tente `SD.begin(broche)` jusqu'à 20 fois (100 ms d'intervalle).
	 * @param[in] nom    Chemin du fichier INI sur la carte SD.
	 * @param[in] broche Broche Chip Select (CS) SPI de la carte SD.
	 * @return `true` si la SD est prête et que la lecture du fichier INI a réussi, `false` sinon.
	 * @warning Maintenance : jusqu'à 20 tentatives de `100 ms` (`~2 s` max) si la carte SD est
	 *          défaillante ou absente.
	 */
	boolean readIni(const char nom[], uint8_t broche);

	/**
	 * @brief Surcharge de `readIni(const char[], uint8_t)` acceptant un `String` Arduino.
	 * @param[in] nom    Chemin du fichier INI sur la carte SD.
	 * @param[in] broche Broche Chip Select (CS) SPI de la carte SD.
	 * @return `true` en cas de succès, `false` sinon.
	 */
	boolean readIni(const String &nom, uint8_t broche);

private:
	File _file;                    /**< Descripteur du fichier ouvert sur la carte SD */
	IniTable *table;               /**< Table `IniTable` cible associée (non possédée) */
	char ligneCourante[_sizeLine]; /**< Tampon de travail contenant la ligne courante lue */
	bool _sdReady = false;         /**< État mémorisé d'initialisation/disponibilité de la carte SD */

	/**
	 * @brief Vérifie rapidement si la carte SD répond en ouvrant/fermant la racine `"/"`.
	 * @details Permet d'éviter de réinitialiser le bus SPI/SD inutilement. Met `_sdReady` à
	 *          `false` si l'accès échoue.
	 * @return `true` si la carte SD est accessible, `false` sinon.
	 */
	bool isSdAccessible();

	/**
	 * @brief Indique si le fichier est fermé ou si aucun octet n'est disponible en lecture.
	 * @return `true` si fermé ou en fin de fichier (EOF), `false` sinon.
	 */
	boolean eof();

	/**
	 * @brief Lit une ligne jusqu'à `\r`, `\n` ou EOF dans `ligneCourante`.
	 * @details Filtre les caractères non imprimables/contrôle et borne la copie à `_sizeLine - 1`.
	 * @return `true` si au moins un caractère valide a été stocké dans `ligneCourante`, `false` sinon.
	 */
	boolean readLine();
};

/**
 * @defgroup IniStringUtils Fonctions utilitaires de manipulation de chaînes C
 * @brief Opérations légères sans allocation dynamique (trim, casse, commentaires, découpage, IPv4).
 * @{
 */

/**
 * @brief Supprime en place les espaces, tabulations et retours chariot/ligne en fin de chaîne.
 * @param[in,out] s Chaîne C modifiable terminée par `'\0'`.
 * @return `true` s'il reste au moins un caractère non nul dans `s`, `false` si la chaîne est vide ou nulle.
 */
boolean trimRight(char s[]);

/**
 * @brief Supprime en place les espaces et tabulations en début de chaîne par décalage vers l'indice 0.
 * @param[in,out] s Chaîne C modifiable terminée par `'\0'`.
 * @return `true` s'il reste au moins un caractère non nul dans `s`, `false` si la chaîne est vide ou nulle.
 */
boolean trimLeft(char s[]);

/**
 * @brief Supprime en place les espaces/tabulations en début et les espaces/fins de ligne en fin de chaîne.
 * @param[in,out] s Chaîne C modifiable terminée par `'\0'`.
 * @return Pointeur vers `s` (ou `nullptr` si `s == nullptr`).
 */
char* trim(char s[]);

/**
 * @brief Convertit en place tous les caractères alphabétiques de `s` en majuscules.
 * @param[in,out] s Chaîne C modifiable terminée par `'\0'` (peut être `nullptr`).
 * @return Pointeur vers `s`, ou `nullptr` si `s == nullptr`.
 */
char* upper(char s[]);

/**
 * @brief Tronque `s` sur place à la première occurrence du caractère `comment` (si `comment > 0`).
 * @param[in,out] s       Chaîne C modifiable terminée par `'\0'`.
 * @param[in]     comment Caractère marquant le début d'un commentaire (ignoré si `<= 0`).
 * @return Longueur de la chaîne résultante après troncature éventuelle (`0` si `s == nullptr`).
 */
int removeComment(char s[], char comment);

/**
 * @brief Coupe une chaîne `s` sur place au premier caractère `delimiter` rencontré.
 * @details Remplace `delimiter` par `'\0'`. `avant` pointe sur le début de `s` et `apres` pointe
 *          sur le caractère immédiatement suivant (ou sur le `'\0'` final si aucun séparateur n'est trouvé).
 * @param[in,out] s         Chaîne C modifiable terminée par `'\0'`.
 * @param[in]     delimiter Caractère séparateur recherché.
 * @param[out]    avant     Pointeur vers le début de la première partie.
 * @param[out]    apres     Pointeur vers la suite de la chaîne après le séparateur.
 * @return `true` si `delimiter` a été trouvé et remplacé par `'\0'`, `false` sinon.
 * @warning Modifie `s` sur place : ne jamais passer une chaîne littérale directe à cette surcharge.
 */
boolean parseStringChar(char s[], char delimiter, char*& avant, char*& apres);

/**
 * @brief Copie une chaîne `const char*` dans un tampon modifiable `buf` puis la découpe via `parseStringChar`.
 * @details Aucune allocation dynamique n'est réalisée : `buf` est géré par l'appelant et `avant` /
 *          `apres` restent valides tant que `buf` existe et n'est pas modifié.
 * @param[in]  s         Chaîne source à copier (peut être une littérale ou `const char*`).
 * @param[in]  delimiter Caractère séparateur recherché.
 * @param[out] buf       Tampon de travail modifiable fourni par l'appelant.
 * @param[in]  bufSize   Taille totale de `buf` en octets (doit être `> 0`).
 * @param[out] avant     Pointeur vers le début de la première partie dans `buf` (ou `nullptr` si invalide).
 * @param[out] apres     Pointeur vers la suite après le séparateur dans `buf` (ou `nullptr` si invalide).
 * @return `true` si les paramètres sont valides et que `delimiter` a été trouvé dans la copie, `false` sinon.
 */
boolean parseStringChar(const char* s, char delimiter, char* buf, size_t bufSize, char*& avant, char*& apres);

/**
 * @brief Découpe `str` en place autour de `delimiter` et remplit `out_tokens` (façon `String.split(regex, limit)`).
 * @details Écrit des `'\0'` dans `str` à la place de `delimiter` et enregistre dans `out_tokens`
 *          les pointeurs vers chaque jeton (au plus `max_tokens`).
 *          - `limit == 0` : découpe sans limite, puis retire les chaînes vides en fin de tableau.
 *          - `limit > 0`  : effectue au plus `limit - 1` coupes ; le dernier jeton contient tout le reste.
 *          - `limit < 0`  : découpe sans limite et conserve toutes les chaînes vides, y compris finales.
 * @param[in,out] str        Chaîne C modifiable à découper.
 * @param[in]     delimiter  Caractère séparateur (`'\0'` retourne la chaîne entière en 1 jeton).
 * @param[out]    out_tokens Tableau de pointeurs `char*` recevant les jetons.
 * @param[in]     max_tokens Capacité maximale de `out_tokens` (doit être `> 0`).
 * @param[in]     limit      Limite de découpage / gestion des jetons vides finaux (défaut : `0`).
 * @return Nombre de jetons écrits dans `out_tokens` (`0` si paramètres invalides).
 */
int split_in_place(char* str, char delimiter, char** out_tokens, int max_tokens, int limit = 0);

/**
 * @brief Décode une chaîne IPv4 décimale pointée (ex. `"192.168.1.10"`) en 4 octets (`0..255`).
 * @details Valide strictement la présence de 3 points séparant 4 segments non vides composés uniquement
 *          de chiffres décimaux dont la valeur numérique tient dans `uint8_t` (`0..255`).
 *          Le tableau `ip` n'est modifié que si l'analyse complète réussit.
 * @param[in]  ipStr Chaîne C contenant l'adresse IPv4 à analyser.
 * @param[out] ip    Tableau de 4 octets (`uint8_t[4]`) recevant l'adresse décodée.
 * @return `true` si `ipStr` représente une adresse IPv4 valide, `false` sinon.
 */
boolean parseIP(const char* ipStr, uint8_t ip[4]);

/**
 * @brief Décode une chaîne d'adresse MAC (collée ou séparée) en 6 octets (`0x00..0xFF`).
 * @details Accepte les formats `AABBCCDDEEFF`, `AA:BB:CC:DD:EE:FF`, `AA-BB-CC-DD-EE-FF`
 *          et `AA BB CC DD EE FF` (casse mixte autorisée), sans mélanger les séparateurs.
 *          La chaîne d'entrée n'est pas modifiée et le tableau `mac` n'est rempli que si
 *          les 12 quartets hexadécimaux sont valides.
 * @param[in]  macStr Chaîne C contenant l'adresse MAC à analyser.
 * @param[out] mac    Tableau de 6 octets (`uint8_t[6]`) recevant l'adresse décodée.
 * @return `true` si `macStr` représente une adresse MAC valide, `false` sinon.
 */
boolean parseMac(const char* macStr, uint8_t mac[6]);


/** @} */ // fin de IniStringUtils

#endif // INIFILESD_H