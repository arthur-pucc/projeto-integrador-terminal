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
        usuario_existe = buscarUsuario(usuario, senha_guardada, sizeof(senha_guardada));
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

int buscarUsuario(const char *usuario, char *senha_guardada, int tamanho_senha_guardada) {
    FILE *arquivo = fopen(NOME_ARQUIVO_REGISTROS, "r");

    if (!arquivo) {
        if (errno == ENOENT) return 0;

        fprintf(stderr, "login: %s: nao foi possivel abrir o arquivo de usuarios: %s\n", NOME_ARQUIVO_REGISTROS, strerror(errno));
        return -1;
    }

    char linha[TAMANHO_MAX_USUARIO + 1 + TAMANHO_SENHA_TRANSFORMADA + 2]; 
    int encontrou = 0;

    while (!encontrou && fgets(linha, sizeof(linha), arquivo) != NULL) {
        char *usuario_arquivo = strtok(linha, " ");
        char *senha_arquivo = strtok(NULL, " ");

        if (!usuario_arquivo || !senha_arquivo || strcmp(usuario_arquivo, usuario) != 0) continue;

        if (senha_guardada) {
            if ((int) strlen(senha_arquivo) >= tamanho_senha_guardada) continue; // Ignora caso, de alguma forma, exista senha com mais que o maximo de tamanho

            snprintf(senha_guardada, sizeof(senha_arquivo), "%s", senha_arquivo);
        }

        encontrou = 1;
    }

    if (fclose(arquivo) != 0) {
        fprintf(stderr, "login: nao foi possivel fechar o arquivo de usuarios: %s\n", strerror(errno));
        return -1;
    }

    return encontrou;
}
