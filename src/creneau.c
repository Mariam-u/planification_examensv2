/* creneau.c — CRUD d'un tableau dynamique de créneaux horaires. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "creneau.h"

/* --- Ajout ------------------------------------------------------- */

Creneau *ajouterCreneau(Creneau *tab, int *nb, int id,
                          const char *date, const char *debut, const char *fin) {
    Creneau *nouveau = (Creneau *)realloc(tab, (size_t)(*nb + 1) * sizeof(Creneau));
    if (nouveau == NULL) {
        fprintf(stderr, "Erreur realloc : impossible d'ajouter le creneau.\n");
        return tab;
    }
    nouveau[*nb].id = id;
    /* date[11] : JJ/MM/AAAA + '\0' → 10 caractères utiles */
    strncpy(nouveau[*nb].date,       date,  10); nouveau[*nb].date[10]      = '\0';
    /* heureDebut[6] et heureFin[6] : HH:MM + '\0' → 5 caractères utiles */
    strncpy(nouveau[*nb].heureDebut, debut,  5); nouveau[*nb].heureDebut[5] = '\0';
    strncpy(nouveau[*nb].heureFin,   fin,    5); nouveau[*nb].heureFin[5]   = '\0';
    (*nb)++;
    return nouveau;
}

/* --- Recherche ---------------------------------------------------- */

Creneau *rechercherCreneau(Creneau *tab, int nb, int id) {
    for (int i = 0; i < nb; i++)
        if (tab[i].id == id) return &tab[i];
    return NULL;
}

/* --- Modification ------------------------------------------------- */

void modifierCreneau(Creneau *tab, int nb, int id,
                      const char *date, const char *debut, const char *fin) {
    Creneau *c = rechercherCreneau(tab, nb, id);
    if (c == NULL) {
        fprintf(stderr, "Erreur : creneau id=%d introuvable.\n", id);
        return;
    }
    strncpy(c->date,       date,  10); c->date[10]      = '\0';
    strncpy(c->heureDebut, debut,  5); c->heureDebut[5] = '\0';
    strncpy(c->heureFin,   fin,    5); c->heureFin[5]   = '\0';
}

/* --- Suppression -------------------------------------------------- */

Creneau *supprimerCreneau(Creneau *tab, int *nb, int id) {
    int idx = -1;
    for (int i = 0; i < *nb; i++)
        if (tab[i].id == id) { idx = i; break; }

    if (idx == -1) {
        fprintf(stderr, "Avertissement : creneau id=%d non trouve.\n", id);
        return tab;
    }
    for (int i = idx; i < *nb - 1; i++)
        tab[i] = tab[i + 1];
    (*nb)--;

    if (*nb == 0) { free(tab); return NULL; }

    Creneau *reduit = (Creneau *)realloc(tab, (size_t)(*nb) * sizeof(Creneau));
    return (reduit != NULL) ? reduit : tab;
}

/* --- Affichage ---------------------------------------------------- */

void afficherCreneaux(Creneau *tab, int nb) {
    if (nb == 0 || tab == NULL) {
        printf("  (aucun creneau enregistre)\n");
        return;
    }
    printf("  %-4s  %-12s  %-7s  %-7s\n", "ID", "Date", "Debut", "Fin");
    printf("  %-4s  %-12s  %-7s  %-7s\n", "----", "------------", "-------", "-------");
    for (int i = 0; i < nb; i++)
        printf("  %-4d  %-12s  %-7s  %-7s\n",
               tab[i].id, tab[i].date, tab[i].heureDebut, tab[i].heureFin);
}

/* --- Libération --------------------------------------------------- */

void libererCreneaux(Creneau *tab) {
    free(tab);
}

/* --- Utilitaire --------------------------------------------------- */

int genererIdCreneau(Creneau *tab, int nb) {
    int max = 0;
    for (int i = 0; i < nb; i++)
        if (tab[i].id > max) max = tab[i].id;
    return max + 1;
}
