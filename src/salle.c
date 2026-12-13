/* salle.c — CRUD d'un tableau dynamique de salles (malloc/realloc). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "salle.h"

/* --- Ajout ------------------------------------------------------- */

Salle *ajouterSalle(Salle *tab, int *nb, int id,
                     const char *nom, int capacite) {
    Salle *nouveau = (Salle *)realloc(tab, (size_t)(*nb + 1) * sizeof(Salle));
    if (nouveau == NULL) {
        fprintf(stderr, "Erreur realloc : impossible d'ajouter la salle.\n");
        return tab; /* ancien tableau intact */
    }
    nouveau[*nb].id = id;
    /* nom[20] : on copie au plus 19 caractères */
    strncpy(nouveau[*nb].nom, nom, 19); nouveau[*nb].nom[19] = '\0';
    nouveau[*nb].capacite = capacite;
    (*nb)++;
    return nouveau;
}

/* --- Recherche ---------------------------------------------------- */

Salle *rechercherSalle(Salle *tab, int nb, int id) {
    for (int i = 0; i < nb; i++)
        if (tab[i].id == id) return &tab[i];
    return NULL;
}

/* --- Modification ------------------------------------------------- */

void modifierSalle(Salle *tab, int nb, int id,
                   const char *nom, int capacite) {
    Salle *s = rechercherSalle(tab, nb, id);
    if (s == NULL) {
        fprintf(stderr, "Erreur : salle id=%d introuvable.\n", id);
        return;
    }
    strncpy(s->nom, nom, 19); s->nom[19] = '\0';
    s->capacite = capacite;
}

/* --- Suppression -------------------------------------------------- */

Salle *supprimerSalle(Salle *tab, int *nb, int id) {
    int idx = -1;
    for (int i = 0; i < *nb; i++)
        if (tab[i].id == id) { idx = i; break; }

    if (idx == -1) {
        fprintf(stderr, "Avertissement : salle id=%d non trouvee.\n", id);
        return tab;
    }
    /* Compacter : décaler les cases suivantes */
    for (int i = idx; i < *nb - 1; i++)
        tab[i] = tab[i + 1];
    (*nb)--;

    if (*nb == 0) { free(tab); return NULL; }

    /* Réduire le tableau ; si realloc échoue, l'ancien reste valide */
    Salle *reduit = (Salle *)realloc(tab, (size_t)(*nb) * sizeof(Salle));
    return (reduit != NULL) ? reduit : tab;
}

/* --- Affichage ---------------------------------------------------- */

void afficherSalles(Salle *tab, int nb) {
    if (nb == 0 || tab == NULL) {
        printf("  (aucune salle enregistree)\n");
        return;
    }
    printf("  %-4s  %-18s  Capacite\n", "ID", "Nom");
    printf("  %-4s  %-18s  --------\n", "----", "------------------");
    for (int i = 0; i < nb; i++)
        printf("  %-4d  %-18s  %d\n", tab[i].id, tab[i].nom, tab[i].capacite);
}

/* --- Libération --------------------------------------------------- */

void libererSalles(Salle *tab) {
    free(tab); /* tableau plat, un seul free */
}

/* --- Utilitaire --------------------------------------------------- */

int genererIdSalle(Salle *tab, int nb) {
    int max = 0;
    for (int i = 0; i < nb; i++)
        if (tab[i].id > max) max = tab[i].id;
    return max + 1;
}
