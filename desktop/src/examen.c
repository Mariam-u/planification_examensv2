/* examen.c — Planification des examens, détection des 4 conflits,
 * génération automatique sans conflit, filtres et exports CSV / PDF. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <cairo.h>
#include <cairo-pdf.h>
#include "examen.h"
#include "module.h"
#include "salle.h"
#include "surveillant.h"

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

static void ajouter_ligne_rapport(char *rapport, size_t max, const char *ligne) {
    if (rapport == NULL || max == 0) return;
    size_t len = strlen(rapport);
    if (len >= max - 2) return;
    snprintf(rapport + len, max - len, "%s%s", (len > 0 ? "\n" : ""), ligne);
}

static int est_date_valide(const char *d) {
    if (d == NULL || strlen(d) != 10) return 0;
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            if (d[i] != '-') return 0;
        } else if (!isdigit((unsigned char)d[i])) {
            return 0;
        }
    }
    int mois = atoi(d + 5);
    int jour = atoi(d + 8);
    return (mois >= 1 && mois <= 12 && jour >= 1 && jour <= 31);
}

static int est_heure_valide(const char *h) {
    if (h == NULL || strlen(h) != 5 || h[2] != ':') return 0;
    if (!isdigit((unsigned char)h[0]) || !isdigit((unsigned char)h[1]) ||
        !isdigit((unsigned char)h[3]) || !isdigit((unsigned char)h[4])) return 0;
    int hh = (h[0] - '0') * 10 + (h[1] - '0');
    int mm = (h[3] - '0') * 10 + (h[4] - '0');
    return (hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59);
}

/* ------------------------------------------------------------------ */
/*  Détection automatique des conflits (4 règles)                     */
/* ------------------------------------------------------------------ */

int examen_verifier_conflits(sqlite3 *db, const Examen *ex, int ignorer_id,
                             char *rapport, size_t taille_rapport) {
    if (rapport && taille_rapport > 0) rapport[0] = '\0';
    if (db == NULL || ex == NULL) return 1;

    int conflits = 0;
    char buf[256];

    if (ex->id_module <= 0 || ex->id_salle <= 0) {
        ajouter_ligne_rapport(rapport, taille_rapport,
                              "- Veuillez sélectionner un module et une salle.");
        return 1;
    }
    if (!est_date_valide(ex->date_exam)) {
        ajouter_ligne_rapport(rapport, taille_rapport,
                              "- Format de date invalide (attendu : AAAA-MM-JJ).");
        return 1;
    }
    if (!est_heure_valide(ex->heure_debut) || !est_heure_valide(ex->heure_fin) ||
        strcmp(ex->heure_debut, ex->heure_fin) >= 0) {
        ajouter_ligne_rapport(rapport, taille_rapport,
                              "- Plage horaire invalide (HH:MM, début < fin requis).");
        return 1;
    }

    /* 1. Vérifier disponibilité & capacité de la salle par rapport aux inscrits */
    int nb_inscrits = 0;
    int cap_salle = 0, dispo_salle = 0;
    char nom_salle[MAX_SALLE] = "";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT COUNT(*) FROM inscriptions WHERE id_module=?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, ex->id_module);
        if (sqlite3_step(st) == SQLITE_ROW) nb_inscrits = sqlite3_column_int(st, 0);
        sqlite3_finalize(st);
    }

    if (sqlite3_prepare_v2(db,
            "SELECT nom, capacite, disponible FROM salles WHERE id=?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, ex->id_salle);
        if (sqlite3_step(st) == SQLITE_ROW) {
            copier_str(nom_salle, (const char *)sqlite3_column_text(st, 0), MAX_SALLE);
            cap_salle   = sqlite3_column_int(st, 1);
            dispo_salle = sqlite3_column_int(st, 2);
        }
        sqlite3_finalize(st);
    }

    if (cap_salle == 0) {
        ajouter_ligne_rapport(rapport, taille_rapport, "- Salle selectionnee introuvable.");
        conflits++;
    } else {
        if (!dispo_salle) {
            snprintf(buf, sizeof(buf),
                     "- Salle indisponible : '%s' est marquee hors service.", nom_salle);
            ajouter_ligne_rapport(rapport, taille_rapport, buf);
            conflits++;
        }
        if (nb_inscrits > cap_salle) {
            snprintf(buf, sizeof(buf),
                     "- Capacite depassee : %d inscrits pour '%s' (%d places).",
                     nb_inscrits, nom_salle, cap_salle);
            ajouter_ligne_rapport(rapport, taille_rapport, buf);
            conflits++;
        }
    }

    /* 2. Conflit de salle sur le même créneau */
    const char *sql_salle =
        "SELECT m.nom, ex.heure_debut, ex.heure_fin "
        "FROM examens ex JOIN modules m ON m.id = ex.id_module "
        "WHERE ex.id_salle = ? AND ex.date_exam = ? "
        "  AND ex.heure_debut < ? AND ex.heure_fin > ? AND ex.id != ?;";
    if (sqlite3_prepare_v2(db, sql_salle, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int (st, 1, ex->id_salle);
        sqlite3_bind_text(st, 2, ex->date_exam,   -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 3, ex->heure_fin,   -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 4, ex->heure_debut, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (st, 5, ignorer_id);
        while (sqlite3_step(st) == SQLITE_ROW) {
            snprintf(buf, sizeof(buf),
                     "- Conflit salle : '%s' deja occupee par '%s' (%s - %s).",
                     nom_salle,
                     sqlite3_column_text(st, 0),
                     sqlite3_column_text(st, 1),
                     sqlite3_column_text(st, 2));
            ajouter_ligne_rapport(rapport, taille_rapport, buf);
            conflits++;
        }
        sqlite3_finalize(st);
    }

    /* 3. Conflit d'étudiants (étudiant inscrit au module ayant déjà un examen simultané) */
    const char *sql_etu =
        "SELECT DISTINCT et.cne, et.nom, et.prenom, m.nom "
        "FROM inscriptions i1 "
        "JOIN inscriptions i2 ON i1.id_etudiant = i2.id_etudiant "
        "JOIN examens ex      ON ex.id_module  = i2.id_module "
        "JOIN etudiants et    ON et.id         = i1.id_etudiant "
        "JOIN modules m       ON m.id          = ex.id_module "
        "WHERE i1.id_module = ? AND ex.date_exam = ? "
        "  AND ex.heure_debut < ? AND ex.heure_fin > ? AND ex.id != ?;";
    if (sqlite3_prepare_v2(db, sql_etu, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int (st, 1, ex->id_module);
        sqlite3_bind_text(st, 2, ex->date_exam,   -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 3, ex->heure_fin,   -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 4, ex->heure_debut, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (st, 5, ignorer_id);

        int nb_etu_conflit = 0;
        while (sqlite3_step(st) == SQLITE_ROW) {
            nb_etu_conflit++;
            if (nb_etu_conflit <= 3) {
                snprintf(buf, sizeof(buf),
                         "- Conflit etudiant : %s %s (%s) passe deja '%s'.",
                         sqlite3_column_text(st, 1),
                         sqlite3_column_text(st, 2),
                         sqlite3_column_text(st, 0),
                         sqlite3_column_text(st, 3));
                ajouter_ligne_rapport(rapport, taille_rapport, buf);
            }
            conflits++;
        }
        if (nb_etu_conflit > 3) {
            snprintf(buf, sizeof(buf),
                     "  ... et %d autre(s) etudiant(s) en conflit.",
                     nb_etu_conflit - 3);
            ajouter_ligne_rapport(rapport, taille_rapport, buf);
        }
        sqlite3_finalize(st);
    }

    /* 4. Conflit de surveillants */
    const char *sql_surv =
        "SELECT s.nom, s.prenom, m.nom, ex.heure_debut, ex.heure_fin "
        "FROM examen_surveillants es "
        "JOIN examens ex      ON ex.id = es.id_examen "
        "JOIN surveillants s  ON s.id  = es.id_surveillant "
        "JOIN modules m       ON m.id  = ex.id_module "
        "WHERE es.id_surveillant = ? AND ex.date_exam = ? "
        "  AND ex.heure_debut < ? AND ex.heure_fin > ? AND ex.id != ?;";
    for (int k = 0; k < ex->nb_surveillants && k < MAX_SURV; k++) {
        int id_s = ex->ids_surveillants[k];
        if (id_s <= 0) continue;
        if (sqlite3_prepare_v2(db, sql_surv, -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_int (st, 1, id_s);
            sqlite3_bind_text(st, 2, ex->date_exam,   -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(st, 3, ex->heure_fin,   -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(st, 4, ex->heure_debut, -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (st, 5, ignorer_id);
            if (sqlite3_step(st) == SQLITE_ROW) {
                snprintf(buf, sizeof(buf),
                         "- Conflit surveillant : %s %s surveille deja '%s' (%s-%s).",
                         sqlite3_column_text(st, 0),
                         sqlite3_column_text(st, 1),
                         sqlite3_column_text(st, 2),
                         sqlite3_column_text(st, 3),
                         sqlite3_column_text(st, 4));
                ajouter_ligne_rapport(rapport, taille_rapport, buf);
                conflits++;
            }
            sqlite3_finalize(st);
        }
    }

    return conflits;
}

/* ------------------------------------------------------------------ */
/*  CRUD Examens                                                      */
/* ------------------------------------------------------------------ */

static void enregistrer_surveillants_examen(sqlite3 *db, int id_examen, const Examen *ex) {
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "DELETE FROM examen_surveillants WHERE id_examen=?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, id_examen);
        sqlite3_step(st);
        sqlite3_finalize(st);
    }

    for (int k = 0; k < ex->nb_surveillants && k < MAX_SURV; k++) {
        if (ex->ids_surveillants[k] <= 0) continue;
        if (sqlite3_prepare_v2(db,
                "INSERT OR IGNORE INTO examen_surveillants (id_examen, id_surveillant) VALUES (?, ?);",
                -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_int(st, 1, id_examen);
            sqlite3_bind_int(st, 2, ex->ids_surveillants[k]);
            sqlite3_step(st);
            sqlite3_finalize(st);
        }
    }
}

int examen_ajouter(sqlite3 *db, const Examen *ex, char *rapport, size_t taille_rapport) {
    if (examen_verifier_conflits(db, ex, -1, rapport, taille_rapport) > 0)
        return -1;

    const char *sql =
        "INSERT INTO examens (id_module, id_salle, date_exam, heure_debut, heure_fin) "
        "VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        ajouter_ligne_rapport(rapport, taille_rapport, sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_int (st, 1, ex->id_module);
    sqlite3_bind_int (st, 2, ex->id_salle);
    sqlite3_bind_text(st, 3, ex->date_exam,   -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, ex->heure_debut, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 5, ex->heure_fin,   -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        ajouter_ligne_rapport(rapport, taille_rapport, sqlite3_errmsg(db));
        return -1;
    }

    int new_id = (int)sqlite3_last_insert_rowid(db);
    enregistrer_surveillants_examen(db, new_id, ex);
    return new_id;
}

int examen_modifier(sqlite3 *db, const Examen *ex, char *rapport, size_t taille_rapport) {
    if (ex == NULL || ex->id <= 0) return 0;
    if (examen_verifier_conflits(db, ex, ex->id, rapport, taille_rapport) > 0)
        return 0;

    const char *sql =
        "UPDATE examens SET id_module=?, id_salle=?, date_exam=?, heure_debut=?, heure_fin=? "
        "WHERE id=?;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        ajouter_ligne_rapport(rapport, taille_rapport, sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_bind_int (st, 1, ex->id_module);
    sqlite3_bind_int (st, 2, ex->id_salle);
    sqlite3_bind_text(st, 3, ex->date_exam,   -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, ex->heure_debut, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 5, ex->heure_fin,   -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 6, ex->id);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        ajouter_ligne_rapport(rapport, taille_rapport, sqlite3_errmsg(db));
        return 0;
    }
    enregistrer_surveillants_examen(db, ex->id, ex);
    return 1;
}

int examen_supprimer(sqlite3 *db, int id) {
    if (db == NULL || id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "DELETE FROM examens WHERE id=?;", -1, &st, NULL) != SQLITE_OK)
        return 0;
    sqlite3_bind_int(st, 1, id);
    int ok = (sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) > 0);
    sqlite3_finalize(st);
    return ok;
}

static void charger_surveillants_examen(sqlite3 *db, Examen *ex) {
    ex->nb_surveillants = 0;
    ex->noms_surveillants[0] = '\0';

    const char *sql =
        "SELECT s.id, s.nom || ' ' || s.prenom "
        "FROM examen_surveillants es "
        "JOIN surveillants s ON s.id = es.id_surveillant "
        "WHERE es.id_examen = ? ORDER BY s.nom ASC;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return;
    sqlite3_bind_int(st, 1, ex->id);

    while (sqlite3_step(st) == SQLITE_ROW && ex->nb_surveillants < MAX_SURV) {
        ex->ids_surveillants[ex->nb_surveillants++] = sqlite3_column_int(st, 0);
        const char *nom = (const char *)sqlite3_column_text(st, 1);
        if (nom != NULL) {
            size_t len = strlen(ex->noms_surveillants);
            if (len < sizeof(ex->noms_surveillants) - 4) {
                snprintf(ex->noms_surveillants + len,
                         sizeof(ex->noms_surveillants) - len,
                         "%s%s", (len > 0 ? ", " : ""), nom);
            }
        }
    }
    sqlite3_finalize(st);
    if (ex->noms_surveillants[0] == '\0')
        copier_str(ex->noms_surveillants, "(aucun)", sizeof(ex->noms_surveillants));
}

static Examen *executer_liste_examens(sqlite3 *db, const char *where_clause,
                                      const char *param_str, int param_int, int use_str) {
    char sql[640];
    snprintf(sql, sizeof(sql),
             "SELECT ex.id, ex.id_module, m.nom, m.filiere, m.niveau, "
             "  (SELECT COUNT(*) FROM inscriptions i WHERE i.id_module = m.id), "
             "  ex.id_salle, s.nom, s.capacite, "
             "  ex.date_exam, ex.heure_debut, ex.heure_fin "
             "FROM examens ex "
             "JOIN modules m ON m.id = ex.id_module "
             "JOIN salles  s ON s.id = ex.id_salle "
             "%s "
             "ORDER BY ex.date_exam ASC, ex.heure_debut ASC, m.nom ASC;",
             where_clause ? where_clause : "");

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return NULL;
    if (use_str && param_str != NULL) {
        sqlite3_bind_text(st, 1, param_str, -1, SQLITE_TRANSIENT);
        if (strstr(where_clause, "date(?, '+6 days')") != NULL)
            sqlite3_bind_text(st, 2, param_str, -1, SQLITE_TRANSIENT);
    } else if (!use_str && param_int > 0) {
        sqlite3_bind_int(st, 1, param_int);
    }

    Examen *tete = NULL, *fin = NULL;
    while (sqlite3_step(st) == SQLITE_ROW) {
        Examen *ex = (Examen *)calloc(1, sizeof(Examen));
        if (ex == NULL) break;
        ex->id          = sqlite3_column_int(st, 0);
        ex->id_module   = sqlite3_column_int(st, 1);
        copier_str(ex->nom_module, (const char *)sqlite3_column_text(st, 2), MAX_MODULE);
        copier_str(ex->filiere,    (const char *)sqlite3_column_text(st, 3), MAX_FILIERE);
        ex->niveau         = sqlite3_column_int(st, 4);
        ex->nb_inscrits    = sqlite3_column_int(st, 5);
        ex->id_salle       = sqlite3_column_int(st, 6);
        copier_str(ex->nom_salle,  (const char *)sqlite3_column_text(st, 7), MAX_SALLE);
        ex->capacite_salle = sqlite3_column_int(st, 8);
        copier_str(ex->date_exam,   (const char *)sqlite3_column_text(st, 9),  MAX_DATE);
        copier_str(ex->heure_debut, (const char *)sqlite3_column_text(st, 10), MAX_HEURE);
        copier_str(ex->heure_fin,   (const char *)sqlite3_column_text(st, 11), MAX_HEURE);
        if (tete == NULL) { tete = ex; fin = ex; }
        else { fin->suivant = ex; fin = ex; }
    }
    sqlite3_finalize(st);

    for (Examen *c = tete; c != NULL; c = c->suivant)
        charger_surveillants_examen(db, c);

    return tete;
}

Examen *examen_lister(sqlite3 *db, FiltrePeriode periode, const char *date_ref) {
    if (db == NULL) return NULL;
    if (periode == PERIODE_TOUT || date_ref == NULL || !est_date_valide(date_ref))
        return executer_liste_examens(db, "", NULL, 0, 0);

    if (periode == PERIODE_JOUR)
        return executer_liste_examens(db, "WHERE ex.date_exam = ?", date_ref, 0, 1);
    if (periode == PERIODE_SEMAINE)
        return executer_liste_examens(
            db, "WHERE ex.date_exam >= ? AND ex.date_exam <= date(?, '+6 days')",
            date_ref, 0, 1);
    return executer_liste_examens(
        db, "WHERE substr(ex.date_exam, 1, 7) = substr(?, 1, 7)", date_ref, 0, 1);
}

Examen *examen_lister_par_salle(sqlite3 *db, int id_salle) {
    if (db == NULL || id_salle <= 0) return NULL;
    return executer_liste_examens(db, "WHERE ex.id_salle = ?", NULL, id_salle, 0);
}

void examen_liberer_liste(Examen *tete) {
    while (tete != NULL) {
        Examen *suiv = tete->suivant;
        free(tete);
        tete = suiv;
    }
}

/* ------------------------------------------------------------------ */
/*  Génération automatique anti-conflit (Welsh-Powell simplifié)      */
/* ------------------------------------------------------------------ */

static void calculer_date_decalee(sqlite3 *db, const char *base, int decalage, char *out) {
    sqlite3_stmt *st = NULL;
    char mod[32];
    snprintf(mod, sizeof(mod), "+%d days", decalage);
    if (sqlite3_prepare_v2(db, "SELECT date(?, ?);", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, base, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, mod,  -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) == SQLITE_ROW) {
            const char *res = (const char *)sqlite3_column_text(st, 0);
            if (res) { copier_str(out, res, MAX_DATE); sqlite3_finalize(st); return; }
        }
        sqlite3_finalize(st);
    }
    copier_str(out, base, MAX_DATE);
}

int examen_generer_automatique(sqlite3 *db, const char *date_debut, int nb_jours,
                               char *rapport, size_t taille_rapport) {
    if (rapport && taille_rapport > 0) rapport[0] = '\0';
    if (db == NULL || !est_date_valide(date_debut) || nb_jours <= 0) {
        ajouter_ligne_rapport(rapport, taille_rapport,
                              "Parametres invalides (date AAAA-MM-JJ et nb_jours >= 1 requis).");
        return 0;
    }

    /* Récupérer les modules non encore programmés, triés par effectif décroissant */
    const char *sql_todo =
        "SELECT m.id, m.nom, "
        "  (SELECT COUNT(*) FROM inscriptions i WHERE i.id_module = m.id) AS eff "
        "FROM modules m "
        "WHERE NOT EXISTS (SELECT 1 FROM examens e WHERE e.id_module = m.id) "
        "ORDER BY eff DESC, m.id ASC;";
    sqlite3_stmt *st = NULL;
    int ids_mod[256];
    char noms_mod[256][MAX_MODULE];
    int nb_todo = 0;

    if (sqlite3_prepare_v2(db, sql_todo, -1, &st, NULL) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW && nb_todo < 256) {
            ids_mod[nb_todo] = sqlite3_column_int(st, 0);
            copier_str(noms_mod[nb_todo], (const char *)sqlite3_column_text(st, 1), MAX_MODULE);
            nb_todo++;
        }
        sqlite3_finalize(st);
    }

    if (nb_todo == 0) {
        ajouter_ligne_rapport(rapport, taille_rapport,
                              "Tous les modules sont déjà programmés.");
        return 0;
    }

    Salle *salles = salle_lister(db, 1);
    if (salles == NULL) {
        ajouter_ligne_rapport(rapport, taille_rapport,
                              "Aucune salle disponible pour générer le planning.");
        return 0;
    }

    static const char *CRENEAUX[3][2] = {
        { "08:30", "10:30" },
        { "11:00", "13:00" },
        { "14:30", "16:30" }
    };

    int crees = 0, echecs = 0;
    char tmp_err[512];

    for (int i = 0; i < nb_todo; i++) {
        int place = 0;
        Surveillant *survs = surveillant_lister(db, NULL);

        for (int j = 0; j < nb_jours && !place; j++) {
            char date_c[MAX_DATE];
            calculer_date_decalee(db, date_debut, j, date_c);

            for (int c = 0; c < 3 && !place; c++) {
                /* Choisir la plus petite salle disponible suffisante sans conflit */
                Salle *meilleure_salle = NULL;
                for (Salle *s = salles; s != NULL; s = s->suivant) {
                    Examen cand;
                    memset(&cand, 0, sizeof(cand));
                    cand.id_module = ids_mod[i];
                    cand.id_salle  = s->id;
                    copier_str(cand.date_exam,   date_c,          MAX_DATE);
                    copier_str(cand.heure_debut, CRENEAUX[c][0],  MAX_HEURE);
                    copier_str(cand.heure_fin,   CRENEAUX[c][1],  MAX_HEURE);

                    if (examen_verifier_conflits(db, &cand, -1, tmp_err, sizeof(tmp_err)) == 0) {
                        if (meilleure_salle == NULL || s->capacite < meilleure_salle->capacite)
                            meilleure_salle = s;
                    }
                }

                if (meilleure_salle != NULL) {
                    Examen final_ex;
                    memset(&final_ex, 0, sizeof(final_ex));
                    final_ex.id_module = ids_mod[i];
                    final_ex.id_salle  = meilleure_salle->id;
                    copier_str(final_ex.date_exam,   date_c,         MAX_DATE);
                    copier_str(final_ex.heure_debut, CRENEAUX[c][0], MAX_HEURE);
                    copier_str(final_ex.heure_fin,   CRENEAUX[c][1], MAX_HEURE);

                    /* Affecter jusqu'à 2 surveillants libres (ordre équilibré par nb_surveillances) */
                    for (Surveillant *sv = survs; sv != NULL && final_ex.nb_surveillants < 2; sv = sv->suivant) {
                        final_ex.ids_surveillants[final_ex.nb_surveillants] = sv->id;
                        final_ex.nb_surveillants++;
                        if (examen_verifier_conflits(db, &final_ex, -1, tmp_err, sizeof(tmp_err)) != 0) {
                            final_ex.nb_surveillants--;
                            final_ex.ids_surveillants[final_ex.nb_surveillants] = 0;
                        }
                    }

                    if (examen_ajouter(db, &final_ex, tmp_err, sizeof(tmp_err)) > 0) {
                        crees++;
                        place = 1;
                    }
                }
            }
        }
        surveillant_liberer_liste(survs);

        if (!place) {
            echecs++;
            char ligne_err[160];
            snprintf(ligne_err, sizeof(ligne_err),
                     "Non programme (manque creneau/capacite) : %s", noms_mod[i]);
            ajouter_ligne_rapport(rapport, taille_rapport, ligne_err);
        }
    }

    salle_liberer_liste(salles);

    char bilan[160];
    snprintf(bilan, sizeof(bilan),
             "Generation terminee : %d examen(s) programme(s), %d echec(s).",
             crees, echecs);
    ajouter_ligne_rapport(rapport, taille_rapport, bilan);
    return crees;
}

/* ------------------------------------------------------------------ */
/*  Exports CSV & PDF                                                 */
/* ------------------------------------------------------------------ */

int examen_exporter_csv(const Examen *liste, const char *chemin_fichier) {
    if (chemin_fichier == NULL) return 0;
    FILE *f = fopen(chemin_fichier, "wb");
    if (f == NULL) return 0;

    /* BOM UTF-8 pour ouverture directe propre dans Microsoft Excel */
    const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
    fwrite(bom, 1, 3, f);

    fprintf(f, "Date;Debut;Fin;Module;Filiere;Niveau;Inscrits;Salle;Capacite;Surveillants\r\n");
    for (const Examen *ex = liste; ex != NULL; ex = ex->suivant) {
        fprintf(f, "%s;%s;%s;%s;%s;%d;%d;%s;%d;%s\r\n",
                ex->date_exam, ex->heure_debut, ex->heure_fin,
                ex->nom_module, ex->filiere, ex->niveau, ex->nb_inscrits,
                ex->nom_salle, ex->capacite_salle, ex->noms_surveillants);
    }
    fclose(f);
    return 1;
}

static void dessiner_entete_pdf(cairo_t *cr, double largeur, int num_page, const char *filiere) {
    /* Bandeau Bleu Royal ENSAH (#234E87) */
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_rectangle(cr, 0, 0, largeur, 60);
    cairo_fill(cr);

    cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 16.0);
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    char titre[128];
    snprintf(titre, sizeof(titre), "EMPLOI DU TEMPS DES EXAMENS — FILIÈRE %s",
             (filiere && filiere[0]) ? filiere : "ENSAH");
    cairo_move_to(cr, 36, 33);
    cairo_show_text(cr, titre);

    cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.918, 0.949, 0.988); /* #EAF2FC */
    cairo_move_to(cr, 36, 49);
    cairo_show_text(cr, "ENSAH • Planning généré sans conflit (Créneaux × Dates)");

    char pbuf[32];
    snprintf(pbuf, sizeof(pbuf), "Page %d", num_page);
    cairo_set_source_rgb(cr, 0.933, 0.957, 0.984); /* #EEF4FB */
    cairo_move_to(cr, largeur - 85, 38);
    cairo_show_text(cr, pbuf);
}

static void dessiner_entetes_colonnes_edt(cairo_t *cr, double y, double x_cren,
                                          double w_cren, double col_w,
                                          char dates[][MAX_DATE], int d_deb, int d_fin) {
    cairo_set_source_rgb(cr, 0.965, 0.973, 0.984); /* #F6F8FB */
    cairo_rectangle(cr, x_cren, y, w_cren - 4, 26);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.902, 0.925, 0.949); /* #E6ECF2 */
    cairo_set_line_width(cr, 0.8);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200); /* #162033 */
    cairo_move_to(cr, x_cren + 8, y + 17);
    cairo_show_text(cr, "Créneau \\ Date");

    for (int d = d_deb; d < d_fin; d++) {
        double cx = x_cren + w_cren + (d - d_deb) * col_w;
        cairo_set_source_rgb(cr, 0.933, 0.957, 0.984); /* #EEF4FB */
        cairo_rectangle(cr, cx, y, col_w - 4, 26);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0.863, 0.894, 0.933); /* #DCE4EE */
        cairo_set_line_width(cr, 0.8);
        cairo_stroke(cr);

        cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
        cairo_move_to(cr, cx + 10, y + 17);
        cairo_show_text(cr, dates[d]);
    }
}

int examen_exporter_pdf(const Examen *liste, const char *chemin_fichier) {
    if (chemin_fichier == NULL) return 0;

    /* A4 paysage : 842 x 595 pt */
    const double W = 842.0, H = 595.0;
    cairo_surface_t *surface = cairo_pdf_surface_create(chemin_fichier, W, H);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return 0;
    }

    char filieres[32][MAX_FILIERE];
    int nb_fils = 0;
    for (const Examen *ex = liste; ex != NULL; ex = ex->suivant) {
        int fok = 0;
        for (int i = 0; i < nb_fils; i++)
            if (strcmp(filieres[i], ex->filiere) == 0) { fok = 1; break; }
        if (!fok && nb_fils < 32) copier_str(filieres[nb_fils++], ex->filiere, MAX_FILIERE);
    }

    cairo_t *cr = cairo_create(surface);
    int page = 1;

    if (nb_fils == 0) {
        dessiner_entete_pdf(cr, W, page, "ENSAH");
        cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 12.0);
        cairo_set_source_rgb(cr, 0.3, 0.35, 0.45);
        cairo_move_to(cr, 36, 120);
        cairo_show_text(cr, "Aucun examen programmé.");
        cairo_show_page(cr);
        cairo_destroy(cr);
        cairo_surface_destroy(surface);
        return 1;
    }

    const double x_cren = 36.0;
    const double w_cren = 92.0;
    const int MAX_DATES_PAGE = 4;

    for (int f = 0; f < nb_fils; f++) {
        char dates[64][MAX_DATE];
        int nb_dates = 0;
        char creneaux[64][24];
        int nb_creneaux = 0;

        for (const Examen *ex = liste; ex != NULL; ex = ex->suivant) {
            if (strcmp(ex->filiere, filieres[f]) != 0) continue;
            int dok = 0;
            for (int i = 0; i < nb_dates; i++)
                if (strcmp(dates[i], ex->date_exam) == 0) { dok = 1; break; }
            if (!dok && nb_dates < 64) copier_str(dates[nb_dates++], ex->date_exam, MAX_DATE);

            char hor[24];
            snprintf(hor, sizeof(hor), "%s - %s", ex->heure_debut, ex->heure_fin);
            int cok = 0;
            for (int i = 0; i < nb_creneaux; i++)
                if (strcmp(creneaux[i], hor) == 0) { cok = 1; break; }
            if (!cok && nb_creneaux < 64) copier_str(creneaux[nb_creneaux++], hor, 24);
        }

        for (int i = 0; i < nb_creneaux - 1; i++) {
            for (int j = i + 1; j < nb_creneaux; j++) {
                if (strcmp(creneaux[i], creneaux[j]) > 0) {
                    char tmp[24];
                    copier_str(tmp, creneaux[i], 24);
                    copier_str(creneaux[i], creneaux[j], 24);
                    copier_str(creneaux[j], tmp, 24);
                }
            }
        }

        for (int d_deb = 0; d_deb < nb_dates; d_deb += MAX_DATES_PAGE) {
            int d_fin = d_deb + MAX_DATES_PAGE;
            if (d_fin > nb_dates) d_fin = nb_dates;
            int cols = d_fin - d_deb;
            double col_w = (W - 72.0 - w_cren) / (double)cols;

            if (f > 0 || d_deb > 0) { cairo_show_page(cr); page++; }
            dessiner_entete_pdf(cr, W, page, filieres[f]);
            double y = 74.0;
            dessiner_entetes_colonnes_edt(cr, y, x_cren, w_cren, col_w, dates, d_deb, d_fin);
            y += 30.0;

            for (int c = 0; c < nb_creneaux; c++) {
                int max_cards = 1;
                for (int d = d_deb; d < d_fin; d++) {
                    int cnt = 0;
                    for (const Examen *ex = liste; ex != NULL; ex = ex->suivant) {
                        if (strcmp(ex->filiere, filieres[f]) != 0) continue;
                        char hor[24];
                        snprintf(hor, sizeof(hor), "%s - %s", ex->heure_debut, ex->heure_fin);
                        if (strcmp(ex->date_exam, dates[d]) == 0 && strcmp(hor, creneaux[c]) == 0)
                            cnt++;
                    }
                    if (cnt > max_cards) max_cards = cnt;
                }

                double row_h = 10.0 + max_cards * 32.0;
                if (row_h < 42.0) row_h = 42.0;

                if (y + row_h > H - 24.0) {
                    cairo_show_page(cr);
                    page++;
                    dessiner_entete_pdf(cr, W, page, filieres[f]);
                    y = 74.0;
                    dessiner_entetes_colonnes_edt(cr, y, x_cren, w_cren, col_w, dates, d_deb, d_fin);
                    y += 30.0;
                }

                cairo_set_source_rgb(cr, 0.965, 0.973, 0.984); /* #F6F8FB */
                cairo_rectangle(cr, x_cren, y, w_cren - 4, row_h - 4);
                cairo_fill_preserve(cr);
                cairo_set_source_rgb(cr, 0.902, 0.925, 0.949); /* #E6ECF2 */
                cairo_set_line_width(cr, 0.8);
                cairo_stroke(cr);
                cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                cairo_set_font_size(cr, 9.0);
                cairo_set_source_rgb(cr, 0.086, 0.125, 0.200); /* #162033 */
                cairo_move_to(cr, x_cren + 8, y + 20);
                cairo_show_text(cr, creneaux[c]);

                for (int d = d_deb; d < d_fin; d++) {
                    double cx = x_cren + w_cren + (d - d_deb) * col_w;
                    cairo_set_source_rgb(cr, 0.973, 0.980, 0.988);
                    cairo_rectangle(cr, cx, y, col_w - 4, row_h - 4);
                    cairo_fill_preserve(cr);
                    cairo_set_source_rgb(cr, 0.85, 0.89, 0.94);
                    cairo_set_line_width(cr, 0.7);
                    cairo_stroke(cr);

                    double cy = y + 4.0;
                    for (const Examen *ex = liste; ex != NULL; ex = ex->suivant) {
                        if (strcmp(ex->filiere, filieres[f]) != 0) continue;
                        char hor[24];
                        snprintf(hor, sizeof(hor), "%s - %s", ex->heure_debut, ex->heure_fin);
                        if (strcmp(ex->date_exam, dates[d]) != 0 || strcmp(hor, creneaux[c]) != 0)
                            continue;

                        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
                        cairo_rectangle(cr, cx + 4, cy, col_w - 12, 28);
                        cairo_fill_preserve(cr);
                        cairo_set_source_rgb(cr, 0.75, 0.83, 0.91);
                        cairo_set_line_width(cr, 0.6);
                        cairo_stroke(cr);

                        cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
                        cairo_rectangle(cr, cx + 4, cy, 3, 28);
                        cairo_fill(cr);

                        char l1[96], l2[120];
                        snprintf(l1, sizeof(l1), "[N%d] %.24s", ex->niveau, ex->nom_module);
                        snprintf(l2, sizeof(l2), "%s (%d/%d) | %.20s",
                                 ex->nom_salle, ex->nb_inscrits, ex->capacite_salle,
                                 ex->noms_surveillants);

                        cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                        cairo_set_font_size(cr, 8.0);
                        cairo_set_source_rgb(cr, 0.06, 0.09, 0.16);
                        cairo_move_to(cr, cx + 10, cy + 11);
                        cairo_show_text(cr, l1);

                        cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
                        cairo_set_font_size(cr, 7.2);
                        cairo_set_source_rgb(cr, 0.32, 0.39, 0.49);
                        cairo_move_to(cr, cx + 10, cy + 22);
                        cairo_show_text(cr, l2);

                        cy += 31.0;
                    }
                }
                y += row_h;
            }
        }
    }

    cairo_show_page(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return 1;
}
