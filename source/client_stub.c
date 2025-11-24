/*
    Grupo SD-24
    Danilo Kovalchuk nº61850
    Miguel Neves nº61819
    Chaquil Lewis nº58812
*/
#define _GNU_SOURCE
#include "client_stub.h"
#include "client_stub-private.h"
#include "sdmessage.pb-c.h"
#include "network_client.h"
#include "data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Função auxiliar para separar "host:port" 
 */
static int parse_address_port(const char *address_port, char **address, int *port)
{
    if (!address_port || !address || !port)
        return -1;

    const char *sep = strchr(address_port, ':');
    if (!sep)
        return -1;

    size_t host_len = sep - address_port;
    *address = malloc(host_len + 1);
    if (!*address)
        return -1;

    strncpy(*address, address_port, host_len);
    (*address)[host_len] = '\0';
    *port = atoi(sep + 1);

    return 0;
}

struct rlist_t *rlist_connect(char *address_port)
{
    if (!address_port)
        return NULL;

    struct rlist_t *rlist = malloc(sizeof(struct rlist_t));
    if (!rlist)
        return NULL;

    if (parse_address_port(address_port, &rlist->server_address, &rlist->server_port) < 0) {
        free(rlist);
        return NULL;
    }

    if (network_connect(rlist) < 0) { 
        free(rlist->server_address);
        free(rlist);
        return NULL;
    }

    return rlist;
}


int rlist_disconnect(struct rlist_t *rlist)
{
    if (!rlist)
        return -1;

    network_close(rlist); 
    free(rlist->server_address);
    free(rlist);
    return 0;
}

int rlist_add(struct rlist_t *rlist, struct data_t *car)
{
    if (!rlist || !car)
        return -1;

    MessageT msg = MESSAGE_T__INIT;
    msg.opcode = MESSAGE_T__OPCODE__OP_ADD;
    msg.c_type = MESSAGE_T__C_TYPE__CT_DATA;

    msg.data = malloc(sizeof(Data));
    if (!msg.data)
        return -1;

    data__init(msg.data);
    msg.data->ano = car->ano;
    msg.data->preco = car->preco;
    msg.data->marca = (Marca)car->marca;
    msg.data->combustivel = (Combustivel)car->combustivel;
    msg.data->modelo = strdup(car->modelo);

    MessageT *resp = network_send_receive(rlist, &msg); 

    free(msg.data->modelo);
    free(msg.data);

    if (!resp)
        return -1;

    int result = (resp->opcode == MESSAGE_T__OPCODE__OP_ADD + 1) ? 0 : -1;
    message_t__free_unpacked(resp, NULL);
    return result;
}

int rlist_remove_by_model(struct rlist_t *rlist, const char *modelo)
{
    if (!rlist || !modelo)
        return -1;

    MessageT msg = MESSAGE_T__INIT;
    msg.opcode = MESSAGE_T__OPCODE__OP_DEL;
    msg.c_type = MESSAGE_T__C_TYPE__CT_MODEL;
    msg.n_models = 1;
    msg.models = malloc(sizeof(char *));
    msg.models[0] = (char *)modelo;

    MessageT *resp = network_send_receive(rlist, &msg); 
    free(msg.models);

    if (!resp)
        return -1;

    int result = (resp->opcode == MESSAGE_T__OPCODE__OP_DEL + 1) ? resp->result : -1;
    message_t__free_unpacked(resp, NULL);
    return result;
}

struct data_t *rlist_get_by_marca(struct rlist_t *rlist, enum marca_t marca)
{
    if (!rlist)
        return NULL;

    MessageT msg = MESSAGE_T__INIT;
    msg.opcode = MESSAGE_T__OPCODE__OP_GET;
    msg.c_type = MESSAGE_T__C_TYPE__CT_MARCA;
    msg.result = marca;

    MessageT *resp = network_send_receive(rlist, &msg); 
    if (!resp || !resp->data)
        return NULL;

    struct data_t *d = data_create(
        resp->data->ano,
        resp->data->preco,
        (enum marca_t)resp->data->marca,
        resp->data->modelo,
        (enum combustivel_t)resp->data->combustivel);

    message_t__free_unpacked(resp, NULL);
    return d;
}

struct data_t **rlist_get_by_year(struct rlist_t *rlist, int ano)
{
    if (!rlist)
        return NULL;

    MessageT msg = MESSAGE_T__INIT;
    msg.opcode = MESSAGE_T__OPCODE__OP_GETLISTBYTEAR;
    msg.c_type = MESSAGE_T__C_TYPE__CT_YEAR;
    msg.result = ano;

    MessageT *resp = network_send_receive(rlist, &msg); 
    if (!resp || resp->n_cars == 0)
        return NULL;

    struct data_t **cars = malloc((resp->n_cars + 1) * sizeof(struct data_t *));
    for (size_t i = 0; i < resp->n_cars; i++) {
        Data *d = resp->cars[i];
        cars[i] = data_create(d->ano, d->preco, (enum marca_t)d->marca, d->modelo, (enum combustivel_t)d->combustivel);
    }
    cars[resp->n_cars] = NULL;

    message_t__free_unpacked(resp, NULL);
    return cars;
}

int rlist_order_by_year(struct rlist_t *rlist)
{
    if (!rlist)
        return -1;

    MessageT msg = MESSAGE_T__INIT;
    msg.opcode = MESSAGE_T__OPCODE__OP_ORDER;
    msg.c_type = MESSAGE_T__C_TYPE__CT_NONE;

    MessageT *resp = network_send_receive(rlist, &msg); 
    if (!resp)
        return -1;

    int result = (resp->opcode == MESSAGE_T__OPCODE__OP_ORDER + 1) ? 0 : -1;
    message_t__free_unpacked(resp, NULL);
    return result;
}

int rlist_size(struct rlist_t *rlist)
{
    if (!rlist)
        return -1;

    MessageT msg = MESSAGE_T__INIT;
    msg.opcode = MESSAGE_T__OPCODE__OP_SIZE;
    msg.c_type = MESSAGE_T__C_TYPE__CT_NONE;

    MessageT *resp = network_send_receive(rlist, &msg); 
    if (!resp)
        return -1;

    int result = (resp->opcode == MESSAGE_T__OPCODE__OP_SIZE + 1) ? resp->result : -1;
    message_t__free_unpacked(resp, NULL);
    return result;
}


char **rlist_get_model_list(struct rlist_t *rlist)
{
    if (!rlist)
        return NULL;

    MessageT msg = MESSAGE_T__INIT;
    msg.opcode = MESSAGE_T__OPCODE__OP_GETMODELS;
    msg.c_type = MESSAGE_T__C_TYPE__CT_NONE;

    MessageT *resp = network_send_receive(rlist, &msg); 
    if (!resp || resp->n_models == 0)
        return NULL;

    char **models = malloc((resp->n_models + 1) * sizeof(char *));
    for (size_t i = 0; i < resp->n_models; i++)
        models[i] = strdup(resp->models[i]);
    models[resp->n_models] = NULL;

    message_t__free_unpacked(resp, NULL);
    return models;
}

int rlist_free_model_list(char **models)
{
    if (!models)
        return -1;
    for (size_t i = 0; models[i] != NULL; i++)
        free(models[i]);
    free(models);
    return 0;
}
