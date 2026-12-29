/* espace_etudiant.c — Espace Étudiant moderne en 3 colonnes (GTK4 + Cairo + SQLite3).
 * Architecture en lecture seule, isolée par CNE / id_etudiant / filière / niveau.
 * Fonctionnalités :
 *  - Bandeau "Prochain Examen" avec compte à rebours temps réel (g_timeout_add_seconds)
 *  - Plan visuel interactif de la salle et placement exact (GtkDrawingArea + Cairo)
 *  - Export iCalendar (.ics, RFC 5545) et Convocation Officielle (.pdf via cairo-pdf.h) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <math.h>
#include <cairo.h>
#include <cairo-pdf.h>
#include "espace_etudiant.h"
#include "interface.h"
#include "etudiant.h"
#include "examen.h"

#define STU_NAV_COUNT 6
#define STU_CONSIGNES_STD "Présence 15 min avant l'épreuve • Carte d'étudiant et CNE obligatoires"

typedef enum StuPageId {
    STU_PAGE_DASHBOARD = 0,
    STU_PAGE_EMPLOI,
    STU_PAGE_EXAMENS,
    STU_PAGE_SALLES,
    STU_PAGE_MODULES,
    STU_PAGE_NOTIFS,
    STU_PAGE_PROFIL
} StuPageId;

typedef struct StuExamItem {
    int  id;
    int  id_module;
    char nom_module[MAX_MODULE];
    char filiere[MAX_FILIERE];
    int  niveau;
    int  semestre;
    int  duree;
    int  id_salle;
    char nom_salle[MAX_SALLE];
    int  capacite_salle;
    int  salle_dispo;
    char date_exam[MAX_DATE];
    char heure_debut[MAX_HEURE];
    char heure_fin[MAX_HEURE];
    char noms_surveillants[180];
    int  est_inscrit;
    int  numero_place;   /* place déterministe (1..capacite_salle) */
    int  rangee;         /* rangée dans la salle (1..N) */
} StuExamItem;

typedef struct StuModuleItem {
    int  id;
    int  id_examen;
    char nom[MAX_MODULE];
    char filiere[MAX_FILIERE];
    int  niveau;
    int  semestre;
    int  duree;
    int  nb_inscrits;
    int  est_inscrit;
    char date_exam[MAX_DATE];
    char heure_debut[MAX_HEURE];
    char nom_salle[MAX_SALLE];
    char noms_surveillants[120];
    int  numero_place;
} StuModuleItem;

struct EspaceEtudiantUI {
    AppUI       *app_ui;
    Utilisateur  user;
    Etudiant     etudiant;
    char         filiere_nom_complet[100];

    GtkWidget   *pile_pages;
    GtkWidget   *nav_btns[STU_NAV_COUNT];
    GtkWidget   *notif_badge_lbl;
    GtkWidget   *topbar_sub_lbl;

    /* Carte profil sidebar */
    GtkWidget   *sb_avatar_lbl;
    GtkWidget   *sb_nom_lbl;
    GtkWidget   *sb_cne_lbl;
    GtkWidget   *sb_fil_lbl;

    /* Bandeau Prochain Examen + Compte à rebours GLib */
    GtkWidget   *next_banner_box;
    GtkWidget   *next_badge_lbl;
    GtkWidget   *next_countdown_lbl;
    GtkWidget   *next_title_lbl;
    GtkWidget   *next_meta_lbl;
    GtkWidget   *next_place_lbl;
    GtkWidget   *next_consignes_lbl;
    GtkWidget   *next_plan_btn;
    StuExamItem  next_exam;
    int          has_next_exam;
    guint        countdown_timer_id;

    /* Colonne centrale Dashboard */
    GtkWidget   *dash_semaine_lbl;
    GtkWidget   *dash_grille_box;
    GtkWidget   *dash_modules_flow;

    /* Colonne droite Dashboard */
    GtkWidget   *search_entry;
    GtkWidget   *cal_mois_lbl;
    GtkWidget   *cal_grille;
    GtkWidget   *timeline_box;

    /* État calendrier / filtres */
    char         semaine_lundi[MAX_DATE];
    char         date_selectionnee[MAX_DATE];
    int          cal_annee;
    int          cal_mois;
    char         filtre_recherche[128];

    /* Pages secondaires */
    GtkWidget   *page_emploi_box;
    GtkWidget   *page_examens_list;
    GtkWidget   *page_examens_count;
    GtkSizeGroup *ex_sg[7];
    GtkWidget   *page_salles_list_box;
    GtkWidget   *salle_drawing_area;
    GtkWidget   *salle_info_lbl;
    GtkWidget   *salle_legende_lbl;
    StuExamItem  salle_sel_exam;
    int          has_salle_sel;
    GtkWidget   *page_modules_flow;
    GtkWidget   *mod_kpi_actifs;
    GtkWidget   *mod_kpi_heures;
    GtkWidget   *mod_kpi_inscr;
    GtkWidget   *page_notifs_box;

    /* Page Profil */
    GtkWidget   *prof_avatar_lbl;
    GtkWidget   *prof_nom_lbl;
    GtkWidget   *prof_cne_lbl;
    GtkWidget   *prof_fil_lbl;
    GtkWidget   *prof_niv_lbl;
    GtkWidget   *prof_stats_mod_lbl;
    GtkWidget   *prof_stats_ex_lbl;
    GtkWidget   *prof_pwd_ancien;
    GtkWidget   *prof_pwd_nouveau;
    GtkWidget   *prof_pwd_confirm;
    GtkWidget   *prof_pwd_msg;
};

/* ------------------------------------------------------------------ */
/*  Utilitaires chaînes, dates et temps C99                           */
/* ------------------------------------------------------------------ */

static void stu_copier(char *dst, const char *src, size_t max) {
    if (dst == NULL || max == 0) return;
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

static void stu_vider_box(GtkWidget *box) {
    if (box == NULL) return;
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(box)) != NULL) {
        gtk_box_remove(GTK_BOX(box), child);
    }
}

static void stu_vider_flowbox(GtkWidget *fb) {
    if (fb == NULL) return;
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(fb)) != NULL) {
        gtk_flow_box_remove(GTK_FLOW_BOX(fb), child);
    }
}

static void stu_vider_listbox(GtkWidget *lb) {
    if (lb == NULL) return;
    GtkListBoxRow *row;
    while ((row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(lb), 0)) != NULL) {
        gtk_list_box_remove(GTK_LIST_BOX(lb), GTK_WIDGET(row));
    }
}

static void stu_vider_grid(GtkWidget *grid) {
    if (grid == NULL) return;
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(grid)) != NULL) {
        gtk_grid_remove(GTK_GRID(grid), child);
    }
}

static int parse_iso_date(const char *iso, int *y, int *m, int *d) {
    if (iso == NULL || strlen(iso) < 10) return 0;
    return sscanf(iso, "%d-%d-%d", y, m, d) == 3;
}

static void format_iso_date(int y, int m, int d, char out[MAX_DATE]) {
    snprintf(out, MAX_DATE, "%04d-%02d-%02d", y, m, d);
}

static time_t exam_debut_epoch(const char *date_iso, const char *heure_hhmm) {
    int y = 2027, m = 1, d = 1, hh = 8, mm = 30;
    if (!parse_iso_date(date_iso, &y, &m, &d)) return (time_t)-1;
    if (heure_hhmm) sscanf(heure_hhmm, "%d:%d", &hh, &mm);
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

static void date_ajouter_jours(const char *iso, int delta, char out[MAX_DATE]) {
    int y, m, d;
    if (!parse_iso_date(iso, &y, &m, &d)) {
        stu_copier(out, iso, MAX_DATE);
        return;
    }
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = y - 1900;
    t.tm_mon  = m - 1;
    t.tm_mday = d + delta;
    t.tm_hour = 12;
    mktime(&t);
    format_iso_date(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, out);
}

static int date_lundi_semaine(const char *iso, char lundi_out[MAX_DATE]) {
    int y, m, d;
    if (!parse_iso_date(iso, &y, &m, &d)) return 0;
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = y - 1900;
    t.tm_mon  = m - 1;
    t.tm_mday = d;
    t.tm_hour = 12;
    mktime(&t);
    int dow = (t.tm_wday + 6) % 7;
    t.tm_mday -= dow;
    mktime(&t);
    format_iso_date(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, lundi_out);
    return 1;
}

static int date_jour_semaine_index(const char *iso) {
    int y, m, d;
    if (!parse_iso_date(iso, &y, &m, &d)) return 0;
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = y - 1900;
    t.tm_mon  = m - 1;
    t.tm_mday = d;
    t.tm_hour = 12;
    mktime(&t);
    return (t.tm_wday + 6) % 7;
}

static const char *NOM_MOIS_FR(int m) {
    static const char *MOIS[12] = {
        "Janvier", "Février", "Mars", "Avril", "Mai", "Juin",
        "Juillet", "Août", "Septembre", "Octobre", "Novembre", "Décembre"
    };
    if (m < 1 || m > 12) return "";
    return MOIS[m - 1];
}

static const char *NOM_MOIS_COURT_FR(int m) {
    static const char *MOIS[12] = {
        "janv.", "févr.", "mars", "avr.", "mai", "juin",
        "juil.", "août", "sept.", "oct.", "nov.", "déc."
    };
    if (m < 1 || m > 12) return "";
    return MOIS[m - 1];
}

static const char *NOM_JOUR_FR(int idx_lundi_0) {
    static const char *JOURS[7] = {
        "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi", "Dimanche"
    };
    if (idx_lundi_0 < 0 || idx_lundi_0 > 6) return "";
    return JOURS[idx_lundi_0];
}

static int parse_minutes(const char *hhmm) {
    int h = 8, m = 0;
    if (hhmm && sscanf(hhmm, "%d:%d", &h, &m) == 2) {
        return h * 60 + m;
    }
    return 8 * 60;
}

static int str_contient_icase(const char *hay, const char *needle) {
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

static int examen_correspond_filtre(const StuExamItem *ex, const char *filtre) {
    if (filtre == NULL || filtre[0] == '\0') return 1;
    return str_contient_icase(ex->nom_module, filtre) ||
           str_contient_icase(ex->nom_salle,  filtre) ||
           str_contient_icase(ex->date_exam,  filtre) ||
           str_contient_icase(ex->heure_debut, filtre);
}

/* Nombre de colonnes de places pour une salle donnée (cohérent avec le plan Cairo) */
static int salle_nb_colonnes(int capacite) {
    if (capacite <= 16) return 4;
    if (capacite <= 36) return 6;
    if (capacite <= 64) return 8;
    if (capacite <= 100) return 10;
    return 12;
}

/* ------------------------------------------------------------------ */
/*  Requêtes SQLite3 strictement isolées à l'étudiant connecté        */
/* ------------------------------------------------------------------ */

static void charger_nom_filiere(sqlite3 *db, const char *code, char *out, size_t max) {
    stu_copier(out, code, max);
    if (db == NULL || code == NULL) return;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT nom_complet FROM filieres WHERE code = ?;",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, code, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) == SQLITE_ROW) {
            const char *txt = (const char *)sqlite3_column_text(st, 0);
            if (txt && txt[0]) stu_copier(out, txt, max);
        }
        sqlite3_finalize(st);
    }
}

/* Calcule le numéro de place déterministe (1..capacite_salle) selon l'ordre
 * alphabétique des étudiants affectés au module (inscriptions ou filière/niveau). */
static int calculer_numero_place(sqlite3 *db, const Etudiant *etu,
                                 int id_module, const char *filiere,
                                 int niveau, int capacite_salle) {
    (void)id_module;
    if (db == NULL || etu == NULL || etu->id <= 0) return 1;
    int cap = (capacite_salle > 0) ? capacite_salle : 40;

    const char *sql =
        "SELECT COUNT(*) FROM etudiants e "
        "WHERE e.filiere = ? AND e.niveau = ? "
        "  AND ("
        "    LOWER(e.nom) < LOWER(?) "
        "    OR (LOWER(e.nom) = LOWER(?) AND LOWER(e.prenom) < LOWER(?)) "
        "    OR (LOWER(e.nom) = LOWER(?) AND LOWER(e.prenom) = LOWER(?) AND e.id < ?)"
        "  );";

    sqlite3_stmt *st = NULL;
    int rang_avant = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, filiere,     -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (st, 2, niveau);
        sqlite3_bind_text(st, 3, etu->nom,    -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 4, etu->nom,    -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 5, etu->prenom, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 6, etu->nom,    -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 7, etu->prenom, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (st, 8, etu->id);
        if (sqlite3_step(st) == SQLITE_ROW) {
            rang_avant = sqlite3_column_int(st, 0);
        }
        sqlite3_finalize(st);
    }

    int place = (rang_avant % cap) + 1;
    return place;
}

static int charger_examens_etudiant(EspaceEtudiantUI *st_ui, StuExamItem *out, int max_items) {
    if (st_ui == NULL || st_ui->app_ui == NULL || st_ui->app_ui->db == NULL) return 0;
    if (st_ui->etudiant.id <= 0) return 0;

    sqlite3 *db = st_ui->app_ui->db;
    const char *sql =
        "SELECT DISTINCT ex.id, m.id, m.nom, m.filiere, m.niveau, m.semestre, m.duree, "
        "  s.id, s.nom, s.capacite, s.disponible, "
        "  ex.date_exam, ex.heure_debut, ex.heure_fin, "
        "  CASE WHEN EXISTS (SELECT 1 FROM inscriptions i WHERE i.id_module = m.id AND i.id_etudiant = ?) "
        "       THEN 1 ELSE 0 END AS est_ins "
        "FROM examens ex "
        "JOIN modules m ON m.id = ex.id_module "
        "JOIN salles  s ON s.id = ex.id_salle "
        "WHERE m.filiere = ? AND m.niveau = ? "
        "ORDER BY ex.date_exam ASC, ex.heure_debut ASC, m.nom ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_int (st, 1, st_ui->etudiant.id);
    sqlite3_bind_text(st, 2, st_ui->etudiant.filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 3, st_ui->etudiant.niveau);

    int count = 0;
    while (sqlite3_step(st) == SQLITE_ROW && count < max_items) {
        StuExamItem *it = &out[count];
        memset(it, 0, sizeof(*it));
        it->id             = sqlite3_column_int(st, 0);
        it->id_module      = sqlite3_column_int(st, 1);
        stu_copier(it->nom_module,  (const char *)sqlite3_column_text(st, 2), MAX_MODULE);
        stu_copier(it->filiere,     (const char *)sqlite3_column_text(st, 3), MAX_FILIERE);
        it->niveau         = sqlite3_column_int(st, 4);
        it->semestre       = sqlite3_column_int(st, 5);
        it->duree          = sqlite3_column_int(st, 6);
        it->id_salle       = sqlite3_column_int(st, 7);
        stu_copier(it->nom_salle,   (const char *)sqlite3_column_text(st, 8), MAX_SALLE);
        it->capacite_salle = sqlite3_column_int(st, 9);
        it->salle_dispo    = sqlite3_column_int(st, 10);
        stu_copier(it->date_exam,   (const char *)sqlite3_column_text(st, 11), MAX_DATE);
        stu_copier(it->heure_debut, (const char *)sqlite3_column_text(st, 12), MAX_HEURE);
        stu_copier(it->heure_fin,   (const char *)sqlite3_column_text(st, 13), MAX_HEURE);
        it->est_inscrit    = sqlite3_column_int(st, 14);

        it->numero_place = calculer_numero_place(db, &st_ui->etudiant,
                                                 it->id_module, it->filiere,
                                                 it->niveau, it->capacite_salle);
        int cols = salle_nb_colonnes(it->capacite_salle);
        it->rangee = ((it->numero_place - 1) / cols) + 1;

        sqlite3_stmt *ss = NULL;
        if (sqlite3_prepare_v2(db,
                "SELECT sv.nom, sv.prenom FROM examen_surveillants es "
                "JOIN surveillants sv ON sv.id = es.id_surveillant "
                "WHERE es.id_examen = ? ORDER BY sv.nom ASC;",
                -1, &ss, NULL) == SQLITE_OK) {
            sqlite3_bind_int(ss, 1, it->id);
            while (sqlite3_step(ss) == SQLITE_ROW) {
                const char *sn = (const char *)sqlite3_column_text(ss, 0);
                const char *sp = (const char *)sqlite3_column_text(ss, 1);
                if (it->noms_surveillants[0] != '\0')
                    strncat(it->noms_surveillants, ", ",
                            sizeof(it->noms_surveillants) - strlen(it->noms_surveillants) - 1);
                char full[80];
                snprintf(full, sizeof(full), "%s %s", sp ? sp : "", sn ? sn : "");
                strncat(it->noms_surveillants, full,
                        sizeof(it->noms_surveillants) - strlen(it->noms_surveillants) - 1);
            }
            sqlite3_finalize(ss);
        }
        if (it->noms_surveillants[0] == '\0')
            stu_copier(it->noms_surveillants, "À confirmer", sizeof(it->noms_surveillants));

        count++;
    }
    sqlite3_finalize(st);
    return count;
}

static int charger_modules_etudiant(EspaceEtudiantUI *st_ui, StuModuleItem *out, int max_items) {
    if (st_ui == NULL || st_ui->app_ui == NULL || st_ui->app_ui->db == NULL) return 0;
    if (st_ui->etudiant.id <= 0) return 0;

    sqlite3 *db = st_ui->app_ui->db;
    const char *sql =
        "SELECT DISTINCT m.id, m.nom, m.filiere, m.niveau, m.semestre, m.duree, "
        "  (SELECT COUNT(*) FROM inscriptions i2 WHERE i2.id_module = m.id) AS nb_ins, "
        "  CASE WHEN EXISTS (SELECT 1 FROM inscriptions i WHERE i.id_module = m.id AND i.id_etudiant = ?) "
        "       THEN 1 ELSE 0 END AS est_ins, "
        "  COALESCE((SELECT ex.id          FROM examens ex WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), 0), "
        "  COALESCE((SELECT ex.date_exam   FROM examens ex WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), ''), "
        "  COALESCE((SELECT ex.heure_debut FROM examens ex WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), ''), "
        "  COALESCE((SELECT s.nom FROM examens ex JOIN salles s ON s.id = ex.id_salle WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), ''), "
        "  COALESCE((SELECT s.capacite FROM examens ex JOIN salles s ON s.id = ex.id_salle WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), 40) "
        "FROM modules m "
        "WHERE m.filiere = ? AND m.niveau = ? "
        "ORDER BY est_ins DESC, m.semestre ASC, m.nom ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_int (st, 1, st_ui->etudiant.id);
    sqlite3_bind_text(st, 2, st_ui->etudiant.filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 3, st_ui->etudiant.niveau);

    int count = 0;
    while (sqlite3_step(st) == SQLITE_ROW && count < max_items) {
        StuModuleItem *m = &out[count];
        memset(m, 0, sizeof(*m));
        m->id          = sqlite3_column_int(st, 0);
        stu_copier(m->nom,     (const char *)sqlite3_column_text(st, 1), MAX_MODULE);
        stu_copier(m->filiere, (const char *)sqlite3_column_text(st, 2), MAX_FILIERE);
        m->niveau      = sqlite3_column_int(st, 3);
        m->semestre    = sqlite3_column_int(st, 4);
        m->duree       = sqlite3_column_int(st, 5);
        m->nb_inscrits = sqlite3_column_int(st, 6);
        m->est_inscrit = sqlite3_column_int(st, 7);
        m->id_examen   = sqlite3_column_int(st, 8);
        stu_copier(m->date_exam,   (const char *)sqlite3_column_text(st, 9), MAX_DATE);
        stu_copier(m->heure_debut, (const char *)sqlite3_column_text(st, 10), MAX_HEURE);
        stu_copier(m->nom_salle,   (const char *)sqlite3_column_text(st, 11), MAX_SALLE);
        int cap_s      = sqlite3_column_int(st, 12);
        if (m->id_examen > 0) {
            m->numero_place = calculer_numero_place(db, &st_ui->etudiant, m->id, m->filiere, m->niveau, cap_s);
            sqlite3_stmt *ss = NULL;
            if (sqlite3_prepare_v2(db,
                    "SELECT sv.prenom || ' ' || sv.nom FROM examen_surveillants es "
                    "JOIN surveillants sv ON sv.id = es.id_surveillant "
                    "WHERE es.id_examen = ? ORDER BY sv.nom ASC LIMIT 1;",
                    -1, &ss, NULL) == SQLITE_OK) {
                sqlite3_bind_int(ss, 1, m->id_examen);
                if (sqlite3_step(ss) == SQLITE_ROW) {
                    stu_copier(m->noms_surveillants, (const char *)sqlite3_column_text(ss, 0),
                               sizeof(m->noms_surveillants));
                }
                sqlite3_finalize(ss);
            }
        }
        if (m->noms_surveillants[0] == '\0')
            stu_copier(m->noms_surveillants, "Équipe ENSAH", sizeof(m->noms_surveillants));
        count++;
    }
    sqlite3_finalize(st);
    return count;
}

/* ------------------------------------------------------------------ */
/*  Navigation interne Espace Étudiant                                */
/* ------------------------------------------------------------------ */

static const char *STU_PAGE_KEYS[7] = {
    "stu_dashboard", "stu_emploi", "stu_examens",
    "stu_salles", "stu_modules", "stu_notifs", "stu_profil"
};

static void stu_aller_page(EspaceEtudiantUI *st_ui, StuPageId page) {
    if (st_ui == NULL || page < 0 || page > STU_PAGE_PROFIL) return;
    gtk_stack_set_visible_child_name(GTK_STACK(st_ui->pile_pages), STU_PAGE_KEYS[page]);
    for (int i = 0; i < STU_NAV_COUNT; i++) {
        if (i == (int)page) gtk_widget_add_css_class(st_ui->nav_btns[i], "active");
        else                gtk_widget_remove_css_class(st_ui->nav_btns[i], "active");
    }
}

typedef struct StuNavCtx {
    EspaceEtudiantUI *st_ui;
    StuPageId         page;
} StuNavCtx;

static void on_stu_nav_clicked(GtkButton *b, gpointer data) {
    (void)b;
    StuNavCtx *ctx = (StuNavCtx *)data;
    stu_aller_page(ctx->st_ui, ctx->page);
}
static void free_stu_ctx(gpointer data, GClosure *c) { (void)c; g_free(data); }

/* ------------------------------------------------------------------ */
/*  1. Bandeau « Prochain Examen » & Compte à rebours GLib            */
/* ------------------------------------------------------------------ */

static void stu_arreter_timer_compte_rebours(EspaceEtudiantUI *st_ui) {
    if (st_ui != NULL && st_ui->countdown_timer_id > 0) {
        g_source_remove(st_ui->countdown_timer_id);
        st_ui->countdown_timer_id = 0;
    }
}

static void on_stu_root_destroy(GtkWidget *w, gpointer data) {
    (void)w;
    stu_arreter_timer_compte_rebours((EspaceEtudiantUI *)data);
}

static void mettre_a_jour_texte_compte_rebours(EspaceEtudiantUI *st_ui) {
    if (st_ui == NULL || st_ui->next_countdown_lbl == NULL) return;
    if (!st_ui->has_next_exam) {
        gtk_label_set_text(GTK_LABEL(st_ui->next_countdown_lbl), "Terminé");
        return;
    }

    time_t debut = exam_debut_epoch(st_ui->next_exam.date_exam,
                                    st_ui->next_exam.heure_debut);
    time_t now   = time(NULL);
    double diff  = difftime(debut, now);

    if (debut == (time_t)-1 || diff <= 0.0) {
        gtk_label_set_text(GTK_LABEL(st_ui->next_countdown_lbl), "Imminent / En cours");
        return;
    }

    long total_sec = (long)diff;
    long jours     = total_sec / 86400L;
    long heures    = (total_sec % 86400L) / 3600L;
    long minutes   = (total_sec % 3600L) / 60L;
    long secondes  = total_sec % 60L;

    char buf[64];
    snprintf(buf, sizeof(buf), "Dans %ldj %02ldh %02ldmin %02lds",
             jours, heures, minutes, secondes);
    gtk_label_set_text(GTK_LABEL(st_ui->next_countdown_lbl), buf);
}

static gboolean on_countdown_tick(gpointer data) {
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    if (st_ui == NULL || st_ui->etudiant.id <= 0 || !st_ui->has_next_exam) {
        if (st_ui) st_ui->countdown_timer_id = 0;
        return G_SOURCE_REMOVE;
    }
    mettre_a_jour_texte_compte_rebours(st_ui);
    return G_SOURCE_CONTINUE;
}

static void actualiser_bandeau_prochain_examen(EspaceEtudiantUI *st_ui,
                                               const StuExamItem *exams, int nb_exams) {
    if (st_ui == NULL) return;

    time_t now = time(NULL);
    const StuExamItem *prochain = NULL;
    time_t meilleur_debut = 0;

    /* Requête chronologique : plus proche examen dont date+heure sont dans le futur */
    for (int k = 0; k < nb_exams; k++) {
        time_t t_deb = exam_debut_epoch(exams[k].date_exam, exams[k].heure_debut);
        if (t_deb != (time_t)-1 && difftime(t_deb, now) > 0.0) {
            if (prochain == NULL || difftime(t_deb, meilleur_debut) < 0.0) {
                prochain       = &exams[k];
                meilleur_debut = t_deb;
            }
        }
    }

    if (prochain == NULL) {
        st_ui->has_next_exam = 0;
        memset(&st_ui->next_exam, 0, sizeof(st_ui->next_exam));
        stu_arreter_timer_compte_rebours(st_ui);

        gtk_label_set_text(GTK_LABEL(st_ui->next_badge_lbl), "BILAN EXAMENS");
        gtk_label_set_text(GTK_LABEL(st_ui->next_countdown_lbl), "Session terminée");
        gtk_label_set_text(GTK_LABEL(st_ui->next_title_lbl),
                           (nb_exams > 0)
                           ? "Tous vos examens programmés sont terminés."
                           : "Aucun examen à venir pour votre promotion.");
        gtk_label_set_text(GTK_LABEL(st_ui->next_meta_lbl),
                           "Consultez vos modules ou votre emploi du temps pour plus de détails.");
        gtk_label_set_text(GTK_LABEL(st_ui->next_place_lbl), "");
        gtk_widget_set_visible(st_ui->next_place_lbl, FALSE);
        gtk_widget_set_visible(st_ui->next_plan_btn, FALSE);
        return;
    }

    st_ui->has_next_exam = 1;
    st_ui->next_exam     = *prochain;

    gtk_label_set_text(GTK_LABEL(st_ui->next_badge_lbl), "PROCHAIN EXAMEN");
    gtk_label_set_text(GTK_LABEL(st_ui->next_title_lbl), prochain->nom_module);

    char meta[192];
    snprintf(meta, sizeof(meta), "Le %s  •  %s – %s (%d min)  •  %s",
             prochain->date_exam, prochain->heure_debut, prochain->heure_fin,
             prochain->duree, prochain->nom_salle);
    gtk_label_set_text(GTK_LABEL(st_ui->next_meta_lbl), meta);

    char pl[96];
    snprintf(pl, sizeof(pl), "%s  •  Place N° %d (Rangée %d)",
             prochain->nom_salle, prochain->numero_place, prochain->rangee);
    gtk_label_set_text(GTK_LABEL(st_ui->next_place_lbl), pl);
    gtk_widget_set_visible(st_ui->next_place_lbl, TRUE);
    gtk_widget_set_visible(st_ui->next_plan_btn, TRUE);

    mettre_a_jour_texte_compte_rebours(st_ui);
    if (st_ui->countdown_timer_id == 0) {
        st_ui->countdown_timer_id = g_timeout_add_seconds(1, on_countdown_tick, st_ui);
    }
}

/* ------------------------------------------------------------------ */
/*  2. Plan visuel interactif de la salle (GtkDrawingArea + Cairo)    */
/* ------------------------------------------------------------------ */

static void cairo_rounded_rect(cairo_t *cr, double x, double y,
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

static void dessiner_plan_salle(GtkDrawingArea *area, cairo_t *cr,
                                int w, int h, gpointer user_data) {
    (void)area;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)user_data;

    /* Fond blanc pur */
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);

    if (st_ui == NULL || !st_ui->has_salle_sel) {
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 13.0);
        cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
        cairo_move_to(cr, 24.0, h / 2.0);
        cairo_show_text(cr, "Sélectionnez un examen pour afficher le plan de la salle.");
        return;
    }

    const StuExamItem *ex = &st_ui->salle_sel_exam;
    int cap       = (ex->capacite_salle > 0) ? ex->capacite_salle : 40;
    int ma_place  = (ex->numero_place > 0 && ex->numero_place <= cap) ? ex->numero_place : 1;
    int cols      = salle_nb_colonnes(cap);
    int rows      = (cap + cols - 1) / cols;
    int demi_cols = cols / 2;

    /* 1. Tableau / Estrade en haut (#EAF2FC / texte #234E87) */
    double pad_x    = 44.0;
    double estrade_w = w - 2.0 * pad_x;
    if (estrade_w > 460.0) estrade_w = 460.0;
    double estrade_x = (w - estrade_w) / 2.0;
    double estrade_y = 14.0;
    double estrade_h = 34.0;

    cairo_rounded_rect(cr, estrade_x, estrade_y, estrade_w, estrade_h, 10.0);
    cairo_set_source_rgb(cr, 0.918, 0.949, 0.988); /* #EAF2FC */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.839, 0.894, 0.961); /* #D6E4F5 */
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 11.5);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_text_extents_t te;
    const char *lbl_est = "TABLEAU  /  ESTRADE";
    cairo_text_extents(cr, lbl_est, &te);
    cairo_move_to(cr, estrade_x + (estrade_w - te.width) / 2.0,
                  estrade_y + (estrade_h + te.height) / 2.0 - 1.0);
    cairo_show_text(cr, lbl_est);

    /* 2. Zone de la grille des places */
    double top_y    = estrade_y + estrade_h + 24.0;
    double bottom_y = h - 42.0;
    double avail_h  = bottom_y - top_y;
    double avail_w  = w - pad_x - 24.0;
    if (avail_h < 80.0) avail_h = 80.0;
    if (avail_w < 160.0) avail_w = 160.0;

    double aisle_w = 24.0;
    double gap_x   = 6.0;
    double gap_y   = 7.0;

    double cell_w = (avail_w - aisle_w - (cols - 1) * gap_x) / (double)cols;
    double cell_h = (avail_h - (rows - 1) * gap_y) / (double)rows;
    if (cell_w > 46.0) cell_w = 46.0;
    if (cell_h > 36.0) cell_h = 36.0;
    if (cell_w < 18.0) { cell_w = 18.0; gap_x = 3.0; }
    if (cell_h < 16.0) { cell_h = 16.0; gap_y = 3.0; }

    double grid_total_w = cols * cell_w + (cols - 1) * gap_x + aisle_w;
    double start_x      = pad_x + (avail_w - grid_total_w) / 2.0;
    if (start_x < 36.0) start_x = 36.0;

    /* Étiquette d'allée centrale */
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
    double aisle_cx = start_x + demi_cols * (cell_w + gap_x) - gap_x / 2.0 + aisle_w / 2.0;
    cairo_text_extents(cr, "Allée", &te);
    cairo_move_to(cr, aisle_cx - te.width / 2.0, top_y - 7.0);
    cairo_show_text(cr, "Allée");

    for (int r = 0; r < rows; r++) {
        double y = top_y + r * (cell_h + gap_y);

        /* Repère de rangée à gauche */
        char rbuf[12];
        snprintf(rbuf, sizeof(rbuf), "R%d", r + 1);
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 10.0);
        cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
        cairo_move_to(cr, start_x - 26.0, y + cell_h / 2.0 + 3.5);
        cairo_show_text(cr, rbuf);

        for (int c = 0; c < cols; c++) {
            int num = r * cols + c + 1;
            if (num > cap) break;

            double extra_aisle = (c >= demi_cols) ? aisle_w : 0.0;
            double x = start_x + c * (cell_w + gap_x) + extra_aisle;
            int est_moi = (num == ma_place);

            if (est_moi) {
                /* Halo doux autour de la place attribuée */
                cairo_rounded_rect(cr, x - 3.0, y - 3.0, cell_w + 6.0, cell_h + 6.0, 9.0);
                cairo_set_source_rgb(cr, 0.918, 0.949, 0.988); /* #EAF2FC */
                cairo_fill(cr);

                /* Place de l'étudiant connecté : #234E87 + contour #17355D */
                cairo_rounded_rect(cr, x, y, cell_w, cell_h, 7.0);
                cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
                cairo_fill_preserve(cr);
                cairo_set_source_rgb(cr, 0.090, 0.208, 0.365); /* #17355D */
                cairo_set_line_width(cr, 1.8);
                cairo_stroke(cr);
            } else {
                /* Place libre / autre : #F8FAFC + bordure #DCE4EE */
                cairo_rounded_rect(cr, x, y, cell_w, cell_h, 7.0);
                cairo_set_source_rgb(cr, 0.973, 0.980, 0.988); /* #F8FAFC */
                cairo_fill_preserve(cr);
                cairo_set_source_rgb(cr, 0.863, 0.894, 0.933); /* #DCE4EE */
                cairo_set_line_width(cr, 1.0);
                cairo_stroke(cr);
            }

            char nbuf[12];
            snprintf(nbuf, sizeof(nbuf), "%d", num);
            cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL,
                                   est_moi ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(cr, (cell_h < 22.0) ? 9.0 : 10.5);
            if (est_moi) cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);       /* #FFFFFF */
            else         cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
            cairo_text_extents(cr, nbuf, &te);
            cairo_move_to(cr, x + (cell_w - te.width) / 2.0 - te.x_bearing,
                          y + (cell_h + te.height) / 2.0 - 0.5);
            cairo_show_text(cr, nbuf);
        }
    }

    /* 3. Légende dessinée en bas du canvas */
    double leg_y = h - 26.0;
    double lx    = 28.0;

    cairo_rounded_rect(cr, lx, leg_y, 16.0, 14.0, 4.0);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.090, 0.208, 0.365); /* #17355D */
    cairo_set_line_width(cr, 1.3);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 11.0);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200); /* #162033 */
    char leg1[64];
    snprintf(leg1, sizeof(leg1), "Votre place attribuée (N° %d)", ma_place);
    cairo_move_to(cr, lx + 24.0, leg_y + 11.0);
    cairo_show_text(cr, leg1);

    double lx2 = lx + 235.0;
    cairo_rounded_rect(cr, lx2, leg_y, 16.0, 14.0, 4.0);
    cairo_set_source_rgb(cr, 0.973, 0.980, 0.988); /* #F8FAFC */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.863, 0.894, 0.933); /* #DCE4EE */
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
    cairo_move_to(cr, lx2 + 24.0, leg_y + 11.0);
    cairo_show_text(cr, "Autres places");
}

static void selectionner_examen_salle(EspaceEtudiantUI *st_ui, const StuExamItem *ex) {
    if (st_ui == NULL || ex == NULL) return;
    st_ui->salle_sel_exam = *ex;
    st_ui->has_salle_sel  = 1;

    if (st_ui->salle_info_lbl != NULL) {
        char inf[256];
        snprintf(inf, sizeof(inf),
                 "Salle : %s (%d places)  •  Rangée : R%d  •  Place N° %d  •  %s (%s – %s)",
                 ex->nom_salle, ex->capacite_salle, ex->rangee,
                 ex->numero_place, ex->nom_module, ex->date_exam, ex->heure_debut);
        gtk_label_set_text(GTK_LABEL(st_ui->salle_info_lbl), inf);
    }
    if (st_ui->salle_legende_lbl != NULL) {
        char leg[256];
        snprintf(leg, sizeof(leg),
                 "Placement confirmé : Salle %s | Rangée R%d | Numéro de place %d — %s",
                 ex->nom_salle, ex->rangee, ex->numero_place, STU_CONSIGNES_STD);
        gtk_label_set_text(GTK_LABEL(st_ui->salle_legende_lbl), leg);
    }
    if (st_ui->salle_drawing_area != NULL) {
        gtk_widget_queue_draw(st_ui->salle_drawing_area);
    }
}

/* ------------------------------------------------------------------ */
/*  3. Exports étudiant : .ics (RFC 5545) et Convocation .pdf (Cairo) */
/* ------------------------------------------------------------------ */

static void ics_ecrire_echappe(FILE *f, const char *txt) {
    if (txt == NULL) return;
    for (size_t i = 0; txt[i] != '\0'; i++) {
        char c = txt[i];
        if (c == '\\' || c == ';' || c == ',') {
            fputc('\\', f);
            fputc(c, f);
        } else if (c == '\n') {
            fputs("\\n", f);
        } else if (c != '\r') {
            fputc(c, f);
        }
    }
}

static void format_ics_dt(const char *date_iso, const char *hhmm, char out[24]) {
    int y = 2027, m = 1, d = 1, hh = 8, mm = 30;
    parse_iso_date(date_iso, &y, &m, &d);
    if (hhmm) sscanf(hhmm, "%d:%d", &hh, &mm);
    snprintf(out, 24, "%04d%02d%02dT%02d%02d00", y, m, d, hh, mm);
}

static int exporter_planning_ics(EspaceEtudiantUI *st_ui, const char *chemin) {
    if (st_ui == NULL || chemin == NULL) return 0;
    FILE *f = fopen(chemin, "wb");
    if (f == NULL) return 0;

    StuExamItem exams[128];
    int nb = charger_examens_etudiant(st_ui, exams, 128);

    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    char dtstamp[80] = "20270101T000000";
    if (tm_now) {
        snprintf(dtstamp, sizeof(dtstamp), "%04d%02d%02dT%02d%02d%02d",
                 tm_now->tm_year + 1900, tm_now->tm_mon + 1, tm_now->tm_mday,
                 tm_now->tm_hour, tm_now->tm_min, tm_now->tm_sec);
    }

    fprintf(f, "BEGIN:VCALENDAR\r\n");
    fprintf(f, "VERSION:2.0\r\n");
    fprintf(f, "PRODID:-//ENSAH//PlanifExamens Pro Espace Etudiant//FR\r\n");
    fprintf(f, "CALSCALE:GREGORIAN\r\n");
    fprintf(f, "METHOD:PUBLISH\r\n");
    fprintf(f, "X-WR-CALNAME:Examens ENSAH - %s\r\n", st_ui->etudiant.cne);

    for (int k = 0; k < nb; k++) {
        char dt_start[24], dt_end[24];
        format_ics_dt(exams[k].date_exam, exams[k].heure_debut, dt_start);
        format_ics_dt(exams[k].date_exam, exams[k].heure_fin,   dt_end);

        fprintf(f, "BEGIN:VEVENT\r\n");
        fprintf(f, "UID:ensah-exam-%d-%s@planifexamens.ma\r\n",
                exams[k].id, st_ui->etudiant.cne);
        fprintf(f, "DTSTAMP:%s\r\n", dtstamp);
        fprintf(f, "DTSTART:%s\r\n", dt_start);
        fprintf(f, "DTEND:%s\r\n", dt_end);

        fprintf(f, "SUMMARY:");
        ics_ecrire_echappe(f, exams[k].nom_module);
        fprintf(f, " (%s N%d)\r\n", exams[k].filiere, exams[k].niveau);

        char loc[128];
        snprintf(loc, sizeof(loc), "%s - Place N° %d (Rangée R%d)",
                 exams[k].nom_salle, exams[k].numero_place, exams[k].rangee);
        fprintf(f, "LOCATION:");
        ics_ecrire_echappe(f, loc);
        fprintf(f, "\r\n");

        char desc[512];
        snprintf(desc, sizeof(desc),
                 "Étudiant : %s %s (%s)\nDurée : %d min\nSurveillant(s) : %s\nConsignes : %s",
                 st_ui->etudiant.prenom, st_ui->etudiant.nom, st_ui->etudiant.cne,
                 exams[k].duree, exams[k].noms_surveillants, STU_CONSIGNES_STD);
        fprintf(f, "DESCRIPTION:");
        ics_ecrire_echappe(f, desc);
        fprintf(f, "\r\n");

        fprintf(f, "END:VEVENT\r\n");
    }

    fprintf(f, "END:VCALENDAR\r\n");
    fclose(f);
    return 1;
}

static void pdf_dessiner_entete(cairo_t *cr, double W, int page, const char *date_gen) {
    /* Bandeau supérieur ENSAH Bleu Royal (#234E87) */
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_rectangle(cr, 0, 0, W, 68.0);
    cairo_fill(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 14.5);
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_move_to(cr, 36.0, 31.0);
    cairo_show_text(cr, "ENSAH • PlanifExamens Pro — Convocation Individuelle aux Examens");

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.918, 0.949, 0.988); /* #EAF2FC */
    cairo_move_to(cr, 36.0, 50.0);
    cairo_show_text(cr, "École Nationale des Sciences Appliquées d'Al Hoceima • Document officiel");

    /* Pied de page */
    cairo_set_source_rgb(cr, 0.902, 0.925, 0.949); /* #E6ECF2 */
    cairo_set_line_width(cr, 0.8);
    cairo_move_to(cr, 36.0, 804.0);
    cairo_line_to(cr, W - 36.0, 804.0);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 8.5);
    cairo_set_source_rgb(cr, 0.392, 0.455, 0.545); /* #64748B */
    char foot[128];
    snprintf(foot, sizeof(foot), "Généré le %s • ENSAH PlanifExamens Pro", date_gen);
    cairo_move_to(cr, 36.0, 820.0);
    cairo_show_text(cr, foot);

    char pbuf[24];
    snprintf(pbuf, sizeof(pbuf), "Page %d", page);
    cairo_move_to(cr, W - 75.0, 820.0);
    cairo_show_text(cr, pbuf);
}

static void pdf_dessiner_entete_tableau(cairo_t *cr, double y, double W) {
    double x = 36.0;
    double tw = W - 72.0;
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_rectangle(cr, x, y, tw, 24.0);
    cairo_fill(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 9.0);
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);

    static const double COL_X[5] = { 44.0, 118.0, 206.0, 412.0, 502.0 };
    static const char  *COLS[5]  = { "Date", "Horaire", "Module", "Salle", "Place" };
    for (int i = 0; i < 5; i++) {
        cairo_move_to(cr, COL_X[i], y + 15.5);
        cairo_show_text(cr, COLS[i]);
    }
}

static int exporter_convocation_pdf(EspaceEtudiantUI *st_ui, const char *chemin) {
    if (st_ui == NULL || chemin == NULL) return 0;

    /* A4 portrait officiel : 595 x 842 pt */
    const double W = 595.0, H = 842.0;
    cairo_surface_t *surface = cairo_pdf_surface_create(chemin, W, H);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surface);
        return 0;
    }

    StuExamItem exams[128];
    int nb = charger_examens_etudiant(st_ui, exams, 128);

    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    char date_gen[80] = "13/12/2026 00:00";
    if (tm_now) {
        snprintf(date_gen, sizeof(date_gen), "%02d/%02d/%04d %02d:%02d",
                 tm_now->tm_mday, tm_now->tm_mon + 1, tm_now->tm_year + 1900,
                 tm_now->tm_hour, tm_now->tm_min);
    }

    cairo_t *cr = cairo_create(surface);
    int page = 1;
    pdf_dessiner_entete(cr, W, page, date_gen);

    /* Encadré d'identification de l'étudiant connecté */
    double box_y = 86.0;
    double box_h = 92.0;
    cairo_rounded_rect(cr, 36.0, box_y, W - 72.0, box_h, 10.0);
    cairo_set_source_rgb(cr, 0.945, 0.961, 0.976); /* #F1F5F9 */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.796, 0.835, 0.882); /* #CBD5E1 */
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 10.5);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_move_to(cr, 50.0, box_y + 20.0);
    cairo_show_text(cr, "IDENTITÉ DU CANDIDAT");

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.8);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200); /* #162033 */

    char l1[160], l2[160], l3[160];
    snprintf(l1, sizeof(l1), "Nom : %s          Prénom : %s          CNE : %s",
             st_ui->etudiant.nom, st_ui->etudiant.prenom, st_ui->etudiant.cne);
    snprintf(l2, sizeof(l2), "Filière : %s (%s)          Niveau : Niveau %d",
             st_ui->etudiant.filiere, st_ui->filiere_nom_complet, st_ui->etudiant.niveau);
    snprintf(l3, sizeof(l3), "Nombre total d'épreuves programmées : %d", nb);

    cairo_move_to(cr, 50.0, box_y + 42.0); cairo_show_text(cr, l1);
    cairo_move_to(cr, 50.0, box_y + 60.0); cairo_show_text(cr, l2);
    cairo_move_to(cr, 50.0, box_y + 78.0); cairo_show_text(cr, l3);

    /* Tableau des épreuves */
    double y = box_y + box_h + 22.0;
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 11.0);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200); /* #162033 */
    cairo_move_to(cr, 36.0, y);
    cairo_show_text(cr, "CALENDRIER OFFICIEL DES ÉPREUVES");
    y += 10.0;

    pdf_dessiner_entete_tableau(cr, y, W);
    y += 24.0;

    if (nb == 0) {
        cairo_set_source_rgb(cr, 0.392, 0.455, 0.545);
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 10.0);
        cairo_move_to(cr, 44.0, y + 22.0);
        cairo_show_text(cr, "Aucun examen programmé pour le moment.");
        y += 36.0;
    } else {
        static const double COL_X[5] = { 44.0, 118.0, 206.0, 412.0, 502.0 };
        for (int k = 0; k < nb; k++) {
            if (y + 24.0 > H - 110.0) {
                cairo_show_page(cr);
                page++;
                pdf_dessiner_entete(cr, W, page, date_gen);
                y = 88.0;
                pdf_dessiner_entete_tableau(cr, y, W);
                y += 24.0;
            }

            if (k % 2 == 0) cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            else            cairo_set_source_rgb(cr, 0.965, 0.973, 0.984); /* #F6F8FB */
            cairo_rectangle(cr, 36.0, y, W - 72.0, 23.0);
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, 0.902, 0.925, 0.949); /* #E6ECF2 */
            cairo_set_line_width(cr, 0.6);
            cairo_stroke(cr);

            char hor[24], mod_t[44], sal_t[24], pl_t[24];
            snprintf(hor, sizeof(hor), "%s-%s", exams[k].heure_debut, exams[k].heure_fin);
            snprintf(mod_t, sizeof(mod_t), "%.34s", exams[k].nom_module);
            snprintf(sal_t, sizeof(sal_t), "%.16s", exams[k].nom_salle);
            snprintf(pl_t,  sizeof(pl_t),  "N° %d (R%d)", exams[k].numero_place, exams[k].rangee);

            cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(cr, 8.8);
            cairo_set_source_rgb(cr, 0.086, 0.125, 0.200);

            cairo_move_to(cr, COL_X[0], y + 15.0); cairo_show_text(cr, exams[k].date_exam);
            cairo_move_to(cr, COL_X[1], y + 15.0); cairo_show_text(cr, hor);
            cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_move_to(cr, COL_X[2], y + 15.0); cairo_show_text(cr, mod_t);
            cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
            cairo_move_to(cr, COL_X[3], y + 15.0); cairo_show_text(cr, sal_t);
            cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
            cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_move_to(cr, COL_X[4], y + 15.0); cairo_show_text(cr, pl_t);

            y += 23.0;
        }
    }

    /* Encadré Consignes en bas de convocation */
    if (y + 64.0 > H - 45.0) {
        cairo_show_page(cr);
        page++;
        pdf_dessiner_entete(cr, W, page, date_gen);
        y = 88.0;
    } else {
        y += 18.0;
    }

    cairo_rounded_rect(cr, 36.0, y, W - 72.0, 52.0, 8.0);
    cairo_set_source_rgb(cr, 0.918, 0.949, 0.988); /* #EAF2FC */
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 9.2);
    cairo_set_source_rgb(cr, 0.137, 0.306, 0.529); /* #234E87 */
    cairo_move_to(cr, 48.0, y + 19.0);
    cairo_show_text(cr, "Consignes aux candidats :");

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 8.8);
    cairo_set_source_rgb(cr, 0.086, 0.125, 0.200);
    cairo_move_to(cr, 48.0, y + 36.0);
    cairo_show_text(cr, STU_CONSIGNES_STD " • Respecter la place attribuée.");

    cairo_show_page(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return 1;
}

typedef struct StuExportCtx {
    EspaceEtudiantUI *st_ui;
    int               est_pdf;
} StuExportCtx;

static void on_stu_export_save_done(GObject *src, GAsyncResult *res, gpointer data) {
    StuExportCtx *ctx = (StuExportCtx *)data;
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (file != NULL) {
        char *path = g_file_get_path(file);
        int ok = ctx->est_pdf
            ? exporter_convocation_pdf(ctx->st_ui, path)
            : exporter_planning_ics(ctx->st_ui, path);

        GtkAlertDialog *dlg = gtk_alert_dialog_new(
            "%s",
            ok ? (ctx->est_pdf ? "Convocation PDF exportée" : "Planning iCalendar (.ics) exporté")
               : "Échec de l'export");
        char detail[512];
        snprintf(detail, sizeof(detail),
                 ok ? "Fichier enregistré avec succès :\n%s"
                    : "Impossible d'écrire dans le fichier :\n%s",
                 path);
        gtk_alert_dialog_set_detail(dlg, detail);
        gtk_alert_dialog_show(dlg, GTK_WINDOW(ctx->st_ui->app_ui->fenetre));
        g_object_unref(dlg);

        g_free(path);
        g_object_unref(file);
    }
    g_free(ctx);
}

static void lancer_export_etudiant(EspaceEtudiantUI *st_ui, int est_pdf) {
    if (st_ui == NULL || st_ui->app_ui == NULL) return;
    GtkFileDialog *dlg = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dlg, est_pdf
        ? "Télécharger ma convocation officielle (.pdf)"
        : "Exporter mon planning (.ics)");

    char init_name[96];
    snprintf(init_name, sizeof(init_name),
             est_pdf ? "convocation_%s.pdf" : "planning_examens_%s.ics",
             st_ui->etudiant.cne[0] ? st_ui->etudiant.cne : "etudiant");
    gtk_file_dialog_set_initial_name(dlg, init_name);

    GtkFileFilter *flt = gtk_file_filter_new();
    gtk_file_filter_set_name(flt, est_pdf ? "Document PDF (*.pdf)" : "Calendrier iCalendar (*.ics)");
    gtk_file_filter_add_pattern(flt, est_pdf ? "*.pdf" : "*.ics");
    GListStore *store = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(store, flt);
    gtk_file_dialog_set_filters(dlg, G_LIST_MODEL(store));
    g_object_unref(flt);
    g_object_unref(store);

    StuExportCtx *ctx = g_new0(StuExportCtx, 1);
    ctx->st_ui   = st_ui;
    ctx->est_pdf = est_pdf;
    gtk_file_dialog_save(dlg, GTK_WINDOW(st_ui->app_ui->fenetre),
                         NULL, on_stu_export_save_done, ctx);
    g_object_unref(dlg);
}

static void on_exporter_ics_clicked(GtkButton *b, gpointer data) {
    (void)b;
    lancer_export_etudiant((EspaceEtudiantUI *)data, 0);
}

static void on_telecharger_pdf_clicked(GtkButton *b, gpointer data) {
    (void)b;
    lancer_export_etudiant((EspaceEtudiantUI *)data, 1);
}

/* ------------------------------------------------------------------ */
/*  Callbacks Dashboard, Calendrier & Détails                         */
/* ------------------------------------------------------------------ */

static void stu_rafraichir_tout(EspaceEtudiantUI *st_ui);

typedef struct StuExamCardCtx {
    EspaceEtudiantUI *st_ui;
    StuExamItem       item;
} StuExamCardCtx;

static void on_detail_exam_choice(GObject *src, GAsyncResult *res, gpointer data) {
    StuExamCardCtx *ctx = (StuExamCardCtx *)data;
    GError *err = NULL;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(src), res, &err);
    if (err != NULL) {
        g_error_free(err);
    } else if (choice == 1) {
        selectionner_examen_salle(ctx->st_ui, &ctx->item);
        stu_aller_page(ctx->st_ui, STU_PAGE_SALLES);
    }
    g_free(ctx);
}

static void afficher_detail_examen_dialog(EspaceEtudiantUI *st_ui, const StuExamItem *ex) {
    if (st_ui == NULL || ex == NULL || st_ui->app_ui == NULL) return;
    char titre[160];
    snprintf(titre, sizeof(titre), "%s (%s • Niveau %d)",
             ex->nom_module, ex->filiere, ex->niveau);
    char detail[512];
    snprintf(detail, sizeof(detail),
             "Date : %s\n"
             "Horaire : %s – %s (%d min)\n"
             "Salle : %s (%d places)\n"
             "Votre placement : Place N° %d (Rangée R%d)\n"
             "Surveillant(s) : %s\n"
             "Consignes : %s",
             ex->date_exam, ex->heure_debut, ex->heure_fin, ex->duree,
             ex->nom_salle, ex->capacite_salle,
             ex->numero_place, ex->rangee,
             ex->noms_surveillants, STU_CONSIGNES_STD);

    GtkAlertDialog *dlg = gtk_alert_dialog_new("%s", titre);
    gtk_alert_dialog_set_detail(dlg, detail);
    const char *buttons[3] = { "Fermer", "Voir le plan de salle", NULL };
    gtk_alert_dialog_set_buttons(dlg, buttons);
    gtk_alert_dialog_set_cancel_button(dlg, 0);
    gtk_alert_dialog_set_default_button(dlg, 1);

    StuExamCardCtx *c = g_new0(StuExamCardCtx, 1);
    c->st_ui = st_ui;
    c->item  = *ex;
    gtk_alert_dialog_choose(dlg, GTK_WINDOW(st_ui->app_ui->fenetre),
                            NULL, on_detail_exam_choice, c);
    g_object_unref(dlg);
}

static void on_stu_exam_card_clicked(GtkButton *b, gpointer data) {
    (void)b;
    StuExamCardCtx *ctx = (StuExamCardCtx *)data;
    afficher_detail_examen_dialog(ctx->st_ui, &ctx->item);
}

static void on_next_voir_place_clicked(GtkButton *b, gpointer data) {
    (void)b;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    if (st_ui->has_next_exam) {
        selectionner_examen_salle(st_ui, &st_ui->next_exam);
        stu_aller_page(st_ui, STU_PAGE_SALLES);
    }
}

static void on_salle_exam_btn_clicked(GtkButton *b, gpointer data) {
    (void)b;
    StuExamCardCtx *ctx = (StuExamCardCtx *)data;
    selectionner_examen_salle(ctx->st_ui, &ctx->item);
    /* Mettre à jour l'état visuel actif dans la liste Mes Salles */
    GtkWidget *parent = ctx->st_ui->page_salles_list_box;
    for (GtkWidget *ch = gtk_widget_get_first_child(parent);
         ch != NULL; ch = gtk_widget_get_next_sibling(ch)) {
        if (ch == GTK_WIDGET(b)) gtk_widget_add_css_class(ch, "active");
        else                     gtk_widget_remove_css_class(ch, "active");
    }
}

static void on_stu_module_card_clicked(GtkButton *b, gpointer data) {
    (void)b;
    stu_aller_page((EspaceEtudiantUI *)data, STU_PAGE_MODULES);
}

typedef struct StuCalDayCtx {
    EspaceEtudiantUI *st_ui;
    char              date_iso[MAX_DATE];
} StuCalDayCtx;

static void on_cal_day_clicked(GtkButton *b, gpointer data) {
    (void)b;
    StuCalDayCtx *ctx = (StuCalDayCtx *)data;
    stu_copier(ctx->st_ui->date_selectionnee, ctx->date_iso, MAX_DATE);
    date_lundi_semaine(ctx->date_iso, ctx->st_ui->semaine_lundi);
    int y, m, d;
    if (parse_iso_date(ctx->date_iso, &y, &m, &d)) {
        ctx->st_ui->cal_annee = y;
        ctx->st_ui->cal_mois  = m;
    }
    stu_rafraichir_tout(ctx->st_ui);
}

static void on_semaine_prec(GtkButton *b, gpointer data) {
    (void)b;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    char nv[MAX_DATE];
    date_ajouter_jours(st_ui->semaine_lundi, -7, nv);
    stu_copier(st_ui->semaine_lundi, nv, MAX_DATE);
    stu_rafraichir_tout(st_ui);
}

static void on_semaine_suiv(GtkButton *b, gpointer data) {
    (void)b;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    char nv[MAX_DATE];
    date_ajouter_jours(st_ui->semaine_lundi, 7, nv);
    stu_copier(st_ui->semaine_lundi, nv, MAX_DATE);
    stu_rafraichir_tout(st_ui);
}

static void on_cal_mois_prec(GtkButton *b, gpointer data) {
    (void)b;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    st_ui->cal_mois--;
    if (st_ui->cal_mois < 1) {
        st_ui->cal_mois = 12;
        st_ui->cal_annee--;
    }
    stu_rafraichir_tout(st_ui);
}

static void on_cal_mois_suiv(GtkButton *b, gpointer data) {
    (void)b;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    st_ui->cal_mois++;
    if (st_ui->cal_mois > 12) {
        st_ui->cal_mois = 1;
        st_ui->cal_annee++;
    }
    stu_rafraichir_tout(st_ui);
}

static void on_stu_search_changed(GtkEditable *ed, gpointer data) {
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    const char *txt = gtk_editable_get_text(ed);
    stu_copier(st_ui->filtre_recherche, txt ? txt : "", sizeof(st_ui->filtre_recherche));
    stu_rafraichir_tout(st_ui);
}

static void on_stu_voir_profil(GtkButton *b, gpointer data) {
    (void)b;
    stu_aller_page((EspaceEtudiantUI *)data, STU_PAGE_PROFIL);
}

static void on_stu_pwd_valider(GtkButton *b, gpointer data) {
    (void)b;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    const char *a = gtk_editable_get_text(GTK_EDITABLE(st_ui->prof_pwd_ancien));
    const char *n = gtk_editable_get_text(GTK_EDITABLE(st_ui->prof_pwd_nouveau));
    const char *c = gtk_editable_get_text(GTK_EDITABLE(st_ui->prof_pwd_confirm));

    gtk_widget_remove_css_class(st_ui->prof_pwd_msg, "msg-ok");
    gtk_widget_remove_css_class(st_ui->prof_pwd_msg, "msg-err");

    if (strcmp(n, c) != 0) {
        gtk_label_set_text(GTK_LABEL(st_ui->prof_pwd_msg),
                           "La confirmation ne correspond pas au nouveau mot de passe.");
        gtk_widget_add_css_class(st_ui->prof_pwd_msg, "msg-err");
        gtk_widget_set_visible(st_ui->prof_pwd_msg, TRUE);
        return;
    }

    char err[256];
    if (auth_changer_mot_de_passe(st_ui->app_ui->db, st_ui->user.id, a, n, err, sizeof(err))) {
        gtk_label_set_text(GTK_LABEL(st_ui->prof_pwd_msg),
                           "Mot de passe mis a jour avec succes.");
        gtk_widget_add_css_class(st_ui->prof_pwd_msg, "msg-ok");
        gtk_editable_set_text(GTK_EDITABLE(st_ui->prof_pwd_ancien),  "");
        gtk_editable_set_text(GTK_EDITABLE(st_ui->prof_pwd_nouveau), "");
        gtk_editable_set_text(GTK_EDITABLE(st_ui->prof_pwd_confirm), "");
    } else {
        gtk_label_set_text(GTK_LABEL(st_ui->prof_pwd_msg), err);
        gtk_widget_add_css_class(st_ui->prof_pwd_msg, "msg-err");
    }
    gtk_widget_set_visible(st_ui->prof_pwd_msg, TRUE);
}

/* ------------------------------------------------------------------ */
/*  Rendu : Grille hebdomadaire centrale (08:00 -> 18:00)             */
/* ------------------------------------------------------------------ */

static void remplir_grille_hebdomadaire(EspaceEtudiantUI *st_ui,
                                        const StuExamItem *exams, int nb_exams) {
    stu_vider_box(st_ui->dash_grille_box);

    char dimanche[MAX_DATE];
    date_ajouter_jours(st_ui->semaine_lundi, 6, dimanche);
    int y1 = 2027, m1 = 1, d1 = 1, y2 = 2027, m2 = 1, d2 = 7;
    parse_iso_date(st_ui->semaine_lundi, &y1, &m1, &d1);
    parse_iso_date(dimanche, &y2, &m2, &d2);
    char plage[96];
    if (m1 == m2 && y1 == y2) {
        snprintf(plage, sizeof(plage), "%02d - %02d %s %04d", d1, d2, NOM_MOIS_FR(m1), y1);
    } else {
        snprintf(plage, sizeof(plage), "%02d %s - %02d %s %04d",
                 d1, NOM_MOIS_COURT_FR(m1), d2, NOM_MOIS_COURT_FR(m2), y2);
    }
    gtk_label_set_text(GTK_LABEL(st_ui->dash_semaine_lbl), plage);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 0);
    gtk_widget_set_hexpand(grid, TRUE);

    GtkWidget *corner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(corner, 56, 46);
    gtk_grid_attach(GTK_GRID(grid), corner, 0, 0, 1, 1);

    char jours_iso[7][MAX_DATE];
    for (int d = 0; d < 7; d++) {
        date_ajouter_jours(st_ui->semaine_lundi, d, jours_iso[d]);
        int jy = 0, jm = 1, jd = 1;
        parse_iso_date(jours_iso[d], &jy, &jm, &jd);

        int a_exam = 0;
        for (int k = 0; k < nb_exams; k++) {
            if (strcmp(exams[k].date_exam, jours_iso[d]) == 0 &&
                examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) {
                a_exam = 1;
                break;
            }
        }
        int est_sel = (strcmp(jours_iso[d], st_ui->date_selectionnee) == 0);

        GtkWidget *day_btn = gtk_button_new();
        gtk_widget_add_css_class(day_btn, "stu-day-head");
        if (est_sel)     gtk_widget_add_css_class(day_btn, "selected");
        else if (a_exam) gtk_widget_add_css_class(day_btn, "has-exam");
        gtk_widget_set_hexpand(day_btn, TRUE);

        GtkWidget *db = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
        char num_s[8];
        snprintf(num_s, sizeof(num_s), "%02d", jd);
        GtkWidget *ln = gtk_label_new(num_s);
        gtk_widget_add_css_class(ln, "stu-day-num");
        gtk_widget_add_css_class(ln, "num-tabular");
        GtkWidget *lj = gtk_label_new(NOM_JOUR_FR(d));
        gtk_widget_add_css_class(lj, "stu-day-name");
        gtk_box_append(GTK_BOX(db), ln);
        gtk_box_append(GTK_BOX(db), lj);
        gtk_button_set_child(GTK_BUTTON(day_btn), db);

        StuCalDayCtx *dctx = g_new0(StuCalDayCtx, 1);
        dctx->st_ui = st_ui;
        stu_copier(dctx->date_iso, jours_iso[d], MAX_DATE);
        g_signal_connect_data(day_btn, "clicked", G_CALLBACK(on_cal_day_clicked),
                              dctx, free_stu_ctx, 0);

        gtk_grid_attach(GTK_GRID(grid), day_btn, d + 1, 0, 1, 1);
    }

    const int START_MIN = 8 * 60;
    const int NB_SLOTS  = 20;

    for (int h = 0; h < 10; h++) {
        char hs[10];
        snprintf(hs, sizeof(hs), "%02d:00", 8 + h);
        GtkWidget *hl = gtk_label_new(hs);
        gtk_widget_add_css_class(hl, "stu-time-axis");
        gtk_widget_add_css_class(hl, "num-tabular");
        gtk_widget_set_valign(hl, GTK_ALIGN_START);
        gtk_widget_set_halign(hl, GTK_ALIGN_END);
        gtk_widget_set_size_request(hl, 54, 48);
        gtk_grid_attach(GTK_GRID(grid), hl, 0, 1 + h * 2, 1, 2);
    }

    int occupe[7][20];
    memset(occupe, 0, sizeof(occupe));

    static const char *PASTEL_CLS[4] = {
        "stu-pastel-blue", "stu-pastel-lav", "stu-pastel-mint", "stu-pastel-sand"
    };

    int carte_idx = 0;
    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        int col = -1;
        for (int d = 0; d < 7; d++) {
            if (strcmp(exams[k].date_exam, jours_iso[d]) == 0) {
                col = d;
                break;
            }
        }
        if (col < 0) continue;

        int deb_m = parse_minutes(exams[k].heure_debut);
        int fin_m = parse_minutes(exams[k].heure_fin);
        if (fin_m <= deb_m) fin_m = deb_m + 120;

        int s0 = (deb_m - START_MIN) / 30;
        int s1 = (fin_m - START_MIN + 29) / 30;
        if (s0 < 0) s0 = 0;
        if (s1 > NB_SLOTS) s1 = NB_SLOTS;
        int span = s1 - s0;
        if (span < 2) span = 2;
        if (s0 + span > NB_SLOTS) s0 = NB_SLOTS - span;

        int conflit_slot = 0;
        for (int s = s0; s < s0 + span; s++) {
            if (occupe[col][s]) { conflit_slot = 1; break; }
        }
        if (conflit_slot) continue;
        for (int s = s0; s < s0 + span; s++) occupe[col][s] = 1;

        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "stu-grid-card");
        gtk_widget_add_css_class(btn, PASTEL_CLS[carte_idx % 4]);
        gtk_widget_set_hexpand(btn, TRUE);
        gtk_widget_set_vexpand(btn, TRUE);

        GtkWidget *cb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        char code_s[64];
        snprintf(code_s, sizeof(code_s), "%s • Place N° %d",
                 exams[k].filiere, exams[k].numero_place);
        GtkWidget *l_code = gtk_label_new(code_s);
        gtk_widget_add_css_class(l_code, "stu-grid-code");
        gtk_widget_add_css_class(l_code, "num-tabular");
        gtk_widget_set_halign(l_code, GTK_ALIGN_START);

        GtkWidget *l_mod = gtk_label_new(exams[k].nom_module);
        gtk_widget_add_css_class(l_mod, "stu-grid-title");
        gtk_label_set_wrap(GTK_LABEL(l_mod), TRUE);
        gtk_label_set_lines(GTK_LABEL(l_mod), 2);
        gtk_label_set_ellipsize(GTK_LABEL(l_mod), PANGO_ELLIPSIZE_END);
        gtk_label_set_xalign(GTK_LABEL(l_mod), 0.0f);
        gtk_widget_set_halign(l_mod, GTK_ALIGN_START);

        GtkWidget *l_sal = gtk_label_new(exams[k].nom_salle);
        gtk_widget_add_css_class(l_sal, "stu-grid-meta");
        gtk_widget_add_css_class(l_sal, "num-tabular");
        gtk_widget_set_halign(l_sal, GTK_ALIGN_START);

        char hor[24];
        snprintf(hor, sizeof(hor), "%s - %s", exams[k].heure_debut, exams[k].heure_fin);
        GtkWidget *l_hor = gtk_label_new(hor);
        gtk_widget_add_css_class(l_hor, "stu-grid-time");
        gtk_widget_add_css_class(l_hor, "num-tabular");
        gtk_widget_set_halign(l_hor, GTK_ALIGN_START);
        gtk_widget_set_vexpand(l_hor, TRUE);
        gtk_widget_set_valign(l_hor, GTK_ALIGN_END);

        gtk_box_append(GTK_BOX(cb), l_code);
        gtk_box_append(GTK_BOX(cb), l_mod);
        gtk_box_append(GTK_BOX(cb), l_sal);
        gtk_box_append(GTK_BOX(cb), l_hor);
        gtk_button_set_child(GTK_BUTTON(btn), cb);

        StuExamCardCtx *ectx = g_new0(StuExamCardCtx, 1);
        ectx->st_ui = st_ui;
        ectx->item  = exams[k];
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_stu_exam_card_clicked),
                              ectx, free_stu_ctx, 0);

        gtk_grid_attach(GTK_GRID(grid), btn, col + 1, 1 + s0, 1, span);
        carte_idx++;
    }

    for (int d = 0; d < 7; d++) {
        for (int s = 0; s < NB_SLOTS; ) {
            if (occupe[d][s]) { s++; continue; }
            int len = 1;
            if ((s % 2 == 0) && (s + 1 < NB_SLOTS) && !occupe[d][s + 1]) len = 2;

            GtkWidget *cell = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
            gtk_widget_add_css_class(cell, "stu-slot-cell");
            gtk_widget_set_hexpand(cell, TRUE);
            gtk_widget_set_size_request(cell, -1, 24 * len);
            gtk_grid_attach(GTK_GRID(grid), cell, d + 1, 1 + s, 1, len);
            s += len;
        }
    }

    gtk_box_append(GTK_BOX(st_ui->dash_grille_box), grid);
}

/* ------------------------------------------------------------------ */
/*  Rendu : Section inférieure "Mes Modules & Programme"              */
/* ------------------------------------------------------------------ */

static void remplir_modules_dashboard(EspaceEtudiantUI *st_ui,
                                      const StuModuleItem *mods, int nb_mods) {
    stu_vider_flowbox(st_ui->dash_modules_flow);

    if (nb_mods == 0) {
        GtkWidget *vide = gtk_label_new("Aucun module affecté à votre profil.");
        gtk_widget_add_css_class(vide, "muted");
        gtk_flow_box_append(GTK_FLOW_BOX(st_ui->dash_modules_flow), vide);
        return;
    }

    static const char *ICO_PASTEL[4] = {
        "stu-mod-ico-1", "stu-mod-ico-2", "stu-mod-ico-3", "stu-mod-ico-4"
    };

    for (int i = 0; i < nb_mods; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "stu-module-card");

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        GtkWidget *ico_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_add_css_class(ico_box, "stu-mod-ico");
        gtk_widget_add_css_class(ico_box, ICO_PASTEL[i % 4]);
        gtk_widget_set_valign(ico_box, GTK_ALIGN_CENTER);
        GtkWidget *ico = gtk_image_new_from_icon_name("accessories-dictionary-symbolic");
        gtk_widget_set_halign(ico, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(ico, GTK_ALIGN_CENTER);
        gtk_widget_set_vexpand(ico, TRUE);
        gtk_box_append(GTK_BOX(ico_box), ico);

        GtkWidget *txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_hexpand(txt, TRUE);
        gtk_widget_set_valign(txt, GTK_ALIGN_CENTER);
        GtkWidget *tit = gtk_label_new(mods[i].nom);
        gtk_widget_add_css_class(tit, "stu-mod-title");
        gtk_label_set_ellipsize(GTK_LABEL(tit), PANGO_ELLIPSIZE_END);
        gtk_widget_set_halign(tit, GTK_ALIGN_START);

        char sub_s[128];
        if (mods[i].date_exam[0]) {
            snprintf(sub_s, sizeof(sub_s), "%s N%d • S%d • %d min • %s",
                     mods[i].filiere, mods[i].niveau, mods[i].semestre,
                     mods[i].duree, mods[i].date_exam);
        } else {
            snprintf(sub_s, sizeof(sub_s), "%s N%d • S%d • %d min",
                     mods[i].filiere, mods[i].niveau, mods[i].semestre, mods[i].duree);
        }
        GtkWidget *sub = gtk_label_new(sub_s);
        gtk_widget_add_css_class(sub, "stu-mod-sub");
        gtk_widget_add_css_class(sub, "num-tabular");
        gtk_label_set_ellipsize(GTK_LABEL(sub), PANGO_ELLIPSIZE_END);
        gtk_widget_set_halign(sub, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(txt), tit);
        gtk_box_append(GTK_BOX(txt), sub);

        GtkWidget *chev = gtk_label_new(">");
        gtk_widget_add_css_class(chev, "stu-mod-chev");
        gtk_widget_set_valign(chev, GTK_ALIGN_CENTER);

        gtk_box_append(GTK_BOX(row), ico_box);
        gtk_box_append(GTK_BOX(row), txt);
        gtk_box_append(GTK_BOX(row), chev);
        gtk_button_set_child(GTK_BUTTON(btn), row);

        g_signal_connect(btn, "clicked", G_CALLBACK(on_stu_module_card_clicked), st_ui);
        gtk_flow_box_append(GTK_FLOW_BOX(st_ui->dash_modules_flow), btn);
    }
}

/* ------------------------------------------------------------------ */
/*  Rendu : Colonne droite (Mini-calendrier + Prochains Examens)      */
/* ------------------------------------------------------------------ */

static void remplir_mini_calendrier(EspaceEtudiantUI *st_ui,
                                    const StuExamItem *exams, int nb_exams) {
    stu_vider_grid(st_ui->cal_grille);

    char titre_m[48];
    snprintf(titre_m, sizeof(titre_m), "%s %d",
             NOM_MOIS_FR(st_ui->cal_mois), st_ui->cal_annee);
    gtk_label_set_text(GTK_LABEL(st_ui->cal_mois_lbl), titre_m);

    static const char *J_COURTS[7] = { "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam", "Dim" };
    for (int c = 0; c < 7; c++) {
        GtkWidget *jl = gtk_label_new(J_COURTS[c]);
        gtk_widget_add_css_class(jl, "stu-cal-dow");
        gtk_grid_attach(GTK_GRID(st_ui->cal_grille), jl, c, 0, 1, 1);
    }

    char premier[MAX_DATE];
    format_iso_date(st_ui->cal_annee, st_ui->cal_mois, 1, premier);
    int offset = date_jour_semaine_index(premier);

    for (int cell = 0; cell < 42; cell++) {
        int delta = cell - offset;
        char date_c[MAX_DATE];
        date_ajouter_jours(premier, delta, date_c);
        int cy = 0, cm = 0, cd = 0;
        parse_iso_date(date_c, &cy, &cm, &cd);

        int dans_mois = (cm == st_ui->cal_mois);
        int est_sel   = (strcmp(date_c, st_ui->date_selectionnee) == 0);
        int a_exam    = 0;
        for (int k = 0; k < nb_exams; k++) {
            if (strcmp(exams[k].date_exam, date_c) == 0) { a_exam = 1; break; }
        }

        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "stu-cal-day");
        if (!dans_mois)  gtk_widget_add_css_class(btn, "out");
        if (est_sel)     gtk_widget_add_css_class(btn, "selected");

        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
        char ds[8];
        snprintf(ds, sizeof(ds), "%d", cd);
        GtkWidget *lbl = gtk_label_new(ds);
        gtk_widget_add_css_class(lbl, "stu-cal-num");
        gtk_widget_add_css_class(lbl, "num-tabular");
        gtk_widget_set_halign(lbl, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(box), lbl);

        if (a_exam) {
            static const char *DOT_CLS[4] = {
                "stu-cal-dot", "stu-cal-dot-lav", "stu-cal-dot-mint", "stu-cal-dot-sand"
            };
            GtkWidget *dot = gtk_label_new("•");
            gtk_widget_add_css_class(dot, "stu-cal-dot");
            gtk_widget_add_css_class(dot, DOT_CLS[cd % 4]);
            gtk_box_append(GTK_BOX(box), dot);
        }
        gtk_button_set_child(GTK_BUTTON(btn), box);

        StuCalDayCtx *ctx = g_new0(StuCalDayCtx, 1);
        ctx->st_ui = st_ui;
        stu_copier(ctx->date_iso, date_c, MAX_DATE);
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_cal_day_clicked),
                              ctx, free_stu_ctx, 0);

        gtk_grid_attach(GTK_GRID(st_ui->cal_grille), btn, cell % 7, 1 + (cell / 7), 1, 1);
    }
}

static void remplir_timeline_prochains_examens(EspaceEtudiantUI *st_ui,
                                               const StuExamItem *exams, int nb_exams) {
    stu_vider_box(st_ui->timeline_box);

    static const char *DOT_CLS[4] = {
        "stu-tl-dot-1", "stu-tl-dot-2", "stu-tl-dot-3", "stu-tl-dot-4"
    };

    char derniere_date[MAX_DATE] = "";
    int affiches = 0;

    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        if (strcmp(derniere_date, exams[k].date_exam) != 0) {
            stu_copier(derniere_date, exams[k].date_exam, MAX_DATE);
            int y = 2027, m = 1, d = 1;
            parse_iso_date(derniere_date, &y, &m, &d);
            char date_lbl[48];
            snprintf(date_lbl, sizeof(date_lbl), "%02d %s %04d", d, NOM_MOIS_COURT_FR(m), y);

            GtkWidget *dh = gtk_label_new(date_lbl);
            gtk_widget_add_css_class(dh, "stu-tl-date");
            gtk_widget_add_css_class(dh, "num-tabular");
            gtk_widget_set_halign(dh, GTK_ALIGN_START);
            gtk_box_append(GTK_BOX(st_ui->timeline_box), dh);
        }

        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "stu-tl-row");

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *heure = gtk_label_new(exams[k].heure_debut);
        gtk_widget_add_css_class(heure, "stu-tl-time");
        gtk_widget_add_css_class(heure, "num-tabular");
        gtk_widget_set_valign(heure, GTK_ALIGN_CENTER);

        GtkWidget *dot = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_add_css_class(dot, "stu-tl-dot");
        gtk_widget_add_css_class(dot, DOT_CLS[affiches % 4]);
        gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);

        GtkWidget *info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
        gtk_widget_set_hexpand(info, TRUE);

        GtkWidget *l_tit = gtk_label_new(exams[k].nom_module);
        gtk_widget_add_css_class(l_tit, "stu-tl-title");
        gtk_label_set_ellipsize(GTK_LABEL(l_tit), PANGO_ELLIPSIZE_END);
        gtk_widget_set_halign(l_tit, GTK_ALIGN_START);

        char meta_s[128];
        snprintf(meta_s, sizeof(meta_s), "%s • Place N° %d (%s–%s)",
                 exams[k].nom_salle, exams[k].numero_place,
                 exams[k].heure_debut, exams[k].heure_fin);
        GtkWidget *l_meta = gtk_label_new(meta_s);
        gtk_widget_add_css_class(l_meta, "stu-tl-meta");
        gtk_widget_add_css_class(l_meta, "num-tabular");
        gtk_label_set_ellipsize(GTK_LABEL(l_meta), PANGO_ELLIPSIZE_END);
        gtk_widget_set_halign(l_meta, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(info), l_tit);
        gtk_box_append(GTK_BOX(info), l_meta);

        gtk_box_append(GTK_BOX(row), heure);
        gtk_box_append(GTK_BOX(row), dot);
        gtk_box_append(GTK_BOX(row), info);
        gtk_button_set_child(GTK_BUTTON(btn), row);

        StuExamCardCtx *ectx = g_new0(StuExamCardCtx, 1);
        ectx->st_ui = st_ui;
        ectx->item  = exams[k];
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_stu_exam_card_clicked),
                              ectx, free_stu_ctx, 0);

        gtk_box_append(GTK_BOX(st_ui->timeline_box), btn);
        affiches++;
    }

    if (affiches == 0) {
        GtkWidget *vide = gtk_label_new("Aucun examen trouvé pour ces critères.");
        gtk_widget_add_css_class(vide, "muted");
        gtk_widget_set_halign(vide, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(st_ui->timeline_box), vide);
    }
}

/* ------------------------------------------------------------------ */
/*  Rendu des pages secondaires (Emploi, Examens, Salles, Modules...) */
/* ------------------------------------------------------------------ */

static void remplir_page_emploi(EspaceEtudiantUI *st_ui,
                                const StuExamItem *exams, int nb_exams) {
    stu_vider_box(st_ui->page_emploi_box);

    if (nb_exams == 0) {
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
        gtk_widget_add_css_class(c, "card");
        gtk_widget_set_valign(c, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(c), gtk_label_new("Aucun examen programmé pour votre promotion pour le moment."));
        gtk_box_append(GTK_BOX(st_ui->page_emploi_box), c);
        return;
    }

    static const char *BADGE_CLS[4] = { "pill-blue", "pill-lav", "pill-mint", "pill-sand" };
    char dern_date[MAX_DATE] = "";
    GtkWidget *groupe_box = NULL;

    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        if (strcmp(dern_date, exams[k].date_exam) != 0) {
            stu_copier(dern_date, exams[k].date_exam, MAX_DATE);
            int y = 2027, m = 1, d = 1;
            parse_iso_date(dern_date, &y, &m, &d);
            int dow = date_jour_semaine_index(dern_date);

            groupe_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
            gtk_widget_add_css_class(groupe_box, "card");
            gtk_widget_set_valign(groupe_box, GTK_ALIGN_START);

            char hd[64];
            snprintf(hd, sizeof(hd), "%s %02d %s %04d",
                     NOM_JOUR_FR(dow), d, NOM_MOIS_FR(m), y);
            GtkWidget *lh = gtk_label_new(hd);
            gtk_widget_add_css_class(lh, "section-title");
            gtk_widget_add_css_class(lh, "num-tabular");
            gtk_widget_set_halign(lh, GTK_ALIGN_START);
            gtk_widget_set_margin_bottom(lh, 4);
            gtk_box_append(GTK_BOX(groupe_box), lh);
            gtk_box_append(GTK_BOX(st_ui->page_emploi_box), groupe_box);
        }

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
        gtk_widget_add_css_class(row, "stu-emploi-row");

        char hor[24];
        snprintf(hor, sizeof(hor), "%s – %s", exams[k].heure_debut, exams[k].heure_fin);
        GtkWidget *badge = gtk_label_new(hor);
        gtk_widget_add_css_class(badge, "stu-badge-time");
        gtk_widget_add_css_class(badge, BADGE_CLS[k % 4]);
        gtk_widget_add_css_class(badge, "num-tabular");
        gtk_widget_set_valign(badge, GTK_ALIGN_CENTER);

        GtkWidget *det = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_hexpand(det, TRUE);
        GtkWidget *lm = gtk_label_new(exams[k].nom_module);
        gtk_widget_add_css_class(lm, "stu-mod-title");
        gtk_widget_set_halign(lm, GTK_ALIGN_START);

        char info_s[384];
        snprintf(info_s, sizeof(info_s),
                 "Salle : %s (%d places)  •  Place N° %d (Rangée R%d)  •  Durée : %d min  •  Surveillant(s) : %s",
                 exams[k].nom_salle, exams[k].capacite_salle,
                 exams[k].numero_place, exams[k].rangee,
                 exams[k].duree, exams[k].noms_surveillants);
        GtkWidget *li = gtk_label_new(info_s);
        gtk_widget_add_css_class(li, "muted");
        gtk_widget_add_css_class(li, "num-tabular");
        gtk_widget_set_halign(li, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(det), lm);
        gtk_box_append(GTK_BOX(det), li);
        gtk_box_append(GTK_BOX(row), badge);
        gtk_box_append(GTK_BOX(row), det);
        gtk_box_append(GTK_BOX(groupe_box), row);
    }
}

static void remplir_page_examens(EspaceEtudiantUI *st_ui,
                                 const StuExamItem *exams, int nb_exams) {
    stu_vider_listbox(st_ui->page_examens_list);
    int affiches = 0;
    static const int W[7] = { 0, 105, 80, 80, 80, 115, 105 };
    static const char *DUR_CLS[3] = { "pill-blue", "pill-lav", "pill-mint" };

    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        char dur_s[24], pl_s[32];
        snprintf(dur_s, sizeof(dur_s), "%d min", exams[k].duree);
        snprintf(pl_s,  sizeof(pl_s),  "N° %d (R%d)", exams[k].numero_place, exams[k].rangee);

        GtkWidget *lmod = gtk_label_new(exams[k].nom_module);
        gtk_label_set_xalign(GTK_LABEL(lmod), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(lmod), PANGO_ELLIPSIZE_END);
        gtk_widget_set_hexpand(lmod, TRUE);
        gtk_widget_add_css_class(lmod, "stu-mod-title");
        if (st_ui->ex_sg[0]) gtk_size_group_add_widget(st_ui->ex_sg[0], lmod);
        gtk_box_append(GTK_BOX(row), lmod);

        const char *t_cols[3] = { exams[k].date_exam, exams[k].heure_debut, exams[k].heure_fin };
        for (int c = 0; c < 3; c++) {
            GtkWidget *lbl = gtk_label_new(t_cols[c]);
            gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
            gtk_widget_set_size_request(lbl, W[c + 1], -1);
            gtk_widget_add_css_class(lbl, "num-tabular");
            if (st_ui->ex_sg[c + 1]) gtk_size_group_add_widget(st_ui->ex_sg[c + 1], lbl);
            gtk_box_append(GTK_BOX(row), lbl);
        }

        GtkWidget *w_dur = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_size_request(w_dur, W[4], -1);
        GtkWidget *pd = gtk_label_new(dur_s);
        gtk_widget_add_css_class(pd, "pill-badge");
        gtk_widget_add_css_class(pd, DUR_CLS[k % 3]);
        gtk_widget_add_css_class(pd, "num-tabular");
        gtk_box_append(GTK_BOX(w_dur), pd);
        if (st_ui->ex_sg[4]) gtk_size_group_add_widget(st_ui->ex_sg[4], w_dur);
        gtk_box_append(GTK_BOX(row), w_dur);

        GtkWidget *lsal = gtk_label_new(exams[k].nom_salle);
        gtk_label_set_xalign(GTK_LABEL(lsal), 0.0f);
        gtk_widget_set_size_request(lsal, W[5], -1);
        gtk_widget_add_css_class(lsal, "num-tabular");
        if (st_ui->ex_sg[5]) gtk_size_group_add_widget(st_ui->ex_sg[5], lsal);
        gtk_box_append(GTK_BOX(row), lsal);

        GtkWidget *w_pl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_size_request(w_pl, W[6], -1);
        GtkWidget *ppl = gtk_label_new(pl_s);
        gtk_widget_add_css_class(ppl, "pill-badge");
        gtk_widget_add_css_class(ppl, "pill-royal");
        gtk_widget_add_css_class(ppl, "num-tabular");
        gtk_box_append(GTK_BOX(w_pl), ppl);
        if (st_ui->ex_sg[6]) gtk_size_group_add_widget(st_ui->ex_sg[6], w_pl);
        gtk_box_append(GTK_BOX(row), w_pl);

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        gtk_list_box_append(GTK_LIST_BOX(st_ui->page_examens_list), lb_row);
        affiches++;
    }

    char cnt[80];
    snprintf(cnt, sizeof(cnt), "%d examen%s programmé%s pour %s Niveau %d",
             affiches, affiches > 1 ? "s" : "", affiches > 1 ? "s" : "",
             st_ui->etudiant.filiere, st_ui->etudiant.niveau);
    gtk_label_set_text(GTK_LABEL(st_ui->page_examens_count), cnt);
}

static void remplir_page_salles(EspaceEtudiantUI *st_ui,
                                const StuExamItem *exams, int nb_exams) {
    stu_vider_box(st_ui->page_salles_list_box);

    if (nb_exams == 0) {
        st_ui->has_salle_sel = 0;
        gtk_label_set_text(GTK_LABEL(st_ui->salle_info_lbl),
                           "Aucune salle affectée pour le moment.");
        gtk_label_set_text(GTK_LABEL(st_ui->salle_legende_lbl), "");
        if (st_ui->salle_drawing_area) gtk_widget_queue_draw(st_ui->salle_drawing_area);
        return;
    }

    /* Conserver la sélection courante si toujours présente, sinon prendre le 1er examen */
    int sel_trouve = 0;
    if (st_ui->has_salle_sel) {
        for (int k = 0; k < nb_exams; k++) {
            if (exams[k].id == st_ui->salle_sel_exam.id) {
                selectionner_examen_salle(st_ui, &exams[k]);
                sel_trouve = 1;
                break;
            }
        }
    }
    if (!sel_trouve) {
        selectionner_examen_salle(st_ui, &exams[0]);
    }

    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "stu-salle-item");
        if (st_ui->has_salle_sel && exams[k].id == st_ui->salle_sel_exam.id)
            gtk_widget_add_css_class(btn, "active");

        GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);

        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *sb = gtk_label_new(exams[k].nom_salle);
        gtk_widget_add_css_class(sb, "stu-badge-room");
        gtk_widget_add_css_class(sb, "num-tabular");

        char pl_s[32];
        snprintf(pl_s, sizeof(pl_s), "Place N° %d (R%d)",
                 exams[k].numero_place, exams[k].rangee);
        GtkWidget *pb = gtk_label_new(pl_s);
        gtk_widget_add_css_class(pb, "stu-pill-soft");
        gtk_widget_add_css_class(pb, "num-tabular");
        gtk_widget_set_hexpand(pb, TRUE);
        gtk_widget_set_halign(pb, GTK_ALIGN_END);

        gtk_box_append(GTK_BOX(top), sb);
        gtk_box_append(GTK_BOX(top), pb);

        GtkWidget *lm = gtk_label_new(exams[k].nom_module);
        gtk_widget_add_css_class(lm, "stu-mod-title");
        gtk_label_set_ellipsize(GTK_LABEL(lm), PANGO_ELLIPSIZE_END);
        gtk_widget_set_halign(lm, GTK_ALIGN_START);

        char inf[128];
        snprintf(inf, sizeof(inf), "%s (%s - %s) • %d places",
                 exams[k].date_exam, exams[k].heure_debut, exams[k].heure_fin,
                 exams[k].capacite_salle);
        GtkWidget *li = gtk_label_new(inf);
        gtk_widget_add_css_class(li, "muted");
        gtk_widget_add_css_class(li, "num-tabular");
        gtk_widget_set_halign(li, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(col), top);
        gtk_box_append(GTK_BOX(col), lm);
        gtk_box_append(GTK_BOX(col), li);
        gtk_button_set_child(GTK_BUTTON(btn), col);

        StuExamCardCtx *ectx = g_new0(StuExamCardCtx, 1);
        ectx->st_ui = st_ui;
        ectx->item  = exams[k];
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_salle_exam_btn_clicked),
                              ectx, free_stu_ctx, 0);

        gtk_box_append(GTK_BOX(st_ui->page_salles_list_box), btn);
    }
}

typedef struct StuModLinkCtx {
    EspaceEtudiantUI *st_ui;
    int               id_module;
    StuExamItem       exam;
    int               has_exam;
} StuModLinkCtx;

static void on_mod_voir_place_clicked(GtkButton *b, gpointer data) {
    (void)b;
    StuModLinkCtx *ctx = (StuModLinkCtx *)data;
    if (ctx->has_exam) {
        selectionner_examen_salle(ctx->st_ui, &ctx->exam);
        stu_aller_page(ctx->st_ui, STU_PAGE_SALLES);
    }
}

static void on_mod_details_clicked(GtkButton *b, gpointer data) {
    (void)b;
    StuModLinkCtx *ctx = (StuModLinkCtx *)data;
    if (ctx->has_exam) {
        afficher_detail_examen_dialog(ctx->st_ui, &ctx->exam);
    } else if (ctx->st_ui && ctx->st_ui->app_ui) {
        GtkAlertDialog *dlg = gtk_alert_dialog_new("Module en attente de planification");
        gtk_alert_dialog_set_detail(dlg,
            "La date, l'horaire et la salle de ce module seront publiés dès validation par l'administration ENSAH.");
        gtk_alert_dialog_show(dlg, GTK_WINDOW(ctx->st_ui->app_ui->fenetre));
        g_object_unref(dlg);
    }
}

static void remplir_page_modules(EspaceEtudiantUI *st_ui,
                                 const StuModuleItem *mods, int nb_mods,
                                 const StuExamItem *exams, int nb_exams) {
    stu_vider_flowbox(st_ui->page_modules_flow);

    int total_min = 0, nb_insc_val = 0;
    for (int i = 0; i < nb_mods; i++) {
        total_min += mods[i].duree;
        if (mods[i].est_inscrit) nb_insc_val++;
    }
    if (st_ui->mod_kpi_actifs) {
        char b[48];
        snprintf(b, sizeof(b), "%d Module%s actif%s",
                 nb_mods, nb_mods > 1 ? "s" : "", nb_mods > 1 ? "s" : "");
        gtk_label_set_text(GTK_LABEL(st_ui->mod_kpi_actifs), b);
    }
    if (st_ui->mod_kpi_heures) {
        char b[48];
        double hrs = total_min / 60.0;
        snprintf(b, sizeof(b), "%.1fh d'examen", hrs);
        gtk_label_set_text(GTK_LABEL(st_ui->mod_kpi_heures), b);
    }
    if (st_ui->mod_kpi_inscr) {
        char b[48];
        snprintf(b, sizeof(b), "%d Inscription%s validée%s",
                 nb_insc_val, nb_insc_val > 1 ? "s" : "", nb_insc_val > 1 ? "s" : "");
        gtk_label_set_text(GTK_LABEL(st_ui->mod_kpi_inscr), b);
    }

    if (nb_mods == 0) {
        GtkWidget *vide = gtk_label_new("Aucun module enregistré pour votre filière et niveau.");
        gtk_widget_add_css_class(vide, "muted");
        gtk_flow_box_append(GTK_FLOW_BOX(st_ui->page_modules_flow), vide);
        return;
    }

    static const char *TOP_PASTEL[4] = { "pill-blue", "pill-lav", "pill-mint", "pill-sand" };
    static const char *ICO_PASTEL[4] = { "stu-mod-ico-1", "stu-mod-ico-2", "stu-mod-ico-3", "stu-mod-ico-4" };
    static const char *BOX_PASTEL[4] = { "stu-pastel-blue", "stu-pastel-lav", "stu-pastel-mint", "stu-pastel-sand" };

    for (int i = 0; i < nb_mods; i++) {
        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_widget_add_css_class(card, "card");
        gtk_widget_set_size_request(card, 300, -1);
        gtk_widget_set_valign(card, GTK_ALIGN_START);

        /* Fine barre d'accent pastel en haut (3px) */
        GtkWidget *topbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(topbar, "stu-mod-topbar");
        gtk_widget_add_css_class(topbar, TOP_PASTEL[i % 4]);

        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char sem_s[48];
        snprintf(sem_s, sizeof(sem_s), "%s • S%d", mods[i].filiere, mods[i].semestre);
        GtkWidget *pill = gtk_label_new(sem_s);
        gtk_widget_add_css_class(pill, "pill-badge");
        gtk_widget_add_css_class(pill, TOP_PASTEL[i % 4]);
        gtk_widget_add_css_class(pill, "num-tabular");

        GtkWidget *stat = gtk_label_new(mods[i].est_inscrit ? "Inscrit" : "Promotion");
        gtk_widget_add_css_class(stat, "pill-badge");
        gtk_widget_add_css_class(stat, mods[i].est_inscrit ? "pill-mint" : "pill-sand");
        GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_hexpand(sp, TRUE);
        gtk_box_append(GTK_BOX(top), pill);
        gtk_box_append(GTK_BOX(top), sp);
        gtk_box_append(GTK_BOX(top), stat);

        /* Titre + vignette icône pastel */
        GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *ico_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_add_css_class(ico_box, "stu-mod-ico");
        gtk_widget_add_css_class(ico_box, ICO_PASTEL[i % 4]);
        gtk_widget_set_valign(ico_box, GTK_ALIGN_START);
        GtkWidget *ico = gtk_image_new_from_icon_name("accessories-dictionary-symbolic");
        gtk_widget_set_halign(ico, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(ico, GTK_ALIGN_CENTER);
        gtk_widget_set_vexpand(ico, TRUE);
        gtk_box_append(GTK_BOX(ico_box), ico);

        GtkWidget *tit = gtk_label_new(mods[i].nom);
        gtk_widget_add_css_class(tit, "section-title");
        gtk_label_set_wrap(GTK_LABEL(tit), TRUE);
        gtk_label_set_xalign(GTK_LABEL(tit), 0.0f);
        gtk_widget_set_halign(tit, GTK_ALIGN_START);
        gtk_widget_set_valign(tit, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(hdr), ico_box);
        gtk_box_append(GTK_BOX(hdr), tit);

        /* Métadonnées complètes */
        char meta_s[192];
        snprintf(meta_s, sizeof(meta_s),
                 "Niveau %d • Durée : %d min • %d inscrit%s\nResp. : %s",
                 mods[i].niveau, mods[i].duree,
                 mods[i].nb_inscrits, mods[i].nb_inscrits > 1 ? "s" : "",
                 mods[i].noms_surveillants);
        GtkWidget *det = gtk_label_new(meta_s);
        gtk_widget_add_css_class(det, "muted");
        gtk_widget_add_css_class(det, "num-tabular");
        gtk_label_set_wrap(GTK_LABEL(det), TRUE);
        gtk_label_set_xalign(GTK_LABEL(det), 0.0f);
        gtk_widget_set_halign(det, GTK_ALIGN_START);

        /* Mini-encadré pastel date / heure / salle */
        GtkWidget *ex_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_add_css_class(ex_box, "stu-grid-card");
        gtk_widget_add_css_class(ex_box, BOX_PASTEL[i % 4]);
        char ex_txt[160];
        if (mods[i].date_exam[0]) {
            snprintf(ex_txt, sizeof(ex_txt), "%s à %s  •  %s  •  Place N° %d",
                     mods[i].date_exam, mods[i].heure_debut,
                     mods[i].nom_salle, mods[i].numero_place);
        } else {
            snprintf(ex_txt, sizeof(ex_txt), "En attente de planification");
        }
        GtkWidget *ex_lbl = gtk_label_new(ex_txt);
        gtk_widget_add_css_class(ex_lbl, "stu-mod-title");
        gtk_widget_add_css_class(ex_lbl, "num-tabular");
        gtk_label_set_wrap(GTK_LABEL(ex_lbl), TRUE);
        gtk_label_set_xalign(GTK_LABEL(ex_lbl), 0.0f);
        gtk_box_append(GTK_BOX(ex_box), ex_lbl);

        /* Trouver l'épreuve correspondante pour les liens d'action */
        StuExamItem found_ex;
        memset(&found_ex, 0, sizeof(found_ex));
        int has_ex = 0;
        for (int k = 0; k < nb_exams; k++) {
            if (exams[k].id_module == mods[i].id) {
                found_ex = exams[k];
                has_ex   = 1;
                break;
            }
        }

        GtkWidget *foot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_add_css_class(foot, "stu-mod-footer");
        if (has_ex) {
            GtkWidget *b_pl = gtk_button_new_with_label("Voir ma place →");
            gtk_widget_add_css_class(b_pl, "stu-link-btn");
            StuModLinkCtx *c1 = g_new0(StuModLinkCtx, 1);
            c1->st_ui = st_ui; c1->id_module = mods[i].id; c1->exam = found_ex; c1->has_exam = 1;
            g_signal_connect_data(b_pl, "clicked", G_CALLBACK(on_mod_voir_place_clicked), c1, free_stu_ctx, 0);
            gtk_box_append(GTK_BOX(foot), b_pl);
        }
        GtkWidget *fsp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_hexpand(fsp, TRUE);
        GtkWidget *b_det = gtk_button_new_with_label("Détails");
        gtk_widget_add_css_class(b_det, "stu-link-btn");
        StuModLinkCtx *c2 = g_new0(StuModLinkCtx, 1);
        c2->st_ui = st_ui; c2->id_module = mods[i].id; c2->exam = found_ex; c2->has_exam = has_ex;
        g_signal_connect_data(b_det, "clicked", G_CALLBACK(on_mod_details_clicked), c2, free_stu_ctx, 0);
        gtk_box_append(GTK_BOX(foot), fsp);
        gtk_box_append(GTK_BOX(foot), b_det);

        gtk_box_append(GTK_BOX(card), topbar);
        gtk_box_append(GTK_BOX(card), top);
        gtk_box_append(GTK_BOX(card), hdr);
        gtk_box_append(GTK_BOX(card), det);
        gtk_box_append(GTK_BOX(card), ex_box);
        gtk_box_append(GTK_BOX(card), foot);
        gtk_flow_box_append(GTK_FLOW_BOX(st_ui->page_modules_flow), card);
    }
}

static void remplir_page_notifications(EspaceEtudiantUI *st_ui,
                                       const StuExamItem *exams, int nb_exams,
                                       const StuModuleItem *mods, int nb_mods) {
    stu_vider_box(st_ui->page_notifs_box);
    int nb_notifs = 0;

    if (st_ui->has_next_exam) {
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
        gtk_widget_add_css_class(c, "card");
        gtk_widget_add_css_class(c, "stu-notif-card");
        gtk_widget_set_valign(c, GTK_ALIGN_START);

        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *tag = gtk_label_new("Prochain examen");
        gtk_widget_add_css_class(tag, "pill-badge");
        gtk_widget_add_css_class(tag, "pill-sand");
        GtkWidget *t = gtk_label_new("Prochain examen programmé");
        gtk_widget_add_css_class(t, "section-title");
        gtk_widget_set_hexpand(t, TRUE);
        gtk_widget_set_halign(t, GTK_ALIGN_START);
        GtkWidget *dt = gtk_label_new(st_ui->next_exam.date_exam);
        gtk_widget_add_css_class(dt, "pill-badge");
        gtk_widget_add_css_class(dt, "pill-blue");
        gtk_widget_add_css_class(dt, "num-tabular");
        gtk_box_append(GTK_BOX(top), tag);
        gtk_box_append(GTK_BOX(top), t);
        gtk_box_append(GTK_BOX(top), dt);

        char msg[320];
        snprintf(msg, sizeof(msg),
                 "Votre prochain examen (%s) aura lieu le %s de %s à %s en %s (Place N° %d, Rangée R%d).",
                 st_ui->next_exam.nom_module, st_ui->next_exam.date_exam,
                 st_ui->next_exam.heure_debut, st_ui->next_exam.heure_fin,
                 st_ui->next_exam.nom_salle, st_ui->next_exam.numero_place,
                 st_ui->next_exam.rangee);
        GtkWidget *m = gtk_label_new(msg);
        gtk_widget_add_css_class(m, "muted");
        gtk_widget_add_css_class(m, "num-tabular");
        gtk_label_set_wrap(GTK_LABEL(m), TRUE);
        gtk_widget_set_halign(m, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(c), top);
        gtk_box_append(GTK_BOX(c), m);
        gtk_box_append(GTK_BOX(st_ui->page_notifs_box), c);
        nb_notifs++;
    }

    for (int k = 0; k < nb_exams; k++) {
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        gtk_widget_add_css_class(c, "card");
        gtk_widget_add_css_class(c, "stu-notif-mint");
        gtk_widget_set_valign(c, GTK_ALIGN_START);

        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *tag = gtk_label_new("Convocation confirmée");
        gtk_widget_add_css_class(tag, "pill-badge");
        gtk_widget_add_css_class(tag, "pill-mint");
        char tit[160];
        snprintf(tit, sizeof(tit), "%s", exams[k].nom_module);
        GtkWidget *t = gtk_label_new(tit);
        gtk_widget_add_css_class(t, "stu-mod-title");
        gtk_widget_set_hexpand(t, TRUE);
        gtk_widget_set_halign(t, GTK_ALIGN_START);
        GtkWidget *dt = gtk_label_new(exams[k].date_exam);
        gtk_widget_add_css_class(dt, "muted");
        gtk_widget_add_css_class(dt, "num-tabular");
        gtk_box_append(GTK_BOX(top), tag);
        gtk_box_append(GTK_BOX(top), t);
        gtk_box_append(GTK_BOX(top), dt);

        char msg[384];
        snprintf(msg, sizeof(msg),
                 "Affectation : %s (Place N° %d, R%d) • Créneau : %s (%s – %s) • Surveillants : %s",
                 exams[k].nom_salle, exams[k].numero_place, exams[k].rangee,
                 exams[k].date_exam, exams[k].heure_debut, exams[k].heure_fin,
                 exams[k].noms_surveillants);
        GtkWidget *m = gtk_label_new(msg);
        gtk_widget_add_css_class(m, "muted");
        gtk_widget_add_css_class(m, "num-tabular");
        gtk_label_set_wrap(GTK_LABEL(m), TRUE);
        gtk_widget_set_halign(m, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(c), top);
        gtk_box_append(GTK_BOX(c), m);
        gtk_box_append(GTK_BOX(st_ui->page_notifs_box), c);
        nb_notifs++;
    }

    for (int i = 0; i < nb_mods; i++) {
        if (mods[i].date_exam[0] != '\0') continue;
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        gtk_widget_add_css_class(c, "card");
        gtk_widget_add_css_class(c, "stu-notif-lav");
        gtk_widget_set_valign(c, GTK_ALIGN_START);

        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *tag = gtk_label_new("Planification en attente");
        gtk_widget_add_css_class(tag, "pill-badge");
        gtk_widget_add_css_class(tag, "pill-lav");
        GtkWidget *t = gtk_label_new(mods[i].nom);
        gtk_widget_add_css_class(t, "stu-mod-title");
        gtk_widget_set_hexpand(t, TRUE);
        gtk_widget_set_halign(t, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(top), tag);
        gtk_box_append(GTK_BOX(top), t);

        GtkWidget *m = gtk_label_new(
            "La date et la salle de cet examen seront publiées dès validation par l'administration.");
        gtk_widget_add_css_class(m, "muted");
        gtk_label_set_wrap(GTK_LABEL(m), TRUE);
        gtk_widget_set_halign(m, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(c), top);
        gtk_box_append(GTK_BOX(c), m);
        gtk_box_append(GTK_BOX(st_ui->page_notifs_box), c);
        nb_notifs++;
    }

    if (st_ui->notif_badge_lbl != NULL) {
        char b[16];
        snprintf(b, sizeof(b), "%d", nb_notifs);
        gtk_label_set_text(GTK_LABEL(st_ui->notif_badge_lbl), b);
        gtk_widget_set_visible(st_ui->notif_badge_lbl, nb_notifs > 0);
    }
}

/* ------------------------------------------------------------------ */
/*  Rafraîchissement global Espace Étudiant                           */
/* ------------------------------------------------------------------ */

static void stu_rafraichir_tout(EspaceEtudiantUI *st_ui) {
    if (st_ui == NULL || st_ui->etudiant.id <= 0) return;

    StuExamItem exams[128];
    int nb_exams = charger_examens_etudiant(st_ui, exams, 128);

    StuModuleItem mods[64];
    int nb_mods = charger_modules_etudiant(st_ui, mods, 64);

    char init[4] = "ET";
    if (st_ui->etudiant.prenom[0] && st_ui->etudiant.nom[0]) {
        init[0] = (char)toupper((unsigned char)st_ui->etudiant.prenom[0]);
        init[1] = (char)toupper((unsigned char)st_ui->etudiant.nom[0]);
        init[2] = '\0';
    }
    char nom_complet[110];
    snprintf(nom_complet, sizeof(nom_complet), "%s %s",
             st_ui->etudiant.prenom, st_ui->etudiant.nom);
    char fil_niv[64];
    snprintf(fil_niv, sizeof(fil_niv), "%s • Niveau %d",
             st_ui->etudiant.filiere, st_ui->etudiant.niveau);

    gtk_label_set_text(GTK_LABEL(st_ui->sb_avatar_lbl), init);
    gtk_label_set_text(GTK_LABEL(st_ui->sb_nom_lbl),    nom_complet);
    gtk_label_set_text(GTK_LABEL(st_ui->sb_cne_lbl),    st_ui->etudiant.cne);
    gtk_label_set_text(GTK_LABEL(st_ui->sb_fil_lbl),    fil_niv);

    if (st_ui->topbar_sub_lbl != NULL) {
        char tb[256];
        snprintf(tb, sizeof(tb), "%s  •  CNE : %s  •  %s Niveau %d",
                 nom_complet, st_ui->etudiant.cne,
                 st_ui->etudiant.filiere, st_ui->etudiant.niveau);
        gtk_label_set_text(GTK_LABEL(st_ui->topbar_sub_lbl), tb);
    }

    gtk_label_set_text(GTK_LABEL(st_ui->prof_avatar_lbl), init);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_nom_lbl),    nom_complet);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_cne_lbl),    st_ui->etudiant.cne);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_fil_lbl),    st_ui->filiere_nom_complet);
    char niv_s[48];
    snprintf(niv_s, sizeof(niv_s), "Cycle Ingénieur — Niveau %d", st_ui->etudiant.niveau);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_niv_lbl), niv_s);

    char sm[16], se[16];
    snprintf(sm, sizeof(sm), "%d", nb_mods);
    snprintf(se, sizeof(se), "%d", nb_exams);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_stats_mod_lbl), sm);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_stats_ex_lbl),  se);

    actualiser_bandeau_prochain_examen(st_ui, exams, nb_exams);
    remplir_grille_hebdomadaire(st_ui, exams, nb_exams);
    remplir_modules_dashboard(st_ui, mods, nb_mods);
    remplir_mini_calendrier(st_ui, exams, nb_exams);
    remplir_timeline_prochains_examens(st_ui, exams, nb_exams);

    remplir_page_emploi(st_ui, exams, nb_exams);
    remplir_page_examens(st_ui, exams, nb_exams);
    remplir_page_salles(st_ui, exams, nb_exams);
    remplir_page_modules(st_ui, mods, nb_mods, exams, nb_exams);
    remplir_page_notifications(st_ui, exams, nb_exams, mods, nb_mods);
}

/* ------------------------------------------------------------------ */
/*  Construction des pages de l'Espace Étudiant                       */
/* ------------------------------------------------------------------ */

static GtkWidget *creer_page_stu_dashboard(EspaceEtudiantUI *st_ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(root, TRUE);
    gtk_widget_set_vexpand(root, TRUE);

    /* === COLONNE CENTRALE === */
    GtkWidget *centre_scroll = gtk_scrolled_window_new();
    gtk_widget_set_hexpand(centre_scroll, TRUE);
    gtk_widget_set_vexpand(centre_scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(centre_scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *centre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(centre, "stu-centre-canvas");
    gtk_widget_set_margin_top(centre, 20);
    gtk_widget_set_margin_bottom(centre, 22);
    gtk_widget_set_margin_start(centre, 24);
    gtk_widget_set_margin_end(centre, 24);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(centre_scroll), centre);

    /* 1. BANDEAU PRIORITAIRE "PROCHAIN EXAMEN" + COMPTE À REBOURS */
    st_ui->next_banner_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(st_ui->next_banner_box, "stu-next-banner");

    GtkWidget *b_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    st_ui->next_badge_lbl = gtk_label_new("PROCHAIN EXAMEN");
    gtk_widget_add_css_class(st_ui->next_badge_lbl, "stu-next-micro");
    gtk_widget_set_valign(st_ui->next_badge_lbl, GTK_ALIGN_CENTER);

    st_ui->next_place_lbl = gtk_label_new("Place N° 1");
    gtk_widget_add_css_class(st_ui->next_place_lbl, "pill-badge");
    gtk_widget_add_css_class(st_ui->next_place_lbl, "pill-sand");
    gtk_widget_add_css_class(st_ui->next_place_lbl, "num-tabular");
    gtk_widget_set_valign(st_ui->next_place_lbl, GTK_ALIGN_CENTER);

    GtkWidget *b_sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(b_sp, TRUE);

    st_ui->next_countdown_lbl = gtk_label_new("Dans 0j 00h 00min 00s");
    gtk_widget_add_css_class(st_ui->next_countdown_lbl, "stu-countdown-big");
    gtk_widget_add_css_class(st_ui->next_countdown_lbl, "num-tabular");

    gtk_box_append(GTK_BOX(b_top), st_ui->next_badge_lbl);
    gtk_box_append(GTK_BOX(b_top), st_ui->next_place_lbl);
    gtk_box_append(GTK_BOX(b_top), b_sp);
    gtk_box_append(GTK_BOX(b_top), st_ui->next_countdown_lbl);

    GtkWidget *b_mid = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *b_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_hexpand(b_txt, TRUE);

    st_ui->next_title_lbl = gtk_label_new("Module");
    gtk_widget_add_css_class(st_ui->next_title_lbl, "stu-next-title");
    gtk_widget_set_halign(st_ui->next_title_lbl, GTK_ALIGN_START);

    st_ui->next_meta_lbl = gtk_label_new("");
    gtk_widget_add_css_class(st_ui->next_meta_lbl, "stu-next-meta");
    gtk_widget_add_css_class(st_ui->next_meta_lbl, "num-tabular");
    gtk_widget_set_halign(st_ui->next_meta_lbl, GTK_ALIGN_START);

    st_ui->next_consignes_lbl = gtk_label_new(STU_CONSIGNES_STD);
    gtk_widget_add_css_class(st_ui->next_consignes_lbl, "stu-next-consignes");
    gtk_widget_set_halign(st_ui->next_consignes_lbl, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(b_txt), st_ui->next_title_lbl);
    gtk_box_append(GTK_BOX(b_txt), st_ui->next_meta_lbl);
    gtk_box_append(GTK_BOX(b_txt), st_ui->next_consignes_lbl);

    st_ui->next_plan_btn = gtk_button_new_with_label("Voir ma place");
    gtk_widget_add_css_class(st_ui->next_plan_btn, "btn-primary");
    gtk_widget_add_css_class(st_ui->next_plan_btn, "stu-btn-compact");
    gtk_widget_set_valign(st_ui->next_plan_btn, GTK_ALIGN_END);
    g_signal_connect(st_ui->next_plan_btn, "clicked",
                     G_CALLBACK(on_next_voir_place_clicked), st_ui);

    gtk_box_append(GTK_BOX(b_mid), b_txt);
    gtk_box_append(GTK_BOX(b_mid), st_ui->next_plan_btn);

    gtk_box_append(GTK_BOX(st_ui->next_banner_box), b_top);
    gtk_box_append(GTK_BOX(st_ui->next_banner_box), b_mid);
    gtk_box_append(GTK_BOX(centre), st_ui->next_banner_box);

    /* Titre Calendrier hebdomadaire */
    GtkWidget *titre = gtk_label_new("Calendrier des Examens — Semestre en cours");
    gtk_widget_add_css_class(titre, "stu-main-title");
    gtk_widget_set_halign(titre, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(centre), titre);

    GtkWidget *nav_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    st_ui->dash_semaine_lbl = gtk_label_new("");
    gtk_widget_add_css_class(st_ui->dash_semaine_lbl, "stu-week-label");
    gtk_widget_add_css_class(st_ui->dash_semaine_lbl, "num-tabular");

    GtkWidget *b_prev = gtk_button_new_with_label("<");
    GtkWidget *b_next = gtk_button_new_with_label(">");
    gtk_widget_add_css_class(b_prev, "stu-icon-btn");
    gtk_widget_add_css_class(b_next, "stu-icon-btn");
    g_signal_connect(b_prev, "clicked", G_CALLBACK(on_semaine_prec), st_ui);
    g_signal_connect(b_next, "clicked", G_CALLBACK(on_semaine_suiv), st_ui);

    GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(sp, TRUE);

    GtkWidget *vue_pill = gtk_label_new("Semaine");
    gtk_widget_add_css_class(vue_pill, "stu-view-pill");

    gtk_box_append(GTK_BOX(nav_bar), st_ui->dash_semaine_lbl);
    gtk_box_append(GTK_BOX(nav_bar), b_prev);
    gtk_box_append(GTK_BOX(nav_bar), b_next);
    gtk_box_append(GTK_BOX(nav_bar), sp);
    gtk_box_append(GTK_BOX(nav_bar), vue_pill);
    gtk_box_append(GTK_BOX(centre), nav_bar);

    GtkWidget *grille_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(grille_card, "stu-grid-container");
    st_ui->dash_grille_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(grille_card), st_ui->dash_grille_box);
    gtk_box_append(GTK_BOX(centre), grille_card);

    GtkWidget *mod_tit = gtk_label_new("Mes Modules & Programme");
    gtk_widget_add_css_class(mod_tit, "stu-sub-title");
    gtk_widget_set_halign(mod_tit, GTK_ALIGN_START);
    gtk_widget_set_margin_top(mod_tit, 4);
    gtk_box_append(GTK_BOX(centre), mod_tit);

    st_ui->dash_modules_flow = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(st_ui->dash_modules_flow), GTK_SELECTION_NONE);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(st_ui->dash_modules_flow), 2);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(st_ui->dash_modules_flow), 2);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(st_ui->dash_modules_flow), 12);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(st_ui->dash_modules_flow), 12);
    gtk_box_append(GTK_BOX(centre), st_ui->dash_modules_flow);

    /* === COLONNE DROITE === */
    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(droite, "stu-right-panel");
    gtk_widget_set_size_request(droite, 320, -1);

    st_ui->search_entry = gtk_search_entry_new();
    gtk_widget_add_css_class(st_ui->search_entry, "stu-search-entry");
    gtk_entry_set_placeholder_text(GTK_ENTRY(st_ui->search_entry),
                                   "Rechercher un examen, module, salle...");
    g_signal_connect(st_ui->search_entry, "changed", G_CALLBACK(on_stu_search_changed), st_ui);
    gtk_box_append(GTK_BOX(droite), st_ui->search_entry);

    GtkWidget *cal_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(cal_card, "stu-mini-cal-card");

    GtkWidget *cal_hd = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    st_ui->cal_mois_lbl = gtk_label_new("Janvier 2027");
    gtk_widget_add_css_class(st_ui->cal_mois_lbl, "section-title");
    gtk_widget_set_hexpand(st_ui->cal_mois_lbl, TRUE);
    gtk_widget_set_halign(st_ui->cal_mois_lbl, GTK_ALIGN_START);

    GtkWidget *cm_prev = gtk_button_new_with_label("<");
    GtkWidget *cm_next = gtk_button_new_with_label(">");
    gtk_widget_add_css_class(cm_prev, "stu-icon-btn");
    gtk_widget_add_css_class(cm_next, "stu-icon-btn");
    g_signal_connect(cm_prev, "clicked", G_CALLBACK(on_cal_mois_prec), st_ui);
    g_signal_connect(cm_next, "clicked", G_CALLBACK(on_cal_mois_suiv), st_ui);

    gtk_box_append(GTK_BOX(cal_hd), st_ui->cal_mois_lbl);
    gtk_box_append(GTK_BOX(cal_hd), cm_prev);
    gtk_box_append(GTK_BOX(cal_hd), cm_next);
    gtk_box_append(GTK_BOX(cal_card), cal_hd);

    st_ui->cal_grille = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(st_ui->cal_grille), TRUE);
    gtk_grid_set_row_spacing(GTK_GRID(st_ui->cal_grille), 4);
    gtk_grid_set_column_spacing(GTK_GRID(st_ui->cal_grille), 2);
    gtk_box_append(GTK_BOX(cal_card), st_ui->cal_grille);
    gtk_box_append(GTK_BOX(droite), cal_card);

    GtkWidget *tl_tit = gtk_label_new("Prochains Examens");
    gtk_widget_add_css_class(tl_tit, "stu-sub-title");
    gtk_widget_set_halign(tl_tit, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(droite), tl_tit);

    GtkWidget *tl_scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(tl_scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(tl_scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    st_ui->timeline_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(tl_scroll), st_ui->timeline_box);
    gtk_box_append(GTK_BOX(droite), tl_scroll);

    gtk_box_append(GTK_BOX(root), centre_scroll);
    gtk_box_append(GTK_BOX(root), droite);
    return root;
}

static GtkWidget *creer_page_stu_scrollable_box(const char *titre_txt,
                                                const char *sous_titre_txt,
                                                GtkWidget **box_out) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 24);
    gtk_widget_set_margin_bottom(wrap, 24);
    gtk_widget_set_margin_start(wrap, 28);
    gtk_widget_set_margin_end(wrap, 28);

    GtkWidget *t = gtk_label_new(titre_txt);
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    GtkWidget *st = gtk_label_new(sous_titre_txt);
    gtk_widget_add_css_class(st, "muted");
    gtk_widget_set_halign(st, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(wrap), t);
    gtk_box_append(GTK_BOX(wrap), st);

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc, TRUE);
    gtk_widget_set_hexpand(sc, TRUE);
    GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), inner);
    gtk_box_append(GTK_BOX(wrap), sc);

    *box_out = inner;
    return wrap;
}

static GtkWidget *creer_page_stu_examens(EspaceEtudiantUI *st_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 24);
    gtk_widget_set_margin_bottom(wrap, 24);
    gtk_widget_set_margin_start(wrap, 28);
    gtk_widget_set_margin_end(wrap, 28);

    GtkWidget *t = gtk_label_new("Mes Examens");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);

    st_ui->page_examens_count = gtk_label_new("");
    gtk_widget_add_css_class(st_ui->page_examens_count, "muted");
    gtk_widget_set_halign(st_ui->page_examens_count, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(wrap), t);
    gtk_box_append(GTK_BOX(wrap), st_ui->page_examens_count);

    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(card, "card");
    gtk_widget_set_vexpand(card, FALSE);
    gtk_widget_set_valign(card, GTK_ALIGN_START);

    static const char *COLS[7] = { "MODULE", "DATE", "DÉBUT", "FIN", "DURÉE", "SALLE", "PLACE" };
    static const int W[7]      = { 0, 105, 80, 80, 80, 115, 105 };
    GtkWidget *hd = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(hd, "table-header");
    for (int c = 0; c < 7; c++) {
        st_ui->ex_sg[c] = gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
        GtkWidget *lbl = gtk_label_new(COLS[c]);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        if (W[c] > 0) gtk_widget_set_size_request(lbl, W[c], -1);
        else          gtk_widget_set_hexpand(lbl, TRUE);
        gtk_size_group_add_widget(st_ui->ex_sg[c], lbl);
        gtk_box_append(GTK_BOX(hd), lbl);
    }

    st_ui->page_examens_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(st_ui->page_examens_list), GTK_SELECTION_NONE);
    gtk_widget_add_css_class(st_ui->page_examens_list, "table-box");

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sc), TRUE);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(sc), 520);
    gtk_widget_set_vexpand(sc, FALSE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), st_ui->page_examens_list);

    gtk_box_append(GTK_BOX(card), hd);
    gtk_box_append(GTK_BOX(card), sc);
    gtk_box_append(GTK_BOX(wrap), card);
    return wrap;
}

static GtkWidget *creer_page_stu_salles(EspaceEtudiantUI *st_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 22);
    gtk_widget_set_margin_bottom(wrap, 22);
    gtk_widget_set_margin_start(wrap, 24);
    gtk_widget_set_margin_end(wrap, 24);

    GtkWidget *t = gtk_label_new("Mes Salles & Plan de Placement");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    GtkWidget *st = gtk_label_new(
        "Cliquez sur une épreuve à gauche pour visualiser votre place exacte dans la salle.");
    gtk_widget_add_css_class(st, "muted");
    gtk_widget_set_halign(st, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(wrap), t);
    gtk_box_append(GTK_BOX(wrap), st);

    GtkWidget *split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_vexpand(split, TRUE);

    /* Colonne gauche : sélecteur des examens */
    GtkWidget *gauche_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(gauche_card, "card");
    gtk_widget_set_size_request(gauche_card, 320, -1);

    GtkWidget *gl = gtk_label_new("Épreuves & Salles affectées");
    gtk_widget_add_css_class(gl, "section-title");
    gtk_widget_set_halign(gl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(gauche_card), gl);

    GtkWidget *sc_l = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc_l, TRUE);
    st_ui->page_salles_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc_l), st_ui->page_salles_list_box);
    gtk_box_append(GTK_BOX(gauche_card), sc_l);

    /* Colonne droite : Plan visuel Cairo (GtkDrawingArea) */
    GtkWidget *droite_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(droite_card, "card");
    gtk_widget_set_hexpand(droite_card, TRUE);
    gtk_widget_set_vexpand(droite_card, TRUE);

    st_ui->salle_info_lbl = gtk_label_new("Plan de salle");
    gtk_widget_add_css_class(st_ui->salle_info_lbl, "section-title");
    gtk_widget_add_css_class(st_ui->salle_info_lbl, "num-tabular");
    gtk_label_set_wrap(GTK_LABEL(st_ui->salle_info_lbl), TRUE);
    gtk_widget_set_halign(st_ui->salle_info_lbl, GTK_ALIGN_START);

    st_ui->salle_drawing_area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(st_ui->salle_drawing_area, TRUE);
    gtk_widget_set_vexpand(st_ui->salle_drawing_area, TRUE);
    gtk_widget_set_size_request(st_ui->salle_drawing_area, 420, 360);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st_ui->salle_drawing_area),
                                   dessiner_plan_salle, st_ui, NULL);

    st_ui->salle_legende_lbl = gtk_label_new("");
    gtk_widget_add_css_class(st_ui->salle_legende_lbl, "pill-badge");
    gtk_widget_add_css_class(st_ui->salle_legende_lbl, "pill-mint");
    gtk_widget_add_css_class(st_ui->salle_legende_lbl, "num-tabular");
    gtk_label_set_wrap(GTK_LABEL(st_ui->salle_legende_lbl), TRUE);
    gtk_widget_set_halign(st_ui->salle_legende_lbl, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(droite_card), st_ui->salle_info_lbl);
    gtk_box_append(GTK_BOX(droite_card), st_ui->salle_drawing_area);
    gtk_box_append(GTK_BOX(droite_card), st_ui->salle_legende_lbl);

    gtk_box_append(GTK_BOX(split), gauche_card);
    gtk_box_append(GTK_BOX(split), droite_card);
    gtk_box_append(GTK_BOX(wrap), split);
    return wrap;
}

static GtkWidget *creer_page_stu_modules(EspaceEtudiantUI *st_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 22);
    gtk_widget_set_margin_bottom(wrap, 22);
    gtk_widget_set_margin_start(wrap, 26);
    gtk_widget_set_margin_end(wrap, 26);

    GtkWidget *hdr_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *hdr_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(hdr_txt, TRUE);
    GtkWidget *t = gtk_label_new("Mes Modules");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    GtkWidget *st = gtk_label_new("Modules de votre filière, niveau et inscriptions validées");
    gtk_widget_add_css_class(st, "muted");
    gtk_widget_set_halign(st, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(hdr_txt), t);
    gtk_box_append(GTK_BOX(hdr_txt), st);

    /* 3 petits indicateurs horizontaux */
    GtkWidget *kpis = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_valign(kpis, GTK_ALIGN_CENTER);
    st_ui->mod_kpi_actifs = gtk_label_new("0 Modules actifs");
    gtk_widget_add_css_class(st_ui->mod_kpi_actifs, "pill-badge");
    gtk_widget_add_css_class(st_ui->mod_kpi_actifs, "pill-blue");
    gtk_widget_add_css_class(st_ui->mod_kpi_actifs, "num-tabular");

    st_ui->mod_kpi_heures = gtk_label_new("0.0h d'examen");
    gtk_widget_add_css_class(st_ui->mod_kpi_heures, "pill-badge");
    gtk_widget_add_css_class(st_ui->mod_kpi_heures, "pill-lav");
    gtk_widget_add_css_class(st_ui->mod_kpi_heures, "num-tabular");

    st_ui->mod_kpi_inscr = gtk_label_new("0 Inscriptions validées");
    gtk_widget_add_css_class(st_ui->mod_kpi_inscr, "pill-badge");
    gtk_widget_add_css_class(st_ui->mod_kpi_inscr, "pill-mint");
    gtk_widget_add_css_class(st_ui->mod_kpi_inscr, "num-tabular");

    gtk_box_append(GTK_BOX(kpis), st_ui->mod_kpi_actifs);
    gtk_box_append(GTK_BOX(kpis), st_ui->mod_kpi_heures);
    gtk_box_append(GTK_BOX(kpis), st_ui->mod_kpi_inscr);

    gtk_box_append(GTK_BOX(hdr_row), hdr_txt);
    gtk_box_append(GTK_BOX(hdr_row), kpis);

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    st_ui->page_modules_flow = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(st_ui->page_modules_flow), GTK_SELECTION_NONE);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(st_ui->page_modules_flow), 2);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(st_ui->page_modules_flow), 3);
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(st_ui->page_modules_flow), FALSE);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(st_ui->page_modules_flow), 14);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(st_ui->page_modules_flow), 14);
    gtk_widget_set_valign(st_ui->page_modules_flow, GTK_ALIGN_START);

    /* Bandeau compact Progression & Règlement des examens ENSAH */
    GtkWidget *reg = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(reg, "stu-reglement-banner");
    gtk_widget_set_valign(reg, GTK_ALIGN_START);
    GtkWidget *rt = gtk_label_new("Progression & Règlement des examens ENSAH");
    gtk_widget_add_css_class(rt, "section-title");
    gtk_widget_set_halign(rt, GTK_ALIGN_START);
    GtkWidget *rd = gtk_label_new(
        "Présence obligatoire 15 min avant le début de chaque épreuve muni(e) de la carte d'étudiant ENSAH et du CNE. "
        "Les téléphones portables et objets connectés sont strictement interdits en salle d'examen.");
    gtk_widget_add_css_class(rd, "muted");
    gtk_label_set_wrap(GTK_LABEL(rd), TRUE);
    gtk_widget_set_halign(rd, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(reg), rt);
    gtk_box_append(GTK_BOX(reg), rd);

    gtk_box_append(GTK_BOX(inner), st_ui->page_modules_flow);
    gtk_box_append(GTK_BOX(inner), reg);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), inner);

    gtk_box_append(GTK_BOX(wrap), hdr_row);
    gtk_box_append(GTK_BOX(wrap), sc);
    return wrap;
}

static GtkWidget *creer_page_stu_profil(EspaceEtudiantUI *st_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 26);
    gtk_widget_set_margin_bottom(wrap, 26);
    gtk_widget_set_margin_start(wrap, 30);
    gtk_widget_set_margin_end(wrap, 30);

    GtkWidget *t = gtk_label_new("Mon Profil Étudiant");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(wrap), t);

    GtkWidget *cols = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);

    GtkWidget *id_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(id_card, "card");
    gtk_widget_set_hexpand(id_card, TRUE);

    GtkWidget *hd = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    st_ui->prof_avatar_lbl = gtk_label_new("ET");
    gtk_widget_add_css_class(st_ui->prof_avatar_lbl, "stu-avatar-lg");
    gtk_widget_set_valign(st_ui->prof_avatar_lbl, GTK_ALIGN_CENTER);

    GtkWidget *hd_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    st_ui->prof_nom_lbl = gtk_label_new("Etudiant ENSAH");
    gtk_widget_add_css_class(st_ui->prof_nom_lbl, "page-title");
    gtk_widget_set_halign(st_ui->prof_nom_lbl, GTK_ALIGN_START);
    st_ui->prof_cne_lbl = gtk_label_new("CNE");
    gtk_widget_add_css_class(st_ui->prof_cne_lbl, "badge-status");
    gtk_widget_add_css_class(st_ui->prof_cne_lbl, "num-tabular");
    gtk_widget_set_halign(st_ui->prof_cne_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(hd_txt), st_ui->prof_nom_lbl);
    gtk_box_append(GTK_BOX(hd_txt), st_ui->prof_cne_lbl);

    gtk_box_append(GTK_BOX(hd), st_ui->prof_avatar_lbl);
    gtk_box_append(GTK_BOX(hd), hd_txt);
    gtk_box_append(GTK_BOX(id_card), hd);

    st_ui->prof_fil_lbl = gtk_label_new("");
    gtk_widget_add_css_class(st_ui->prof_fil_lbl, "section-title");
    gtk_widget_set_halign(st_ui->prof_fil_lbl, GTK_ALIGN_START);
    st_ui->prof_niv_lbl = gtk_label_new("");
    gtk_widget_add_css_class(st_ui->prof_niv_lbl, "muted");
    gtk_widget_set_halign(st_ui->prof_niv_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(id_card), st_ui->prof_fil_lbl);
    gtk_box_append(GTK_BOX(id_card), st_ui->prof_niv_lbl);

    GtkWidget *kpi_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *km = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(km, "stu-kpi-mini");
    gtk_widget_set_hexpand(km, TRUE);
    GtkWidget *kml = gtk_label_new("MODULES AFFECTÉS");
    gtk_widget_add_css_class(kml, "stat-label");
    gtk_widget_set_halign(kml, GTK_ALIGN_START);
    st_ui->prof_stats_mod_lbl = gtk_label_new("0");
    gtk_widget_add_css_class(st_ui->prof_stats_mod_lbl, "stat-value");
    gtk_widget_add_css_class(st_ui->prof_stats_mod_lbl, "num-tabular");
    gtk_widget_set_halign(st_ui->prof_stats_mod_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(km), kml);
    gtk_box_append(GTK_BOX(km), st_ui->prof_stats_mod_lbl);

    GtkWidget *ke = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(ke, "stu-kpi-mini");
    gtk_widget_set_hexpand(ke, TRUE);
    GtkWidget *kel = gtk_label_new("EXAMENS PROGRAMMÉS");
    gtk_widget_add_css_class(kel, "stat-label");
    gtk_widget_set_halign(kel, GTK_ALIGN_START);
    st_ui->prof_stats_ex_lbl = gtk_label_new("0");
    gtk_widget_add_css_class(st_ui->prof_stats_ex_lbl, "stat-value");
    gtk_widget_add_css_class(st_ui->prof_stats_ex_lbl, "num-tabular");
    gtk_widget_set_halign(st_ui->prof_stats_ex_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(ke), kel);
    gtk_box_append(GTK_BOX(ke), st_ui->prof_stats_ex_lbl);

    gtk_box_append(GTK_BOX(kpi_row), km);
    gtk_box_append(GTK_BOX(kpi_row), ke);
    gtk_box_append(GTK_BOX(id_card), kpi_row);

    GtkWidget *ro_note = gtk_label_new(
        "Espace en lecture seule : contactez la scolarité ENSAH pour toute correction administrative.");
    gtk_widget_add_css_class(ro_note, "muted");
    gtk_label_set_wrap(GTK_LABEL(ro_note), TRUE);
    gtk_widget_set_halign(ro_note, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(id_card), ro_note);

    GtkWidget *pwd_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(pwd_card, "card");
    gtk_widget_set_size_request(pwd_card, 360, -1);

    GtkWidget *pt = gtk_label_new("Sécurité du compte");
    gtk_widget_add_css_class(pt, "section-title");
    gtk_widget_set_halign(pt, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(pwd_card), pt);

    GtkWidget *la = gtk_label_new("Ancien mot de passe");
    gtk_widget_add_css_class(la, "field-label"); gtk_widget_set_halign(la, GTK_ALIGN_START);
    st_ui->prof_pwd_ancien = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(st_ui->prof_pwd_ancien), TRUE);

    GtkWidget *ln = gtk_label_new("Nouveau mot de passe (min. 4 car.)");
    gtk_widget_add_css_class(ln, "field-label"); gtk_widget_set_halign(ln, GTK_ALIGN_START);
    st_ui->prof_pwd_nouveau = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(st_ui->prof_pwd_nouveau), TRUE);

    GtkWidget *lc = gtk_label_new("Confirmer le nouveau mot de passe");
    gtk_widget_add_css_class(lc, "field-label"); gtk_widget_set_halign(lc, GTK_ALIGN_START);
    st_ui->prof_pwd_confirm = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(st_ui->prof_pwd_confirm), TRUE);

    st_ui->prof_pwd_msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(st_ui->prof_pwd_msg), TRUE);
    gtk_widget_set_visible(st_ui->prof_pwd_msg, FALSE);

    GtkWidget *b_pwd = gtk_button_new_with_label("Mettre a jour le mot de passe");
    gtk_widget_add_css_class(b_pwd, "btn-primary");
    g_signal_connect(b_pwd, "clicked", G_CALLBACK(on_stu_pwd_valider), st_ui);

    gtk_box_append(GTK_BOX(pwd_card), la);
    gtk_box_append(GTK_BOX(pwd_card), st_ui->prof_pwd_ancien);
    gtk_box_append(GTK_BOX(pwd_card), ln);
    gtk_box_append(GTK_BOX(pwd_card), st_ui->prof_pwd_nouveau);
    gtk_box_append(GTK_BOX(pwd_card), lc);
    gtk_box_append(GTK_BOX(pwd_card), st_ui->prof_pwd_confirm);
    gtk_box_append(GTK_BOX(pwd_card), st_ui->prof_pwd_msg);
    gtk_box_append(GTK_BOX(pwd_card), b_pwd);

    gtk_box_append(GTK_BOX(cols), id_card);
    gtk_box_append(GTK_BOX(cols), pwd_card);
    gtk_box_append(GTK_BOX(wrap), cols);
    return wrap;
}

/* ------------------------------------------------------------------ */
/*  API publique                                                      */
/* ------------------------------------------------------------------ */

GtkWidget *espace_etudiant_creer(AppUI *app_ui, GCallback on_logout_cb) {
    EspaceEtudiantUI *st_ui = g_new0(EspaceEtudiantUI, 1);
    st_ui->app_ui = app_ui;
    app_ui->espace_etudiant = st_ui;

    stu_copier(st_ui->semaine_lundi,     "2027-01-11", MAX_DATE);
    stu_copier(st_ui->date_selectionnee, "2027-01-12", MAX_DATE);
    st_ui->cal_annee = 2027;
    st_ui->cal_mois  = 1;

    GtkWidget *racine = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(racine, TRUE);
    gtk_widget_set_vexpand(racine, TRUE);
    g_signal_connect(racine, "destroy", G_CALLBACK(on_stu_root_destroy), st_ui);

    /* === COLONNE GAUCHE : Barre de navigation (#FFFFFF) === */
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(sidebar, "stu-sidebar");
    gtk_widget_set_size_request(sidebar, 240, -1);

    GtkWidget *brand = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_bottom(brand, 20);
    gtk_widget_set_margin_start(brand, 6);

    GtkWidget *logo = gtk_label_new("PE");
    gtk_widget_add_css_class(logo, "stu-logo-badge");
    gtk_widget_set_valign(logo, GTK_ALIGN_CENTER);

    GtkWidget *bt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    GtkWidget *b1 = gtk_label_new("ENSAH");
    gtk_widget_add_css_class(b1, "brand-title");
    gtk_widget_set_halign(b1, GTK_ALIGN_START);
    GtkWidget *b2 = gtk_label_new("PlanifExamens");
    gtk_widget_add_css_class(b2, "brand-sub");
    gtk_widget_set_halign(b2, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(bt), b1);
    gtk_box_append(GTK_BOX(bt), b2);

    gtk_box_append(GTK_BOX(brand), logo);
    gtk_box_append(GTK_BOX(brand), bt);
    gtk_box_append(GTK_BOX(sidebar), brand);

    static const char *NAV_LABELS[STU_NAV_COUNT] = {
        "Tableau de bord",
        "Mon Emploi du temps",
        "Mes Examens",
        "Mes Salles",
        "Mes Modules",
        "Notifications"
    };
    static const char *NAV_ICONS[STU_NAV_COUNT] = {
        "view-grid-symbolic",
        "x-office-calendar-symbolic",
        "document-properties-symbolic",
        "go-home-symbolic",
        "accessories-dictionary-symbolic",
        "mail-unread-symbolic"
    };

    for (int i = 0; i < STU_NAV_COUNT; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "stu-nav-btn");

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        gtk_box_append(GTK_BOX(row), gtk_image_new_from_icon_name(NAV_ICONS[i]));
        GtkWidget *lbl = gtk_label_new(NAV_LABELS[i]);
        gtk_widget_set_hexpand(lbl, TRUE);
        gtk_widget_set_halign(lbl, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(row), lbl);

        if (i == STU_PAGE_NOTIFS) {
            st_ui->notif_badge_lbl = gtk_label_new("0");
            gtk_widget_add_css_class(st_ui->notif_badge_lbl, "stu-notif-pill");
            gtk_widget_add_css_class(st_ui->notif_badge_lbl, "num-tabular");
            gtk_widget_set_visible(st_ui->notif_badge_lbl, FALSE);
            gtk_box_append(GTK_BOX(row), st_ui->notif_badge_lbl);
        }

        gtk_button_set_child(GTK_BUTTON(btn), row);

        StuNavCtx *nctx = g_new0(StuNavCtx, 1);
        nctx->st_ui = st_ui;
        nctx->page  = (StuPageId)i;
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_stu_nav_clicked),
                              nctx, free_stu_ctx, 0);
        st_ui->nav_btns[i] = btn;
        gtk_box_append(GTK_BOX(sidebar), btn);
    }

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(sidebar), spacer);

    GtkWidget *p_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(p_card, "stu-profile-card");

    GtkWidget *p_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    st_ui->sb_avatar_lbl = gtk_label_new("ET");
    gtk_widget_add_css_class(st_ui->sb_avatar_lbl, "stu-avatar");
    gtk_widget_set_valign(st_ui->sb_avatar_lbl, GTK_ALIGN_CENTER);

    GtkWidget *p_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_widget_set_hexpand(p_txt, TRUE);
    st_ui->sb_nom_lbl = gtk_label_new("Etudiant");
    gtk_widget_add_css_class(st_ui->sb_nom_lbl, "stu-profile-name");
    gtk_label_set_ellipsize(GTK_LABEL(st_ui->sb_nom_lbl), PANGO_ELLIPSIZE_END);
    gtk_widget_set_halign(st_ui->sb_nom_lbl, GTK_ALIGN_START);

    st_ui->sb_cne_lbl = gtk_label_new("CNE");
    gtk_widget_add_css_class(st_ui->sb_cne_lbl, "stu-profile-meta");
    gtk_widget_add_css_class(st_ui->sb_cne_lbl, "num-tabular");
    gtk_widget_set_halign(st_ui->sb_cne_lbl, GTK_ALIGN_START);

    st_ui->sb_fil_lbl = gtk_label_new("Filiere");
    gtk_widget_add_css_class(st_ui->sb_fil_lbl, "stu-profile-meta");
    gtk_widget_set_halign(st_ui->sb_fil_lbl, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(p_txt), st_ui->sb_nom_lbl);
    gtk_box_append(GTK_BOX(p_txt), st_ui->sb_cne_lbl);
    gtk_box_append(GTK_BOX(p_txt), st_ui->sb_fil_lbl);
    gtk_box_append(GTK_BOX(p_top), st_ui->sb_avatar_lbl);
    gtk_box_append(GTK_BOX(p_top), p_txt);

    GtkWidget *b_prof = gtk_button_new_with_label("Voir mon profil");
    gtk_widget_add_css_class(b_prof, "btn-primary");
    gtk_widget_add_css_class(b_prof, "stu-btn-compact");
    g_signal_connect(b_prof, "clicked", G_CALLBACK(on_stu_voir_profil), st_ui);

    GtkWidget *b_out = gtk_button_new_with_label("Déconnexion");
    gtk_widget_add_css_class(b_out, "btn-logout");
    gtk_widget_add_css_class(b_out, "stu-btn-compact");
    g_signal_connect(b_out, "clicked", on_logout_cb, app_ui);

    gtk_box_append(GTK_BOX(p_card), p_top);
    gtk_box_append(GTK_BOX(p_card), b_prof);
    gtk_box_append(GTK_BOX(p_card), b_out);
    gtk_box_append(GTK_BOX(sidebar), p_card);

    /* === ZONE PRINCIPALE À DROITE DE LA SIDEBAR === */
    GtkWidget *contenu = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(contenu, TRUE);
    gtk_widget_set_vexpand(contenu, TRUE);

    /* En-tête de l'Espace Étudiant + boutons Export (.ics / .pdf) */
    GtkWidget *topbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(topbar, "stu-topbar");

    GtkWidget *tb_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(tb_txt, TRUE);
    GtkWidget *tb_tit = gtk_label_new("Espace Étudiant — ENSAH");
    gtk_widget_add_css_class(tb_tit, "section-title");
    gtk_widget_set_halign(tb_tit, GTK_ALIGN_START);
    st_ui->topbar_sub_lbl = gtk_label_new("");
    gtk_widget_add_css_class(st_ui->topbar_sub_lbl, "muted");
    gtk_widget_add_css_class(st_ui->topbar_sub_lbl, "num-tabular");
    gtk_widget_set_halign(st_ui->topbar_sub_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(tb_txt), tb_tit);
    gtk_box_append(GTK_BOX(tb_txt), st_ui->topbar_sub_lbl);

    GtkWidget *b_ics = gtk_button_new_with_label("Exporter mon planning (.ics)");
    gtk_widget_add_css_class(b_ics, "stu-btn-outline");
    gtk_widget_set_valign(b_ics, GTK_ALIGN_CENTER);
    g_signal_connect(b_ics, "clicked", G_CALLBACK(on_exporter_ics_clicked), st_ui);

    GtkWidget *b_pdf = gtk_button_new_with_label("Télécharger ma convocation (.pdf)");
    gtk_widget_add_css_class(b_pdf, "stu-btn-solid");
    gtk_widget_set_valign(b_pdf, GTK_ALIGN_CENTER);
    g_signal_connect(b_pdf, "clicked", G_CALLBACK(on_telecharger_pdf_clicked), st_ui);

    gtk_box_append(GTK_BOX(topbar), tb_txt);
    gtk_box_append(GTK_BOX(topbar), b_ics);
    gtk_box_append(GTK_BOX(topbar), b_pdf);
    gtk_box_append(GTK_BOX(contenu), topbar);

    /* Pile des pages */
    st_ui->pile_pages = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(st_ui->pile_pages),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(st_ui->pile_pages), 160);
    gtk_widget_set_hexpand(st_ui->pile_pages, TRUE);
    gtk_widget_set_vexpand(st_ui->pile_pages, TRUE);

    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_dashboard(st_ui),
                        STU_PAGE_KEYS[STU_PAGE_DASHBOARD]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_scrollable_box(
                            "Mon Emploi du temps",
                            "Planning détaillé classé par journée et horaire",
                            &st_ui->page_emploi_box),
                        STU_PAGE_KEYS[STU_PAGE_EMPLOI]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_examens(st_ui),
                        STU_PAGE_KEYS[STU_PAGE_EXAMENS]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_salles(st_ui),
                        STU_PAGE_KEYS[STU_PAGE_SALLES]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_modules(st_ui),
                        STU_PAGE_KEYS[STU_PAGE_MODULES]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_scrollable_box(
                            "Notifications",
                            "Convocations, rappels d'examens et annonces de planification",
                            &st_ui->page_notifs_box),
                        STU_PAGE_KEYS[STU_PAGE_NOTIFS]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_profil(st_ui),
                        STU_PAGE_KEYS[STU_PAGE_PROFIL]);

    gtk_box_append(GTK_BOX(contenu), st_ui->pile_pages);
    gtk_box_append(GTK_BOX(racine), sidebar);
    gtk_box_append(GTK_BOX(racine), contenu);
    stu_aller_page(st_ui, STU_PAGE_DASHBOARD);

    return racine;
}

void espace_etudiant_charger_session(AppUI *app_ui, const Utilisateur *user) {
    if (app_ui == NULL || app_ui->espace_etudiant == NULL || user == NULL) return;
    EspaceEtudiantUI *st_ui = app_ui->espace_etudiant;
    stu_arreter_timer_compte_rebours(st_ui);

    st_ui->user = *user;
    memset(&st_ui->etudiant, 0, sizeof(st_ui->etudiant));
    st_ui->has_salle_sel = 0;

    if (!etudiant_trouver_par_id(app_ui->db, user->id_etudiant, &st_ui->etudiant)) {
        etudiant_trouver_par_cne(app_ui->db, user->username, &st_ui->etudiant);
    }
    charger_nom_filiere(app_ui->db, st_ui->etudiant.filiere,
                        st_ui->filiere_nom_complet, sizeof(st_ui->filiere_nom_complet));

    StuExamItem exams[8];
    int nb = charger_examens_etudiant(st_ui, exams, 8);
    if (nb > 0 && exams[0].date_exam[0] != '\0') {
        stu_copier(st_ui->date_selectionnee, exams[0].date_exam, MAX_DATE);
        date_lundi_semaine(exams[0].date_exam, st_ui->semaine_lundi);
        int y = 2027, m = 1, d = 1;
        if (parse_iso_date(exams[0].date_exam, &y, &m, &d)) {
            st_ui->cal_annee = y;
            st_ui->cal_mois  = m;
        }
    }

    st_ui->filtre_recherche[0] = '\0';
    if (st_ui->search_entry != NULL)
        gtk_editable_set_text(GTK_EDITABLE(st_ui->search_entry), "");

    stu_aller_page(st_ui, STU_PAGE_DASHBOARD);
    stu_rafraichir_tout(st_ui);
}

void espace_etudiant_reinitialiser(AppUI *app_ui) {
    if (app_ui == NULL || app_ui->espace_etudiant == NULL) return;
    EspaceEtudiantUI *st_ui = app_ui->espace_etudiant;
    stu_arreter_timer_compte_rebours(st_ui);
    st_ui->has_next_exam = 0;
    st_ui->has_salle_sel = 0;
    memset(&st_ui->user,      0, sizeof(st_ui->user));
    memset(&st_ui->etudiant,  0, sizeof(st_ui->etudiant));
    memset(&st_ui->next_exam, 0, sizeof(st_ui->next_exam));
    st_ui->filtre_recherche[0] = '\0';
    if (st_ui->search_entry != NULL)
        gtk_editable_set_text(GTK_EDITABLE(st_ui->search_entry), "");
    if (st_ui->prof_pwd_ancien)
        gtk_editable_set_text(GTK_EDITABLE(st_ui->prof_pwd_ancien), "");
    if (st_ui->prof_pwd_nouveau)
        gtk_editable_set_text(GTK_EDITABLE(st_ui->prof_pwd_nouveau), "");
    if (st_ui->prof_pwd_confirm)
        gtk_editable_set_text(GTK_EDITABLE(st_ui->prof_pwd_confirm), "");
    if (st_ui->prof_pwd_msg)
        gtk_widget_set_visible(st_ui->prof_pwd_msg, FALSE);
}

void espace_etudiant_liberer(AppUI *app_ui) {
    if (app_ui == NULL || app_ui->espace_etudiant == NULL) return;
    stu_arreter_timer_compte_rebours(app_ui->espace_etudiant);
    g_free(app_ui->espace_etudiant);
    app_ui->espace_etudiant = NULL;
}
