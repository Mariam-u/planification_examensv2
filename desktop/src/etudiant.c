/* etudiant.c — Opérations CRUD SQLite pour les étudiants. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "etudiant.h"

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

void etudiant_normaliser_cne(char *cne) {
    if (cne == NULL) return;
    size_t len = strlen(cne);
    size_t deb = 0;
    while (deb < len && isspace((unsigned char)cne[deb])) deb++;
    if (deb > 0) memmove(cne, cne + deb, len - deb + 1);
    len = strlen(cne);
    while (len > 0 && isspace((unsigned char)cne[len - 1])) {
        cne[len - 1] = '\0';
        len--;
    }
    if (cne[0] != '\0' && isalpha((unsigned char)cne[0])) {
        cne[0] = (char)toupper((unsigned char)cne[0]);
    }
}

int etudiant_cne_est_valide(const char *cne) {
    if (cne == NULL) return 0;
    size_t len = strlen(cne);
    if (len != 8 && len != 9) return 0; /* 1 lettre majuscule + 7 ou 8 chiffres */
    if (cne[0] < 'A' || cne[0] > 'Z') return 0;
    for (size_t i = 1; i < len; i++) {
        if (!isdigit((unsigned char)cne[i])) return 0;
    }
    return 1;
}

static void remplir_depuis_stmt(sqlite3_stmt *st, Etudiant *e) {
    e->id     = sqlite3_column_int(st, 0);
    copier_str(e->cne,     (const char *)sqlite3_column_text(st, 1), MAX_CNE);
    copier_str(e->nom,     (const char *)sqlite3_column_text(st, 2), MAX_NOM);
    copier_str(e->prenom,  (const char *)sqlite3_column_text(st, 3), MAX_NOM);
    copier_str(e->filiere, (const char *)sqlite3_column_text(st, 4), MAX_FILIERE);
    e->niveau     = sqlite3_column_int(st, 5);
    e->est_fictif = sqlite3_column_int(st, 6);
    e->suivant    = NULL;
}

static int cne_existe_ailleurs(sqlite3 *db, const char *cne, int ignorer_id) {
    sqlite3_stmt *st = NULL;
    int existe = 0;
    if (sqlite3_prepare_v2(db,
            "SELECT id FROM etudiants WHERE LOWER(cne) = LOWER(?) AND id != ?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, cne, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (st, 2, ignorer_id);
        if (sqlite3_step(st) == SQLITE_ROW) existe = 1;
        sqlite3_finalize(st);
    }
    return existe;
}

int etudiant_ajouter(sqlite3 *db, const Etudiant *e, char *err, size_t err_len) {
    if (db == NULL || e == NULL) return -1;
    char cne_norm[MAX_CNE];
    copier_str(cne_norm, e->cne, sizeof(cne_norm));
    etudiant_normaliser_cne(cne_norm);

    if (cne_norm[0] == '\0' || e->nom[0] == '\0' || e->prenom[0] == '\0' || e->filiere[0] == '\0') {
        if (err) snprintf(err, err_len, "Tous les champs (Numero/CNE, Nom, Prenom, Filiere) sont obligatoires.");
        return -1;
    }
    if (cne_existe_ailleurs(db, cne_norm, -1)) {
        if (err) snprintf(err, err_len, "Un etudiant avec le numero/CNE '%s' existe deja.", cne_norm);
        return -1;
    }

    const char *sql =
        "INSERT INTO etudiants (cne, nom, prenom, filiere, niveau, est_fictif) VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return -1;
    }

    sqlite3_bind_text(st, 1, cne_norm,   -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, e->nom,     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, e->prenom,  -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, e->filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 5, (e->niveau >= 1 && e->niveau <= 5) ? e->niveau : 1);
    sqlite3_bind_int (st, 6, e->est_fictif ? 1 : 0);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) {
            if (rc == SQLITE_CONSTRAINT)
                snprintf(err, err_len, "Un etudiant avec le CNE '%s' existe deja.", cne_norm);
            else
                snprintf(err, err_len, "Echec ajout etudiant : %s", sqlite3_errmsg(db));
        }
        return -1;
    }
    return (int)sqlite3_last_insert_rowid(db);
}

int etudiant_modifier(sqlite3 *db, const Etudiant *e, char *err, size_t err_len) {
    if (db == NULL || e == NULL || e->id <= 0) return 0;
    char cne_norm[MAX_CNE];
    copier_str(cne_norm, e->cne, sizeof(cne_norm));
    etudiant_normaliser_cne(cne_norm);

    if (cne_norm[0] == '\0' || e->nom[0] == '\0' || e->prenom[0] == '\0' || e->filiere[0] == '\0') {
        if (err) snprintf(err, err_len, "Tous les champs sont obligatoires.");
        return 0;
    }
    if (cne_existe_ailleurs(db, cne_norm, e->id)) {
        if (err) snprintf(err, err_len, "Le numero/CNE '%s' est deja utilise par un autre etudiant.", cne_norm);
        return 0;
    }

    const char *sql =
        "UPDATE etudiants SET cne=?, nom=?, prenom=?, filiere=?, niveau=?, est_fictif=0 WHERE id=?;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQL : %s", sqlite3_errmsg(db));
        return 0;
    }

    sqlite3_bind_text(st, 1, cne_norm,   -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, e->nom,     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, e->prenom,  -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, e->filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 5, (e->niveau >= 1 && e->niveau <= 5) ? e->niveau : 1);
    sqlite3_bind_int (st, 6, e->id);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        if (err) {
            if (rc == SQLITE_CONSTRAINT)
                snprintf(err, err_len, "Le CNE '%s' est deja utilise par un autre etudiant.", cne_norm);
            else
                snprintf(err, err_len, "Echec modification : %s", sqlite3_errmsg(db));
        }
        return 0;
    }
    return sqlite3_changes(db) > 0;
}

int etudiant_supprimer(sqlite3 *db, int id) {
    if (db == NULL || id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "DELETE FROM etudiants WHERE id=?;", -1, &st, NULL) != SQLITE_OK)
        return 0;
    sqlite3_bind_int(st, 1, id);
    int ok = (sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) > 0);
    sqlite3_finalize(st);
    return ok;
}

Etudiant *etudiant_lister(sqlite3 *db, const char *recherche,
                          const char *filiere, int niveau, int tri_alpha) {
    if (db == NULL) return NULL;

    char motif[128] = "%";
    if (recherche != NULL && recherche[0] != '\0')
        snprintf(motif, sizeof(motif), "%%%s%%", recherche);

    int filtrer_filiere = (filiere != NULL && filiere[0] != '\0' && strcmp(filiere, "Toutes") != 0);
    int filtrer_niveau  = (niveau > 0);

    char sql[512];
    snprintf(sql, sizeof(sql),
             "SELECT id, cne, nom, prenom, filiere, niveau, est_fictif FROM etudiants "
             "WHERE (cne LIKE ? OR nom LIKE ? OR prenom LIKE ?) "
             "%s %s ORDER BY %s;",
             filtrer_filiere ? "AND filiere = ?" : "",
             filtrer_niveau  ? "AND niveau = ?"  : "",
             tri_alpha       ? "nom COLLATE NOCASE ASC, prenom COLLATE NOCASE ASC" : "id ASC");

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;

    int idx = 1;
    sqlite3_bind_text(st, idx++, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, idx++, motif, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, idx++, motif, -1, SQLITE_TRANSIENT);
    if (filtrer_filiere) sqlite3_bind_text(st, idx++, filiere, -1, SQLITE_TRANSIENT);
    if (filtrer_niveau)  sqlite3_bind_int (st, idx++, niveau);

    Etudiant *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Etudiant *n = (Etudiant *)malloc(sizeof(Etudiant));
        if (n == NULL) break;
        remplir_depuis_stmt(st, n);
        if (tete == NULL) { tete = n; fin = n; }
        else { fin->suivant = n; fin = n; }
    }
    sqlite3_finalize(st);
    return tete;
}

int etudiant_trouver_par_id(sqlite3 *db, int id, Etudiant *out) {
    if (db == NULL || out == NULL) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT id, cne, nom, prenom, filiere, niveau, est_fictif FROM etudiants WHERE id=?;",
            -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, id);
    int found = 0;
    if (sqlite3_step(st) == SQLITE_ROW) {
        remplir_depuis_stmt(st, out);
        found = 1;
    }
    sqlite3_finalize(st);
    return found;
}

int etudiant_trouver_par_cne(sqlite3 *db, const char *cne, Etudiant *out) {
    if (db == NULL || cne == NULL || out == NULL) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT id, cne, nom, prenom, filiere, niveau, est_fictif FROM etudiants WHERE cne=?;",
            -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, cne, -1, SQLITE_TRANSIENT);
    int found = 0;
    if (sqlite3_step(st) == SQLITE_ROW) {
        remplir_depuis_stmt(st, out);
        found = 1;
    }
    sqlite3_finalize(st);
    return found;
}

void etudiant_liberer_liste(Etudiant *tete) {
    while (tete != NULL) {
        Etudiant *suiv = tete->suivant;
        free(tete);
        tete = suiv;
    }
}
