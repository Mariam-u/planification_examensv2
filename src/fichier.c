/* fichier.c — Chargement et sauvegarde des données texte (séparateur ';').
 * Gère les fichiers absents sans plantage et ignore les lignes vides ou
 * mal formées avec un message d'avertissement sur stderr. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "fichier.h"
#include "liste.h"
#include "enseignant.h"
#include "module.h"
#include "salle.h"
#include "creneau.h"

#define TAILLE_LIGNE 512

/* ------------------------------------------------------------------ */
/*  Helpers internes de parsing                                       */
/* ------------------------------------------------------------------ */

/* Supprime '\r' et '\n' en fin de ligne. */
static void nettoyerFinLigne(char *ligne) {
    size_t len = strlen(ligne);
    while (len > 0 && (ligne[len - 1] == '\n' || ligne[len - 1] == '\r')) {
        ligne[len - 1] = '\0';
        len--;
    }
}

/* Découpe ligne selon ';' sans fusionner les champs vides (contrairement à strtok).
 * Retourne le nombre exact de champs trouvés, ou -1 si > maxChamps. */
static int decouperLigne(char *ligne, char *champs[], int maxChamps) {
    int count = 0;
    char *debut = ligne;
    char *sep;

    while ((sep = strchr(debut, ';')) != NULL) {
        if (count >= maxChamps - 1) return -1; /* trop de champs */
        *sep = '\0';
        champs[count++] = debut;
        debut = sep + 1;
    }
    if (count >= maxChamps) return -1;
    champs[count++] = debut;
    return count;
}

/* Convertit une chaîne en entier strict (rejette vide ou caractères non numériques).
 * Retourne 1 si succès, 0 sinon. */
static int parserEntier(const char *str, int *res) {
    char *fin = NULL;
    long val;
    if (str == NULL || str[0] == '\0') return 0;
    errno = 0;
    val = strtol(str, &fin, 10);
    if (errno != 0 || fin == str || *fin != '\0') return 0;
    if (val < INT_MIN || val > INT_MAX) return 0;
    *res = (int)val;
    return 1;
}

/* Ouvre un fichier en lecture ; affiche un message clair s'il est absent. */
static FILE *ouvrirLecture(const char *fichier) {
    FILE *f = fopen(fichier, "r");
    if (f == NULL) {
        fprintf(stderr, "Avertissement : impossible d'ouvrir '%s' en lecture (%s).\n",
                fichier, strerror(errno));
    }
    return f;
}

/* Ouvre un fichier en écriture ; affiche un message d'erreur en cas d'échec. */
static FILE *ouvrirEcriture(const char *fichier) {
    FILE *f = fopen(fichier, "w");
    if (f == NULL) {
        fprintf(stderr, "Erreur : impossible d'ouvrir '%s' en ecriture (%s).\n",
                fichier, strerror(errno));
    }
    return f;
}

/* ------------------------------------------------------------------ */
/*  Chargement                                                         */
/* ------------------------------------------------------------------ */

Etudiant *chargerEtudiants(const char *fichier) {
    FILE *f = ouvrirLecture(fichier);
    if (f == NULL) return NULL;

    Etudiant *tete = NULL;
    Etudiant *fin  = NULL;
    char ligne[TAILLE_LIGNE];
    int numLigne = 0;

    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        numLigne++;
        nettoyerFinLigne(ligne);
        if (ligne[0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne vide ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        char *champs[6];
        int nb = decouperLigne(ligne, champs, 6);
        int id, niveau;
        if (nb != 6 || !parserEntier(champs[0], &id) || !parserEntier(champs[5], &niveau) ||
            champs[1][0] == '\0' || champs[2][0] == '\0' ||
            champs[3][0] == '\0' || champs[4][0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne mal formee ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        Etudiant *e = creerEtudiant(id, champs[1], champs[2], champs[3], champs[4], niveau);
        if (e == NULL) break;

        /* Insertion en queue pour préserver l'ordre du fichier */
        if (tete == NULL) {
            tete = e;
            fin  = e;
        } else {
            fin->suivant = e;
            fin          = e;
        }
    }

    fclose(f);
    return tete;
}

Enseignant *chargerEnseignants(const char *fichier) {
    FILE *f = ouvrirLecture(fichier);
    if (f == NULL) return NULL;

    Enseignant *tete = NULL;
    Enseignant *fin  = NULL;
    char ligne[TAILLE_LIGNE];
    int numLigne = 0;

    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        numLigne++;
        nettoyerFinLigne(ligne);
        if (ligne[0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne vide ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        char *champs[3];
        int nb = decouperLigne(ligne, champs, 3);
        int id;
        if (nb != 3 || !parserEntier(champs[0], &id) ||
            champs[1][0] == '\0' || champs[2][0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne mal formee ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        Enseignant *e = creerEnseignant(id, champs[1], champs[2]);
        if (e == NULL) break;

        if (tete == NULL) {
            tete = e;
            fin  = e;
        } else {
            fin->suivant = e;
            fin          = e;
        }
    }

    fclose(f);
    return tete;
}

Module *chargerModules(const char *fichier) {
    FILE *f = ouvrirLecture(fichier);
    if (f == NULL) return NULL;

    Module *tete = NULL;
    Module *fin  = NULL;
    char ligne[TAILLE_LIGNE];
    int numLigne = 0;

    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        numLigne++;
        nettoyerFinLigne(ligne);
        if (ligne[0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne vide ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        char *champs[6];
        int nb = decouperLigne(ligne, champs, 6);
        int id, semestre, duree, idEns;
        if (nb != 6 || !parserEntier(champs[0], &id) ||
            !parserEntier(champs[3], &semestre) || !parserEntier(champs[4], &duree) ||
            !parserEntier(champs[5], &idEns) ||
            champs[1][0] == '\0' || champs[2][0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne mal formee ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        Module *m = creerModule(id, champs[1], champs[2], semestre, duree, idEns);
        if (m == NULL) break;

        if (tete == NULL) {
            tete = m;
            fin  = m;
        } else {
            fin->suivant = m;
            fin          = m;
        }
    }

    fclose(f);
    return tete;
}

Salle *chargerSalles(const char *fichier, int *nb) {
    if (nb == NULL) return NULL;
    *nb = 0;

    FILE *f = ouvrirLecture(fichier);
    if (f == NULL) return NULL;

    Salle *tab = NULL;
    char ligne[TAILLE_LIGNE];
    int numLigne = 0;

    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        numLigne++;
        nettoyerFinLigne(ligne);
        if (ligne[0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne vide ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        char *champs[3];
        int n = decouperLigne(ligne, champs, 3);
        int id, capacite;
        if (n != 3 || !parserEntier(champs[0], &id) ||
            !parserEntier(champs[2], &capacite) || champs[1][0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne mal formee ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        tab = ajouterSalle(tab, nb, id, champs[1], capacite);
    }

    fclose(f);
    return tab;
}

Creneau *chargerCreneaux(const char *fichier, int *nb) {
    if (nb == NULL) return NULL;
    *nb = 0;

    FILE *f = ouvrirLecture(fichier);
    if (f == NULL) return NULL;

    Creneau *tab = NULL;
    char ligne[TAILLE_LIGNE];
    int numLigne = 0;

    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        numLigne++;
        nettoyerFinLigne(ligne);
        if (ligne[0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne vide ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        char *champs[4];
        int n = decouperLigne(ligne, champs, 4);
        int id;
        if (n != 4 || !parserEntier(champs[0], &id) ||
            champs[1][0] == '\0' || champs[2][0] == '\0' || champs[3][0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne mal formee ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        tab = ajouterCreneau(tab, nb, id, champs[1], champs[2], champs[3]);
    }

    fclose(f);
    return tab;
}

void chargerInscriptions(const char *fichier, Module *modules,
                         Etudiant *etudiants) {
    FILE *f = ouvrirLecture(fichier);
    if (f == NULL) return;

    char ligne[TAILLE_LIGNE];
    int numLigne = 0;

    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        numLigne++;
        nettoyerFinLigne(ligne);
        if (ligne[0] == '\0') {
            fprintf(stderr, "Avertissement (%s:%d) : ligne vide ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        char *champs[2];
        int n = decouperLigne(ligne, champs, 2);
        int idEtu, idMod;
        if (n != 2 || !parserEntier(champs[0], &idEtu) || !parserEntier(champs[1], &idMod)) {
            fprintf(stderr, "Avertissement (%s:%d) : ligne mal formee ignoree.\n",
                    fichier, numLigne);
            continue;
        }

        Etudiant *e = rechercherEtudiant(etudiants, idEtu);
        Module   *m = rechercherModule(modules, idMod);
        if (e == NULL || m == NULL) {
            fprintf(stderr, "Avertissement (%s:%d) : etudiant=%d ou module=%d introuvable.\n",
                    fichier, numLigne, idEtu, idMod);
            continue;
        }

        /* Éviter les doublons si le fichier contient deux fois la même paire */
        if (rechercherEtudiant(m->inscrits, idEtu) == NULL) {
            inscrireEtudiant(m, e);
        }
    }

    fclose(f);
}

/* ------------------------------------------------------------------ */
/*  Sauvegarde                                                         */
/* ------------------------------------------------------------------ */

void sauvegarderEtudiants(const char *fichier, Etudiant *tete) {
    FILE *f = ouvrirEcriture(fichier);
    if (f == NULL) return;

    for (Etudiant *e = tete; e != NULL; e = e->suivant) {
        fprintf(f, "%d;%s;%s;%s;%s;%d\n",
                e->id, e->cne, e->nom, e->prenom, e->filiere, e->niveau);
    }
    fclose(f);
}

void sauvegarderEnseignants(const char *fichier, Enseignant *tete) {
    FILE *f = ouvrirEcriture(fichier);
    if (f == NULL) return;

    for (Enseignant *e = tete; e != NULL; e = e->suivant) {
        fprintf(f, "%d;%s;%s\n", e->id, e->nom, e->prenom);
    }
    fclose(f);
}

void sauvegarderModules(const char *fichier, Module *tete) {
    FILE *f = ouvrirEcriture(fichier);
    if (f == NULL) return;

    for (Module *m = tete; m != NULL; m = m->suivant) {
        fprintf(f, "%d;%s;%s;%d;%d;%d\n",
                m->id, m->nom, m->filiere, m->semestre, m->duree, m->idEnseignant);
    }
    fclose(f);
}

void sauvegarderSalles(const char *fichier, Salle *tab, int nb) {
    FILE *f = ouvrirEcriture(fichier);
    if (f == NULL) return;

    for (int i = 0; i < nb; i++) {
        fprintf(f, "%d;%s;%d\n", tab[i].id, tab[i].nom, tab[i].capacite);
    }
    fclose(f);
}

void sauvegarderCreneaux(const char *fichier, Creneau *tab, int nb) {
    FILE *f = ouvrirEcriture(fichier);
    if (f == NULL) return;

    for (int i = 0; i < nb; i++) {
        fprintf(f, "%d;%s;%s;%s\n",
                tab[i].id, tab[i].date, tab[i].heureDebut, tab[i].heureFin);
    }
    fclose(f);
}

void sauvegarderInscriptions(const char *fichier, Module *modules) {
    FILE *f = ouvrirEcriture(fichier);
    if (f == NULL) return;

    for (Module *m = modules; m != NULL; m = m->suivant) {
        for (Etudiant *e = m->inscrits; e != NULL; e = e->suivant) {
            fprintf(f, "%d;%d\n", e->id, m->id);
        }
    }
    fclose(f);
}
