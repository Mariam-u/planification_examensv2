/* module.c — CRUD de la liste chaînée de modules + gestion des inscriptions.
 * inscrireEtudiant() stocke une COPIE de l'étudiant (pas un pointeur partagé). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "module.h"

/* --- Création ---------------------------------------------------- */

Module *creerModule(int id, const char *nom, const char *filiere,
                     int semestre, int duree, int idEnseignant) {
    Module *m = (Module *)malloc(sizeof(Module));
    if (m == NULL) {
        fprintf(stderr, "Erreur malloc : impossible d'allouer un Module.\n");
        return NULL;
    }
    m->id = id;
    /* nom[50] : 49 caractères utiles */
    strncpy(m->nom,     nom,     49);           m->nom[49]                   = '\0';
    strncpy(m->filiere, filiere, MAX_FILIERE - 1);
    m->filiere[MAX_FILIERE - 1] = '\0';
    m->semestre     = semestre;
    m->duree        = duree;
    m->idEnseignant = idEnseignant;
    m->nbInscrits   = 0;
    m->inscrits     = NULL;
    m->suivant      = NULL;
    return m;
}

/* --- Ajout en tête ----------------------------------------------- */

Module *ajouterModule(Module *tete, Module *nouveau) {
    if (nouveau == NULL) return tete;
    nouveau->suivant = tete;
    return nouveau;
}

/* --- Recherche ---------------------------------------------------- */

Module *rechercherModule(Module *tete, int id) {
    for (Module *c = tete; c != NULL; c = c->suivant)
        if (c->id == id) return c;
    return NULL;
}

/* --- Modification ------------------------------------------------- */

void modifierModule(Module *tete, int id, const char *nom,
                     const char *filiere, int semestre, int duree,
                     int idEnseignant) {
    Module *m = rechercherModule(tete, id);
    if (m == NULL) {
        fprintf(stderr, "Erreur : module id=%d introuvable.\n", id);
        return;
    }
    strncpy(m->nom,     nom,     49);           m->nom[49]                   = '\0';
    strncpy(m->filiere, filiere, MAX_FILIERE - 1);
    m->filiere[MAX_FILIERE - 1] = '\0';
    m->semestre     = semestre;
    m->duree        = duree;
    m->idEnseignant = idEnseignant;
}

/* --- Suppression -------------------------------------------------- */

Module *supprimerModule(Module *tete, int id) {
    Module *courant   = tete;
    Module *precedent = NULL;
    while (courant != NULL) {
        if (courant->id == id) {
            if (precedent == NULL) tete              = courant->suivant;
            else                   precedent->suivant = courant->suivant;
            /* Libérer toutes les copies d'étudiants inscrits */
            Etudiant *e = courant->inscrits;
            while (e != NULL) {
                Etudiant *suiv = e->suivant;
                free(e);
                e = suiv;
            }
            free(courant);
            return tete;
        }
        precedent = courant;
        courant   = courant->suivant;
    }
    fprintf(stderr, "Avertissement : module id=%d non trouve.\n", id);
    return tete;
}

/* --- Inscriptions ------------------------------------------------- */

/* Ajoute une copie complète de *e dans la liste inscrits du module.
 * Contrat Manar : prototype figé. */
void inscrireEtudiant(Module *m, Etudiant *e) {
    if (m == NULL || e == NULL) return;
    Etudiant *copie = (Etudiant *)malloc(sizeof(Etudiant));
    if (copie == NULL) {
        fprintf(stderr, "Erreur malloc : impossible d'inscrire l'etudiant id=%d.\n", e->id);
        return;
    }
    *copie = *e;           /* copie bit à bit de toute la structure */
    copie->suivant = m->inscrits;
    m->inscrits    = copie;
    m->nbInscrits++;
}

/* Retire la copie de idEtudiant et décrémente nbInscrits.
 * Appelée par supprimerEtudiant() pour la suppression en cascade. */
void desinscrireEtudiant(Module *m, int idEtudiant) {
    if (m == NULL) return;
    Etudiant *courant   = m->inscrits;
    Etudiant *precedent = NULL;
    while (courant != NULL) {
        if (courant->id == idEtudiant) {
            if (precedent == NULL) m->inscrits        = courant->suivant;
            else                   precedent->suivant = courant->suivant;
            free(courant); /* libérer la copie, pas l'original */
            m->nbInscrits--;
            return;
        }
        precedent = courant;
        courant   = courant->suivant;
    }
    /* Étudiant absent de ce module : normal, pas d'erreur */
}

/* --- Affichage ---------------------------------------------------- */

void afficherModules(Module *tete) {
    if (tete == NULL) {
        printf("  (aucun module enregistre)\n");
        return;
    }
    printf("  %-4s  %-25s  %-8s  Sem  Duree  Ens  Inscrits\n",
           "ID", "Nom", "Filiere");
    printf("  %-4s  %-25s  %-8s  ---  -----  ---  --------\n",
           "----", "-------------------------", "--------");
    for (Module *m = tete; m != NULL; m = m->suivant)
        printf("  %-4d  %-25s  %-8s  %-3d  %-5d  %-3d  %d\n",
               m->id, m->nom, m->filiere, m->semestre,
               m->duree, m->idEnseignant, m->nbInscrits);
}

/* --- Libération --------------------------------------------------- */

void libererModules(Module *tete) {
    Module *courant = tete;
    while (courant != NULL) {
        /* Libérer la liste des copies d'étudiants inscrits */
        Etudiant *e = courant->inscrits;
        while (e != NULL) {
            Etudiant *suiv = e->suivant;
            free(e);
            e = suiv;
        }
        Module *suiv = courant->suivant;
        free(courant);
        courant = suiv;
    }
}

/* --- Utilitaire --------------------------------------------------- */

int genererIdModule(Module *tete) {
    int max = 0;
    for (Module *c = tete; c != NULL; c = c->suivant)
        if (c->id > max) max = c->id;
    return max + 1;
}
