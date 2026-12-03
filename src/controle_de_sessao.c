#include <stdlib.h>
#include <string.h>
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
