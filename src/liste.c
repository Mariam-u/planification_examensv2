/* liste.c — CRUD de la liste chaînée d'étudiants.
 * La suppression retire aussi l'étudiant de tous les modules (desinscrireEtudiant). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "liste.h"
#include "module.h"   /* pour desinscrireEtudiant */

/* --- Création ---------------------------------------------------- */

Etudiant *creerEtudiant(int id, const char *cne, const char *nom,
                         const char *prenom, const char *filiere, int niveau) {
    Etudiant *e = (Etudiant *)malloc(sizeof(Etudiant));
    if (e == NULL) {
        fprintf(stderr, "Erreur malloc : impossible d'allouer un Etudiant.\n");
        return NULL;
    }
    e->id = id;
    strncpy(e->cne,     cne,     MAX_CNE     - 1); e->cne[MAX_CNE     - 1] = '\0';
    strncpy(e->nom,     nom,     MAX_NOM     - 1); e->nom[MAX_NOM     - 1] = '\0';
    strncpy(e->prenom,  prenom,  MAX_NOM     - 1); e->prenom[MAX_NOM  - 1] = '\0';
    strncpy(e->filiere, filiere, MAX_FILIERE - 1); e->filiere[MAX_FILIERE - 1] = '\0';
    e->niveau  = niveau;
    e->suivant = NULL;
    return e;
}

/* --- Ajout en tête ----------------------------------------------- */

Etudiant *ajouterEtudiant(Etudiant *tete, Etudiant *nouveau) {
    if (nouveau == NULL) return tete; /* malloc a échoué en amont */
    nouveau->suivant = tete;
    return nouveau;
}

/* --- Recherche ---------------------------------------------------- */

Etudiant *rechercherEtudiant(Etudiant *tete, int id) {
    for (Etudiant *c = tete; c != NULL; c = c->suivant)
        if (c->id == id) return c;
    return NULL;
}

Etudiant *rechercherEtudiantParCNE(Etudiant *tete, const char *cne) {
    for (Etudiant *c = tete; c != NULL; c = c->suivant)
        if (strncmp(c->cne, cne, MAX_CNE) == 0) return c;
    return NULL;
}

/* --- Modification ------------------------------------------------- */

void modifierEtudiant(Etudiant *tete, int id, const char *nom,
                       const char *prenom, const char *filiere, int niveau) {
    Etudiant *e = rechercherEtudiant(tete, id);
    if (e == NULL) {
        fprintf(stderr, "Erreur : etudiant id=%d introuvable.\n", id);
        return;
    }
    strncpy(e->nom,     nom,     MAX_NOM     - 1); e->nom[MAX_NOM     - 1] = '\0';
    strncpy(e->prenom,  prenom,  MAX_NOM     - 1); e->prenom[MAX_NOM  - 1] = '\0';
    strncpy(e->filiere, filiere, MAX_FILIERE - 1); e->filiere[MAX_FILIERE - 1] = '\0';
    e->niveau = niveau;
}

/* --- Suppression -------------------------------------------------- */

Etudiant *supprimerEtudiant(Etudiant *tete, int id, Module *modules) {
    /* 1. Retirer des listes inscrits de TOUS les modules (cascade) */
    for (Module *m = modules; m != NULL; m = m->suivant)
        desinscrireEtudiant(m, id);

    /* 2. Retirer de la liste principale et libérer */
    Etudiant *courant   = tete;
    Etudiant *precedent = NULL;
    while (courant != NULL) {
        if (courant->id == id) {
            if (precedent == NULL) tete             = courant->suivant;
            else                   precedent->suivant = courant->suivant;
            free(courant);
            return tete;
        }
        precedent = courant;
        courant   = courant->suivant;
    }
    fprintf(stderr, "Avertissement : etudiant id=%d non trouve pour suppression.\n", id);
    return tete;
}

/* --- Affichage ---------------------------------------------------- */

void afficherEtudiants(Etudiant *tete) {
    if (tete == NULL) {
        printf("  (aucun etudiant enregistre)\n");
        return;
    }
    printf("  %-4s  %-14s  %-18s  %-18s  %-8s  Niv\n",
           "ID", "CNE", "Nom", "Prenom", "Filiere");
    printf("  %-4s  %-14s  %-18s  %-18s  %-8s  ---\n",
           "----", "--------------", "------------------",
           "------------------", "--------");
    for (Etudiant *c = tete; c != NULL; c = c->suivant)
        printf("  %-4d  %-14s  %-18s  %-18s  %-8s  %d\n",
               c->id, c->cne, c->nom, c->prenom, c->filiere, c->niveau);
}

/* --- Libération --------------------------------------------------- */

void libererEtudiants(Etudiant *tete) {
    Etudiant *courant = tete;
    while (courant != NULL) {
        Etudiant *suiv = courant->suivant;
        free(courant);
        courant = suiv;
    }
}

/* --- Utilitaire --------------------------------------------------- */

int genererIdEtudiant(Etudiant *tete) {
    int max = 0;
    for (Etudiant *c = tete; c != NULL; c = c->suivant)
        if (c->id > max) max = c->id;
    return max + 1;
}
