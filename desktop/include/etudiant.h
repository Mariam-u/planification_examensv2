/* etudiant.h — Gestion CRUD des étudiants dans SQLite (liste chaînée). */
#ifndef ETUDIANT_H
#define ETUDIANT_H

#include <sqlite3.h>
#include "structures.h"

/* Normalise un CNE (supprime les espaces, met la lettre initiale en majuscule). */
void etudiant_normaliser_cne(char *cne);

/* Verifie le format CNE attendu : 1 lettre majuscule suivie de 7 ou 8 chiffres (ex: M1234567). */
int etudiant_cne_est_valide(const char *cne);

/* Ajoute un étudiant en base ; retourne le nouvel ID (> 0) ou -1 si erreur
 * (ex: CNE déjà existant ou champs invalides). */
int etudiant_ajouter(sqlite3 *db, const Etudiant *e, char *err, size_t err_len);

/* Met à jour l'étudiant identifié par e->id. Retourne 1 si succès, 0 sinon. */
int etudiant_modifier(sqlite3 *db, const Etudiant *e, char *err, size_t err_len);

/* Supprime l'étudiant id (et ses inscriptions en cascade). Retourne 1 si succès. */
int etudiant_supprimer(sqlite3 *db, int id);

/* Liste les étudiants (filtre texte optionnel sur CNE/nom/prénom,
 * filtre filière/niveau optionnels, tri_alpha = 1 pour ORDER BY nom, prenom). */
Etudiant *etudiant_lister(sqlite3 *db, const char *recherche,
                          const char *filiere, int niveau, int tri_alpha);

/* Recherche un étudiant par ID ou CNE exact ; retourne 1 si trouvé. */
int etudiant_trouver_par_id(sqlite3 *db, int id, Etudiant *out);
int etudiant_trouver_par_cne(sqlite3 *db, const char *cne, Etudiant *out);

/* Libère la liste chaînée retournée par etudiant_lister. */
void etudiant_liberer_liste(Etudiant *tete);

#endif /* ETUDIANT_H */
