/* surveillant.c — Gestion CRUD SQLite des surveillants. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "surveillant.h"

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

int surveillant_ajouter(sqlite3 *db, const Surveillant *s, char *err, size_t err_len) {
    if (db == NULL || s == NULL) return -1;
    if (s->nom[0] == '\0' || s->prenom[0] == '\0') {
        if (err) snprintf(err, err_len, "Le nom et le prenom du surveillant sont obligatoires.");
        return -1;
    }

    const char *sql =
        "INSERT INTO surveillants (nom, prenom, email) VALUES (?, ?, ?);";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_text(st, 1, s->nom,    -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, s->prenom, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, s->email,  -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) snprintf(err, err_len, "Echec ajout surveillant : %s", sqlite3_errmsg(db));
        return -1;
    }
    return (int)sqlite3_last_insert_rowid(db);
}

int surveillant_modifier(sqlite3 *db, const Surveillant *s, char *err, size_t err_len) {
    if (db == NULL || s == NULL || s->id <= 0) return 0;
    if (s->nom[0] == '\0' || s->prenom[0] == '\0') {
        if (err) snprintf(err, err_len, "Le nom et le prenom sont obligatoires.");
        return 0;
    }

    const char *sql =
        "UPDATE surveillants SET nom=?, prenom=?, email=? WHERE id=?;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_text(st, 1, s->nom,    -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, s->prenom, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, s->email,  -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 4, s->id);

    int rc = sqlite3_step(st);
    int ch = sqlite3_changes(db);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) snprintf(err, err_len, "Echec modification : %s", sqlite3_errmsg(db));
        return 0;
    }
    return ch > 0;
}

int surveillant_supprimer(sqlite3 *db, int id) {
    if (db == NULL || id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "DELETE FROM surveillants WHERE id=?;", -1, &st, NULL) != SQLITE_OK)
        return 0;
    sqlite3_bind_int(st, 1, id);
    int ok = (sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) > 0);
    sqlite3_finalize(st);
    return ok;
}

Surveillant *surveillant_lister(sqlite3 *db, const char *recherche) {
    if (db == NULL) return NULL;
    char motif[128] = "%";
    if (recherche != NULL && recherche[0] != '\0')
        snprintf(motif, sizeof(motif), "%%%s%%", recherche);

    const char *sql =
        "SELECT s.id, s.nom, s.prenom, s.email, "
        "  (SELECT COUNT(*) FROM examen_surveillants es WHERE es.id_surveillant = s.id) "
        "FROM surveillants s "
        "WHERE s.nom LIKE ? OR s.prenom LIKE ? OR s.email LIKE ? "
        "ORDER BY s.nom COLLATE NOCASE ASC, s.prenom COLLATE NOCASE ASC;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;
    sqlite3_bind_text(st, 1, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, motif, -1, SQLITE_TRANSIENT);

    Surveillant *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Surveillant *s = (Surveillant *)malloc(sizeof(Surveillant));
        if (s == NULL) break;
        s->id = sqlite3_column_int(st, 0);
        copier_str(s->nom,    (const char *)sqlite3_column_text(st, 1), MAX_NOM);
        copier_str(s->prenom, (const char *)sqlite3_column_text(st, 2), MAX_NOM);
        copier_str(s->email,  (const char *)sqlite3_column_text(st, 3), MAX_EMAIL);
        s->nb_surveillances = sqlite3_column_int(st, 4);
        s->suivant          = NULL;
        if (tete == NULL) { tete = s; fin = s; }
        else { fin->suivant = s; fin = s; }
    }
    sqlite3_finalize(st);
    return tete;
}

void surveillant_liberer_liste(Surveillant *tete) {
    while (tete != NULL) {
        Surveillant *suiv = tete->suivant;
        free(tete);
        tete = suiv;
    }
}
