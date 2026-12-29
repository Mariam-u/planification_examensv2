/* filiere.c — 7 filières du cycle ingénieur ENSAH et listes dédiées par filière. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "filiere.h"
#include "etudiant.h"
#include "module.h"

typedef struct DefFiliere {
    const char *code;
    const char *nom_complet;
} DefFiliere;

static const DefFiliere FILIERES_ENSAH[NB_FILIERES_ENSAH] = {
    { "GI",   "Génie Informatique" },
    { "ID",   "Ingénierie des Données" },
    { "TDIA", "Transformation Digitale et Intelligence Artificielle" },
    { "GC",   "Génie Civil" },
    { "GEER", "Génie Énergétique et Énergies Renouvelables" },
    { "GEE",  "Génie de l'Eau et de l'Environnement" },
    { "GM",   "Génie Mécanique" }
};

/* Données fictives réalistes et distinctes pour chaque filière (5 étudiants / filière) */
typedef struct EtudiantSeed {
    const char *filiere;
    const char *ancien_cne;
    const char *numero;
    const char *nom;
    const char *prenom;
    int         niveau;
} EtudiantSeed;

static const EtudiantSeed SEEDS_FILIERES[] = {
    /* GI — Génie Informatique */
    { "GI",   "ENSAH-GI-001",   "G1300101", "Berrada",    "Yassine",  1 },
    { "GI",   "ENSAH-GI-002",   "G1300102", "El Amrani",  "Salma",    1 },
    { "GI",   "ENSAH-GI-003",   "G1300103", "Kettani",    "Othmane",  2 },
    { "GI",   "ENSAH-GI-004",   "G1300104", "Moussaoui",  "Hajar",    2 },
    { "GI",   "ENSAH-GI-005",   "G1300105", "Zemmouri",   "Ayoub",    3 },
    /* ID — Ingénierie des Données */
    { "ID",   "ENSAH-ID-001",   "D1300201", "Bencheikh",  "Imane",    1 },
    { "ID",   "ENSAH-ID-002",   "D1300202", "Chakir",     "Hamza",    1 },
    { "ID",   "ENSAH-ID-003",   "D1300203", "El Fadili",  "Kenza",    2 },
    { "ID",   "ENSAH-ID-004",   "D1300204", "Lahlou",     "Anas",     2 },
    { "ID",   "ENSAH-ID-005",   "D1300205", "Sefrioui",   "Meriem",   3 },
    /* TDIA — Transformation Digitale et Intelligence Artificielle */
    { "TDIA", "ENSAH-TDIA-001", "T1300301", "Ait Ali",    "Nabil",    1 },
    { "TDIA", "ENSAH-TDIA-002", "T1300302", "Belkadi",    "Yasmine",  1 },
    { "TDIA", "ENSAH-TDIA-003", "T1300303", "El Haddad",  "Soufiane", 2 },
    { "TDIA", "ENSAH-TDIA-004", "T1300304", "Kabbaj",     "Ghita",    2 },
    { "TDIA", "ENSAH-TDIA-005", "T1300305", "Tounsi",     "Walid",    3 },
    /* GC — Génie Civil */
    { "GC",   "ENSAH-GC-001",   "C1300401", "Bennouna",   "Reda",     1 },
    { "GC",   "ENSAH-GC-002",   "C1300402", "El Idrissi", "Asmae",    1 },
    { "GC",   "ENSAH-GC-003",   "C1300403", "Haddou",     "Zakaria",  2 },
    { "GC",   "ENSAH-GC-004",   "C1300404", "Mansouri",   "Chaimae",  2 },
    { "GC",   "ENSAH-GC-005",   "C1300405", "Rifi",       "Marouane", 3 },
    /* GEER — Génie Énergétique et Énergies Renouvelables */
    { "GEER", "ENSAH-GEER-001", "E1300501", "Amraoui",    "Ilyas",    1 },
    { "GEER", "ENSAH-GEER-002", "E1300502", "Bouali",     "Kawtar",   1 },
    { "GEER", "ENSAH-GEER-003", "E1300503", "El Khattabi","Adil",     2 },
    { "GEER", "ENSAH-GEER-004", "E1300504", "Naim",       "Siham",    2 },
    { "GEER", "ENSAH-GEER-005", "E1300505", "Zouhair",    "Mourad",   3 },
    /* GEE — Génie de l'Eau et de l'Environnement */
    { "GEE",  "ENSAH-GEE-001",  "H1300601", "Azizi",      "Noura",    1 },
    { "GEE",  "ENSAH-GEE-002",  "H1300602", "Bakkali",    "Ismail",   1 },
    { "GEE",  "ENSAH-GEE-003",  "H1300603", "El Ghazali", "Loubna",   2 },
    { "GEE",  "ENSAH-GEE-004",  "H1300604", "Jabri",      "Taha",     2 },
    { "GEE",  "ENSAH-GEE-005",  "H1300605", "Sabiri",     "Wissal",   3 },
    /* GM — Génie Mécanique */
    { "GM",   "ENSAH-GM-001",   "M1300701", "Abdelkrim",  "Saad",     1 },
    { "GM",   "ENSAH-GM-002",   "M1300702", "Boutaleb",   "Hind",     1 },
    { "GM",   "ENSAH-GM-003",   "M1300703", "El Ouali",   "Yassir",   2 },
    { "GM",   "ENSAH-GM-004",   "M1300704", "Kamal",      "Dounia",   2 },
    { "GM",   "ENSAH-GM-005",   "M1300705", "Ouali",      "Brahim",   3 }
};

/* 4 modules réalistes pour chacune des 7 filières ENSAH */
typedef struct ModuleSeed {
    const char *filiere;
    const char *nom;
    int         niveau;
    int         semestre;
    int         duree;
} ModuleSeed;

static const ModuleSeed SEEDS_MODULES[] = {
    /* GI — Génie Informatique */
    { "GI",   "Algorithmique et Structures de Données", 1, 1, 120 },
    { "GI",   "Architecture des Ordinateurs",           1, 2, 120 },
    { "GI",   "Systèmes d'Exploitation",                2, 3, 120 },
    { "GI",   "Génie Logiciel et Architecture",         3, 5, 120 },
    /* ID — Ingénierie des Données */
    { "ID",   "Bases de Données Avancées",              1, 1, 120 },
    { "ID",   "Entrepôts de Données et ETL",            1, 2, 120 },
    { "ID",   "Big Data et Calcul Distribué",           2, 3, 120 },
    { "ID",   "Data Mining et Visualisation",           3, 5, 120 },
    /* TDIA — Transformation Digitale & IA */
    { "TDIA", "Apprentissage Automatique (ML)",         1, 1, 120 },
    { "TDIA", "Deep Learning et Vision",                1, 2, 120 },
    { "TDIA", "Traitement du Langage Naturel",          2, 3, 120 },
    { "TDIA", "Cloud et Transformation Digitale",       3, 5, 120 },
    /* GC — Génie Civil */
    { "GC",   "Résistance des Matériaux (RDM)",         1, 1, 120 },
    { "GC",   "Béton Armé et Précontraint",             1, 2, 120 },
    { "GC",   "Géotechnique et Mécanique des Sols",     2, 3, 120 },
    { "GC",   "Ouvrages d'Art et Charpente",            3, 5, 120 },
    /* GEER — Génie Énergétique & Énergies Renouvelables */
    { "GEER", "Thermodynamique Appliquée",              1, 1, 120 },
    { "GEER", "Systèmes Photovoltaïques",               1, 2, 120 },
    { "GEER", "Énergie Éolienne et Hydraulique",        2, 3, 120 },
    { "GEER", "Efficacité Énergétique & Smart Grids",   3, 5, 120 },
    /* GEE — Génie de l'Eau et de l'Environnement */
    { "GEE",  "Hydrologie et Hydrogéologie",            1, 1, 120 },
    { "GEE",  "Hydraulique Urbaine et Réseaux",         1, 2, 120 },
    { "GEE",  "Traitement des Eaux Usées",              2, 3, 120 },
    { "GEE",  "Gestion des Déchets & Impact",           3, 5, 120 },
    /* GM — Génie Mécanique */
    { "GM",   "Mécanique des Milieux Continus",         1, 1, 120 },
    { "GM",   "Fabrication Mécanique et FAO",           1, 2, 120 },
    { "GM",   "Conception Assistée (CAO)",              2, 3, 120 },
    { "GM",   "Vibrations et Maintenance Ind.",         3, 5, 120 }
};

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

void filiere_initialiser_ensah(sqlite3 *db) {
    if (db == NULL) return;

    const char *sql_tbl =
        "CREATE TABLE IF NOT EXISTS filieres ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  code TEXT NOT NULL UNIQUE,"
        "  nom_complet TEXT NOT NULL"
        ");";
    char *err = NULL;
    if (sqlite3_exec(db, sql_tbl, NULL, NULL, &err) != SQLITE_OK) {
        sqlite3_free(err);
        return;
    }

    /* Enregistrer / mettre à jour les 7 filières officielles avec accents UTF-8 */
    for (int i = 0; i < NB_FILIERES_ENSAH; i++) {
        sqlite3_stmt *st = NULL;
        if (sqlite3_prepare_v2(db,
                "INSERT OR IGNORE INTO filieres (code, nom_complet) VALUES (?, ?);",
                -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_text(st, 1, FILIERES_ENSAH[i].code,        -1, SQLITE_STATIC);
            sqlite3_bind_text(st, 2, FILIERES_ENSAH[i].nom_complet, -1, SQLITE_STATIC);
            sqlite3_step(st);
            sqlite3_finalize(st);
        }
        sqlite3_stmt *upf = NULL;
        if (sqlite3_prepare_v2(db,
                "UPDATE filieres SET nom_complet = ? WHERE code = ?;",
                -1, &upf, NULL) == SQLITE_OK) {
            sqlite3_bind_text(upf, 1, FILIERES_ENSAH[i].nom_complet, -1, SQLITE_STATIC);
            sqlite3_bind_text(upf, 2, FILIERES_ENSAH[i].code,        -1, SQLITE_STATIC);
            sqlite3_step(upf);
            sqlite3_finalize(upf);
        }
    }

    /* Migration douce : convertir les anciens CNE ENSAH-<FIL>-NNN au format Lettre + 7 chiffres */
    int nb_seeds = (int)(sizeof(SEEDS_FILIERES) / sizeof(SEEDS_FILIERES[0]));
    for (int j = 0; j < nb_seeds; j++) {
        sqlite3_stmt *mig = NULL;
        if (sqlite3_prepare_v2(db,
                "UPDATE OR IGNORE etudiants SET cne = ? WHERE cne = ?;",
                -1, &mig, NULL) == SQLITE_OK) {
            sqlite3_bind_text(mig, 1, SEEDS_FILIERES[j].numero,     -1, SQLITE_STATIC);
            sqlite3_bind_text(mig, 2, SEEDS_FILIERES[j].ancien_cne, -1, SQLITE_STATIC);
            sqlite3_step(mig);
            sqlite3_finalize(mig);
        }
        sqlite3_stmt *inc = NULL;
        if (sqlite3_prepare_v2(db,
                "UPDATE incidents_examen SET cne_etudiant = ? WHERE cne_etudiant = ?;",
                -1, &inc, NULL) == SQLITE_OK) {
            sqlite3_bind_text(inc, 1, SEEDS_FILIERES[j].numero,     -1, SQLITE_STATIC);
            sqlite3_bind_text(inc, 2, SEEDS_FILIERES[j].ancien_cne, -1, SQLITE_STATIC);
            sqlite3_step(inc);
            sqlite3_finalize(inc);
        }
    }

    /* Pour chaque filière, si elle n'a encore aucun étudiant, créer sa propre liste initiale */
    for (int i = 0; i < NB_FILIERES_ENSAH; i++) {
        int nb = 0;
        sqlite3_stmt *st = NULL;
        if (sqlite3_prepare_v2(db,
                "SELECT COUNT(*) FROM etudiants WHERE filiere = ?;",
                -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_text(st, 1, FILIERES_ENSAH[i].code, -1, SQLITE_STATIC);
            if (sqlite3_step(st) == SQLITE_ROW) nb = sqlite3_column_int(st, 0);
            sqlite3_finalize(st);
        }

        if (nb == 0) {
            for (int j = 0; j < nb_seeds; j++) {
                if (strcmp(SEEDS_FILIERES[j].filiere, FILIERES_ENSAH[i].code) != 0)
                    continue;
                sqlite3_stmt *ins = NULL;
                if (sqlite3_prepare_v2(db,
                        "INSERT OR IGNORE INTO etudiants (cne, nom, prenom, filiere, niveau, est_fictif) "
                        "VALUES (?, ?, ?, ?, ?, 1);",
                        -1, &ins, NULL) == SQLITE_OK) {
                    sqlite3_bind_text(ins, 1, SEEDS_FILIERES[j].numero,  -1, SQLITE_STATIC);
                    sqlite3_bind_text(ins, 2, SEEDS_FILIERES[j].nom,     -1, SQLITE_STATIC);
                    sqlite3_bind_text(ins, 3, SEEDS_FILIERES[j].prenom,  -1, SQLITE_STATIC);
                    sqlite3_bind_text(ins, 4, SEEDS_FILIERES[j].filiere, -1, SQLITE_STATIC);
                    sqlite3_bind_int (ins, 5, SEEDS_FILIERES[j].niveau);
                    sqlite3_step(ins);
                    sqlite3_finalize(ins);
                }
            }
        }
    }

    /* Pour chaque filière, assurer 4 modules propres et inscrire la promotion */
    int nb_mod_seeds = (int)(sizeof(SEEDS_MODULES) / sizeof(SEEDS_MODULES[0]));
    for (int i = 0; i < NB_FILIERES_ENSAH; i++) {
        int nb_m = 0;
        sqlite3_stmt *stm = NULL;
        if (sqlite3_prepare_v2(db,
                "SELECT COUNT(*) FROM modules WHERE filiere = ?;",
                -1, &stm, NULL) == SQLITE_OK) {
            sqlite3_bind_text(stm, 1, FILIERES_ENSAH[i].code, -1, SQLITE_STATIC);
            if (sqlite3_step(stm) == SQLITE_ROW) nb_m = sqlite3_column_int(stm, 0);
            sqlite3_finalize(stm);
        }

        for (int j = 0; j < nb_mod_seeds && nb_m < 4; j++) {
            if (strcmp(SEEDS_MODULES[j].filiere, FILIERES_ENSAH[i].code) != 0)
                continue;

            int existe = 0;
            sqlite3_stmt *chk = NULL;
            if (sqlite3_prepare_v2(db,
                    "SELECT id FROM modules WHERE nom = ? AND filiere = ?;",
                    -1, &chk, NULL) == SQLITE_OK) {
                sqlite3_bind_text(chk, 1, SEEDS_MODULES[j].nom,     -1, SQLITE_STATIC);
                sqlite3_bind_text(chk, 2, SEEDS_MODULES[j].filiere, -1, SQLITE_STATIC);
                if (sqlite3_step(chk) == SQLITE_ROW) existe = 1;
                sqlite3_finalize(chk);
            }
            if (existe) continue;

            Module mod;
            memset(&mod, 0, sizeof(mod));
            copier_str(mod.nom,     SEEDS_MODULES[j].nom,     MAX_MODULE);
            copier_str(mod.filiere, SEEDS_MODULES[j].filiere, MAX_FILIERE);
            mod.niveau   = SEEDS_MODULES[j].niveau;
            mod.semestre = SEEDS_MODULES[j].semestre;
            mod.duree    = SEEDS_MODULES[j].duree;

            char err_m[128];
            int new_mod_id = module_ajouter(db, &mod, err_m, sizeof(err_m));
            if (new_mod_id > 0) {
                module_inscrire_promotion(db, new_mod_id);
                nb_m++;
            }
        }
    }
}

Etudiant *filiere_lister_etudiants(sqlite3 *db, const char *code_filiere,
                                   const char *recherche) {
    if (db == NULL || code_filiere == NULL || code_filiere[0] == '\0') return NULL;

    char motif[128] = "%";
    if (recherche != NULL && recherche[0] != '\0')
        snprintf(motif, sizeof(motif), "%%%s%%", recherche);

    const char *sql =
        "SELECT id, cne, nom, prenom, filiere, niveau, est_fictif "
        "FROM etudiants "
        "WHERE filiere = ? AND (cne LIKE ? OR nom LIKE ? OR prenom LIKE ?) "
        "ORDER BY nom COLLATE NOCASE ASC, prenom COLLATE NOCASE ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;
    sqlite3_bind_text(st, 1, code_filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, motif,        -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, motif,        -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, motif,        -1, SQLITE_TRANSIENT);

    Etudiant *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Etudiant *e = (Etudiant *)malloc(sizeof(Etudiant));
        if (e == NULL) break;
        e->id = sqlite3_column_int(st, 0);
        copier_str(e->cne,     (const char *)sqlite3_column_text(st, 1), MAX_CNE);
        copier_str(e->nom,     (const char *)sqlite3_column_text(st, 2), MAX_NOM);
        copier_str(e->prenom,  (const char *)sqlite3_column_text(st, 3), MAX_NOM);
        copier_str(e->filiere, (const char *)sqlite3_column_text(st, 4), MAX_FILIERE);
        e->niveau     = sqlite3_column_int(st, 5);
        e->est_fictif = sqlite3_column_int(st, 6);
        e->suivant    = NULL;
        if (tete == NULL) { tete = e; fin = e; }
        else { fin->suivant = e; fin = e; }
    }
    sqlite3_finalize(st);
    return tete;
}

Filiere *filiere_lister(sqlite3 *db, int charger_etudiants) {
    if (db == NULL) return NULL;

    const char *sql =
        "SELECT f.id, f.code, f.nom_complet, "
        "  (SELECT COUNT(*) FROM etudiants e WHERE e.filiere = f.code) "
        "FROM filieres f ORDER BY f.id ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;

    Filiere *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Filiere *f = (Filiere *)calloc(1, sizeof(Filiere));
        if (f == NULL) break;
        f->id = sqlite3_column_int(st, 0);
        copier_str(f->code,        (const char *)sqlite3_column_text(st, 1), MAX_FILIERE);
        copier_str(f->nom_complet, (const char *)sqlite3_column_text(st, 2), sizeof(f->nom_complet));
        f->nb_etudiants = sqlite3_column_int(st, 3);
        if (charger_etudiants)
            f->etudiants = filiere_lister_etudiants(db, f->code, NULL);
        if (tete == NULL) { tete = f; fin = f; }
        else { fin->suivant = f; fin = f; }
    }
    sqlite3_finalize(st);
    return tete;
}

int filiere_supprimer_fictifs(sqlite3 *db, const char *code_filiere) {
    if (db == NULL || code_filiere == NULL) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "DELETE FROM etudiants WHERE filiere = ? AND est_fictif = 1;",
            -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, code_filiere, -1, SQLITE_TRANSIENT);
    int suppr = 0;
    if (sqlite3_step(st) == SQLITE_DONE) suppr = sqlite3_changes(db);
    sqlite3_finalize(st);
    return suppr;
}

static void nettoyer_fin(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[n - 1] = '\0';
        n--;
    }
}

int filiere_importer_vrais_etudiants(sqlite3 *db, const char *code_filiere,
                                     const char *chemin_fichier,
                                     char *resume, size_t taille_resume) {
    if (db == NULL || code_filiere == NULL || chemin_fichier == NULL) return -1;
    FILE *fp = fopen(chemin_fichier, "r");
    if (fp == NULL) {
        if (resume) snprintf(resume, taille_resume,
                             "Impossible d'ouvrir '%s' (%s).", chemin_fichier, strerror(errno));
        return -1;
    }

    int suppr = filiere_supprimer_fictifs(db, code_filiere);
    int ajoutes = 0, ignores = 0;
    char ligne[512];
    char err[128];

    while (fgets(ligne, sizeof(ligne), fp) != NULL) {
        nettoyer_fin(ligne);
        if (ligne[0] == '\0') continue;

        /* Ignorer une éventuelle ligne d'en-tête CSV */
        if (strncmp(ligne, "cne;", 4) == 0 || strncmp(ligne, "CNE;", 4) == 0 ||
            strncmp(ligne, "numero;", 7) == 0)
            continue;

        char *champs[4] = { NULL, NULL, NULL, NULL };
        int n = 0;
        char *deb = ligne;
        char sep_char = (strchr(ligne, ';') != NULL) ? ';' : ',';
        char *sep;
        while ((sep = strchr(deb, sep_char)) != NULL && n < 3) {
            *sep = '\0';
            champs[n++] = deb;
            deb = sep + 1;
        }
        champs[n++] = deb;

        if (n < 3 || champs[0][0] == '\0' || champs[1][0] == '\0' || champs[2][0] == '\0') {
            ignores++;
            continue;
        }

        Etudiant e;
        memset(&e, 0, sizeof(e));
        copier_str(e.cne,     champs[0], MAX_CNE);
        copier_str(e.nom,     champs[1], MAX_NOM);
        copier_str(e.prenom,  champs[2], MAX_NOM);
        copier_str(e.filiere, code_filiere, MAX_FILIERE);
        e.niveau = (n >= 4 && atoi(champs[3]) >= 1 && atoi(champs[3]) <= 5) ? atoi(champs[3]) : 1;
        e.est_fictif = 0;

        if (etudiant_ajouter(db, &e, err, sizeof(err)) > 0) ajoutes++;
        else ignores++;
    }
    fclose(fp);

    if (resume) {
        snprintf(resume, taille_resume,
                 "%s : %d fictif(s) remplacés, %d vrai(s) étudiant(s) importés (%d ignorés).",
                 code_filiere, suppr, ajoutes, ignores);
    }
    return ajoutes;
}

void filiere_liberer_liste(Filiere *tete) {
    while (tete != NULL) {
        Filiere *suiv = tete->suivant;
        etudiant_liberer_liste(tete->etudiants);
        free(tete);
        tete = suiv;
    }
}
