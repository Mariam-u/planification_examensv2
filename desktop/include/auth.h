/* auth.h — Authentification multi-rôles (Admin / Etudiant) sur SQLite.
 * Les mots de passe sont hachés en SHA-256 (jamais stockés en clair). */
#ifndef AUTH_H
#define AUTH_H

#include <stddef.h>
#include <sqlite3.h>

typedef enum RoleUtilisateur {
    ROLE_INCONNU = 0,
    ROLE_ADMIN,
    ROLE_ETUDIANT,
    ROLE_SURVEILLANT
} RoleUtilisateur;

typedef struct Utilisateur {
    int             id;
    char            username[50];
    RoleUtilisateur role;
    char            nom_affiche[80];
    int             id_etudiant;    /* > 0 si role == ROLE_ETUDIANT */
    int             id_surveillant; /* > 0 si role == ROLE_SURVEILLANT */
} Utilisateur;

/* Crée/migre la table utilisateurs et insère le compte admin par défaut
 * (identifiant : admin, mot de passe : admin123) s'il n'existe pas encore,
 * puis synchronise les comptes étudiants et surveillants. */
void auth_initialiser(sqlite3 *db);

/* Crée (INSERT OR IGNORE) un compte utilisateur pour chaque étudiant de la table
 * etudiants qui n'en possède pas encore (username = CNE, mot de passe initial = CNE). */
void auth_synchroniser_etudiants(sqlite3 *db);

/* Synchronise les comptes surveillants et crée le compte de démonstration
 * (surv1 / surv123) s'il n'existe aucun compte surveillant en base. */
void auth_synchroniser_surveillants(sqlite3 *db);

/* Vérifie username + password.
 * Retourne 1 si authentifié (remplit *out), 0 sinon (message dans err). */
int auth_connecter(sqlite3 *db, const char *username, const char *password,
                   Utilisateur *out, char *err, size_t err_len);

/* Modifie le mot de passe d'un utilisateur après vérification de l'ancien.
 * Retourne 1 si succès, 0 sinon. */
int auth_changer_mot_de_passe(sqlite3 *db, int id_user,
                                const char *ancien_mdp, const char *nouveau_mdp,
                                char *err, size_t err_len);

#endif /* AUTH_H */
