/* module.h — Gestion CRUD des modules et des inscriptions étudiantes. */
#ifndef MODULE_H
#define MODULE_H

#include <sqlite3.h>
#include "structures.h"

/* Ajoute un module ; retourne le nouvel ID ou -1 en cas d'erreur. */
int module_ajouter(sqlite3 *db, const Module *m, char *err, size_t err_len);

/* Modifie le module m->id ; retourne 1 si succès, 0 sinon. */
int module_modifier(sqlite3 *db, const Module *m, char *err, size_t err_len);

/* Supprime le module id (et ses inscriptions/examens associés via cascade). */
int module_supprimer(sqlite3 *db, int id);

/* Liste les modules (filtre texte/filière/niveau optionnels). */
Module *module_lister(sqlite3 *db, const char *recherche,
                      const char *filiere, int niveau);

/* Retourne la liste des étudiants inscrits à id_module. */
Etudiant *module_lister_inscrits(sqlite3 *db, int id_module);

/* Inscrit / désinscrit un étudiant à un module. */
int module_inscrire_etudiant(sqlite3 *db, int id_module, int id_etudiant);
int module_desinscrire_etudiant(sqlite3 *db, int id_module, int id_etudiant);

/* Inscrit tous les étudiants correspondant à la filière et au niveau du module.
 * Retourne le nombre de nouvelles inscriptions créées. */
int module_inscrire_promotion(sqlite3 *db, int id_module);

void module_liberer_liste(Module *tete);

#endif /* MODULE_H */
