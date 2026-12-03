#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "../../include/comandos.h"
#include "../../include/controle_de_sessao.h"

int buscarUsuario(const char *usuario, char *senha_guardada, int tamanho_senha_guardada);

int login(int contagem_argumentos, char *vetor_argumentos[], char *usuario_logado) {
    if (contagem_argumentos != 2) {
        fprintf(stderr, "login: quantidade de argumentos invalida\n");
        fprintf(stderr, "Uso: login <usuario>\n");
        return EXIT_FAILURE;
    }

    if (usuario_logado[0] != '\0') {
        fprintf(stderr, "login: ja existe uma sessao de %s; use logout antes\n", usuario_logado);
        return EXIT_FAILURE;
    }

    const char *usuario = vetor_argumentos[1];
    char senha_guardada[TAMANHO_SENHA_TRANSFORMADA];
    int usuario_existe = 0;

    if (strlen(usuario) <= TAMANHO_MAX_USUARIO) {
        usuario_existe = buscarUsuario("login", usuario, senha_guardada, sizeof(senha_guardada));
    }

    if (usuario_existe == -1) return EXIT_FAILURE;

    char senha[TAMANHO_MAX_SENHA + 2];
    
    printf("Digite a senha: ");
    if (!fgets(senha, sizeof(senha), stdin)) {
        fprintf(stderr, "login: erro ao ler a senha\n");
        return EXIT_FAILURE;
    }
    
    const int tamanho = strlen(senha);

    if (tamanho > 0 && senha[tamanho - 1] == '\n') {
        senha[tamanho - 1] = '\0';
    } else {
        fprintf(stderr, "login: senha muito longa (maximo %d caracteres)\n", tamanho - 2);
        return EXIT_FAILURE;
    }

    char senha_transformada[TAMANHO_SENHA_TRANSFORMADA];

    if (transformarSenha(senha, senha_transformada, sizeof(senha_transformada)) == EXIT_FAILURE) {
        fprintf(stderr, "login: nao foi possivel transformar a senha\n");
        return EXIT_FAILURE;
    }

    if (usuario_existe == 0 || strcmp(senha_transformada, senha_guardada) != 0) {
        fprintf(stderr, "login: usuario inexistente ou senha incorreta\n");
        return EXIT_FAILURE;
    }
    
    snprintf(usuario_logado, sizeof(usuario), "%s", usuario);
    printf("Sessao iniciada: %s\n", usuario);

    return EXIT_SUCCESS;
}
