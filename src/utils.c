/* utils.c — Saisie sécurisée : jamais de scanf nu dans le reste du code. */
#include <stdio.h>
#include <string.h>
#include "utils.h"

/* Vide le tampon stdin jusqu'au prochain '\n' ou EOF */
void viderBuffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

/* Lit un entier dans [min, max], redemande si invalide */
int lireEntier(const char *message, int min, int max) {
    int valeur;
    int lu;
    do {
        printf("%s", message);
        lu = scanf("%d", &valeur);
        if (lu == EOF) return min; /* éviter boucle infinie si stdin fermé */
        viderBuffer(); /* toujours vider, même en cas d'échec */
        if (lu != 1) {
            printf("  Saisie invalide. Entrez un entier entre %d et %d.\n", min, max);
        } else if (valeur < min || valeur > max) {
            printf("  Valeur hors limites [%d-%d]. Reessayez.\n", min, max);
            lu = 0; /* forcer une nouvelle tentative */
        }
    } while (lu != 1);
    return valeur;
}

/* Lit une chaîne (au plus taille-1 caractères), supprime le '\n' final */
void lireChaine(const char *message, char *dest, int taille) {
    if (taille <= 0) return;
    printf("%s", message);
    if (fgets(dest, taille, stdin) != NULL) {
        int len = (int)strlen(dest);
        if (len > 0 && dest[len - 1] == '\n') {
            dest[len - 1] = '\0';
        } else if (len == taille - 1) {
            viderBuffer(); /* vider l'excédent si saisie trop longue */
        }
    } else {
        dest[0] = '\0';
        if (!feof(stdin)) viderBuffer();
    }
}

/* Pause : attend que l'utilisateur appuie sur Entrée */
void attendreEntree(void) {
    printf("\nAppuyez sur Entree pour continuer...");
    viderBuffer();
}

/* Ligne de séparation visuelle dans les menus */
void afficherSeparateur(void) {
    printf("============================================================\n");
}
