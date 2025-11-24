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
#include <errno.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include "network_client.h"
#include "client_stub-private.h"
#include "message-private.h"
#include "sdmessage.pb-c.h"
 
int network_connect(struct rlist_t *rlist) {
    if (!rlist || !rlist->server_address || rlist->server_port <= 0) {
        fprintf(stderr, "network_connect: argumentos inválidos\n");
        return -1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("network_connect: socket");
        return -1;
    }

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(rlist->server_port);

    if (inet_pton(AF_INET, rlist->server_address, &serv_addr.sin_addr) <= 0) {
        perror("network_connect: inet_pton");
        close(sock);
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("network_connect: connect");
        close(sock);
        return -1;
    }

    // Immediately expect status message OP_READY / OP_BUSY
    uint32_t net_len;
    if (read_all(sock, &net_len, sizeof(net_len)) != 0) {
        perror("network_connect: status read len");
        close(sock);
        return -1;
    }
    uint32_t len = ntohl(net_len);
    if (len == 0) {
        fprintf(stderr, "network_connect: status empty\n");
        close(sock);
        return -1;
    }
    uint8_t *buf = malloc(len);
    if (!buf) {
        fprintf(stderr, "network_connect: malloc status\n");
        close(sock);
        return -1;
    }
    if (read_all(sock, buf, (int)len) != 0) {
        perror("network_connect: status read payload");
        free(buf);
        close(sock);
        return -1;
    }
    MessageT *status = message_t__unpack(NULL, len, buf);
    free(buf);
    if (!status) {
        fprintf(stderr, "network_connect: status unpack failed\n");
        close(sock);
        return -1;
    }

    int ok = 0;
    if (status->opcode == 101 /* OP_READY */) {
        ok = 1;
    } else if (status->opcode == 100 /* OP_BUSY */) {
        printf("Server busy. Try again later.\n");
        ok = 0;
    } else {
        fprintf(stderr, "network_connect: unexpected status opcode %d\n", status->opcode);
    }
    message_t__free_unpacked(status, NULL);
    if (!ok) {
        close(sock);
        return -1;
    }

    rlist->sockfd = sock;
    return 0;
}

MessageT *network_send_receive(struct rlist_t *rlist, MessageT *msg) {
    if (!rlist || rlist->sockfd < 0 || !msg) {
        fprintf(stderr, "network_send_receive: argumentos inválidos\n");
        return NULL;
    }

    int sock = rlist->sockfd;

    size_t msg_len = message_t__get_packed_size(msg);
    uint8_t *outbuf = malloc(msg_len);
    if (!outbuf) {
        fprintf(stderr, "network_send_receive: malloc falhou\n");
        return NULL;
    }
    message_t__pack(msg, outbuf);

    uint32_t net_len = htonl((uint32_t)msg_len);

    if (write_all(sock, &net_len, sizeof(net_len)) != 0) {
        perror("network_send_receive: erro write_all (len)");
        free(outbuf);
        return NULL;
    }

    if (write_all(sock, outbuf, (int)msg_len) != 0) {
        perror("network_send_receive: erro write_all (payload)");
        free(outbuf);
        return NULL;
    }
    free(outbuf);

    uint32_t resp_net_len;
    if (read_all(sock, &resp_net_len, sizeof(resp_net_len)) != 0) {
        perror("network_send_receive: erro read_all (resp_len)");
        return NULL;
    }

    uint32_t resp_len = ntohl(resp_net_len);
    if (resp_len == 0) {
        fprintf(stderr, "network_send_receive: resposta vazia\n");
        return NULL;
    }

    uint8_t *inbuf = malloc(resp_len);
    if (!inbuf) {
        fprintf(stderr, "network_send_receive: malloc falhou (resp_payload)\n");
        return NULL;
    }

    if (read_all(sock, inbuf, (int)resp_len) != 0) {
        perror("network_send_receive: erro read_all (resp_payload)");
        free(inbuf);
        return NULL;
    }

    MessageT *reply = message_t__unpack(NULL, resp_len, inbuf);
    free(inbuf);

    if (!reply) {
        fprintf(stderr, "network_send_receive: message_t__unpack falhou\n");
        return NULL;
    }

    return reply;
}

int network_close(struct rlist_t *rlist) {
    if (!rlist)
        return -1;

    if (rlist->sockfd >= 0) {
        if (close(rlist->sockfd) < 0) {
            perror("network_close: close");
            rlist->sockfd = -1;
            return -1;
        }
        rlist->sockfd = -1;
    }

    return 0;
}
