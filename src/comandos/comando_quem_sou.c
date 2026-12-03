#include <stdio.h>
#include <stdlib.h>

int quemSou(int contagem_argumentos, const char *usuario_logado) {
    if (contagem_argumentos != 1) {
        fprintf(stderr, "quem-sou: quantidade de argumentos invalida\n");
        fprintf(stderr, "Uso: quem-sou\n");
        return EXIT_FAILURE;
    }

    if (usuario_logado[0] == '\0') {
        printf("Nenhum usuario logado.\n");
    } else {
        printf("Usuario logado: %s.\n", usuario_logado);
    }

    return EXIT_SUCCESS;
}
