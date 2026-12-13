/* salle.h — Gestion CRUD d'un tableau dynamique de salles.
 * malloc/realloc : le pointeur retourné peut changer après chaque ajout. */
#ifndef SALLE_H
#define SALLE_H

#include "structures.h"

/* --- Ajout -------------------------------------------------------- */

/* Agrandit le tableau (realloc), remplit la nouvelle case, incrémente *nb.
 * Retourne le nouveau pointeur (peut être différent de tab). */
Salle *ajouterSalle(Salle *tab, int *nb, int id,
                     const char *nom, int capacite);

/* --- Recherche ---------------------------------------------------- */

/* Cherche par id ; retourne un pointeur dans le tableau ou NULL. */
Salle *rechercherSalle(Salle *tab, int nb, int id);

/* --- Modification ------------------------------------------------- */

/* Modifie la salle identifiée par id (cherche dans le tableau). */
void modifierSalle(Salle *tab, int nb, int id,
                   const char *nom, int capacite);

/* --- Suppression -------------------------------------------------- */

/* Compacte le tableau en écrasant la case supprimée, décrémente *nb.
 * Retourne le tableau (realloc éventuel). */
Salle *supprimerSalle(Salle *tab, int *nb, int id);

/* --- Affichage / libération --------------------------------------- */

void afficherSalles(Salle *tab, int nb);

/* Libère le tableau (simple free). */
void libererSalles(Salle *tab);

/* --- Utilitaire --------------------------------------------------- */

/* Retourne max(id existants) + 1, ou 1 si le tableau est vide. */
int genererIdSalle(Salle *tab, int nb);

#endif /* SALLE_H */
