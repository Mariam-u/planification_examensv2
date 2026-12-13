/* hachage.c — Table de hachage des étudiants indexée par CNE.
 * Résolution des collisions par chaînage (liste de NoeudHash). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hachage.h"

/* --- Fonction de hachage ----------------------------------------- */

/* Somme des codes ASCII du CNE modulo taille.
 * Contrat Manar : prototype figé. */
int hacher(const char *cne, int taille) {
    if (cne == NULL || taille <= 0) return 0;
    unsigned int somme = 0;
    for (size_t i = 0; cne[i] != '\0'; i++) {
        somme += (unsigned char)cne[i];
    }
    return (int)(somme % (unsigned int)taille);
}

/* --- Initialisation ----------------------------------------------- */

void initialiserHash(TableHash *t) {
    if (t == NULL) return;
    for (int i = 0; i < TAILLE_HASH; i++) {
        t->cases[i] = NULL;
    }
}

/* --- Insertion ---------------------------------------------------- */

void insererHash(TableHash *t, Etudiant *e) {
    if (t == NULL || e == NULL) return;

    int idx = hacher(e->cne, TAILLE_HASH);

    /* Éviter d'insérer deux fois le même CNE dans la table */
    for (NoeudHash *c = t->cases[idx]; c != NULL; c = c->suivant) {
        if (strncmp(c->etudiant->cne, e->cne, MAX_CNE) == 0) {
            c->etudiant = e;
            return;
        }
    }

    NoeudHash *nouveau = (NoeudHash *)malloc(sizeof(NoeudHash));
    if (nouveau == NULL) {
        fprintf(stderr, "Erreur malloc : impossible d'inserer '%s' dans la table de hachage.\n",
                e->cne);
        return;
    }
    nouveau->etudiant = e;
    nouveau->suivant  = t->cases[idx];
    t->cases[idx]     = nouveau;
}

/* --- Recherche O(1) en moyenne ------------------------------------ */

Etudiant *rechercherParCNE(TableHash *t, const char *cne) {
    if (t == NULL || cne == NULL) return NULL;

    int idx = hacher(cne, TAILLE_HASH);
    for (NoeudHash *c = t->cases[idx]; c != NULL; c = c->suivant) {
        if (strncmp(c->etudiant->cne, cne, MAX_CNE) == 0) {
            return c->etudiant;
        }
    }
    return NULL;
}

/* --- Suppression -------------------------------------------------- */

void supprimerHash(TableHash *t, const char *cne) {
    if (t == NULL || cne == NULL) return;

    int idx = hacher(cne, TAILLE_HASH);
    NoeudHash *courant   = t->cases[idx];
    NoeudHash *precedent = NULL;

    while (courant != NULL) {
        if (strncmp(courant->etudiant->cne, cne, MAX_CNE) == 0) {
            if (precedent == NULL) t->cases[idx]      = courant->suivant;
            else                   precedent->suivant = courant->suivant;
            free(courant); /* libère le nœud de hachage, pas l'Etudiant */
            return;
        }
        precedent = courant;
        courant   = courant->suivant;
    }
}

/* --- Libération --------------------------------------------------- */

void libererHash(TableHash *t) {
    if (t == NULL) return;
    for (int i = 0; i < TAILLE_HASH; i++) {
        NoeudHash *courant = t->cases[i];
        while (courant != NULL) {
            NoeudHash *suiv = courant->suivant;
            free(courant);
            courant = suiv;
        }
        t->cases[i] = NULL;
    }
}
