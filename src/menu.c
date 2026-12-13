/* menu.c — Interface console complète (boucle do-while + switch).
 * Gère les sous-menus CRUD pour toutes les entités de la Partie A et
 * appelle les fonctions de la Partie B via planning.h. */
#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "utils.h"
#include "liste.h"
#include "enseignant.h"
#include "module.h"
#include "salle.h"
#include "creneau.h"
#include "planning.h"

/* ------------------------------------------------------------------ */
/*  Helper interne : lecture chaîne non vide (sans ';')               */
/* ------------------------------------------------------------------ */

static void lireChaineValide(const char *message, char *dest, int taille) {
    int valide = 0;
    do {
        lireChaine(message, dest, taille);
        if (dest[0] == '\0') {
            printf("  Ce champ ne peut pas etre vide.\n");
        } else if (strchr(dest, ';') != NULL) {
            printf("  Le caractere ';' est interdit (separateur de fichier).\n");
        } else {
            valide = 1;
        }
    } while (!valide);
}

/* ------------------------------------------------------------------ */
/*  Action partagée : inscrire un étudiant à un module                */
/* ------------------------------------------------------------------ */

static void actionInscrireEtudiant(AppData *app) {
    if (app->etudiants == NULL || app->modules == NULL) {
        printf("  Il faut au moins un etudiant et un module.\n");
        return;
    }
    int idEtu = lireEntier("  ID de l'etudiant : ", 1, 1000000);
    Etudiant *e = rechercherEtudiant(app->etudiants, idEtu);
    if (e == NULL) {
        printf("  Etudiant id=%d introuvable.\n", idEtu);
        return;
    }

    int idMod = lireEntier("  ID du module     : ", 1, 1000000);
    Module *m = rechercherModule(app->modules, idMod);
    if (m == NULL) {
        printf("  Module id=%d introuvable.\n", idMod);
        return;
    }

    if (rechercherEtudiant(m->inscrits, idEtu) != NULL) {
        printf("  L'etudiant %s %s est deja inscrit a '%s'.\n",
               e->nom, e->prenom, m->nom);
        return;
    }
    inscrireEtudiant(m, e);
    printf("  Inscription effectuee : %s %s -> %s (%d inscrits).\n",
           e->nom, e->prenom, m->nom, m->nbInscrits);
}

/* ------------------------------------------------------------------ */
/*  1. Sous-menu Étudiants                                            */
/* ------------------------------------------------------------------ */

static void menuEtudiants(AppData *app) {
    int choix;
    do {
        printf("\n");
        afficherSeparateur();
        printf("  GESTION DES ETUDIANTS\n");
        afficherSeparateur();
        printf("  1. Ajouter un etudiant\n");
        printf("  2. Afficher tous les etudiants\n");
        printf("  3. Afficher tries par nom (ABR)\n");
        printf("  4. Rechercher par CNE (Table de hachage)\n");
        printf("  5. Rechercher par nom (ABR)\n");
        printf("  6. Modifier un etudiant\n");
        printf("  7. Supprimer un etudiant\n");
        printf("  8. Inscrire un etudiant a un module\n");
        printf("  0. Retour au menu principal\n");
        choix = lireEntier("  Votre choix : ", 0, 8);

        switch (choix) {
        case 1: {
            char cne[MAX_CNE], nom[MAX_NOM], prenom[MAX_NOM], filiere[MAX_FILIERE];
            lireChaineValide("  CNE     : ", cne, MAX_CNE);
            if (rechercherParCNE(&app->hash, cne) != NULL) {
                printf("  Erreur : un etudiant avec le CNE '%s' existe deja.\n", cne);
                break;
            }
            lireChaineValide("  Nom     : ", nom, MAX_NOM);
            lireChaineValide("  Prenom  : ", prenom, MAX_NOM);
            lireChaineValide("  Filiere : ", filiere, MAX_FILIERE);
            int niveau = lireEntier("  Niveau (1-5) : ", 1, 5);

            int id = genererIdEtudiant(app->etudiants);
            Etudiant *e = creerEtudiant(id, cne, nom, prenom, filiere, niveau);
            if (e != NULL) {
                app->etudiants = ajouterEtudiant(app->etudiants, e);
                insererHash(&app->hash, e);
                app->abr = insererABR(app->abr, e);
                printf("  Etudiant ajoute avec succes (id=%d).\n", id);
            }
            break;
        }
        case 2:
            printf("\n");
            afficherEtudiants(app->etudiants);
            break;
        case 3:
            printf("\n");
            if (app->abr == NULL) {
                printf("  (aucun etudiant enregistre)\n");
            } else {
                printf("  %-4s  %-14s  %-18s  %-18s  %-8s  Niv\n",
                       "ID", "CNE", "Nom", "Prenom", "Filiere");
                printf("  %-4s  %-14s  %-18s  %-18s  %-8s  ---\n",
                       "----", "--------------", "------------------",
                       "------------------", "--------");
                parcoursInfixe(app->abr);
            }
            break;
        case 4: {
            char cne[MAX_CNE];
            lireChaineValide("  CNE a rechercher : ", cne, MAX_CNE);
            Etudiant *e = rechercherParCNE(&app->hash, cne);
            if (e != NULL) {
                printf("  Trouve : id=%d | %s | %s %s | %s (niv %d)\n",
                       e->id, e->cne, e->nom, e->prenom, e->filiere, e->niveau);
            } else {
                printf("  Aucun etudiant avec le CNE '%s'.\n", cne);
            }
            break;
        }
        case 5: {
            char nom[MAX_NOM];
            lireChaineValide("  Nom a rechercher : ", nom, MAX_NOM);
            Etudiant *e = rechercherABR(app->abr, nom);
            if (e != NULL) {
                printf("  Trouve : id=%d | %s | %s %s | %s (niv %d)\n",
                       e->id, e->cne, e->nom, e->prenom, e->filiere, e->niveau);
            } else {
                printf("  Aucun etudiant avec le nom '%s'.\n", nom);
            }
            break;
        }
        case 6: {
            int id = lireEntier("  ID de l'etudiant a modifier : ", 1, 1000000);
            Etudiant *e = rechercherEtudiant(app->etudiants, id);
            if (e == NULL) {
                printf("  Etudiant id=%d introuvable.\n", id);
                break;
            }
            char nom[MAX_NOM], prenom[MAX_NOM], filiere[MAX_FILIERE];
            lireChaineValide("  Nouveau nom     : ", nom, MAX_NOM);
            lireChaineValide("  Nouveau prenom  : ", prenom, MAX_NOM);
            lireChaineValide("  Nouvelle filiere: ", filiere, MAX_FILIERE);
            int niveau = lireEntier("  Nouveau niveau (1-5) : ", 1, 5);

            /* Retirer puis réinsérer dans l'ABR car le nom (clé) peut changer */
            app->abr = supprimerABR(app->abr, id);
            modifierEtudiant(app->etudiants, id, nom, prenom, filiere, niveau);
            app->abr = insererABR(app->abr, e);
            printf("  Etudiant id=%d modifie.\n", id);
            break;
        }
        case 7: {
            int id = lireEntier("  ID de l'etudiant a supprimer : ", 1, 1000000);
            Etudiant *e = rechercherEtudiant(app->etudiants, id);
            if (e == NULL) {
                printf("  Etudiant id=%d introuvable.\n", id);
                break;
            }
            supprimerHash(&app->hash, e->cne);
            app->abr       = supprimerABR(app->abr, id);
            app->etudiants = supprimerEtudiant(app->etudiants, id, app->modules);
            printf("  Etudiant id=%d supprime (et retire de tous les modules).\n", id);
            break;
        }
        case 8:
            actionInscrireEtudiant(app);
            break;
        case 0:
            break;
        }
    } while (choix != 0);
}

/* ------------------------------------------------------------------ */
/*  2. Sous-menu Enseignants                                          */
/* ------------------------------------------------------------------ */

static void menuEnseignants(AppData *app) {
    int choix;
    do {
        printf("\n");
        afficherSeparateur();
        printf("  GESTION DES ENSEIGNANTS\n");
        afficherSeparateur();
        printf("  1. Ajouter un enseignant\n");
        printf("  2. Afficher tous les enseignants\n");
        printf("  3. Rechercher un enseignant par ID\n");
        printf("  4. Modifier un enseignant\n");
        printf("  5. Supprimer un enseignant\n");
        printf("  0. Retour au menu principal\n");
        choix = lireEntier("  Votre choix : ", 0, 5);

        switch (choix) {
        case 1: {
            char nom[MAX_NOM], prenom[MAX_NOM];
            lireChaineValide("  Nom    : ", nom, MAX_NOM);
            lireChaineValide("  Prenom : ", prenom, MAX_NOM);
            int id = genererIdEnseignant(app->enseignants);
            Enseignant *e = creerEnseignant(id, nom, prenom);
            if (e != NULL) {
                app->enseignants = ajouterEnseignant(app->enseignants, e);
                printf("  Enseignant ajoute (id=%d).\n", id);
            }
            break;
        }
        case 2:
            printf("\n");
            afficherEnseignants(app->enseignants);
            break;
        case 3: {
            int id = lireEntier("  ID de l'enseignant : ", 1, 1000000);
            Enseignant *e = rechercherEnseignant(app->enseignants, id);
            if (e != NULL) {
                printf("  Trouve : id=%d | %s %s (surveillances=%d)\n",
                       e->id, e->nom, e->prenom, e->nbSurveillances);
            } else {
                printf("  Enseignant id=%d introuvable.\n", id);
            }
            break;
        }
        case 4: {
            int id = lireEntier("  ID de l'enseignant a modifier : ", 1, 1000000);
            if (rechercherEnseignant(app->enseignants, id) == NULL) {
                printf("  Enseignant id=%d introuvable.\n", id);
                break;
            }
            char nom[MAX_NOM], prenom[MAX_NOM];
            lireChaineValide("  Nouveau nom    : ", nom, MAX_NOM);
            lireChaineValide("  Nouveau prenom : ", prenom, MAX_NOM);
            modifierEnseignant(app->enseignants, id, nom, prenom);
            printf("  Enseignant id=%d modifie.\n", id);
            break;
        }
        case 5: {
            int id = lireEntier("  ID de l'enseignant a supprimer : ", 1, 1000000);
            if (rechercherEnseignant(app->enseignants, id) == NULL) {
                printf("  Enseignant id=%d introuvable.\n", id);
                break;
            }
            app->enseignants = supprimerEnseignant(app->enseignants, id);
            printf("  Enseignant id=%d supprime.\n", id);
            break;
        }
        case 0:
            break;
        }
    } while (choix != 0);
}

/* ------------------------------------------------------------------ */
/*  3. Sous-menu Modules                                              */
/* ------------------------------------------------------------------ */

static void menuModules(AppData *app) {
    int choix;
    do {
        printf("\n");
        afficherSeparateur();
        printf("  GESTION DES MODULES\n");
        afficherSeparateur();
        printf("  1. Ajouter un module\n");
        printf("  2. Afficher tous les modules\n");
        printf("  3. Afficher les inscrits d'un module\n");
        printf("  4. Rechercher un module par ID\n");
        printf("  5. Modifier un module\n");
        printf("  6. Supprimer un module\n");
        printf("  7. Inscrire un etudiant a un module\n");
        printf("  8. Desinscrire un etudiant d'un module\n");
        printf("  0. Retour au menu principal\n");
        choix = lireEntier("  Votre choix : ", 0, 8);

        switch (choix) {
        case 1: {
            char nom[50], filiere[MAX_FILIERE];
            lireChaineValide("  Nom du module : ", nom, 50);
            lireChaineValide("  Filiere       : ", filiere, MAX_FILIERE);
            int sem   = lireEntier("  Semestre (1-6)      : ", 1, 6);
            int duree = lireEntier("  Duree en min (30-240): ", 30, 240);
            int idEns = lireEntier("  ID enseignant       : ", 1, 1000000);
            if (rechercherEnseignant(app->enseignants, idEns) == NULL) {
                printf("  Avertissement : aucun enseignant avec id=%d.\n", idEns);
            }
            int id = genererIdModule(app->modules);
            Module *m = creerModule(id, nom, filiere, sem, duree, idEns);
            if (m != NULL) {
                app->modules = ajouterModule(app->modules, m);
                printf("  Module ajoute (id=%d).\n", id);
            }
            break;
        }
        case 2:
            printf("\n");
            afficherModules(app->modules);
            break;
        case 3: {
            int id = lireEntier("  ID du module : ", 1, 1000000);
            Module *m = rechercherModule(app->modules, id);
            if (m == NULL) {
                printf("  Module id=%d introuvable.\n", id);
                break;
            }
            printf("\n  Inscrits au module '%s' (%d) :\n", m->nom, m->nbInscrits);
            afficherEtudiants(m->inscrits);
            break;
        }
        case 4: {
            int id = lireEntier("  ID du module : ", 1, 1000000);
            Module *m = rechercherModule(app->modules, id);
            if (m != NULL) {
                printf("  Trouve : id=%d | %s | %s S%d | %d min | ens=%d | %d inscrits\n",
                       m->id, m->nom, m->filiere, m->semestre,
                       m->duree, m->idEnseignant, m->nbInscrits);
            } else {
                printf("  Module id=%d introuvable.\n", id);
            }
            break;
        }
        case 5: {
            int id = lireEntier("  ID du module a modifier : ", 1, 1000000);
            if (rechercherModule(app->modules, id) == NULL) {
                printf("  Module id=%d introuvable.\n", id);
                break;
            }
            char nom[50], filiere[MAX_FILIERE];
            lireChaineValide("  Nouveau nom     : ", nom, 50);
            lireChaineValide("  Nouvelle filiere: ", filiere, MAX_FILIERE);
            int sem   = lireEntier("  Nouveau semestre (1-6)      : ", 1, 6);
            int duree = lireEntier("  Nouvelle duree min (30-240) : ", 30, 240);
            int idEns = lireEntier("  Nouvel ID enseignant        : ", 1, 1000000);
            modifierModule(app->modules, id, nom, filiere, sem, duree, idEns);
            printf("  Module id=%d modifie.\n", id);
            break;
        }
        case 6: {
            int id = lireEntier("  ID du module a supprimer : ", 1, 1000000);
            if (rechercherModule(app->modules, id) == NULL) {
                printf("  Module id=%d introuvable.\n", id);
                break;
            }
            app->modules = supprimerModule(app->modules, id);
            printf("  Module id=%d supprime.\n", id);
            break;
        }
        case 7:
            actionInscrireEtudiant(app);
            break;
        case 8: {
            int idMod = lireEntier("  ID du module     : ", 1, 1000000);
            Module *m = rechercherModule(app->modules, idMod);
            if (m == NULL) {
                printf("  Module id=%d introuvable.\n", idMod);
                break;
            }
            int idEtu = lireEntier("  ID de l'etudiant : ", 1, 1000000);
            if (rechercherEtudiant(m->inscrits, idEtu) == NULL) {
                printf("  L'etudiant id=%d n'est pas inscrit a ce module.\n", idEtu);
                break;
            }
            desinscrireEtudiant(m, idEtu);
            printf("  Etudiant id=%d desinscrit de '%s' (%d inscrits).\n",
                   idEtu, m->nom, m->nbInscrits);
            break;
        }
        case 0:
            break;
        }
    } while (choix != 0);
}

/* ------------------------------------------------------------------ */
/*  4. Sous-menu Salles et Créneaux                                   */
/* ------------------------------------------------------------------ */

static void menuSallesEtCreneaux(AppData *app) {
    int choix;
    do {
        printf("\n");
        afficherSeparateur();
        printf("  GESTION DES SALLES ET CRENEAUX\n");
        afficherSeparateur();
        printf("  --- Salles ---\n");
        printf("  1. Ajouter une salle\n");
        printf("  2. Afficher les salles\n");
        printf("  3. Modifier une salle\n");
        printf("  4. Supprimer une salle\n");
        printf("  --- Creneaux ---\n");
        printf("  5. Ajouter un creneau\n");
        printf("  6. Afficher les creneaux\n");
        printf("  7. Modifier un creneau\n");
        printf("  8. Supprimer un creneau\n");
        printf("  0. Retour au menu principal\n");
        choix = lireEntier("  Votre choix : ", 0, 8);

        switch (choix) {
        case 1: {
            char nom[20];
            lireChaineValide("  Nom de la salle : ", nom, 20);
            int cap = lireEntier("  Capacite (5-500): ", 5, 500);
            int id  = genererIdSalle(app->salles, app->nbSalles);
            app->salles = ajouterSalle(app->salles, &app->nbSalles, id, nom, cap);
            printf("  Salle ajoutee (id=%d).\n", id);
            break;
        }
        case 2:
            printf("\n");
            afficherSalles(app->salles, app->nbSalles);
            break;
        case 3: {
            int id = lireEntier("  ID de la salle a modifier : ", 1, 1000000);
            if (rechercherSalle(app->salles, app->nbSalles, id) == NULL) {
                printf("  Salle id=%d introuvable.\n", id);
                break;
            }
            char nom[20];
            lireChaineValide("  Nouveau nom      : ", nom, 20);
            int cap = lireEntier("  Nouvelle capacite: ", 5, 500);
            modifierSalle(app->salles, app->nbSalles, id, nom, cap);
            printf("  Salle id=%d modifiee.\n", id);
            break;
        }
        case 4: {
            int id = lireEntier("  ID de la salle a supprimer : ", 1, 1000000);
            if (rechercherSalle(app->salles, app->nbSalles, id) == NULL) {
                printf("  Salle id=%d introuvable.\n", id);
                break;
            }
            app->salles = supprimerSalle(app->salles, &app->nbSalles, id);
            printf("  Salle id=%d supprimee.\n", id);
            break;
        }
        case 5: {
            char date[11], debut[6], fin[6];
            lireChaineValide("  Date (JJ/MM/AAAA)  : ", date, 11);
            lireChaineValide("  Heure debut (HH:MM): ", debut, 6);
            lireChaineValide("  Heure fin (HH:MM)  : ", fin, 6);
            int id = genererIdCreneau(app->creneaux, app->nbCreneaux);
            app->creneaux = ajouterCreneau(app->creneaux, &app->nbCreneaux,
                                           id, date, debut, fin);
            printf("  Creneau ajoute (id=%d).\n", id);
            break;
        }
        case 6:
            printf("\n");
            afficherCreneaux(app->creneaux, app->nbCreneaux);
            break;
        case 7: {
            int id = lireEntier("  ID du creneau a modifier : ", 1, 1000000);
            if (rechercherCreneau(app->creneaux, app->nbCreneaux, id) == NULL) {
                printf("  Creneau id=%d introuvable.\n", id);
                break;
            }
            char date[11], debut[6], fin[6];
            lireChaineValide("  Nouvelle date (JJ/MM/AAAA) : ", date, 11);
            lireChaineValide("  Nouvelle heure debut (HH:MM): ", debut, 6);
            lireChaineValide("  Nouvelle heure fin (HH:MM)  : ", fin, 6);
            modifierCreneau(app->creneaux, app->nbCreneaux, id, date, debut, fin);
            printf("  Creneau id=%d modifie.\n", id);
            break;
        }
        case 8: {
            int id = lireEntier("  ID du creneau a supprimer : ", 1, 1000000);
            if (rechercherCreneau(app->creneaux, app->nbCreneaux, id) == NULL) {
                printf("  Creneau id=%d introuvable.\n", id);
                break;
            }
            app->creneaux = supprimerCreneau(app->creneaux, &app->nbCreneaux, id);
            printf("  Creneau id=%d supprime.\n", id);
            break;
        }
        case 0:
            break;
        }
    } while (choix != 0);
}

/* ------------------------------------------------------------------ */
/*  Menu principal                                                    */
/* ------------------------------------------------------------------ */

void lancerMenu(AppData *app) {
    if (app == NULL) return;

    int choix;
    do {
        printf("\n");
        printf("===== PLANIFICATION DES EXAMENS - ENSAH =====\n");
        printf(" 1. Gerer les etudiants\n");
        printf(" 2. Gerer les enseignants\n");
        printf(" 3. Gerer les modules\n");
        printf(" 4. Gerer les salles et creneaux\n");
        printf(" 5. Generer le planning\n");
        printf(" 6. Consulter le planning\n");
        printf(" 7. Exporter\n");
        printf(" 0. Quitter (sauvegarde automatique)\n");
        choix = lireEntier("Votre choix : ", 0, 7);

        switch (choix) {
        case 1:
            menuEtudiants(app);
            break;
        case 2:
            menuEnseignants(app);
            break;
        case 3:
            menuModules(app);
            break;
        case 4:
            menuSallesEtCreneaux(app);
            break;
        case 5:
            genererPlanning(app->modules, app->salles, app->nbSalles,
                            app->creneaux, app->nbCreneaux, app->enseignants);
            break;
        case 6:
            afficherPlanning();
            break;
        case 7: {
            char fichier[128];
            lireChaine("Nom du fichier d'export (Entree = output/planning.txt) : ",
                       fichier, sizeof(fichier));
            if (fichier[0] == '\0') {
                exporterPlanning("output/planning.txt");
            } else {
                exporterPlanning(fichier);
            }
            break;
        }
        case 0:
            printf("\nSauvegarde des donnees et fermeture...\n");
            break;
        }
    } while (choix != 0);
}
