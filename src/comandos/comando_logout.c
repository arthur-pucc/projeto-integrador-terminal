#include <stdio.h>
#include <stdlib.h>

int logout(int contagem_argumentos, char *usuario_logado) {
    if (contagem_argumentos != 1) {
        fprintf(stderr, "logout: quantidade de argumentos invalida\n");
        fprintf(stderr, "Uso: logout\n");
        return EXIT_FAILURE;
    }

    if (usuario_logado[0] == '\0') {
        fprintf(stderr, "logout: nao ha usuario logado\n");
        return EXIT_FAILURE;
    }

    printf("Sessao do usuario %s encerrada.\n", usuario_logado);

    usuario_logado[0] = '\0';

    return EXIT_SUCCESS;
}
