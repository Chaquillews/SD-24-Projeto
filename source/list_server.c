/*
    Grupo SD-24
    Danilo Kovalchuk nº61850
    Miguel Neves nº61819
    Chaquil Lewis nº58812
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "list_skel.h"
#include "sdmessage.pb-c.h"
#include "message-private.h"
#include "network_server.h"

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int port = atoi(argv[1]);
    if (port <= 0) {
        fprintf(stderr, "Porto inválido.\n");
        return EXIT_FAILURE;
    }

    struct list_t *list = list_skel_init();
    if (!list) {
        fprintf(stderr, "Erro ao inicializar a lista.\n");
        return EXIT_FAILURE;
    }

    int sock = network_server_init((short)port);
    if (sock < 0) {
        perror("Erro a iniciar servidor");
        list_skel_destroy(list);
        return EXIT_FAILURE;
    }

    printf("Servidor à escuta na porta %d...\n", port);

    int r = network_main_loop(sock, list);

    network_server_close(sock);
    list_skel_destroy(list);

    return (r == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}