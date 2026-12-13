/* menu.h — Interface console principale (boucle do-while + switch).
 * AppData regroupe l'ensemble des données de l'application. */
#ifndef MENU_H
#define MENU_H

#include "structures.h"
#include "hachage.h"
#include "arbre.h"

/* Contexte applicatif global (passé par pointeur, pas de variable globale) */
typedef struct AppData {
    Etudiant   *etudiants;
    Enseignant *enseignants;
    Module     *modules;
    Salle      *salles;
    int         nbSalles;
    Creneau    *creneaux;
    int         nbCreneaux;
    TableHash   hash;      /* indexation CNE → Etudiant* */
    NoeudABR   *abr;       /* indexation nom → Etudiant* (trié) */
} AppData;

/* Lance la boucle principale du menu.
 * Charge les données depuis data/ en début, sauvegarde à la sortie. */
void lancerMenu(AppData *app);

#endif /* MENU_H */
