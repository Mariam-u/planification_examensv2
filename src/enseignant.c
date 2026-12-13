/* enseignant.c — CRUD de la liste chaînée d'enseignants. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "enseignant.h"

/* --- Création ---------------------------------------------------- */

Enseignant *creerEnseignant(int id, const char *nom, const char *prenom) {
    Enseignant *e = (Enseignant *)malloc(sizeof(Enseignant));
    if (e == NULL) {
        fprintf(stderr, "Erreur malloc : impossible d'allouer un Enseignant.\n");
        return NULL;
    }
    e->id = id;
    strncpy(e->nom,    nom,    MAX_NOM - 1); e->nom[MAX_NOM    - 1] = '\0';
    strncpy(e->prenom, prenom, MAX_NOM - 1); e->prenom[MAX_NOM - 1] = '\0';
    e->nbSurveillances = 0;
    e->suivant         = NULL;
    return e;
}

/* --- Ajout en tête ----------------------------------------------- */

Enseignant *ajouterEnseignant(Enseignant *tete, Enseignant *nouveau) {
    if (nouveau == NULL) return tete;
    nouveau->suivant = tete;
    return nouveau;
}

/* --- Recherche ---------------------------------------------------- */

Enseignant *rechercherEnseignant(Enseignant *tete, int id) {
    for (Enseignant *c = tete; c != NULL; c = c->suivant)
        if (c->id == id) return c;
    return NULL;
}

/* --- Modification ------------------------------------------------- */

void modifierEnseignant(Enseignant *tete, int id,
                         const char *nom, const char *prenom) {
    Enseignant *e = rechercherEnseignant(tete, id);
    if (e == NULL) {
        fprintf(stderr, "Erreur : enseignant id=%d introuvable.\n", id);
        return;
    }
    strncpy(e->nom,    nom,    MAX_NOM - 1); e->nom[MAX_NOM    - 1] = '\0';
    strncpy(e->prenom, prenom, MAX_NOM - 1); e->prenom[MAX_NOM - 1] = '\0';
}

/* --- Suppression -------------------------------------------------- */

Enseignant *supprimerEnseignant(Enseignant *tete, int id) {
    Enseignant *courant   = tete;
    Enseignant *precedent = NULL;
    while (courant != NULL) {
        if (courant->id == id) {
            if (precedent == NULL) tete              = courant->suivant;
            else                   precedent->suivant = courant->suivant;
            free(courant);
            return tete;
        }
        precedent = courant;
        courant   = courant->suivant;
    }
    fprintf(stderr, "Avertissement : enseignant id=%d non trouve.\n", id);
    return tete;
}

/* --- Affichage ---------------------------------------------------- */

void afficherEnseignants(Enseignant *tete) {
    if (tete == NULL) {
        printf("  (aucun enseignant enregistre)\n");
        return;
    }
    printf("  %-4s  %-18s  %-18s  Surv.\n", "ID", "Nom", "Prenom");
    printf("  %-4s  %-18s  %-18s  -----\n",
           "----", "------------------", "------------------");
    for (Enseignant *c = tete; c != NULL; c = c->suivant)
        printf("  %-4d  %-18s  %-18s  %d\n",
               c->id, c->nom, c->prenom, c->nbSurveillances);
}

/* --- Libération --------------------------------------------------- */

void libererEnseignants(Enseignant *tete) {
    Enseignant *courant = tete;
    while (courant != NULL) {
        Enseignant *suiv = courant->suivant;
        free(courant);
        courant = suiv;
    }
}

/* --- Utilitaire --------------------------------------------------- */

int genererIdEnseignant(Enseignant *tete) {
    int max = 0;
    for (Enseignant *c = tete; c != NULL; c = c->suivant)
        if (c->id > max) max = c->id;
    return max + 1;
}
