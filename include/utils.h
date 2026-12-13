/* utils.h — Saisie sécurisée et affichage d'interface
 * Toutes les fonctions de saisie passent par ici (jamais de scanf nu ailleurs). */
#ifndef UTILS_H
#define UTILS_H

/* Vide le tampon stdin jusqu'au prochain '\n' ou EOF */
void viderBuffer(void);

/* Affiche message, lit et valide un entier dans [min, max].
 * Redemande tant que la saisie est invalide. */
int  lireEntier(const char *message, int min, int max);

/* Affiche message, lit une chaîne de longueur max (taille-1 caractères),
 * garantit la terminaison '\0'. */
void lireChaine(const char *message, char *dest, int taille);

/* Affiche "Appuyez sur Entrée pour continuer..." et attend. */
void attendreEntree(void);

/* Affiche un séparateur visuel dans le menu */
void afficherSeparateur(void);

#endif /* UTILS_H */
