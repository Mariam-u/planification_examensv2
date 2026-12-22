/* surveillant.h — Gestion CRUD des surveillants. */
#ifndef SURVEILLANT_H
#define SURVEILLANT_H

#include <sqlite3.h>
#include "structures.h"

/* Génère un code/identifiant normalisé à partir du nom et prénom : nom.prenom (minuscules ASCII). */
void surveillant_generer_code(const char *nom, const char *prenom, char *out, size_t max);

int surveillant_ajouter(sqlite3 *db, const Surveillant *s, char *err, size_t err_len);
int surveillant_modifier(sqlite3 *db, const Surveillant *s, char *err, size_t err_len);
int surveillant_supprimer(sqlite3 *db, int id);

Surveillant *surveillant_lister(sqlite3 *db, const char *recherche);
void surveillant_liberer_liste(Surveillant *tete);

#endif /* SURVEILLANT_H */
