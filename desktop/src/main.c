/* main.c — Point d'entrée de l'application Desktop C (GTK4 + SQLite3). */
#include <gtk/gtk.h>
#include <stdlib.h>
#include "database.h"
#include "interface.h"
#include "espace_etudiant.h"
#include "espace_surveillant.h"

int main(int argc, char **argv) {
    AppUI *ui = (AppUI *)calloc(1, sizeof(AppUI));
    if (ui == NULL) return 1;

    ui->db = db_ouvrir("data/examens.db");
    if (ui->db == NULL) {
        free(ui);
        return 1;
    }

    GtkApplication *app = gtk_application_new(
        "ma.ensah.planification.examens.pro",
        G_APPLICATION_NON_UNIQUE
    );
    ui->app = app;

    g_signal_connect(app, "activate", G_CALLBACK(interface_activer), ui);
    int status = g_application_run(G_APPLICATION(app), argc, argv);

    g_object_unref(app);
    espace_etudiant_liberer(ui);
    espace_surveillant_liberer(ui);
    db_fermer(ui->db);
    free(ui);
    return status;
}
