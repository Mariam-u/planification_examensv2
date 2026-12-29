/* espace_surveillant.c — Espace Surveillant complet (C99, GTK4, Cairo, SQLite3).
 * Charte Unifiée Bleu Royal ENSAH (#234E87) & Perle Doux (#F6F8FB). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <cairo.h>
#include <cairo-pdf.h>
#include "espace_surveillant.h"
#include "interface.h"

#define SURV_NAV_COUNT 4
#define MAX_SURV_SEANCES 128
#define MAX_SURV_ETUDIANTS 256
#define MAX_SURV_INCIDENTS 128

typedef enum SurvPageId {
    SURV_PAGE_DASHBOARD = 0,
    SURV_PAGE_SALLES,
    SURV_PAGE_EMARGEMENT,
    SURV_PAGE_INCIDENTS_PV
} SurvPageId;

typedef struct SurvSeance {
    int  id_examen;
    int  id_module;
    char nom_module[MAX_MODULE];
    char filiere[MAX_FILIERE];
    int  niveau;
    int  duree;
    int  id_salle;
    char nom_salle[MAX_SALLE];
    int  capacite_salle;
    char date_exam[MAX_DATE];
    char heure_debut[MAX_HEURE];
    char heure_fin[MAX_HEURE];
    int  nb_attendus;
} SurvSeance;

typedef struct SurvEtudiantAppel {
    int  id_etudiant;
    int  place;
    int  rangee;
    char cne[MAX_CNE];
    char nom[MAX_NOM];
    char prenom[MAX_NOM];
    char filiere[MAX_FILIERE];
    int  niveau;
    int  present;
} SurvEtudiantAppel;

typedef struct SurvIncident {
    int  id;
    char type_incident[64];
    char cne_etudiant[MAX_CNE];
    char observation[256];
    char horodatage[32];
} SurvIncident;

struct EspaceSurveillantUI {
    AppUI       *app_ui;
    Utilisateur  user;
    int          id_surveillant;
    char         nom_surv[MAX_NOM];
    char         prenom_surv[MAX_NOM];
    char         email_surv[MAX_EMAIL];

    SurvSeance   seances[MAX_SURV_SEANCES];
    int          nb_seances;
    int          idx_seance_sel;   /* index courant dans seances[] */

    SurvEtudiantAppel appel[MAX_SURV_ETUDIANTS];
    int               nb_appel;

    GtkWidget   *pile_pages;
    GtkWidget   *nav_btns[SURV_NAV_COUNT];
    GtkWidget   *topbar_sub_lbl;

    /* Sidebar profil */
    GtkWidget   *sb_avatar_lbl;
    GtkWidget   *sb_nom_lbl;
    GtkWidget   *sb_email_lbl;
    GtkWidget   *sb_count_lbl;

    /* Onglet 1 : Bandeau Chronomètre + Emploi du temps */
    GtkWidget   *chrono_banner;
    GtkWidget   *chrono_badge_lbl;
    GtkWidget   *chrono_time_lbl;
    GtkWidget   *chrono_title_lbl;
    GtkWidget   *chrono_meta_lbl;
    GtkWidget   *chrono_btn_emarger;
    int          chrono_idx_seance;
    guint        timer_id;
    GtkWidget   *edt_list_box;

    /* Onglet 2 : Mes Salles & Plan Cairo */
    GtkWidget   *salles_list_box;
    GtkWidget   *salle_drawing_area;
    GtkWidget   *salle_info_lbl;
    GtkWidget   *salle_legende_lbl;

    /* Onglet 3 : Émargement */
    GtkWidget   *em_combo_seance;
    int          em_sync_lock;
    GtkWidget   *em_search_entry;
    GtkWidget   *em_verif_lbl;
    GtkWidget   *em_cnt_pres_lbl;
    GtkWidget   *em_cnt_abs_lbl;
    GtkWidget   *em_cnt_tot_lbl;
    GtkWidget   *em_list_box;
    GtkWidget   *em_msg_lbl;
    GtkSizeGroup *em_sg[6];

    /* Onglet 4 : Incidents & PV PDF */
    GtkWidget   *inc_combo_seance;
    GtkWidget   *inc_type_combo;
    GtkWidget   *inc_cne_entry;
    GtkWidget   *inc_obs_view;
    GtkWidget   *inc_msg_lbl;
    GtkWidget   *inc_count_lbl;
    GtkWidget   *inc_list_box;
};

static const char *TYPES_INCIDENT[] = {
    "Retard",
    "Absence justifiée",
    "Tentative de fraude",
    "Problème matériel",
    NULL
};

/* ------------------------------------------------------------------ */
/*  Utilitaires                                                       */
/* ------------------------------------------------------------------ */

static void sv_copier(char *dst, const char *src, size_t max) {
    if (dst == NULL || max == 0) return;
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

static void sv_vider_box(GtkWidget *box) {
    if (box == NULL) return;
    GtkWidget *ch;
    while ((ch = gtk_widget_get_first_child(box)) != NULL) {
        gtk_box_remove(GTK_BOX(box), ch);
    }
}

static void sv_vider_listbox(GtkWidget *lb) {
    if (lb == NULL) return;
    GtkListBoxRow *row;
    while ((row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(lb), 0)) != NULL) {
        gtk_list_box_remove(GTK_LIST_BOX(lb), GTK_WIDGET(row));
    }
}

static void sv_afficher_msg(GtkWidget *lbl, const char *txt, int est_err) {
    if (lbl == NULL) return;
    gtk_widget_remove_css_class(lbl, "msg-ok");
    gtk_widget_remove_css_class(lbl, "msg-err");
    if (txt == NULL || txt[0] == '\0') {
        gtk_widget_set_visible(lbl, FALSE);
        return;
    }
    gtk_label_set_text(GTK_LABEL(lbl), txt);
    gtk_widget_add_css_class(lbl, est_err ? "msg-err" : "msg-ok");
    gtk_widget_set_visible(lbl, TRUE);
}

static int sv_salle_colonnes(int capacite) {
    if (capacite <= 16) return 4;
    if (capacite <= 36) return 6;
    if (capacite <= 64) return 8;
    if (capacite <= 100) return 10;
    return 12;
}

static time_t sv_epoch(const char *date_iso, const char *hhmm) {
    int y = 2027, m = 1, d = 1, hh = 8, mm = 30;
    if (date_iso == NULL || sscanf(date_iso, "%d-%d-%d", &y, &m, &d) != 3)
        return (time_t)-1;
    if (hhmm) sscanf(hhmm, "%d:%d", &hh, &mm);
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year  = y - 1900;
    t.tm_mon   = m - 1;
    t.tm_mday  = d;
    t.tm_hour  = hh;
    t.tm_min   = mm;
    t.tm_sec   = 0;
    t.tm_isdst = -1;
    return mktime(&t);
}

static int sv_contient_icase(const char *hay, const char *needle) {
    if (needle == NULL || needle[0] == '\0') return 1;
    if (hay == NULL || hay[0] == '\0') return 0;
    size_t nlen = strlen(needle);
    for (size_t i = 0; hay[i] != '\0'; i++) {
        size_t j = 0;
        while (j < nlen && hay[i + j] != '\0' &&
               tolower((unsigned char)hay[i + j]) == tolower((unsigned char)needle[j])) {
            j++;
        }
        if (j == nlen) return 1;
    }
    return 0;
}

static void sv_cairo_rounded_rect(cairo_t *cr, double x, double y,
                                  double w, double h, double r) {
    double rad = r;
    if (rad > w / 2.0) rad = w / 2.0;
    if (rad > h / 2.0) rad = h / 2.0;
    const double PI = 3.14159265358979323846;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - rad, y + rad,     rad, -PI / 2.0, 0.0);
    cairo_arc(cr, x + w - rad, y + h - rad, rad,  0.0,      PI / 2.0);
    cairo_arc(cr, x + rad,     y + h - rad, rad,  PI / 2.0, PI);
    cairo_arc(cr, x + rad,     y + rad,     rad,  PI,       1.5 * PI);
    cairo_close_path(cr);
}

/* ------------------------------------------------------------------ */
/*  Schéma SQLite additionnel (emargements, incidents_examen)         */
/* ------------------------------------------------------------------ */

static void sv_assurer_tables_sql(sqlite3 *db) {
    if (db == NULL) return;
    const char *sql =
        "CREATE TABLE IF NOT EXISTS emargements ("
        "  id_examen   INTEGER NOT NULL,"
        "  id_etudiant INTEGER NOT NULL,"
        "  present     INTEGER NOT NULL DEFAULT 0,"
        "  horodatage  TEXT NOT NULL DEFAULT '',"
        "  PRIMARY KEY (id_examen, id_etudiant),"
        "  FOREIGN KEY (id_examen)   REFERENCES examens(id)   ON DELETE CASCADE,"
        "  FOREIGN KEY (id_etudiant) REFERENCES etudiants(id) ON DELETE CASCADE"
        ");"
        "CREATE TABLE IF NOT EXISTS incidents_examen ("
        "  id             INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  id_examen      INTEGER NOT NULL,"
        "  id_surveillant INTEGER NOT NULL,"
        "  type_incident  TEXT NOT NULL,"
        "  cne_etudiant   TEXT NOT NULL DEFAULT '',"
        "  observation    TEXT NOT NULL,"
        "  horodatage     TEXT NOT NULL DEFAULT '',"
        "  FOREIGN KEY (id_examen)      REFERENCES examens(id)      ON DELETE CASCADE,"
        "  FOREIGN KEY (id_surveillant) REFERENCES surveillants(id) ON DELETE CASCADE"
        ");";
    char *err = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &err) != SQLITE_OK) {
        sqlite3_free(err);
    }
}

/* ------------------------------------------------------------------ */
/*  Chargement SQLite3 isolé sur id_surveillant                       */
/* ------------------------------------------------------------------ */

static void sv_charger_profil_et_seances(EspaceSurveillantUI *sv_ui) {
    if (sv_ui == NULL || sv_ui->app_ui == NULL || sv_ui->app_ui->db == NULL) return;
    sqlite3 *db = sv_ui->app_ui->db;

    sqlite3_stmt *ps = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT nom, prenom, email FROM surveillants WHERE id = ?;",
            -1, &ps, NULL) == SQLITE_OK) {
        sqlite3_bind_int(ps, 1, sv_ui->id_surveillant);
        if (sqlite3_step(ps) == SQLITE_ROW) {
            sv_copier(sv_ui->nom_surv,    (const char *)sqlite3_column_text(ps, 0), MAX_NOM);
            sv_copier(sv_ui->prenom_surv, (const char *)sqlite3_column_text(ps, 1), MAX_NOM);
            sv_copier(sv_ui->email_surv,  (const char *)sqlite3_column_text(ps, 2), MAX_EMAIL);
        }
        sqlite3_finalize(ps);
    }

    sv_ui->nb_seances = 0;
    const char *sql =
        "SELECT ex.id, m.id, m.nom, m.filiere, m.niveau, m.duree, "
        "       s.id, s.nom, s.capacite, ex.date_exam, ex.heure_debut, ex.heure_fin, "
        "       (SELECT COUNT(DISTINCT e.id) FROM etudiants e "
        "        WHERE EXISTS (SELECT 1 FROM inscriptions i WHERE i.id_module = m.id AND i.id_etudiant = e.id) "
        "           OR (e.filiere = m.filiere AND e.niveau = m.niveau)) AS nb_att "
        "FROM examen_surveillants es "
        "JOIN examens ex ON ex.id = es.id_examen "
        "JOIN modules m  ON m.id  = ex.id_module "
        "JOIN salles  s  ON s.id  = ex.id_salle "
        "WHERE es.id_surveillant = ? "
        "ORDER BY ex.date_exam ASC, ex.heure_debut ASC, m.nom ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return;
    sqlite3_bind_int(st, 1, sv_ui->id_surveillant);

    while (sqlite3_step(st) == SQLITE_ROW && sv_ui->nb_seances < MAX_SURV_SEANCES) {
        SurvSeance *sc = &sv_ui->seances[sv_ui->nb_seances];
        memset(sc, 0, sizeof(*sc));
        sc->id_examen      = sqlite3_column_int(st, 0);
        sc->id_module      = sqlite3_column_int(st, 1);
        sv_copier(sc->nom_module,  (const char *)sqlite3_column_text(st, 2), MAX_MODULE);
        sv_copier(sc->filiere,     (const char *)sqlite3_column_text(st, 3), MAX_FILIERE);
        sc->niveau         = sqlite3_column_int(st, 4);
        sc->duree          = sqlite3_column_int(st, 5);
        sc->id_salle       = sqlite3_column_int(st, 6);
        sv_copier(sc->nom_salle,   (const char *)sqlite3_column_text(st, 7), MAX_SALLE);
        sc->capacite_salle = sqlite3_column_int(st, 8);
        sv_copier(sc->date_exam,   (const char *)sqlite3_column_text(st, 9), MAX_DATE);
        sv_copier(sc->heure_debut, (const char *)sqlite3_column_text(st, 10), MAX_HEURE);
        sv_copier(sc->heure_fin,   (const char *)sqlite3_column_text(st, 11), MAX_HEURE);
        sc->nb_attendus    = sqlite3_column_int(st, 12);
        sv_ui->nb_seances++;
    }
    sqlite3_finalize(st);

    if (sv_ui->idx_seance_sel < 0 || sv_ui->idx_seance_sel >= sv_ui->nb_seances)
        sv_ui->idx_seance_sel = 0;
}

static void sv_charger_appel_seance(EspaceSurveillantUI *sv_ui) {
    sv_ui->nb_appel = 0;
    if (sv_ui == NULL || sv_ui->nb_seances == 0) return;
    if (sv_ui->idx_seance_sel < 0 || sv_ui->idx_seance_sel >= sv_ui->nb_seances) return;

    sqlite3 *db = sv_ui->app_ui->db;
    const SurvSeance *sc = &sv_ui->seances[sv_ui->idx_seance_sel];
    int cap  = (sc->capacite_salle > 0) ? sc->capacite_salle : 40;
    int cols = sv_salle_colonnes(cap);

    const char *sql =
        "SELECT DISTINCT e.id, e.cne, e.nom, e.prenom, e.filiere, e.niveau, "
        "       COALESCE(em.present, 0) "
        "FROM etudiants e "
        "LEFT JOIN emargements em ON em.id_etudiant = e.id AND em.id_examen = ? "
        "WHERE EXISTS (SELECT 1 FROM inscriptions i WHERE i.id_module = ? AND i.id_etudiant = e.id) "
        "   OR (e.filiere = ? AND e.niveau = ?) "
        "ORDER BY e.nom COLLATE NOCASE ASC, e.prenom COLLATE NOCASE ASC, e.id ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return;
    sqlite3_bind_int (st, 1, sc->id_examen);
    sqlite3_bind_int (st, 2, sc->id_module);
    sqlite3_bind_text(st, 3, sc->filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 4, sc->niveau);

    while (sqlite3_step(st) == SQLITE_ROW && sv_ui->nb_appel < MAX_SURV_ETUDIANTS) {
        SurvEtudiantAppel *a = &sv_ui->appel[sv_ui->nb_appel];
        memset(a, 0, sizeof(*a));
        a->id_etudiant = sqlite3_column_int(st, 0);
        sv_copier(a->cne,     (const char *)sqlite3_column_text(st, 1), MAX_CNE);
        sv_copier(a->nom,     (const char *)sqlite3_column_text(st, 2), MAX_NOM);
        sv_copier(a->prenom,  (const char *)sqlite3_column_text(st, 3), MAX_NOM);
        sv_copier(a->filiere, (const char *)sqlite3_column_text(st, 4), MAX_FILIERE);
        a->niveau  = sqlite3_column_int(st, 5);
        a->present = sqlite3_column_int(st, 6) ? 1 : 0;
        a->place   = (sv_ui->nb_appel % cap) + 1;
        a->rangee  = ((a->place - 1) / cols) + 1;
        sv_ui->nb_appel++;
    }
    sqlite3_finalize(st);
}

static int sv_charger_incidents_seance(EspaceSurveillantUI *sv_ui,
                                       SurvIncident *out, int max_items) {
    if (sv_ui == NULL || sv_ui->nb_seances == 0) return 0;
    const SurvSeance *sc = &sv_ui->seances[sv_ui->idx_seance_sel];
    sqlite3 *db = sv_ui->app_ui->db;

    const char *sql =
        "SELECT id, type_incident, cne_etudiant, observation, horodatage "
        "FROM incidents_examen "
        "WHERE id_examen = ? AND id_surveillant = ? "
        "ORDER BY id DESC;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, sc->id_examen);
    sqlite3_bind_int(st, 2, sv_ui->id_surveillant);

    int n = 0;
    while (sqlite3_step(st) == SQLITE_ROW && n < max_items) {
        out[n].id = sqlite3_column_int(st, 0);
        sv_copier(out[n].type_incident, (const char *)sqlite3_column_text(st, 1), 64);
        sv_copier(out[n].cne_etudiant,  (const char *)sqlite3_column_text(st, 2), MAX_CNE);
        sv_copier(out[n].observation,   (const char *)sqlite3_column_text(st, 3), 256);
        sv_copier(out[n].horodatage,    (const char *)sqlite3_column_text(st, 4), 32);
        n++;
    }
    sqlite3_finalize(st);
    return n;
}

/* ------------------------------------------------------------------ */
/*  Navigation                                                        */
/* ------------------------------------------------------------------ */

static const char *SURV_PAGE_KEYS[SURV_NAV_COUNT] = {
    "surv_dashboard", "surv_salles", "surv_emargement", "surv_incidents"
};

static void sv_aller_page(EspaceSurveillantUI *sv_ui, SurvPageId page) {
    if (sv_ui == NULL || page < 0 || page >= SURV_NAV_COUNT) return;
    gtk_stack_set_visible_child_name(GTK_STACK(sv_ui->pile_pages), SURV_PAGE_KEYS[page]);
    for (int i = 0; i < SURV_NAV_COUNT; i++) {
        if (i == (int)page) gtk_widget_add_css_class(sv_ui->nav_btns[i], "active");
        else                gtk_widget_remove_css_class(sv_ui->nav_btns[i], "active");
    }
}

typedef struct SvNavCtx {
    EspaceSurveillantUI *sv_ui;
    SurvPageId           page;
} SvNavCtx;

static void on_sv_nav_clicked(GtkButton *b, gpointer data) {
    (void)b;
    SvNavCtx *ctx = (SvNavCtx *)data;
    sv_aller_page(ctx->sv_ui, ctx->page);
}
static void free_sv_ctx(gpointer data, GClosure *c) { (void)c; g_free(data); }

/* ------------------------------------------------------------------ */
/*  Chronomètre en direct (`g_timeout_add_seconds`)                   */
/* ------------------------------------------------------------------ */

static void sv_arreter_timer(EspaceSurveillantUI *sv_ui) {
    if (sv_ui != NULL && sv_ui->timer_id > 0) {
        g_source_remove(sv_ui->timer_id);
        sv_ui->timer_id = 0;
    }
}

static void on_sv_root_destroy(GtkWidget *w, gpointer data) {
    (void)w;
    sv_arreter_timer((EspaceSurveillantUI *)data);
}

static void sv_maj_chronometre(EspaceSurveillantUI *sv_ui) {
    if (sv_ui == NULL || sv_ui->chrono_banner == NULL) return;
    gtk_widget_remove_css_class(sv_ui->chrono_banner, "surv-chrono-alert");

    if (sv_ui->nb_seances == 0) {
        sv_ui->chrono_idx_seance = -1;
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_badge_lbl), "SURVEILLANCE");
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_time_lbl),  "--:--:--");
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_title_lbl),
                           "Aucune séance de surveillance affectée pour le moment.");
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_meta_lbl),
                           "Vos prochaines affectations apparaîtront ici automatiquement.");
        gtk_widget_set_visible(sv_ui->chrono_btn_emarger, FALSE);
        return;
    }

    time_t now = time(NULL);
    int idx_cours  = -1;
    int idx_futur  = -1;
    time_t min_fut = 0;

    for (int i = 0; i < sv_ui->nb_seances; i++) {
        time_t t_deb = sv_epoch(sv_ui->seances[i].date_exam, sv_ui->seances[i].heure_debut);
        time_t t_fin = sv_epoch(sv_ui->seances[i].date_exam, sv_ui->seances[i].heure_fin);
        if (t_deb == (time_t)-1 || t_fin == (time_t)-1) continue;

        if (difftime(now, t_deb) >= 0.0 && difftime(t_fin, now) > 0.0) {
            idx_cours = i;
            break;
        }
        if (difftime(t_deb, now) > 0.0) {
            if (idx_futur < 0 || difftime(t_deb, min_fut) < 0.0) {
                idx_futur = i;
                min_fut   = t_deb;
            }
        }
    }

    int cible = (idx_cours >= 0) ? idx_cours : idx_futur;
    if (cible < 0) {
        sv_ui->chrono_idx_seance = 0;
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_badge_lbl), "BILAN SURVEILLANCES");
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_time_lbl),  "Session terminée");
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_title_lbl),
                           "Toutes vos surveillances programmées sont terminées.");
        gtk_label_set_text(GTK_LABEL(sv_ui->chrono_meta_lbl),
                           "Vous pouvez consulter vos salles, émargements et générer les PV PDF.");
        gtk_widget_set_visible(sv_ui->chrono_btn_emarger, TRUE);
        return;
    }

    sv_ui->chrono_idx_seance = cible;
    const SurvSeance *sc = &sv_ui->seances[cible];
    gtk_widget_set_visible(sv_ui->chrono_btn_emarger, TRUE);

    char tbuf[64];
    if (idx_cours >= 0) {
        time_t t_fin = sv_epoch(sc->date_exam, sc->heure_fin);
        long rem = (long)difftime(t_fin, now);
        if (rem < 0) rem = 0;
        long h = rem / 3600L, m = (rem % 3600L) / 60L, s = rem % 60L;

        if (rem <= 900L) { /* 15 dernières minutes -> alerte visuelle */
            gtk_widget_add_css_class(sv_ui->chrono_banner, "surv-chrono-alert");
            gtk_label_set_text(GTK_LABEL(sv_ui->chrono_badge_lbl), "ALERTE • FIN IMMINENTE (< 15 MIN)");
        } else {
            gtk_label_set_text(GTK_LABEL(sv_ui->chrono_badge_lbl), "ÉPREUVE EN COURS");
        }
        snprintf(tbuf, sizeof(tbuf), "Reste %02ldh %02ldmin %02lds", h, m, s);
    } else {
        time_t t_deb = sv_epoch(sc->date_exam, sc->heure_debut);
        long diff = (long)difftime(t_deb, now);
        if (diff < 0) diff = 0;
        long j = diff / 86400L, h = (diff % 86400L) / 3600L, m = (diff % 3600L) / 60L, s = diff % 60L;
        if (diff <= 900L) {
            gtk_widget_add_css_class(sv_ui->chrono_banner, "surv-chrono-alert");
            gtk_label_set_text(GTK_LABEL(sv_ui->chrono_badge_lbl), "DÉBUT IMMINENT (< 15 MIN)");
        } else {
            gtk_label_set_text(GTK_LABEL(sv_ui->chrono_badge_lbl), "PROCHAINE SURVEILLANCE");
        }
        snprintf(tbuf, sizeof(tbuf), "Dans %ldj %02ldh %02ldmin %02lds", j, h, m, s);
    }

    gtk_label_set_text(GTK_LABEL(sv_ui->chrono_time_lbl),  tbuf);
    gtk_label_set_text(GTK_LABEL(sv_ui->chrono_title_lbl), sc->nom_module);
    char mbuf[256];
    snprintf(mbuf, sizeof(mbuf),
             "%s  •  %s – %s  •  Salle : %s  •  %s N%d (%d étudiant%s attendu%s)",
             sc->date_exam, sc->heure_debut, sc->heure_fin,
             sc->nom_salle, sc->filiere, sc->niveau,
             sc->nb_attendus, sc->nb_attendus > 1 ? "s" : "", sc->nb_attendus > 1 ? "s" : "");
    gtk_label_set_text(GTK_LABEL(sv_ui->chrono_meta_lbl), mbuf);
}

static gboolean on_sv_timer_tick(gpointer data) {
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)data;
    if (sv_ui == NULL || sv_ui->id_surveillant <= 0) {
        if (sv_ui) sv_ui->timer_id = 0;
        return G_SOURCE_REMOVE;
    }
    sv_maj_chronometre(sv_ui);
    return G_SOURCE_CONTINUE;
}

/* ------------------------------------------------------------------ */
/*  Plan visuel Cairo de la salle (Onglet 2)                          */
/* ------------------------------------------------------------------ */

static void sv_dessiner_plan_salle(GtkDrawingArea *area, cairo_t *cr,
                                   int w, int h, gpointer user_data) {
    (void)area;
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)user_data;

    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);

    if (sv_ui == NULL || sv_ui->nb_seances == 0) {
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 13.0);
        cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
        cairo_move_to(cr, 24.0, h / 2.0);
        cairo_show_text(cr, "Aucune salle affectée pour le moment.");
        return;
    }

    const SurvSeance *sc = &sv_ui->seances[sv_ui->idx_seance_sel];
    int cap       = (sc->capacite_salle > 0) ? sc->capacite_salle : 40;
    int occupes   = sc->nb_attendus;
    if (occupes > cap) occupes = cap;
    int cols      = sv_salle_colonnes(cap);
    int rows      = (cap + cols - 1) / cols;
    int demi_cols = cols / 2;

    /* Tableau / Estrade (#EAF2FC / #234E87) */
    double pad_x     = 44.0;
    double estrade_w = w - 2.0 * pad_x;
    if (estrade_w > 460.0) estrade_w = 460.0;
    double estrade_x = (w - estrade_w) / 2.0;
    double estrade_y = 14.0;
    double estrade_h = 34.0;

    sv_cairo_rounded_rect(cr, estrade_x, estrade_y, estrade_w, estrade_h, 10.0);
    cairo_set_source_rgb(cr, 0.918, 0.949, 0.988); /* #EAF2FC */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.839, 0.894, 0.961); /* #D6E4F5 */
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 11.5);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_text_extents_t te;
    const char *lbl_est = "BUREAU SURVEILLANT  /  ESTRADE";
    cairo_text_extents(cr, lbl_est, &te);
    cairo_move_to(cr, estrade_x + (estrade_w - te.width) / 2.0,
                  estrade_y + (estrade_h + te.height) / 2.0 - 1.0);
    cairo_show_text(cr, lbl_est);

    /* Grille de places */
    double top_y    = estrade_y + estrade_h + 24.0;
    double bottom_y = h - 42.0;
    double avail_h  = bottom_y - top_y;
    double avail_w  = w - pad_x - 24.0;
    if (avail_h < 80.0) avail_h = 80.0;
    if (avail_w < 160.0) avail_w = 160.0;

    double aisle_w = 24.0, gap_x = 6.0, gap_y = 7.0;
    double cell_w  = (avail_w - aisle_w - (cols - 1) * gap_x) / (double)cols;
    double cell_h  = (avail_h - (rows - 1) * gap_y) / (double)rows;
    if (cell_w > 46.0) cell_w = 46.0;
    if (cell_h > 36.0) cell_h = 36.0;
    if (cell_w < 18.0) { cell_w = 18.0; gap_x = 3.0; }
    if (cell_h < 16.0) { cell_h = 16.0; gap_y = 3.0; }

    double grid_total_w = cols * cell_w + (cols - 1) * gap_x + aisle_w;
    double start_x      = pad_x + (avail_w - grid_total_w) / 2.0;
    if (start_x < 36.0) start_x = 36.0;

    /* Allée accentuée */
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
    double aisle_cx = start_x + demi_cols * (cell_w + gap_x) - gap_x / 2.0 + aisle_w / 2.0;
    cairo_text_extents(cr, "Allée", &te);
    cairo_move_to(cr, aisle_cx - te.width / 2.0, top_y - 7.0);
    cairo_show_text(cr, "Allée");

    for (int r = 0; r < rows; r++) {
        double y = top_y + r * (cell_h + gap_y);
        char rbuf[12];
        snprintf(rbuf, sizeof(rbuf), "R%d", r + 1);
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 10.0);
        cairo_set_source_rgb(cr, 0.392, 0.455, 0.545);
        cairo_move_to(cr, start_x - 26.0, y + cell_h / 2.0 + 3.5);
        cairo_show_text(cr, rbuf);

        for (int c = 0; c < cols; c++) {
            int num = r * cols + c + 1;
            if (num > cap) break;

            double extra_aisle = (c >= demi_cols) ? aisle_w : 0.0;
            double x = start_x + c * (cell_w + gap_x) + extra_aisle;
            int occ = (num <= occupes);

            sv_cairo_rounded_rect(cr, x, y, cell_w, cell_h, 7.0);
            if (occ) {
                cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
                cairo_fill_preserve(cr);
                cairo_set_source_rgb(cr, 0.090, 0.208, 0.365); /* #17355D */
                cairo_set_line_width(cr, 1.3);
                cairo_stroke(cr);
            } else {
                cairo_set_source_rgb(cr, 0.973, 0.980, 0.988); /* #F8FAFC */
                cairo_fill_preserve(cr);
                cairo_set_source_rgb(cr, 0.863, 0.894, 0.933); /* #DCE4EE */
                cairo_set_line_width(cr, 1.0);
                cairo_stroke(cr);
            }

            char nbuf[12];
            snprintf(nbuf, sizeof(nbuf), "%d", num);
            cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL,
                                   occ ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(cr, (cell_h < 22.0) ? 9.0 : 10.0);
            if (occ) cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            else     cairo_set_source_rgb(cr, 0.392, 0.455, 0.545);
            cairo_text_extents(cr, nbuf, &te);
            cairo_move_to(cr, x + (cell_w - te.width) / 2.0 - te.x_bearing,
                          y + (cell_h + te.height) / 2.0 - 0.5);
            cairo_show_text(cr, nbuf);
        }
    }

    /* Légende */
    double leg_y = h - 26.0;
    double lx    = 28.0;

    sv_cairo_rounded_rect(cr, lx, leg_y, 16.0, 14.0, 4.0);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_fill(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 11.0);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200); /* #162033 */
    char leg1[64];
    snprintf(leg1, sizeof(leg1), "Places occupées (%d convoqué%s)", occupes, occupes > 1 ? "s" : "");
    cairo_move_to(cr, lx + 24.0, leg_y + 11.0);
    cairo_show_text(cr, leg1);

    double lx2 = lx + 255.0;
    sv_cairo_rounded_rect(cr, lx2, leg_y, 16.0, 14.0, 4.0);
    cairo_set_source_rgb(cr, 0.973, 0.980, 0.988); /* #F8FAFC */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.863, 0.894, 0.933); /* #DCE4EE */
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_source_rgb(cr, 0.392, 0.455, 0.545);
    char leg2[64];
    snprintf(leg2, sizeof(leg2), "Places libres (%d)", cap - occupes);
    cairo_move_to(cr, lx2 + 24.0, leg_y + 11.0);
    cairo_show_text(cr, leg2);
}

/* ------------------------------------------------------------------ */
/*  Export Procès-Verbal Officiel (.pdf via Cairo PDF)                */
/* ------------------------------------------------------------------ */

static void sv_pdf_entete(cairo_t *cr, double W, int page, const char *date_gen) {
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_rectangle(cr, 0, 0, W, 68.0);
    cairo_fill(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 14.5);
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_move_to(cr, 36.0, 31.0);
    cairo_show_text(cr, "ENSAH • PlanifExamens Pro — Procès-Verbal de Surveillance");

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.918, 0.949, 0.988); /* #EAF2FC */
    cairo_move_to(cr, 36.0, 50.0);
    cairo_show_text(cr, "Feuille d'émargement officielle et rapport d'incidents de salle");

    cairo_set_source_rgb(cr, 0.902, 0.925, 0.949); /* #E6ECF2 */
    cairo_set_line_width(cr, 0.8);
    cairo_move_to(cr, 36.0, 804.0);
    cairo_line_to(cr, W - 36.0, 804.0);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 8.5);
    cairo_set_source_rgb(cr, 0.392, 0.455, 0.545);
    char foot[128];
    snprintf(foot, sizeof(foot), "Généré le %s • ENSAH PlanifExamens Pro", date_gen);
    cairo_move_to(cr, 36.0, 820.0);
    cairo_show_text(cr, foot);

    char pbuf[24];
    snprintf(pbuf, sizeof(pbuf), "Page %d", page);
    cairo_move_to(cr, W - 75.0, 820.0);
    cairo_show_text(cr, pbuf);
}

static void sv_pdf_entete_etudiants(cairo_t *cr, double y, double W) {
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_rectangle(cr, 36.0, y, W - 72.0, 22.0);
    cairo_fill(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 8.8);
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    static const double CX[5] = { 44.0, 96.0, 210.0, 405.0, 485.0 };
    static const char  *CL[5] = { "Place", "CNE", "Nom & Prénom", "Filière", "Statut" };
    for (int i = 0; i < 5; i++) {
        cairo_move_to(cr, CX[i], y + 14.5);
        cairo_show_text(cr, CL[i]);
    }
}

static int sv_exporter_pv_pdf(EspaceSurveillantUI *sv_ui, const char *chemin) {
    if (sv_ui == NULL || chemin == NULL || sv_ui->nb_seances == 0) return 0;

    const double W = 595.0, H = 842.0;
    cairo_surface_t *surface = cairo_pdf_surface_create(chemin, W, H);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return 0;
    }

    sv_charger_appel_seance(sv_ui);
    const SurvSeance *sc = &sv_ui->seances[sv_ui->idx_seance_sel];

    SurvIncident incs[MAX_SURV_INCIDENTS];
    int nb_inc = sv_charger_incidents_seance(sv_ui, incs, MAX_SURV_INCIDENTS);

    int nb_pres = 0;
    for (int i = 0; i < sv_ui->nb_appel; i++) {
        if (sv_ui->appel[i].present) nb_pres++;
    }
    int nb_abs = sv_ui->nb_appel - nb_pres;

    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    char date_gen[64] = "14/12/2026 00:00";
    if (tm_now) {
        snprintf(date_gen, sizeof(date_gen), "%02d/%02d/%04d %02d:%02d",
                 tm_now->tm_mday, tm_now->tm_mon + 1, tm_now->tm_year + 1900,
                 tm_now->tm_hour, tm_now->tm_min);
    }

    cairo_t *cr = cairo_create(surface);
    int page = 1;
    sv_pdf_entete(cr, W, page, date_gen);

    /* Encadré séance & statistiques */
    double by = 84.0, bh = 104.0;
    sv_cairo_rounded_rect(cr, 36.0, by, W - 72.0, bh, 10.0);
    cairo_set_source_rgb(cr, 0.965, 0.973, 0.984); /* #F6F8FB */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.902, 0.925, 0.949); /* #E6ECF2 */
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 10.0);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_move_to(cr, 50.0, by + 20.0);
    cairo_show_text(cr, "INFORMATIONS DE LA SÉANCE DE SURVEILLANCE");

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200);

    char l1[260], l2[200], l3[200], l4[200];
    snprintf(l1, sizeof(l1), "Surveillant : %s %s  [%s]  (%s)",
             sv_ui->prenom_surv, sv_ui->nom_surv,
             sv_ui->user.username[0] ? sv_ui->user.username : "-",
             sv_ui->email_surv);
    snprintf(l2, sizeof(l2), "Module : %s (%s Niveau %d)",
             sc->nom_module, sc->filiere, sc->niveau);
    snprintf(l3, sizeof(l3), "Date : %s   |   Horaire : %s – %s   |   Salle : %s (%d places)",
             sc->date_exam, sc->heure_debut, sc->heure_fin, sc->nom_salle, sc->capacite_salle);
    snprintf(l4, sizeof(l4), "Bilan émargement : Convoqués : %d   |   Présents : %d   |   Absents : %d",
             sv_ui->nb_appel, nb_pres, nb_abs);

    cairo_move_to(cr, 50.0, by + 40.0); cairo_show_text(cr, l1);
    cairo_move_to(cr, 50.0, by + 57.0); cairo_show_text(cr, l2);
    cairo_move_to(cr, 50.0, by + 74.0); cairo_show_text(cr, l3);
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_move_to(cr, 50.0, by + 92.0); cairo_show_text(cr, l4);

    /* Liste nominative des étudiants pointés */
    double y = by + bh + 20.0;
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 10.5);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200);
    cairo_move_to(cr, 36.0, y);
    cairo_show_text(cr, "LISTE D'ÉMARGEMENT DES ÉTUDIANTS");
    y += 8.0;

    sv_pdf_entete_etudiants(cr, y, W);
    y += 22.0;

    static const double CX[5] = { 44.0, 96.0, 210.0, 405.0, 485.0 };
    for (int i = 0; i < sv_ui->nb_appel; i++) {
        if (y + 21.0 > H - 90.0) {
            cairo_show_page(cr);
            page++;
            sv_pdf_entete(cr, W, page, date_gen);
            y = 86.0;
            sv_pdf_entete_etudiants(cr, y, W);
            y += 22.0;
        }

        if (i % 2 == 0) cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        else            cairo_set_source_rgb(cr, 0.945, 0.961, 0.976);
        cairo_rectangle(cr, 36.0, y, W - 72.0, 20.0);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0.796, 0.835, 0.882);
        cairo_set_line_width(cr, 0.5);
        cairo_stroke(cr);

        const SurvEtudiantAppel *a = &sv_ui->appel[i];
        char pl[20], nomp[64], fil[24];
        snprintf(pl,   sizeof(pl),   "N° %d", a->place);
        snprintf(nomp, sizeof(nomp), "%.28s %.20s", a->nom, a->prenom);
        snprintf(fil,  sizeof(fil),  "%s N%d", a->filiere, a->niveau);

        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 8.5);
        cairo_set_source_rgb(cr, 0.059, 0.090, 0.165);
        cairo_move_to(cr, CX[0], y + 13.5); cairo_show_text(cr, pl);
        cairo_move_to(cr, CX[1], y + 13.5); cairo_show_text(cr, a->cne);
        cairo_move_to(cr, CX[2], y + 13.5); cairo_show_text(cr, nomp);
        cairo_move_to(cr, CX[3], y + 13.5); cairo_show_text(cr, fil);

        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        if (a->present) cairo_set_source_rgb(cr, 0.118, 0.420, 0.353); /* #1E6B5A */
        else            cairo_set_source_rgb(cr, 0.651, 0.259, 0.259); /* #A64242 */
        cairo_move_to(cr, CX[4], y + 13.5);
        cairo_show_text(cr, a->present ? "Présent" : "Absent");

        y += 20.0;
    }

    /* Section Incidents signalés */
    if (y + 70.0 > H - 70.0) {
        cairo_show_page(cr);
        page++;
        sv_pdf_entete(cr, W, page, date_gen);
        y = 86.0;
    } else {
        y += 18.0;
    }

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 10.5);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200);
    cairo_move_to(cr, 36.0, y);
    cairo_show_text(cr, "INCIDENTS SIGNALÉS DURANT L'ÉPREUVE");
    y += 12.0;

    if (nb_inc == 0) {
        sv_cairo_rounded_rect(cr, 36.0, y, W - 72.0, 28.0, 6.0);
        cairo_set_source_rgb(cr, 0.914, 0.965, 0.949); /* #E9F6F2 */
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0.184, 0.608, 0.510); /* #2F9B82 */
        cairo_set_line_width(cr, 0.8);
        cairo_stroke(cr);

        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 9.0);
        cairo_set_source_rgb(cr, 0.118, 0.420, 0.353); /* #1E6B5A */
        cairo_move_to(cr, 48.0, y + 17.5);
        cairo_show_text(cr, "Aucun incident signalé. Déroulement normal de l'épreuve.");
        y += 38.0;
    } else {
        for (int i = 0; i < nb_inc; i++) {
            if (y + 34.0 > H - 70.0) {
                cairo_show_page(cr);
                page++;
                sv_pdf_entete(cr, W, page, date_gen);
                y = 86.0;
            }
            sv_cairo_rounded_rect(cr, 36.0, y, W - 72.0, 28.0, 6.0);
            cairo_set_source_rgb(cr, 0.992, 0.961, 0.906); /* #FDF5E7 */
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, 0.953, 0.878, 0.745); /* #F3E0BE */
            cairo_set_line_width(cr, 0.7);
            cairo_stroke(cr);

            char iline[384];
            snprintf(iline, sizeof(iline), "[%s] %s%s : %.75s",
                     incs[i].type_incident,
                     incs[i].cne_etudiant[0] ? "CNE " : "",
                     incs[i].cne_etudiant[0] ? incs[i].cne_etudiant : "Général",
                     incs[i].observation);

            cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(cr, 8.6);
            cairo_set_source_rgb(cr, 0.059, 0.090, 0.165);
            cairo_move_to(cr, 46.0, y + 17.5);
            cairo_show_text(cr, iline);
            y += 33.0;
        }
    }

    /* Signature du surveillant */
    if (y + 45.0 > H - 45.0) {
        cairo_show_page(cr);
        page++;
        sv_pdf_entete(cr, W, page, date_gen);
        y = 90.0;
    } else {
        y += 14.0;
    }
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.059, 0.090, 0.165);
    char sig[192];
    snprintf(sig, sizeof(sig), "Signature du surveillant (%s %s) : ___________________________",
             sv_ui->prenom_surv, sv_ui->nom_surv);
    cairo_move_to(cr, 36.0, y + 14.0);
    cairo_show_text(cr, sig);

    cairo_show_page(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Rafraîchissement des vues                                         */
/* ------------------------------------------------------------------ */

static void sv_rafraichir_compteur_emargement(EspaceSurveillantUI *sv_ui) {
    if (sv_ui == NULL) return;
    int p = 0;
    for (int i = 0; i < sv_ui->nb_appel; i++) {
        if (sv_ui->appel[i].present) p++;
    }
    int tot = sv_ui->nb_appel;
    int abs = tot - p;
    char bp[48], ba[48], bt[48];
    snprintf(bp, sizeof(bp), "Présents : %d", p);
    snprintf(ba, sizeof(ba), "Absents : %d", abs);
    snprintf(bt, sizeof(bt), "Total convoqué%s : %d", tot > 1 ? "s" : "", tot);
    if (sv_ui->em_cnt_pres_lbl) gtk_label_set_text(GTK_LABEL(sv_ui->em_cnt_pres_lbl), bp);
    if (sv_ui->em_cnt_abs_lbl)  gtk_label_set_text(GTK_LABEL(sv_ui->em_cnt_abs_lbl),  ba);
    if (sv_ui->em_cnt_tot_lbl)  gtk_label_set_text(GTK_LABEL(sv_ui->em_cnt_tot_lbl),  bt);
}

typedef struct SvCheckCtx {
    EspaceSurveillantUI *sv_ui;
    int                  index_appel;
} SvCheckCtx;

static void on_em_present_toggled(GtkCheckButton *chk, gpointer data) {
    SvCheckCtx *ctx = (SvCheckCtx *)data;
    if (ctx->index_appel >= 0 && ctx->index_appel < ctx->sv_ui->nb_appel) {
        ctx->sv_ui->appel[ctx->index_appel].present = gtk_check_button_get_active(chk) ? 1 : 0;
        sv_rafraichir_compteur_emargement(ctx->sv_ui);
    }
}

static void sv_remplir_liste_emargement(EspaceSurveillantUI *sv_ui) {
    sv_vider_listbox(sv_ui->em_list_box);
    const char *rech = sv_ui->em_search_entry
        ? gtk_editable_get_text(GTK_EDITABLE(sv_ui->em_search_entry))
        : "";

    static const int W[6] = { 92, 130, 140, 140, 100, 95 };
    int trouves = 0;
    int premier_idx = -1;

    for (int i = 0; i < sv_ui->nb_appel; i++) {
        const SurvEtudiantAppel *a = &sv_ui->appel[i];
        if (rech != NULL && rech[0] != '\0') {
            if (!sv_contient_icase(a->cne, rech) &&
                !sv_contient_icase(a->nom, rech) &&
                !sv_contient_icase(a->prenom, rech)) {
                continue;
            }
        }
        if (premier_idx < 0) premier_idx = i;
        trouves++;

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char pl[24], fil[24];
        snprintf(pl,  sizeof(pl),  "N° %d (R%d)", a->place, a->rangee);
        snprintf(fil, sizeof(fil), "%s N%d", a->filiere, a->niveau);

        GtkWidget *w_pl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_size_request(w_pl, W[0], -1);
        GtkWidget *p_pl = gtk_label_new(pl);
        gtk_widget_add_css_class(p_pl, "pill-badge");
        gtk_widget_add_css_class(p_pl, "pill-royal");
        gtk_widget_add_css_class(p_pl, "num-tabular");
        gtk_box_append(GTK_BOX(w_pl), p_pl);
        if (sv_ui->em_sg[0]) gtk_size_group_add_widget(sv_ui->em_sg[0], w_pl);
        gtk_box_append(GTK_BOX(row), w_pl);

        const char *vals[3] = { a->cne, a->nom, a->prenom };
        for (int c = 0; c < 3; c++) {
            GtkWidget *lbl = gtk_label_new(vals[c]);
            gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
            gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
            gtk_widget_set_size_request(lbl, W[c + 1], -1);
            if (c == 1) gtk_widget_set_hexpand(lbl, TRUE);
            if (c == 0) gtk_widget_add_css_class(lbl, "num-tabular");
            if (sv_ui->em_sg[c + 1]) gtk_size_group_add_widget(sv_ui->em_sg[c + 1], lbl);
            gtk_box_append(GTK_BOX(row), lbl);
        }

        GtkWidget *w_fil = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_size_request(w_fil, W[4], -1);
        GtkWidget *p_fil = gtk_label_new(fil);
        gtk_widget_add_css_class(p_fil, "pill-badge");
        gtk_widget_add_css_class(p_fil, (i % 2 == 0) ? "pill-blue" : "pill-lav");
        gtk_widget_add_css_class(p_fil, "num-tabular");
        gtk_box_append(GTK_BOX(w_fil), p_fil);
        if (sv_ui->em_sg[4]) gtk_size_group_add_widget(sv_ui->em_sg[4], w_fil);
        gtk_box_append(GTK_BOX(row), w_fil);

        GtkWidget *chk = gtk_check_button_new_with_label("Présent");
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk), a->present ? TRUE : FALSE);
        gtk_widget_set_size_request(chk, W[5], -1);
        if (sv_ui->em_sg[5]) gtk_size_group_add_widget(sv_ui->em_sg[5], chk);

        SvCheckCtx *cctx = g_new0(SvCheckCtx, 1);
        cctx->sv_ui       = sv_ui;
        cctx->index_appel = i;
        g_signal_connect_data(chk, "toggled", G_CALLBACK(on_em_present_toggled),
                              cctx, free_sv_ctx, 0);
        gtk_box_append(GTK_BOX(row), chk);

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        gtk_list_box_append(GTK_LIST_BOX(sv_ui->em_list_box), lb_row);
    }

    if (sv_ui->em_verif_lbl != NULL) {
        if (rech == NULL || rech[0] == '\0') {
            sv_afficher_msg(sv_ui->em_verif_lbl, NULL, 0);
        } else if (trouves == 0) {
            sv_afficher_msg(sv_ui->em_verif_lbl,
                            "Vérification entrée : aucun étudiant inscrit dans cette salle pour cette recherche.",
                            1);
        } else if (trouves == 1) {
            const SurvEtudiantAppel *a = &sv_ui->appel[premier_idx];
            char okm[192];
            snprintf(okm, sizeof(okm),
                     "Autorisé : %s %s (%s) — %s N%d — Place N° %d (Rangée R%d)",
                     a->nom, a->prenom, a->cne, a->filiere, a->niveau, a->place, a->rangee);
            sv_afficher_msg(sv_ui->em_verif_lbl, okm, 0);
        } else {
            char okm[128];
            snprintf(okm, sizeof(okm),
                     "%d étudiant%s trouvé%s dans cette salle.",
                     trouves, trouves > 1 ? "s" : "", trouves > 1 ? "s" : "");
            sv_afficher_msg(sv_ui->em_verif_lbl, okm, 0);
        }
    }
    sv_rafraichir_compteur_emargement(sv_ui);
}

static const char *sv_classe_pill_incident(const char *type_inc) {
    if (type_inc == NULL) return "pill-sand";
    if (strstr(type_inc, "Retard") != NULL) return "pill-sand";
    if (strstr(type_inc, "fraude") != NULL || strstr(type_inc, "Absence") != NULL) return "pill-coral";
    return "pill-blue";
}

static void sv_remplir_incidents_liste(EspaceSurveillantUI *sv_ui) {
    sv_vider_box(sv_ui->inc_list_box);
    SurvIncident incs[MAX_SURV_INCIDENTS];
    int n = sv_charger_incidents_seance(sv_ui, incs, MAX_SURV_INCIDENTS);

    if (sv_ui->inc_count_lbl != NULL) {
        char cb[32];
        snprintf(cb, sizeof(cb), "%d incident%s", n, n > 1 ? "s" : "");
        gtk_label_set_text(GTK_LABEL(sv_ui->inc_count_lbl), cb);
        gtk_widget_remove_css_class(sv_ui->inc_count_lbl, "pill-mint");
        gtk_widget_remove_css_class(sv_ui->inc_count_lbl, "pill-sand");
        gtk_widget_add_css_class(sv_ui->inc_count_lbl, n == 0 ? "pill-mint" : "pill-sand");
    }

    if (n == 0) {
        GtkWidget *empty = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_widget_set_halign(empty, GTK_ALIGN_CENTER);
        gtk_widget_set_margin_top(empty, 18);
        gtk_widget_set_margin_bottom(empty, 18);

        GtkWidget *chk_circle = gtk_label_new("✓");
        gtk_widget_add_css_class(chk_circle, "surv-empty-circle");
        gtk_widget_set_halign(chk_circle, GTK_ALIGN_CENTER);

        GtkWidget *lbl = gtk_label_new("Aucun incident enregistré");
        gtk_widget_add_css_class(lbl, "section-title");
        gtk_widget_set_halign(lbl, GTK_ALIGN_CENTER);

        GtkWidget *sub = gtk_label_new("Le déroulement de cette séance est normal.");
        gtk_widget_add_css_class(sub, "muted");
        gtk_widget_set_halign(sub, GTK_ALIGN_CENTER);

        gtk_box_append(GTK_BOX(empty), chk_circle);
        gtk_box_append(GTK_BOX(empty), lbl);
        gtk_box_append(GTK_BOX(empty), sub);
        gtk_box_append(GTK_BOX(sv_ui->inc_list_box), empty);
        return;
    }

    for (int i = 0; i < n; i++) {
        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        gtk_widget_add_css_class(card, "surv-inc-card");

        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *tb = gtk_label_new(incs[i].type_incident);
        gtk_widget_add_css_class(tb, "pill-badge");
        gtk_widget_add_css_class(tb, sv_classe_pill_incident(incs[i].type_incident));

        char meta[96];
        snprintf(meta, sizeof(meta), "%s%s  •  %s",
                 incs[i].cne_etudiant[0] ? "CNE : " : "Incident général",
                 incs[i].cne_etudiant, incs[i].horodatage);
        GtkWidget *ml = gtk_label_new(meta);
        gtk_widget_add_css_class(ml, "muted");
        gtk_widget_add_css_class(ml, "num-tabular");
        gtk_box_append(GTK_BOX(top), tb);
        gtk_box_append(GTK_BOX(top), ml);

        GtkWidget *ob = gtk_label_new(incs[i].observation);
        gtk_label_set_wrap(GTK_LABEL(ob), TRUE);
        gtk_label_set_xalign(GTK_LABEL(ob), 0.0f);
        gtk_widget_set_halign(ob, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(card), top);
        gtk_box_append(GTK_BOX(card), ob);
        gtk_box_append(GTK_BOX(sv_ui->inc_list_box), card);
    }
}

static void sv_selectionner_seance(EspaceSurveillantUI *sv_ui, int idx, int maj_dropdowns) {
    if (sv_ui == NULL || sv_ui->nb_seances == 0) return;
    if (idx < 0 || idx >= sv_ui->nb_seances) idx = 0;
    sv_ui->idx_seance_sel = idx;

    if (maj_dropdowns) {
        sv_ui->em_sync_lock = 1;
        if (sv_ui->em_combo_seance)
            gtk_drop_down_set_selected(GTK_DROP_DOWN(sv_ui->em_combo_seance), (guint)idx);
        if (sv_ui->inc_combo_seance)
            gtk_drop_down_set_selected(GTK_DROP_DOWN(sv_ui->inc_combo_seance), (guint)idx);
        sv_ui->em_sync_lock = 0;
    }

    const SurvSeance *sc = &sv_ui->seances[idx];
    if (sv_ui->salle_info_lbl) {
        char inf[256];
        snprintf(inf, sizeof(inf),
                 "Salle : %s (%d places)  •  %s (%s N%d)  •  %s (%s - %s)",
                 sc->nom_salle, sc->capacite_salle,
                 sc->nom_module, sc->filiere, sc->niveau,
                 sc->date_exam, sc->heure_debut, sc->heure_fin);
        gtk_label_set_text(GTK_LABEL(sv_ui->salle_info_lbl), inf);
    }
    if (sv_ui->salle_legende_lbl) {
        char leg[192];
        snprintf(leg, sizeof(leg),
                 "Effectif convoqué : %d étudiant%s sur %d places disponibles.",
                 sc->nb_attendus, sc->nb_attendus > 1 ? "s" : "", sc->capacite_salle);
        gtk_label_set_text(GTK_LABEL(sv_ui->salle_legende_lbl), leg);
    }
    if (sv_ui->salle_drawing_area) {
        gtk_widget_queue_draw(sv_ui->salle_drawing_area);
    }

    sv_charger_appel_seance(sv_ui);
    sv_remplir_liste_emargement(sv_ui);
    sv_remplir_incidents_liste(sv_ui);
}

typedef struct SvSeanceBtnCtx {
    EspaceSurveillantUI *sv_ui;
    int                  index_seance;
    int                  ouvrir_emargement;
} SvSeanceBtnCtx;

static void on_sv_seance_card_clicked(GtkButton *b, gpointer data) {
    (void)b;
    SvSeanceBtnCtx *ctx = (SvSeanceBtnCtx *)data;
    sv_selectionner_seance(ctx->sv_ui, ctx->index_seance, 1);
    if (ctx->ouvrir_emargement) {
        sv_aller_page(ctx->sv_ui, SURV_PAGE_EMARGEMENT);
    } else {
        GtkWidget *parent = ctx->sv_ui->salles_list_box;
        for (GtkWidget *ch = gtk_widget_get_first_child(parent);
             ch != NULL; ch = gtk_widget_get_next_sibling(ch)) {
            if (ch == GTK_WIDGET(b)) gtk_widget_add_css_class(ch, "active");
            else                     gtk_widget_remove_css_class(ch, "active");
        }
    }
}

static void on_chrono_emarger_clicked(GtkButton *b, gpointer data) {
    (void)b;
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)data;
    if (sv_ui->chrono_idx_seance >= 0) {
        sv_selectionner_seance(sv_ui, sv_ui->chrono_idx_seance, 1);
        sv_aller_page(sv_ui, SURV_PAGE_EMARGEMENT);
    }
}

static void on_sv_combo_seance_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)pspec;
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)data;
    if (sv_ui->em_sync_lock) return;
    guint idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
    if ((int)idx < sv_ui->nb_seances) {
        sv_selectionner_seance(sv_ui, (int)idx, 1);
    }
}

static void on_em_search_changed(GtkEditable *ed, gpointer data) {
    (void)ed;
    sv_remplir_liste_emargement((EspaceSurveillantUI *)data);
}

static void on_enregistrer_emargement_clicked(GtkButton *b, gpointer data) {
    (void)b;
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)data;
    if (sv_ui->nb_seances == 0) return;

    sqlite3 *db = sv_ui->app_ui->db;
    int id_ex = sv_ui->seances[sv_ui->idx_seance_sel].id_examen;

    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    char horo[80] = "2027-01-12 08:30";
    if (tm_now) {
        snprintf(horo, sizeof(horo), "%04d-%02d-%02d %02d:%02d:%02d",
                 tm_now->tm_year + 1900, tm_now->tm_mon + 1, tm_now->tm_mday,
                 tm_now->tm_hour, tm_now->tm_min, tm_now->tm_sec);
    }

    sqlite3_exec(db, "BEGIN TRANSACTION;", NULL, NULL, NULL);
    const char *sql =
        "INSERT INTO emargements (id_examen, id_etudiant, present, horodatage) "
        "VALUES (?, ?, ?, ?) "
        "ON CONFLICT(id_examen, id_etudiant) DO UPDATE SET "
        "  present = excluded.present, horodatage = excluded.horodatage;";
    sqlite3_stmt *st = NULL;
    int ok = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        ok = 1;
        for (int i = 0; i < sv_ui->nb_appel; i++) {
            sqlite3_reset(st);
            sqlite3_clear_bindings(st);
            sqlite3_bind_int (st, 1, id_ex);
            sqlite3_bind_int (st, 2, sv_ui->appel[i].id_etudiant);
            sqlite3_bind_int (st, 3, sv_ui->appel[i].present ? 1 : 0);
            sqlite3_bind_text(st, 4, horo, -1, SQLITE_TRANSIENT);
            if (sqlite3_step(st) != SQLITE_DONE) ok = 0;
        }
        sqlite3_finalize(st);
    }
    sqlite3_exec(db, ok ? "COMMIT;" : "ROLLBACK;", NULL, NULL, NULL);

    if (ok) {
        int p = 0;
        for (int i = 0; i < sv_ui->nb_appel; i++) if (sv_ui->appel[i].present) p++;
        int abs = sv_ui->nb_appel - p;
        char msg[160];
        snprintf(msg, sizeof(msg),
                 "Émargement enregistré dans SQLite3 (%d présent%s, %d absent%s).",
                 p, p > 1 ? "s" : "", abs, abs > 1 ? "s" : "");
        sv_afficher_msg(sv_ui->em_msg_lbl, msg, 0);
    } else {
        sv_afficher_msg(sv_ui->em_msg_lbl, "Erreur lors de la sauvegarde de l'émargement.", 1);
    }
}

static void on_enregistrer_incident_clicked(GtkButton *b, gpointer data) {
    (void)b;
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)data;
    if (sv_ui->nb_seances == 0) return;

    GtkTextBuffer *tbuf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(sv_ui->inc_obs_view));
    GtkTextIter it_start, it_end;
    gtk_text_buffer_get_bounds(tbuf, &it_start, &it_end);
    char *obs_alloc = gtk_text_buffer_get_text(tbuf, &it_start, &it_end, FALSE);
    const char *obs = obs_alloc;
    const char *cne = gtk_editable_get_text(GTK_EDITABLE(sv_ui->inc_cne_entry));
    if (obs == NULL || obs[0] == '\0') {
        g_free(obs_alloc);
        sv_afficher_msg(sv_ui->inc_msg_lbl, "Veuillez saisir une observation pour l'incident.", 1);
        return;
    }

    guint t_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(sv_ui->inc_type_combo));
    const char *type_inc = (t_idx < 4) ? TYPES_INCIDENT[t_idx] : TYPES_INCIDENT[0];
    int id_ex = sv_ui->seances[sv_ui->idx_seance_sel].id_examen;

    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    char horo[80] = "2027-01-12 09:00";
    if (tm_now) {
        snprintf(horo, sizeof(horo), "%04d-%02d-%02d %02d:%02d",
                 tm_now->tm_year + 1900, tm_now->tm_mon + 1, tm_now->tm_mday,
                 tm_now->tm_hour, tm_now->tm_min);
    }

    sqlite3_stmt *st = NULL;
    int ok = 0;
    if (sqlite3_prepare_v2(sv_ui->app_ui->db,
            "INSERT INTO incidents_examen "
            "(id_examen, id_surveillant, type_incident, cne_etudiant, observation, horodatage) "
            "VALUES (?, ?, ?, ?, ?, ?);",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int (st, 1, id_ex);
        sqlite3_bind_int (st, 2, sv_ui->id_surveillant);
        sqlite3_bind_text(st, 3, type_inc,       -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 4, cne ? cne : "", -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 5, obs,            -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 6, horo,           -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(st) == SQLITE_DONE);
        sqlite3_finalize(st);
    }
    g_free(obs_alloc);

    if (ok) {
        gtk_editable_set_text(GTK_EDITABLE(sv_ui->inc_cne_entry), "");
        gtk_text_buffer_set_text(tbuf, "", 0);
        sv_afficher_msg(sv_ui->inc_msg_lbl, "Incident enregistré et ajouté au PV.", 0);
        sv_remplir_incidents_liste(sv_ui);
    } else {
        sv_afficher_msg(sv_ui->inc_msg_lbl, "Impossible d'enregistrer l'incident.", 1);
    }
}

static void on_sv_pv_save_done(GObject *src, GAsyncResult *res, gpointer data) {
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)data;
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (file != NULL) {
        char *path = g_file_get_path(file);
        int ok = sv_exporter_pv_pdf(sv_ui, path);
        GtkAlertDialog *dlg = gtk_alert_dialog_new(
            "%s", ok ? "Procès-Verbal PDF généré" : "Échec de génération du PV");
        char det[512];
        snprintf(det, sizeof(det),
                 ok ? "Le Procès-Verbal officiel a été enregistré :\n%s"
                    : "Impossible d'écrire le fichier :\n%s", path);
        gtk_alert_dialog_set_detail(dlg, det);
        gtk_alert_dialog_show(dlg, GTK_WINDOW(sv_ui->app_ui->fenetre));
        g_object_unref(dlg);
        g_free(path);
        g_object_unref(file);
    }
}

static void on_telecharger_pv_pdf_clicked(GtkButton *b, gpointer data) {
    (void)b;
    EspaceSurveillantUI *sv_ui = (EspaceSurveillantUI *)data;
    if (sv_ui->nb_seances == 0) {
        sv_afficher_msg(sv_ui->inc_msg_lbl, "Aucune séance affectée pour générer un PV.", 1);
        return;
    }

    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, "Télécharger le Procès-Verbal (.pdf)");
    char init_name[96];
    snprintf(init_name, sizeof(init_name), "PV_surveillance_ex%d.pdf",
             sv_ui->seances[sv_ui->idx_seance_sel].id_examen);
    gtk_file_dialog_set_initial_name(dlg, init_name);

    GtkFileFilter *flt = gtk_file_filter_new();
    gtk_file_filter_set_name(flt, "Document PDF (*.pdf)");
    gtk_file_filter_add_pattern(flt, "*.pdf");
    GListStore *store = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(store, flt);
    gtk_file_dialog_set_filters(dlg, G_LIST_MODEL(store));
    g_object_unref(flt);
    g_object_unref(store);

    gtk_file_dialog_save(dlg, GTK_WINDOW(sv_ui->app_ui->fenetre),
                         NULL, on_sv_pv_save_done, sv_ui);
    g_object_unref(dlg);
}

static void sv_rafraichir_tout(EspaceSurveillantUI *sv_ui) {
    if (sv_ui == NULL || sv_ui->id_surveillant <= 0) return;

    sv_charger_profil_et_seances(sv_ui);

    char init[4] = "SV";
    if (sv_ui->prenom_surv[0] && sv_ui->nom_surv[0]) {
        init[0] = (char)toupper((unsigned char)sv_ui->prenom_surv[0]);
        init[1] = (char)toupper((unsigned char)sv_ui->nom_surv[0]);
        init[2] = '\0';
    }
    char nom_complet[110];
    snprintf(nom_complet, sizeof(nom_complet), "%s %s", sv_ui->prenom_surv, sv_ui->nom_surv);
    char cnt_s[48];
    snprintf(cnt_s, sizeof(cnt_s), "%d séance%s affectée%s",
             sv_ui->nb_seances, sv_ui->nb_seances > 1 ? "s" : "", sv_ui->nb_seances > 1 ? "s" : "");

    gtk_label_set_text(GTK_LABEL(sv_ui->sb_avatar_lbl), init);
    gtk_label_set_text(GTK_LABEL(sv_ui->sb_nom_lbl),    nom_complet);
    gtk_label_set_text(GTK_LABEL(sv_ui->sb_email_lbl),
                       sv_ui->user.username[0] ? sv_ui->user.username : sv_ui->email_surv);
    gtk_label_set_text(GTK_LABEL(sv_ui->sb_count_lbl),  cnt_s);

    if (sv_ui->topbar_sub_lbl) {
        char tb[280];
        snprintf(tb, sizeof(tb), "%s  (%s)  •  %s",
                 nom_complet,
                 sv_ui->user.username[0] ? sv_ui->user.username : sv_ui->email_surv,
                 cnt_s);
        gtk_label_set_text(GTK_LABEL(sv_ui->topbar_sub_lbl), tb);
    }

    /* Remplir liste Emploi du temps (Onglet 1) + liste Mes Salles (Onglet 2) */
    sv_vider_box(sv_ui->edt_list_box);
    sv_vider_box(sv_ui->salles_list_box);

    /* Calculer d'abord la prochaine séance pour le liseré 3px #234E87 */
    sv_maj_chronometre(sv_ui);

    static const char *PASTEL_HOR[4] = { "pill-blue", "pill-lav", "pill-sand", "pill-mint" };
    const char *items[MAX_SURV_SEANCES + 1];
    char buf_items[MAX_SURV_SEANCES][192];
    for (int i = 0; i < sv_ui->nb_seances; i++) {
        const SurvSeance *sc = &sv_ui->seances[i];
        snprintf(buf_items[i], sizeof(buf_items[i]),
                 "%s %s-%s | %s (%s)",
                 sc->date_exam, sc->heure_debut, sc->heure_fin,
                 sc->nom_module, sc->nom_salle);
        items[i] = buf_items[i];

        /* Carte Onglet 1 : cliquable -> ouvre directement l'émargement */
        GtkWidget *b1 = gtk_button_new();
        gtk_widget_add_css_class(b1, "surv-seance-card");
        if (i == sv_ui->chrono_idx_seance)
            gtk_widget_add_css_class(b1, "surv-seance-next");
        GtkWidget *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);

        char hor[40];
        snprintf(hor, sizeof(hor), "%s\n%s – %s", sc->date_exam, sc->heure_debut, sc->heure_fin);
        GtkWidget *b_hor = gtk_label_new(hor);
        gtk_widget_add_css_class(b_hor, "stu-badge-time");
        gtk_widget_add_css_class(b_hor, PASTEL_HOR[i % 4]);
        gtk_widget_add_css_class(b_hor, "num-tabular");
        gtk_label_set_justify(GTK_LABEL(b_hor), GTK_JUSTIFY_CENTER);
        gtk_widget_set_valign(b_hor, GTK_ALIGN_CENTER);

        GtkWidget *col1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        gtk_widget_set_hexpand(col1, TRUE);
        GtkWidget *t1 = gtk_label_new(sc->nom_module);
        gtk_widget_add_css_class(t1, "stu-mod-title");
        gtk_widget_set_halign(t1, GTK_ALIGN_START);
        char m1[160];
        snprintf(m1, sizeof(m1), "%s Niveau %d  •  Salle : %s (%d places)  •  %d étudiant%s attendu%s",
                 sc->filiere, sc->niveau, sc->nom_salle, sc->capacite_salle,
                 sc->nb_attendus, sc->nb_attendus > 1 ? "s" : "", sc->nb_attendus > 1 ? "s" : "");
        GtkWidget *l1 = gtk_label_new(m1);
        gtk_widget_add_css_class(l1, "muted");
        gtk_widget_add_css_class(l1, "num-tabular");
        gtk_widget_set_halign(l1, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(col1), t1);
        gtk_box_append(GTK_BOX(col1), l1);

        GtkWidget *cta = gtk_label_new("Ouvrir émargement →");
        gtk_widget_add_css_class(cta, "stu-pill-soft");
        gtk_widget_set_valign(cta, GTK_ALIGN_CENTER);

        gtk_box_append(GTK_BOX(r1), b_hor);
        gtk_box_append(GTK_BOX(r1), col1);
        gtk_box_append(GTK_BOX(r1), cta);
        gtk_button_set_child(GTK_BUTTON(b1), r1);

        SvSeanceBtnCtx *ctx1 = g_new0(SvSeanceBtnCtx, 1);
        ctx1->sv_ui = sv_ui; ctx1->index_seance = i; ctx1->ouvrir_emargement = 1;
        g_signal_connect_data(b1, "clicked", G_CALLBACK(on_sv_seance_card_clicked),
                              ctx1, free_sv_ctx, 0);
        gtk_box_append(GTK_BOX(sv_ui->edt_list_box), b1);

        /* Carte Onglet 2 : Mes Salles */
        GtkWidget *b2 = gtk_button_new();
        gtk_widget_add_css_class(b2, "stu-salle-item");
        if (i == sv_ui->idx_seance_sel) gtk_widget_add_css_class(b2, "active");
        GtkWidget *c2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        GtkWidget *top2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *sb2 = gtk_label_new(sc->nom_salle);
        gtk_widget_add_css_class(sb2, "stu-badge-room");
        gtk_widget_add_css_class(sb2, "num-tabular");
        char att_s[32];
        snprintf(att_s, sizeof(att_s), "%d / %d places", sc->nb_attendus, sc->capacite_salle);
        GtkWidget *pb2 = gtk_label_new(att_s);
        gtk_widget_add_css_class(pb2, "stu-pill-soft");
        gtk_widget_add_css_class(pb2, "num-tabular");
        gtk_widget_set_hexpand(pb2, TRUE);
        gtk_widget_set_halign(pb2, GTK_ALIGN_END);
        gtk_box_append(GTK_BOX(top2), sb2);
        gtk_box_append(GTK_BOX(top2), pb2);

        GtkWidget *lm2 = gtk_label_new(sc->nom_module);
        gtk_widget_add_css_class(lm2, "stu-mod-title");
        gtk_widget_set_halign(lm2, GTK_ALIGN_START);
        char inf2[64];
        snprintf(inf2, sizeof(inf2), "%s (%s – %s)", sc->date_exam, sc->heure_debut, sc->heure_fin);
        GtkWidget *li2 = gtk_label_new(inf2);
        gtk_widget_add_css_class(li2, "muted");
        gtk_widget_add_css_class(li2, "num-tabular");
        gtk_widget_set_halign(li2, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(c2), top2);
        gtk_box_append(GTK_BOX(c2), lm2);
        gtk_box_append(GTK_BOX(c2), li2);
        gtk_button_set_child(GTK_BUTTON(b2), c2);

        SvSeanceBtnCtx *ctx2 = g_new0(SvSeanceBtnCtx, 1);
        ctx2->sv_ui = sv_ui; ctx2->index_seance = i; ctx2->ouvrir_emargement = 0;
        g_signal_connect_data(b2, "clicked", G_CALLBACK(on_sv_seance_card_clicked),
                              ctx2, free_sv_ctx, 0);
        gtk_box_append(GTK_BOX(sv_ui->salles_list_box), b2);
    }

    if (sv_ui->nb_seances == 0) {
        items[0] = "Aucune séance affectée";
        items[1] = NULL;
        GtkWidget *v = gtk_label_new("Aucune séance de surveillance affectée à votre compte.");
        gtk_widget_add_css_class(v, "muted");
        gtk_box_append(GTK_BOX(sv_ui->edt_list_box), v);
    } else {
        items[sv_ui->nb_seances] = NULL;
    }

    sv_ui->em_sync_lock = 1;
    GtkStringList *sl_em  = gtk_string_list_new(items);
    GtkStringList *sl_inc = gtk_string_list_new(items);
    gtk_drop_down_set_model(GTK_DROP_DOWN(sv_ui->em_combo_seance),  G_LIST_MODEL(sl_em));
    gtk_drop_down_set_model(GTK_DROP_DOWN(sv_ui->inc_combo_seance), G_LIST_MODEL(sl_inc));
    g_object_unref(sl_em);
    g_object_unref(sl_inc);
    sv_ui->em_sync_lock = 0;

    if (sv_ui->timer_id == 0) {
        sv_ui->timer_id = g_timeout_add_seconds(1, on_sv_timer_tick, sv_ui);
    }
    sv_selectionner_seance(sv_ui, sv_ui->idx_seance_sel, 1);
}

/* ------------------------------------------------------------------ */
/*  Construction des 4 onglets                                        */
/* ------------------------------------------------------------------ */

static GtkWidget *creer_onglet_surv_dashboard(EspaceSurveillantUI *sv_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 22);
    gtk_widget_set_margin_bottom(wrap, 22);
    gtk_widget_set_margin_start(wrap, 24);
    gtk_widget_set_margin_end(wrap, 24);

    /* Bandeau Chronomètre en direct : blanc -> bleu glacier + barre gauche 4px #234E87 */
    sv_ui->chrono_banner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(sv_ui->chrono_banner, "stu-next-banner");

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    sv_ui->chrono_badge_lbl = gtk_label_new("PROCHAINE SURVEILLANCE");
    gtk_widget_add_css_class(sv_ui->chrono_badge_lbl, "stu-next-micro");
    GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(sp, TRUE);
    sv_ui->chrono_time_lbl = gtk_label_new("00:00:00");
    gtk_widget_add_css_class(sv_ui->chrono_time_lbl, "pill-badge");
    gtk_widget_add_css_class(sv_ui->chrono_time_lbl, "pill-sand");
    gtk_widget_add_css_class(sv_ui->chrono_time_lbl, "num-tabular");
    gtk_box_append(GTK_BOX(top), sv_ui->chrono_badge_lbl);
    gtk_box_append(GTK_BOX(top), sp);
    gtk_box_append(GTK_BOX(top), sv_ui->chrono_time_lbl);

    GtkWidget *mid = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_hexpand(txt, TRUE);
    sv_ui->chrono_title_lbl = gtk_label_new("");
    gtk_widget_add_css_class(sv_ui->chrono_title_lbl, "stu-next-title");
    gtk_widget_set_halign(sv_ui->chrono_title_lbl, GTK_ALIGN_START);
    sv_ui->chrono_meta_lbl = gtk_label_new("");
    gtk_widget_add_css_class(sv_ui->chrono_meta_lbl, "stu-next-meta");
    gtk_widget_add_css_class(sv_ui->chrono_meta_lbl, "num-tabular");
    gtk_widget_set_halign(sv_ui->chrono_meta_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(txt), sv_ui->chrono_title_lbl);
    gtk_box_append(GTK_BOX(txt), sv_ui->chrono_meta_lbl);

    sv_ui->chrono_btn_emarger = gtk_button_new_with_label("Feuille d'émargement");
    gtk_widget_add_css_class(sv_ui->chrono_btn_emarger, "btn-primary");
    gtk_widget_add_css_class(sv_ui->chrono_btn_emarger, "stu-btn-compact");
    gtk_widget_set_valign(sv_ui->chrono_btn_emarger, GTK_ALIGN_END);
    g_signal_connect(sv_ui->chrono_btn_emarger, "clicked",
                     G_CALLBACK(on_chrono_emarger_clicked), sv_ui);

    gtk_box_append(GTK_BOX(mid), txt);
    gtk_box_append(GTK_BOX(mid), sv_ui->chrono_btn_emarger);
    gtk_box_append(GTK_BOX(sv_ui->chrono_banner), top);
    gtk_box_append(GTK_BOX(sv_ui->chrono_banner), mid);
    gtk_box_append(GTK_BOX(wrap), sv_ui->chrono_banner);

    GtkWidget *t = gtk_label_new("Mon Emploi du temps de Surveillance");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    GtkWidget *st = gtk_label_new(
        "Cliquez sur une séance pour ouvrir directement sa feuille d'émargement.");
    gtk_widget_add_css_class(st, "muted");
    gtk_widget_set_halign(st, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(wrap), t);
    gtk_box_append(GTK_BOX(wrap), st);

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc, TRUE);
    sv_ui->edt_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), sv_ui->edt_list_box);
    gtk_box_append(GTK_BOX(wrap), sc);

    return wrap;
}

static GtkWidget *creer_onglet_surv_salles(EspaceSurveillantUI *sv_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 22);
    gtk_widget_set_margin_bottom(wrap, 22);
    gtk_widget_set_margin_start(wrap, 24);
    gtk_widget_set_margin_end(wrap, 24);

    GtkWidget *t = gtk_label_new("Mes Salles & Plan de Placement");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(wrap), t);

    GtkWidget *split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_vexpand(split, TRUE);

    GtkWidget *g_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(g_card, "card");
    gtk_widget_set_size_request(g_card, 320, -1);
    GtkWidget *gl = gtk_label_new("Salles affectées");
    gtk_widget_add_css_class(gl, "section-title");
    gtk_widget_set_halign(gl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(g_card), gl);

    GtkWidget *sc_l = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc_l, TRUE);
    sv_ui->salles_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc_l), sv_ui->salles_list_box);
    gtk_box_append(GTK_BOX(g_card), sc_l);

    GtkWidget *d_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(d_card, "card");
    gtk_widget_set_hexpand(d_card, TRUE);
    gtk_widget_set_vexpand(d_card, TRUE);

    sv_ui->salle_info_lbl = gtk_label_new("Plan de salle");
    gtk_widget_add_css_class(sv_ui->salle_info_lbl, "section-title");
    gtk_widget_add_css_class(sv_ui->salle_info_lbl, "num-tabular");
    gtk_label_set_wrap(GTK_LABEL(sv_ui->salle_info_lbl), TRUE);
    gtk_widget_set_halign(sv_ui->salle_info_lbl, GTK_ALIGN_START);

    sv_ui->salle_drawing_area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(sv_ui->salle_drawing_area, TRUE);
    gtk_widget_set_vexpand(sv_ui->salle_drawing_area, TRUE);
    gtk_widget_set_size_request(sv_ui->salle_drawing_area, 420, 360);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(sv_ui->salle_drawing_area),
                                   sv_dessiner_plan_salle, sv_ui, NULL);

    sv_ui->salle_legende_lbl = gtk_label_new("");
    gtk_widget_add_css_class(sv_ui->salle_legende_lbl, "pill-badge");
    gtk_widget_add_css_class(sv_ui->salle_legende_lbl, "pill-mint");
    gtk_widget_add_css_class(sv_ui->salle_legende_lbl, "num-tabular");
    gtk_widget_set_halign(sv_ui->salle_legende_lbl, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(d_card), sv_ui->salle_info_lbl);
    gtk_box_append(GTK_BOX(d_card), sv_ui->salle_drawing_area);
    gtk_box_append(GTK_BOX(d_card), sv_ui->salle_legende_lbl);

    gtk_box_append(GTK_BOX(split), g_card);
    gtk_box_append(GTK_BOX(split), d_card);
    gtk_box_append(GTK_BOX(wrap), split);
    return wrap;
}

static GtkWidget *creer_onglet_surv_emargement(EspaceSurveillantUI *sv_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 22);
    gtk_widget_set_margin_bottom(wrap, 22);
    gtk_widget_set_margin_start(wrap, 24);
    gtk_widget_set_margin_end(wrap, 24);

    GtkWidget *t = gtk_label_new("Émargement & Présences des Étudiants");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(wrap), t);

    /* Barre de contrôle : Séance + Recherche CNE/Nom + Enregistrer */
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(bar, "card");

    static const char *VIDE[2] = { "Aucune séance", NULL };
    sv_ui->em_combo_seance = gtk_drop_down_new_from_strings(VIDE);
    gtk_widget_set_size_request(sv_ui->em_combo_seance, 330, -1);
    g_signal_connect(sv_ui->em_combo_seance, "notify::selected",
                     G_CALLBACK(on_sv_combo_seance_changed), sv_ui);

    sv_ui->em_search_entry = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(sv_ui->em_search_entry),
                                   "Vérifier à l'entrée : CNE ou Nom...");
    gtk_widget_set_hexpand(sv_ui->em_search_entry, TRUE);
    g_signal_connect(sv_ui->em_search_entry, "changed",
                     G_CALLBACK(on_em_search_changed), sv_ui);

    GtkWidget *b_save = gtk_button_new_with_label("Enregistrer l'émargement");
    gtk_widget_add_css_class(b_save, "btn-primary");
    g_signal_connect(b_save, "clicked",
                     G_CALLBACK(on_enregistrer_emargement_clicked), sv_ui);

    gtk_box_append(GTK_BOX(bar), sv_ui->em_combo_seance);
    gtk_box_append(GTK_BOX(bar), sv_ui->em_search_entry);
    gtk_box_append(GTK_BOX(bar), b_save);
    gtk_box_append(GTK_BOX(wrap), bar);

    sv_ui->em_verif_lbl = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(sv_ui->em_verif_lbl), TRUE);
    gtk_widget_set_visible(sv_ui->em_verif_lbl, FALSE);
    gtk_box_append(GTK_BOX(wrap), sv_ui->em_verif_lbl);

    sv_ui->em_msg_lbl = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(sv_ui->em_msg_lbl), TRUE);
    gtk_widget_set_visible(sv_ui->em_msg_lbl, FALSE);
    gtk_box_append(GTK_BOX(wrap), sv_ui->em_msg_lbl);

    /* Carte tableau compacte + 3 pastilles distinctes */
    GtkWidget *tbl_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(tbl_card, "card");
    gtk_widget_set_vexpand(tbl_card, FALSE);
    gtk_widget_set_valign(tbl_card, GTK_ALIGN_START);

    GtkWidget *cnt_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    sv_ui->em_cnt_pres_lbl = gtk_label_new("Présents : 0");
    gtk_widget_add_css_class(sv_ui->em_cnt_pres_lbl, "pill-badge");
    gtk_widget_add_css_class(sv_ui->em_cnt_pres_lbl, "pill-mint");
    gtk_widget_add_css_class(sv_ui->em_cnt_pres_lbl, "num-tabular");

    sv_ui->em_cnt_abs_lbl = gtk_label_new("Absents : 0");
    gtk_widget_add_css_class(sv_ui->em_cnt_abs_lbl, "pill-badge");
    gtk_widget_add_css_class(sv_ui->em_cnt_abs_lbl, "pill-coral");
    gtk_widget_add_css_class(sv_ui->em_cnt_abs_lbl, "num-tabular");

    sv_ui->em_cnt_tot_lbl = gtk_label_new("Total convoqué : 0");
    gtk_widget_add_css_class(sv_ui->em_cnt_tot_lbl, "pill-badge");
    gtk_widget_add_css_class(sv_ui->em_cnt_tot_lbl, "pill-royal");
    gtk_widget_add_css_class(sv_ui->em_cnt_tot_lbl, "num-tabular");

    gtk_box_append(GTK_BOX(cnt_row), sv_ui->em_cnt_pres_lbl);
    gtk_box_append(GTK_BOX(cnt_row), sv_ui->em_cnt_abs_lbl);
    gtk_box_append(GTK_BOX(cnt_row), sv_ui->em_cnt_tot_lbl);
    gtk_box_append(GTK_BOX(tbl_card), cnt_row);

    static const char *COLS[6] = { "PLACE", "CNE", "NOM", "PRÉNOM", "FILIÈRE", "PRÉSENT" };
    static const int W[6]      = { 92, 130, 140, 140, 100, 95 };
    GtkWidget *hd = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(hd, "table-header");
    for (int c = 0; c < 6; c++) {
        sv_ui->em_sg[c] = gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
        GtkWidget *lbl = gtk_label_new(COLS[c]);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_widget_set_size_request(lbl, W[c], -1);
        if (c == 2) gtk_widget_set_hexpand(lbl, TRUE);
        gtk_size_group_add_widget(sv_ui->em_sg[c], lbl);
        gtk_box_append(GTK_BOX(hd), lbl);
    }

    sv_ui->em_list_box = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(sv_ui->em_list_box), GTK_SELECTION_NONE);
    gtk_widget_add_css_class(sv_ui->em_list_box, "table-box");

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sc), TRUE);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(sc), 440);
    gtk_widget_set_vexpand(sc, FALSE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), sv_ui->em_list_box);

    GtkWidget *help_lbl = gtk_label_new(
        "Cochez chaque étudiant présent à l'entrée ou en salle, puis cliquez sur « Enregistrer l'émargement ».");
    gtk_widget_add_css_class(help_lbl, "muted");
    gtk_widget_set_halign(help_lbl, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(tbl_card), hd);
    gtk_box_append(GTK_BOX(tbl_card), sc);
    gtk_box_append(GTK_BOX(tbl_card), help_lbl);
    gtk_box_append(GTK_BOX(wrap), tbl_card);
    return wrap;
}

static GtkWidget *creer_onglet_surv_incidents(EspaceSurveillantUI *sv_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 22);
    gtk_widget_set_margin_bottom(wrap, 22);
    gtk_widget_set_margin_start(wrap, 24);
    gtk_widget_set_margin_end(wrap, 24);

    GtkWidget *hd_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *t = gtk_label_new("Incidents & Procès-Verbal (PV) Officiel");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_hexpand(t, TRUE);
    gtk_widget_set_halign(t, GTK_ALIGN_START);

    GtkWidget *b_pv = gtk_button_new_with_label("Télécharger le PV (.pdf)");
    gtk_widget_add_css_class(b_pv, "stu-btn-outline");
    g_signal_connect(b_pv, "clicked",
                     G_CALLBACK(on_telecharger_pv_pdf_clicked), sv_ui);

    gtk_box_append(GTK_BOX(hd_row), t);
    gtk_box_append(GTK_BOX(hd_row), b_pv);
    gtk_box_append(GTK_BOX(wrap), hd_row);

    GtkWidget *split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_vexpand(split, FALSE);
    gtk_widget_set_valign(split, GTK_ALIGN_START);

    /* Formulaire d'incident compact à gauche */
    GtkWidget *form_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(form_card, "card");
    gtk_widget_set_size_request(form_card, 390, -1);
    gtk_widget_set_valign(form_card, GTK_ALIGN_START);

    GtkWidget *f_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *f_ico_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(f_ico_box, "kpi-ico");
    gtk_widget_add_css_class(f_ico_box, "kpi-ico-sand");
    GtkWidget *f_ico = gtk_image_new_from_icon_name("dialog-warning-symbolic");
    gtk_widget_set_halign(f_ico, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(f_ico, GTK_ALIGN_CENTER);
    gtk_widget_set_vexpand(f_ico, TRUE);
    gtk_box_append(GTK_BOX(f_ico_box), f_ico);

    GtkWidget *ft = gtk_label_new("Signaler un incident");
    gtk_widget_add_css_class(ft, "section-title");
    gtk_widget_set_halign(ft, GTK_ALIGN_START);
    gtk_widget_set_valign(ft, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(f_hdr), f_ico_box);
    gtk_box_append(GTK_BOX(f_hdr), ft);
    gtk_box_append(GTK_BOX(form_card), f_hdr);

    GtkWidget *ls = gtk_label_new("Séance concernée");
    gtk_widget_add_css_class(ls, "field-label"); gtk_widget_set_halign(ls, GTK_ALIGN_START);
    static const char *VIDE[2] = { "Aucune séance", NULL };
    sv_ui->inc_combo_seance = gtk_drop_down_new_from_strings(VIDE);
    g_signal_connect(sv_ui->inc_combo_seance, "notify::selected",
                     G_CALLBACK(on_sv_combo_seance_changed), sv_ui);

    GtkWidget *lt = gtk_label_new("Type d'incident");
    gtk_widget_add_css_class(lt, "field-label"); gtk_widget_set_halign(lt, GTK_ALIGN_START);
    sv_ui->inc_type_combo = gtk_drop_down_new_from_strings(TYPES_INCIDENT);

    GtkWidget *lc = gtk_label_new("CNE étudiant concerné (optionnel)");
    gtk_widget_add_css_class(lc, "field-label"); gtk_widget_set_halign(lc, GTK_ALIGN_START);
    sv_ui->inc_cne_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(sv_ui->inc_cne_entry), "ex : M12345678");

    GtkWidget *lo = gtk_label_new("Observation");
    gtk_widget_add_css_class(lo, "field-label"); gtk_widget_set_halign(lo, GTK_ALIGN_START);
    GtkWidget *obs_frame = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(obs_frame, "stu-obs-frame");
    sv_ui->inc_obs_view = gtk_text_view_new();
    gtk_widget_add_css_class(sv_ui->inc_obs_view, "stu-obs-view");
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(sv_ui->inc_obs_view), GTK_WRAP_WORD_CHAR);
    gtk_widget_set_size_request(sv_ui->inc_obs_view, -1, 88);
    gtk_box_append(GTK_BOX(obs_frame), sv_ui->inc_obs_view);

    sv_ui->inc_msg_lbl = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(sv_ui->inc_msg_lbl), TRUE);
    gtk_widget_set_visible(sv_ui->inc_msg_lbl, FALSE);

    GtkWidget *b_inc = gtk_button_new_with_label("Enregistrer l'incident");
    gtk_widget_add_css_class(b_inc, "btn-primary");
    g_signal_connect(b_inc, "clicked",
                     G_CALLBACK(on_enregistrer_incident_clicked), sv_ui);

    gtk_box_append(GTK_BOX(form_card), ls);
    gtk_box_append(GTK_BOX(form_card), sv_ui->inc_combo_seance);
    gtk_box_append(GTK_BOX(form_card), lt);
    gtk_box_append(GTK_BOX(form_card), sv_ui->inc_type_combo);
    gtk_box_append(GTK_BOX(form_card), lc);
    gtk_box_append(GTK_BOX(form_card), sv_ui->inc_cne_entry);
    gtk_box_append(GTK_BOX(form_card), lo);
    gtk_box_append(GTK_BOX(form_card), obs_frame);
    gtk_box_append(GTK_BOX(form_card), sv_ui->inc_msg_lbl);
    gtk_box_append(GTK_BOX(form_card), b_inc);

    /* Liste des incidents à droite (compacte et rassurante) */
    GtkWidget *list_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(list_card, "card");
    gtk_widget_set_hexpand(list_card, TRUE);
    gtk_widget_set_valign(list_card, GTK_ALIGN_START);

    GtkWidget *l_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *lt2 = gtk_label_new("Incidents enregistrés pour la séance");
    gtk_widget_add_css_class(lt2, "section-title");
    gtk_widget_set_hexpand(lt2, TRUE);
    gtk_widget_set_halign(lt2, GTK_ALIGN_START);
    sv_ui->inc_count_lbl = gtk_label_new("0 incident");
    gtk_widget_add_css_class(sv_ui->inc_count_lbl, "pill-badge");
    gtk_widget_add_css_class(sv_ui->inc_count_lbl, "pill-mint");
    gtk_widget_add_css_class(sv_ui->inc_count_lbl, "num-tabular");
    gtk_box_append(GTK_BOX(l_hdr), lt2);
    gtk_box_append(GTK_BOX(l_hdr), sv_ui->inc_count_lbl);
    gtk_box_append(GTK_BOX(list_card), l_hdr);

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sc), TRUE);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(sc), 340);
    gtk_widget_set_vexpand(sc, FALSE);
    sv_ui->inc_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), sv_ui->inc_list_box);
    gtk_box_append(GTK_BOX(list_card), sc);

    GtkWidget *note = gtk_label_new(
        "Tous les incidents enregistrés ici sont automatiquement inclus dans le Procès-Verbal PDF officiel de la séance.");
    gtk_widget_add_css_class(note, "surv-info-note");
    gtk_label_set_wrap(GTK_LABEL(note), TRUE);
    gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
    gtk_box_append(GTK_BOX(list_card), note);

    gtk_box_append(GTK_BOX(split), form_card);
    gtk_box_append(GTK_BOX(split), list_card);
    gtk_box_append(GTK_BOX(wrap), split);
    return wrap;
}

/* ------------------------------------------------------------------ */
/*  API publique                                                      */
/* ------------------------------------------------------------------ */

GtkWidget *espace_surveillant_creer(AppUI *app_ui, GCallback on_logout_cb) {
    EspaceSurveillantUI *sv_ui = g_new0(EspaceSurveillantUI, 1);
    sv_ui->app_ui = app_ui;
    sv_ui->chrono_idx_seance = -1;
    app_ui->espace_surveillant = sv_ui;

    GtkWidget *racine = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(racine, TRUE);
    gtk_widget_set_vexpand(racine, TRUE);
    g_signal_connect(racine, "destroy", G_CALLBACK(on_sv_root_destroy), sv_ui);

    /* Sidebar */
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(sidebar, "stu-sidebar");
    gtk_widget_set_size_request(sidebar, 245, -1);

    GtkWidget *brand = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_bottom(brand, 20);
    gtk_widget_set_margin_start(brand, 6);
    GtkWidget *logo = gtk_label_new("PE");
    gtk_widget_add_css_class(logo, "stu-logo-badge");
    GtkWidget *bt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    GtkWidget *b1 = gtk_label_new("ENSAH");
    gtk_widget_add_css_class(b1, "brand-title"); gtk_widget_set_halign(b1, GTK_ALIGN_START);
    GtkWidget *b2 = gtk_label_new("Surveillants");
    gtk_widget_add_css_class(b2, "brand-sub");   gtk_widget_set_halign(b2, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(bt), b1);
    gtk_box_append(GTK_BOX(bt), b2);
    gtk_box_append(GTK_BOX(brand), logo);
    gtk_box_append(GTK_BOX(brand), bt);
    gtk_box_append(GTK_BOX(sidebar), brand);

    static const char *NAV_LBL[SURV_NAV_COUNT] = {
        "Tableau de bord",
        "Mes Salles",
        "Émargement",
        "Incidents & PV"
    };
    static const char *NAV_ICO[SURV_NAV_COUNT] = {
        "view-grid-symbolic",
        "go-home-symbolic",
        "view-list-symbolic",
        "document-edit-symbolic"
    };

    for (int i = 0; i < SURV_NAV_COUNT; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "stu-nav-btn");
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        gtk_box_append(GTK_BOX(row), gtk_image_new_from_icon_name(NAV_ICO[i]));
        GtkWidget *lbl = gtk_label_new(NAV_LBL[i]);
        gtk_widget_set_hexpand(lbl, TRUE);
        gtk_widget_set_halign(lbl, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(row), lbl);
        gtk_button_set_child(GTK_BUTTON(btn), row);

        SvNavCtx *ctx = g_new0(SvNavCtx, 1);
        ctx->sv_ui = sv_ui; ctx->page = (SurvPageId)i;
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_sv_nav_clicked),
                              ctx, free_sv_ctx, 0);
        sv_ui->nav_btns[i] = btn;
        gtk_box_append(GTK_BOX(sidebar), btn);
    }

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(sidebar), spacer);

    /* Fiche profil surveillant en bas à gauche */
    GtkWidget *p_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(p_card, "stu-profile-card");

    GtkWidget *p_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    sv_ui->sb_avatar_lbl = gtk_label_new("SV");
    gtk_widget_add_css_class(sv_ui->sb_avatar_lbl, "stu-avatar");
    gtk_widget_set_valign(sv_ui->sb_avatar_lbl, GTK_ALIGN_CENTER);

    GtkWidget *p_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_widget_set_hexpand(p_txt, TRUE);
    sv_ui->sb_nom_lbl = gtk_label_new("Surveillant");
    gtk_widget_add_css_class(sv_ui->sb_nom_lbl, "stu-profile-name");
    gtk_label_set_ellipsize(GTK_LABEL(sv_ui->sb_nom_lbl), PANGO_ELLIPSIZE_END);
    gtk_widget_set_halign(sv_ui->sb_nom_lbl, GTK_ALIGN_START);

    sv_ui->sb_email_lbl = gtk_label_new("");
    gtk_widget_add_css_class(sv_ui->sb_email_lbl, "stu-profile-meta");
    gtk_label_set_ellipsize(GTK_LABEL(sv_ui->sb_email_lbl), PANGO_ELLIPSIZE_END);
    gtk_widget_set_halign(sv_ui->sb_email_lbl, GTK_ALIGN_START);

    sv_ui->sb_count_lbl = gtk_label_new("");
    gtk_widget_add_css_class(sv_ui->sb_count_lbl, "stu-profile-meta");
    gtk_widget_add_css_class(sv_ui->sb_count_lbl, "num-tabular");
    gtk_widget_set_halign(sv_ui->sb_count_lbl, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(p_txt), sv_ui->sb_nom_lbl);
    gtk_box_append(GTK_BOX(p_txt), sv_ui->sb_email_lbl);
    gtk_box_append(GTK_BOX(p_txt), sv_ui->sb_count_lbl);
    gtk_box_append(GTK_BOX(p_top), sv_ui->sb_avatar_lbl);
    gtk_box_append(GTK_BOX(p_top), p_txt);

    GtkWidget *b_out = gtk_button_new_with_label("Déconnexion");
    gtk_widget_add_css_class(b_out, "btn-logout");
    gtk_widget_add_css_class(b_out, "stu-btn-compact");
    g_signal_connect(b_out, "clicked", on_logout_cb, app_ui);

    gtk_box_append(GTK_BOX(p_card), p_top);
    gtk_box_append(GTK_BOX(p_card), b_out);
    gtk_box_append(GTK_BOX(sidebar), p_card);

    /* Zone droite (topbar + GtkStack) */
    GtkWidget *contenu = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(contenu, TRUE);
    gtk_widget_set_vexpand(contenu, TRUE);

    GtkWidget *topbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(topbar, "stu-topbar");
    GtkWidget *tb_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(tb_txt, TRUE);
    GtkWidget *tb_tit = gtk_label_new("Espace Surveillant — ENSAH");
    gtk_widget_add_css_class(tb_tit, "section-title");
    gtk_widget_set_halign(tb_tit, GTK_ALIGN_START);
    sv_ui->topbar_sub_lbl = gtk_label_new("");
    gtk_widget_add_css_class(sv_ui->topbar_sub_lbl, "muted");
    gtk_widget_add_css_class(sv_ui->topbar_sub_lbl, "num-tabular");
    gtk_widget_set_halign(sv_ui->topbar_sub_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(tb_txt), tb_tit);
    gtk_box_append(GTK_BOX(tb_txt), sv_ui->topbar_sub_lbl);

    GtkWidget *b_pv_top = gtk_button_new_with_label("Générer le PV (.pdf)");
    gtk_widget_add_css_class(b_pv_top, "btn-primary");
    gtk_widget_set_valign(b_pv_top, GTK_ALIGN_CENTER);
    g_signal_connect(b_pv_top, "clicked",
                     G_CALLBACK(on_telecharger_pv_pdf_clicked), sv_ui);

    gtk_box_append(GTK_BOX(topbar), tb_txt);
    gtk_box_append(GTK_BOX(topbar), b_pv_top);
    gtk_box_append(GTK_BOX(contenu), topbar);

    sv_ui->pile_pages = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(sv_ui->pile_pages),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(sv_ui->pile_pages), 160);
    gtk_widget_set_hexpand(sv_ui->pile_pages, TRUE);
    gtk_widget_set_vexpand(sv_ui->pile_pages, TRUE);

    gtk_stack_add_named(GTK_STACK(sv_ui->pile_pages),
                        creer_onglet_surv_dashboard(sv_ui), SURV_PAGE_KEYS[SURV_PAGE_DASHBOARD]);
    gtk_stack_add_named(GTK_STACK(sv_ui->pile_pages),
                        creer_onglet_surv_salles(sv_ui),    SURV_PAGE_KEYS[SURV_PAGE_SALLES]);
    gtk_stack_add_named(GTK_STACK(sv_ui->pile_pages),
                        creer_onglet_surv_emargement(sv_ui),SURV_PAGE_KEYS[SURV_PAGE_EMARGEMENT]);
    gtk_stack_add_named(GTK_STACK(sv_ui->pile_pages),
                        creer_onglet_surv_incidents(sv_ui), SURV_PAGE_KEYS[SURV_PAGE_INCIDENTS_PV]);

    gtk_box_append(GTK_BOX(contenu), sv_ui->pile_pages);
    gtk_box_append(GTK_BOX(racine), sidebar);
    gtk_box_append(GTK_BOX(racine), contenu);
    sv_aller_page(sv_ui, SURV_PAGE_DASHBOARD);

    return racine;
}

void espace_surveillant_charger_session(AppUI *app_ui, const Utilisateur *user) {
    if (app_ui == NULL || app_ui->espace_surveillant == NULL || user == NULL) return;
    EspaceSurveillantUI *sv_ui = app_ui->espace_surveillant;
    sv_arreter_timer(sv_ui);
    sv_assurer_tables_sql(app_ui->db);

    sv_ui->user           = *user;
    sv_ui->id_surveillant = user->id_surveillant;
    sv_ui->idx_seance_sel = 0;

    if (sv_ui->em_search_entry)
        gtk_editable_set_text(GTK_EDITABLE(sv_ui->em_search_entry), "");
    sv_afficher_msg(sv_ui->em_msg_lbl,  NULL, 0);
    sv_afficher_msg(sv_ui->inc_msg_lbl, NULL, 0);

    sv_aller_page(sv_ui, SURV_PAGE_DASHBOARD);
    sv_rafraichir_tout(sv_ui);
}

void espace_surveillant_reinitialiser(AppUI *app_ui) {
    if (app_ui == NULL || app_ui->espace_surveillant == NULL) return;
    EspaceSurveillantUI *sv_ui = app_ui->espace_surveillant;
    sv_arreter_timer(sv_ui);
    sv_ui->id_surveillant    = 0;
    sv_ui->nb_seances        = 0;
    sv_ui->nb_appel          = 0;
    sv_ui->chrono_idx_seance = -1;
    memset(&sv_ui->user, 0, sizeof(sv_ui->user));
}

void espace_surveillant_liberer(AppUI *app_ui) {
    if (app_ui == NULL || app_ui->espace_surveillant == NULL) return;
    sv_arreter_timer(app_ui->espace_surveillant);
    g_free(app_ui->espace_surveillant);
    app_ui->espace_surveillant = NULL;
}
