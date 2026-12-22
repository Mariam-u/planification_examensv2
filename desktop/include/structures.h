/* structures.h — Définitions des entités métier de l'application Desktop C.
 * Alignées avec le projet console ENSAH (Etudiant, Module, Salle, Surveillant, Examen). */
#ifndef STRUCTURES_H
#define STRUCTURES_H

#define MAX_CNE      20
#define MAX_NOM      50
#define MAX_FILIERE  20
#define MAX_MODULE   80
#define MAX_SALLE    40
#define MAX_EMAIL    80
#define MAX_DATE     12   /* YYYY-MM-DD + '\0' */
#define MAX_HEURE     8   /* HH:MM + '\0'      */
#define MAX_SURV      4

/* ------------------------------------------------------------------ */
/*  Étudiant (liste chaînée)                                          */
/* ------------------------------------------------------------------ */
typedef struct Etudiant {
    int  id;
    char cne[MAX_CNE];
    char nom[MAX_NOM];
    char prenom[MAX_NOM];
    char filiere[MAX_FILIERE];
    int  niveau;
    int  est_fictif;        /* 1 = donnée de démo initiale, 0 = réel */
    struct Etudiant *suivant;
} Etudiant;

/* ------------------------------------------------------------------ */
/*  Module (liste chaînée)                                            */
/* ------------------------------------------------------------------ */
typedef struct Module {
    int  id;
    char nom[MAX_MODULE];
    char filiere[MAX_FILIERE];
    int  niveau;
    int  semestre;
    int  duree;             /* durée en minutes */
    int  nb_inscrits;       /* calculé via SQLite */
    struct Module *suivant;
} Module;

/* ------------------------------------------------------------------ */
/*  Salle (liste chaînée)                                             */
/* ------------------------------------------------------------------ */
typedef struct Salle {
    int  id;
    char nom[MAX_SALLE];
    int  capacite;
    int  disponible;        /* 1 = disponible, 0 = indisponible */
    int  nb_examens;        /* nombre d'examens affectés */
    struct Salle *suivant;
} Salle;

/* ------------------------------------------------------------------ */
/*  Surveillant (liste chaînée)                                       */
/* ------------------------------------------------------------------ */
typedef struct Surveillant {
    int  id;
    char code[MAX_NOM];
    char nom[MAX_NOM];
    char prenom[MAX_NOM];
    char email[MAX_EMAIL];
    int  nb_surveillances;  /* calculé via SQLite */
    struct Surveillant *suivant;
} Surveillant;

/* ------------------------------------------------------------------ */
/*  Examen (liste chaînée)                                            */
/* ------------------------------------------------------------------ */
typedef struct Examen {
    int  id;
    int  id_module;
    char nom_module[MAX_MODULE];
    char filiere[MAX_FILIERE];
    int  niveau;
    int  nb_inscrits;
    int  id_salle;
    char nom_salle[MAX_SALLE];
    int  capacite_salle;
    char date_exam[MAX_DATE];       /* format YYYY-MM-DD */
    char heure_debut[MAX_HEURE];    /* format HH:MM */
    char heure_fin[MAX_HEURE];      /* format HH:MM */
    int  nb_surveillants;
    int  ids_surveillants[MAX_SURV];
    char noms_surveillants[180];
    struct Examen *suivant;
} Examen;

/* ------------------------------------------------------------------ */
/*  Statistiques réelles du Tableau de bord                           */
/* ------------------------------------------------------------------ */
typedef struct DashboardStats {
    int total_etudiants;
    int total_modules;
    int total_examens;
    int salles_disponibles;
    int total_salles;
    int examens_a_venir;
} DashboardStats;

#endif /* STRUCTURES_H */
