/*
    Grupo SD-24
    Danilo Kovalchuk nº61850
    Miguel Neves nº61819
    Chaquil Lewis nº58812
*/
#include <unistd.h>
#include <errno.h>
#include "message-private.h"

int write_all(int sock, void *buf, int len) {
    int total = 0;
    char *ptr = (char *)buf;

    while (total < len) {
        ssize_t n = write(sock, ptr + total, len - total);
        if (n <= 0) {
            if (errno == EINTR) continue; 
            return -1; 
        }
        total += (int)n;
    }
    return 0;
}

int read_all(int sock, void *buf, int len) {
    int total = 0;
    char *ptr = (char *)buf;

    while (total < len) {
        ssize_t n = read(sock, ptr + total, len - total);
        if (n < 0) {
            if (errno == EINTR) continue; 
            return -1; 
        }
        if (n == 0) return -1; 
        total += (int)n;
    }
    return 0;
}
