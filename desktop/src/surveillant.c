/* surveillant.c — Gestion CRUD SQLite des surveillants. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "surveillant.h"
#include "auth.h"

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

static size_t append_slug(char *dst, size_t pos, size_t max, const char *src) {
    if (src == NULL) return pos;
    for (size_t i = 0; src[i] != '\0' && pos + 1 < max; i++) {
        unsigned char c = (unsigned char)src[i];
        if (isalnum(c)) {
            dst[pos++] = (char)tolower(c);
        }
    }
    return pos;
}

void surveillant_generer_code(const char *nom, const char *prenom, char *out, size_t max) {
    if (out == NULL || max == 0) return;
    size_t pos = 0;
    pos = append_slug(out, pos, max, nom);
    if (pos > 0 && prenom != NULL && prenom[0] != '\0' && pos + 1 < max) {
        out[pos++] = '.';
    }
    pos = append_slug(out, pos, max, prenom);
    if (pos == 0) {
        copier_str(out, "surveillant", max);
        return;
    }
    out[pos] = '\0';
}

static int code_surv_existe(sqlite3 *db, const char *code, int ignorer_id) {
    sqlite3_stmt *st = NULL;
    int existe = 0;
    if (sqlite3_prepare_v2(db,
            "SELECT id FROM surveillants WHERE LOWER(code) = LOWER(?) AND id != ?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, code, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (st, 2, ignorer_id);
        if (sqlite3_step(st) == SQLITE_ROW) existe = 1;
        sqlite3_finalize(st);
    }
    return existe;
}

static void resoudre_code_unique(sqlite3 *db, const char *nom, const char *prenom,
                                 int ignorer_id, char *out, size_t max) {
    char base[MAX_NOM];
    surveillant_generer_code(nom, prenom, base, sizeof(base));
    copier_str(out, base, max);
    int suffix = 2;
    while (code_surv_existe(db, out, ignorer_id) && suffix < 1000) {
        snprintf(out, max, "%.44s%d", base, suffix);
        suffix++;
    }
}

int surveillant_ajouter(sqlite3 *db, const Surveillant *s, char *err, size_t err_len) {
    if (db == NULL || s == NULL) return -1;
    if (s->nom[0] == '\0' || s->prenom[0] == '\0') {
        if (err) snprintf(err, err_len, "Le nom et le prenom du surveillant sont obligatoires.");
        return -1;
    }

    char code[MAX_NOM];
    resoudre_code_unique(db, s->nom, s->prenom, -1, code, sizeof(code));

    const char *sql =
        "INSERT INTO surveillants (code, nom, prenom, email) VALUES (?, ?, ?, ?);";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_text(st, 1, code,      -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, s->nom,    -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, s->prenom, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, s->email,  -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) snprintf(err, err_len, "Echec ajout surveillant : %s", sqlite3_errmsg(db));
        return -1;
    }
    int new_id = (int)sqlite3_last_insert_rowid(db);
    auth_synchroniser_surveillants(db);
    return new_id;
}

int surveillant_modifier(sqlite3 *db, const Surveillant *s, char *err, size_t err_len) {
    if (db == NULL || s == NULL || s->id <= 0) return 0;
    if (s->nom[0] == '\0' || s->prenom[0] == '\0') {
        if (err) snprintf(err, err_len, "Le nom et le prenom sont obligatoires.");
        return 0;
    }

    char code[MAX_NOM];
    resoudre_code_unique(db, s->nom, s->prenom, s->id, code, sizeof(code));

    const char *sql =
        "UPDATE surveillants SET code=?, nom=?, prenom=?, email=? WHERE id=?;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_text(st, 1, code,      -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, s->nom,    -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, s->prenom, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, s->email,  -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 5, s->id);

    int rc = sqlite3_step(st);
    int ch = sqlite3_changes(db);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) snprintf(err, err_len, "Echec modification : %s", sqlite3_errmsg(db));
        return 0;
    }

    if (ch > 0) {
        char nom_aff[110];
        snprintf(nom_aff, sizeof(nom_aff), "%s %s", s->prenom, s->nom);
        sqlite3_stmt *ust = NULL;
        if (sqlite3_prepare_v2(db,
                "UPDATE utilisateurs SET username = ?, nom_affiche = ? "
                "WHERE id_surveillant = ? AND role = 'surveillant';",
                -1, &ust, NULL) == SQLITE_OK) {
            sqlite3_bind_text(ust, 1, code,    -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ust, 2, nom_aff, -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (ust, 3, s->id);
            sqlite3_step(ust);
            sqlite3_finalize(ust);
        }
        auth_synchroniser_surveillants(db);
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
        "SELECT s.id, COALESCE(s.code, ''), s.nom, s.prenom, s.email, "
        "  (SELECT COUNT(*) FROM examen_surveillants es WHERE es.id_surveillant = s.id) "
        "FROM surveillants s "
        "WHERE s.code LIKE ? OR s.nom LIKE ? OR s.prenom LIKE ? OR s.email LIKE ? "
        "ORDER BY s.nom COLLATE NOCASE ASC, s.prenom COLLATE NOCASE ASC;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;
    sqlite3_bind_text(st, 1, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, motif, -1, SQLITE_TRANSIENT);

    Surveillant *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Surveillant *s = (Surveillant *)malloc(sizeof(Surveillant));
        if (s == NULL) break;
        s->id = sqlite3_column_int(st, 0);
        copier_str(s->code,   (const char *)sqlite3_column_text(st, 1), MAX_NOM);
        copier_str(s->nom,    (const char *)sqlite3_column_text(st, 2), MAX_NOM);
        copier_str(s->prenom, (const char *)sqlite3_column_text(st, 3), MAX_NOM);
        copier_str(s->email,  (const char *)sqlite3_column_text(st, 4), MAX_EMAIL);
        if (s->code[0] == '\0') {
            surveillant_generer_code(s->nom, s->prenom, s->code, MAX_NOM);
        }
        s->nb_surveillances = sqlite3_column_int(st, 5);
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
