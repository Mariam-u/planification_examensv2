/* creneau.h — Gestion CRUD d'un tableau dynamique de créneaux horaires. */
#ifndef CRENEAU_H
#define CRENEAU_H

#include "structures.h"

/* --- Ajout -------------------------------------------------------- */

/* Agrandit le tableau, remplit la nouvelle case, incrémente *nb.
 * Retourne le nouveau pointeur. */
Creneau *ajouterCreneau(Creneau *tab, int *nb, int id,
                          const char *date, const char *debut, const char *fin);

/* --- Recherche ---------------------------------------------------- */

/* Cherche par id ; retourne un pointeur dans le tableau ou NULL. */
Creneau *rechercherCreneau(Creneau *tab, int nb, int id);

/* --- Modification ------------------------------------------------- */

/* Modifie le créneau identifié par id. */
void modifierCreneau(Creneau *tab, int nb, int id,
                      const char *date, const char *debut, const char *fin);

/* --- Suppression -------------------------------------------------- */

/* Compacte le tableau, décrémente *nb. Retourne le tableau. */
Creneau *supprimerCreneau(Creneau *tab, int *nb, int id);

/* --- Affichage / libération --------------------------------------- */

void afficherCreneaux(Creneau *tab, int nb);

/* Libère le tableau (simple free). */
void libererCreneaux(Creneau *tab);

/* --- Utilitaire --------------------------------------------------- */

int genererIdCreneau(Creneau *tab, int nb);

#endif /* CRENEAU_H */
