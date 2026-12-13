/* module.c — CRUD SQLite des modules et gestion des inscriptions étudiantes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "module.h"

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

int module_ajouter(sqlite3 *db, const Module *m, char *err, size_t err_len) {
    if (db == NULL || m == NULL) return -1;
    if (m->nom[0] == '\0' || m->filiere[0] == '\0') {
        if (err) snprintf(err, err_len, "Le nom et la filiere du module sont obligatoires.");
        return -1;
    }

    const char *sql =
        "INSERT INTO modules (nom, filiere, niveau, semestre, duree) VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return -1;
    }

    sqlite3_bind_text(st, 1, m->nom,     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, m->filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 3, (m->niveau   >= 1 && m->niveau   <= 5)   ? m->niveau   : 1);
    sqlite3_bind_int (st, 4, (m->semestre >= 1 && m->semestre <= 6)   ? m->semestre : 1);
    sqlite3_bind_int (st, 5, (m->duree    >= 30)                      ? m->duree    : 120);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) snprintf(err, err_len, "Echec ajout module : %s", sqlite3_errmsg(db));
        return -1;
    }
    return (int)sqlite3_last_insert_rowid(db);
}

int module_modifier(sqlite3 *db, const Module *m, char *err, size_t err_len) {
    if (db == NULL || m == NULL || m->id <= 0) return 0;
    if (m->nom[0] == '\0' || m->filiere[0] == '\0') {
        if (err) snprintf(err, err_len, "Le nom et la filiere sont obligatoires.");
        return 0;
    }

    const char *sql =
        "UPDATE modules SET nom=?, filiere=?, niveau=?, semestre=?, duree=? WHERE id=?;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return 0;
    }

    sqlite3_bind_text(st, 1, m->nom,     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, m->filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 3, (m->niveau   >= 1 && m->niveau   <= 5) ? m->niveau   : 1);
    sqlite3_bind_int (st, 4, (m->semestre >= 1 && m->semestre <= 6) ? m->semestre : 1);
    sqlite3_bind_int (st, 5, (m->duree    >= 30)                    ? m->duree    : 120);
    sqlite3_bind_int (st, 6, m->id);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) snprintf(err, err_len, "Echec modification module : %s", sqlite3_errmsg(db));
        return 0;
    }
    return sqlite3_changes(db) > 0;
}

int module_supprimer(sqlite3 *db, int id) {
    if (db == NULL || id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "DELETE FROM modules WHERE id=?;", -1, &st, NULL) != SQLITE_OK)
        return 0;
    sqlite3_bind_int(st, 1, id);
    int ok = (sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) > 0);
    sqlite3_finalize(st);
    return ok;
}

Module *module_lister(sqlite3 *db, const char *recherche,
                      const char *filiere, int niveau) {
    if (db == NULL) return NULL;

    char motif[128] = "%";
    if (recherche != NULL && recherche[0] != '\0')
        snprintf(motif, sizeof(motif), "%%%s%%", recherche);

    int f_fil = (filiere != NULL && filiere[0] != '\0' && strcmp(filiere, "Toutes") != 0);
    int f_niv = (niveau > 0);

    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT m.id, m.nom, m.filiere, m.niveau, m.semestre, m.duree, "
             "  (SELECT COUNT(*) FROM inscriptions i WHERE i.id_module = m.id) AS nb_ins "
             "FROM modules m "
             "WHERE (m.nom LIKE ? OR m.filiere LIKE ?) %s %s "
             "ORDER BY m.filiere ASC, m.niveau ASC, m.nom ASC;",
             f_fil ? "AND m.filiere = ?" : "",
             f_niv ? "AND m.niveau = ?"  : "");

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;

    int idx = 1;
    sqlite3_bind_text(st, idx++, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, idx++, motif, -1, SQLITE_TRANSIENT);
    if (f_fil) sqlite3_bind_text(st, idx++, filiere, -1, SQLITE_TRANSIENT);
    if (f_niv) sqlite3_bind_int (st, idx++, niveau);

    Module *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Module *m = (Module *)malloc(sizeof(Module));
        if (m == NULL) break;
        m->id = sqlite3_column_int(st, 0);
        copier_str(m->nom,     (const char *)sqlite3_column_text(st, 1), MAX_MODULE);
        copier_str(m->filiere, (const char *)sqlite3_column_text(st, 2), MAX_FILIERE);
        m->niveau      = sqlite3_column_int(st, 3);
        m->semestre    = sqlite3_column_int(st, 4);
        m->duree       = sqlite3_column_int(st, 5);
        m->nb_inscrits = sqlite3_column_int(st, 6);
        m->suivant     = NULL;
        if (tete == NULL) { tete = m; fin = m; }
        else { fin->suivant = m; fin = m; }
    }
    sqlite3_finalize(st);
    return tete;
}

Etudiant *module_lister_inscrits(sqlite3 *db, int id_module) {
    if (db == NULL || id_module <= 0) return NULL;
    const char *sql =
        "SELECT e.id, e.cne, e.nom, e.prenom, e.filiere, e.niveau "
        "FROM etudiants e "
        "JOIN inscriptions i ON i.id_etudiant = e.id "
        "WHERE i.id_module = ? "
        "ORDER BY e.nom COLLATE NOCASE ASC, e.prenom COLLATE NOCASE ASC;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;
    sqlite3_bind_int(st, 1, id_module);

    Etudiant *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Etudiant *e = (Etudiant *)malloc(sizeof(Etudiant));
        if (e == NULL) break;
        e->id = sqlite3_column_int(st, 0);
        copier_str(e->cne,     (const char *)sqlite3_column_text(st, 1), MAX_CNE);
        copier_str(e->nom,     (const char *)sqlite3_column_text(st, 2), MAX_NOM);
        copier_str(e->prenom,  (const char *)sqlite3_column_text(st, 3), MAX_NOM);
        copier_str(e->filiere, (const char *)sqlite3_column_text(st, 4), MAX_FILIERE);
        e->niveau  = sqlite3_column_int(st, 5);
        e->suivant = NULL;
        if (tete == NULL) { tete = e; fin = e; }
        else { fin->suivant = e; fin = e; }
    }
    sqlite3_finalize(st);
    return tete;
}

int module_inscrire_etudiant(sqlite3 *db, int id_module, int id_etudiant) {
    if (db == NULL || id_module <= 0 || id_etudiant <= 0) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "INSERT OR IGNORE INTO inscriptions (id_etudiant, id_module) VALUES (?, ?);",
            -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, id_etudiant);
    sqlite3_bind_int(st, 2, id_module);
    int ok = (sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) > 0);
    sqlite3_finalize(st);
    return ok;
}

int module_desinscrire_etudiant(sqlite3 *db, int id_module, int id_etudiant) {
    if (db == NULL || id_module <= 0 || id_etudiant <= 0) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "DELETE FROM inscriptions WHERE id_etudiant=? AND id_module=?;",
            -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, id_etudiant);
    sqlite3_bind_int(st, 2, id_module);
    int ok = (sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) > 0);
    sqlite3_finalize(st);
    return ok;
}

int module_inscrire_promotion(sqlite3 *db, int id_module) {
    if (db == NULL || id_module <= 0) return 0;
    const char *sql =
        "INSERT OR IGNORE INTO inscriptions (id_etudiant, id_module) "
        "SELECT e.id, m.id FROM etudiants e, modules m "
        "WHERE m.id = ? AND e.filiere = m.filiere AND e.niveau = m.niveau;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, id_module);
    int ajoutes = 0;
    if (sqlite3_step(st) == SQLITE_DONE) ajoutes = sqlite3_changes(db);
    sqlite3_finalize(st);
    return ajoutes;
}

void module_liberer_liste(Module *tete) {
    while (tete != NULL) {
        Module *suiv = tete->suivant;
        free(tete);
        tete = suiv;
    }
}
