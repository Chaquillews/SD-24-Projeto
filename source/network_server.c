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
#include <pthread.h>
#include <sys/time.h>
#include <errno.h>
#include "network_server.h"
#include "network_server-private.h"
#include "list_skel.h"
#include "message-private.h"
#include "sdmessage.pb-c.h"

#define MAX_CLIENTS = 5;

static int server_socket = -1;
static int shutdown_requested = 0;

// Concurrency controls
static pthread_mutex_t g_clients_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;
static int g_active_clients = 0;

#ifndef OP_BUSY
#define OP_BUSY 100
#endif
#ifndef OP_READY
#define OP_READY 101
#endif

static void log_event(const char *event_type, const char *operation, const char *content_type,
                      const char *argument, const struct sockaddr_in *cli_addr) {

    if (!event_type || !cli_addr) return;

    struct timeval tv;
    gettimeofday(&tv, NULL);
    char addrbuf[64];
    const char *ip = inet_ntop(AF_INET, &cli_addr->sin_addr, addrbuf, sizeof(addrbuf));
    int port = ntohs(cli_addr->sin_port);

    pthread_mutex_lock(&g_log_mutex);
    FILE *f = fopen("server.log", "a");
    if (f) {
        fprintf(f, "%ld %s:%d %s", (long)tv.tv_sec, ip ? ip : "0.0.0.0", port, event_type);
        if (operation) fprintf(f, " %s", operation);
        if (content_type) fprintf(f, " %s", content_type);
        if (argument) fprintf(f, " %s", argument);
        fputc('\n', f);
        fclose(f);
    }
    pthread_mutex_unlock(&g_log_mutex);
}

int network_server_init(short port) {
    int sockfd;
    struct sockaddr_in serv_addr;

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if(sockfd < 0) 
        return -1;

    int opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        close(sockfd);
        return -1;
    }

    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = INADDR_ANY;
    serv_addr.sin_port = htons(port);

    if(bind(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        close(sockfd);
        return -1;
    }

    if(listen(sockfd, 5) < 0) {
        close(sockfd);
        return -1;
    }

    server_socket = sockfd;
    return sockfd;
}

struct thread_params {
    int client_sock;
    struct list_t *list;
};

MessageT *network_receive(int client_socket);
int network_send(int client_socket, MessageT *msg);

void *serve_client(void *pars) {
    struct thread_params *params = (struct thread_params *)pars;
    if (!params) 
        pthread_exit(NULL);

    int client_sock = params->client_sock;
    struct list_t *list = params->list;
    struct sockaddr_in cli_addr = {0};
    socklen_t cli_len = sizeof(cli_addr);
    getpeername(client_sock, (struct sockaddr*)&cli_addr, &cli_len);
    free(params);

    // Log CONNECT
    log_event("CONNECT", NULL, NULL, NULL, &cli_addr);

    while(!shutdown_requested) {
        MessageT *req = network_receive(client_sock);
        if (!req) 
            break;

        const char *opname = NULL;
        switch (req->opcode) {
            case MESSAGE_T__OPCODE__OP_ADD:          opname = "OP_ADD"; break;
            case MESSAGE_T__OPCODE__OP_SIZE:         opname = "OP_SIZE"; break;
            case MESSAGE_T__OPCODE__OP_DEL:          opname = "OP_DEL"; break;
            case MESSAGE_T__OPCODE__OP_GET:          opname = "OP_GET"; break;
            case MESSAGE_T__OPCODE__OP_GETMODELS:    opname = "OP_GETMODELS"; break;
            case MESSAGE_T__OPCODE__OP_GETLISTBYTEAR:opname = "OP_GETLISTBYTEAR"; break;
            case MESSAGE_T__OPCODE__OP_ORDER:        opname = "OP_ORDER"; break;
            default:                                  opname = "OP_UNKNOWN"; break;
        }

        const char *ctype = NULL;
        switch (req->c_type) {
            case MESSAGE_T__C_TYPE__CT_NONE:   ctype = "CT_NONE"; break;
            case MESSAGE_T__C_TYPE__CT_DATA:   ctype = "CT_DATA"; break;
            case MESSAGE_T__C_TYPE__CT_MODEL:  ctype = "CT_MODEL"; break;
            case MESSAGE_T__C_TYPE__CT_MARCA:  ctype = "CT_MARCA"; break;
            case MESSAGE_T__C_TYPE__CT_YEAR:   ctype = "CT_YEAR"; break;
            case MESSAGE_T__C_TYPE__CT_LIST:   ctype = "CT_LIST"; break;
            case MESSAGE_T__C_TYPE__CT_RESULT: ctype = "CT_RESULT"; break;
            default:                            ctype = "CT_UNKNOWN"; break;
        }

        const char *arg = NULL;
        if (req->c_type == MESSAGE_T__C_TYPE__CT_MODEL &&
            req->n_models > 0 && req->models && req->models[0]) {
            arg = req->models[0];
        }

        log_event("REQUEST", opname, ctype, arg, &cli_addr);

        if (invoke(req, list) < 0) {
            req->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            req->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            req->result = -1;
        }

        if (network_send(client_sock, req) < 0) {
            message_t__free_unpacked(req, NULL);
            break;
        }
        message_t__free_unpacked(req, NULL);
    }

    close(client_sock);
    // Log CLOSE
    log_event("CLOSE", NULL, NULL, NULL, &cli_addr);

    pthread_mutex_lock(&g_clients_mutex);
    if (g_active_clients > 0) g_active_clients--;
    pthread_mutex_unlock(&g_clients_mutex);
    return NULL;
}

int network_main_loop(int listening_socket, struct list_t *list) {
    while(!shutdown_requested) {
        struct sockaddr_in cli_addr;
        socklen_t clilen = sizeof(cli_addr);
        int newsock = accept(listening_socket, (struct sockaddr*)&cli_addr, &clilen);

        if(newsock < 0) {
            if(shutdown_requested) 
                break;
            return -1;
        }

        int reject = 0;
        pthread_mutex_lock(&g_clients_mutex);
        if (g_active_clients >= 5) {
            reject = 1;
        } else {
            g_active_clients++;
        }
        pthread_mutex_unlock(&g_clients_mutex);

        MessageT status = MESSAGE_T__INIT;
        status.c_type = MESSAGE_T__C_TYPE__CT_NONE;
        status.result = 0;
        status.opcode = reject ? OP_BUSY : OP_READY;

        if (network_send(newsock, &status) < 0) {
            close(newsock);
            
            if (!reject) {
                pthread_mutex_lock(&g_clients_mutex);
                if (g_active_clients > 0) g_active_clients--;
                pthread_mutex_unlock(&g_clients_mutex);
            }
            continue;
        }

        if (reject) {
            close(newsock);
            continue;
        }

        pthread_t tid;
        struct thread_params *args = malloc(sizeof(*args));
        if(!args) { 
            close(newsock); 
            pthread_mutex_lock(&g_clients_mutex);
            if (g_active_clients > 0) g_active_clients--;
            pthread_mutex_unlock(&g_clients_mutex);
            continue; 
        }

        args->client_sock = newsock;
        args->list = list;

        pthread_create(&tid, NULL, serve_client, args);
        pthread_detach(tid);
    }
    return 0;
}

MessageT *network_receive(int client_socket) {
    uint32_t net_len;
    if (read_all(client_socket, &net_len, sizeof(net_len)) > 0) {
        return NULL;
    }
    
    uint32_t len = ntohl(net_len);
    if(len == 0) return NULL;

    uint8_t *buf = malloc(len);
    if(!buf) return NULL;

    if(read_all(client_socket, buf, (int)len) < 0) {
        free(buf);
        return NULL;
    }

    MessageT *msg = message_t__unpack(NULL, len, buf);
    free(buf);
    return msg;
}

int network_send(int client_socket, MessageT *msg) {
    size_t len = message_t__get_packed_size(msg);
    uint8_t *buf = (uint8_t*)malloc(len);
    if(!buf)  
        return -1;
    
    message_t__pack(msg, buf);
    uint32_t net_len = htonl((uint32_t)len);

    if(write_all(client_socket, &net_len, sizeof(net_len)) < 0) {
        free(buf);
        return -1;
    }

    if(write_all(client_socket, buf, (int)len) < 0) {
        free(buf);
        return -1;
    }

    free(buf);
    return 0;
}

int network_server_close(int socket) {
    if(socket >= 0) {
        close(socket);
        if(socket == server_socket) 
            server_socket = -1;

        return 0;
    }

    return -1;
}

void network_server_request_shutdown(void) {
    shutdown_requested = 1;
    if(server_socket >= 0) 
        close(server_socket);
}
 