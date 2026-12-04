#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/comandos.h"

int escolherComando(int contagem_argumentos, char *vetor_argumentos[], char *usuario_logado) {
    char *comando = vetor_argumentos[0];

    if (strcmp(comando, "") == 0) {
        return EXIT_SUCCESS;
    } else if (strcmp(comando, "ajuda") == 0) {
       ajuda(contagem_argumentos, vetor_argumentos);
    } else if (strcmp(comando, "sair") == 0) {
        sair();
    } else if (strcmp(comando, "ec") == 0) {
        ec(contagem_argumentos, vetor_argumentos);
    } else if (strcmp(comando, "criar") == 0) {
       criar(contagem_argumentos, vetor_argumentos);
    } else if (strcmp(comando, "cat") == 0) {
        cat(contagem_argumentos, vetor_argumentos);
    } else if (strcmp(comando, "cesar") == 0) {
        cesar(contagem_argumentos, vetor_argumentos);
    } else if (strcmp(comando, "hill") == 0) {
        hill(contagem_argumentos, vetor_argumentos);
    } else if (strcmp(comando, "registrar") == 0) {
        registrar(contagem_argumentos, vetor_argumentos);
    } else if (strcmp(comando, "login") == 0) {
        login(contagem_argumentos, vetor_argumentos, usuario_logado);
    } else if (strcmp(comando, "logout") == 0) {
        logout(contagem_argumentos, usuario_logado);
    } else if (strcmp(comando, "quem-sou") == 0) {
        quemSou(contagem_argumentos, usuario_logado);
    } else {
        fprintf(stderr, "terminal: %s comando invalido.\n", comando);
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
