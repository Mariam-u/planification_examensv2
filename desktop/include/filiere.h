/* filiere.h — Gestion des 7 filières du cycle ingénieur ENSAH
 * Chaque filière possède sa propre liste d'étudiants distincte. */
#ifndef FILIERE_H
#define FILIERE_H

#include <sqlite3.h>
#include "structures.h"

#define NB_FILIERES_ENSAH 7

/* Représente une filière et sa liste dédiée d'étudiants */
typedef struct Filiere {
    int       id;
    char      code[MAX_FILIERE];
    char      nom_complet[100];
    int       nb_etudiants;
    Etudiant *etudiants;       /* liste chaînée propre à cette filière */
    struct Filiere *suivant;
} Filiere;

/* Crée la table filieres si absente, insère les 7 filières ENSAH
 * et génère la liste initiale d'étudiants fictifs propres à chaque filière
 * si elle est vide. */
void filiere_initialiser_ensah(sqlite3 *db);

/* Retourne la liste des filières, chacune avec son propre compteur
 * et sa propre liste chaînée d'étudiants (NULL si charger_etudiants == 0). */
Filiere *filiere_lister(sqlite3 *db, int charger_etudiants);

/* Retourne la liste d'étudiants appartenant uniquement à code_filiere
 * (avec filtre texte optionnel sur numéro étudiant / nom / prénom). */
Etudiant *filiere_lister_etudiants(sqlite3 *db, const char *code_filiere,
                                   const char *recherche);

/* Supprime les étudiants fictifs d'une filière pour laisser place aux vrais étudiants.
 * Retourne le nombre d'étudiants supprimés. */
int filiere_supprimer_fictifs(sqlite3 *db, const char *code_filiere);

/* Importe de vrais étudiants depuis un fichier CSV/TXT (cne;nom;prenom[;niveau])
 * dans code_filiere en supprimant d'abord les données fictives de cette filière.
 * Retourne le nombre d'étudiants importés, ou -1 si fichier illisible. */
int filiere_importer_vrais_etudiants(sqlite3 *db, const char *code_filiere,
                                     const char *chemin_fichier,
                                     char *resume, size_t taille_resume);

/* Libère la liste des filières et toutes leurs listes d'étudiants associées. */
void filiere_liberer_liste(Filiere *tete);

#endif /* FILIERE_H */
