/*
    Grupo SD-24
    Danilo Kovalchuk nº61850
    Miguel Neves nº61819
    Chaquil Lewis nº58812
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "client_stub.h"

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <endereco:porto>\n", argv[0]);
        return EXIT_FAILURE;
    }

    struct rlist_t *rlist = rlist_connect(argv[1]);
    if (!rlist) {
        fprintf(stderr, "Erro ao conectar ao servidor.\n");
        return EXIT_FAILURE;
    }

    printf("Ligado ao servidor em %s\n", argv[1]);
    printf("Comandos disponíveis:\n");
    printf("  add <modelo> <ano> <preco> <marca:0-4> <combustivel:0-3>\n");
    printf("  remove <modelo>\n");
    printf("  get_by_marca <marca:0-4>\n");
    printf("  get_by_year <ano>\n");
    printf("  get_list_ordered_by_year\n");
    printf("  get_model_list\n");
    printf("  size\n");
    printf("  help\n");
    printf("  quit\n\n");

    char input[256];
    while (1) {
        printf("> ");
        if (!fgets(input, sizeof(input), stdin)) break;

        char *cmd = strtok(input, " \n");
        if (!cmd) continue;

        if (strcmp(cmd, "add") == 0) {
            char *modelo = strtok(NULL, " \n");
            char *ano_str = strtok(NULL, " \n");
            char *preco_str = strtok(NULL, " \n");
            char *marca_str = strtok(NULL, " \n");
            char *combustivel_str = strtok(NULL, " \n");

            if (!modelo || !ano_str || !preco_str || !marca_str || !combustivel_str) {
                printf("Uso: add <modelo> <ano> <preco> <marca> <combustivel>\n");
                continue;
            }

            struct data_t *car = data_create(atoi(ano_str), atof(preco_str),
                                             atoi(marca_str), modelo, atoi(combustivel_str));

            if (rlist_add(rlist, car) == 0)
                printf("Carro adicionado!\n");
            else
                printf("Erro ao adicionar carro!\n");

            data_destroy(car);
        }

        else if (strcmp(cmd, "remove") == 0) {
            char *modelo = strtok(NULL, " \n");
            if (!modelo) {
                printf("Uso: remove <modelo>\n");
                continue;
            }

            int ret = rlist_remove_by_model(rlist, modelo);
            if (ret == 0)
                printf("Carro removido!\n");
            else if (ret == 1)
                printf("Carro não encontrado!\n");
            else
                printf("Erro ao remover carro!\n");
        }

        else if (strcmp(cmd, "get_by_year") == 0) {
            char *ano_str = strtok(NULL, " \n");
            if (!ano_str) {
                printf("Uso: get_ordered_by_year <ano>\n");
                continue;
            }

            struct data_t **cars = rlist_get_by_year(rlist, atoi(ano_str));
            if (!cars) {
                printf("Erro ou nenhum carro encontrado!\n");
                continue;
            }

            printf("Carros do ano %s:\n", ano_str);
            for (int i = 0; cars[i] != NULL; i++) {
                printf("  %s %d %.2f\n", cars[i]->modelo, cars[i]->ano, cars[i]->preco);
            }
            free(cars);
        }

        else if (strcmp(cmd, "get_by_marca") == 0) {
            char *marca_str = strtok(NULL, " \n");
            if (!marca_str) {
                printf("Uso: get_by_marca <marca>\n");
                continue;
            }
            enum marca_t marca = atoi(marca_str); 
            struct data_t *car = rlist_get_by_marca(rlist, marca);
            if (car) {
                printf("Modelo: %s \n", car->modelo);
                printf("Ano: %d \n",  car->ano); 
                printf("Preço: %.2f\n", car->preco);
                printf("Marca: %d \n", car->marca);
                printf("Combustível: %d \n", car->combustivel);
            }else{
                printf("Nenhum carro encontrado!\n");
            }
        }

        else if (strcmp(cmd, "get_list_ordered_by_year") == 0) {
            if (rlist_order_by_year(rlist) != 0) {
                printf("Erro ao ordenar lista.\n");
            } else {
                    for (int i = 0;  i != 5; i++) {
                        struct data_t *car = rlist_get_by_marca(rlist, i); 
                        if (car != NULL) {
                            printf("Modelo: %s\n", car->modelo);
                            printf("Ano: %d\n", car->ano);
                            printf("Preço: %.2f\n", car->preco);
                            printf("Marca: %d\n", car->marca);
                            printf("Combustível: %d\n", car->combustivel);
                            data_destroy(car);
                        }
                    }
            }
            
        }

        else if (strcmp(cmd, "get_model_list") == 0) {
            char **models = rlist_get_model_list(rlist);
            if (!models) {
                printf("Erro ao obter lista de modelos!\n");
                continue;
            }
            for (int i = 0; models[i] != NULL; i++)
                printf("Modelo:  %s\n", models[i]);
            rlist_free_model_list(models);
        }

        else if (strcmp(cmd, "size") == 0) {
            int sz = rlist_size(rlist);
            if (sz >= 0)
                printf("Tamanho atual da lista: %d\n", sz);
            else
                printf("Erro ao obter tamanho da lista!\n");
        }

        else if (strcmp(cmd, "help") == 0) {
            printf("Comandos disponíveis:\n");
            printf("  add <modelo> <ano> <preco> <marca:0-4> <combustivel:0-3>\n");
            printf("  remove <modelo>\n");
            printf("  get_by_marca <marca:0-4>\n");
            printf("  get_by_year <ano>\n");
            printf("  get_list_ordered_by_year\n");
            printf("  get_model_list\n");
            printf("  size\n");
            printf("  help\n");
            printf("  quit\n\n");
        }

        else if (strcmp(cmd, "quit") == 0) {
            break;
        }

        else {
            printf("Comando desconhecido.\n");
        }
    }

    rlist_disconnect(rlist);
    printf("Ligação encerrada.\n");
    return 0;
}
