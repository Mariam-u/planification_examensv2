/* interface.c — Application Desktop GTK4 (Modern Dashboard UI)
 * Palette ENSAH Officielle (Bleu Marine, Bleu Roi, Azur & Glacier) :
 * #F4F7FB, #FFFFFF, #CBD5E1, #1B4F9C, #0B2545, #0284C7, #DBEAFE, #0F172A, #475569.
 * Connectée en temps réel à SQLite et à tous les modules métier. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "interface.h"
#include "espace_etudiant.h"
#include "espace_surveillant.h"
#include "database.h"
#include "filiere.h"
#include "etudiant.h"
#include "module.h"
#include "salle.h"
#include "surveillant.h"
#include "examen.h"

/* ------------------------------------------------------------------ */
/*  Métadonnées de navigation                                         */
/* ------------------------------------------------------------------ */

typedef struct InfoPage {
    const char *cle;
    const char *label;
    const char *icone;
    const char *titre;
    const char *sous_titre;
} InfoPage;

static const InfoPage PAGES[8] = {
    { "dashboard",     "Tableau de bord",   "view-grid-symbolic",
      "Tableau de bord", "Indicateurs en temps reel et repartition des examens" },
    { "filieres",      "Filieres ENSAH",    "applications-science-symbolic",
      "Filieres du cycle ingenieur ENSAH", "7 filieres, effectifs dedies et affectation des etudiants" },
    { "etudiants",     "Etudiants",         "system-users-symbolic",
      "Gestion des etudiants", "Ajout, modification, recherche CNE/nom, tri et filieres" },
    { "modules",       "Modules",           "accessories-dictionary-symbolic",
      "Gestion des modules", "Referentiel pedagogique, niveaux et gestion des inscrits" },
    { "salles",        "Salles",            "go-home-symbolic",
      "Gestion des salles", "Capacites, disponibilites et examens affectes" },
    { "surveillants",  "Surveillants",      "avatar-default-symbolic",
      "Gestion des surveillants", "Equipe de surveillance et charge de surveillances" },
    { "planification", "Planification",     "x-office-calendar-symbolic",
      "Planification des examens", "Programmation avec detection automatique des conflits" },
    { "generation",    "Planning & Export", "document-print-symbolic",
      "Generation, impression & export", "Planning consolide, impression et export CSV / PDF" }
};

/* ------------------------------------------------------------------ */
/*  Thème CSS Modern Dashboard UI                                     */
/* ------------------------------------------------------------------ */

static const char *CSS_DASHBOARD =
    "* { font-family: 'Inter', 'DM Sans', 'Segoe UI', 'Roboto', 'Cantarell', sans-serif; }"
    "window { background-color: #F4F7FB; color: #0F172A; }"
    ".num-tabular, .stat-value, .edt-pill, .edt-meta, entry, spinbutton, calendar {"
    "  font-variant-numeric: tabular-nums;"
    "}"
    "entry, passwordentry, spinbutton, dropdown > button {"
    "  background-color: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;"
    "  border-radius: 10px; padding: 6px 10px;"
    "}"
    "entry:focus, passwordentry:focus-within, spinbutton:focus-within {"
    "  border-color: #1B4F9C; box-shadow: 0 0 0 2px rgba(27, 79, 156, 0.20);"
    "}"
    "calendar { background: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1; border-radius: 12px; padding: 6px; }"
    "calendar:selected { background-color: #1B4F9C; color: #FFFFFF; border-radius: 8px; }"
    ".sidebar { background-color: #FFFFFF; padding: 20px 14px; border-right: 1px solid #CBD5E1; }"
    ".brand-title { color: #0B2545; font-size: 17px; font-weight: 700; }"
    ".brand-sub { color: #1B4F9C; font-size: 11px; font-weight: 700; letter-spacing: 0.7px; }"
    ".nav-btn { background: transparent; color: #475569; border: none; border-left: 3px solid transparent;"
    "           border-radius: 0 10px 10px 0; padding: 10px 14px; font-size: 13.5px; font-weight: 500;"
    "           transition: all 180ms ease; }"
    ".nav-btn:hover { background-color: #F4F7FB; color: #0B2545; }"
    ".nav-btn.active { background-color: #DBEAFE; color: #0B2545; font-weight: 700;"
    "                  border-left: 3px solid #1B4F9C; }"
    ".topbar { background-color: #FFFFFF; padding: 16px 26px; border-bottom: 1px solid #CBD5E1; }"
    ".page-title { font-size: 20px; font-weight: 700; color: #0B2545; }"
    ".page-subtitle { font-size: 12.5px; color: #475569; }"
    ".badge-status { background-color: #DBEAFE; color: #0B2545; border: 1px solid #BFDBFE;"
    "                border-radius: 999px; padding: 5px 12px; font-size: 12px; font-weight: 600; }"
    ".card { background-color: #FFFFFF; border-radius: 14px; padding: 16px 18px;"
    "        border: 1px solid #CBD5E1; box-shadow: 0 2px 10px rgba(11, 37, 69, 0.05); }"
    ".stat-card { border-top: 3px solid #1B4F9C; }"
    ".stat-label { color: #475569; font-size: 11.5px; font-weight: 700; letter-spacing: 0.3px; }"
    ".stat-value { color: #0B2545; font-size: 26px; font-weight: 700; }"
    ".section-title { font-size: 15px; font-weight: 700; color: #0B2545; }"
    ".field-label { font-size: 12px; font-weight: 600; color: #0F172A; }"
    ".muted { color: #475569; font-size: 12.5px; }"
    ".table-header { background-color: #F4F7FB; color: #0B2545; border: 1px solid #CBD5E1;"
    "                border-bottom: none; border-radius: 10px 10px 0 0;"
    "                padding: 10px 12px; font-size: 12px; font-weight: 700; }"
    ".table-box { border: 1px solid #CBD5E1; border-radius: 0 0 10px 10px; background: #FFFFFF; }"
    ".table-box row { padding: 8px 12px; border-bottom: 1px solid #F1F5F9; transition: background 120ms; }"
    ".table-box row:hover { background-color: #F8FAFC; }"
    ".table-box row:selected { background-color: #DBEAFE; color: #0B2545; }"
    ".btn-primary { background: #1B4F9C; color: #FFFFFF; border: none; border-radius: 10px;"
    "               padding: 9px 15px; font-weight: 600; transition: all 150ms; }"
    ".btn-primary:hover { background: #0B2545; }"
    ".btn-secondary { background: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1; border-radius: 10px;"
    "                 padding: 9px 15px; font-weight: 600; transition: all 150ms; }"
    ".btn-secondary:hover { background: #F4F7FB; border-color: #1B4F9C; color: #0B2545; }"
    ".btn-danger { background: #DC2626; color: #FFFFFF; border: none; border-radius: 10px;"
    "              padding: 9px 15px; font-weight: 600; }"
    ".btn-danger:hover { background: #B91C1C; }"
    ".btn-success { background: #0284C7; color: #FFFFFF; border: none; border-radius: 10px;"
    "               padding: 9px 15px; font-weight: 600; }"
    ".btn-success:hover { background: #0369A1; }"
    ".msg-ok { color: #0B2545; background: #DBEAFE; border: 1px solid #1B4F9C;"
    "          border-radius: 10px; padding: 8px 10px; font-size: 12px; font-weight: 600; }"
    ".msg-err { color: #9B2C2C; background: #FEF2F2; border: 1px solid #FECACA;"
    "           border-radius: 10px; padding: 8px 10px; font-size: 12px; font-weight: 600; }"
    ".filiere-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 12px;"
    "                padding: 10px 14px; transition: all 160ms ease; }"
    ".filiere-card:hover { border-color: #1B4F9C; background: #F4F7FB; }"
    ".filiere-card.active { border-color: #1B4F9C; background: #DBEAFE;"
    "                       box-shadow: 0 3px 10px rgba(27, 79, 156, 0.16); }"
    ".filiere-code { background: #1B4F9C; color: #FFFFFF; border-radius: 6px;"
    "                padding: 2px 8px; font-size: 11px; font-weight: 700; }"
    ".filiere-count { color: #0B2545; font-size: 12px; font-weight: 700; }"
    ".edt-corner { background: #0B2545; color: #DBEAFE; border: 1px solid #0B2545; border-radius: 10px;"
    "              padding: 10px 12px; font-size: 12px; font-weight: 700; }"
    ".edt-col-head { background: #1B4F9C; color: #FFFFFF; border-radius: 10px;"
    "                padding: 10px 12px; font-size: 12.5px; font-weight: 700; }"
    ".edt-row-head { background: #0B2545; color: #FFFFFF; border: 1px solid #0B2545; border-radius: 10px;"
    "                padding: 10px 12px; font-size: 12px; font-weight: 700; }"
    ".edt-cell { background: #F8FAFC; border: 1px solid #CBD5E1; border-radius: 10px; padding: 6px; }"
    ".edt-cell-empty { background: #FFFFFF; border: 1px dashed #CBD5E1; }"
    ".edt-exam-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-left: 4px solid #1B4F9C;"
    "                 border-radius: 8px; padding: 7px 9px; transition: all 140ms ease; }"
    ".edt-exam-card:hover { background: #DBEAFE; border-color: #1B4F9C; }"
    ".edt-exam-card.selected { background: #DBEAFE; border-color: #0B2545;"
    "                          box-shadow: 0 2px 8px rgba(27, 79, 156, 0.22); }"
    ".edt-fil-GI { border-left-color: #1B4F9C; }"
    ".edt-fil-ID { border-left-color: #0B2545; }"
    ".edt-fil-TDIA { border-left-color: #0284C7; }"
    ".edt-fil-GC { border-left-color: #D97706; }"
    ".edt-fil-GEER { border-left-color: #0369A1; }"
    ".edt-fil-GEE { border-left-color: #475569; }"
    ".edt-fil-GM { border-left-color: #2563EB; }"
    ".edt-pill { background: #DBEAFE; color: #0B2545; border: 1px solid #BFDBFE; border-radius: 5px;"
    "            padding: 1px 6px; font-size: 10.5px; font-weight: 700; }"
    ".edt-mod-title { font-size: 12px; font-weight: 700; color: #0F172A; }"
    ".edt-meta { font-size: 11px; color: #475569; }"
    ".edt-fil-section { background: #FFFFFF; border: 1px solid #CBD5E1; border-top: 4px solid #1B4F9C;"
    "                   border-radius: 12px; padding: 12px 14px; }"
    /* --- Page de Connexion ENSAH (Bleu Marine, Bleu Roi & Glacier) --- */
    ".login-bg { background: linear-gradient(135deg, #F4F7FB 0%, #E0F2FE 48%, #DBEAFE 100%); }"
    ".login-deco-circle { background: rgba(27, 79, 156, 0.14); border-radius: 999px; }"
    ".login-deco-panel { background: rgba(255, 255, 255, 0.72); border: 1px solid #BFDBFE; border-radius: 28px; }"
    ".login-card { background: #FFFFFF; border-radius: 20px; padding: 34px 36px;"
    "              border: 1px solid #CBD5E1;"
    "              box-shadow: 0 18px 42px rgba(11, 37, 69, 0.10); }"
    ".login-title { font-size: 22px; font-weight: 700; color: #0B2545; }"
    ".role-pill { background: #FFFFFF; color: #475569; border: 1px solid #CBD5E1;"
    "             border-radius: 999px; padding: 9px 14px; font-weight: 600; transition: all 150ms; }"
    ".role-pill:hover { background: #F4F7FB; color: #0B2545; }"
    ".role-pill.active { background: #1B4F9C; color: #FFFFFF; border-color: #1B4F9C;"
    "                    box-shadow: 0 4px 12px rgba(27, 79, 156, 0.25); }"
    ".sidebar-user { background: #F4F7FB; border: 1px solid #CBD5E1; border-radius: 12px; padding: 10px 12px; }"
    ".sidebar-user-name { color: #0F172A; font-size: 12.5px; font-weight: 700; }"
    ".sidebar-user-role { color: #1B4F9C; font-size: 11px; font-weight: 700; }"
    ".btn-logout { background: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1; border-radius: 10px;"
    "              padding: 8px 12px; font-size: 12.5px; font-weight: 600; transition: all 150ms; }"
    ".btn-logout:hover { background: #F4F7FB; border-color: #1B4F9C; color: #0B2545; }"
    /* --- Espace Étudiant & Surveillant (3 colonnes) --- */
    ".stu-sidebar { background: #FFFFFF; padding: 22px 16px; border-right: 1px solid #CBD5E1; }"
    ".stu-logo-badge { background: #0B2545; color: #FFFFFF; border-radius: 10px;"
    "                  padding: 7px 10px; font-size: 13px; font-weight: 700; }"
    ".stu-nav-btn { background: transparent; color: #475569; border: none;"
    "               border-left: 3px solid transparent; border-radius: 0 10px 10px 0;"
    "               padding: 10px 14px; font-size: 13.5px; font-weight: 500; transition: all 160ms; }"
    ".stu-nav-btn:hover { background: #F4F7FB; color: #0B2545; }"
    ".stu-nav-btn.active { background: #DBEAFE; color: #0B2545; font-weight: 700;"
    "                      border-left: 3px solid #1B4F9C; }"
    ".stu-notif-pill { background: #1B4F9C; color: #FFFFFF; border-radius: 999px;"
    "                  padding: 1px 7px; font-size: 11px; font-weight: 700; }"
    ".stu-profile-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 16px;"
    "                    padding: 14px; box-shadow: 0 4px 14px rgba(11, 37, 69, 0.05); }"
    ".stu-avatar { background: #DBEAFE; color: #0B2545; border: 1px solid #BFDBFE;"
    "              border-radius: 999px; min-width: 38px; min-height: 38px;"
    "              font-size: 13px; font-weight: 700; }"
    ".stu-avatar-lg { background: #DBEAFE; color: #0B2545; border: 2px solid #1B4F9C;"
    "                 border-radius: 999px; min-width: 62px; min-height: 62px;"
    "                 font-size: 20px; font-weight: 700; }"
    ".stu-profile-name { color: #0B2545; font-size: 13px; font-weight: 700; }"
    ".stu-profile-meta { color: #475569; font-size: 11px; }"
    ".stu-centre-canvas { background: #F4F7FB; }"
    ".stu-right-panel { background: #FFFFFF; padding: 20px 18px; border-left: 1px solid #CBD5E1; }"
    ".stu-main-title { font-size: 20px; font-weight: 700; color: #0B2545; }"
    ".stu-sub-title { font-size: 15px; font-weight: 700; color: #0B2545; }"
    ".stu-week-label { font-size: 14px; font-weight: 600; color: #475569; }"
    ".stu-icon-btn { background: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;"
    "                border-radius: 8px; padding: 3px 10px; font-weight: 700; }"
    ".stu-icon-btn:hover { background: #F4F7FB; border-color: #1B4F9C; }"
    ".stu-view-pill { background: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;"
    "                 border-radius: 10px; padding: 6px 14px; font-size: 12.5px; font-weight: 600; }"
    ".stu-grid-container { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 16px; padding: 14px; }"
    ".stu-day-head { background: #F4F7FB; color: #0F172A; border: 1px solid transparent;"
    "                border-radius: 10px; padding: 8px 4px; transition: all 140ms; }"
    ".stu-day-head:hover { background: #E0F2FE; }"
    ".stu-day-head.has-exam { background: #DBEAFE; border-color: #BFDBFE; color: #0B2545; }"
    ".stu-day-head.selected { background: #1B4F9C; color: #FFFFFF; }"
    ".stu-day-head.selected label { color: #FFFFFF; }"
    ".stu-day-num { font-size: 14px; font-weight: 700; }"
    ".stu-day-name { font-size: 11px; color: #475569; }"
    ".stu-time-axis { font-size: 11px; color: #475569; padding-right: 8px; padding-top: 2px; }"
    ".stu-slot-cell { border-top: 1px solid #F1F5F9; border-right: 1px solid #F1F5F9; }"
    ".stu-grid-card { border: 1px solid #CBD5E1; border-radius: 10px; padding: 8px 10px; margin: 2px;"
    "                 transition: all 140ms ease; }"
    ".stu-grid-card:hover { box-shadow: 0 3px 10px rgba(11, 37, 69, 0.12); }"
    ".stu-pastel-sage { background: #DBEAFE; border-left: 3.5px solid #1B4F9C; }"
    ".stu-pastel-soft { background: #E0F2FE; border-left: 3.5px solid #0284C7; }"
    ".stu-pastel-lav { background: #EEF2FF; border-left: 3.5px solid #0B2545; }"
    ".stu-pastel-peach { background: #FEF3C7; border-left: 3.5px solid #D97706; }"
    ".stu-grid-code { font-size: 10.5px; font-weight: 700; color: #475569; }"
    ".stu-grid-title { font-size: 12px; font-weight: 700; color: #0F172A; }"
    ".stu-grid-meta { font-size: 11px; color: #475569; }"
    ".stu-grid-time { font-size: 10.5px; font-weight: 700; color: #0B2545; }"
    ".stu-module-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 14px;"
    "                   padding: 12px 14px; transition: all 140ms; }"
    ".stu-module-card:hover { background: #F4F7FB; border-color: #1B4F9C; }"
    ".stu-mod-ico { min-width: 38px; min-height: 38px; border-radius: 10px; color: #0B2545; }"
    ".stu-mod-ico-1 { background: #DBEAFE; color: #1B4F9C; }"
    ".stu-mod-ico-2 { background: #E0F2FE; color: #0284C7; }"
    ".stu-mod-ico-3 { background: #FEF3C7; }"
    ".stu-mod-ico-4 { background: #F4F7FB; }"
    ".stu-mod-title { font-size: 13px; font-weight: 700; color: #0F172A; }"
    ".stu-mod-sub { font-size: 11.5px; color: #475569; }"
    ".stu-mod-chev { font-size: 14px; font-weight: 700; color: #475569; }"
    ".stu-search-entry { background: #F4F7FB; border: 1px solid #CBD5E1; border-radius: 999px; padding: 4px 10px; }"
    ".stu-mini-cal-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 16px; padding: 14px; }"
    ".stu-cal-dow { font-size: 11px; font-weight: 600; color: #475569; }"
    ".stu-cal-day { background: transparent; color: #0F172A; border: none; border-radius: 999px;"
    "               padding: 3px 0; min-height: 28px; font-size: 11.5px; font-weight: 500; }"
    ".stu-cal-day:hover { background: #F4F7FB; }"
    ".stu-cal-day.out { color: #94A3B8; }"
    ".stu-cal-day.has-exam { background: #DBEAFE; color: #0B2545; font-weight: 700; }"
    ".stu-cal-day.selected { background: #1B4F9C; color: #FFFFFF; font-weight: 700; }"
    ".stu-cal-dot { color: #1B4F9C; font-size: 9px; margin-top: -4px; }"
    ".stu-cal-dot-sel { color: #FFFFFF; font-size: 9px; margin-top: -4px; }"
    ".stu-tl-date { font-size: 12px; font-weight: 700; color: #475569; margin-top: 6px; }"
    ".stu-tl-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 14px;"
    "               padding: 10px 12px; transition: all 140ms; }"
    ".stu-tl-card:hover { background: #F4F7FB; border-color: #1B4F9C; }"
    ".stu-tl-time { font-size: 13px; font-weight: 700; color: #0B2545; min-width: 44px; }"
    ".stu-tl-bar { min-width: 3px; min-height: 30px; border-radius: 3px; }"
    ".stu-tl-bar-1 { background: #1B4F9C; }"
    ".stu-tl-bar-2 { background: #0B2545; }"
    ".stu-tl-bar-3 { background: #0284C7; }"
    ".stu-tl-bar-4 { background: #D97706; }"
    ".stu-tl-meta { font-size: 11px; color: #475569; }"
    ".stu-tl-title { font-size: 12.5px; font-weight: 700; color: #0F172A; }"
    ".stu-emploi-row { background: #F8FAFC; border: 1px solid #CBD5E1; border-radius: 12px; padding: 10px 14px; }"
    ".stu-badge-time { background: #1B4F9C; color: #FFFFFF; border-radius: 8px; padding: 5px 10px; font-size: 12px; font-weight: 700; }"
    ".stu-badge-room { background: #DBEAFE; color: #0B2545; border: 1px solid #BFDBFE; border-radius: 10px;"
    "                  padding: 7px 12px; font-size: 12.5px; font-weight: 700; min-width: 90px; }"
    ".stu-pill-soft { background: #DBEAFE; color: #0B2545; border-radius: 999px; padding: 3px 10px; font-size: 11px; font-weight: 700; }"
    ".stu-notif-card { border-left: 4px solid #1B4F9C; }"
    ".stu-kpi-mini { background: #F4F7FB; border: 1px solid #CBD5E1; border-radius: 12px; padding: 10px 12px; }"
    ".stu-topbar { background: #FFFFFF; padding: 12px 24px; border-bottom: 1px solid #CBD5E1; }"
    ".stu-btn-outline { background: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;"
    "                   border-radius: 10px; padding: 8px 14px; font-size: 12.5px; font-weight: 600;"
    "                   transition: all 150ms; }"
    ".stu-btn-outline:hover { background: #F4F7FB; border-color: #1B4F9C; color: #0B2545; }"
    ".stu-btn-solid { background: #1B4F9C; color: #FFFFFF; border: 1px solid #1B4F9C;"
    "                 border-radius: 10px; padding: 8px 14px; font-size: 12.5px; font-weight: 600;"
    "                 transition: all 150ms; }"
    ".stu-btn-solid:hover { background: #0B2545; border-color: #0B2545; }"
    ".stu-next-banner { background: #DBEAFE; border: 1px solid #BFDBFE; border-radius: 16px;"
    "                   padding: 15px 18px; box-shadow: 0 4px 14px rgba(11, 37, 69, 0.06); }"
    ".stu-next-badge { background: #0B2545; color: #FFFFFF; border-radius: 999px;"
    "                  padding: 4px 12px; font-size: 11px; font-weight: 700; letter-spacing: 0.4px; }"
    ".stu-countdown-pill { background: #FFFFFF; color: #0B2545; border: 1px solid #BFDBFE;"
    "                      border-radius: 12px; padding: 6px 14px; font-size: 14.5px; font-weight: 700; }"
    ".stu-next-title { font-size: 16px; font-weight: 700; color: #0B2545; }"
    ".stu-next-meta { font-size: 12.5px; font-weight: 600; color: #0F172A; }"
    ".stu-next-consignes { font-size: 11.5px; color: #475569; }"
    ".stu-salle-item { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 12px;"
    "                  padding: 10px 12px; transition: all 140ms; }"
    ".stu-salle-item:hover { background: #F4F7FB; border-color: #1B4F9C; }"
    ".stu-salle-item.active { background: #DBEAFE; border: 1.5px solid #1B4F9C; }"
    /* --- Espace Surveillant --- */
    ".surv-chrono-alert { background: #FEF3C7; border: 1.5px solid #D97706; }"
    ".surv-chrono-alert .stu-next-badge { background: #D97706; }"
    ".surv-seance-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 14px;"
    "                    padding: 12px 16px; transition: all 140ms; }"
    ".surv-seance-card:hover { background: #F4F7FB; border-color: #1B4F9C; }"
    ".surv-inc-card { background: #FFFFFF; border: 1px solid #CBD5E1; border-left: 4px solid #D97706;"
    "                 border-radius: 12px; padding: 10px 12px; }"
    ".surv-badge-amber { background: #FEF3C7; color: #92400E; border: 1px solid #CBD5E1;"
    "                    border-radius: 999px; padding: 2px 10px; font-size: 11px; font-weight: 700; }";

/* ------------------------------------------------------------------ */
/*  Utilitaires UI génériques                                         */
/* ------------------------------------------------------------------ */

static void copier_str(char *dst, const char *src, size_t max) {
    if (src == NULL) { dst[0] = '\0'; return; }
    strncpy(dst, src, max - 1);
    dst[max - 1] = '\0';
}

static void vider_listbox(GtkWidget *listbox) {
    if (listbox == NULL) return;
    GtkListBoxRow *row;
    while ((row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(listbox), 0)) != NULL) {
        gtk_list_box_remove(GTK_LIST_BOX(listbox), GTK_WIDGET(row));
    }
}

static void afficher_msg(GtkWidget *lbl, const char *texte, int est_erreur) {
    if (lbl == NULL) return;
    gtk_widget_remove_css_class(lbl, "msg-ok");
    gtk_widget_remove_css_class(lbl, "msg-err");
    if (texte == NULL || texte[0] == '\0') {
        gtk_widget_set_visible(lbl, FALSE);
        return;
    }
    gtk_label_set_text(GTK_LABEL(lbl), texte);
    gtk_widget_add_css_class(lbl, est_erreur ? "msg-err" : "msg-ok");
    gtk_widget_set_visible(lbl, TRUE);
}

static void afficher_alerte(AppUI *ui, const char *titre, const char *detail) {
    GtkAlertDialog *dlg = gtk_alert_dialog_new("%s", titre);
    if (detail != NULL && detail[0] != '\0')
        gtk_alert_dialog_set_detail(dlg, detail);
    gtk_alert_dialog_show(dlg, GTK_WINDOW(ui->fenetre));
    g_object_unref(dlg);
}

static GtkWidget *creer_champ(const char *label_txt, GtkWidget **entry_out,
                              const char *placeholder) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *lbl = gtk_label_new(label_txt);
    gtk_widget_add_css_class(lbl, "field-label");
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);

    GtkWidget *ent = gtk_entry_new();
    if (placeholder) gtk_entry_set_placeholder_text(GTK_ENTRY(ent), placeholder);
    gtk_widget_set_hexpand(ent, TRUE);

    gtk_box_append(GTK_BOX(box), lbl);
    gtk_box_append(GTK_BOX(box), ent);
    *entry_out = ent;
    return box;
}

static GtkWidget *creer_cellule(const char *texte, int largeur_px, int bold) {
    GtkWidget *lbl = gtk_label_new(texte ? texte : "");
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    if (largeur_px > 0)
        gtk_widget_set_size_request(lbl, largeur_px, -1);
    else
        gtk_widget_set_hexpand(lbl, TRUE);
    if (bold) {
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
        gtk_label_set_attributes(GTK_LABEL(lbl), attrs);
        pango_attr_list_unref(attrs);
    }
    return lbl;
}

static GtkWidget *creer_entete_tableau(const char *cols[], const int widths[], int n) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(row, "table-header");
    for (int i = 0; i < n; i++) {
        gtk_box_append(GTK_BOX(row), creer_cellule(cols[i], widths[i], 1));
    }
    return row;
}

static GtkWidget *creer_scroll_tableau(GtkWidget **listbox_out) {
    GtkWidget *lb = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(lb), GTK_SELECTION_SINGLE);
    gtk_widget_add_css_class(lb, "table-box");

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc, TRUE);
    gtk_widget_set_hexpand(sc, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), lb);

    *listbox_out = lb;
    return sc;
}

static const char *FILIERES_FILTRE[] = { "Toutes", "GI", "ID", "TDIA", "GC", "GEER", "GEE", "GM", NULL };
static const char *FILIERES_ENSAH_CODES[] = { "GI", "ID", "TDIA", "GC", "GEER", "GEE", "GM", NULL };
static const char *NIVEAUX_FILTRE[]  = { "Tous", "Niveau 1", "Niveau 2", "Niveau 3", "Niveau 4", "Niveau 5", NULL };
static const char *PERIODES_LISTE[]  = { "Tout le planning", "Par Jour", "Par Semaine", "Par Mois", NULL };

/* ------------------------------------------------------------------ */
/*  Déclarations avancées des rafraîchissements                       */
/* ------------------------------------------------------------------ */

static void rafraichir_dashboard(AppUI *ui);
static void rafraichir_filieres(AppUI *ui);
static void rafraichir_etudiants(AppUI *ui);
static void rafraichir_modules(AppUI *ui);
static void rafraichir_salles(AppUI *ui);
static void rafraichir_surveillants(AppUI *ui);
static void rafraichir_planification(AppUI *ui);
static void rafraichir_generation(AppUI *ui);

void interface_rafraichir_tout(AppUI *ui) {
    if (ui == NULL || ui->db == NULL) return;
    rafraichir_dashboard(ui);
    rafraichir_filieres(ui);
    rafraichir_etudiants(ui);
    rafraichir_modules(ui);
    rafraichir_salles(ui);
    rafraichir_surveillants(ui);
    rafraichir_planification(ui);
    rafraichir_generation(ui);
}

/* ------------------------------------------------------------------ */
/*  A. Tableau de bord + Graphiques Cairo                             */
/* ------------------------------------------------------------------ */

static void dessiner_graph_dates(GtkDrawingArea *area, cairo_t *cr,
                                 int w, int h, gpointer user_data) {
    (void)area;
    AppUI *ui = (AppUI *)user_data;

    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);

    char dates[8][MAX_DATE];
    int counts[8];
    int n = 0, max_c = 1;

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(ui->db,
            "SELECT date_exam, COUNT(*) FROM examens "
            "GROUP BY date_exam ORDER BY date_exam ASC LIMIT 8;",
            -1, &st, NULL) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW && n < 8) {
            copier_str(dates[n], (const char *)sqlite3_column_text(st, 0), MAX_DATE);
            counts[n] = sqlite3_column_int(st, 1);
            if (counts[n] > max_c) max_c = counts[n];
            n++;
        }
        sqlite3_finalize(st);
    }

    if (n == 0) {
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 13.0);
        cairo_set_source_rgb(cr, 0.278, 0.333, 0.412); /* #475569 */
        cairo_move_to(cr, 24, h / 2.0);
        cairo_show_text(cr, "Aucun examen programme pour le moment.");
        return;
    }

    double pad_l = 36, pad_r = 20, pad_t = 24, pad_b = 34;
    double gw = w - pad_l - pad_r;
    double gh = h - pad_t - pad_b;
    double slot = gw / n;
    double bar_w = slot * 0.55;
    if (bar_w > 56) bar_w = 56;

    /* Lignes de repère */
    cairo_set_source_rgb(cr, 0.945, 0.961, 0.976); /* #F1F5F9 */
    cairo_set_line_width(cr, 1.0);
    for (int g = 0; g <= 4; g++) {
        double y = pad_t + (gh * g) / 4.0;
        cairo_move_to(cr, pad_l, y);
        cairo_line_to(cr, w - pad_r, y);
        cairo_stroke(cr);
    }

    for (int i = 0; i < n; i++) {
        double bh = (gh * counts[i]) / (double)max_c;
        double x = pad_l + i * slot + (slot - bar_w) / 2.0;
        double y = pad_t + gh - bh;

        cairo_set_source_rgb(cr, 0.106, 0.310, 0.612); /* #1B4F9C */
        cairo_rectangle(cr, x, y, bar_w, bh);
        cairo_fill(cr);

        /* Valeur au-dessus */
        char vbuf[16];
        snprintf(vbuf, sizeof(vbuf), "%d", counts[i]);
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 11.5);
        cairo_set_source_rgb(cr, 0.059, 0.090, 0.165); /* #0F172A */
        cairo_move_to(cr, x + bar_w / 2.0 - 4, y - 5);
        cairo_show_text(cr, vbuf);

        /* Date en dessous (MM-JJ) */
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 10.5);
        cairo_set_source_rgb(cr, 0.278, 0.333, 0.412); /* #475569 */
        cairo_move_to(cr, x, pad_t + gh + 16);
        cairo_show_text(cr, strlen(dates[i]) >= 10 ? dates[i] + 5 : dates[i]);
    }
}

static void dessiner_graph_modules(GtkDrawingArea *area, cairo_t *cr,
                                   int w, int h, gpointer user_data) {
    (void)area;
    AppUI *ui = (AppUI *)user_data;

    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);

    char noms[6][MAX_MODULE];
    int counts[6];
    int n = 0, max_c = 1;

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(ui->db,
            "SELECT m.nom, COUNT(i.id_etudiant) AS c "
            "FROM modules m LEFT JOIN inscriptions i ON i.id_module = m.id "
            "GROUP BY m.id ORDER BY c DESC, m.nom ASC LIMIT 6;",
            -1, &st, NULL) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW && n < 6) {
            copier_str(noms[n], (const char *)sqlite3_column_text(st, 0), MAX_MODULE);
            counts[n] = sqlite3_column_int(st, 1);
            if (counts[n] > max_c) max_c = counts[n];
            n++;
        }
        sqlite3_finalize(st);
    }

    if (n == 0) {
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 13.0);
        cairo_set_source_rgb(cr, 0.278, 0.333, 0.412);
        cairo_move_to(cr, 24, h / 2.0);
        cairo_show_text(cr, "Aucun module enregistre.");
        return;
    }

    double row_h = (h - 24.0) / n;
    if (row_h > 44.0) row_h = 44.0;
    double label_w = 145.0;
    double bar_max = w - label_w - 58.0;
    if (bar_max < 40.0) bar_max = 40.0;

    for (int i = 0; i < n; i++) {
        double y = 14.0 + i * row_h;
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 11.5);
        cairo_set_source_rgb(cr, 0.059, 0.090, 0.165); /* #0F172A */
        char lbl[22];
        snprintf(lbl, sizeof(lbl), "%.19s", noms[i]);
        cairo_move_to(cr, 12, y + 16);
        cairo_show_text(cr, lbl);

        /* Piste ardoise très claire */
        cairo_set_source_rgb(cr, 0.945, 0.961, 0.976); /* #F1F5F9 */
        cairo_rectangle(cr, label_w, y + 5, bar_max, 14);
        cairo_fill(cr);

        /* Barres ENSAH Bleu Roi / Azur alternées (#1B4F9C / #0284C7) */
        double bw = (bar_max * counts[i]) / (double)max_c;
        if (i % 2 == 0) cairo_set_source_rgb(cr, 0.106, 0.310, 0.612); /* #1B4F9C */
        else            cairo_set_source_rgb(cr, 0.008, 0.518, 0.780); /* #0284C7 */
        cairo_rectangle(cr, label_w, y + 5, bw, 14);
        cairo_fill(cr);

        char vbuf[16];
        snprintf(vbuf, sizeof(vbuf), "%d", counts[i]);
        cairo_set_source_rgb(cr, 0.278, 0.333, 0.412); /* #475569 */
        cairo_move_to(cr, label_w + bar_max + 8, y + 16);
        cairo_show_text(cr, vbuf);
    }
}

static void rafraichir_dashboard(AppUI *ui) {
    DashboardStats st = db_obtenir_stats(ui->db);
    char b[32];
    snprintf(b, sizeof(b), "%d", st.total_etudiants);
    gtk_label_set_text(GTK_LABEL(ui->val_etudiants), b);
    snprintf(b, sizeof(b), "%d", st.total_modules);
    gtk_label_set_text(GTK_LABEL(ui->val_modules), b);
    snprintf(b, sizeof(b), "%d", st.total_examens);
    gtk_label_set_text(GTK_LABEL(ui->val_examens), b);
    snprintf(b, sizeof(b), "%d / %d", st.salles_disponibles, st.total_salles);
    gtk_label_set_text(GTK_LABEL(ui->val_salles), b);
    snprintf(b, sizeof(b), "%d", st.examens_a_venir);
    gtk_label_set_text(GTK_LABEL(ui->val_a_venir), b);

    if (ui->zone_graph_dates)   gtk_widget_queue_draw(ui->zone_graph_dates);
    if (ui->zone_graph_modules) gtk_widget_queue_draw(ui->zone_graph_modules);
}

static void on_importer_ensah_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    AppUI *ui = (AppUI *)data;
    char resume[256];
    int rc = db_importer_dossier_texte(ui->db, "../planification_examens/data",
                                       resume, sizeof(resume));
    if (rc < 0) {
        rc = db_importer_dossier_texte(ui->db, "planification_examens/data",
                                       resume, sizeof(resume));
    }
    afficher_msg(ui->lbl_import_info, resume, rc < 0);
    interface_rafraichir_tout(ui);
}

static GtkWidget *creer_carte_stat(const char *libelle, GtkWidget **val_out) {
    GtkWidget *carte = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(carte, "card");
    gtk_widget_add_css_class(carte, "stat-card");
    gtk_widget_set_hexpand(carte, TRUE);

    GtkWidget *lbl_t = gtk_label_new(libelle);
    gtk_widget_add_css_class(lbl_t, "stat-label");
    gtk_widget_set_halign(lbl_t, GTK_ALIGN_START);

    GtkWidget *lbl_v = gtk_label_new("0");
    gtk_widget_add_css_class(lbl_v, "stat-value");
    gtk_widget_set_halign(lbl_v, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(carte), lbl_t);
    gtk_box_append(GTK_BOX(carte), lbl_v);
    *val_out = lbl_v;
    return carte;
}

static GtkWidget *creer_page_dashboard(AppUI *ui) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_widget_set_margin_top(box, 20);
    gtk_widget_set_margin_bottom(box, 20);
    gtk_widget_set_margin_start(box, 24);
    gtk_widget_set_margin_end(box, 24);

    /* 5 cartes KPI */
    GtkWidget *stats_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_box_append(GTK_BOX(stats_row), creer_carte_stat("TOTAL ETUDIANTS", &ui->val_etudiants));
    gtk_box_append(GTK_BOX(stats_row), creer_carte_stat("MODULES", &ui->val_modules));
    gtk_box_append(GTK_BOX(stats_row), creer_carte_stat("EXAMENS PROGRAMMES", &ui->val_examens));
    gtk_box_append(GTK_BOX(stats_row), creer_carte_stat("SALLES DISPONIBLES", &ui->val_salles));
    gtk_box_append(GTK_BOX(stats_row), creer_carte_stat("EXAMENS A VENIR", &ui->val_a_venir));
    gtk_box_append(GTK_BOX(box), stats_row);

    /* Bandeau d'import depuis le projet console planification_examens */
    GtkWidget *import_card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_widget_add_css_class(import_card, "card");
    GtkWidget *txt_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_hexpand(txt_box, TRUE);
    GtkWidget *t_imp = gtk_label_new("Liaison avec le projet console ENSAH (data/*.txt)");
    gtk_widget_add_css_class(t_imp, "section-title");
    gtk_widget_set_halign(t_imp, GTK_ALIGN_START);
    GtkWidget *d_imp = gtk_label_new("Importe en 1 clic les etudiants, enseignants (surveillants), modules, salles et inscriptions dans SQLite.");
    gtk_widget_add_css_class(d_imp, "muted");
    gtk_widget_set_halign(d_imp, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(txt_box), t_imp);
    gtk_box_append(GTK_BOX(txt_box), d_imp);

    GtkWidget *btn_imp = gtk_button_new_with_label("Importer donnees ENSAH");
    gtk_widget_add_css_class(btn_imp, "btn-primary");
    gtk_widget_set_valign(btn_imp, GTK_ALIGN_CENTER);
    g_signal_connect(btn_imp, "clicked", G_CALLBACK(on_importer_ensah_clicked), ui);

    gtk_box_append(GTK_BOX(import_card), txt_box);
    gtk_box_append(GTK_BOX(import_card), btn_imp);
    gtk_box_append(GTK_BOX(box), import_card);

    ui->lbl_import_info = gtk_label_new("");
    gtk_widget_set_visible(ui->lbl_import_info, FALSE);
    gtk_box_append(GTK_BOX(box), ui->lbl_import_info);

    /* 2 graphiques Cairo réels côte à côte */
    GtkWidget *graphs_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_vexpand(graphs_row, TRUE);

    GtkWidget *c1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(c1, "card");
    gtk_widget_set_hexpand(c1, TRUE);
    GtkWidget *t1 = gtk_label_new("Examens programmes par date");
    gtk_widget_add_css_class(t1, "section-title");
    gtk_widget_set_halign(t1, GTK_ALIGN_START);
    ui->zone_graph_dates = gtk_drawing_area_new();
    gtk_widget_set_vexpand(ui->zone_graph_dates, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(ui->zone_graph_dates),
                                   dessiner_graph_dates, ui, NULL);
    gtk_box_append(GTK_BOX(c1), t1);
    gtk_box_append(GTK_BOX(c1), ui->zone_graph_dates);

    GtkWidget *c2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(c2, "card");
    gtk_widget_set_hexpand(c2, TRUE);
    GtkWidget *t2 = gtk_label_new("Effectif d'inscrits par module");
    gtk_widget_add_css_class(t2, "section-title");
    gtk_widget_set_halign(t2, GTK_ALIGN_START);
    ui->zone_graph_modules = gtk_drawing_area_new();
    gtk_widget_set_vexpand(ui->zone_graph_modules, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(ui->zone_graph_modules),
                                   dessiner_graph_modules, ui, NULL);
    gtk_box_append(GTK_BOX(c2), t2);
    gtk_box_append(GTK_BOX(c2), ui->zone_graph_modules);

    gtk_box_append(GTK_BOX(graphs_row), c1);
    gtk_box_append(GTK_BOX(graphs_row), c2);
    gtk_box_append(GTK_BOX(box), graphs_row);

    return box;
}

/* ------------------------------------------------------------------ */
/*  A-bis. Page Filières ENSAH (7 filières + listes dédiées)          */
/* ------------------------------------------------------------------ */

static void rafraichir_filieres(AppUI *ui) {
    if (ui->fil_liste == NULL) return;

    /* 1. Mettre à jour les 7 cartes et leurs compteurs */
    Filiere *fils = filiere_lister(ui->db, 0);
    int idx = 0;
    for (Filiere *f = fils; f != NULL && idx < 7; f = f->suivant, idx++) {
        copier_str(ui->fil_codes[idx], f->code, MAX_FILIERE);
        copier_str(ui->fil_noms[idx],  f->nom_complet, sizeof(ui->fil_noms[idx]));

        char cnt_txt[40];
        snprintf(cnt_txt, sizeof(cnt_txt), "%d etudiant%s",
                 f->nb_etudiants, f->nb_etudiants > 1 ? "s" : "");
        if (ui->fil_compteurs[idx])
            gtk_label_set_text(GTK_LABEL(ui->fil_compteurs[idx]), cnt_txt);

        if (ui->fil_cartes[idx]) {
            if (idx == ui->fil_index_sel)
                gtk_widget_add_css_class(ui->fil_cartes[idx], "active");
            else
                gtk_widget_remove_css_class(ui->fil_cartes[idx], "active");
        }
    }
    filiere_liberer_liste(fils);

    /* 2. Charger uniquement la liste d'étudiants de la filière sélectionnée */
    const char *code_actif = ui->fil_codes[ui->fil_index_sel];
    const char *nom_actif  = ui->fil_noms[ui->fil_index_sel];
    const char *rech = gtk_editable_get_text(GTK_EDITABLE(ui->fil_recherche));

    vider_listbox(ui->fil_liste);
    Etudiant *liste = filiere_lister_etudiants(ui->db, code_actif, rech);
    static const int W[6] = { 120, 125, 125, 65, 50, 70 };
    int count = 0;

    for (Etudiant *e = liste; e != NULL; e = e->suivant) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char niv_s[16];
        snprintf(niv_s, sizeof(niv_s), "N%d", e->niveau);

        gtk_box_append(GTK_BOX(row), creer_cellule(e->cne,     W[0], 1));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->nom,     W[1], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->prenom,  W[2], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->filiere, W[3], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(niv_s,      W[4], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->est_fictif ? "Fictif" : "Reel", W[5], 0));

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        g_object_set_data(G_OBJECT(lb_row), "id_item", GINT_TO_POINTER(e->id));
        gtk_list_box_append(GTK_LIST_BOX(ui->fil_liste), lb_row);
        count++;
    }
    etudiant_liberer_liste(liste);

    char titre[160];
    snprintf(titre, sizeof(titre), "%s (%s) — %d etudiant%s",
             nom_actif, code_actif, count, count > 1 ? "s" : "");
    gtk_label_set_text(GTK_LABEL(ui->fil_titre_liste), titre);
}

typedef struct FilCardCtx {
    AppUI *ui;
    int    index;
} FilCardCtx;

static void free_fil_ctx(gpointer data, GClosure *c) { (void)c; g_free(data); }

static void on_filiere_card_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    FilCardCtx *ctx = (FilCardCtx *)data;
    AppUI *ui = ctx->ui;
    ui->fil_index_sel  = ctx->index;
    ui->fil_etu_id_sel = 0;

    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_cne),    "");
    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_nom),    "");
    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_prenom), "");
    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->fil_etu_filiere), (guint)ctx->index);
    afficher_msg(ui->fil_msg, NULL, 0);
    rafraichir_filieres(ui);
}

static void on_fil_search_change(GtkEditable *ed, gpointer data) {
    (void)ed;
    rafraichir_filieres((AppUI *)data);
}

static void on_fil_row_selected(GtkListBox *lb, GtkListBoxRow *row, gpointer data) {
    (void)lb;
    AppUI *ui = (AppUI *)data;
    if (row == NULL) return;
    int id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "id_item"));
    Etudiant e;
    if (etudiant_trouver_par_id(ui->db, id, &e)) {
        ui->fil_etu_id_sel = e.id;
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_cne),    e.cne);
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_nom),    e.nom);
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_prenom), e.prenom);
        for (int i = 0; i < 7; i++) {
            if (strcmp(FILIERES_ENSAH_CODES[i], e.filiere) == 0) {
                gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->fil_etu_filiere), (guint)i);
                break;
            }
        }
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->fil_etu_niveau), e.niveau);
        afficher_msg(ui->fil_msg, NULL, 0);
    }
}

static void on_fil_etu_ajouter(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    Etudiant e;
    memset(&e, 0, sizeof(e));
    copier_str(e.cne,    gtk_editable_get_text(GTK_EDITABLE(ui->fil_etu_cne)),    MAX_CNE);
    etudiant_normaliser_cne(e.cne);
    if (!etudiant_cne_est_valide(e.cne)) {
        afficher_msg(ui->fil_msg,
                     "Format CNE invalide : 1 lettre majuscule suivie de 7 ou 8 chiffres (ex: M1234567).",
                     1);
        return;
    }
    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_cne), e.cne);
    copier_str(e.nom,    gtk_editable_get_text(GTK_EDITABLE(ui->fil_etu_nom)),    MAX_NOM);
    copier_str(e.prenom, gtk_editable_get_text(GTK_EDITABLE(ui->fil_etu_prenom)), MAX_NOM);
    guint f_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->fil_etu_filiere));
    const char *code = (f_idx < 7) ? FILIERES_ENSAH_CODES[f_idx] : ui->fil_codes[ui->fil_index_sel];
    copier_str(e.filiere, code, MAX_FILIERE);
    e.niveau     = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->fil_etu_niveau));
    e.est_fictif = 0;

    char err[256];
    if (etudiant_ajouter(ui->db, &e, err, sizeof(err)) > 0) {
        ui->fil_etu_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_cne),    "");
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_nom),    "");
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_prenom), "");
        afficher_msg(ui->fil_msg, "Etudiant reel ajoute a la filiere.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->fil_msg, err, 1);
    }
}

static void on_fil_etu_modifier(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->fil_etu_id_sel <= 0) {
        afficher_msg(ui->fil_msg, "Selectionnez un etudiant dans la liste.", 1);
        return;
    }
    Etudiant e;
    memset(&e, 0, sizeof(e));
    e.id = ui->fil_etu_id_sel;
    copier_str(e.cne,    gtk_editable_get_text(GTK_EDITABLE(ui->fil_etu_cne)),    MAX_CNE);
    etudiant_normaliser_cne(e.cne);
    if (!etudiant_cne_est_valide(e.cne)) {
        afficher_msg(ui->fil_msg,
                     "Format CNE invalide : 1 lettre majuscule suivie de 7 ou 8 chiffres (ex: M1234567).",
                     1);
        return;
    }
    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_cne), e.cne);
    copier_str(e.nom,    gtk_editable_get_text(GTK_EDITABLE(ui->fil_etu_nom)),    MAX_NOM);
    copier_str(e.prenom, gtk_editable_get_text(GTK_EDITABLE(ui->fil_etu_prenom)), MAX_NOM);
    guint f_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->fil_etu_filiere));
    const char *code = (f_idx < 7) ? FILIERES_ENSAH_CODES[f_idx] : ui->fil_codes[ui->fil_index_sel];
    copier_str(e.filiere, code, MAX_FILIERE);
    e.niveau = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->fil_etu_niveau));

    char err[256];
    if (etudiant_modifier(ui->db, &e, err, sizeof(err))) {
        afficher_msg(ui->fil_msg, "Etudiant modifie et affecte a la filiere.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->fil_msg, err, 1);
    }
}

static void on_fil_etu_supprimer(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->fil_etu_id_sel <= 0) {
        afficher_msg(ui->fil_msg, "Selectionnez un etudiant a supprimer.", 1);
        return;
    }
    if (etudiant_supprimer(ui->db, ui->fil_etu_id_sel)) {
        ui->fil_etu_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_cne),    "");
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_nom),    "");
        gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_prenom), "");
        afficher_msg(ui->fil_msg, "Etudiant supprime.", 0);
        interface_rafraichir_tout(ui);
    }
}

static void on_fil_etu_vider(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    ui->fil_etu_id_sel = 0;
    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_cne),    "");
    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_nom),    "");
    gtk_editable_set_text(GTK_EDITABLE(ui->fil_etu_prenom), "");
    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->fil_etu_filiere), (guint)ui->fil_index_sel);
    afficher_msg(ui->fil_msg, NULL, 0);
}

static void on_fil_vider_fictifs(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    const char *code = ui->fil_codes[ui->fil_index_sel];
    int n = filiere_supprimer_fictifs(ui->db, code);
    char msg[128];
    snprintf(msg, sizeof(msg), "%d donnee(s) fictive(s) retiree(s) de %s.", n, code);
    afficher_msg(ui->fil_msg, msg, 0);
    ui->fil_etu_id_sel = 0;
    interface_rafraichir_tout(ui);
}

static void on_fil_import_done(GObject *src, GAsyncResult *res, gpointer data) {
    AppUI *ui = (AppUI *)data;
    GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (file != NULL) {
        char *path = g_file_get_path(file);
        char resume[256];
        int rc = filiere_importer_vrais_etudiants(
            ui->db, ui->fil_codes[ui->fil_index_sel], path, resume, sizeof(resume));
        afficher_msg(ui->fil_msg, resume, rc < 0);
        g_free(path);
        g_object_unref(file);
        interface_rafraichir_tout(ui);
    }
}

static void on_fil_importer_vrais(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    GtkFileDialog *fd = gtk_file_dialog_new();
    gtk_file_dialog_set_title(fd, "Importer de vrais etudiants (CSV/TXT : numero;nom;prenom;niveau)");
    gtk_file_dialog_open(fd, GTK_WINDOW(ui->fenetre), NULL, on_fil_import_done, ui);
    g_object_unref(fd);
}

static GtkWidget *creer_page_filieres(AppUI *ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_margin_top(root, 16);
    gtk_widget_set_margin_bottom(root, 16);
    gtk_widget_set_margin_start(root, 22);
    gtk_widget_set_margin_end(root, 22);

    /* 1. Grille des 7 filières ENSAH */
    GtkWidget *grille = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(grille), GTK_SELECTION_NONE);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(grille), 4);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(grille), 7);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(grille), 10);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(grille), 10);
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(grille), TRUE);

    Filiere *fils = filiere_lister(ui->db, 0);
    int idx = 0;
    for (Filiere *f = fils; f != NULL && idx < 7; f = f->suivant, idx++) {
        copier_str(ui->fil_codes[idx], f->code, MAX_FILIERE);
        copier_str(ui->fil_noms[idx],  f->nom_complet, sizeof(ui->fil_noms[idx]));

        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "filiere-card");

        GtkWidget *cbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        GtkWidget *top  = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *badge = gtk_label_new(f->code);
        gtk_widget_add_css_class(badge, "filiere-code");

        char cnt[40];
        snprintf(cnt, sizeof(cnt), "%d etudiant%s",
                 f->nb_etudiants, f->nb_etudiants > 1 ? "s" : "");
        GtkWidget *lbl_cnt = gtk_label_new(cnt);
        gtk_widget_add_css_class(lbl_cnt, "filiere-count");
        gtk_widget_set_hexpand(lbl_cnt, TRUE);
        gtk_widget_set_halign(lbl_cnt, GTK_ALIGN_END);

        gtk_box_append(GTK_BOX(top), badge);
        gtk_box_append(GTK_BOX(top), lbl_cnt);

        GtkWidget *lbl_nom = gtk_label_new(f->nom_complet);
        gtk_label_set_xalign(GTK_LABEL(lbl_nom), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(lbl_nom), TRUE);
        gtk_widget_add_css_class(lbl_nom, "field-label");

        gtk_box_append(GTK_BOX(cbox), top);
        gtk_box_append(GTK_BOX(cbox), lbl_nom);
        gtk_button_set_child(GTK_BUTTON(btn), cbox);

        FilCardCtx *ctx = g_new(FilCardCtx, 1);
        ctx->ui = ui; ctx->index = idx;
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_filiere_card_clicked),
                              ctx, free_fil_ctx, 0);

        ui->fil_cartes[idx]    = btn;
        ui->fil_compteurs[idx] = lbl_cnt;
        gtk_flow_box_insert(GTK_FLOW_BOX(grille), btn, -1);
    }
    filiere_liberer_liste(fils);
    gtk_box_append(GTK_BOX(root), grille);

    /* 2. Panneau bas : Liste dédiée à gauche + formulaire CRUD à droite */
    GtkWidget *split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_vexpand(split, TRUE);

    GtkWidget *gauche = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(gauche, "card");
    gtk_widget_set_hexpand(gauche, TRUE);

    GtkWidget *head_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ui->fil_titre_liste = gtk_label_new("Etudiants de la filiere");
    gtk_widget_add_css_class(ui->fil_titre_liste, "section-title");
    gtk_widget_set_hexpand(ui->fil_titre_liste, TRUE);
    gtk_widget_set_halign(ui->fil_titre_liste, GTK_ALIGN_START);

    ui->fil_recherche = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->fil_recherche), "Filtrer numero ou nom...");
    gtk_widget_set_size_request(ui->fil_recherche, 210, -1);
    g_signal_connect(ui->fil_recherche, "changed", G_CALLBACK(on_fil_search_change), ui);

    gtk_box_append(GTK_BOX(head_row), ui->fil_titre_liste);
    gtk_box_append(GTK_BOX(head_row), ui->fil_recherche);
    gtk_box_append(GTK_BOX(gauche), head_row);

    static const char *COLS[6] = { "Numero (CNE)", "Nom", "Prenom", "Filiere", "Niv.", "Source" };
    static const int W[6]      = { 120, 125, 125, 65, 50, 70 };
    GtkWidget *tbl = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(tbl, TRUE);
    gtk_box_append(GTK_BOX(tbl), creer_entete_tableau(COLS, W, 6));
    gtk_box_append(GTK_BOX(tbl), creer_scroll_tableau(&ui->fil_liste));
    g_signal_connect(ui->fil_liste, "row-selected", G_CALLBACK(on_fil_row_selected), ui);
    gtk_box_append(GTK_BOX(gauche), tbl);

    /* Formulaire droite */
    GtkWidget *droite_sc = gtk_scrolled_window_new();
    gtk_widget_set_size_request(droite_sc, 320, -1);
    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(droite, "card");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(droite_sc), droite);

    GtkWidget *ft = gtk_label_new("Affecter / Gerer un etudiant");
    gtk_widget_add_css_class(ft, "section-title");
    gtk_widget_set_halign(ft, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(droite), ft);

    gtk_box_append(GTK_BOX(droite), creer_champ("Numero etudiant (CNE)", &ui->fil_etu_cne, "ex: M1234567"));
    gtk_box_append(GTK_BOX(droite), creer_champ("Nom",    &ui->fil_etu_nom,    "Nom de famille"));
    gtk_box_append(GTK_BOX(droite), creer_champ("Prenom", &ui->fil_etu_prenom, "Prenom"));

    GtkWidget *lf = gtk_label_new("Filiere (affectation unique)");
    gtk_widget_add_css_class(lf, "field-label");
    gtk_widget_set_halign(lf, GTK_ALIGN_START);
    ui->fil_etu_filiere = gtk_drop_down_new_from_strings(FILIERES_ENSAH_CODES);

    GtkWidget *ln = gtk_label_new("Niveau (1 a 3)");
    gtk_widget_add_css_class(ln, "field-label");
    gtk_widget_set_halign(ln, GTK_ALIGN_START);
    ui->fil_etu_niveau = gtk_spin_button_new_with_range(1, 5, 1);

    gtk_box_append(GTK_BOX(droite), lf); gtk_box_append(GTK_BOX(droite), ui->fil_etu_filiere);
    gtk_box_append(GTK_BOX(droite), ln); gtk_box_append(GTK_BOX(droite), ui->fil_etu_niveau);

    ui->fil_msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->fil_msg), TRUE);
    gtk_widget_set_visible(ui->fil_msg, FALSE);
    gtk_box_append(GTK_BOX(droite), ui->fil_msg);

    GtkWidget *b1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ba = gtk_button_new_with_label("Ajouter");
    GtkWidget *bm = gtk_button_new_with_label("Modifier");
    gtk_widget_add_css_class(ba, "btn-primary"); gtk_widget_add_css_class(bm, "btn-success");
    gtk_widget_set_hexpand(ba, TRUE); gtk_widget_set_hexpand(bm, TRUE);
    g_signal_connect(ba, "clicked", G_CALLBACK(on_fil_etu_ajouter),  ui);
    g_signal_connect(bm, "clicked", G_CALLBACK(on_fil_etu_modifier), ui);
    gtk_box_append(GTK_BOX(b1), ba); gtk_box_append(GTK_BOX(b1), bm);

    GtkWidget *b2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *bd = gtk_button_new_with_label("Supprimer");
    GtkWidget *br = gtk_button_new_with_label("Vider");
    gtk_widget_add_css_class(bd, "btn-danger"); gtk_widget_add_css_class(br, "btn-secondary");
    gtk_widget_set_hexpand(bd, TRUE); gtk_widget_set_hexpand(br, TRUE);
    g_signal_connect(bd, "clicked", G_CALLBACK(on_fil_etu_supprimer), ui);
    g_signal_connect(br, "clicked", G_CALLBACK(on_fil_etu_vider),     ui);
    gtk_box_append(GTK_BOX(b2), bd); gtk_box_append(GTK_BOX(b2), br);

    GtkWidget *sep_lbl = gtk_label_new("Remplacer les donnees fictives :");
    gtk_widget_add_css_class(sep_lbl, "muted");
    gtk_widget_set_halign(sep_lbl, GTK_ALIGN_START);
    gtk_widget_set_margin_top(sep_lbl, 6);

    GtkWidget *b_imp = gtk_button_new_with_label("Importer vrais etudiants (CSV/TXT)");
    gtk_widget_add_css_class(b_imp, "btn-secondary");
    g_signal_connect(b_imp, "clicked", G_CALLBACK(on_fil_importer_vrais), ui);

    GtkWidget *b_clr = gtk_button_new_with_label("Supprimer les fictifs de cette filiere");
    gtk_widget_add_css_class(b_clr, "btn-secondary");
    g_signal_connect(b_clr, "clicked", G_CALLBACK(on_fil_vider_fictifs), ui);

    gtk_box_append(GTK_BOX(droite), b1);
    gtk_box_append(GTK_BOX(droite), b2);
    gtk_box_append(GTK_BOX(droite), sep_lbl);
    gtk_box_append(GTK_BOX(droite), b_imp);
    gtk_box_append(GTK_BOX(droite), b_clr);

    gtk_box_append(GTK_BOX(split), gauche);
    gtk_box_append(GTK_BOX(split), droite_sc);
    gtk_box_append(GTK_BOX(root), split);

    return root;
}

/* ------------------------------------------------------------------ */
/*  B. Page Étudiants                                                 */
/* ------------------------------------------------------------------ */

static void rafraichir_etudiants(AppUI *ui) {
    vider_listbox(ui->etu_liste);
    const char *rech = gtk_editable_get_text(GTK_EDITABLE(ui->etu_recherche));

    guint f_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->etu_filtre_filiere));
    const char *fil = (f_idx < 8) ? FILIERES_FILTRE[f_idx] : "Toutes";
    int niv = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->etu_filtre_niveau));
    int tri = gtk_check_button_get_active(GTK_CHECK_BUTTON(ui->etu_tri_alpha));

    Etudiant *liste = etudiant_lister(ui->db, rech, fil, niv, tri);
    static const int W[6] = { 42, 110, 140, 140, 80, 55 };

    for (Etudiant *e = liste; e != NULL; e = e->suivant) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char id_s[16], niv_s[16];
        snprintf(id_s,  sizeof(id_s),  "%d",   e->id);
        snprintf(niv_s, sizeof(niv_s), "N%d",  e->niveau);

        gtk_box_append(GTK_BOX(row), creer_cellule(id_s,       W[0], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->cne,     W[1], 1));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->nom,     W[2], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->prenom,  W[3], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(e->filiere, W[4], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(niv_s,      W[5], 0));

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        g_object_set_data(G_OBJECT(lb_row), "id_item", GINT_TO_POINTER(e->id));
        gtk_list_box_append(GTK_LIST_BOX(ui->etu_liste), lb_row);
    }
    etudiant_liberer_liste(liste);
}

static void on_etu_filtre_change(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)obj; (void)pspec;
    rafraichir_etudiants((AppUI *)data);
}
static void on_etu_search_change(GtkEditable *ed, gpointer data) {
    (void)ed;
    rafraichir_etudiants((AppUI *)data);
}
static void on_etu_tri_toggle(GtkCheckButton *btn, gpointer data) {
    (void)btn;
    rafraichir_etudiants((AppUI *)data);
}

static void on_etu_row_selected(GtkListBox *lb, GtkListBoxRow *row, gpointer data) {
    (void)lb;
    AppUI *ui = (AppUI *)data;
    if (row == NULL) return;
    int id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "id_item"));
    Etudiant e;
    if (etudiant_trouver_par_id(ui->db, id, &e)) {
        ui->etu_id_sel = e.id;
        gtk_editable_set_text(GTK_EDITABLE(ui->etu_cne),    e.cne);
        gtk_editable_set_text(GTK_EDITABLE(ui->etu_nom),    e.nom);
        gtk_editable_set_text(GTK_EDITABLE(ui->etu_prenom), e.prenom);
        for (int i = 0; i < 7; i++) {
            if (strcmp(FILIERES_ENSAH_CODES[i], e.filiere) == 0) {
                gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->etu_filiere), (guint)i);
                break;
            }
        }
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->etu_niveau), e.niveau);
        afficher_msg(ui->etu_msg, NULL, 0);
    }
}

static void vider_form_etudiant(AppUI *ui) {
    ui->etu_id_sel = 0;
    gtk_editable_set_text(GTK_EDITABLE(ui->etu_cne),    "");
    gtk_editable_set_text(GTK_EDITABLE(ui->etu_nom),    "");
    gtk_editable_set_text(GTK_EDITABLE(ui->etu_prenom), "");
    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->etu_filiere), 0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->etu_niveau), 1);
}

static void on_etu_ajouter(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    Etudiant e;
    memset(&e, 0, sizeof(e));
    copier_str(e.cne,    gtk_editable_get_text(GTK_EDITABLE(ui->etu_cne)),    MAX_CNE);
    etudiant_normaliser_cne(e.cne);
    if (!etudiant_cne_est_valide(e.cne)) {
        afficher_msg(ui->etu_msg,
                     "Format CNE invalide : 1 lettre majuscule suivie de 7 ou 8 chiffres (ex: M1234567).",
                     1);
        return;
    }
    gtk_editable_set_text(GTK_EDITABLE(ui->etu_cne), e.cne);
    copier_str(e.nom,    gtk_editable_get_text(GTK_EDITABLE(ui->etu_nom)),    MAX_NOM);
    copier_str(e.prenom, gtk_editable_get_text(GTK_EDITABLE(ui->etu_prenom)), MAX_NOM);
    guint ef_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->etu_filiere));
    copier_str(e.filiere, (ef_idx < 7) ? FILIERES_ENSAH_CODES[ef_idx] : "GI", MAX_FILIERE);
    e.niveau = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->etu_niveau));

    char err[256];
    int id = etudiant_ajouter(ui->db, &e, err, sizeof(err));
    if (id > 0) {
        afficher_msg(ui->etu_msg, "Etudiant ajoute avec succes.", 0);
        vider_form_etudiant(ui);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->etu_msg, err, 1);
    }
}

static void on_etu_modifier(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->etu_id_sel <= 0) {
        afficher_msg(ui->etu_msg, "Selectionnez un etudiant dans le tableau.", 1);
        return;
    }
    Etudiant e;
    memset(&e, 0, sizeof(e));
    e.id = ui->etu_id_sel;
    copier_str(e.cne,    gtk_editable_get_text(GTK_EDITABLE(ui->etu_cne)),    MAX_CNE);
    etudiant_normaliser_cne(e.cne);
    if (!etudiant_cne_est_valide(e.cne)) {
        afficher_msg(ui->etu_msg,
                     "Format CNE invalide : 1 lettre majuscule suivie de 7 ou 8 chiffres (ex: M1234567).",
                     1);
        return;
    }
    gtk_editable_set_text(GTK_EDITABLE(ui->etu_cne), e.cne);
    copier_str(e.nom,    gtk_editable_get_text(GTK_EDITABLE(ui->etu_nom)),    MAX_NOM);
    copier_str(e.prenom, gtk_editable_get_text(GTK_EDITABLE(ui->etu_prenom)), MAX_NOM);
    guint ef_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->etu_filiere));
    copier_str(e.filiere, (ef_idx < 7) ? FILIERES_ENSAH_CODES[ef_idx] : "GI", MAX_FILIERE);
    e.niveau = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->etu_niveau));

    char err[256];
    if (etudiant_modifier(ui->db, &e, err, sizeof(err))) {
        afficher_msg(ui->etu_msg, "Modifications enregistrees.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->etu_msg, err, 1);
    }
}

static void on_etu_supprimer(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->etu_id_sel <= 0) {
        afficher_msg(ui->etu_msg, "Selectionnez un etudiant a supprimer.", 1);
        return;
    }
    if (etudiant_supprimer(ui->db, ui->etu_id_sel)) {
        afficher_msg(ui->etu_msg, "Etudiant supprime (inscriptions retirees).", 0);
        vider_form_etudiant(ui);
        interface_rafraichir_tout(ui);
    }
}

static void on_etu_vider(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    vider_form_etudiant(ui);
    afficher_msg(ui->etu_msg, NULL, 0);
}

static GtkWidget *creer_page_etudiants(AppUI *ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_margin_top(root, 18);
    gtk_widget_set_margin_bottom(root, 18);
    gtk_widget_set_margin_start(root, 22);
    gtk_widget_set_margin_end(root, 22);

    /* Colonne gauche : recherche + tableau */
    GtkWidget *gauche = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(gauche, "card");
    gtk_widget_set_hexpand(gauche, TRUE);

    GtkWidget *filtres = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ui->etu_recherche = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->etu_recherche), "Rechercher par CNE ou Nom...");
    gtk_widget_set_hexpand(ui->etu_recherche, TRUE);
    g_signal_connect(ui->etu_recherche, "changed", G_CALLBACK(on_etu_search_change), ui);

    ui->etu_filtre_filiere = gtk_drop_down_new_from_strings(FILIERES_FILTRE);
    ui->etu_filtre_niveau  = gtk_drop_down_new_from_strings(NIVEAUX_FILTRE);
    g_signal_connect(ui->etu_filtre_filiere, "notify::selected", G_CALLBACK(on_etu_filtre_change), ui);
    g_signal_connect(ui->etu_filtre_niveau,  "notify::selected", G_CALLBACK(on_etu_filtre_change), ui);

    ui->etu_tri_alpha = gtk_check_button_new_with_label("Tri A-Z");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(ui->etu_tri_alpha), TRUE);
    g_signal_connect(ui->etu_tri_alpha, "toggled", G_CALLBACK(on_etu_tri_toggle), ui);

    gtk_box_append(GTK_BOX(filtres), ui->etu_recherche);
    gtk_box_append(GTK_BOX(filtres), ui->etu_filtre_filiere);
    gtk_box_append(GTK_BOX(filtres), ui->etu_filtre_niveau);
    gtk_box_append(GTK_BOX(filtres), ui->etu_tri_alpha);
    gtk_box_append(GTK_BOX(gauche), filtres);

    static const char *COLS[6] = { "ID", "CNE", "Nom", "Prenom", "Filiere", "Niv." };
    static const int W[6]      = { 42, 110, 140, 140, 80, 55 };
    GtkWidget *tbl_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(tbl_box, TRUE);
    gtk_box_append(GTK_BOX(tbl_box), creer_entete_tableau(COLS, W, 6));
    gtk_box_append(GTK_BOX(tbl_box), creer_scroll_tableau(&ui->etu_liste));
    g_signal_connect(ui->etu_liste, "row-selected", G_CALLBACK(on_etu_row_selected), ui);
    gtk_box_append(GTK_BOX(gauche), tbl_box);

    /* Colonne droite : formulaire CRUD */
    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(droite, "card");
    gtk_widget_set_size_request(droite, 300, -1);

    GtkWidget *ft = gtk_label_new("Fiche Etudiant");
    gtk_widget_add_css_class(ft, "section-title");
    gtk_widget_set_halign(ft, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(droite), ft);

    gtk_box_append(GTK_BOX(droite), creer_champ("CNE",     &ui->etu_cne,     "ex: M1234567"));
    gtk_box_append(GTK_BOX(droite), creer_champ("Nom",     &ui->etu_nom,     "Nom de famille"));
    gtk_box_append(GTK_BOX(droite), creer_champ("Prenom",  &ui->etu_prenom,  "Prenom"));
    GtkWidget *lbl_f = gtk_label_new("Filiere");
    gtk_widget_add_css_class(lbl_f, "field-label");
    gtk_widget_set_halign(lbl_f, GTK_ALIGN_START);
    ui->etu_filiere = gtk_drop_down_new_from_strings(FILIERES_ENSAH_CODES);
    gtk_box_append(GTK_BOX(droite), lbl_f);
    gtk_box_append(GTK_BOX(droite), ui->etu_filiere);

    GtkWidget *lbl_n = gtk_label_new("Niveau (1 a 5)");
    gtk_widget_add_css_class(lbl_n, "field-label");
    gtk_widget_set_halign(lbl_n, GTK_ALIGN_START);
    ui->etu_niveau = gtk_spin_button_new_with_range(1, 5, 1);
    gtk_box_append(GTK_BOX(droite), lbl_n);
    gtk_box_append(GTK_BOX(droite), ui->etu_niveau);

    ui->etu_msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->etu_msg), TRUE);
    gtk_widget_set_visible(ui->etu_msg, FALSE);
    gtk_box_append(GTK_BOX(droite), ui->etu_msg);

    GtkWidget *btns1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *b_add = gtk_button_new_with_label("Ajouter");
    GtkWidget *b_mod = gtk_button_new_with_label("Modifier");
    gtk_widget_add_css_class(b_add, "btn-primary");
    gtk_widget_add_css_class(b_mod, "btn-success");
    gtk_widget_set_hexpand(b_add, TRUE);
    gtk_widget_set_hexpand(b_mod, TRUE);
    g_signal_connect(b_add, "clicked", G_CALLBACK(on_etu_ajouter),  ui);
    g_signal_connect(b_mod, "clicked", G_CALLBACK(on_etu_modifier), ui);
    gtk_box_append(GTK_BOX(btns1), b_add);
    gtk_box_append(GTK_BOX(btns1), b_mod);

    GtkWidget *btns2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *b_del = gtk_button_new_with_label("Supprimer");
    GtkWidget *b_raz = gtk_button_new_with_label("Vider");
    gtk_widget_add_css_class(b_del, "btn-danger");
    gtk_widget_add_css_class(b_raz, "btn-secondary");
    gtk_widget_set_hexpand(b_del, TRUE);
    gtk_widget_set_hexpand(b_raz, TRUE);
    g_signal_connect(b_del, "clicked", G_CALLBACK(on_etu_supprimer), ui);
    g_signal_connect(b_raz, "clicked", G_CALLBACK(on_etu_vider),     ui);
    gtk_box_append(GTK_BOX(btns2), b_del);
    gtk_box_append(GTK_BOX(btns2), b_raz);

    gtk_box_append(GTK_BOX(droite), btns1);
    gtk_box_append(GTK_BOX(droite), btns2);

    gtk_box_append(GTK_BOX(root), gauche);
    gtk_box_append(GTK_BOX(root), droite);
    return root;
}

/* ------------------------------------------------------------------ */
/*  C. Page Modules + Fenêtre d'inscriptions                          */
/* ------------------------------------------------------------------ */

static void rafraichir_modules(AppUI *ui) {
    vider_listbox(ui->mod_liste);
    const char *rech = gtk_editable_get_text(GTK_EDITABLE(ui->mod_recherche));
    guint f_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->mod_filtre_filiere));
    const char *fil = (f_idx < 8) ? FILIERES_FILTRE[f_idx] : "Toutes";
    int niv = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->mod_filtre_niveau));

    Module *liste = module_lister(ui->db, rech, fil, niv);
    static const int W[6] = { 40, 200, 75, 50, 70, 70 };

    for (Module *m = liste; m != NULL; m = m->suivant) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char id_s[16], niv_s[16], dur_s[16], ins_s[16];
        snprintf(id_s,  sizeof(id_s),  "%d",     m->id);
        snprintf(niv_s, sizeof(niv_s), "N%d",    m->niveau);
        snprintf(dur_s, sizeof(dur_s), "%d min", m->duree);
        snprintf(ins_s, sizeof(ins_s), "%d",     m->nb_inscrits);

        gtk_box_append(GTK_BOX(row), creer_cellule(id_s,       W[0], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(m->nom,     W[1], 1));
        gtk_box_append(GTK_BOX(row), creer_cellule(m->filiere, W[2], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(niv_s,      W[3], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(dur_s,      W[4], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(ins_s,      W[5], 1));

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        g_object_set_data(G_OBJECT(lb_row), "id_item", GINT_TO_POINTER(m->id));
        gtk_list_box_append(GTK_LIST_BOX(ui->mod_liste), lb_row);
    }
    module_liberer_liste(liste);
}

static void on_mod_filtre(GObject *o, GParamSpec *p, gpointer d) { (void)o;(void)p; rafraichir_modules((AppUI *)d); }
static void on_mod_search(GtkEditable *e, gpointer d) { (void)e; rafraichir_modules((AppUI *)d); }

static void on_mod_row_selected(GtkListBox *lb, GtkListBoxRow *row, gpointer data) {
    (void)lb;
    AppUI *ui = (AppUI *)data;
    if (row == NULL) return;
    int id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "id_item"));
    Module *liste = module_lister(ui->db, NULL, NULL, 0);
    for (Module *m = liste; m != NULL; m = m->suivant) {
        if (m->id == id) {
            ui->mod_id_sel = m->id;
            gtk_editable_set_text(GTK_EDITABLE(ui->mod_nom), m->nom);
            for (int i = 0; i < 7; i++) {
                if (strcmp(FILIERES_ENSAH_CODES[i], m->filiere) == 0) {
                    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->mod_filiere), (guint)i);
                    break;
                }
            }
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->mod_niveau),   m->niveau);
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->mod_semestre), m->semestre);
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->mod_duree),    m->duree);
            afficher_msg(ui->mod_msg, NULL, 0);
            break;
        }
    }
    module_liberer_liste(liste);
}

static void on_mod_ajouter(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    Module m;
    memset(&m, 0, sizeof(m));
    copier_str(m.nom, gtk_editable_get_text(GTK_EDITABLE(ui->mod_nom)), MAX_MODULE);
    guint mf_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->mod_filiere));
    copier_str(m.filiere, (mf_idx < 7) ? FILIERES_ENSAH_CODES[mf_idx] : "GI", MAX_FILIERE);
    m.niveau   = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->mod_niveau));
    m.semestre = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->mod_semestre));
    m.duree    = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->mod_duree));

    char err[256];
    if (module_ajouter(ui->db, &m, err, sizeof(err)) > 0) {
        afficher_msg(ui->mod_msg, "Module ajoute.", 0);
        ui->mod_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->mod_nom), "");
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->mod_msg, err, 1);
    }
}

static void on_mod_modifier(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->mod_id_sel <= 0) {
        afficher_msg(ui->mod_msg, "Selectionnez un module.", 1);
        return;
    }
    Module m;
    memset(&m, 0, sizeof(m));
    m.id = ui->mod_id_sel;
    copier_str(m.nom, gtk_editable_get_text(GTK_EDITABLE(ui->mod_nom)), MAX_MODULE);
    guint mf_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->mod_filiere));
    copier_str(m.filiere, (mf_idx < 7) ? FILIERES_ENSAH_CODES[mf_idx] : "GI", MAX_FILIERE);
    m.niveau   = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->mod_niveau));
    m.semestre = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->mod_semestre));
    m.duree    = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->mod_duree));

    char err[256];
    if (module_modifier(ui->db, &m, err, sizeof(err))) {
        afficher_msg(ui->mod_msg, "Module modifie.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->mod_msg, err, 1);
    }
}

static void on_mod_supprimer(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->mod_id_sel <= 0) {
        afficher_msg(ui->mod_msg, "Selectionnez un module.", 1);
        return;
    }
    if (module_supprimer(ui->db, ui->mod_id_sel)) {
        afficher_msg(ui->mod_msg, "Module supprime.", 0);
        ui->mod_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->mod_nom), "");
        interface_rafraichir_tout(ui);
    }
}

/* Fenêtre modale de gestion des inscriptions d'un module */
typedef struct InscrCtx {
    AppUI     *ui;
    int        id_module;
    int        id_etudiant;
    GtkWidget *win;
} InscrCtx;

static void free_inscr_ctx(gpointer data, GClosure *c) { (void)c; g_free(data); }

static void on_inscr_toggled(GtkCheckButton *chk, gpointer data) {
    InscrCtx *ctx = (InscrCtx *)data;
    if (gtk_check_button_get_active(chk))
        module_inscrire_etudiant(ctx->ui->db, ctx->id_module, ctx->id_etudiant);
    else
        module_desinscrire_etudiant(ctx->ui->db, ctx->id_module, ctx->id_etudiant);
    interface_rafraichir_tout(ctx->ui);
}

static void on_inscr_promo(GtkButton *b, gpointer data) {
    (void)b;
    InscrCtx *ctx = (InscrCtx *)data;
    int n = module_inscrire_promotion(ctx->ui->db, ctx->id_module);
    interface_rafraichir_tout(ctx->ui);
    char msg[128];
    snprintf(msg, sizeof(msg), "%d etudiant(s) de la filiere/niveau inscrits.", n);
    afficher_msg(ctx->ui->mod_msg, msg, 0);
    gtk_window_close(GTK_WINDOW(ctx->win));
}

static void on_ouvrir_inscriptions(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->mod_id_sel <= 0) {
        afficher_msg(ui->mod_msg, "Selectionnez d'abord un module dans la liste.", 1);
        return;
    }

    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), "Inscriptions au module");
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(ui->fenetre));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(win), 460, 520);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_window_set_child(GTK_WINDOW(win), box);

    GtkWidget *b_promo = gtk_button_new_with_label("Inscrire toute la filiere / niveau du module");
    gtk_widget_add_css_class(b_promo, "btn-primary");
    InscrCtx *pctx = g_new(InscrCtx, 1);
    pctx->ui = ui; pctx->id_module = ui->mod_id_sel; pctx->id_etudiant = 0; pctx->win = win;
    g_signal_connect_data(b_promo, "clicked", G_CALLBACK(on_inscr_promo), pctx, free_inscr_ctx, 0);
    gtk_box_append(GTK_BOX(box), b_promo);

    GtkWidget *sc = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sc, TRUE);
    GtkWidget *vbox_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), vbox_list);

    Etudiant *tous = etudiant_lister(ui->db, NULL, NULL, 0, 1);
    Etudiant *inscrits = module_lister_inscrits(ui->db, ui->mod_id_sel);

    for (Etudiant *e = tous; e != NULL; e = e->suivant) {
        char lbl[160];
        snprintf(lbl, sizeof(lbl), "%s %s (%s • %s N%d)",
                 e->nom, e->prenom, e->cne, e->filiere, e->niveau);
        GtkWidget *chk = gtk_check_button_new_with_label(lbl);

        int est_inscrit = 0;
        for (Etudiant *ins = inscrits; ins != NULL; ins = ins->suivant) {
            if (ins->id == e->id) { est_inscrit = 1; break; }
        }
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk), est_inscrit);

        InscrCtx *ctx = g_new(InscrCtx, 1);
        ctx->ui = ui; ctx->id_module = ui->mod_id_sel; ctx->id_etudiant = e->id; ctx->win = win;
        g_signal_connect_data(chk, "toggled", G_CALLBACK(on_inscr_toggled), ctx, free_inscr_ctx, 0);
        gtk_box_append(GTK_BOX(vbox_list), chk);
    }

    etudiant_liberer_liste(tous);
    etudiant_liberer_liste(inscrits);

    gtk_box_append(GTK_BOX(box), sc);
    gtk_window_present(GTK_WINDOW(win));
}

static GtkWidget *creer_page_modules(AppUI *ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_margin_top(root, 18);
    gtk_widget_set_margin_bottom(root, 18);
    gtk_widget_set_margin_start(root, 22);
    gtk_widget_set_margin_end(root, 22);

    GtkWidget *gauche = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(gauche, "card");
    gtk_widget_set_hexpand(gauche, TRUE);

    GtkWidget *filtres = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ui->mod_recherche = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->mod_recherche), "Rechercher un module...");
    gtk_widget_set_hexpand(ui->mod_recherche, TRUE);
    g_signal_connect(ui->mod_recherche, "changed", G_CALLBACK(on_mod_search), ui);

    ui->mod_filtre_filiere = gtk_drop_down_new_from_strings(FILIERES_FILTRE);
    ui->mod_filtre_niveau  = gtk_drop_down_new_from_strings(NIVEAUX_FILTRE);
    g_signal_connect(ui->mod_filtre_filiere, "notify::selected", G_CALLBACK(on_mod_filtre), ui);
    g_signal_connect(ui->mod_filtre_niveau,  "notify::selected", G_CALLBACK(on_mod_filtre), ui);

    gtk_box_append(GTK_BOX(filtres), ui->mod_recherche);
    gtk_box_append(GTK_BOX(filtres), ui->mod_filtre_filiere);
    gtk_box_append(GTK_BOX(filtres), ui->mod_filtre_niveau);
    gtk_box_append(GTK_BOX(gauche), filtres);

    static const char *COLS[6] = { "ID", "Module", "Filiere", "Niv.", "Duree", "Inscrits" };
    static const int W[6]      = { 40, 200, 75, 50, 70, 70 };
    GtkWidget *tbl = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(tbl, TRUE);
    gtk_box_append(GTK_BOX(tbl), creer_entete_tableau(COLS, W, 6));
    gtk_box_append(GTK_BOX(tbl), creer_scroll_tableau(&ui->mod_liste));
    g_signal_connect(ui->mod_liste, "row-selected", G_CALLBACK(on_mod_row_selected), ui);
    gtk_box_append(GTK_BOX(gauche), tbl);

    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(droite, "card");
    gtk_widget_set_size_request(droite, 300, -1);

    GtkWidget *ft = gtk_label_new("Fiche Module");
    gtk_widget_add_css_class(ft, "section-title");
    gtk_widget_set_halign(ft, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(droite), ft);

    gtk_box_append(GTK_BOX(droite), creer_champ("Nom du module", &ui->mod_nom, "ex: Algorithmique"));
    GtkWidget *lf = gtk_label_new("Filiere"); gtk_widget_add_css_class(lf, "field-label");
    gtk_widget_set_halign(lf, GTK_ALIGN_START);
    ui->mod_filiere = gtk_drop_down_new_from_strings(FILIERES_ENSAH_CODES);
    gtk_box_append(GTK_BOX(droite), lf);
    gtk_box_append(GTK_BOX(droite), ui->mod_filiere);

    GtkWidget *ln = gtk_label_new("Niveau (1-5)"); gtk_widget_add_css_class(ln, "field-label");
    gtk_widget_set_halign(ln, GTK_ALIGN_START);
    ui->mod_niveau = gtk_spin_button_new_with_range(1, 5, 1);
    GtkWidget *ls = gtk_label_new("Semestre (1-6)"); gtk_widget_add_css_class(ls, "field-label");
    gtk_widget_set_halign(ls, GTK_ALIGN_START);
    ui->mod_semestre = gtk_spin_button_new_with_range(1, 6, 1);
    GtkWidget *ld = gtk_label_new("Duree (minutes)"); gtk_widget_add_css_class(ld, "field-label");
    gtk_widget_set_halign(ld, GTK_ALIGN_START);
    ui->mod_duree = gtk_spin_button_new_with_range(30, 240, 15);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->mod_duree), 120);

    gtk_box_append(GTK_BOX(droite), ln); gtk_box_append(GTK_BOX(droite), ui->mod_niveau);
    gtk_box_append(GTK_BOX(droite), ls); gtk_box_append(GTK_BOX(droite), ui->mod_semestre);
    gtk_box_append(GTK_BOX(droite), ld); gtk_box_append(GTK_BOX(droite), ui->mod_duree);

    ui->mod_msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->mod_msg), TRUE);
    gtk_widget_set_visible(ui->mod_msg, FALSE);
    gtk_box_append(GTK_BOX(droite), ui->mod_msg);

    GtkWidget *b1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ba = gtk_button_new_with_label("Ajouter");
    GtkWidget *bm = gtk_button_new_with_label("Modifier");
    gtk_widget_add_css_class(ba, "btn-primary"); gtk_widget_add_css_class(bm, "btn-success");
    gtk_widget_set_hexpand(ba, TRUE); gtk_widget_set_hexpand(bm, TRUE);
    g_signal_connect(ba, "clicked", G_CALLBACK(on_mod_ajouter), ui);
    g_signal_connect(bm, "clicked", G_CALLBACK(on_mod_modifier), ui);
    gtk_box_append(GTK_BOX(b1), ba); gtk_box_append(GTK_BOX(b1), bm);

    GtkWidget *bd = gtk_button_new_with_label("Supprimer le module");
    gtk_widget_add_css_class(bd, "btn-danger");
    g_signal_connect(bd, "clicked", G_CALLBACK(on_mod_supprimer), ui);

    GtkWidget *bi = gtk_button_new_with_label("Gerer les inscriptions...");
    gtk_widget_add_css_class(bi, "btn-secondary");
    g_signal_connect(bi, "clicked", G_CALLBACK(on_ouvrir_inscriptions), ui);

    gtk_box_append(GTK_BOX(droite), b1);
    gtk_box_append(GTK_BOX(droite), bd);
    gtk_box_append(GTK_BOX(droite), bi);

    gtk_box_append(GTK_BOX(root), gauche);
    gtk_box_append(GTK_BOX(root), droite);
    return root;
}

/* ------------------------------------------------------------------ */
/*  D. Page Salles                                                    */
/* ------------------------------------------------------------------ */

static void rafraichir_examens_salle(AppUI *ui, int id_salle) {
    vider_listbox(ui->sal_examens_liste);
    if (id_salle <= 0) return;
    Examen *liste = examen_lister_par_salle(ui->db, id_salle);
    for (Examen *ex = liste; ex != NULL; ex = ex->suivant) {
        char ligne[200];
        snprintf(ligne, sizeof(ligne), "%s (%s-%s) • %s",
                 ex->date_exam, ex->heure_debut, ex->heure_fin, ex->nom_module);
        GtkWidget *lbl = gtk_label_new(ligne);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_list_box_append(GTK_LIST_BOX(ui->sal_examens_liste), lbl);
    }
    examen_liberer_liste(liste);
}

static void rafraichir_salles(AppUI *ui) {
    vider_listbox(ui->sal_liste);
    int dispo = gtk_check_button_get_active(GTK_CHECK_BUTTON(ui->sal_dispo_seulement));
    Salle *liste = salle_lister(ui->db, dispo);
    static const int W[5] = { 42, 160, 85, 115, 85 };

    for (Salle *s = liste; s != NULL; s = s->suivant) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char id_s[16], cap_s[24], ex_s[16];
        snprintf(id_s,  sizeof(id_s),  "%d",        s->id);
        snprintf(cap_s, sizeof(cap_s), "%d places", s->capacite);
        snprintf(ex_s,  sizeof(ex_s),  "%d",        s->nb_examens);

        gtk_box_append(GTK_BOX(row), creer_cellule(id_s,   W[0], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(s->nom, W[1], 1));
        gtk_box_append(GTK_BOX(row), creer_cellule(cap_s,  W[2], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(s->disponible ? "Disponible" : "Indisponible", W[3], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(ex_s,   W[4], 0));

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        g_object_set_data(G_OBJECT(lb_row), "id_item", GINT_TO_POINTER(s->id));
        gtk_list_box_append(GTK_LIST_BOX(ui->sal_liste), lb_row);
    }
    salle_liberer_liste(liste);
}

static void on_sal_dispo_toggle(GtkCheckButton *b, gpointer d) { (void)b; rafraichir_salles((AppUI *)d); }

static void on_sal_row_selected(GtkListBox *lb, GtkListBoxRow *row, gpointer data) {
    (void)lb;
    AppUI *ui = (AppUI *)data;
    if (row == NULL) return;
    int id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "id_item"));
    Salle *liste = salle_lister(ui->db, 0);
    for (Salle *s = liste; s != NULL; s = s->suivant) {
        if (s->id == id) {
            ui->sal_id_sel = s->id;
            gtk_editable_set_text(GTK_EDITABLE(ui->sal_nom), s->nom);
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->sal_capacite), s->capacite);
            gtk_check_button_set_active(GTK_CHECK_BUTTON(ui->sal_dispo), s->disponible);
            rafraichir_examens_salle(ui, s->id);
            afficher_msg(ui->sal_msg, NULL, 0);
            break;
        }
    }
    salle_liberer_liste(liste);
}

static void on_sal_ajouter(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    Salle s;
    memset(&s, 0, sizeof(s));
    copier_str(s.nom, gtk_editable_get_text(GTK_EDITABLE(ui->sal_nom)), MAX_SALLE);
    s.capacite   = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->sal_capacite));
    s.disponible = gtk_check_button_get_active(GTK_CHECK_BUTTON(ui->sal_dispo));

    char err[256];
    if (salle_ajouter(ui->db, &s, err, sizeof(err)) > 0) {
        afficher_msg(ui->sal_msg, "Salle ajoutee.", 0);
        ui->sal_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->sal_nom), "");
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->sal_msg, err, 1);
    }
}

static void on_sal_modifier(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->sal_id_sel <= 0) {
        afficher_msg(ui->sal_msg, "Selectionnez une salle.", 1);
        return;
    }
    Salle s;
    memset(&s, 0, sizeof(s));
    s.id = ui->sal_id_sel;
    copier_str(s.nom, gtk_editable_get_text(GTK_EDITABLE(ui->sal_nom)), MAX_SALLE);
    s.capacite   = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->sal_capacite));
    s.disponible = gtk_check_button_get_active(GTK_CHECK_BUTTON(ui->sal_dispo));

    char err[256];
    if (salle_modifier(ui->db, &s, err, sizeof(err))) {
        afficher_msg(ui->sal_msg, "Salle modifiee.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->sal_msg, err, 1);
    }
}

static void on_sal_supprimer(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->sal_id_sel <= 0) {
        afficher_msg(ui->sal_msg, "Selectionnez une salle.", 1);
        return;
    }
    char err[256];
    if (salle_supprimer(ui->db, ui->sal_id_sel, err, sizeof(err))) {
        afficher_msg(ui->sal_msg, "Salle supprimee.", 0);
        ui->sal_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->sal_nom), "");
        vider_listbox(ui->sal_examens_liste);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->sal_msg, err, 1);
    }
}

static GtkWidget *creer_page_salles(AppUI *ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_margin_top(root, 18);
    gtk_widget_set_margin_bottom(root, 18);
    gtk_widget_set_margin_start(root, 22);
    gtk_widget_set_margin_end(root, 22);

    GtkWidget *gauche = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(gauche, "card");
    gtk_widget_set_hexpand(gauche, TRUE);

    ui->sal_dispo_seulement = gtk_check_button_new_with_label("Afficher uniquement les salles disponibles");
    g_signal_connect(ui->sal_dispo_seulement, "toggled", G_CALLBACK(on_sal_dispo_toggle), ui);
    gtk_box_append(GTK_BOX(gauche), ui->sal_dispo_seulement);

    static const char *COLS[5] = { "ID", "Salle", "Capacite", "Statut", "Examens" };
    static const int W[5]      = { 42, 160, 85, 115, 85 };
    GtkWidget *tbl = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(tbl, TRUE);
    gtk_box_append(GTK_BOX(tbl), creer_entete_tableau(COLS, W, 5));
    gtk_box_append(GTK_BOX(tbl), creer_scroll_tableau(&ui->sal_liste));
    g_signal_connect(ui->sal_liste, "row-selected", G_CALLBACK(on_sal_row_selected), ui);
    gtk_box_append(GTK_BOX(gauche), tbl);

    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(droite, "card");
    gtk_widget_set_size_request(droite, 310, -1);

    GtkWidget *ft = gtk_label_new("Fiche Salle");
    gtk_widget_add_css_class(ft, "section-title");
    gtk_widget_set_halign(ft, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(droite), ft);

    gtk_box_append(GTK_BOX(droite), creer_champ("Nom de la salle", &ui->sal_nom, "ex: Amphi A"));
    GtkWidget *lc = gtk_label_new("Capacite (places)"); gtk_widget_add_css_class(lc, "field-label");
    gtk_widget_set_halign(lc, GTK_ALIGN_START);
    ui->sal_capacite = gtk_spin_button_new_with_range(5, 1000, 5);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->sal_capacite), 40);
    ui->sal_dispo = gtk_check_button_new_with_label("Salle disponible");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(ui->sal_dispo), TRUE);

    gtk_box_append(GTK_BOX(droite), lc);
    gtk_box_append(GTK_BOX(droite), ui->sal_capacite);
    gtk_box_append(GTK_BOX(droite), ui->sal_dispo);

    ui->sal_msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->sal_msg), TRUE);
    gtk_widget_set_visible(ui->sal_msg, FALSE);
    gtk_box_append(GTK_BOX(droite), ui->sal_msg);

    GtkWidget *b1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ba = gtk_button_new_with_label("Ajouter");
    GtkWidget *bm = gtk_button_new_with_label("Modifier");
    gtk_widget_add_css_class(ba, "btn-primary"); gtk_widget_add_css_class(bm, "btn-success");
    gtk_widget_set_hexpand(ba, TRUE); gtk_widget_set_hexpand(bm, TRUE);
    g_signal_connect(ba, "clicked", G_CALLBACK(on_sal_ajouter), ui);
    g_signal_connect(bm, "clicked", G_CALLBACK(on_sal_modifier), ui);
    gtk_box_append(GTK_BOX(b1), ba); gtk_box_append(GTK_BOX(b1), bm);

    GtkWidget *bd = gtk_button_new_with_label("Supprimer la salle");
    gtk_widget_add_css_class(bd, "btn-danger");
    g_signal_connect(bd, "clicked", G_CALLBACK(on_sal_supprimer), ui);

    gtk_box_append(GTK_BOX(droite), b1);
    gtk_box_append(GTK_BOX(droite), bd);

    GtkWidget *lt = gtk_label_new("Examens affectes a cette salle :");
    gtk_widget_add_css_class(lt, "field-label");
    gtk_widget_set_halign(lt, GTK_ALIGN_START);
    gtk_widget_set_margin_top(lt, 8);
    gtk_box_append(GTK_BOX(droite), lt);
    gtk_box_append(GTK_BOX(droite), creer_scroll_tableau(&ui->sal_examens_liste));

    gtk_box_append(GTK_BOX(root), gauche);
    gtk_box_append(GTK_BOX(root), droite);
    return root;
}

/* ------------------------------------------------------------------ */
/*  E. Page Surveillants                                              */
/* ------------------------------------------------------------------ */

static void rafraichir_surveillants(AppUI *ui) {
    vider_listbox(ui->surv_liste);
    const char *rech = gtk_editable_get_text(GTK_EDITABLE(ui->surv_recherche));
    Surveillant *liste = surveillant_lister(ui->db, rech);
    static const int W[5] = { 150, 120, 120, 175, 85 };

    for (Surveillant *s = liste; s != NULL; s = s->suivant) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        char nb_s[16];
        snprintf(nb_s, sizeof(nb_s), "%d", s->nb_surveillances);

        gtk_box_append(GTK_BOX(row), creer_cellule(s->code,   W[0], 1));
        gtk_box_append(GTK_BOX(row), creer_cellule(s->nom,    W[1], 1));
        gtk_box_append(GTK_BOX(row), creer_cellule(s->prenom, W[2], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(s->email,  W[3], 0));
        gtk_box_append(GTK_BOX(row), creer_cellule(nb_s,      W[4], 1));

        GtkWidget *lb_row = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(lb_row), row);
        g_object_set_data(G_OBJECT(lb_row), "id_item", GINT_TO_POINTER(s->id));
        gtk_list_box_append(GTK_LIST_BOX(ui->surv_liste), lb_row);
    }
    surveillant_liberer_liste(liste);
}

static void on_surv_search(GtkEditable *e, gpointer d) { (void)e; rafraichir_surveillants((AppUI *)d); }

static void on_surv_row_selected(GtkListBox *lb, GtkListBoxRow *row, gpointer data) {
    (void)lb;
    AppUI *ui = (AppUI *)data;
    if (row == NULL) return;
    int id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "id_item"));
    Surveillant *liste = surveillant_lister(ui->db, NULL);
    for (Surveillant *s = liste; s != NULL; s = s->suivant) {
        if (s->id == id) {
            ui->surv_id_sel = s->id;
            gtk_editable_set_text(GTK_EDITABLE(ui->surv_nom),    s->nom);
            gtk_editable_set_text(GTK_EDITABLE(ui->surv_prenom), s->prenom);
            gtk_editable_set_text(GTK_EDITABLE(ui->surv_email),  s->email);
            afficher_msg(ui->surv_msg, NULL, 0);
            break;
        }
    }
    surveillant_liberer_liste(liste);
}

static void on_surv_ajouter(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    Surveillant s;
    memset(&s, 0, sizeof(s));
    copier_str(s.nom,    gtk_editable_get_text(GTK_EDITABLE(ui->surv_nom)),    MAX_NOM);
    copier_str(s.prenom, gtk_editable_get_text(GTK_EDITABLE(ui->surv_prenom)), MAX_NOM);
    copier_str(s.email,  gtk_editable_get_text(GTK_EDITABLE(ui->surv_email)),  MAX_EMAIL);

    char err[256];
    if (surveillant_ajouter(ui->db, &s, err, sizeof(err)) > 0) {
        afficher_msg(ui->surv_msg, "Surveillant ajoute.", 0);
        ui->surv_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->surv_nom),    "");
        gtk_editable_set_text(GTK_EDITABLE(ui->surv_prenom), "");
        gtk_editable_set_text(GTK_EDITABLE(ui->surv_email),  "");
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->surv_msg, err, 1);
    }
}

static void on_surv_modifier(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->surv_id_sel <= 0) {
        afficher_msg(ui->surv_msg, "Selectionnez un surveillant.", 1);
        return;
    }
    Surveillant s;
    memset(&s, 0, sizeof(s));
    s.id = ui->surv_id_sel;
    copier_str(s.nom,    gtk_editable_get_text(GTK_EDITABLE(ui->surv_nom)),    MAX_NOM);
    copier_str(s.prenom, gtk_editable_get_text(GTK_EDITABLE(ui->surv_prenom)), MAX_NOM);
    copier_str(s.email,  gtk_editable_get_text(GTK_EDITABLE(ui->surv_email)),  MAX_EMAIL);

    char err[256];
    if (surveillant_modifier(ui->db, &s, err, sizeof(err))) {
        afficher_msg(ui->surv_msg, "Surveillant modifie.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->surv_msg, err, 1);
    }
}

static void on_surv_supprimer(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->surv_id_sel <= 0) {
        afficher_msg(ui->surv_msg, "Selectionnez un surveillant.", 1);
        return;
    }
    if (surveillant_supprimer(ui->db, ui->surv_id_sel)) {
        afficher_msg(ui->surv_msg, "Surveillant supprime.", 0);
        ui->surv_id_sel = 0;
        gtk_editable_set_text(GTK_EDITABLE(ui->surv_nom),    "");
        gtk_editable_set_text(GTK_EDITABLE(ui->surv_prenom), "");
        gtk_editable_set_text(GTK_EDITABLE(ui->surv_email),  "");
        interface_rafraichir_tout(ui);
    }
}

static GtkWidget *creer_page_surveillants(AppUI *ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_margin_top(root, 18);
    gtk_widget_set_margin_bottom(root, 18);
    gtk_widget_set_margin_start(root, 22);
    gtk_widget_set_margin_end(root, 22);

    GtkWidget *gauche = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(gauche, "card");
    gtk_widget_set_hexpand(gauche, TRUE);

    ui->surv_recherche = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->surv_recherche), "Rechercher un surveillant...");
    g_signal_connect(ui->surv_recherche, "changed", G_CALLBACK(on_surv_search), ui);
    gtk_box_append(GTK_BOX(gauche), ui->surv_recherche);

    static const char *COLS[5] = { "Code / ID", "Nom", "Prenom", "Email", "Surveillances" };
    static const int W[5]      = { 150, 120, 120, 175, 85 };
    GtkWidget *tbl = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(tbl, TRUE);
    gtk_box_append(GTK_BOX(tbl), creer_entete_tableau(COLS, W, 5));
    gtk_box_append(GTK_BOX(tbl), creer_scroll_tableau(&ui->surv_liste));
    g_signal_connect(ui->surv_liste, "row-selected", G_CALLBACK(on_surv_row_selected), ui);
    gtk_box_append(GTK_BOX(gauche), tbl);

    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(droite, "card");
    gtk_widget_set_size_request(droite, 300, -1);

    GtkWidget *ft = gtk_label_new("Fiche Surveillant");
    gtk_widget_add_css_class(ft, "section-title");
    gtk_widget_set_halign(ft, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(droite), ft);

    gtk_box_append(GTK_BOX(droite), creer_champ("Nom",    &ui->surv_nom,    "Nom"));
    gtk_box_append(GTK_BOX(droite), creer_champ("Prenom", &ui->surv_prenom, "Prenom"));
    gtk_box_append(GTK_BOX(droite), creer_champ("Email",  &ui->surv_email,  "nom@ensah.ma"));

    ui->surv_msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->surv_msg), TRUE);
    gtk_widget_set_visible(ui->surv_msg, FALSE);
    gtk_box_append(GTK_BOX(droite), ui->surv_msg);

    GtkWidget *b1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ba = gtk_button_new_with_label("Ajouter");
    GtkWidget *bm = gtk_button_new_with_label("Modifier");
    gtk_widget_add_css_class(ba, "btn-primary"); gtk_widget_add_css_class(bm, "btn-success");
    gtk_widget_set_hexpand(ba, TRUE); gtk_widget_set_hexpand(bm, TRUE);
    g_signal_connect(ba, "clicked", G_CALLBACK(on_surv_ajouter), ui);
    g_signal_connect(bm, "clicked", G_CALLBACK(on_surv_modifier), ui);
    gtk_box_append(GTK_BOX(b1), ba); gtk_box_append(GTK_BOX(b1), bm);

    GtkWidget *bd = gtk_button_new_with_label("Supprimer");
    gtk_widget_add_css_class(bd, "btn-danger");
    g_signal_connect(bd, "clicked", G_CALLBACK(on_surv_supprimer), ui);

    gtk_box_append(GTK_BOX(droite), b1);
    gtk_box_append(GTK_BOX(droite), bd);

    gtk_box_append(GTK_BOX(root), gauche);
    gtk_box_append(GTK_BOX(root), droite);
    return root;
}

/* ------------------------------------------------------------------ */
/*  F. Page Planification des examens + Détecteur de conflits         */
/* ------------------------------------------------------------------ */

static void remplir_selecteurs_planification(AppUI *ui) {
    /* Modules */
    GtkStringList *sl_m = gtk_string_list_new(NULL);
    ui->ex_mod_count = 0;
    Module *mods = module_lister(ui->db, NULL, NULL, 0);
    for (Module *m = mods; m != NULL && ui->ex_mod_count < MAX_UI_ITEMS; m = m->suivant) {
        char lbl[140];
        snprintf(lbl, sizeof(lbl), "%s (%s N%d • %d inscr.)",
                 m->nom, m->filiere, m->niveau, m->nb_inscrits);
        gtk_string_list_append(sl_m, lbl);
        ui->ex_mod_ids[ui->ex_mod_count++] = m->id;
    }
    module_liberer_liste(mods);
    gtk_drop_down_set_model(GTK_DROP_DOWN(ui->ex_combo_module), G_LIST_MODEL(sl_m));
    g_object_unref(sl_m);

    /* Salles */
    GtkStringList *sl_s = gtk_string_list_new(NULL);
    ui->ex_sal_count = 0;
    Salle *sals = salle_lister(ui->db, 0);
    for (Salle *s = sals; s != NULL && ui->ex_sal_count < MAX_UI_ITEMS; s = s->suivant) {
        char lbl[96];
        snprintf(lbl, sizeof(lbl), "%s (%d pl.%s)",
                 s->nom, s->capacite, s->disponible ? "" : " - INDISPO");
        gtk_string_list_append(sl_s, lbl);
        ui->ex_sal_ids[ui->ex_sal_count++] = s->id;
    }
    salle_liberer_liste(sals);
    gtk_drop_down_set_model(GTK_DROP_DOWN(ui->ex_combo_salle), G_LIST_MODEL(sl_s));
    g_object_unref(sl_s);

    /* Surveillants (checkboxes) */
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(ui->ex_surv_box)) != NULL)
        gtk_box_remove(GTK_BOX(ui->ex_surv_box), child);

    ui->ex_surv_count = 0;
    Surveillant *survs = surveillant_lister(ui->db, NULL);
    for (Surveillant *sv = survs; sv != NULL && ui->ex_surv_count < MAX_UI_ITEMS; sv = sv->suivant) {
        char lbl[160];
        snprintf(lbl, sizeof(lbl), "%s %s (%s)", sv->nom, sv->prenom, sv->code);
        GtkWidget *chk = gtk_check_button_new_with_label(lbl);
        ui->ex_surv_ids[ui->ex_surv_count]    = sv->id;
        ui->ex_surv_checks[ui->ex_surv_count] = chk;
        ui->ex_surv_count++;
        gtk_box_append(GTK_BOX(ui->ex_surv_box), chk);
    }
    surveillant_liberer_liste(survs);
}

static void lire_formulaire_examen(AppUI *ui, Examen *ex) {
    memset(ex, 0, sizeof(*ex));
    ex->id = ui->ex_id_sel;

    guint im = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->ex_combo_module));
    if (im < (guint)ui->ex_mod_count) ex->id_module = ui->ex_mod_ids[im];

    guint is = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->ex_combo_salle));
    if (is < (guint)ui->ex_sal_count) ex->id_salle = ui->ex_sal_ids[is];

    copier_str(ex->date_exam,   gtk_editable_get_text(GTK_EDITABLE(ui->ex_date)),  MAX_DATE);
    copier_str(ex->heure_debut, gtk_editable_get_text(GTK_EDITABLE(ui->ex_debut)), MAX_HEURE);
    copier_str(ex->heure_fin,   gtk_editable_get_text(GTK_EDITABLE(ui->ex_fin)),   MAX_HEURE);

    for (int k = 0; k < ui->ex_surv_count && ex->nb_surveillants < MAX_SURV; k++) {
        if (gtk_check_button_get_active(GTK_CHECK_BUTTON(ui->ex_surv_checks[k]))) {
            ex->ids_surveillants[ex->nb_surveillants++] = ui->ex_surv_ids[k];
        }
    }
}

typedef struct EdtCardCtx {
    AppUI *ui;
    int    id_examen;
} EdtCardCtx;

static void free_edt_ctx(gpointer data, GClosure *c) { (void)c; g_free(data); }

static void selectionner_examen_par_id(AppUI *ui, int id);

static void on_edt_card_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    EdtCardCtx *ctx = (EdtCardCtx *)data;
    selectionner_examen_par_id(ctx->ui, ctx->id_examen);
}

static void formater_jour_date(const char *iso, char *out, size_t max) {
    static const char *JOURS[8] = { "", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam", "Dim" };
    int y = 0, m = 0, d = 0;
    if (iso != NULL && sscanf(iso, "%d-%d-%d", &y, &m, &d) == 3 &&
        g_date_valid_dmy((GDateDay)d, (GDateMonth)m, (GDateYear)y)) {
        GDate *gd = g_date_new_dmy((GDateDay)d, (GDateMonth)m, (GDateYear)y);
        GDateWeekday wd = g_date_get_weekday(gd);
        const char *j = (wd >= 1 && wd <= 7) ? JOURS[wd] : "";
        snprintf(out, max, "%s %02d/%02d/%04d", j, d, m, y);
        g_date_free(gd);
    } else {
        copier_str(out, iso ? iso : "", max);
    }
}

static const char *classe_css_filiere(const char *filiere) {
    if (filiere == NULL) return "";
    if (strcmp(filiere, "GI")   == 0) return "edt-fil-GI";
    if (strcmp(filiere, "ID")   == 0) return "edt-fil-ID";
    if (strcmp(filiere, "TDIA") == 0) return "edt-fil-TDIA";
    if (strcmp(filiere, "GC")   == 0) return "edt-fil-GC";
    if (strcmp(filiere, "GEER") == 0) return "edt-fil-GEER";
    if (strcmp(filiere, "GEE")  == 0) return "edt-fil-GEE";
    if (strcmp(filiere, "GM")   == 0) return "edt-fil-GM";
    return "";
}

static Examen *filtrer_examens_filiere(sqlite3 *db, FiltrePeriode per,
                                       const char *dref, const char *filiere) {
    Examen *brut = examen_lister(db, per, dref);
    if (filiere == NULL || filiere[0] == '\0' || strcmp(filiere, "Toutes") == 0)
        return brut;

    Examen *tete = NULL, *fin = NULL, *cur = brut;
    while (cur != NULL) {
        Examen *suiv = cur->suivant;
        cur->suivant = NULL;
        if (strcmp(cur->filiere, filiere) == 0) {
            if (tete == NULL) { tete = cur; fin = cur; }
            else { fin->suivant = cur; fin = cur; }
        } else {
            free(cur);
        }
        cur = suiv;
    }
    return tete;
}

static GtkWidget *construire_grille_filiere(Examen *liste, const char *code_fil,
                                            AppUI *ui, int cliquable, int *nb_out) {
    char dates[64][MAX_DATE];
    int nb_dates = 0;
    char creneaux[64][24];
    int nb_creneaux = 0;
    int total_ex = 0;

    for (Examen *ex = liste; ex != NULL; ex = ex->suivant) {
        if (strcmp(ex->filiere, code_fil) != 0) continue;
        total_ex++;

        int d_ok = 0;
        for (int i = 0; i < nb_dates; i++) {
            if (strcmp(dates[i], ex->date_exam) == 0) { d_ok = 1; break; }
        }
        if (!d_ok && nb_dates < 64) copier_str(dates[nb_dates++], ex->date_exam, MAX_DATE);

        char hor[24];
        snprintf(hor, sizeof(hor), "%s - %s", ex->heure_debut, ex->heure_fin);
        int c_ok = 0;
        for (int i = 0; i < nb_creneaux; i++) {
            if (strcmp(creneaux[i], hor) == 0) { c_ok = 1; break; }
        }
        if (!c_ok && nb_creneaux < 64) copier_str(creneaux[nb_creneaux++], hor, 24);
    }

    if (nb_out != NULL) *nb_out = total_ex;
    if (total_ex == 0) return NULL;

    /* Trier les créneaux chronologiquement (HH:MM - HH:MM) */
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

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_widget_set_valign(grid, GTK_ALIGN_START);
    gtk_widget_set_vexpand(grid, FALSE);

    GtkWidget *coin = gtk_label_new("Creneau \\ Date");
    gtk_widget_add_css_class(coin, "edt-corner");
    gtk_widget_set_size_request(coin, 114, -1);
    gtk_grid_attach(GTK_GRID(grid), coin, 0, 0, 1, 1);

    for (int d = 0; d < nb_dates; d++) {
        char d_lbl[32];
        formater_jour_date(dates[d], d_lbl, sizeof(d_lbl));
        GtkWidget *hd = gtk_label_new(d_lbl);
        gtk_widget_add_css_class(hd, "edt-col-head");
        gtk_widget_set_size_request(hd, 195, -1);
        gtk_widget_set_hexpand(hd, TRUE);
        gtk_grid_attach(GTK_GRID(grid), hd, d + 1, 0, 1, 1);
    }

    for (int c = 0; c < nb_creneaux; c++) {
        GtkWidget *hc = gtk_label_new(creneaux[c]);
        gtk_widget_add_css_class(hc, "edt-row-head");
        gtk_widget_set_size_request(hc, 114, -1);
        gtk_widget_set_vexpand(hc, FALSE);
        gtk_grid_attach(GTK_GRID(grid), hc, 0, c + 1, 1, 1);

        for (int d = 0; d < nb_dates; d++) {
            GtkWidget *cell = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
            gtk_widget_add_css_class(cell, "edt-cell");
            gtk_widget_set_size_request(cell, 195, -1);
            gtk_widget_set_hexpand(cell, TRUE);
            gtk_widget_set_vexpand(cell, FALSE);

            int nb_dans_cell = 0;
            for (Examen *ex = liste; ex != NULL; ex = ex->suivant) {
                if (strcmp(ex->filiere, code_fil) != 0) continue;
                char hor[24];
                snprintf(hor, sizeof(hor), "%s - %s", ex->heure_debut, ex->heure_fin);
                if (strcmp(ex->date_exam, dates[d]) != 0 || strcmp(hor, creneaux[c]) != 0)
                    continue;

                GtkWidget *card_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
                GtkWidget *top_row  = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);

                char tag[24], eff[24];
                snprintf(tag, sizeof(tag), "Niveau %d", ex->niveau);
                snprintf(eff, sizeof(eff), "%d/%d pl.", ex->nb_inscrits, ex->capacite_salle);

                GtkWidget *pill = gtk_label_new(tag);
                gtk_widget_add_css_class(pill, "edt-pill");
                GtkWidget *leff = gtk_label_new(eff);
                gtk_widget_add_css_class(leff, "edt-meta");
                gtk_widget_set_hexpand(leff, TRUE);
                gtk_widget_set_halign(leff, GTK_ALIGN_END);
                gtk_box_append(GTK_BOX(top_row), pill);
                gtk_box_append(GTK_BOX(top_row), leff);

                GtkWidget *lmod = gtk_label_new(ex->nom_module);
                gtk_widget_add_css_class(lmod, "edt-mod-title");
                gtk_label_set_xalign(GTK_LABEL(lmod), 0.0f);
                gtk_label_set_wrap(GTK_LABEL(lmod), TRUE);

                char infos[240];
                snprintf(infos, sizeof(infos), "Salle : %s\nSurv. : %s",
                         ex->nom_salle, ex->noms_surveillants);
                GtkWidget *linf = gtk_label_new(infos);
                gtk_widget_add_css_class(linf, "edt-meta");
                gtk_label_set_xalign(GTK_LABEL(linf), 0.0f);
                gtk_label_set_wrap(GTK_LABEL(linf), TRUE);

                gtk_box_append(GTK_BOX(card_box), top_row);
                gtk_box_append(GTK_BOX(card_box), lmod);
                gtk_box_append(GTK_BOX(card_box), linf);

                if (cliquable) {
                    GtkWidget *btn = gtk_button_new();
                    gtk_widget_add_css_class(btn, "edt-exam-card");
                    const char *cfil = classe_css_filiere(ex->filiere);
                    if (cfil[0] != '\0') gtk_widget_add_css_class(btn, cfil);
                    if (ui != NULL && ex->id == ui->ex_id_sel)
                        gtk_widget_add_css_class(btn, "selected");
                    gtk_button_set_child(GTK_BUTTON(btn), card_box);

                    EdtCardCtx *ctx = g_new(EdtCardCtx, 1);
                    ctx->ui = ui; ctx->id_examen = ex->id;
                    g_signal_connect_data(btn, "clicked", G_CALLBACK(on_edt_card_clicked),
                                          ctx, free_edt_ctx, 0);
                    gtk_box_append(GTK_BOX(cell), btn);
                } else {
                    gtk_widget_add_css_class(card_box, "edt-exam-card");
                    const char *cfil = classe_css_filiere(ex->filiere);
                    if (cfil[0] != '\0') gtk_widget_add_css_class(card_box, cfil);
                    gtk_box_append(GTK_BOX(cell), card_box);
                }
                nb_dans_cell++;
            }

            if (nb_dans_cell == 0) {
                gtk_widget_add_css_class(cell, "edt-cell-empty");
                GtkWidget *libre = gtk_label_new("Libre");
                gtk_widget_add_css_class(libre, "muted");
                gtk_widget_set_halign(libre, GTK_ALIGN_CENTER);
                gtk_widget_set_valign(libre, GTK_ALIGN_CENTER);
                gtk_widget_set_margin_top(libre, 14);
                gtk_widget_set_margin_bottom(libre, 14);
                gtk_box_append(GTK_BOX(cell), libre);
            }

            gtk_grid_attach(GTK_GRID(grid), cell, d + 1, c + 1, 1, 1);
        }
    }
    return grid;
}

static void remplir_emploi_du_temps(GtkWidget *scroll, Examen *liste,
                                    const char *filtre_filiere,
                                    AppUI *ui, int cliquable) {
    if (scroll == NULL || ui == NULL) return;

    GtkWidget *pile = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_valign(pile, GTK_ALIGN_START);
    gtk_widget_set_vexpand(pile, FALSE);
    gtk_widget_set_margin_top(pile, 6);
    gtk_widget_set_margin_bottom(pile, 12);
    gtk_widget_set_margin_start(pile, 4);
    gtk_widget_set_margin_end(pile, 8);

    Filiere *fils = filiere_lister(ui->db, 0);
    int sections_ajoutees = 0;

    for (Filiere *f = fils; f != NULL; f = f->suivant) {
        if (filtre_filiere != NULL && strcmp(filtre_filiere, "Toutes") != 0 &&
            strcmp(f->code, filtre_filiere) != 0)
            continue;

        GtkWidget *sec = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
        gtk_widget_add_css_class(sec, "edt-fil-section");
        gtk_widget_set_valign(sec, GTK_ALIGN_START);
        gtk_widget_set_vexpand(sec, FALSE);

        int nb_ex = 0;
        GtkWidget *grid = construire_grille_filiere(liste, f->code, ui, cliquable, &nb_ex);

        /* En-tête de la filière */
        GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *badge = gtk_label_new(f->code);
        gtk_widget_add_css_class(badge, "filiere-code");

        char titre_f[140], cnt_f[40];
        snprintf(titre_f, sizeof(titre_f), "Emploi du temps — %s", f->nom_complet);
        snprintf(cnt_f, sizeof(cnt_f), "%d examen%s", nb_ex, nb_ex > 1 ? "s" : "");

        GtkWidget *ltit = gtk_label_new(titre_f);
        gtk_widget_add_css_class(ltit, "section-title");
        gtk_widget_set_hexpand(ltit, TRUE);
        gtk_widget_set_halign(ltit, GTK_ALIGN_START);

        GtkWidget *lcnt = gtk_label_new(cnt_f);
        gtk_widget_add_css_class(lcnt, "badge-status");

        gtk_box_append(GTK_BOX(hdr), badge);
        gtk_box_append(GTK_BOX(hdr), ltit);
        gtk_box_append(GTK_BOX(hdr), lcnt);
        gtk_box_append(GTK_BOX(sec), hdr);

        if (grid != NULL) {
            GtkWidget *hscroll = gtk_scrolled_window_new();
            gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(hscroll),
                                           GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
            gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(hscroll), TRUE);
            gtk_widget_set_vexpand(hscroll, FALSE);
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(hscroll), grid);
            gtk_box_append(GTK_BOX(sec), hscroll);
        } else {
            GtkWidget *vide = gtk_label_new("Aucun examen programme pour cette filiere sur la periode.");
            gtk_widget_add_css_class(vide, "muted");
            gtk_widget_set_halign(vide, GTK_ALIGN_START);
            gtk_box_append(GTK_BOX(sec), vide);
        }

        gtk_box_append(GTK_BOX(pile), sec);
        sections_ajoutees++;
    }
    filiere_liberer_liste(fils);

    if (sections_ajoutees == 0) {
        GtkWidget *vide = gtk_label_new("Aucune filiere a afficher.");
        gtk_widget_add_css_class(vide, "muted");
        gtk_box_append(GTK_BOX(pile), vide);
    }

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), pile);
}

static const char *lire_filtre_filiere(GtkWidget *dropdown) {
    if (dropdown == NULL) return "Toutes";
    guint idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(dropdown));
    return (idx < 8) ? FILIERES_FILTRE[idx] : "Toutes";
}

static void rafraichir_planification(AppUI *ui) {
    remplir_selecteurs_planification(ui);
    guint p_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->ex_periode));
    const char *dref = gtk_editable_get_text(GTK_EDITABLE(ui->ex_date_ref));
    const char *fil  = lire_filtre_filiere(ui->ex_filtre_filiere);
    Examen *liste = filtrer_examens_filiere(ui->db, (FiltrePeriode)p_idx, dref, fil);
    remplir_emploi_du_temps(ui->ex_edt_scroll, liste, fil, ui, 1);
    examen_liberer_liste(liste);
}

static void on_ex_filtre(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p;
    AppUI *ui = (AppUI *)d;
    guint p_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(ui->ex_periode));
    const char *dref = gtk_editable_get_text(GTK_EDITABLE(ui->ex_date_ref));
    const char *fil  = lire_filtre_filiere(ui->ex_filtre_filiere);
    Examen *liste = filtrer_examens_filiere(ui->db, (FiltrePeriode)p_idx, dref, fil);
    remplir_emploi_du_temps(ui->ex_edt_scroll, liste, fil, ui, 1);
    examen_liberer_liste(liste);
}
static void on_ex_date_ref_change(GtkEditable *e, gpointer d) {
    (void)e;
    on_ex_filtre(NULL, NULL, d);
}

static void selectionner_examen_par_id(AppUI *ui, int id) {
    Examen *liste = examen_lister(ui->db, PERIODE_TOUT, NULL);
    for (Examen *ex = liste; ex != NULL; ex = ex->suivant) {
        if (ex->id == id) {
            ui->ex_id_sel = ex->id;
            for (int i = 0; i < ui->ex_mod_count; i++)
                if (ui->ex_mod_ids[i] == ex->id_module)
                    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->ex_combo_module), (guint)i);
            for (int i = 0; i < ui->ex_sal_count; i++)
                if (ui->ex_sal_ids[i] == ex->id_salle)
                    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui->ex_combo_salle), (guint)i);
            gtk_editable_set_text(GTK_EDITABLE(ui->ex_date),  ex->date_exam);
            gtk_editable_set_text(GTK_EDITABLE(ui->ex_debut), ex->heure_debut);
            gtk_editable_set_text(GTK_EDITABLE(ui->ex_fin),   ex->heure_fin);

            for (int k = 0; k < ui->ex_surv_count; k++) {
                int coche = 0;
                for (int s = 0; s < ex->nb_surveillants; s++)
                    if (ex->ids_surveillants[s] == ui->ex_surv_ids[k]) { coche = 1; break; }
                gtk_check_button_set_active(GTK_CHECK_BUTTON(ui->ex_surv_checks[k]), coche);
            }
            afficher_msg(ui->ex_conflit_lbl, NULL, 0);
            break;
        }
    }
    examen_liberer_liste(liste);
    on_ex_filtre(NULL, NULL, ui);
}

static void on_calendrier_day(GtkCalendar *cal, gpointer data) {
    AppUI *ui = (AppUI *)data;
    GDateTime *dt = gtk_calendar_get_date(cal);
    if (dt != NULL) {
        char *str = g_date_time_format(dt, "%Y-%m-%d");
        gtk_editable_set_text(GTK_EDITABLE(ui->ex_date), str);
        g_free(str);
        g_date_time_unref(dt);
    }
}

static void on_verifier_conflits(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    Examen ex;
    lire_formulaire_examen(ui, &ex);
    char rapport[1024];
    int n = examen_verifier_conflits(ui->db, &ex, ui->ex_id_sel > 0 ? ui->ex_id_sel : -1,
                                     rapport, sizeof(rapport));
    if (n == 0)
        afficher_msg(ui->ex_conflit_lbl, "Aucun conflit detecte — creneau valide.", 0);
    else
        afficher_msg(ui->ex_conflit_lbl, rapport, 1);
}

static void on_ex_ajouter(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    Examen ex;
    lire_formulaire_examen(ui, &ex);
    char rapport[1024];
    if (examen_ajouter(ui->db, &ex, rapport, sizeof(rapport)) > 0) {
        ui->ex_id_sel = 0;
        afficher_msg(ui->ex_conflit_lbl, "Examen programme sans conflit.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->ex_conflit_lbl, rapport, 1);
        afficher_alerte(ui, "Conflit de planification detecte", rapport);
    }
}

static void on_ex_modifier(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->ex_id_sel <= 0) {
        afficher_msg(ui->ex_conflit_lbl, "Selectionnez un examen dans le planning.", 1);
        return;
    }
    Examen ex;
    lire_formulaire_examen(ui, &ex);
    char rapport[1024];
    if (examen_modifier(ui->db, &ex, rapport, sizeof(rapport))) {
        afficher_msg(ui->ex_conflit_lbl, "Examen modifie sans conflit.", 0);
        interface_rafraichir_tout(ui);
    } else {
        afficher_msg(ui->ex_conflit_lbl, rapport, 1);
        afficher_alerte(ui, "Conflit detecte lors de la modification", rapport);
    }
}

static void on_ex_supprimer(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    if (ui->ex_id_sel <= 0) {
        afficher_msg(ui->ex_conflit_lbl, "Selectionnez un examen a supprimer.", 1);
        return;
    }
    if (examen_supprimer(ui->db, ui->ex_id_sel)) {
        ui->ex_id_sel = 0;
        afficher_msg(ui->ex_conflit_lbl, "Examen supprime.", 0);
        interface_rafraichir_tout(ui);
    }
}

static GtkWidget *creer_page_planification(AppUI *ui) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_margin_top(root, 18);
    gtk_widget_set_margin_bottom(root, 18);
    gtk_widget_set_margin_start(root, 22);
    gtk_widget_set_margin_end(root, 22);

    /* Formulaire à gauche */
    GtkWidget *gauche_sc = gtk_scrolled_window_new();
    gtk_widget_set_size_request(gauche_sc, 355, -1);
    GtkWidget *form = gtk_box_new(GTK_ORIENTATION_VERTICAL, 9);
    gtk_widget_add_css_class(form, "card");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(gauche_sc), form);

    GtkWidget *ft = gtk_label_new("Programmer un examen");
    gtk_widget_add_css_class(ft, "section-title");
    gtk_widget_set_halign(ft, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(form), ft);

    GtkWidget *lm = gtk_label_new("Module"); gtk_widget_add_css_class(lm, "field-label");
    gtk_widget_set_halign(lm, GTK_ALIGN_START);
    ui->ex_combo_module = gtk_drop_down_new(NULL, NULL);
    gtk_box_append(GTK_BOX(form), lm);
    gtk_box_append(GTK_BOX(form), ui->ex_combo_module);

    /* Date + popover calendrier */
    GtkWidget *ld = gtk_label_new("Date (AAAA-MM-JJ)"); gtk_widget_add_css_class(ld, "field-label");
    gtk_widget_set_halign(ld, GTK_ALIGN_START);
    GtkWidget *date_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    ui->ex_date = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(ui->ex_date), "2027-01-12");
    gtk_widget_set_hexpand(ui->ex_date, TRUE);

    GtkWidget *cal_btn = gtk_menu_button_new();
    gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(cal_btn), "x-office-calendar-symbolic");
    GtkWidget *pop = gtk_popover_new();
    GtkWidget *cal = gtk_calendar_new();
    g_signal_connect(cal, "day-selected", G_CALLBACK(on_calendrier_day), ui);
    gtk_popover_set_child(GTK_POPOVER(pop), cal);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(cal_btn), pop);
    gtk_box_append(GTK_BOX(date_row), ui->ex_date);
    gtk_box_append(GTK_BOX(date_row), cal_btn);
    gtk_box_append(GTK_BOX(form), ld);
    gtk_box_append(GTK_BOX(form), date_row);

    /* Heures */
    GtkWidget *h_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(h_row), creer_champ("Debut (HH:MM)", &ui->ex_debut, "08:30"));
    gtk_box_append(GTK_BOX(h_row), creer_champ("Fin (HH:MM)",   &ui->ex_fin,   "10:30"));
    gtk_editable_set_text(GTK_EDITABLE(ui->ex_debut), "08:30");
    gtk_editable_set_text(GTK_EDITABLE(ui->ex_fin),   "10:30");
    gtk_box_append(GTK_BOX(form), h_row);

    GtkWidget *ls = gtk_label_new("Salle"); gtk_widget_add_css_class(ls, "field-label");
    gtk_widget_set_halign(ls, GTK_ALIGN_START);
    ui->ex_combo_salle = gtk_drop_down_new(NULL, NULL);
    gtk_box_append(GTK_BOX(form), ls);
    gtk_box_append(GTK_BOX(form), ui->ex_combo_salle);

    GtkWidget *lsv = gtk_label_new("Surveillants (max 4)"); gtk_widget_add_css_class(lsv, "field-label");
    gtk_widget_set_halign(lsv, GTK_ALIGN_START);
    GtkWidget *surv_sc = gtk_scrolled_window_new();
    gtk_widget_set_size_request(surv_sc, -1, 105);
    ui->ex_surv_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(surv_sc), ui->ex_surv_box);
    gtk_box_append(GTK_BOX(form), lsv);
    gtk_box_append(GTK_BOX(form), surv_sc);

    ui->ex_conflit_lbl = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->ex_conflit_lbl), TRUE);
    gtk_widget_set_visible(ui->ex_conflit_lbl, FALSE);
    gtk_box_append(GTK_BOX(form), ui->ex_conflit_lbl);

    GtkWidget *bv = gtk_button_new_with_label("Verifier les conflits");
    gtk_widget_add_css_class(bv, "btn-secondary");
    g_signal_connect(bv, "clicked", G_CALLBACK(on_verifier_conflits), ui);
    gtk_box_append(GTK_BOX(form), bv);

    GtkWidget *b1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ba = gtk_button_new_with_label("Programmer");
    GtkWidget *bm = gtk_button_new_with_label("Modifier");
    gtk_widget_add_css_class(ba, "btn-primary"); gtk_widget_add_css_class(bm, "btn-success");
    gtk_widget_set_hexpand(ba, TRUE); gtk_widget_set_hexpand(bm, TRUE);
    g_signal_connect(ba, "clicked", G_CALLBACK(on_ex_ajouter),  ui);
    g_signal_connect(bm, "clicked", G_CALLBACK(on_ex_modifier), ui);
    gtk_box_append(GTK_BOX(b1), ba); gtk_box_append(GTK_BOX(b1), bm);

    GtkWidget *bd = gtk_button_new_with_label("Supprimer l'examen selectionne");
    gtk_widget_add_css_class(bd, "btn-danger");
    g_signal_connect(bd, "clicked", G_CALLBACK(on_ex_supprimer), ui);
    gtk_box_append(GTK_BOX(form), b1);
    gtk_box_append(GTK_BOX(form), bd);

    /* Emploi du temps & filtres à droite */
    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(droite, "card");
    gtk_widget_set_hexpand(droite, TRUE);

    GtkWidget *filtres = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *lbl_edt = gtk_label_new("Emploi du temps des examens");
    gtk_widget_add_css_class(lbl_edt, "section-title");
    gtk_widget_set_hexpand(lbl_edt, TRUE);
    gtk_widget_set_halign(lbl_edt, GTK_ALIGN_START);

    ui->ex_filtre_filiere = gtk_drop_down_new_from_strings(FILIERES_FILTRE);
    ui->ex_periode        = gtk_drop_down_new_from_strings(PERIODES_LISTE);
    ui->ex_date_ref       = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(ui->ex_date_ref), "2027-01-12");
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->ex_date_ref), "Date ref (AAAA-MM-JJ)");
    gtk_widget_set_size_request(ui->ex_date_ref, 115, -1);

    g_signal_connect(ui->ex_filtre_filiere, "notify::selected", G_CALLBACK(on_ex_filtre), ui);
    g_signal_connect(ui->ex_periode,        "notify::selected", G_CALLBACK(on_ex_filtre), ui);
    g_signal_connect(ui->ex_date_ref,       "changed",          G_CALLBACK(on_ex_date_ref_change), ui);

    gtk_box_append(GTK_BOX(filtres), lbl_edt);
    gtk_box_append(GTK_BOX(filtres), ui->ex_filtre_filiere);
    gtk_box_append(GTK_BOX(filtres), ui->ex_periode);
    gtk_box_append(GTK_BOX(filtres), ui->ex_date_ref);
    gtk_box_append(GTK_BOX(droite), filtres);

    ui->ex_edt_scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(ui->ex_edt_scroll, TRUE);
    gtk_widget_set_hexpand(ui->ex_edt_scroll, TRUE);
    gtk_box_append(GTK_BOX(droite), ui->ex_edt_scroll);

    gtk_box_append(GTK_BOX(root), gauche_sc);
    gtk_box_append(GTK_BOX(root), droite);
    return root;
}

/* ------------------------------------------------------------------ */
/*  G. Page Génération, Impression & Export CSV / PDF                 */
/* ------------------------------------------------------------------ */

static void rafraichir_generation(AppUI *ui) {
    const char *fil = lire_filtre_filiere(ui->gen_filtre_filiere);
    Examen *liste = filtrer_examens_filiere(ui->db, PERIODE_TOUT, NULL, fil);
    remplir_emploi_du_temps(ui->gen_edt_scroll, liste, fil, ui, 0);
    examen_liberer_liste(liste);
}

static void on_gen_filtre_change(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p;
    rafraichir_generation((AppUI *)d);
}

static void on_generer_auto(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    const char *d = gtk_editable_get_text(GTK_EDITABLE(ui->gen_date_debut));
    int nb_j = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(ui->gen_nb_jours));
    char rapport[1024];
    int n = examen_generer_automatique(ui->db, d, nb_j, rapport, sizeof(rapport));
    afficher_msg(ui->gen_rapport_lbl, rapport, (n == 0 && strstr(rapport, "echec") != NULL));
    interface_rafraichir_tout(ui);
}

typedef struct ExportCtx {
    AppUI *ui;
    int    est_pdf;
} ExportCtx;

static void on_export_save_done(GObject *src, GAsyncResult *res, gpointer data) {
    ExportCtx *ctx = (ExportCtx *)data;
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(src), res, NULL);
    if (file != NULL) {
        char *path = g_file_get_path(file);
        const char *fil = lire_filtre_filiere(ctx->ui->gen_filtre_filiere);
        Examen *liste = filtrer_examens_filiere(ctx->ui->db, PERIODE_TOUT, NULL, fil);
        int ok = ctx->est_pdf
            ? examen_exporter_pdf(liste, path)
            : examen_exporter_csv(liste, path);
        examen_liberer_liste(liste);

        if (ok) {
            char msg[512];
            snprintf(msg, sizeof(msg), "Export %s reussi : %s",
                     ctx->est_pdf ? "PDF" : "CSV", path);
            afficher_msg(ctx->ui->gen_rapport_lbl, msg, 0);
        } else {
            afficher_msg(ctx->ui->gen_rapport_lbl, "Echec de l'ecriture du fichier.", 1);
        }
        g_free(path);
        g_object_unref(file);
    }
    g_free(ctx);
}

static void lancer_dialogue_export(AppUI *ui, int est_pdf) {
    GtkFileDialog *fd = gtk_file_dialog_new();
    gtk_file_dialog_set_title(fd, est_pdf ? "Exporter le planning en PDF" : "Exporter le planning en CSV");
    gtk_file_dialog_set_initial_name(fd, est_pdf ? "planning_examens.pdf" : "planning_examens.csv");

    ExportCtx *ctx = g_new(ExportCtx, 1);
    ctx->ui = ui; ctx->est_pdf = est_pdf;
    gtk_file_dialog_save(fd, GTK_WINDOW(ui->fenetre), NULL, on_export_save_done, ctx);
    g_object_unref(fd);
}

static void on_exporter_csv_btn(GtkButton *b, gpointer d) { (void)b; lancer_dialogue_export((AppUI *)d, 0); }
static void on_exporter_pdf_btn(GtkButton *b, gpointer d) { (void)b; lancer_dialogue_export((AppUI *)d, 1); }

/* Impression native via GtkPrintOperation + Cairo */
typedef struct PrintState {
    Examen *liste;
    int     total_lignes;
    int     lignes_par_page;
} PrintState;

static void on_begin_print(GtkPrintOperation *op, GtkPrintContext *ctx, gpointer data) {
    (void)ctx;
    PrintState *ps = (PrintState *)data;
    int n = 0;
    for (Examen *c = ps->liste; c != NULL; c = c->suivant) n++;
    ps->total_lignes    = n;
    ps->lignes_par_page = 24;
    int pages = (n == 0) ? 1 : (n + ps->lignes_par_page - 1) / ps->lignes_par_page;
    gtk_print_operation_set_n_pages(op, pages);
}

static void on_draw_page(GtkPrintOperation *op, GtkPrintContext *ctx,
                         int page_nr, gpointer data) {
    (void)op;
    PrintState *ps = (PrintState *)data;
    cairo_t *cr = gtk_print_context_get_cairo_context(ctx);
    double w = gtk_print_context_get_width(ctx);

    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 14.0);
    cairo_set_source_rgb(cr, 0.059, 0.090, 0.165); /* #0F172A */
    cairo_move_to(cr, 20, 30);
    cairo_show_text(cr, "PLANNING DES EXAMENS — ENSAH");

    cairo_set_source_rgb(cr, 0.106, 0.310, 0.612); /* #1B4F9C */
    cairo_set_line_width(cr, 1.2);
    cairo_move_to(cr, 20, 38);
    cairo_line_to(cr, w - 20, 38);
    cairo_stroke(cr);

    double y = 55.0;
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, 0.059, 0.090, 0.165); /* #0F172A */
    int idx = 0;
    int start = page_nr * ps->lignes_par_page;
    int end   = start + ps->lignes_par_page;

    for (Examen *ex = ps->liste; ex != NULL; ex = ex->suivant, idx++) {
        if (idx < start || idx >= end) continue;
        char ligne[512];
        snprintf(ligne, sizeof(ligne), "%s  %s-%s  |  %s (%s N%d)  |  %s  |  %s",
                 ex->date_exam, ex->heure_debut, ex->heure_fin,
                 ex->nom_module, ex->filiere, ex->niveau,
                 ex->nom_salle, ex->noms_surveillants);
        cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_move_to(cr, 20, y);
        cairo_show_text(cr, ligne);
        y += 22.0;
    }
}

static void on_imprimer_btn(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    PrintState ps;
    ps.liste = filtrer_examens_filiere(ui->db, PERIODE_TOUT, NULL,
                                       lire_filtre_filiere(ui->gen_filtre_filiere));
    ps.total_lignes = 0;
    ps.lignes_par_page = 24;

    GtkPrintOperation *op = gtk_print_operation_new();
    g_signal_connect(op, "begin-print", G_CALLBACK(on_begin_print), &ps);
    g_signal_connect(op, "draw-page",   G_CALLBACK(on_draw_page),   &ps);

    GError *err = NULL;
    gtk_print_operation_run(op, GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG,
                            GTK_WINDOW(ui->fenetre), &err);
    if (err != NULL) {
        afficher_msg(ui->gen_rapport_lbl, err->message, 1);
        g_error_free(err);
    }
    g_object_unref(op);
    examen_liberer_liste(ps.liste);
}

static GtkWidget *creer_page_generation(AppUI *ui) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_margin_top(box, 18);
    gtk_widget_set_margin_bottom(box, 18);
    gtk_widget_set_margin_start(box, 22);
    gtk_widget_set_margin_end(box, 22);

    /* Barre d'actions génération + filtre filière + impression + export */
    GtkWidget *barre = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(barre, "card");

    ui->gen_date_debut = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(ui->gen_date_debut), "2027-01-12");
    gtk_widget_set_size_request(ui->gen_date_debut, 105, -1);

    ui->gen_nb_jours = gtk_spin_button_new_with_range(1, 30, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->gen_nb_jours), 5);

    ui->gen_filtre_filiere = gtk_drop_down_new_from_strings(FILIERES_FILTRE);
    g_signal_connect(ui->gen_filtre_filiere, "notify::selected", G_CALLBACK(on_gen_filtre_change), ui);

    GtkWidget *b_gen = gtk_button_new_with_label("Generer automatiquement");
    GtkWidget *b_prt = gtk_button_new_with_label("Imprimer");
    GtkWidget *b_csv = gtk_button_new_with_label("Exporter CSV");
    GtkWidget *b_pdf = gtk_button_new_with_label("Exporter PDF");
    gtk_widget_add_css_class(b_gen, "btn-primary");
    gtk_widget_add_css_class(b_prt, "btn-secondary");
    gtk_widget_add_css_class(b_csv, "btn-success");
    gtk_widget_add_css_class(b_pdf, "btn-primary");

    g_signal_connect(b_gen, "clicked", G_CALLBACK(on_generer_auto),     ui);
    g_signal_connect(b_prt, "clicked", G_CALLBACK(on_imprimer_btn),     ui);
    g_signal_connect(b_csv, "clicked", G_CALLBACK(on_exporter_csv_btn), ui);
    g_signal_connect(b_pdf, "clicked", G_CALLBACK(on_exporter_pdf_btn), ui);

    gtk_box_append(GTK_BOX(barre), gtk_label_new("Debut :"));
    gtk_box_append(GTK_BOX(barre), ui->gen_date_debut);
    gtk_box_append(GTK_BOX(barre), gtk_label_new("Jours :"));
    gtk_box_append(GTK_BOX(barre), ui->gen_nb_jours);
    gtk_box_append(GTK_BOX(barre), b_gen);
    gtk_box_append(GTK_BOX(barre), ui->gen_filtre_filiere);
    gtk_box_append(GTK_BOX(barre), b_prt);
    gtk_box_append(GTK_BOX(barre), b_csv);
    gtk_box_append(GTK_BOX(barre), b_pdf);
    gtk_box_append(GTK_BOX(box), barre);

    ui->gen_rapport_lbl = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->gen_rapport_lbl), TRUE);
    gtk_widget_set_visible(ui->gen_rapport_lbl, FALSE);
    gtk_box_append(GTK_BOX(box), ui->gen_rapport_lbl);

    /* Emploi du temps visuel */
    GtkWidget *card_edt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(card_edt, "card");
    gtk_widget_set_vexpand(card_edt, TRUE);

    GtkWidget *tit_edt = gtk_label_new("Emploi du temps des examens (Creneaux x Dates)");
    gtk_widget_add_css_class(tit_edt, "section-title");
    gtk_widget_set_halign(tit_edt, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_edt), tit_edt);

    ui->gen_edt_scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(ui->gen_edt_scroll, TRUE);
    gtk_widget_set_hexpand(ui->gen_edt_scroll, TRUE);
    gtk_box_append(GTK_BOX(card_edt), ui->gen_edt_scroll);
    gtk_box_append(GTK_BOX(box), card_edt);

    return box;
}

/* ------------------------------------------------------------------ */
/*  Authentification, Profil Admin & Déconnexion                      */
/* ------------------------------------------------------------------ */

static void obtenir_exemple_code_surveillant(sqlite3 *db, char *out, size_t max) {
    copier_str(out, "idrissi.karim", max);
    if (db == NULL) return;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db,
            "SELECT COALESCE(NULLIF(code, ''), LOWER(nom || '.' || prenom)) "
            "FROM surveillants ORDER BY id ASC LIMIT 1;",
            -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) {
            const char *c = (const char *)sqlite3_column_text(st, 0);
            if (c != NULL && c[0] != '\0') copier_str(out, c, max);
        }
        sqlite3_finalize(st);
    }
}

static void actualiser_etat_role_login(AppUI *ui) {
    gtk_widget_remove_css_class(ui->login_role_admin,       "active");
    gtk_widget_remove_css_class(ui->login_role_etudiant,    "active");
    gtk_widget_remove_css_class(ui->login_role_surveillant, "active");

    char ex_surv[64];
    obtenir_exemple_code_surveillant(ui->db, ex_surv, sizeof(ex_surv));

    if (ui->login_role_sel == ROLE_ADMIN) {
        gtk_widget_add_css_class(ui->login_role_admin, "active");
        gtk_label_set_text(GTK_LABEL(ui->login_info_role),
            "Portail Administrateur — acces complet (defaut : admin / admin123)");
        if (ui->login_user_lbl)
            gtk_label_set_text(GTK_LABEL(ui->login_user_lbl), "Identifiant");
        if (ui->login_user) {
            gtk_entry_set_placeholder_text(GTK_ENTRY(ui->login_user), "ex: admin");
            const char *cur = gtk_editable_get_text(GTK_EDITABLE(ui->login_user));
            if (cur == NULL || cur[0] == '\0' || strcmp(cur, ex_surv) == 0 || strcmp(cur, "surv1") == 0)
                gtk_editable_set_text(GTK_EDITABLE(ui->login_user), "admin");
        }
    } else if (ui->login_role_sel == ROLE_ETUDIANT) {
        gtk_widget_add_css_class(ui->login_role_etudiant, "active");
        gtk_label_set_text(GTK_LABEL(ui->login_info_role),
            "Espace Etudiant — connectez-vous avec votre CNE (Lettre + 7/8 chiffres, ex: G1300101)");
        if (ui->login_user_lbl)
            gtk_label_set_text(GTK_LABEL(ui->login_user_lbl), "CNE");
        if (ui->login_user) {
            gtk_entry_set_placeholder_text(GTK_ENTRY(ui->login_user), "ex: M1234567");
            const char *cur = gtk_editable_get_text(GTK_EDITABLE(ui->login_user));
            if (cur != NULL && (strcmp(cur, "admin") == 0 || strcmp(cur, ex_surv) == 0 || strcmp(cur, "surv1") == 0))
                gtk_editable_set_text(GTK_EDITABLE(ui->login_user), "");
        }
    } else {
        gtk_widget_add_css_class(ui->login_role_surveillant, "active");
        char info[160], ph[96];
        snprintf(info, sizeof(info),
                 "Espace Surveillant — code nom.prenom ou email (ex: %s / surv123)", ex_surv);
        snprintf(ph, sizeof(ph), "ex: %s", ex_surv);
        gtk_label_set_text(GTK_LABEL(ui->login_info_role), info);
        if (ui->login_user_lbl)
            gtk_label_set_text(GTK_LABEL(ui->login_user_lbl), "Code (nom.prenom) ou Email");
        if (ui->login_user) {
            gtk_entry_set_placeholder_text(GTK_ENTRY(ui->login_user), ph);
            const char *cur = gtk_editable_get_text(GTK_EDITABLE(ui->login_user));
            if (cur == NULL || cur[0] == '\0' || strcmp(cur, "admin") == 0)
                gtk_editable_set_text(GTK_EDITABLE(ui->login_user), ex_surv);
        }
    }
    afficher_msg(ui->login_msg, NULL, 0);
}

static void on_login_role_admin(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    ui->login_role_sel = ROLE_ADMIN;
    actualiser_etat_role_login(ui);
}

static void on_login_role_etudiant(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    ui->login_role_sel = ROLE_ETUDIANT;
    actualiser_etat_role_login(ui);
}

static void on_login_role_surveillant(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    ui->login_role_sel = ROLE_SURVEILLANT;
    actualiser_etat_role_login(ui);
}

static void tenter_connexion(AppUI *ui) {
    const char *user = gtk_editable_get_text(GTK_EDITABLE(ui->login_user));
    const char *pass = gtk_editable_get_text(GTK_EDITABLE(ui->login_pass));
    Utilisateur u;
    char err[256];

    if (!auth_connecter(ui->db, user, pass, &u, err, sizeof(err))) {
        afficher_msg(ui->login_msg, err, 1);
        return;
    }

    if (ui->login_role_sel == ROLE_ETUDIANT) {
        if (u.role != ROLE_ETUDIANT || u.id_etudiant <= 0) {
            afficher_msg(ui->login_msg,
                         "Acces refuse : veuillez saisir un CNE etudiant valide.", 1);
            return;
        }
        ui->utilisateur_courant = u;
        gtk_editable_set_text(GTK_EDITABLE(ui->login_pass), "");
        afficher_msg(ui->login_msg, NULL, 0);
        espace_etudiant_charger_session(ui, &u);
        gtk_stack_set_visible_child_name(GTK_STACK(ui->pile_racine), "student_app");
        return;
    }

    if (ui->login_role_sel == ROLE_SURVEILLANT) {
        if (u.role != ROLE_SURVEILLANT || u.id_surveillant <= 0) {
            afficher_msg(ui->login_msg,
                         "Acces refuse : ce compte n'est pas un compte Surveillant.", 1);
            return;
        }
        ui->utilisateur_courant = u;
        gtk_editable_set_text(GTK_EDITABLE(ui->login_pass), "");
        afficher_msg(ui->login_msg, NULL, 0);
        espace_surveillant_charger_session(ui, &u);
        gtk_stack_set_visible_child_name(GTK_STACK(ui->pile_racine), "surveillant_app");
        return;
    }

    if (u.role != ROLE_ADMIN) {
        afficher_msg(ui->login_msg, "Acces refuse : ce compte n'est pas Administrateur.", 1);
        return;
    }

    ui->utilisateur_courant = u;
    gtk_editable_set_text(GTK_EDITABLE(ui->login_pass), "");
    afficher_msg(ui->login_msg, NULL, 0);

    if (ui->admin_user_lbl != NULL)
        gtk_label_set_text(GTK_LABEL(ui->admin_user_lbl), u.nom_affiche);

    interface_rafraichir_tout(ui);
    interface_aller_page(ui, PAGE_DASHBOARD);
    gtk_stack_set_visible_child_name(GTK_STACK(ui->pile_racine), "admin_app");
}

static void on_login_btn_clicked(GtkButton *b, gpointer data) {
    (void)b;
    tenter_connexion((AppUI *)data);
}

static void on_login_entry_activate(GtkWidget *w, gpointer data) {
    (void)w;
    tenter_connexion((AppUI *)data);
}

static void on_logout_clicked(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;
    memset(&ui->utilisateur_courant, 0, sizeof(ui->utilisateur_courant));
    espace_etudiant_reinitialiser(ui);
    espace_surveillant_reinitialiser(ui);
    gtk_editable_set_text(GTK_EDITABLE(ui->login_pass), "");
    afficher_msg(ui->login_msg, NULL, 0);
    gtk_stack_set_visible_child_name(GTK_STACK(ui->pile_racine), "login");
}

typedef struct PwdDlgCtx {
    AppUI     *ui;
    GtkWidget *win;
    GtkWidget *ancien;
    GtkWidget *nouveau;
    GtkWidget *confirm;
    GtkWidget *msg;
} PwdDlgCtx;

static void on_pwd_win_destroy(GtkWidget *w, gpointer data) {
    (void)w;
    g_free(data);
}

static void on_pwd_valider(GtkButton *b, gpointer data) {
    (void)b;
    PwdDlgCtx *ctx = (PwdDlgCtx *)data;
    const char *a = gtk_editable_get_text(GTK_EDITABLE(ctx->ancien));
    const char *n = gtk_editable_get_text(GTK_EDITABLE(ctx->nouveau));
    const char *c = gtk_editable_get_text(GTK_EDITABLE(ctx->confirm));

    if (strcmp(n, c) != 0) {
        afficher_msg(ctx->msg, "La confirmation ne correspond pas au nouveau mot de passe.", 1);
        return;
    }

    char err[256];
    if (auth_changer_mot_de_passe(ctx->ui->db, ctx->ui->utilisateur_courant.id,
                                  a, n, err, sizeof(err))) {
        afficher_msg(ctx->ui->lbl_import_info, "Mot de passe administrateur mis a jour.", 0);
        gtk_window_close(GTK_WINDOW(ctx->win));
    } else {
        afficher_msg(ctx->msg, err, 1);
    }
}

static void on_changer_mdp_clicked(GtkButton *b, gpointer data) {
    (void)b;
    AppUI *ui = (AppUI *)data;

    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), "Securite — Changer le mot de passe");
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(ui->fenetre));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(win), 380, 290);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(box, 18);
    gtk_widget_set_margin_bottom(box, 18);
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);
    gtk_window_set_child(GTK_WINDOW(win), box);

    PwdDlgCtx *ctx = g_new0(PwdDlgCtx, 1);
    ctx->ui  = ui;
    ctx->win = win;

    GtkWidget *la = gtk_label_new("Ancien mot de passe");
    gtk_widget_add_css_class(la, "field-label"); gtk_widget_set_halign(la, GTK_ALIGN_START);
    ctx->ancien = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(ctx->ancien), TRUE);

    GtkWidget *ln = gtk_label_new("Nouveau mot de passe (min. 4 car.)");
    gtk_widget_add_css_class(ln, "field-label"); gtk_widget_set_halign(ln, GTK_ALIGN_START);
    ctx->nouveau = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(ctx->nouveau), TRUE);

    GtkWidget *lc = gtk_label_new("Confirmer le nouveau mot de passe");
    gtk_widget_add_css_class(lc, "field-label"); gtk_widget_set_halign(lc, GTK_ALIGN_START);
    ctx->confirm = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(ctx->confirm), TRUE);

    ctx->msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ctx->msg), TRUE);
    gtk_widget_set_visible(ctx->msg, FALSE);

    GtkWidget *btn = gtk_button_new_with_label("Enregistrer le mot de passe");
    gtk_widget_add_css_class(btn, "btn-primary");
    g_signal_connect(btn, "clicked", G_CALLBACK(on_pwd_valider), ctx);
    g_signal_connect(win, "destroy", G_CALLBACK(on_pwd_win_destroy), ctx);

    gtk_box_append(GTK_BOX(box), la); gtk_box_append(GTK_BOX(box), ctx->ancien);
    gtk_box_append(GTK_BOX(box), ln); gtk_box_append(GTK_BOX(box), ctx->nouveau);
    gtk_box_append(GTK_BOX(box), lc); gtk_box_append(GTK_BOX(box), ctx->confirm);
    gtk_box_append(GTK_BOX(box), ctx->msg);
    gtk_box_append(GTK_BOX(box), btn);
    gtk_window_present(GTK_WINDOW(win));
}

static GtkWidget *creer_vue_login(AppUI *ui) {
    GtkWidget *overlay = gtk_overlay_new();
    gtk_widget_add_css_class(overlay, "login-bg");
    gtk_widget_set_hexpand(overlay, TRUE);
    gtk_widget_set_vexpand(overlay, TRUE);

    /* Formes géométriques décoratives douces en arrière-plan */
    GtkWidget *deco1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(deco1, "login-deco-circle");
    gtk_widget_set_size_request(deco1, 340, 340);
    gtk_widget_set_halign(deco1, GTK_ALIGN_START);
    gtk_widget_set_valign(deco1, GTK_ALIGN_START);
    gtk_widget_set_margin_start(deco1, -90);
    gtk_widget_set_margin_top(deco1, -80);
    gtk_overlay_set_child(GTK_OVERLAY(overlay), deco1);

    GtkWidget *deco2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(deco2, "login-deco-panel");
    gtk_widget_set_size_request(deco2, 320, 260);
    gtk_widget_set_halign(deco2, GTK_ALIGN_END);
    gtk_widget_set_valign(deco2, GTK_ALIGN_END);
    gtk_widget_set_margin_end(deco2, 50);
    gtk_widget_set_margin_bottom(deco2, 40);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), deco2);

    GtkWidget *carte = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(carte, "login-card");
    gtk_widget_set_size_request(carte, 440, -1);
    gtk_widget_set_halign(carte, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(carte, GTK_ALIGN_CENTER);

    GtkWidget *sub = gtk_label_new("ENSAH • PLANIFEXAMENS PRO");
    gtk_widget_add_css_class(sub, "brand-sub");
    gtk_widget_set_halign(sub, GTK_ALIGN_START);

    GtkWidget *tit = gtk_label_new("Connexion a l'application");
    gtk_widget_add_css_class(tit, "login-title");
    gtk_widget_set_halign(tit, GTK_ALIGN_START);

    /* Sélecteur de profil : Admin / Etudiant / Surveillant */
    GtkWidget *roles_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    ui->login_role_admin       = gtk_button_new_with_label("Administrateur");
    ui->login_role_etudiant    = gtk_button_new_with_label("Etudiant");
    ui->login_role_surveillant = gtk_button_new_with_label("Surveillant");
    gtk_widget_add_css_class(ui->login_role_admin,       "role-pill");
    gtk_widget_add_css_class(ui->login_role_etudiant,    "role-pill");
    gtk_widget_add_css_class(ui->login_role_surveillant, "role-pill");
    gtk_widget_set_hexpand(ui->login_role_admin,       TRUE);
    gtk_widget_set_hexpand(ui->login_role_etudiant,    TRUE);
    gtk_widget_set_hexpand(ui->login_role_surveillant, TRUE);
    g_signal_connect(ui->login_role_admin,       "clicked", G_CALLBACK(on_login_role_admin),       ui);
    g_signal_connect(ui->login_role_etudiant,    "clicked", G_CALLBACK(on_login_role_etudiant),    ui);
    g_signal_connect(ui->login_role_surveillant, "clicked", G_CALLBACK(on_login_role_surveillant), ui);
    gtk_box_append(GTK_BOX(roles_row), ui->login_role_admin);
    gtk_box_append(GTK_BOX(roles_row), ui->login_role_etudiant);
    gtk_box_append(GTK_BOX(roles_row), ui->login_role_surveillant);

    ui->login_info_role = gtk_label_new("");
    gtk_widget_add_css_class(ui->login_info_role, "muted");
    gtk_label_set_wrap(GTK_LABEL(ui->login_info_role), TRUE);
    gtk_widget_set_halign(ui->login_info_role, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(carte), sub);
    gtk_box_append(GTK_BOX(carte), tit);
    gtk_box_append(GTK_BOX(carte), roles_row);
    gtk_box_append(GTK_BOX(carte), ui->login_info_role);

    GtkWidget *user_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    ui->login_user_lbl = gtk_label_new("Identifiant");
    gtk_widget_add_css_class(ui->login_user_lbl, "field-label");
    gtk_widget_set_halign(ui->login_user_lbl, GTK_ALIGN_START);
    ui->login_user = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->login_user), "ex: admin");
    gtk_editable_set_text(GTK_EDITABLE(ui->login_user), "admin");
    gtk_widget_set_hexpand(ui->login_user, TRUE);
    g_signal_connect(ui->login_user, "activate", G_CALLBACK(on_login_entry_activate), ui);
    gtk_box_append(GTK_BOX(user_box), ui->login_user_lbl);
    gtk_box_append(GTK_BOX(user_box), ui->login_user);
    gtk_box_append(GTK_BOX(carte), user_box);

    GtkWidget *lp = gtk_label_new("Mot de passe");
    gtk_widget_add_css_class(lp, "field-label");
    gtk_widget_set_halign(lp, GTK_ALIGN_START);
    ui->login_pass = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(ui->login_pass), TRUE);
    g_signal_connect(ui->login_pass, "activate", G_CALLBACK(on_login_entry_activate), ui);
    gtk_box_append(GTK_BOX(carte), lp);
    gtk_box_append(GTK_BOX(carte), ui->login_pass);

    ui->login_msg = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(ui->login_msg), TRUE);
    gtk_widget_set_visible(ui->login_msg, FALSE);
    gtk_box_append(GTK_BOX(carte), ui->login_msg);

    GtkWidget *b_login = gtk_button_new_with_label("Se connecter");
    gtk_widget_add_css_class(b_login, "btn-primary");
    gtk_widget_set_margin_top(b_login, 4);
    g_signal_connect(b_login, "clicked", G_CALLBACK(on_login_btn_clicked), ui);
    gtk_box_append(GTK_BOX(carte), b_login);

    ui->login_role_sel = ROLE_ADMIN;
    actualiser_etat_role_login(ui);

    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), carte);
    return overlay;
}

/* ------------------------------------------------------------------ */
/*  Navigation latérale & Activation fenêtre principale               */
/* ------------------------------------------------------------------ */

typedef struct NavCtx {
    AppUI *ui;
    PageId page;
} NavCtx;

static void on_nav_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    NavCtx *ctx = (NavCtx *)data;
    interface_aller_page(ctx->ui, ctx->page);
}
static void free_nav_ctx(gpointer data, GClosure *c) { (void)c; g_free(data); }

void interface_aller_page(AppUI *ui, PageId page) {
    if (ui == NULL || page < 0 || page >= 8) return;
    gtk_stack_set_visible_child_name(GTK_STACK(ui->pile_pages), PAGES[page].cle);
    gtk_label_set_text(GTK_LABEL(ui->titre_page),      PAGES[page].titre);
    gtk_label_set_text(GTK_LABEL(ui->sous_titre_page), PAGES[page].sous_titre);
    for (int i = 0; i < 8; i++) {
        if (i == (int)page) gtk_widget_add_css_class(ui->boutons_nav[i], "active");
        else                gtk_widget_remove_css_class(ui->boutons_nav[i], "active");
    }
}

static GtkWidget *creer_sidebar(AppUI *ui) {
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(sidebar, "sidebar");
    gtk_widget_set_size_request(sidebar, 235, -1);

    GtkWidget *brand = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_margin_bottom(brand, 18);
    gtk_widget_set_margin_start(brand, 8);
    GtkWidget *sub = gtk_label_new("ENSAH • C99 + SQLITE");
    gtk_widget_add_css_class(sub, "brand-sub");
    gtk_widget_set_halign(sub, GTK_ALIGN_START);
    GtkWidget *tit = gtk_label_new("PlanifExamens Pro");
    gtk_widget_add_css_class(tit, "brand-title");
    gtk_widget_set_halign(tit, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(brand), sub);
    gtk_box_append(GTK_BOX(brand), tit);
    gtk_box_append(GTK_BOX(sidebar), brand);

    for (int i = 0; i < 8; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "nav-btn");
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        gtk_box_append(GTK_BOX(row), gtk_image_new_from_icon_name(PAGES[i].icone));
        gtk_box_append(GTK_BOX(row), gtk_label_new(PAGES[i].label));
        gtk_button_set_child(GTK_BUTTON(btn), row);

        NavCtx *ctx = g_new(NavCtx, 1);
        ctx->ui = ui; ctx->page = (PageId)i;
        g_signal_connect_data(btn, "clicked", G_CALLBACK(on_nav_clicked), ctx, free_nav_ctx, 0);
        ui->boutons_nav[i] = btn;
        gtk_box_append(GTK_BOX(sidebar), btn);
    }

    /* Espaceur pour pousser le bloc session Admin tout en bas */
    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(sidebar), spacer);

    GtkWidget *u_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_add_css_class(u_box, "sidebar-user");
    GtkWidget *u_role = gtk_label_new("SESSION ADMIN");
    gtk_widget_add_css_class(u_role, "sidebar-user-role");
    gtk_widget_set_halign(u_role, GTK_ALIGN_START);
    ui->admin_user_lbl = gtk_label_new("Administrateur ENSAH");
    gtk_widget_add_css_class(ui->admin_user_lbl, "sidebar-user-name");
    gtk_widget_set_halign(ui->admin_user_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(u_box), u_role);
    gtk_box_append(GTK_BOX(u_box), ui->admin_user_lbl);
    gtk_box_append(GTK_BOX(sidebar), u_box);

    GtkWidget *b_pwd = gtk_button_new_with_label("Changer mot de passe");
    gtk_widget_add_css_class(b_pwd, "btn-logout");
    g_signal_connect(b_pwd, "clicked", G_CALLBACK(on_changer_mdp_clicked), ui);
    gtk_box_append(GTK_BOX(sidebar), b_pwd);

    GtkWidget *b_out = gtk_button_new_with_label("Se deconnecter");
    gtk_widget_add_css_class(b_out, "btn-logout");
    g_signal_connect(b_out, "clicked", G_CALLBACK(on_logout_clicked), ui);
    gtk_box_append(GTK_BOX(sidebar), b_out);

    return sidebar;
}

static GtkWidget *creer_vue_admin(AppUI *ui) {
    GtkWidget *racine = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append(GTK_BOX(racine), creer_sidebar(ui));

    GtkWidget *droite = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(droite, TRUE);
    gtk_box_append(GTK_BOX(racine), droite);

    GtkWidget *topbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(topbar, "topbar");
    GtkWidget *titres = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(titres, TRUE);
    ui->titre_page      = gtk_label_new("");
    ui->sous_titre_page = gtk_label_new("");
    gtk_widget_add_css_class(ui->titre_page, "page-title");
    gtk_widget_add_css_class(ui->sous_titre_page, "page-subtitle");
    gtk_widget_set_halign(ui->titre_page, GTK_ALIGN_START);
    gtk_widget_set_halign(ui->sous_titre_page, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(titres), ui->titre_page);
    gtk_box_append(GTK_BOX(titres), ui->sous_titre_page);

    ui->badge_db = gtk_label_new("Admin • SQLite : data/examens.db");
    gtk_widget_add_css_class(ui->badge_db, "badge-status");
    gtk_widget_set_valign(ui->badge_db, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(topbar), titres);
    gtk_box_append(GTK_BOX(topbar), ui->badge_db);
    gtk_box_append(GTK_BOX(droite), topbar);

    ui->pile_pages = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(ui->pile_pages),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(ui->pile_pages), 180);
    gtk_widget_set_vexpand(ui->pile_pages, TRUE);

    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_dashboard(ui),     PAGES[PAGE_DASHBOARD].cle);
    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_filieres(ui),      PAGES[PAGE_FILIERES].cle);
    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_etudiants(ui),     PAGES[PAGE_ETUDIANTS].cle);
    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_modules(ui),       PAGES[PAGE_MODULES].cle);
    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_salles(ui),        PAGES[PAGE_SALLES].cle);
    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_surveillants(ui),  PAGES[PAGE_SURVEILLANTS].cle);
    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_planification(ui), PAGES[PAGE_PLANIFICATION].cle);
    gtk_stack_add_named(GTK_STACK(ui->pile_pages), creer_page_generation(ui),    PAGES[PAGE_GENERATION].cle);
    gtk_box_append(GTK_BOX(droite), ui->pile_pages);

    return racine;
}

void interface_activer(GtkApplication *app, gpointer user_data) {
    AppUI *ui = (AppUI *)user_data;

    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, CSS_DASHBOARD);
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);

    ui->fenetre = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(ui->fenetre),
                         "PlanifExamens Pro — ENSAH");
    gtk_window_set_default_size(GTK_WINDOW(ui->fenetre), 1280, 800);

    ui->pile_racine = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(ui->pile_racine),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(ui->pile_racine), 200);
    gtk_window_set_child(GTK_WINDOW(ui->fenetre), ui->pile_racine);

    gtk_stack_add_named(GTK_STACK(ui->pile_racine), creer_vue_login(ui), "login");
    gtk_stack_add_named(GTK_STACK(ui->pile_racine), creer_vue_admin(ui), "admin_app");
    gtk_stack_add_named(GTK_STACK(ui->pile_racine),
                        espace_etudiant_creer(ui, G_CALLBACK(on_logout_clicked)),
                        "student_app");
    gtk_stack_add_named(GTK_STACK(ui->pile_racine),
                        espace_surveillant_creer(ui, G_CALLBACK(on_logout_clicked)),
                        "surveillant_app");

    interface_aller_page(ui, PAGE_DASHBOARD);
    gtk_stack_set_visible_child_name(GTK_STACK(ui->pile_racine), "login");
    gtk_window_present(GTK_WINDOW(ui->fenetre));
}
