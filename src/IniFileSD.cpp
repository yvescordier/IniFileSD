/**
 * @file IniFile.cpp
 * @brief Implémentation des classes `IniFile` et `IniTable` et des fonctions utilitaires de chaînes C.
 * @details Conçu pour les environnements embarqués type Arduino (mémoire contrainte, sans `std::string`
 *          ni `std::vector`), en privilégiant les tampons bornés et le découpage en place.
 * @author Yves Cordier (Altituduino)
 * @version 2.3.2
 * @date 2026-12-18
 * @copyright Copyright (c) 2026 Yves Cordier - Altituduino.com
 * @license GPL-3.0-or-later
 */

#include "IniFileSD.h" /**< Déclarations des classes `IniFile`, `IniTable` et utilitaires */
#include <ctype.h>   /**< `isdigit()`, `toupper()` */
#include <stdlib.h>  /**< `strtol()` */
#include <string.h>  /**< `strlen()`, `strcpy()`, `strncpy()`, `strcmp()` */

/* ============================================================================
 * Fonctions utilitaires : nettoyage et transformation de chaînes C
 * ============================================================================ */

boolean trimRight(char s[]) {
	if (s == nullptr) {
		return false;
	}

	size_t maxi = strlen(s); /**< Position courante à partir de la fin de `s` */

	/* Recule tant que le caractère précédent est un espace, une tabulation ou un saut de ligne */
	while (maxi > 0 && (s[maxi - 1] == ' ' || s[maxi - 1] == '\t' || s[maxi - 1] == '\r' || s[maxi - 1] == '\n')) {
		maxi--;
	}

	s[maxi] = '\0';        /**< Tronque la chaîne à la nouvelle limite */
	return (s[0] != '\0'); /**< Vrai si la chaîne contient encore au moins un caractère */
}

boolean trimLeft(char s[]) {
	if (s == nullptr) {
		return false;
	}

	size_t j = 0; /**< Nombre de caractères blancs initiaux à ignorer */

	/* Avance tant que l'on rencontre des espaces ou tabulations au début */
	while (s[j] != '\0' && (s[j] == ' ' || s[j] == '\t')) {
		j++;
	}

	/* Décale le reste de la chaîne vers l'indice 0 uniquement si des blancs ont été trouvés */
	if (j > 0) {
		size_t i = j;
		while (s[i] != '\0') {
			s[i - j] = s[i]; /**< Copie chaque caractère vers sa nouvelle position */
			i++;
		}
		s[i - j] = '\0'; /**< Termine la chaîne décalée par un caractère nul */
	}

	return (s[0] != '\0'); /**< Vrai s'il reste au moins un caractère significatif */
}

char* trim(char s[]) {
	if (s == nullptr) {
		return nullptr;
	}

	/* Inutile d'appeler trimRight si trimLeft a déjà vidé la chaîne */
	if (trimLeft(s)) {
		trimRight(s);
	}
	return s; /**< Retourne `s` pour permettre le chaînage d'appels */
}

char* upper(char s[]) {
	if (s == nullptr) {
		return nullptr; /**< Garde-fou contre un pointeur nul */
	}

	for (size_t i = 0; s[i] != '\0'; i++) {
		/* Conversion en unsigned char obligatoire avant toupper() pour éviter un UB sur octets >= 128 */
		s[i] = static_cast<char>(toupper(static_cast<unsigned char>(s[i])));
	}

	return s;
}

int removeComment(char s[], char comment) {
	if (s == nullptr) {
		return 0;
	}

	size_t i = 0; /**< Index de parcours et longueur finale de la chaîne sans commentaire */

	/* Ne modifie rien si le caractère de commentaire est désactivé (<= 0) */
	if (comment > 0) {
		while (s[i] != '\0') {
			if (s[i] == comment) {
				s[i] = '\0'; /**< Coupe la chaîne dès le début du commentaire */
				break;        /**< Ignore le reste de la ligne */
			}
			i++;
		}
	}

	return static_cast<int>(i); /**< Retourne la longueur après troncature (ou initiale si absent) */
}

/* ============================================================================
 * Fonctions utilitaires : découpage et analyse de chaînes C
 * ============================================================================ */

boolean parseStringChar(char s[], char delimiter, char*& avant, char*& apres) {
	if (s == nullptr) {
		avant = nullptr;
		apres = nullptr;
		return false;
	}

	size_t i = 0;       /**< Index courant de parcours dans `s` */
	boolean ok = false; /**< Passe à `true` dès que `delimiter` est trouvé */

	avant = s; /**< La première partie commence toujours au début de `s` */

	while (s[i] != '\0') {
		if (s[i] == delimiter) {
			s[i] = '\0';       /**< Clôture la sous-chaîne `avant` à la place du séparateur */
			apres = &s[i + 1]; /**< `apres` démarre immédiatement après le séparateur */
			ok = true;         /**< Signale qu'une séparation a eu lieu */
			break;             /**< Ne coupe qu'au premier séparateur rencontré */
		}
		i++;
	}

	/* En l'absence de séparateur, `apres` pointe sur le `'\0'` terminal de `s` */
	if (!ok) {
		apres = &s[i];
	}

	return ok;
}

boolean parseStringChar(const char* s, char delimiter, char* buf, size_t bufSize, char*& avant, char*& apres) {
	/* Garde-fou : vérifie la validité des pointeurs et d'une taille de tampon non nulle */
	if (s == nullptr || buf == nullptr || bufSize == 0) {
		avant = nullptr;
		apres = nullptr;
		return false;
	}

	/* Copie bornée dans le tampon de l'appelant pour autoriser la modification en place */
	strncpy(buf, s, bufSize - 1);
	buf[bufSize - 1] = '\0'; /**< Garantit la terminaison nulle même en cas de troncature */

	return parseStringChar(buf, delimiter, avant, apres);
}

int split_in_place(char* str, char delimiter, char** out_tokens, int max_tokens, int limit) {
	/* Garde-fou : vérifie les pointeurs et une capacité maximale strictement positive */
	if (!str || !out_tokens || max_tokens <= 0) {
		return 0;
	}

	int count = 0; /**< Nombre de jetons actuellement enregistrés dans `out_tokens` */

	/* Séparateur nul : retourne la chaîne entière comme unique jeton */
	if (delimiter == '\0') {
		out_tokens[0] = str;
		return 1;
	}

	char* reste = str; /**< Portion de chaîne restant à découper */

	while (count < max_tokens) {
		/* Si limit > 0, après (limit - 1) coupes, le jeton final conserve tout le reste */
		if (limit > 0 && count >= limit - 1) {
			out_tokens[count++] = reste;
			break;
		}

		char* token = nullptr;   /**< Jeton courant extrait avant le séparateur */
		char* suivant = nullptr; /**< Début de la portion restante après le séparateur */
		bool found = parseStringChar(reste, delimiter, token, suivant);

		out_tokens[count++] = token;
		reste = suivant;

		/* Fin de chaîne atteinte : plus aucun séparateur présent */
		if (!found) {
			break;
		}
	}

	/* Pour limit == 0, supprime les chaînes vides en fin de tableau (comportement Java split(s, 0)) */
	if (limit == 0) {
		while (count > 0 && out_tokens[count - 1][0] == '\0') {
			--count;
		}
	}

	return count;
}

boolean parseIP(const char* ipStr, uint8_t ip[4]) {
	/* Vérifie que les pointeurs d'entrée et de sortie ne sont pas nuls */
	if (ipStr == nullptr || ip == nullptr) {
		return false;
	}

	/* Tampon local dimensionné pour "255.255.255.255\0" (15 caractères + '\0' = 16 octets) */
	char buf[20];
	if (strlen(ipStr) >= sizeof(buf)) {
		return false; /**< Rejette les chaînes trop longues pour une IPv4 valide */
	}
	strcpy(buf, ipStr); /**< Copie modifiable pour le découpage en place */

	uint8_t iptempo[4] = {0}; /**< Tampon temporaire des 4 octets avant validation complète */
	char* reste = buf;        /**< Portion restante de la chaîne à analyser */
	char* segment = nullptr;  /**< Segment courant extrait avant le '.' */

	for (int i = 0; i < 4; i++) {
		bool foundDot = parseStringChar(reste, '.', segment, reste);

		/* Les 3 premiers octets doivent être suivis d'un '.', le 4e ne doit pas en comporter */
		if ((i < 3 && !foundDot) || (i == 3 && foundDot)) {
			return false;
		}

		char* clean = trim(segment); /**< Supprime les espaces éventuels autour de l'octet */
		if (*clean == '\0') {
			return false; /**< Rejette un segment vide (ex. "192..1.1" ou "192.168.1.") */
		}

		/* Vérifie que tous les caractères du segment sont des chiffres décimaux */
		for (const char* p = clean; *p != '\0'; p++) {
			if (!isdigit(static_cast<unsigned char>(*p))) {
				return false; /**< Rejette signes ('+'/'-'), lettres ou autres symboles */
			}
		}

		/* Convertit en base 10 et contrôle la plage d'un octet non signé (0..255) */
		long val = strtol(clean, nullptr, 10);
		if (val < 0 || val > 255) {
			return false; /**< Valeur hors intervalle IPv4 (0..255) */
		}

		iptempo[i] = static_cast<uint8_t>(val);
	}

	/* Valide atomiquement le tableau de sortie uniquement après vérification des 4 octets */
	for (int i = 0; i < 4; i++) {
		ip[i] = iptempo[i];
	}

	return true;
}

/**
 * @brief Convertit un caractère hexadécimal ASCII en valeur entière (0..15).
 * @param c Caractère à convertir ('0'..'9', 'A'..'F', 'a'..'f').
 * @return Valeur 0..15, ou -1 si le caractère n'est pas un chiffre hexadécimal.
 */
static int hexVal(char c) {
	if (c >= '0' && c <= '9') return c - '0'; /**< Chiffre décimal (0..9) */
	if (c >= 'A' && c <= 'F') return c - 'A' + 10; /**< Lettre hexadécimale majuscule (10..15) */
	if (c >= 'a' && c <= 'f') return c - 'a' + 10; /**< Lettre hexadécimale minuscule (10..15) */
	return -1; /**< Caractère hors base hexadécimale */
}

/**
 * @brief Parse une adresse MAC en 6 octets sans modifier la chaîne d'entrée.
 * @param macStr Chaîne MAC (collée ou séparée par ':', '-' ou ' ', sans mélange de séparateurs).
 * @param mac Tableau de sortie de 6 octets où écrire l'adresse décodée.
 * @return true si l'adresse MAC est valide et complète, false sinon.
 */
boolean parseMac(const char* macStr, uint8_t mac[6]) {
	/* Vérifie que les pointeurs d'entrée et de sortie ne sont pas nuls */
	if (!macStr || !mac) {
		return false;
	}

	uint8_t nibbles[12]; /**< Tampon temporaire des 12 demi-octets (quartets) hexadécimaux */
	int count = 0;       /**< Nombre de quartets déjà collectés */
	char sep = '\0';     /**< Mémorise le premier séparateur rencontré (':', '-' ou ' ') */

	for (size_t i = 0; macStr[i] != '\0'; ++i) {
		char c = macStr[i];

		/* Traite les séparateurs autorisés tout en interdisant les formats mixtes */
		if (c == ':' || c == '-' || c == ' ') {
			if (sep == '\0') {
				sep = c; /**< Fixe le séparateur unique attendu pour le reste de la chaîne */
			} else if (c != sep) {
				return false; /**< Rejette les séparateurs mixtes (ex. "AA:BB-CC") */
			}
			continue; /**< Ignore le séparateur et passe au caractère suivant */
		}

		/* Convertit et vérifie que le caractère est un chiffre hexadécimal valide */
		int v = hexVal(c);
		if (v < 0) {
			return false; /**< Rejette tout caractère non hexadécimal */
		}
		if (count >= 12) {
			return false; /**< Rejette les adresses comportant plus de 12 quartets */
		}
		nibbles[count++] = static_cast<uint8_t>(v);
	}

	/* Exige exactement 12 quartets (6 octets complets) */
	if (count != 12) {
		return false; /**< Rejette les adresses MAC incomplètes */
	}

	/* Assemble chaque octet à partir de deux quartets consécutifs (poids fort puis poids faible) */
	for (int i = 0; i < 6; ++i) {
		mac[i] = static_cast<uint8_t>((nibbles[2 * i] << 4) | nibbles[2 * i + 1]);
	}

	return true;
}	
		
			 
/* ============================================================================
 * Méthodes de IniFile : cycle de vie et configuration
 * ============================================================================ */

IniFileSD::IniFileSD() {
	table = nullptr;          /**< Aucune table cible associée par défaut */
	ligneCourante[0] = '\0'; /**< Initialise le tampon de ligne comme chaîne vide */
}

IniFileSD::~IniFileSD() {
	close(); /**< Libère le descripteur de fichier si encore ouvert */
}

void IniFileSD::setIniTable(IniTable &Id) {
	table = &Id; /**< Mémorise l'adresse de la table (durée de vie gérée par l'appelant) */
}

boolean IniFileSD::setComment(int c) {
	if (table != nullptr) {
		table->setComment(c);
		return true;
	}
	return false; /**< Aucune table associée à IniFile */
}

/* ============================================================================
 * Méthodes de IniFile : accès carte SD et gestion de fichier
 * ============================================================================ */

bool IniFileSD::isSdAccessible() {
	if (_sdReady) {
		File root = SD.open("/", FILE_READ);
		if (root) {
			root.close();
			return true;
		}
		/* La carte a pu être retirée ou réinitialisée en externe */
		_sdReady = false;
	}
	return false;
}

boolean IniFileSD::open(const char *filename, uint8_t mode) {
	close(); /**< Évite de laisser un descripteur précédent ouvert */
	if (filename == nullptr || filename[0] == '\0') {
		return false;
	}

	int i = 0; /**< Compteur de tentatives d'ouverture */

	/* Réessaie jusqu'à 10 fois avec 100 ms de pause pour absorber les transitoires d'accès SD */
	while (i < 10) {
		_file = SD.open(filename, mode);
		if (_file) {
			return true;
		}
		delay(100);
		i++;
	}
	return false; /**< Échec d'ouverture après 10 tentatives */
}

boolean IniFileSD::open(const String &filename, uint8_t mode) {
	return open(filename.c_str(), mode);
}

void IniFileSD::close() {
	if (_file) {
		_file.close();
	}
}

boolean IniFileSD::eof() {
	return (!_file || _file.peek() < 0);
}

boolean IniFileSD::readLine() {
	ligneCourante[0] = '\0'; /**< Réinitialise la ligne courante avant lecture */
	uint16_t j = 0;           /**< Nombre de caractères écrits dans `ligneCourante` */
	int i = _file.read();     /**< Premier octet lu depuis le fichier */

	/* S'arrête sur CR (13), LF (10) ou fin de flux (< 0) */
	while ((i != 13) && (i != 10) && (i >= 0)) {
		/* Filtre les caractères non imprimables tout en conservant ASCII imprimable et étendu */
		if (((i > 31) && (i < 127)) || ((i > 127) && (i < 255))) {
			if (j < _sizeLine - 1) { /**< Garde-fou contre le dépassement de `ligneCourante` */
				ligneCourante[j] = static_cast<char>(i);
				j++;
			}
		}
		i = _file.read();
	}

	/* Absorbe le second octet éventuel d'une fin de ligne CRLF (\r\n) ou LFCR (\n\r) */
	if (i == 13 || i == 10) {
		int next = _file.peek();
		if ((i == 13 && next == 10) || (i == 10 && next == 13)) {
			_file.read();
		}
	}

	ligneCourante[j] = '\0'; /**< Termine toujours `ligneCourante` par `'\0'` */
	return (j > 0);           /**< `false` si la ligne était vide ou ne contenait que des séparateurs/contrôles */
}

/* ============================================================================
 * Méthodes de IniFile : lecture et analyse du fichier INI
 * ============================================================================ */

boolean IniFileSD::readIni(const char nom[]) {
	if (table != nullptr && open(nom, FILE_READ)) {
		while (!eof()) {
			if (readLine()) {
				/* Supprime le commentaire en ligne si un caractère de commentaire est configuré */
				if (table->getComment() >= 0) {
					removeComment(ligneCourante, static_cast<char>(table->getComment()));
				}

				/* Poursuit l'analyse uniquement s'il reste du contenu après retrait du commentaire */
				if (ligneCourante[0] != '\0') {
					char* avant = nullptr; /**< Partie gauche avant `'='` (clé brute) */
					char* apres = nullptr; /**< Partie droite après `'='` (valeur brute) */

					if (parseStringChar(ligneCourante, '=', avant, apres)) {
						trim(avant);  /**< Supprime les espaces autour de la clé */
						trim(apres);  /**< Supprime les espaces autour de la valeur */

						if (avant[0] != '\0') { /**< Ignore les lignes mal formées sans nom de clé (ex. "=val") */
							table->addItem(avant, apres);
						}
					}
				}
			}
		}
		close(); /**< Libère systématiquement le fichier en fin de lecture */
		return true;
	}
	return false; /**< Table non définie ou échec d'ouverture du fichier */
}

boolean IniFileSD::readIni(const char nom[], uint8_t broche) {
	/* Réutilise la session SD déjà opérationnelle si elle répond toujours */
	if (isSdAccessible()) {
		return readIni(nom);
	}

	uint8_t nb = 0; /**< Compteur de tentatives d'appel à `SD.begin(broche)` */
	while (!SD.begin(broche) && (nb < 20)) {
		nb++;
		delay(100);
	}

	if (nb < 20) {
		_sdReady = true; /**< Mémorise l'état initialisé pour les appels ultérieurs */
		return readIni(nom);
	}

	_sdReady = false;
	return false; /**< Échec d'initialisation de la carte SD après 20 tentatives */
}

boolean IniFileSD::readIni(const String &nom) {
	return readIni(nom.c_str());
}

boolean IniFileSD::readIni(const String &nom, uint8_t broche) {
	return readIni(nom.c_str(), broche);
}

/* ============================================================================
 * Méthodes de IniTable : cycle de vie et état
 * ============================================================================ */

IniTable::IniTable() {
	contents = nullptr; /**< Liste chaînée vide au démarrage */
	carComment = -1;    /**< Commentaires désactivés par défaut */
}

IniTable::~IniTable() {
	emptyTable();
}

void IniTable::emptyTable() {
	tableElem *elementTable = contents; /**< Curseur de parcours de la liste */

	while (elementTable != nullptr) {
		tableElem *ici = elementTable;     /**< Sauvegarde le nœud courant avant de libérer */
		elementTable = elementTable->next; /**< Avance vers le nœud suivant */
		delete ici;
	}
	contents = nullptr; /**< Réinitialise la tête de liste */
}

int IniTable::getSize() const {
	tableElem *caseIdentVal = contents; /**< Curseur de parcours */
	int i = 0;                          /**< Compteur d'éléments */

	while (caseIdentVal != nullptr) {
		i++;
		caseIdentVal = caseIdentVal->next;
	}
	return i;
}

/* ============================================================================
 * Méthodes de IniTable : configuration des commentaires
 * ============================================================================ */

void IniTable::setComment(int c) {
	carComment = c;
}

int IniTable::getComment() const {
	return carComment;
}

/* ============================================================================
 * Méthodes de IniTable : ajout, lecture et affichage des entrées
 * ============================================================================ */

boolean IniTable::addItem(const char key[], const char item[]) {
	if (key == nullptr || key[0] == '\0' || item == nullptr) {
		return false;
	}

	/* Normalise la clé (majuscules + trim) pour garantir la cohérence avec getItem() */
	char normKey[_sizeIdent];
	strncpy(normKey, key, _sizeIdent - 1);
	normKey[_sizeIdent - 1] = '\0';
	upper(normKey);
	trim(normKey);

	if (normKey[0] == '\0') {
		return false;
	}

	tableElem *caseIdentVal = contents; /**< Curseur de recherche d'une clé déjà existante */
	tableElem *lastElem = nullptr;      /**< Dernier élément parcouru (point d'insertion en fin de liste) */

	/* Met à jour la valeur sur place si la clé existe déjà afin d'éviter les doublons */
	while (caseIdentVal != nullptr) {
		if (strcmp(caseIdentVal->ident, normKey) == 0) {
			strncpy(caseIdentVal->val, item, _sizeVal - 1);
			caseIdentVal->val[_sizeVal - 1] = '\0';
			return true;
		}
		lastElem = caseIdentVal;
		caseIdentVal = caseIdentVal->next;
	}

	/* Alloue un nouvel élément sans dépendre de `std::nothrow` (compatible Arduino SAM / Due) */
	tableElem *newElem = new tableElem;
	if (newElem == nullptr) {
		return false; /**< Allocation refusée ou mémoire insuffisante */
	}

	newElem->next = nullptr;
	strncpy(newElem->ident, normKey, _sizeIdent - 1);
	newElem->ident[_sizeIdent - 1] = '\0';
	strncpy(newElem->val, item, _sizeVal - 1);
	newElem->val[_sizeVal - 1] = '\0';

	/* Insère en queue pour préserver l'ordre d'apparition des paramètres */
	if (lastElem != nullptr) {
		lastElem->next = newElem;
	} else {
		contents = newElem;
	}

	return true;
}

boolean IniTable::getItem(const char key[], char item[]) const {
	if (item == nullptr) {
		return false;
	}
	item[0] = '\0'; /**< Garantit une chaîne vide en sortie en cas d'échec */

	if (key == nullptr || key[0] == '\0') {
		return false;
	}

	/* Normalise la clé recherchée comme lors de l'insertion */
	char upperKey[_sizeIdent];
	strncpy(upperKey, key, _sizeIdent - 1);
	upperKey[_sizeIdent - 1] = '\0';
	upper(upperKey);
	trim(upperKey);

	tableElem *caseIdentVal = contents;
	while (caseIdentVal != nullptr) {
		if (strcmp(caseIdentVal->ident, upperKey) == 0) {
			strncpy(item, caseIdentVal->val, _sizeVal - 1);
			item[_sizeVal - 1] = '\0';
			return (item[0] != '\0'); /**< Retourne `false` si la clé existe mais que sa valeur est vide */
		}
		caseIdentVal = caseIdentVal->next;
	}
	return false; /**< Clé absente de la table */
}

String IniTable::getItem(const char key[]) const {
	char item[_sizeVal] = "";
	if (getItem(key, item)) {
		return String(item);
	}
	return "";
}

String IniTable::getItem(const String &key) const {
	return getItem(key.c_str());
}

void IniTable::printTable(Stream &Ser) const {
	tableElem *caseIdentVal = contents;

	Ser.println(F("***************************"));
	while (caseIdentVal != nullptr) {
		/* N'affiche que les entrées non vides (`val[0] != '\0'`) */
		if (caseIdentVal->ident[0] != '\0' && caseIdentVal->val[0] != '\0') {
			Ser.print(caseIdentVal->ident);
			Ser.print('=');
			Ser.println(caseIdentVal->val);
		}
		caseIdentVal = caseIdentVal->next;
	}
	Ser.println(F("***************************"));
}


