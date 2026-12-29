/* auth.c — Authentification SQLite + hachage SHA-256 en C99 pur. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include "auth.h"
#include "surveillant.h"

/* ------------------------------------------------------------------ */
/*  Implémentation compacte SHA-256 (RFC 6234, C99 pur)               */
/* ------------------------------------------------------------------ */

#define ROTR32(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static const uint32_t K256[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

typedef struct Sha256Ctx {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t  data[64];
    size_t   datalen;
} Sha256Ctx;

static void sha256_transform(Sha256Ctx *ctx, const uint8_t data[64]) {
    uint32_t m[64];
    for (int i = 0, j = 0; i < 16; i++, j += 4) {
        m[i] = ((uint32_t)data[j] << 24) | ((uint32_t)data[j + 1] << 16) |
               ((uint32_t)data[j + 2] << 8) | (uint32_t)data[j + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROTR32(m[i - 15], 7) ^ ROTR32(m[i - 15], 18) ^ (m[i - 15] >> 3);
        uint32_t s1 = ROTR32(m[i - 2], 17) ^ ROTR32(m[i - 2], 19)  ^ (m[i - 2] >> 10);
        m[i] = m[i - 16] + s0 + m[i - 7] + s1;
    }

    uint32_t a = ctx->state[0], b = ctx->state[1], c = ctx->state[2], d = ctx->state[3];
    uint32_t e = ctx->state[4], f = ctx->state[5], g = ctx->state[6], h = ctx->state[7];

    for (int i = 0; i < 64; i++) {
        uint32_t S1  = ROTR32(e, 6) ^ ROTR32(e, 11) ^ ROTR32(e, 25);
        uint32_t ch  = (e & f) ^ ((~e) & g);
        uint32_t t1  = h + S1 + ch + K256[i] + m[i];
        uint32_t S0  = ROTR32(a, 2) ^ ROTR32(a, 13) ^ ROTR32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2  = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }

    ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += d;
    ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

static void sha256_init(Sha256Ctx *ctx) {
    ctx->datalen = 0;
    ctx->bitlen  = 0;
    ctx->state[0] = 0x6a09e667u; ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u; ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu; ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu; ctx->state[7] = 0x5be0cd19u;
}

static void sha256_update(Sha256Ctx *ctx, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        ctx->data[ctx->datalen++] = data[i];
        if (ctx->datalen == 64) {
            sha256_transform(ctx, ctx->data);
            ctx->bitlen += 512;
            ctx->datalen = 0;
        }
    }
}

static void sha256_final(Sha256Ctx *ctx, uint8_t hash[32]) {
    size_t i = ctx->datalen;
    if (ctx->datalen < 56) {
        ctx->data[i++] = 0x80;
        while (i < 56) ctx->data[i++] = 0x00;
    } else {
        ctx->data[i++] = 0x80;
        while (i < 64) ctx->data[i++] = 0x00;
        sha256_transform(ctx, ctx->data);
        memset(ctx->data, 0, 56);
    }
    ctx->bitlen += (uint64_t)ctx->datalen * 8u;
    for (int j = 0; j < 8; j++) {
        ctx->data[63 - j] = (uint8_t)((ctx->bitlen >> (j * 8)) & 0xffu);
    }
    sha256_transform(ctx, ctx->data);
    for (int j = 0; j < 8; j++) {
        hash[j * 4]     = (uint8_t)((ctx->state[j] >> 24) & 0xffu);
        hash[j * 4 + 1] = (uint8_t)((ctx->state[j] >> 16) & 0xffu);
        hash[j * 4 + 2] = (uint8_t)((ctx->state[j] >> 8)  & 0xffu);
        hash[j * 4 + 3] = (uint8_t)(ctx->state[j]         & 0xffu);
    }
}

static void hacher_mot_de_passe(const char *mdp, char hex_out[65]) {
    const char *sel = "ENSAH_EXAMENS_2027:";
    uint8_t digest[32];
    Sha256Ctx ctx;
    sha256_init(&ctx);
    sha256_update(&ctx, (const uint8_t *)sel, strlen(sel));
    sha256_update(&ctx, (const uint8_t *)mdp, strlen(mdp));
    sha256_final(&ctx, digest);
    for (int i = 0; i < 32; i++) {
        snprintf(hex_out + (i * 2), 3, "%02x", digest[i]);
    }
    hex_out[64] = '\0';
}

/* ------------------------------------------------------------------ */
/*  API SQLite Authentification                                       */
/* ------------------------------------------------------------------ */

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

void auth_synchroniser_etudiants(sqlite3 *db) {
    if (db == NULL) return;

    /* 1. Migrer d'eventuels anciens comptes ENSAH-* vers le nouveau CNE (Lettre + chiffres) */
    const char *sql_mig =
        "SELECT u.id, e.cne, e.nom, e.prenom "
        "FROM utilisateurs u "
        "JOIN etudiants e ON e.id = u.id_etudiant "
        "WHERE u.role = 'etudiant' AND u.username LIKE 'ENSAH-%' AND u.username != e.cne;";
    sqlite3_stmt *mst = NULL;
    if (sqlite3_prepare_v2(db, sql_mig, -1, &mst, NULL) == SQLITE_OK) {
        while (sqlite3_step(mst) == SQLITE_ROW) {
            int id_u           = sqlite3_column_int(mst, 0);
            const char *cne    = (const char *)sqlite3_column_text(mst, 1);
            const char *nom    = (const char *)sqlite3_column_text(mst, 2);
            const char *prenom = (const char *)sqlite3_column_text(mst, 3);
            if (cne == NULL || cne[0] == '\0') continue;

            char nom_aff[80];
            snprintf(nom_aff, sizeof(nom_aff), "%s %s",
                     prenom ? prenom : "", nom ? nom : "");
            const char *mdp_init = (strlen(cne) >= 4) ? cne : "etudiant123";
            char hash[65];
            hacher_mot_de_passe(mdp_init, hash);

            sqlite3_stmt *upd = NULL;
            if (sqlite3_prepare_v2(db,
                    "UPDATE OR IGNORE utilisateurs "
                    "SET username = ?, password_hash = ?, nom_affiche = ? "
                    "WHERE id = ?;",
                    -1, &upd, NULL) == SQLITE_OK) {
                sqlite3_bind_text(upd, 1, cne,     -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(upd, 2, hash,    -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(upd, 3, nom_aff, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int (upd, 4, id_u);
                sqlite3_step(upd);
                sqlite3_finalize(upd);
            }
        }
        sqlite3_finalize(mst);
    }

    /* 2. Creer un compte pour chaque etudiant qui n'en possede pas encore */
    const char *sql_sel =
        "SELECT e.id, e.cne, e.nom, e.prenom "
        "FROM etudiants e "
        "WHERE NOT EXISTS ("
        "  SELECT 1 FROM utilisateurs u WHERE u.id_etudiant = e.id OR LOWER(u.username) = LOWER(e.cne)"
        ");";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql_sel, -1, &st, NULL) != SQLITE_OK) return;

    while (sqlite3_step(st) == SQLITE_ROW) {
        int id_etu         = sqlite3_column_int(st, 0);
        const char *cne    = (const char *)sqlite3_column_text(st, 1);
        const char *nom    = (const char *)sqlite3_column_text(st, 2);
        const char *prenom = (const char *)sqlite3_column_text(st, 3);
        if (cne == NULL || cne[0] == '\0') continue;

        char nom_aff[80];
        snprintf(nom_aff, sizeof(nom_aff), "%s %s",
                 prenom ? prenom : "", nom ? nom : "");

        const char *mdp_init = (strlen(cne) >= 4) ? cne : "etudiant123";
        char hash[65];
        hacher_mot_de_passe(mdp_init, hash);

        sqlite3_stmt *ins = NULL;
        if (sqlite3_prepare_v2(db,
                "INSERT OR IGNORE INTO utilisateurs "
                "(username, password_hash, role, nom_affiche, id_etudiant) "
                "VALUES (?, ?, 'etudiant', ?, ?);",
                -1, &ins, NULL) == SQLITE_OK) {
            sqlite3_bind_text(ins, 1, cne,     -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins, 2, hash,    -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins, 3, nom_aff, -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (ins, 4, id_etu);
            sqlite3_step(ins);
            sqlite3_finalize(ins);
        }
    }
    sqlite3_finalize(st);
}

static int auth_code_surv_pris(sqlite3 *db, const char *code, int ignorer_surv_id) {
    sqlite3_stmt *st = NULL;
    int pris = 0;
    if (sqlite3_prepare_v2(db,
            "SELECT id FROM surveillants WHERE LOWER(code) = LOWER(?) AND id != ?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, code, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (st, 2, ignorer_surv_id);
        if (sqlite3_step(st) == SQLITE_ROW) pris = 1;
        sqlite3_finalize(st);
    }
    return pris;
}

void auth_synchroniser_surveillants(sqlite3 *db) {
    if (db == NULL) return;

    /* 1. S'assurer que chaque surveillant possede son code unique nom.prenom dans surveillants.code */
    sqlite3_stmt *sc_st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT id, COALESCE(code, ''), nom, prenom FROM surveillants ORDER BY id ASC;",
            -1, &sc_st, NULL) == SQLITE_OK) {
        while (sqlite3_step(sc_st) == SQLITE_ROW) {
            int id_surv        = sqlite3_column_int(sc_st, 0);
            const char *c_cur  = (const char *)sqlite3_column_text(sc_st, 1);
            const char *nom    = (const char *)sqlite3_column_text(sc_st, 2);
            const char *prenom = (const char *)sqlite3_column_text(sc_st, 3);
            if (c_cur != NULL && c_cur[0] != '\0') continue;

            char base[50], code_u[50];
            surveillant_generer_code(nom, prenom, base, sizeof(base));
            copier_str(code_u, base, sizeof(code_u));
            int suf = 2;
            while (auth_code_surv_pris(db, code_u, id_surv) && suf < 1000) {
                snprintf(code_u, sizeof(code_u), "%.44s%d", base, suf);
                suf++;
            }

            sqlite3_stmt *upd = NULL;
            if (sqlite3_prepare_v2(db,
                    "UPDATE surveillants SET code = ? WHERE id = ?;",
                    -1, &upd, NULL) == SQLITE_OK) {
                sqlite3_bind_text(upd, 1, code_u, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int (upd, 2, id_surv);
                sqlite3_step(upd);
                sqlite3_finalize(upd);
            }
        }
        sqlite3_finalize(sc_st);
    }

    /* 2. Migrer les anciens identifiants ('surv1', 'survN', ou email) vers nom.prenom */
    sqlite3_stmt *mig_st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT u.id, s.code, s.nom, s.prenom "
            "FROM utilisateurs u "
            "JOIN surveillants s ON s.id = u.id_surveillant "
            "WHERE u.role = 'surveillant' "
            "  AND s.code != '' "
            "  AND LOWER(u.username) != LOWER(s.code);",
            -1, &mig_st, NULL) == SQLITE_OK) {
        while (sqlite3_step(mig_st) == SQLITE_ROW) {
            int id_u           = sqlite3_column_int(mig_st, 0);
            const char *code   = (const char *)sqlite3_column_text(mig_st, 1);
            const char *nom    = (const char *)sqlite3_column_text(mig_st, 2);
            const char *prenom = (const char *)sqlite3_column_text(mig_st, 3);
            if (code == NULL || code[0] == '\0') continue;

            char nom_aff[80];
            snprintf(nom_aff, sizeof(nom_aff), "%s %s",
                     prenom ? prenom : "", nom ? nom : "");

            sqlite3_stmt *upd = NULL;
            if (sqlite3_prepare_v2(db,
                    "UPDATE OR IGNORE utilisateurs SET username = ?, nom_affiche = ? WHERE id = ?;",
                    -1, &upd, NULL) == SQLITE_OK) {
                sqlite3_bind_text(upd, 1, code,    -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(upd, 2, nom_aff, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int (upd, 3, id_u);
                sqlite3_step(upd);
                sqlite3_finalize(upd);
            }
        }
        sqlite3_finalize(mig_st);
    }

    /* 3. Provisionner un compte (username = code nom.prenom, mdp = surv123) pour les nouveaux */
    const char *sql_sel =
        "SELECT s.id, COALESCE(s.code, ''), s.nom, s.prenom "
        "FROM surveillants s "
        "WHERE NOT EXISTS ("
        "  SELECT 1 FROM utilisateurs u WHERE u.id_surveillant = s.id"
        ");";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql_sel, -1, &st, NULL) != SQLITE_OK) return;

    char hash_def[65];
    hacher_mot_de_passe("surv123", hash_def);

    while (sqlite3_step(st) == SQLITE_ROW) {
        int id_surv        = sqlite3_column_int(st, 0);
        const char *code   = (const char *)sqlite3_column_text(st, 1);
        const char *nom    = (const char *)sqlite3_column_text(st, 2);
        const char *prenom = (const char *)sqlite3_column_text(st, 3);

        char uname[50];
        if (code != NULL && code[0] != '\0') {
            copier_str(uname, code, sizeof(uname));
        } else {
            surveillant_generer_code(nom, prenom, uname, sizeof(uname));
        }

        char nom_aff[80];
        snprintf(nom_aff, sizeof(nom_aff), "%s %s",
                 prenom ? prenom : "", nom ? nom : "");

        sqlite3_stmt *ins = NULL;
        if (sqlite3_prepare_v2(db,
                "INSERT OR IGNORE INTO utilisateurs "
                "(username, password_hash, role, nom_affiche, id_surveillant) "
                "VALUES (?, ?, 'surveillant', ?, ?);",
                -1, &ins, NULL) == SQLITE_OK) {
            sqlite3_bind_text(ins, 1, uname,    -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins, 2, hash_def, -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins, 3, nom_aff,  -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (ins, 4, id_surv);
            sqlite3_step(ins);
            sqlite3_finalize(ins);
        }
    }
    sqlite3_finalize(st);
}

static void migrer_table_utilisateurs_si_besoin(sqlite3 *db) {
    /* Vérifie si la table utilisateurs existante autorise 'surveillant' et a id_surveillant */
    int besoin_migration = 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT sql FROM sqlite_master WHERE type='table' AND name='utilisateurs';",
            -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) {
            const char *sql_def = (const char *)sqlite3_column_text(st, 0);
            if (sql_def != NULL &&
                (strstr(sql_def, "surveillant") == NULL ||
                 strstr(sql_def, "id_surveillant") == NULL)) {
                besoin_migration = 1;
            }
        }
        sqlite3_finalize(st);
    }

    if (!besoin_migration) return;

    const char *sql_mig =
        "PRAGMA foreign_keys = OFF;"
        "BEGIN TRANSACTION;"
        "CREATE TABLE utilisateurs_new ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  username TEXT NOT NULL UNIQUE,"
        "  password_hash TEXT NOT NULL,"
        "  role TEXT NOT NULL CHECK(role IN ('admin', 'etudiant', 'surveillant')),"
        "  nom_affiche TEXT NOT NULL,"
        "  id_etudiant INTEGER DEFAULT NULL,"
        "  id_surveillant INTEGER DEFAULT NULL,"
        "  FOREIGN KEY (id_etudiant) REFERENCES etudiants(id) ON DELETE CASCADE,"
        "  FOREIGN KEY (id_surveillant) REFERENCES surveillants(id) ON DELETE CASCADE"
        ");"
        "INSERT INTO utilisateurs_new (id, username, password_hash, role, nom_affiche, id_etudiant) "
        "SELECT id, username, password_hash, role, nom_affiche, id_etudiant FROM utilisateurs;"
        "DROP TABLE utilisateurs;"
        "ALTER TABLE utilisateurs_new RENAME TO utilisateurs;"
        "COMMIT;"
        "PRAGMA foreign_keys = ON;";
    char *err = NULL;
    if (sqlite3_exec(db, sql_mig, NULL, NULL, &err) != SQLITE_OK) {
        sqlite3_free(err);
        sqlite3_exec(db, "ROLLBACK; PRAGMA foreign_keys = ON;", NULL, NULL, NULL);
    }
}

void auth_initialiser(sqlite3 *db) {
    if (db == NULL) return;

    const char *sql_tbl =
        "CREATE TABLE IF NOT EXISTS utilisateurs ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  username TEXT NOT NULL UNIQUE,"
        "  password_hash TEXT NOT NULL,"
        "  role TEXT NOT NULL CHECK(role IN ('admin', 'etudiant', 'surveillant')),"
        "  nom_affiche TEXT NOT NULL,"
        "  id_etudiant INTEGER DEFAULT NULL,"
        "  id_surveillant INTEGER DEFAULT NULL,"
        "  FOREIGN KEY (id_etudiant) REFERENCES etudiants(id) ON DELETE CASCADE,"
        "  FOREIGN KEY (id_surveillant) REFERENCES surveillants(id) ON DELETE CASCADE"
        ");";
    char *err = NULL;
    if (sqlite3_exec(db, sql_tbl, NULL, NULL, &err) != SQLITE_OK) {
        sqlite3_free(err);
        return;
    }

    migrer_table_utilisateurs_si_besoin(db);

    /* Créer le compte administrateur par défaut s'il n'existe aucun admin */
    int nb_admins = 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT COUNT(*) FROM utilisateurs WHERE role = 'admin';",
            -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) nb_admins = sqlite3_column_int(st, 0);
        sqlite3_finalize(st);
    }

    if (nb_admins == 0) {
        char hash[65];
        hacher_mot_de_passe("admin123", hash);
        sqlite3_stmt *ins = NULL;
        if (sqlite3_prepare_v2(db,
                "INSERT OR IGNORE INTO utilisateurs (username, password_hash, role, nom_affiche) "
                "VALUES ('admin', ?, 'admin', 'Administrateur ENSAH');",
                -1, &ins, NULL) == SQLITE_OK) {
            sqlite3_bind_text(ins, 1, hash, -1, SQLITE_TRANSIENT);
            sqlite3_step(ins);
            sqlite3_finalize(ins);
        }
    }

    /* Provisionner les comptes étudiants et surveillants */
    auth_synchroniser_etudiants(db);
    auth_synchroniser_surveillants(db);
}

static int auth_eq_icase(const char *a, const char *b) {
    if (a == NULL || b == NULL) return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return (*a == '\0' && *b == '\0');
}

int auth_connecter(sqlite3 *db, const char *username, const char *password,
                   Utilisateur *out, char *err, size_t err_len) {
    if (db == NULL || username == NULL || password == NULL) return 0;
    if (username[0] == '\0' || password[0] == '\0') {
        if (err) snprintf(err, err_len, "Veuillez saisir votre identifiant et votre mot de passe.");
        return 0;
    }

    /* S'assurer que tout étudiant ou surveillant ajouté récemment possède son compte */
    auth_synchroniser_etudiants(db);
    auth_synchroniser_surveillants(db);

    char hash_saisi[65];
    hacher_mot_de_passe(password, hash_saisi);

    /* Compatibilite comptes demo historiques :
     * - 'surv1' -> Karim Idrissi (idrissi.karim)
     * - 'ENSAH-GI-001' -> G1300101 (Yassine Berrada) */
    char alias_user[128];
    copier_str(alias_user, username, sizeof(alias_user));
    int est_alias_gi001 = auth_eq_icase(username, "ENSAH-GI-001");
    if (auth_eq_icase(username, "surv1")) {
        copier_str(alias_user, "idrissi.karim", sizeof(alias_user));
    } else if (est_alias_gi001) {
        copier_str(alias_user, "G1300101", sizeof(alias_user));
    }

    char hash_alias_gi[65];
    hash_alias_gi[0] = '\0';
    if (est_alias_gi001 && auth_eq_icase(password, "ENSAH-GI-001")) {
        hacher_mot_de_passe("G1300101", hash_alias_gi);
    }

    const char *sql =
        "SELECT u.id, u.username, u.password_hash, u.role, u.nom_affiche, "
        "       COALESCE(u.id_etudiant, 0), COALESCE(u.id_surveillant, 0) "
        "FROM utilisateurs u "
        "LEFT JOIN surveillants sv ON sv.id = u.id_surveillant "
        "WHERE LOWER(u.username) = LOWER(?) "
        "   OR LOWER(u.username) = LOWER(?) "
        "   OR (u.role = 'surveillant' AND ("
        "       LOWER(COALESCE(sv.code, '')) = LOWER(?) "
        "    OR LOWER(COALESCE(sv.email, '')) = LOWER(?) "
        "    OR LOWER(REPLACE(COALESCE(sv.prenom, ''), ' ', '') || '.' || REPLACE(COALESCE(sv.nom, ''), ' ', '')) = LOWER(?)"
        "   ));";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur SQLite authentification.");
        return 0;
    }
    sqlite3_bind_text(st, 1, username,   -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, alias_user, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, alias_user, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, username,   -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 5, alias_user, -1, SQLITE_TRANSIENT);

    int ok = 0;
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *hash_db = (const char *)sqlite3_column_text(st, 2);
        const char *role_s  = (const char *)sqlite3_column_text(st, 3);
        int match = (hash_db != NULL && strcmp(hash_db, hash_saisi) == 0);
        if (!match && hash_db != NULL && hash_alias_gi[0] != '\0' &&
            strcmp(hash_db, hash_alias_gi) == 0) {
            match = 1;
        }
        if (match) {
            if (out != NULL) {
                memset(out, 0, sizeof(*out));
                out->id = sqlite3_column_int(st, 0);
                copier_str(out->username,    (const char *)sqlite3_column_text(st, 1), sizeof(out->username));
                copier_str(out->nom_affiche, (const char *)sqlite3_column_text(st, 4), sizeof(out->nom_affiche));
                out->id_etudiant    = sqlite3_column_int(st, 5);
                out->id_surveillant = sqlite3_column_int(st, 6);
                if (role_s && strcmp(role_s, "admin") == 0)            out->role = ROLE_ADMIN;
                else if (role_s && strcmp(role_s, "etudiant") == 0)    out->role = ROLE_ETUDIANT;
                else if (role_s && strcmp(role_s, "surveillant") == 0) out->role = ROLE_SURVEILLANT;
                else                                                   out->role = ROLE_INCONNU;
            }
            ok = 1;
            break;
        }
    }
    sqlite3_finalize(st);

    if (!ok && err != NULL) {
        snprintf(err, err_len, "Identifiant ou mot de passe incorrect.");
    }
    return ok;
}

int auth_changer_mot_de_passe(sqlite3 *db, int id_user,
                                const char *ancien_mdp, const char *nouveau_mdp,
                                char *err, size_t err_len) {
    if (db == NULL || id_user <= 0 || ancien_mdp == NULL || nouveau_mdp == NULL) return 0;
    if (strlen(nouveau_mdp) < 4) {
        if (err) snprintf(err, err_len, "Le nouveau mot de passe doit contenir au moins 4 caractères.");
        return 0;
    }

    char hash_ancien[65], hash_nouveau[65];
    hacher_mot_de_passe(ancien_mdp, hash_ancien);
    hacher_mot_de_passe(nouveau_mdp, hash_nouveau);

    sqlite3_stmt *st = NULL;
    int valide = 0;
    if (sqlite3_prepare_v2(db,
            "SELECT password_hash FROM utilisateurs WHERE id = ?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, id_user);
        if (sqlite3_step(st) == SQLITE_ROW) {
            const char *h = (const char *)sqlite3_column_text(st, 0);
            if (h != NULL && strcmp(h, hash_ancien) == 0) valide = 1;
        }
        sqlite3_finalize(st);
    }

    if (!valide) {
        if (err) snprintf(err, err_len, "L'ancien mot de passe est incorrect.");
        return 0;
    }

    sqlite3_stmt *upd = NULL;
    if (sqlite3_prepare_v2(db,
            "UPDATE utilisateurs SET password_hash = ? WHERE id = ?;",
            -1, &upd, NULL) != SQLITE_OK) {
        if (err) snprintf(err, err_len, "Erreur de mise à jour du mot de passe.");
        return 0;
    }
    sqlite3_bind_text(upd, 1, hash_nouveau, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (upd, 2, id_user);
    int ok = (sqlite3_step(upd) == SQLITE_DONE && sqlite3_changes(db) > 0);
    sqlite3_finalize(upd);
    return ok;
}
