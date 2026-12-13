/* structures.h — Définitions des types partagés entre Partie A et Partie B
 * FICHIER FIGÉ : ne pas modifier sans accord des deux binômes.
 * Mariam (Partie A) + Manar (Partie B) — Projet ENSAH */
#ifndef STRUCTURES_H
#define STRUCTURES_H

#define MAX_NOM    30
#define MAX_CNE    15
#define MAX_FILIERE 10
#define MAX_SURV    4

/* ------------------------------------------------------------------ */
/*  Étudiant — maillon de liste chaînée                               */
/* ------------------------------------------------------------------ */
typedef struct Etudiant {
    int  id;
    char cne[MAX_CNE];
    char nom[MAX_NOM];
    char prenom[MAX_NOM];
    char filiere[MAX_FILIERE];
    int  niveau;
    struct Etudiant *suivant;   /* chaînage liste principale */
} Etudiant;

/* ------------------------------------------------------------------ */
/*  Enseignant — maillon de liste chaînée                             */
/* ------------------------------------------------------------------ */
typedef struct Enseignant {
    int  id;
    char nom[MAX_NOM];
    char prenom[MAX_NOM];
    int  nbSurveillances;       /* compteur de surveillances affectées */
    struct Enseignant *suivant;
} Enseignant;

/* ------------------------------------------------------------------ */
/*  Module — maillon de liste chaînée                                 */
/*  inscrits : liste de COPIES d'étudiants (pas de pointeurs partagés)*/
/* ------------------------------------------------------------------ */
typedef struct Module {
    int  id;
    char nom[50];
    char filiere[MAX_FILIERE];
    int  semestre;
    int  duree;                 /* durée en minutes */
    int  idEnseignant;
    int  nbInscrits;
    Etudiant *inscrits;         /* liste chaînée de copies d'Etudiant */
    struct Module *suivant;
} Module;

/* ------------------------------------------------------------------ */
/*  Salle — stockée dans un tableau dynamique                         */
/* ------------------------------------------------------------------ */
typedef struct Salle {
    int  id;
    char nom[20];
    int  capacite;
} Salle;

/* ------------------------------------------------------------------ */
/*  Créneau — stocké dans un tableau dynamique                        */
/* ------------------------------------------------------------------ */
typedef struct Creneau {
    int  id;
    char date[11];        /* format JJ/MM/AAAA + '\0' */
    char heureDebut[6];   /* format HH:MM + '\0'       */
    char heureFin[6];
} Creneau;

/* ------------------------------------------------------------------ */
/*  Examen — utilisé par la Partie B uniquement                       */
/* ------------------------------------------------------------------ */
typedef struct Examen {
    int idModule;
    int idCreneau;
    int idSalle;
    int surveillants[MAX_SURV]; /* ids d'enseignants */
} Examen;

#endif /* STRUCTURES_H */
