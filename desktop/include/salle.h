/* salle.h — Gestion CRUD des salles et vérification d'affectation. */
#ifndef SALLE_H
#define SALLE_H

#include <sqlite3.h>
#include "structures.h"

int salle_ajouter(sqlite3 *db, const Salle *s, char *err, size_t err_len);
int salle_modifier(sqlite3 *db, const Salle *s, char *err, size_t err_len);
int salle_supprimer(sqlite3 *db, int id, char *err, size_t err_len);

/* uniquement_dispo = 1 pour n'afficher que les salles marquées disponibles. */
Salle *salle_lister(sqlite3 *db, int uniquement_dispo);

void salle_liberer_liste(Salle *tete);

#endif /* SALLE_H */
