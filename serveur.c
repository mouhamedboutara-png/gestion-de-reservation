#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#define PORT 8080
#define BUFFER_SIZE 16384

typedef struct Mois {
    int annee;
    int mois;
    int nb;
    struct Mois *suiv;
} Mois;

typedef struct salle {
    char nom[20];
    int capacite;
    float tarif_horaire;
    char equipements[100];
} salle;

typedef struct reservation {
    int id;
    char nom_client[30];
    char salle[20];
    char date[20];
    float heur_debut;
    float heur_fin;
    int nbre_personne;
    float tarif;
    char status[20];
} reservation;

typedef struct cellule {
    struct salle val;
    struct cellule *suiv;
} cellule;

bool capsuff(const salle *s, const reservation *r) {
    if (s == NULL || r == NULL) return false;
    if (s->capacite < 0 || r->nbre_personne <= 0) return false;
    return s->capacite >= r->nbre_personne;
}

bool chauvauchement(reservation r) {
    FILE *fichier = fopen("reservation.txt", "r");
    if (fichier == NULL) {
        return true;
    }

    char ligne[256];
    while (fgets(ligne, sizeof(ligne), fichier) != NULL) {
        ligne[strcspn(ligne, "\r\n")] = '\0';
        if (ligne[0] == '\0') continue;

        reservation r1 = {0};
        char *chid         = strtok(ligne, ",");
        char *nomclient    = strtok(NULL, ",");
        char *chsalle      = strtok(NULL, ",");
        char *date_str     = strtok(NULL, ",");
        char *heurdeb      = strtok(NULL, ",");
        char *heurfin      = strtok(NULL, ",");
        char *nbrepersonne = strtok(NULL, ",");
        char *tarif_str    = strtok(NULL, ",");
        char *status2      = strtok(NULL, ",");

        if (!chid || !nomclient || !chsalle || !date_str ||
            !heurdeb || !heurfin || !nbrepersonne || !tarif_str || !status2) {
            continue;
        }

        strncpy(r1.salle, chsalle, sizeof(r1.salle) - 1);
        r1.heur_debut = (float)atof(heurdeb);
        r1.heur_fin = (float)atof(heurfin);
        r1.tarif = (float)atof(tarif_str);
        strncpy(r1.status, status2, sizeof(r1.status) - 1);
        strncpy(r1.date, date_str, sizeof(r1.date) - 1);

        if (strcmp(r1.status, "annulee") == 0) {
            continue;
        }

        if (strcmp(r.salle, r1.salle) == 0 && strcmp(r.date, r1.date) == 0) {
            if ((r.heur_debut < r1.heur_fin) && (r1.heur_debut < r.heur_fin)) {
                fclose(fichier);
                return false;
            }
        }
    }

    fclose(fichier);
    return true;
}

void ajoutersalle(cellule **c1, salle salle1) {
    if (c1 == NULL) return;
    cellule *nouv = malloc(sizeof(cellule));
    if (nouv == NULL) return;
    nouv->val = salle1;
    nouv->suiv = NULL;

    if (*c1 == NULL) {
        *c1 = nouv;
    } else {
        cellule *p = *c1;
        while (p->suiv != NULL) {
            p = p->suiv;
        }
        p->suiv = nouv;
    }
}

salle rechercher_salle(const cellule *c1, const char *nom_salle) {
    salle resultat = {0};
    const cellule *p = c1;
    while (p != NULL) {
        if (strcmp(p->val.nom, nom_salle) == 0) {
            return p->val;
        }
        p = p->suiv;
    }
    return resultat;
}

float duree_temps(float t1, float t2) {
    if (t2 < t1) {
        t2 += 24.0f;
    }
    return t2 - t1;
}

float heure_vers_float(const char *hhmm) {
    int h = 0, m = 0;
    if (sscanf(hhmm, "%d:%d", &h, &m) == 2) {
        return (float)h + ((float)m / 60.0f);
    }
    return (float)atof(hhmm);
}

void url_decode(char *dst, const char *src, size_t dst_size) {
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 1 < dst_size; i++) {
        if (src[i] == '+') {
            dst[j++] = ' ';
        } else if (src[i] == '%' && isxdigit((unsigned char)src[i + 1]) && isxdigit((unsigned char)src[i + 2])) {
            char hex[3] = { src[i + 1], src[i + 2], '\0' };
            dst[j++] = (char)strtol(hex, NULL, 16);
            i += 2;
        } else {
            dst[j++] = src[i];
        }
    }
    dst[j] = '\0';
}

void extraire_champ(const char *body, const char *cle, char *out, size_t out_size) {
    out[0] = '\0';
    size_t cle_len = strlen(cle);
    const char *p = body;

    while (*p != '\0') {
        if (strncmp(p, cle, cle_len) == 0 && p[cle_len] == '=') {
            const char *val_start = p + cle_len + 1;
            const char *val_end = strchr(val_start, '&');
            size_t raw_len = val_end ? (size_t)(val_end - val_start) : strlen(val_start);
            char raw[256];
            if (raw_len >= sizeof(raw)) raw_len = sizeof(raw) - 1;
            memcpy(raw, val_start, raw_len);
            raw[raw_len] = '\0';
            url_decode(out, raw, out_size);
            return;
        }
        const char *next = strchr(p, '&');
        if (!next) break;
        p = next + 1;
    }
}

void charger_salles(cellule **liste) {
    FILE *f = fopen("salles.txt", "r");
    if (!f) return;
    char ligne[256];
    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        ligne[strcspn(ligne, "\r\n")] = '\0';
        char *nom = strtok(ligne, ",");
        char *cap = strtok(NULL, ",");
        char *tarif = strtok(NULL, ",");
        char *equip = strtok(NULL, ",");
        if (nom && cap && tarif) {
            salle s = {0};
            strncpy(s.nom, nom, sizeof(s.nom) - 1);
            s.capacite = atoi(cap);
            s.tarif_horaire = (float)atof(tarif);
            if (equip) {
                strncpy(s.equipements, equip, sizeof(s.equipements) - 1);
            }
            ajoutersalle(liste, s);
        }
    }
    fclose(f);
}

bool annuler_reservation(int id_cible) {
    FILE *src = fopen("reservation.txt", "r");
    if (!src) return false;

    FILE *tmp = fopen("reservation_tmp.txt", "w");
    if (!tmp) {
        fclose(src);
        return false;
    }

    bool trouvee = false;
    char ligne[256];

    while (fgets(ligne, sizeof(ligne), src) != NULL) {
        char copie[256];
        strncpy(copie, ligne, sizeof(copie) - 1);
        copie[sizeof(copie) - 1] = '\0';
        copie[strcspn(copie, "\r\n")] = '\0';

        if (copie[0] == '\0') continue;

        char *chid         = strtok(copie, ",");
        char *nomclient    = strtok(NULL, ",");
        char *chsalle      = strtok(NULL, ",");
        char *date_str     = strtok(NULL, ",");
        char *heurdeb      = strtok(NULL, ",");
        char *heurfin      = strtok(NULL, ",");
        char *nbrepersonne = strtok(NULL, ",");
        char *tarif_str    = strtok(NULL, ",");
        char *status_str   = strtok(NULL, ",");

        if (chid && nomclient && chsalle && date_str &&
            heurdeb && heurfin && nbrepersonne && tarif_str && status_str) {
            int id_courant = atoi(chid);
            if (id_courant == id_cible) {
                trouvee = true;
                fprintf(tmp, "%s,%s,%s,%s,%s,%s,%s,%s,annulee\n",
                        chid, nomclient, chsalle, date_str,
                        heurdeb, heurfin, nbrepersonne, tarif_str);
                continue;
            }
        }
        fputs(ligne, tmp);
    }

    fclose(src);
    fclose(tmp);

    if (!trouvee) {
        remove("reservation_tmp.txt");
        return false;
    }

    remove("reservation.txt");
    rename("reservation_tmp.txt", "reservation.txt");
    return true;
}

typedef struct CompteurSalle {
    char nom[20];
    int nb;
} CompteurSalle;

void ajouter_ou_incrementer_mois(Mois **tete, int annee, int mois) {
    Mois *p = *tete;
    while (p != NULL) {
        if (p->annee == annee && p->mois == mois) {
            p->nb++;
            return;
        }
        p = p->suiv;
    }
    Mois *nouv = malloc(sizeof(Mois));
    if (!nouv) return;
    nouv->annee = annee;
    nouv->mois = mois;
    nouv->nb = 1;
    nouv->suiv = *tete;
    *tete = nouv;
}

void liberer_mois(Mois *tete) {
    while (tete != NULL) {
        Mois *tmp = tete->suiv;
        free(tete);
        tete = tmp;
    }
}

void generer_statistiques(char *out, size_t out_size) {
    FILE *f = fopen("reservation.txt", "r");
    if (!f) {
        snprintf(out, out_size, "Aucune reservation trouvee (reservation.txt inexistant).");
        return;
    }

    CompteurSalle salles_cnt[100] = {0};
    int nb_salles_cnt = 0;
    Mois *liste_mois = NULL;

    char ligne[256];
    while (fgets(ligne, sizeof(ligne), f) != NULL) {
        ligne[strcspn(ligne, "\r\n")] = '\0';
        if (ligne[0] == '\0') continue;

        char *chid         = strtok(ligne, ",");
        char *nomclient    = strtok(NULL, ",");
        char *chsalle      = strtok(NULL, ",");
        char *date_str     = strtok(NULL, ",");
        char *heurdeb      = strtok(NULL, ",");
        char *heurfin      = strtok(NULL, ",");
        char *nbrepersonne = strtok(NULL, ",");
        char *tarif_str    = strtok(NULL, ",");
        char *status_str   = strtok(NULL, ",");

        if (!chid || !nomclient || !chsalle || !date_str ||
            !heurdeb || !heurfin || !nbrepersonne || !tarif_str || !status_str) {
            continue;
        }

        if (strcmp(status_str, "annulee") == 0) {
            continue;
        }

        bool found = false;
        for (int i = 0; i < nb_salles_cnt; i++) {
            if (strcmp(salles_cnt[i].nom, chsalle) == 0) {
                salles_cnt[i].nb++;
                found = true;
                break;
            }
        }
        if (!found && nb_salles_cnt < 100) {
            strncpy(salles_cnt[nb_salles_cnt].nom, chsalle, sizeof(salles_cnt[nb_salles_cnt].nom) - 1);
            salles_cnt[nb_salles_cnt].nb = 1;
            nb_salles_cnt++;
        }

        int annee = 0, mois = 0, jour = 0;
        if (sscanf(date_str, "%d-%d-%d", &annee, &mois, &jour) == 3 && mois >= 1 && mois <= 12) {
            ajouter_ou_incrementer_mois(&liste_mois, annee, mois);
        }
    }
    fclose(f);

    int max_idx = -1;
    for (int i = 0; i < nb_salles_cnt; i++) {
        if (max_idx == -1 || salles_cnt[i].nb > salles_cnt[max_idx].nb) {
            max_idx = i;
        }
    }

    size_t pos = 0;
    if (max_idx != -1) {
        pos += snprintf(out + pos, out_size - pos,
                        "Salle la plus populaire : %s (%d reservations)\n\nReservations par mois :\n",
                        salles_cnt[max_idx].nom, salles_cnt[max_idx].nb);
    } else {
        pos += snprintf(out + pos, out_size - pos,
                        "Salle la plus populaire : Aucune\n\nReservations par mois :\n");
    }

    if (liste_mois == NULL) {
        snprintf(out + pos, out_size - pos, "- Aucune donnee mensuelle");
    } else {
        Mois *m = liste_mois;
        while (m != NULL && pos + 64 < out_size) {
            pos += snprintf(out + pos, out_size - pos, "- %04d-%02d : %d reservations\n",
                            m->annee, m->mois, m->nb);
            m = m->suiv;
        }
    }

    liberer_mois(liste_mois);
}

void envoyer_reponse(SOCKET client, const char *status_code, const char *texte) {
    char rep[BUFFER_SIZE];
    int n = snprintf(rep, sizeof(rep),
        "HTTP/1.1 %s\r\n"
        "Content-Type: text/plain; charset=UTF-8\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        status_code, strlen(texte), texte);

    send(client, rep, n, 0);
}

int main(void) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Erreur WSAStartup\n");
        return 1;
    }

    cellule *liste_salles = NULL;
    charger_salles(&liste_salles);

    SOCKET srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv == INVALID_SOCKET) {
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(PORT);

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR ||
        listen(srv, 10) == SOCKET_ERROR) {
        printf("Erreur bind/listen sur le port %d\n", PORT);
        closesocket(srv);
        WSACleanup();
        return 1;
    }

    printf("Serveur actif sur http://localhost:%d\n", PORT);

    while (1) {
        SOCKET client = accept(srv, NULL, NULL);
        if (client == INVALID_SOCKET) continue;

        char buf[BUFFER_SIZE] = {0};
        int lu = recv(client, buf, sizeof(buf) - 1, 0);
        if (lu > 0) {
            buf[lu] = '\0';

            if (strncmp(buf, "OPTIONS ", 8) == 0) {
                envoyer_reponse(client, "204 No Content", "");
                closesocket(client);
                continue;
            }

            char *body = strstr(buf, "\r\n\r\n");
            body = body ? body + 4 : "";

            char action[32];
            extraire_champ(body, "action", action, sizeof(action));

            if (strcmp(action, "ADD") == 0) {
                salle s = {0};
                char cap_str[32], tarif_str[32];
                extraire_champ(body, "nomsalle2", s.nom, sizeof(s.nom));
                extraire_champ(body, "capacite", cap_str, sizeof(cap_str));
                extraire_champ(body, "tarif_horaire", tarif_str, sizeof(tarif_str));
                extraire_champ(body, "equipements", s.equipements, sizeof(s.equipements));

                s.capacite = atoi(cap_str);
                s.tarif_horaire = (float)atof(tarif_str);

                if (s.nom[0] == '\0' || s.capacite <= 0 || s.tarif_horaire < 0.0f) {
                    envoyer_reponse(client, "200 OK", "Erreur: donnees de salle invalides.");
                } else if (rechercher_salle(liste_salles, s.nom).nom[0] != '\0') {
                    envoyer_reponse(client, "200 OK", "Erreur: cette salle existe deja.");
                } else {
                    ajoutersalle(&liste_salles, s);

                    FILE *fs = fopen("salles.txt", "a");
                    if (fs) {
                        fprintf(fs, "%s,%d,%.2f,%s\n", s.nom, s.capacite, s.tarif_horaire, s.equipements);
                        fclose(fs);
                    }

                    envoyer_reponse(client, "200 OK", "Salle ajoutee avec succes.");
                }
            } else if (strcmp(action, "verify") == 0) {
                reservation r = {0};
                char hdeb_str[32], hfin_str[32], nb_str[32];
                extraire_champ(body, "name", r.nom_client, sizeof(r.nom_client));
                extraire_champ(body, "nomsalle", r.salle, sizeof(r.salle));
                extraire_champ(body, "date", r.date, sizeof(r.date));
                extraire_champ(body, "heur_debut", hdeb_str, sizeof(hdeb_str));
                extraire_champ(body, "heur_fin", hfin_str, sizeof(hfin_str));
                extraire_champ(body, "nbrepersonne", nb_str, sizeof(nb_str));

                r.heur_debut = heure_vers_float(hdeb_str);
                r.heur_fin = heure_vers_float(hfin_str);
                r.nbre_personne = atoi(nb_str);

                salle s_trouvee = rechercher_salle(liste_salles, r.salle);
                if (r.nom_client[0] == '\0' || r.salle[0] == '\0' || r.date[0] == '\0' ||
                    hdeb_str[0] == '\0' || hfin_str[0] == '\0') {
                    envoyer_reponse(client, "200 OK", "Erreur: veuillez remplir tous les champs.");
                } else if (s_trouvee.nom[0] == '\0') {
                    envoyer_reponse(client, "200 OK", "Erreur: salle introuvable.");
                } else if (!capsuff(&s_trouvee, &r)) {
                    envoyer_reponse(client, "200 OK", "Erreur: capacite insuffisante.");
                } else if (!chauvauchement(r)) {
                    envoyer_reponse(client, "200 OK", "Erreur: chevauchement horaire.");
                } else {
                    float duree = duree_temps(r.heur_debut, r.heur_fin);
                    r.tarif = duree * s_trouvee.tarif_horaire;
                    strcpy(r.status, "confirmee");

                    int prochain_id = 1;
                    FILE *f_id = fopen("reservation.txt", "r");
                    if (f_id) {
                        char l[256];
                        while (fgets(l, sizeof(l), f_id) != NULL) {
                            int id_lu = 0;
                            if (sscanf(l, "%d,", &id_lu) == 1 && id_lu >= prochain_id) {
                                prochain_id = id_lu + 1;
                            }
                        }
                        fclose(f_id);
                    }
                    r.id = prochain_id;

                    FILE *fr = fopen("reservation.txt", "a");
                    if (fr) {
                        fprintf(fr, "%d,%s,%s,%s,%.2f,%.2f,%d,%.2f,%s\n",
                                r.id, r.nom_client, r.salle, r.date,
                                r.heur_debut, r.heur_fin, r.nbre_personne,
                                r.tarif, r.status);
                        fclose(fr);
                    }

                    char facture_ligne[256];
                    snprintf(facture_ligne, sizeof(facture_ligne),
                             "%s,%s,%s,%.2f",
                             r.nom_client, r.salle, r.date, r.tarif);

                    FILE *ff = fopen("factures.txt", "a");
                    if (ff) {
                        fprintf(ff, "%s\n", facture_ligne);
                        fclose(ff);
                    }

                    char msg[512];
                    snprintf(msg, sizeof(msg),
                             "Reservation #%d %s ! Duree: %.2fh | Tarif: %.2f\nFacture: %s",
                             r.id, r.status, duree, r.tarif, facture_ligne);
                    envoyer_reponse(client, "200 OK", msg);
                }
            } else if (strcmp(action, "CANCEL") == 0) {
                char id_str[32];
                extraire_champ(body, "id_reservation", id_str, sizeof(id_str));
                int id_cible = atoi(id_str);

                if (id_cible <= 0) {
                    envoyer_reponse(client, "200 OK", "Erreur: ID de reservation invalide.");
                } else if (annuler_reservation(id_cible)) {
                    char msg[128];
                    snprintf(msg, sizeof(msg), "Reservation #%d annulee avec succes.", id_cible);
                    envoyer_reponse(client, "200 OK", msg);
                } else {
                    envoyer_reponse(client, "200 OK", "Erreur: reservation introuvable.");
                }
            } else if (strcmp(action, "STATS") == 0) {
                char stats_buf[4096];
                generer_statistiques(stats_buf, sizeof(stats_buf));
                envoyer_reponse(client, "200 OK", stats_buf);
            } else {
                envoyer_reponse(client, "200 OK", "Action inconnue.");
            }
        }

        closesocket(client);
    }

    closesocket(srv);
    WSACleanup();
    return 0;
}