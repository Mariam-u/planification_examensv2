/* database.c — Connexion SQLite, schéma relationnel et import depuis data/. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif
#include "database.h"
#include "etudiant.h"
#include "filiere.h"
#include "auth.h"
#include "module.h"
#include "salle.h"
#include "surveillant.h"

static const char *SCHEMA_SQL =
    "PRAGMA foreign_keys = ON;"
    "CREATE TABLE IF NOT EXISTS etudiants ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  cne TEXT NOT NULL UNIQUE,"
    "  nom TEXT NOT NULL,"
    "  prenom TEXT NOT NULL,"
    "  filiere TEXT NOT NULL,"
    "  niveau INTEGER NOT NULL CHECK(niveau >= 1 AND niveau <= 3),"
    "  est_fictif INTEGER NOT NULL DEFAULT 0"
    ");"
    "CREATE TABLE IF NOT EXISTS modules ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  nom TEXT NOT NULL,"
    "  filiere TEXT NOT NULL,"
    "  niveau INTEGER NOT NULL DEFAULT 1,"
    "  semestre INTEGER NOT NULL DEFAULT 1,"
    "  duree INTEGER NOT NULL DEFAULT 120"
    ");"
    "CREATE TABLE IF NOT EXISTS inscriptions ("
    "  id_etudiant INTEGER NOT NULL,"
    "  id_module INTEGER NOT NULL,"
    "  PRIMARY KEY (id_etudiant, id_module),"
    "  FOREIGN KEY (id_etudiant) REFERENCES etudiants(id) ON DELETE CASCADE,"
    "  FOREIGN KEY (id_module) REFERENCES modules(id) ON DELETE CASCADE"
    ");"
    "CREATE TABLE IF NOT EXISTS salles ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  nom TEXT NOT NULL UNIQUE,"
    "  capacite INTEGER NOT NULL CHECK(capacite > 0),"
    "  disponible INTEGER NOT NULL DEFAULT 1"
    ");"
    "CREATE TABLE IF NOT EXISTS surveillants ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  code TEXT NOT NULL DEFAULT '',"
    "  nom TEXT NOT NULL,"
    "  prenom TEXT NOT NULL,"
    "  email TEXT NOT NULL DEFAULT ''"
    ");"
    "CREATE TABLE IF NOT EXISTS examens ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  id_module INTEGER NOT NULL,"
    "  id_salle INTEGER NOT NULL,"
    "  date_exam TEXT NOT NULL,"
    "  heure_debut TEXT NOT NULL,"
    "  heure_fin TEXT NOT NULL,"
    "  FOREIGN KEY (id_module) REFERENCES modules(id) ON DELETE CASCADE,"
    "  FOREIGN KEY (id_salle) REFERENCES salles(id) ON DELETE RESTRICT"
    ");"
    "CREATE TABLE IF NOT EXISTS examen_surveillants ("
    "  id_examen INTEGER NOT NULL,"
    "  id_surveillant INTEGER NOT NULL,"
    "  PRIMARY KEY (id_examen, id_surveillant),"
    "  FOREIGN KEY (id_examen) REFERENCES examens(id) ON DELETE CASCADE,"
    "  FOREIGN KEY (id_surveillant) REFERENCES surveillants(id) ON DELETE CASCADE"
    ");";

static void assurer_dossier_parent(const char *chemin_db) {
    char buf[512];
    strncpy(buf, chemin_db, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    for (size_t i = 0; buf[i] != '\0'; i++) {
        if (buf[i] == '/' || buf[i] == '\\') {
            char old = buf[i];
            buf[i] = '\0';
            if (buf[0] != '\0') (void)MKDIR(buf);
            buf[i] = old;
        }
    }
}

sqlite3 *db_ouvrir(const char *chemin_db) {
    if (chemin_db == NULL) return NULL;
    assurer_dossier_parent(chemin_db);

    sqlite3 *db = NULL;
    if (sqlite3_open(chemin_db, &db) != SQLITE_OK) {
        fprintf(stderr, "Erreur SQLite ouverture '%s' : %s\n",
                chemin_db, db ? sqlite3_errmsg(db) : "memoire insuffisante");
        if (db) sqlite3_close(db);
        return NULL;
    }

    char *err = NULL;
    if (sqlite3_exec(db, SCHEMA_SQL, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "Erreur SQLite schema : %s\n", err ? err : "inconnue");
        sqlite3_free(err);
        sqlite3_close(db);
        return NULL;
    }

    /* Migration douce si la base existait avant l'ajout de est_fictif ou code surveillant */
    sqlite3_exec(db, "ALTER TABLE etudiants ADD COLUMN est_fictif INTEGER NOT NULL DEFAULT 0;",
                 NULL, NULL, NULL);
    sqlite3_exec(db, "ALTER TABLE surveillants ADD COLUMN code TEXT NOT NULL DEFAULT '';",
                 NULL, NULL, NULL);

    /* Initialiser les 7 filieres ENSAH et leurs listes dediees */
    filiere_initialiser_ensah(db);
    /* Initialiser la table utilisateurs et le compte admin par defaut */
    auth_initialiser(db);
    return db;
}

void db_fermer(sqlite3 *db) {
    if (db != NULL) sqlite3_close(db);
}

static int executer_count(sqlite3 *db, const char *sql) {
    sqlite3_stmt *stmt = NULL;
    int val = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            val = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return val;
}

DashboardStats db_obtenir_stats(sqlite3 *db) {
    DashboardStats st;
    memset(&st, 0, sizeof(st));
    if (db == NULL) return st;

    st.total_etudiants    = executer_count(db, "SELECT COUNT(*) FROM etudiants;");
    st.total_modules      = executer_count(db, "SELECT COUNT(*) FROM modules;");
    st.total_examens      = executer_count(db, "SELECT COUNT(*) FROM examens;");
    st.total_salles       = executer_count(db, "SELECT COUNT(*) FROM salles;");
    st.salles_disponibles = executer_count(db, "SELECT COUNT(*) FROM salles WHERE disponible = 1;");
    st.examens_a_venir    = executer_count(db,
        "SELECT COUNT(*) FROM examens WHERE date_exam >= date('now', 'localtime');");
    return st;
}

/* ------------------------------------------------------------------ */
/*  Import depuis le projet console (dossier data/, séparateur ';')     */
/* ------------------------------------------------------------------ */

static void nettoyer_ligne(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[n - 1] = '\0';
        n--;
    }
}

static int decouper_semicolon(char *ligne, char *champs[], int max_c) {
    int count = 0;
    char *deb = ligne;
    char *sep;
    while ((sep = strchr(deb, ';')) != NULL) {
        if (count >= max_c - 1) return -1;
        *sep = '\0';
        champs[count++] = deb;
        deb = sep + 1;
    }
    if (count >= max_c) return -1;
    champs[count++] = deb;
    return count;
}

static int parse_int_strict(const char *s, int *out) {
    char *fin = NULL;
    long v;
    if (s == NULL || s[0] == '\0') return 0;
    errno = 0;
    v = strtol(s, &fin, 10);
    if (errno != 0 || fin == s || *fin != '\0' || v < INT_MIN || v > INT_MAX) return 0;
    *out = (int)v;
    return 1;
}

typedef struct IdMap {
    int old_id;
    int new_id;
} IdMap;

static int chercher_map(const IdMap *tab, int n, int old_id) {
    for (int i = 0; i < n; i++) {
        if (tab[i].old_id == old_id) return tab[i].new_id;
    }
    return -1;
}

int db_importer_dossier_texte(sqlite3 *db, const char *dossier_data,
                              char *resume, size_t taille_resume) {
    if (db == NULL || dossier_data == NULL) return -1;

    char path[512];
    char ligne[512];
    char err[256];
    int nb_etu = 0, nb_surv = 0, nb_mod = 0, nb_sal = 0, nb_ins = 0;

    IdMap map_etu[512];
    int n_map_etu = 0;
    IdMap map_mod[256];
    int n_map_mod = 0;

    /* 1. Étudiants */
    snprintf(path, sizeof(path), "%s/etudiants.txt", dossier_data);
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        if (resume && taille_resume > 0)
            snprintf(resume, taille_resume, "Dossier introuvable : %s", path);
        return -1;
    }
    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        nettoyer_ligne(ligne);
        if (ligne[0] == '\0') continue;
        char *c[6];
        int old_id, niv;
        if (decouper_semicolon(ligne, c, 6) == 6 &&
            parse_int_strict(c[0], &old_id) && parse_int_strict(c[5], &niv)) {
            Etudiant ex;
            int new_id = -1;
            if (etudiant_trouver_par_cne(db, c[1], &ex)) {
                new_id = ex.id;
            } else {
                Etudiant e;
                memset(&e, 0, sizeof(e));
                strncpy(e.cne,     c[1], MAX_CNE     - 1);
                strncpy(e.nom,     c[2], MAX_NOM     - 1);
                strncpy(e.prenom,  c[3], MAX_NOM     - 1);
                strncpy(e.filiere, c[4], MAX_FILIERE - 1);
                e.niveau = niv;
                new_id = etudiant_ajouter(db, &e, err, sizeof(err));
                if (new_id > 0) nb_etu++;
            }
            if (new_id > 0 && n_map_etu < 512) {
                map_etu[n_map_etu].old_id = old_id;
                map_etu[n_map_etu].new_id = new_id;
                n_map_etu++;
            }
        }
    }
    fclose(f);

    /* 2. Enseignants -> Surveillants */
    snprintf(path, sizeof(path), "%s/enseignants.txt", dossier_data);
    f = fopen(path, "r");
    if (f != NULL) {
        while (fgets(ligne, sizeof(ligne), f) != NULL) {
            nettoyer_ligne(ligne);
            if (ligne[0] == '\0') continue;
            char *c[3];
            int old_id;
            if (decouper_semicolon(ligne, c, 3) == 3 && parse_int_strict(c[0], &old_id)) {
                /* Vérifier doublon nom+prénom */
                sqlite3_stmt *st = NULL;
                int existe = 0;
                if (sqlite3_prepare_v2(db,
                        "SELECT id FROM surveillants WHERE nom=? AND prenom=?;",
                        -1, &st, NULL) == SQLITE_OK) {
                    sqlite3_bind_text(st, 1, c[1], -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(st, 2, c[2], -1, SQLITE_TRANSIENT);
                    if (sqlite3_step(st) == SQLITE_ROW) existe = 1;
                    sqlite3_finalize(st);
                }
                if (!existe) {
                    Surveillant s;
                    memset(&s, 0, sizeof(s));
                    strncpy(s.nom,    c[1], MAX_NOM - 1);
                    strncpy(s.prenom, c[2], MAX_NOM - 1);
                    snprintf(s.email, MAX_EMAIL, "%s.%s@ensah.ma", c[2], c[1]);
                    if (surveillant_ajouter(db, &s, err, sizeof(err)) > 0) nb_surv++;
                }
            }
        }
        fclose(f);
    }

    /* 3. Modules */
    snprintf(path, sizeof(path), "%s/modules.txt", dossier_data);
    f = fopen(path, "r");
    if (f != NULL) {
        while (fgets(ligne, sizeof(ligne), f) != NULL) {
            nettoyer_ligne(ligne);
            if (ligne[0] == '\0') continue;
            char *c[6];
            int old_id, sem, dur, ens;
            if (decouper_semicolon(ligne, c, 6) == 6 &&
                parse_int_strict(c[0], &old_id) &&
                parse_int_strict(c[3], &sem) &&
                parse_int_strict(c[4], &dur) &&
                parse_int_strict(c[5], &ens)) {
                int new_id = -1;
                sqlite3_stmt *st = NULL;
                if (sqlite3_prepare_v2(db,
                        "SELECT id FROM modules WHERE nom=? AND filiere=?;",
                        -1, &st, NULL) == SQLITE_OK) {
                    sqlite3_bind_text(st, 1, c[1], -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(st, 2, c[2], -1, SQLITE_TRANSIENT);
                    if (sqlite3_step(st) == SQLITE_ROW) new_id = sqlite3_column_int(st, 0);
                    sqlite3_finalize(st);
                }
                if (new_id < 0) {
                    Module m;
                    memset(&m, 0, sizeof(m));
                    strncpy(m.nom,     c[1], MAX_MODULE  - 1);
                    strncpy(m.filiere, c[2], MAX_FILIERE - 1);
                    m.semestre = sem;
                    m.niveau   = (sem >= 1 && sem <= 6) ? ((sem + 1) / 2) : 1;
                    m.duree    = dur;
                    new_id = module_ajouter(db, &m, err, sizeof(err));
                    if (new_id > 0) nb_mod++;
                }
                if (new_id > 0 && n_map_mod < 256) {
                    map_mod[n_map_mod].old_id = old_id;
                    map_mod[n_map_mod].new_id = new_id;
                    n_map_mod++;
                }
            }
        }
        fclose(f);
    }

    /* 4. Salles */
    snprintf(path, sizeof(path), "%s/salles.txt", dossier_data);
    f = fopen(path, "r");
    if (f != NULL) {
        while (fgets(ligne, sizeof(ligne), f) != NULL) {
            nettoyer_ligne(ligne);
            if (ligne[0] == '\0') continue;
            char *c[3];
            int old_id, cap;
            if (decouper_semicolon(ligne, c, 3) == 3 &&
                parse_int_strict(c[0], &old_id) &&
                parse_int_strict(c[2], &cap)) {
                Salle s;
                memset(&s, 0, sizeof(s));
                strncpy(s.nom, c[1], MAX_SALLE - 1);
                s.capacite   = cap;
                s.disponible = 1;
                if (salle_ajouter(db, &s, err, sizeof(err)) > 0) nb_sal++;
            }
        }
        fclose(f);
    }

    /* 5. Inscriptions */
    snprintf(path, sizeof(path), "%s/inscriptions.txt", dossier_data);
    f = fopen(path, "r");
    if (f != NULL) {
        while (fgets(ligne, sizeof(ligne), f) != NULL) {
            nettoyer_ligne(ligne);
            if (ligne[0] == '\0') continue;
            char *c[2];
            int old_e, old_m;
            if (decouper_semicolon(ligne, c, 2) == 2 &&
                parse_int_strict(c[0], &old_e) &&
                parse_int_strict(c[1], &old_m)) {
                int ne = chercher_map(map_etu, n_map_etu, old_e);
                int nm = chercher_map(map_mod, n_map_mod, old_m);
                if (ne > 0 && nm > 0) {
                    if (module_inscrire_etudiant(db, nm, ne) == 1) nb_ins++;
                }
            }
        }
        fclose(f);
    }

    int total = nb_etu + nb_surv + nb_mod + nb_sal + nb_ins;
    if (resume && taille_resume > 0) {
        snprintf(resume, taille_resume,
                 "Import terminé : %d étudiant(s), %d surveillant(s), %d module(s), %d salle(s), %d inscription(s).",
                 nb_etu, nb_surv, nb_mod, nb_sal, nb_ins);
    }
    return total;
}
