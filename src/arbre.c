/* arbre.c — Arbre Binaire de Recherche (ABR) des étudiants, clé = nom.
 * Invariant BST : gauche < racine->nom <= droite. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arbre.h"

/* --- Helper interne ----------------------------------------------- */

static NoeudABR *creerNoeudABR(Etudiant *e) {
    NoeudABR *n = (NoeudABR *)malloc(sizeof(NoeudABR));
    if (n == NULL) {
        fprintf(stderr, "Erreur malloc : impossible d'allouer un NoeudABR.\n");
        return NULL;
    }
    n->etudiant = e;
    n->gauche   = NULL;
    n->droite   = NULL;
    return n;
}

/* Retourne le nœud de valeur minimale (le plus à gauche). */
static NoeudABR *trouverMinimum(NoeudABR *racine) {
    NoeudABR *c = racine;
    while (c != NULL && c->gauche != NULL) {
        c = c->gauche;
    }
    return c;
}

/* --- Insertion ---------------------------------------------------- */

NoeudABR *insererABR(NoeudABR *racine, Etudiant *e) {
    if (e == NULL) return racine;
    if (racine == NULL) return creerNoeudABR(e);

    int cmp = strcmp(e->nom, racine->etudiant->nom);
    if (cmp < 0) {
        racine->gauche = insererABR(racine->gauche, e);
    } else {
        /* Les noms identiques vont à droite pour garder gauche < racine <= droite */
        racine->droite = insererABR(racine->droite, e);
    }
    return racine;
}

/* --- Recherche ---------------------------------------------------- */

Etudiant *rechercherABR(NoeudABR *racine, const char *nom) {
    if (racine == NULL || nom == NULL) return NULL;

    int cmp = strcmp(nom, racine->etudiant->nom);
    if (cmp == 0) return racine->etudiant;
    if (cmp < 0)  return rechercherABR(racine->gauche, nom);
    return rechercherABR(racine->droite, nom);
}

/* --- Parcours infixe (ordre alphabétique) ------------------------- */

void parcoursInfixe(NoeudABR *racine) {
    if (racine == NULL) return;
    parcoursInfixe(racine->gauche);
    Etudiant *e = racine->etudiant;
    printf("  %-4d  %-14s  %-18s  %-18s  %-8s  %d\n",
           e->id, e->cne, e->nom, e->prenom, e->filiere, e->niveau);
    parcoursInfixe(racine->droite);
}

/* --- Suppression par ID ------------------------------------------- */

NoeudABR *supprimerABR(NoeudABR *racine, int idEtudiant) {
    if (racine == NULL) return NULL;

    if (racine->etudiant->id == idEtudiant) {
        if (racine->gauche == NULL) {
            NoeudABR *d = racine->droite;
            free(racine);
            return d;
        }
        if (racine->droite == NULL) {
            NoeudABR *g = racine->gauche;
            free(racine);
            return g;
        }
        /* Deux enfants : remplacer par le successeur infixe (min de droite) */
        NoeudABR *succ = trouverMinimum(racine->droite);
        racine->etudiant = succ->etudiant;
        racine->droite   = supprimerABR(racine->droite, succ->etudiant->id);
        return racine;
    }

    racine->gauche = supprimerABR(racine->gauche, idEtudiant);
    racine->droite = supprimerABR(racine->droite, idEtudiant);
    return racine;
}

/* --- Libération --------------------------------------------------- */

void libererABR(NoeudABR *racine) {
    if (racine == NULL) return;
    libererABR(racine->gauche);
    libererABR(racine->droite);
    free(racine); /* libère le nœud ABR, pas l'Etudiant */
}
