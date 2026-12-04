#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "../include/controle_de_sessao.h"
#include "../include/hill.h"

#define CHAVE_SENHAS "PROJETOPI"

int transformarSenha(const char *senha, char *senha_transformada, int tamanho_senha_transformada) {
    int tamanho_senha = strlen(senha);

    if (2 * tamanho_senha + 3 > tamanho_senha_transformada) return EXIT_FAILURE;

    int j = 0;

    for (int i = 0; i < tamanho_senha; i++) {
        unsigned char caractere = senha[i]; // unsigned para transfomar acentos em 128 a 255, nao negativos

        senha_transformada[j] = 'A' + caractere / 16;
        j++;
        senha_transformada[j] = 'A' + caractere % 16;
        j++;
    }

    senha_transformada[j] = '\0';

    return cifrarComHill(senha_transformada, CHAVE_SENHAS);
}

int lerSenha(const char *comando, const char *mensagem_senha, char *senha, int tamanho_senha) {
    printf("%s", mensagem_senha);
    fflush(stdout);

    if (!fgets(senha, tamanho_senha, stdin)) {
        fprintf(stderr, "%s: erro ao ler a senha\n", comando);
        return EXIT_FAILURE;
    }

    int tamanho = strlen(senha);

    if (tamanho > 0 && senha[tamanho - 1] == '\n') {
        senha[tamanho - 1] = '\0';
    } else if (tamanho == tamanho_senha - 1) {
        // O vetor enche antes do Enter e o resto da linha continua como entrada de novos comandos/argumentos.
        int caractere;

        while ((caractere = fgetc(stdin)) != '\n' && caractere != EOF) { }

        fprintf(stderr, "%s: senha muito longa (maximo %d caracteres)\n", comando, tamanho_senha - 2);
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

int buscarUsuario(const char *comando, const char *usuario, char *senha_guardada, int tamanho_senha_guardada) {
    FILE *arquivo = fopen(NOME_ARQUIVO_REGISTROS, "r");

    if (!arquivo) {
        if (errno == ENOENT) return 0;

        fprintf(stderr, "%s: %s: nao foi possivel abrir o arquivo de usuarios: %s\n", comando, NOME_ARQUIVO_REGISTROS, strerror(errno));
        return -1;
    }

    char linha[TAMANHO_MAX_USUARIO + 1 + TAMANHO_SENHA_TRANSFORMADA + 2]; 
    int encontrou = 0;

    while (!encontrou && fgets(linha, sizeof(linha), arquivo) != NULL) {
        char *usuario_arquivo = strtok(linha, " ");
        char *senha_arquivo = strtok(NULL, " \n"); // '\n' pois senha sempre tem quebra de linha para fgets ler corretamente

        if (!usuario_arquivo || !senha_arquivo || strcmp(usuario_arquivo, usuario) != 0) continue;

        if (senha_guardada) {
            if ((int) strlen(senha_arquivo) >= tamanho_senha_guardada) continue; // Ignora caso, de alguma forma, exista senha com mais que o maximo de tamanho

            snprintf(senha_guardada, tamanho_senha_guardada, "%s", senha_arquivo);
        }

        encontrou = 1;
    }

    if (fclose(arquivo) != 0) {
        fprintf(stderr, "%s: nao foi possivel fechar o arquivo de usuarios: %s\n", comando, strerror(errno));
        return -1;
    }

    return encontrou;
}
