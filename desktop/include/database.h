/* database.h — Gestion de la connexion SQLite, schéma et import initial. */
#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>
#include "structures.h"

/* Ouvre ou crée la base SQLite et initialise toutes les tables.
 * Retourne NULL en cas d'échec. */
sqlite3 *db_ouvrir(const char *chemin_db);

/* Ferme proprement la connexion SQLite. */
void db_fermer(sqlite3 *db);

/* Calcule les statistiques réelles pour le tableau de bord. */
DashboardStats db_obtenir_stats(sqlite3 *db);

/* Importe les données du projet console (dossier data/) dans SQLite.
 * Ignore les doublons et retourne le nombre total d'éléments importés,
 * ou -1 si le dossier est introuvable. */
int db_importer_dossier_texte(sqlite3 *db, const char *dossier_data,
                              char *resume, size_t taille_resume);

#endif /* DATABASE_H */
