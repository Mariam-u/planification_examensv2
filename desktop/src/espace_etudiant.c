/* espace_etudiant.c — Espace Étudiant moderne en 3 colonnes (GTK4 + SQLite3).
 * Architecture en lecture seule, isolée par CNE / id_etudiant / filière / niveau. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include "espace_etudiant.h"
#include "interface.h"
#include "etudiant.h"
#include "examen.h"

#define STU_NAV_COUNT 6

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
} StuExamItem;

typedef struct StuModuleItem {
    int  id;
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
} StuModuleItem;

struct EspaceEtudiantUI {
    AppUI       *app_ui;
    Utilisateur  user;
    Etudiant     etudiant;
    char         filiere_nom_complet[100];

    GtkWidget   *pile_pages;
    GtkWidget   *nav_btns[STU_NAV_COUNT];
    GtkWidget   *notif_badge_lbl;

    /* Carte profil sidebar */
    GtkWidget   *sb_avatar_lbl;
    GtkWidget   *sb_nom_lbl;
    GtkWidget   *sb_cne_lbl;
    GtkWidget   *sb_fil_lbl;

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
    char         semaine_lundi[MAX_DATE];  /* YYYY-MM-DD du lundi affiché */
    char         date_selectionnee[MAX_DATE];
    int          cal_annee;
    int          cal_mois;                 /* 1..12 */
    char         filtre_recherche[128];

    /* Pages secondaires */
    GtkWidget   *page_emploi_box;
    GtkWidget   *page_examens_list;
    GtkWidget   *page_examens_count;
    GtkWidget   *page_salles_box;
    GtkWidget   *page_modules_flow;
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
/*  Utilitaires chaînes et dates C99                                  */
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
    int dow = (t.tm_wday + 6) % 7; /* 0 = Lundi .. 6 = Dimanche */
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
        "Janvier", "Fevrier", "Mars", "Avril", "Mai", "Juin",
        "Juillet", "Aout", "Septembre", "Octobre", "Novembre", "Decembre"
    };
    if (m < 1 || m > 12) return "";
    return MOIS[m - 1];
}

static const char *NOM_MOIS_COURT_FR(int m) {
    static const char *MOIS[12] = {
        "janv.", "fev.", "mars", "avr.", "mai", "juin",
        "juil.", "aout", "sept.", "oct.", "nov.", "dec."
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

/* Charge uniquement les examens liés au CNE/id_etudiant ou à sa (filière, niveau). */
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
        "WHERE EXISTS (SELECT 1 FROM inscriptions i WHERE i.id_module = m.id AND i.id_etudiant = ?) "
        "   OR (m.filiere = ? AND m.niveau = ?) "
        "ORDER BY ex.date_exam ASC, ex.heure_debut ASC, m.nom ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_int (st, 1, st_ui->etudiant.id);
    sqlite3_bind_int (st, 2, st_ui->etudiant.id);
    sqlite3_bind_text(st, 3, st_ui->etudiant.filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 4, st_ui->etudiant.niveau);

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

        /* Charger les surveillants de cet examen */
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
            stu_copier(it->noms_surveillants, "A confirmer", sizeof(it->noms_surveillants));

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
        "  COALESCE((SELECT ex.date_exam   FROM examens ex WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), ''), "
        "  COALESCE((SELECT ex.heure_debut FROM examens ex WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), ''), "
        "  COALESCE((SELECT s.nom FROM examens ex JOIN salles s ON s.id = ex.id_salle WHERE ex.id_module = m.id ORDER BY ex.date_exam ASC LIMIT 1), '') "
        "FROM modules m "
        "WHERE EXISTS (SELECT 1 FROM inscriptions i WHERE i.id_module = m.id AND i.id_etudiant = ?) "
        "   OR (m.filiere = ? AND m.niveau = ?) "
        "ORDER BY est_ins DESC, m.semestre ASC, m.nom ASC;";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_int (st, 1, st_ui->etudiant.id);
    sqlite3_bind_int (st, 2, st_ui->etudiant.id);
    sqlite3_bind_text(st, 3, st_ui->etudiant.filiere, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (st, 4, st_ui->etudiant.niveau);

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
        stu_copier(m->date_exam,   (const char *)sqlite3_column_text(st, 8), MAX_DATE);
        stu_copier(m->heure_debut, (const char *)sqlite3_column_text(st, 9), MAX_HEURE);
        stu_copier(m->nom_salle,   (const char *)sqlite3_column_text(st, 10), MAX_SALLE);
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
/*  Callbacks Dashboard, Calendrier & Détails                         */
/* ------------------------------------------------------------------ */

static void stu_rafraichir_tout(EspaceEtudiantUI *st_ui);

static void afficher_detail_examen_dialog(EspaceEtudiantUI *st_ui, const StuExamItem *ex) {
    if (st_ui == NULL || ex == NULL || st_ui->app_ui == NULL) return;
    char titre[160];
    snprintf(titre, sizeof(titre), "%s (%s • Niveau %d)",
             ex->nom_module, ex->filiere, ex->niveau);
    char detail[512];
    snprintf(detail, sizeof(detail),
             "Date : %s\n"
             "Horaire : %s - %s (%d min)\n"
             "Salle : %s (%d places)\n"
             "Surveillant(s) : %s\n"
             "Statut : %s",
             ex->date_exam, ex->heure_debut, ex->heure_fin, ex->duree,
             ex->nom_salle, ex->capacite_salle,
             ex->noms_surveillants,
             ex->est_inscrit ? "Inscrit (convocation confirmee)" : "Module de votre promotion");

    GtkAlertDialog *dlg = gtk_alert_dialog_new("%s", titre);
    gtk_alert_dialog_set_detail(dlg, detail);
    gtk_alert_dialog_show(dlg, GTK_WINDOW(st_ui->app_ui->fenetre));
    g_object_unref(dlg);
}

typedef struct StuExamCardCtx {
    EspaceEtudiantUI *st_ui;
    StuExamItem       item;
} StuExamCardCtx;

static void on_stu_exam_card_clicked(GtkButton *b, gpointer data) {
    (void)b;
    StuExamCardCtx *ctx = (StuExamCardCtx *)data;
    afficher_detail_examen_dialog(ctx->st_ui, &ctx->item);
}

static void on_stu_module_card_clicked(GtkButton *b, gpointer data) {
    (void)b;
    EspaceEtudiantUI *st_ui = (EspaceEtudiantUI *)data;
    stu_aller_page(st_ui, STU_PAGE_MODULES);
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

    /* Libellé plage de la semaine : ex "12 - 18 Janvier 2027" */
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

    /* Angle vide en haut à gauche */
    GtkWidget *corner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(corner, 56, 46);
    gtk_grid_attach(GTK_GRID(grid), corner, 0, 0, 1, 1);

    /* 7 jours de la semaine (Lundi .. Dimanche) */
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

    /* Résolution 30 min de 08:00 à 18:00 -> 20 demi-heures (lignes 1..20) */
    const int START_MIN = 8 * 60;
    const int NB_SLOTS  = 20;

    /* Axe des heures à gauche (une étiquette par heure pleine : 08:00 .. 17:00) */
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

    /* Tableau d'occupation des créneaux (7 jours x 20 slots) */
    int occupe[7][20];
    memset(occupe, 0, sizeof(occupe));

    static const char *PASTEL_CLS[4] = {
        "stu-pastel-sage", "stu-pastel-soft", "stu-pastel-lav", "stu-pastel-peach"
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

        /* Éviter superposition si deux examens rares tombaient sur le même slot */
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
        char code_s[48];
        snprintf(code_s, sizeof(code_s), "%s • N%d", exams[k].filiere, exams[k].niveau);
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

    /* Remplir les créneaux libres par des cellules de fond très douces (par blocs d'1h) */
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
        GtkWidget *vide = gtk_label_new("Aucun module affecte a votre profil.");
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
    int offset = date_jour_semaine_index(premier); /* 0..6 */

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
        if (a_exam)      gtk_widget_add_css_class(btn, "has-exam");
        if (est_sel)     gtk_widget_add_css_class(btn, "selected");

        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        char ds[8];
        snprintf(ds, sizeof(ds), "%d", cd);
        GtkWidget *lbl = gtk_label_new(ds);
        gtk_widget_add_css_class(lbl, "num-tabular");
        gtk_box_append(GTK_BOX(box), lbl);

        if (a_exam) {
            GtkWidget *dot = gtk_label_new("•");
            gtk_widget_add_css_class(dot, est_sel ? "stu-cal-dot-sel" : "stu-cal-dot");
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

    static const char *BAR_CLS[4] = {
        "stu-tl-bar-1", "stu-tl-bar-2", "stu-tl-bar-3", "stu-tl-bar-4"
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
        gtk_widget_add_css_class(btn, "stu-tl-card");

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *heure = gtk_label_new(exams[k].heure_debut);
        gtk_widget_add_css_class(heure, "stu-tl-time");
        gtk_widget_add_css_class(heure, "num-tabular");
        gtk_widget_set_valign(heure, GTK_ALIGN_CENTER);

        GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_add_css_class(bar, "stu-tl-bar");
        gtk_widget_add_css_class(bar, BAR_CLS[affiches % 4]);

        GtkWidget *info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_hexpand(info, TRUE);

        char meta_s[128];
        snprintf(meta_s, sizeof(meta_s), "%s • %s (%s-%s)",
                 exams[k].nom_salle, exams[k].filiere,
                 exams[k].heure_debut, exams[k].heure_fin);
        GtkWidget *l_meta = gtk_label_new(meta_s);
        gtk_widget_add_css_class(l_meta, "stu-tl-meta");
        gtk_widget_add_css_class(l_meta, "num-tabular");
        gtk_label_set_ellipsize(GTK_LABEL(l_meta), PANGO_ELLIPSIZE_END);
        gtk_widget_set_halign(l_meta, GTK_ALIGN_START);

        GtkWidget *l_tit = gtk_label_new(exams[k].nom_module);
        gtk_widget_add_css_class(l_tit, "stu-tl-title");
        gtk_label_set_ellipsize(GTK_LABEL(l_tit), PANGO_ELLIPSIZE_END);
        gtk_widget_set_halign(l_tit, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(info), l_meta);
        gtk_box_append(GTK_BOX(info), l_tit);

        gtk_box_append(GTK_BOX(row), heure);
        gtk_box_append(GTK_BOX(row), bar);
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
        GtkWidget *vide = gtk_label_new("Aucun examen trouve pour ces criteres.");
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
        gtk_box_append(GTK_BOX(c), gtk_label_new("Aucun examen programme pour votre promotion pour le moment."));
        gtk_box_append(GTK_BOX(st_ui->page_emploi_box), c);
        return;
    }

    char dern_date[MAX_DATE] = "";
    GtkWidget *groupe_box = NULL;

    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        if (strcmp(dern_date, exams[k].date_exam) != 0) {
            stu_copier(dern_date, exams[k].date_exam, MAX_DATE);
            int y = 2027, m = 1, d = 1;
            parse_iso_date(dern_date, &y, &m, &d);
            int dow = date_jour_semaine_index(dern_date);

            groupe_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
            gtk_widget_add_css_class(groupe_box, "card");

            char hd[64];
            snprintf(hd, sizeof(hd), "%s %02d %s %04d",
                     NOM_JOUR_FR(dow), d, NOM_MOIS_FR(m), y);
            GtkWidget *lh = gtk_label_new(hd);
            gtk_widget_add_css_class(lh, "section-title");
            gtk_widget_add_css_class(lh, "num-tabular");
            gtk_widget_set_halign(lh, GTK_ALIGN_START);
            gtk_box_append(GTK_BOX(groupe_box), lh);
            gtk_box_append(GTK_BOX(st_ui->page_emploi_box), groupe_box);
        }

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
        gtk_widget_add_css_class(row, "stu-emploi-row");

        char hor[24];
        snprintf(hor, sizeof(hor), "%s - %s", exams[k].heure_debut, exams[k].heure_fin);
        GtkWidget *badge = gtk_label_new(hor);
        gtk_widget_add_css_class(badge, "stu-badge-time");
        gtk_widget_add_css_class(badge, "num-tabular");
        gtk_widget_set_valign(badge, GTK_ALIGN_CENTER);

        GtkWidget *det = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_hexpand(det, TRUE);
        GtkWidget *lm = gtk_label_new(exams[k].nom_module);
        gtk_widget_add_css_class(lm, "stu-mod-title");
        gtk_widget_set_halign(lm, GTK_ALIGN_START);

        char info_s[384];
        snprintf(info_s, sizeof(info_s), "Salle : %s (%d places)  |  Duree : %d min  |  Surveillant(s) : %s",
                 exams[k].nom_salle, exams[k].capacite_salle,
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
    static const int W[6] = { 0, 110, 90, 90, 80, 120 };

    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        char dur_s[24];
        snprintf(dur_s, sizeof(dur_s), "%d min", exams[k].duree);

        const char *vals[6] = {
            exams[k].nom_module, exams[k].date_exam,
            exams[k].heure_debut, exams[k].heure_fin,
            dur_s, exams[k].nom_salle
        };
        for (int c = 0; c < 6; c++) {
            GtkWidget *lbl = gtk_label_new(vals[c]);
            gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
            gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
            if (W[c] > 0) gtk_widget_set_size_request(lbl, W[c], -1);
            else          gtk_widget_set_hexpand(lbl, TRUE);
            if (c >= 1 && c <= 4) gtk_widget_add_css_class(lbl, "num-tabular");
            if (c == 0) gtk_widget_add_css_class(lbl, "stu-mod-title");
            gtk_box_append(GTK_BOX(row), lbl);
        }

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        gtk_list_box_append(GTK_LIST_BOX(st_ui->page_examens_list), lb_row);
        affiches++;
    }

    char cnt[64];
    snprintf(cnt, sizeof(cnt), "%d examen(s) programme(s) pour %s Niveau %d",
             affiches, st_ui->etudiant.filiere, st_ui->etudiant.niveau);
    gtk_label_set_text(GTK_LABEL(st_ui->page_examens_count), cnt);
}

static void remplir_page_salles(EspaceEtudiantUI *st_ui,
                                const StuExamItem *exams, int nb_exams) {
    stu_vider_box(st_ui->page_salles_box);
    if (nb_exams == 0) {
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
        gtk_widget_add_css_class(c, "card");
        gtk_box_append(GTK_BOX(c), gtk_label_new("Aucune salle affectee pour le moment."));
        gtk_box_append(GTK_BOX(st_ui->page_salles_box), c);
        return;
    }

    for (int k = 0; k < nb_exams; k++) {
        if (!examen_correspond_filtre(&exams[k], st_ui->filtre_recherche)) continue;

        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
        gtk_widget_add_css_class(card, "card");

        GtkWidget *s_badge = gtk_label_new(exams[k].nom_salle);
        gtk_widget_add_css_class(s_badge, "stu-badge-room");
        gtk_widget_add_css_class(s_badge, "num-tabular");
        gtk_widget_set_valign(s_badge, GTK_ALIGN_CENTER);

        GtkWidget *det = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        gtk_widget_set_hexpand(det, TRUE);
        GtkWidget *lm = gtk_label_new(exams[k].nom_module);
        gtk_widget_add_css_class(lm, "stu-mod-title");
        gtk_widget_set_halign(lm, GTK_ALIGN_START);

        char inf[180];
        snprintf(inf, sizeof(inf),
                 "Date : %s (%s - %s)  •  Capacite : %d places  •  Etat : %s",
                 exams[k].date_exam, exams[k].heure_debut, exams[k].heure_fin,
                 exams[k].capacite_salle,
                 exams[k].salle_dispo ? "Salle confirmee" : "A verifier");
        GtkWidget *li = gtk_label_new(inf);
        gtk_widget_add_css_class(li, "muted");
        gtk_widget_add_css_class(li, "num-tabular");
        gtk_widget_set_halign(li, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(det), lm);
        gtk_box_append(GTK_BOX(det), li);
        gtk_box_append(GTK_BOX(card), s_badge);
        gtk_box_append(GTK_BOX(card), det);
        gtk_box_append(GTK_BOX(st_ui->page_salles_box), card);
    }
}

static void remplir_page_modules(EspaceEtudiantUI *st_ui,
                                 const StuModuleItem *mods, int nb_mods) {
    stu_vider_flowbox(st_ui->page_modules_flow);

    if (nb_mods == 0) {
        GtkWidget *vide = gtk_label_new("Aucun module enregistre pour votre filiere et niveau.");
        gtk_widget_add_css_class(vide, "muted");
        gtk_flow_box_append(GTK_FLOW_BOX(st_ui->page_modules_flow), vide);
        return;
    }

    for (int i = 0; i < nb_mods; i++) {
        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_widget_add_css_class(card, "card");
        gtk_widget_set_size_request(card, 320, -1);

        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char sem_s[48];
        snprintf(sem_s, sizeof(sem_s), "%s • S%d", mods[i].filiere, mods[i].semestre);
        GtkWidget *pill = gtk_label_new(sem_s);
        gtk_widget_add_css_class(pill, "badge-status");
        gtk_widget_add_css_class(pill, "num-tabular");

        GtkWidget *stat = gtk_label_new(mods[i].est_inscrit ? "Inscrit" : "Promotion");
        gtk_widget_add_css_class(stat, "stu-pill-soft");
        gtk_widget_set_hexpand(stat, TRUE);
        gtk_widget_set_halign(stat, GTK_ALIGN_END);

        gtk_box_append(GTK_BOX(top), pill);
        gtk_box_append(GTK_BOX(top), stat);

        GtkWidget *tit = gtk_label_new(mods[i].nom);
        gtk_widget_add_css_class(tit, "section-title");
        gtk_label_set_wrap(GTK_LABEL(tit), TRUE);
        gtk_widget_set_halign(tit, GTK_ALIGN_START);

        char det_s[160];
        if (mods[i].date_exam[0]) {
            snprintf(det_s, sizeof(det_s),
                     "Niveau %d • Duree : %d min • %d inscrits\nExamen : %s a %s (%s)",
                     mods[i].niveau, mods[i].duree, mods[i].nb_inscrits,
                     mods[i].date_exam, mods[i].heure_debut, mods[i].nom_salle);
        } else {
            snprintf(det_s, sizeof(det_s),
                     "Niveau %d • Duree : %d min • %d inscrits\nExamen : En attente de planification",
                     mods[i].niveau, mods[i].duree, mods[i].nb_inscrits);
        }
        GtkWidget *det = gtk_label_new(det_s);
        gtk_widget_add_css_class(det, "muted");
        gtk_widget_add_css_class(det, "num-tabular");
        gtk_label_set_wrap(GTK_LABEL(det), TRUE);
        gtk_widget_set_halign(det, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(card), top);
        gtk_box_append(GTK_BOX(card), tit);
        gtk_box_append(GTK_BOX(card), det);
        gtk_flow_box_append(GTK_FLOW_BOX(st_ui->page_modules_flow), card);
    }
}

static void remplir_page_notifications(EspaceEtudiantUI *st_ui,
                                       const StuExamItem *exams, int nb_exams,
                                       const StuModuleItem *mods, int nb_mods) {
    stu_vider_box(st_ui->page_notifs_box);
    int nb_notifs = 0;

    if (nb_exams > 0) {
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_widget_add_css_class(c, "card");
        gtk_widget_add_css_class(c, "stu-notif-card");
        GtkWidget *t = gtk_label_new("Prochain examen programme");
        gtk_widget_add_css_class(t, "section-title");
        gtk_widget_set_halign(t, GTK_ALIGN_START);

        char msg[256];
        snprintf(msg, sizeof(msg),
                 "Votre prochain examen (%s) aura lieu le %s de %s a %s en %s.",
                 exams[0].nom_module, exams[0].date_exam,
                 exams[0].heure_debut, exams[0].heure_fin, exams[0].nom_salle);
        GtkWidget *m = gtk_label_new(msg);
        gtk_widget_add_css_class(m, "muted");
        gtk_widget_add_css_class(m, "num-tabular");
        gtk_label_set_wrap(GTK_LABEL(m), TRUE);
        gtk_widget_set_halign(m, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(c), t);
        gtk_box_append(GTK_BOX(c), m);
        gtk_box_append(GTK_BOX(st_ui->page_notifs_box), c);
        nb_notifs++;
    }

    for (int k = 0; k < nb_exams; k++) {
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        gtk_widget_add_css_class(c, "card");
        char tit[160];
        snprintf(tit, sizeof(tit), "Convocation confirmee — %s", exams[k].nom_module);
        GtkWidget *t = gtk_label_new(tit);
        gtk_widget_add_css_class(t, "stu-mod-title");
        gtk_widget_set_halign(t, GTK_ALIGN_START);

        char msg[384];
        snprintf(msg, sizeof(msg),
                 "Affectation : %s | Creneau : %s (%s - %s) | Surveillants : %s",
                 exams[k].nom_salle, exams[k].date_exam,
                 exams[k].heure_debut, exams[k].heure_fin,
                 exams[k].noms_surveillants);
        GtkWidget *m = gtk_label_new(msg);
        gtk_widget_add_css_class(m, "muted");
        gtk_widget_add_css_class(m, "num-tabular");
        gtk_label_set_wrap(GTK_LABEL(m), TRUE);
        gtk_widget_set_halign(m, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(c), t);
        gtk_box_append(GTK_BOX(c), m);
        gtk_box_append(GTK_BOX(st_ui->page_notifs_box), c);
        nb_notifs++;
    }

    for (int i = 0; i < nb_mods; i++) {
        if (mods[i].date_exam[0] != '\0') continue;
        GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        gtk_widget_add_css_class(c, "card");
        char tit[160];
        snprintf(tit, sizeof(tit), "Planification en attente — %s", mods[i].nom);
        GtkWidget *t = gtk_label_new(tit);
        gtk_widget_add_css_class(t, "stu-mod-title");
        gtk_widget_set_halign(t, GTK_ALIGN_START);

        GtkWidget *m = gtk_label_new(
            "La date et la salle de cet examen seront publiees des validation par l'administration.");
        gtk_widget_add_css_class(m, "muted");
        gtk_label_set_wrap(GTK_LABEL(m), TRUE);
        gtk_widget_set_halign(m, GTK_ALIGN_START);

        gtk_box_append(GTK_BOX(c), t);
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

    /* Mettre à jour les cartes Profil (Sidebar + Page Profil) */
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

    gtk_label_set_text(GTK_LABEL(st_ui->prof_avatar_lbl), init);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_nom_lbl),    nom_complet);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_cne_lbl),    st_ui->etudiant.cne);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_fil_lbl),    st_ui->filiere_nom_complet);
    char niv_s[32];
    snprintf(niv_s, sizeof(niv_s), "Cycle Ingenieur — Niveau %d", st_ui->etudiant.niveau);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_niv_lbl), niv_s);

    char sm[16], se[16];
    snprintf(sm, sizeof(sm), "%d", nb_mods);
    snprintf(se, sizeof(se), "%d", nb_exams);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_stats_mod_lbl), sm);
    gtk_label_set_text(GTK_LABEL(st_ui->prof_stats_ex_lbl),  se);

    /* Rafraîchir toutes les vues */
    remplir_grille_hebdomadaire(st_ui, exams, nb_exams);
    remplir_modules_dashboard(st_ui, mods, nb_mods);
    remplir_mini_calendrier(st_ui, exams, nb_exams);
    remplir_timeline_prochains_examens(st_ui, exams, nb_exams);

    remplir_page_emploi(st_ui, exams, nb_exams);
    remplir_page_examens(st_ui, exams, nb_exams);
    remplir_page_salles(st_ui, exams, nb_exams);
    remplir_page_modules(st_ui, mods, nb_mods);
    remplir_page_notifications(st_ui, exams, nb_exams, mods, nb_mods);
}

/* ------------------------------------------------------------------ */
/*  Construction des pages de l'Espace Étudiant                       */
/* ------------------------------------------------------------------ */

static GtkWidget *creer_page_stu_dashboard(EspaceEtudiantUI *st_ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(root, TRUE);
    gtk_widget_set_vexpand(root, TRUE);

    /* === COLONNE CENTRALE : Grille hebdomadaire + Mes Modules & Programme === */
    GtkWidget *centre_scroll = gtk_scrolled_window_new();
    gtk_widget_set_hexpand(centre_scroll, TRUE);
    gtk_widget_set_vexpand(centre_scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(centre_scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *centre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(centre, "stu-centre-canvas");
    gtk_widget_set_margin_top(centre, 22);
    gtk_widget_set_margin_bottom(centre, 22);
    gtk_widget_set_margin_start(centre, 24);
    gtk_widget_set_margin_end(centre, 24);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(centre_scroll), centre);

    /* Titre principal */
    GtkWidget *titre = gtk_label_new("Calendrier des Examens — Semestre en cours");
    gtk_widget_add_css_class(titre, "stu-main-title");
    gtk_widget_set_halign(titre, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(centre), titre);

    /* Barre de navigation par semaine + Sélecteur Semaine */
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

    /* Carte grille hebdomadaire */
    GtkWidget *grille_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(grille_card, "stu-grid-container");
    st_ui->dash_grille_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(grille_card), st_ui->dash_grille_box);
    gtk_box_append(GTK_BOX(centre), grille_card);

    /* Section inférieure : Mes Modules & Programme */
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

    /* === COLONNE DROITE : Recherche + Mini-calendrier + Prochains Examens === */
    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(droite, "stu-right-panel");
    gtk_widget_set_size_request(droite, 320, -1);

    /* Barre de recherche arrondie */
    st_ui->search_entry = gtk_search_entry_new();
    gtk_widget_add_css_class(st_ui->search_entry, "stu-search-entry");
    gtk_entry_set_placeholder_text(GTK_ENTRY(st_ui->search_entry),
                                   "Rechercher un examen, module, salle...");
    g_signal_connect(st_ui->search_entry, "changed", G_CALLBACK(on_stu_search_changed), st_ui);
    gtk_box_append(GTK_BOX(droite), st_ui->search_entry);

    /* Mini-calendrier mensuel */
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

    /* Section Prochains Examens (chronologie verticale) */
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
    gtk_widget_set_vexpand(card, TRUE);

    static const char *COLS[6] = { "Module", "Date", "Debut", "Fin", "Duree", "Salle" };
    static const int W[6]      = { 0, 110, 90, 90, 80, 120 };
    GtkWidget *hd = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(hd, "table-header");
    for (int c = 0; c < 6; c++) {
        GtkWidget *lbl = gtk_label_new(COLS[c]);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        if (W[c] > 0) gtk_widget_set_size_request(lbl, W[c], -1);
        else          gtk_widget_set_hexpand(lbl, TRUE);
        gtk_box_append(GTK_BOX(hd), lbl);
    }

    st_ui->page_examens_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(st_ui->page_examens_list), GTK_SELECTION_NONE);
    gtk_widget_add_css_class(st_ui->page_examens_list, "table-box");

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), st_ui->page_examens_list);

    gtk_box_append(GTK_BOX(card), hd);
    gtk_box_append(GTK_BOX(card), sc);
    gtk_box_append(GTK_BOX(wrap), card);
    return wrap;
}

static GtkWidget *creer_page_stu_modules(EspaceEtudiantUI *st_ui) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(wrap, "stu-centre-canvas");
    gtk_widget_set_margin_top(wrap, 24);
    gtk_widget_set_margin_bottom(wrap, 24);
    gtk_widget_set_margin_start(wrap, 28);
    gtk_widget_set_margin_end(wrap, 28);

    GtkWidget *t = gtk_label_new("Mes Modules");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    GtkWidget *st = gtk_label_new("Modules de votre filiere, niveau et inscriptions validees");
    gtk_widget_add_css_class(st, "muted");
    gtk_widget_set_halign(st, GTK_ALIGN_START);

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc, TRUE);
    st_ui->page_modules_flow = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(st_ui->page_modules_flow), GTK_SELECTION_NONE);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(st_ui->page_modules_flow), 14);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(st_ui->page_modules_flow), 14);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), st_ui->page_modules_flow);

    gtk_box_append(GTK_BOX(wrap), t);
    gtk_box_append(GTK_BOX(wrap), st);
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

    GtkWidget *t = gtk_label_new("Mon Profil Etudiant");
    gtk_widget_add_css_class(t, "stu-main-title");
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(wrap), t);

    GtkWidget *cols = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);

    /* Carte identité en lecture seule */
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
    GtkWidget *kml = gtk_label_new("MODULES AFFECTES");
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
    GtkWidget *kel = gtk_label_new("EXAMENS PROGRAMMES");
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
        "Espace en lecture seule : contactez la scolarite ENSAH pour toute correction administrative.");
    gtk_widget_add_css_class(ro_note, "muted");
    gtk_label_set_wrap(GTK_LABEL(ro_note), TRUE);
    gtk_widget_set_halign(ro_note, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(id_card), ro_note);

    /* Carte sécurité (changement de mot de passe étudiant) */
    GtkWidget *pwd_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(pwd_card, "card");
    gtk_widget_set_size_request(pwd_card, 360, -1);

    GtkWidget *pt = gtk_label_new("Securite du compte");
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

    /* === COLONNE GAUCHE : Barre de navigation (#FFFFFF) === */
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(sidebar, "stu-sidebar");
    gtk_widget_set_size_request(sidebar, 240, -1);

    /* En-tête Logo + Titre ENSAH • PlanifExamens */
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

    /* Carte profil en bas de la barre latérale */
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
    g_signal_connect(b_prof, "clicked", G_CALLBACK(on_stu_voir_profil), st_ui);

    GtkWidget *b_out = gtk_button_new_with_label("Deconnexion");
    gtk_widget_add_css_class(b_out, "btn-logout");
    g_signal_connect(b_out, "clicked", on_logout_cb, app_ui);

    gtk_box_append(GTK_BOX(p_card), p_top);
    gtk_box_append(GTK_BOX(p_card), b_prof);
    gtk_box_append(GTK_BOX(p_card), b_out);
    gtk_box_append(GTK_BOX(sidebar), p_card);

    /* === PILE DES PAGES DE L'ESPACE ÉTUDIANT === */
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
                            "Planning detaille classe par journee et horaire",
                            &st_ui->page_emploi_box),
                        STU_PAGE_KEYS[STU_PAGE_EMPLOI]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_examens(st_ui),
                        STU_PAGE_KEYS[STU_PAGE_EXAMENS]);
    gtk_stack_add_named(GTK_STACK(st_ui->pile_pages),
                        creer_page_stu_scrollable_box(
                            "Mes Salles",
                            "Salles et capacites affectees a chacun de vos examens",
                            &st_ui->page_salles_box),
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

    gtk_box_append(GTK_BOX(racine), sidebar);
    gtk_box_append(GTK_BOX(racine), st_ui->pile_pages);
    stu_aller_page(st_ui, STU_PAGE_DASHBOARD);

    return racine;
}

void espace_etudiant_charger_session(AppUI *app_ui, const Utilisateur *user) {
    if (app_ui == NULL || app_ui->espace_etudiant == NULL || user == NULL) return;
    EspaceEtudiantUI *st_ui = app_ui->espace_etudiant;
    st_ui->user = *user;
    memset(&st_ui->etudiant, 0, sizeof(st_ui->etudiant));

    if (!etudiant_trouver_par_id(app_ui->db, user->id_etudiant, &st_ui->etudiant)) {
        etudiant_trouver_par_cne(app_ui->db, user->username, &st_ui->etudiant);
    }
    charger_nom_filiere(app_ui->db, st_ui->etudiant.filiere,
                        st_ui->filiere_nom_complet, sizeof(st_ui->filiere_nom_complet));

    /* Positionner par défaut sur la semaine du premier examen de l'étudiant */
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
    memset(&st_ui->user,     0, sizeof(st_ui->user));
    memset(&st_ui->etudiant, 0, sizeof(st_ui->etudiant));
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
    g_free(app_ui->espace_etudiant);
    app_ui->espace_etudiant = NULL;
}
