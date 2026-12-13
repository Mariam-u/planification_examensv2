/* salle.c — Gestion CRUD SQLite des salles d'examens. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "salle.h"

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

int salle_ajouter(sqlite3 *db, const Salle *s, char *err, size_t err_len) {
    if (db == NULL || s == NULL) return -1;
    if (s->nom[0] == '\0' || s->capacite <= 0) {
        if (err) snprintf(err, err_len, "Nom obligatoire et capacite strictement positive.");
        return -1;
    }

    const char *sql =
        "INSERT INTO salles (nom, capacite, disponible) VALUES (?, ?, ?);";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_text(st, 1, s->nom, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 2, s->capacite);
    sqlite3_bind_int (st, 3, s->disponible ? 1 : 0);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) {
            if (rc == SQLITE_CONSTRAINT)
                snprintf(err, err_len, "Une salle nommee '%s' existe deja.", s->nom);
            else
                snprintf(err, err_len, "Echec ajout salle : %s", sqlite3_errmsg(db));
        }
        return -1;
    }
    return (int)sqlite3_last_insert_rowid(db);
}

int salle_modifier(sqlite3 *db, const Salle *s, char *err, size_t err_len) {
    if (db == NULL || s == NULL || s->id <= 0) return 0;
    if (s->nom[0] == '\0' || s->capacite <= 0) {
        if (err) snprintf(err, err_len, "Nom obligatoire et capacite > 0.");
        return 0;
    }

    const char *sql =
        "UPDATE salles SET nom=?, capacite=?, disponible=? WHERE id=?;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_text(st, 1, s->nom, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 2, s->capacite);
    sqlite3_bind_int (st, 3, s->disponible ? 1 : 0);
    sqlite3_bind_int (st, 4, s->id);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) snprintf(err, err_len, "Echec modification salle : %s", sqlite3_errmsg(db));
        return 0;
    }
    return sqlite3_changes(db) > 0;
}

int salle_supprimer(sqlite3 *db, int id, char *err, size_t err_len) {
    if (db == NULL || id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "DELETE FROM salles WHERE id=?;", -1, &st, NULL) != SQLITE_OK)
        return 0;
    sqlite3_bind_int(st, 1, id);
    int rc = sqlite3_step(st);
    int ch = sqlite3_changes(db);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) {
            if (rc == SQLITE_CONSTRAINT)
                snprintf(err, err_len, "Impossible : cette salle est affectee a un ou plusieurs examens.");
            else
                snprintf(err, err_len, "Echec suppression salle : %s", sqlite3_errmsg(db));
        }
        return 0;
    }
    return ch > 0;
}

Salle *salle_lister(sqlite3 *db, int uniquement_dispo) {
    if (db == NULL) return NULL;
    const char *sql = uniquement_dispo
        ? "SELECT s.id, s.nom, s.capacite, s.disponible, "
          "  (SELECT COUNT(*) FROM examens e WHERE e.id_salle = s.id) "
          "FROM salles s WHERE s.disponible = 1 ORDER BY s.capacite DESC, s.nom ASC;"
        : "SELECT s.id, s.nom, s.capacite, s.disponible, "
          "  (SELECT COUNT(*) FROM examens e WHERE e.id_salle = s.id) "
          "FROM salles s ORDER BY s.nom ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;

    Salle *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Salle *s = (Salle *)malloc(sizeof(Salle));
        if (s == NULL) break;
        s->id = sqlite3_column_int(st, 0);
        copier_str(s->nom, (const char *)sqlite3_column_text(st, 1), MAX_SALLE);
        s->capacite   = sqlite3_column_int(st, 2);
        s->disponible = sqlite3_column_int(st, 3);
        s->nb_examens = sqlite3_column_int(st, 4);
        s->suivant    = NULL;
        if (tete == NULL) { tete = s; fin = s; }
        else { fin->suivant = s; fin = s; }
    }
    sqlite3_finalize(st);
    return tete;
}

void salle_liberer_liste(Salle *tete) {
    while (tete != NULL) {
        Salle *suiv = tete->suivant;
        free(tete);
        tete = suiv;
    }
}
