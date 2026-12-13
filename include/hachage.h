/* hachage.h — Table de hachage des étudiants indexée par CNE.
 * Résolution des collisions par chaînage (liste de NoeudHash). */
#ifndef HACHAGE_H
#define HACHAGE_H

#include "structures.h"

#define TAILLE_HASH 101   /* nombre premier pour limiter les collisions */

/* Nœud de la liste de chaînage dans chaque case de la table */
typedef struct NoeudHash {
    Etudiant        *etudiant;  /* pointeur vers l'étudiant dans la liste principale */
    struct NoeudHash *suivant;
} NoeudHash;

/* Table de hachage (tableau statique de listes chaînées) */
typedef struct TableHash {
    NoeudHash *cases[TAILLE_HASH];
} TableHash;

/* --- Fonctions ---------------------------------------------------- */

/* Calcule l'indice : somme des codes ASCII du CNE modulo taille.
 * (Contrat Manar : prototype figé.) */
int hacher(const char *cne, int taille);

/* Met toutes les cases à NULL (à appeler avant la première insertion). */
void initialiserHash(TableHash *t);

/* Insère un pointeur vers e dans la table (chaînage en tête de case).
 * (Contrat Manar : prototype figé.) */
void insererHash(TableHash *t, Etudiant *e);

/* Recherche par CNE ; retourne le pointeur étudiant ou NULL.
 * (Contrat Manar : prototype figé.) */
Etudiant *rechercherParCNE(TableHash *t, const char *cne);

/* Retire le nœud correspondant au CNE (sans libérer l'étudiant lui-même). */
void supprimerHash(TableHash *t, const char *cne);

/* Libère tous les NoeudHash (sans libérer les étudiants pointés). */
void libererHash(TableHash *t);

#endif /* HACHAGE_H */
