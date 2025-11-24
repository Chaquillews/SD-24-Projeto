/*
    Grupo SD-24
    Danilo Kovalchuk nº61850
    Miguel Neves nº61819
    Chaquil Lewis nº58812
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "list_skel.h"
#include "list.h"
#include "data.h"
#include "sdmessage.pb-c.h"
#include "list-private.h"
#include <pthread.h>

static struct list_t *global_list = NULL;
static pthread_mutex_t g_list_mutex = PTHREAD_MUTEX_INITIALIZER;

struct list_t *list_skel_init() {
    if (global_list != NULL)
        return global_list;

    global_list = list_create();
    if (!global_list)
        return NULL;

    return global_list;
}

int list_skel_destroy(struct list_t *list) {
    if (!list)
        return -1;

    int res = list_destroy(list);
    global_list = NULL;
    return res;
}

/*
 *Função extra para criar um novo Data* (protobuf) a partir de data_t (cópia profunda) 
 */
static Data *alloc_proto_from_data(const struct data_t *src) {
    if (!src) return NULL;
    Data *d = (Data*)malloc(sizeof(Data));
    if (!d) return NULL;
    data__init(d);
    d->ano = src->ano;
    d->preco = src->preco;
    d->marca = (Marca)src->marca;
    d->combustivel = (Combustivel)src->combustivel;
    d->modelo = strdup(src->modelo ? src->modelo : "");
    return d;
}

int invoke(MessageT *msg, struct list_t *list) {
    if (!msg || !list) return -1;

    pthread_mutex_lock(&g_list_mutex);

    switch (msg->opcode) {
    case MESSAGE_T__OPCODE__OP_ADD: {
        if (!msg->data || msg->c_type != MESSAGE_T__C_TYPE__CT_DATA) {
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;
            return -1;
        }
        struct data_t *car = data_create(msg->data->ano,
                                         msg->data->preco,
                                         (enum marca_t)msg->data->marca,
                                         msg->data->modelo,
                                         (enum combustivel_t)msg->data->combustivel);
        if (!car) {
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;
            pthread_mutex_unlock(&g_list_mutex);
            return -1;
        }

        int res = list_add(list, car);
        msg->opcode = (res == 0) ? MESSAGE_T__OPCODE__OP_ADD + 1 : MESSAGE_T__OPCODE__OP_ERROR;
        msg->c_type = MESSAGE_T__C_TYPE__CT_RESULT;
        msg->result = res;

        pthread_mutex_unlock(&g_list_mutex);
        return 0;
    }

    case MESSAGE_T__OPCODE__OP_SIZE: {
        msg->opcode = MESSAGE_T__OPCODE__OP_SIZE + 1;
        msg->c_type = MESSAGE_T__C_TYPE__CT_RESULT;
        msg->result = list_size(list);
        pthread_mutex_unlock(&g_list_mutex);
        return 0;
    }

    case MESSAGE_T__OPCODE__OP_DEL: {
        if (msg->c_type != MESSAGE_T__C_TYPE__CT_MODEL || msg->n_models < 1 || !msg->models || !msg->models[0]) {
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;
            pthread_mutex_unlock(&g_list_mutex);
            return -1;
        }
        int res = list_remove_by_model(list, msg->models[0]);
        msg->opcode = (res >= 0) ? MESSAGE_T__OPCODE__OP_DEL + 1 : MESSAGE_T__OPCODE__OP_ERROR;
        msg->c_type = MESSAGE_T__C_TYPE__CT_RESULT;
        msg->result = res;

        pthread_mutex_unlock(&g_list_mutex);
        return 0;
    }

    case MESSAGE_T__OPCODE__OP_GET: {
        if (msg->c_type == MESSAGE_T__C_TYPE__CT_MARCA) {
            enum marca_t m = (enum marca_t)msg->result;
            struct data_t *found = list_get_by_marca(list, m);

            if (!found) {
                msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
                msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
                msg->result = -1;
                pthread_mutex_unlock(&g_list_mutex);
                return 0;
            }

            msg->data   = alloc_proto_from_data(found);
            msg->opcode = MESSAGE_T__OPCODE__OP_GET + 1;
            msg->c_type = MESSAGE_T__C_TYPE__CT_DATA;
            msg->result = 0;

            pthread_mutex_unlock(&g_list_mutex);
            return 0;
        }

        msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
        msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
        msg->result = -1;

        pthread_mutex_unlock(&g_list_mutex);
        return 0;
    }

    case MESSAGE_T__OPCODE__OP_GETMODELS: {
        char **models = list_get_model_list(list);
        if (!models) {
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;

            pthread_mutex_unlock(&g_list_mutex);
            return 0;
        }

        int count = 0; 
        while (models[count]) 
            count++;

        msg->models = (char**)malloc(sizeof(char*) * count);
        if (!msg->models) {
            list_free_model_list(models);
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;
            pthread_mutex_unlock(&g_list_mutex);
            return 0;
        }

        for (int i = 0; i < count; i++) {
            msg->models[i] = strdup(models[i] ? models[i] : "");
        }

        msg->n_models = count;
        list_free_model_list(models);
        msg->opcode = MESSAGE_T__OPCODE__OP_GETMODELS + 1;
        msg->c_type = MESSAGE_T__C_TYPE__CT_LIST;
        msg->result = 0;
        pthread_mutex_unlock(&g_list_mutex);
        return 0;
    }

    case MESSAGE_T__OPCODE__OP_GETLISTBYTEAR: {
        if (msg->c_type != MESSAGE_T__C_TYPE__CT_YEAR) {
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;
            pthread_mutex_unlock(&g_list_mutex);
            return 0;
        }
        int year = msg->result;
        struct data_t **arr = list_get_by_year(list, year);
        if (!arr) {
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;
            pthread_mutex_unlock(&g_list_mutex);
            return 0;
        }

        size_t n = 0; 
        while (arr[n]) n++;

        msg->cars = (Data**)malloc(sizeof(Data*) * n);
        if (!msg->cars) {
            free(arr);
            msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
            msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
            msg->result = -1;
            pthread_mutex_unlock(&g_list_mutex);
            return 0;
        }

        for (size_t i = 0; i < n; i++) {
            msg->cars[i] = alloc_proto_from_data(arr[i]);
        }

        msg->n_cars = n;
        free(arr); 
        msg->opcode = MESSAGE_T__OPCODE__OP_GETLISTBYTEAR + 1;
        msg->c_type = MESSAGE_T__C_TYPE__CT_LIST;
        msg->result = (int)n;
        pthread_mutex_unlock(&g_list_mutex);
        return 0;
    }

    case MESSAGE_T__OPCODE__OP_ORDER: {
        int r = list_order_by_year(list);
        msg->opcode = (r == 0) ? MESSAGE_T__OPCODE__OP_ORDER + 1 : MESSAGE_T__OPCODE__OP_ERROR;
        msg->c_type = MESSAGE_T__C_TYPE__CT_RESULT;
        msg->result = r;
        pthread_mutex_unlock(&g_list_mutex);
        return 0;
    }
    
    default:
        msg->opcode = MESSAGE_T__OPCODE__OP_ERROR;
        msg->c_type = MESSAGE_T__C_TYPE__CT_NONE;
        msg->result = -1;
        pthread_mutex_unlock(&g_list_mutex);
        return -1;
    }
}
