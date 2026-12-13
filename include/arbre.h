/* arbre.h — Arbre Binaire de Recherche (ABR) des étudiants, clé = nom.
 * Permet un affichage trié alphabétiquement en O(n). */
#ifndef ARBRE_H
#define ARBRE_H

#include "structures.h"

/* Nœud de l'ABR */
typedef struct NoeudABR {
    Etudiant       *etudiant;  /* pointeur vers l'étudiant dans la liste principale */
    struct NoeudABR *gauche;
    struct NoeudABR *droite;
} NoeudABR;

/* --- Fonctions ---------------------------------------------------- */

/* Insère un pointeur vers e dans l'ABR (clé = e->nom).
 * Retourne la nouvelle racine.
 * (Contrat Manar : prototype figé.) */
NoeudABR *insererABR(NoeudABR *racine, Etudiant *e);

/* Recherche le premier étudiant dont le nom correspond.
 * Retourne le pointeur ou NULL.
 * (Contrat Manar : prototype figé.) */
Etudiant *rechercherABR(NoeudABR *racine, const char *nom);

/* Affiche tous les étudiants dans l'ordre alphabétique (parcours infixe).
 * (Contrat Manar : prototype figé.) */
void parcoursInfixe(NoeudABR *racine);

/* Supprime le nœud contenant l'étudiant idEtudiant de l'ABR.
 * Retourne la nouvelle racine. */
NoeudABR *supprimerABR(NoeudABR *racine, int idEtudiant);

/* Libère tous les NoeudABR (sans libérer les étudiants pointés). */
void libererABR(NoeudABR *racine);

#endif /* ARBRE_H */
