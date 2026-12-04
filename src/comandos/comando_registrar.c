#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "../../include/comandos.h"
#include "../../include/parser.h"
#include "../../include/controle_de_sessao.h"

static int usuarioValido(const char *usuario);
static int salvarUsuarioEmArquivo(const char *usuario, char *senha, const char *nome_arquivo);

int registrar(int contagem_argumentos, char *vetor_argumentos[]) {
    if (contagem_argumentos == 1) {
        fprintf(stderr, "registrar: informe o nome do usuario\n");
        return EXIT_FAILURE;
    }

    if (contagem_argumentos > 2) {
        fprintf(stderr, "registrar: quantidade de argumentos invalida\n");
        fprintf(stderr, "Uso: registrar <usuario>\n");
        return EXIT_FAILURE;
    }
    
    const char *usuario = vetor_argumentos[1];

    if (!usuarioValido(usuario)) {
        fprintf(stderr, "registrar: nome de usuario invalido\n");
        fprintf(stderr, "Use de 1 a %d letras, numeros, '_' ou '-'", TAMANHO_MAX_USUARIO);
        return EXIT_FAILURE;
    }

    int usuario_existe = buscarUsuario("registrar", usuario, NULL, 0);
    
    if (usuario_existe == -1) return EXIT_FAILURE;

    if (usuario_existe == 1) {
        fprintf(stderr, "registrar: usuario ja registrado\n");
        return EXIT_FAILURE;
    }

    char primeira_senha[TAMANHO_MAX_SENHA + 2]; // soma 2 pois fgets guarda \n e \0
    char segunda_senha[TAMANHO_MAX_SENHA + 2];

    if (lerSenha("registrar", "Informe a senha: ", primeira_senha, sizeof(primeira_senha)) == EXIT_FAILURE) return EXIT_FAILURE;
    
    if ((int) strlen(primeira_senha) < TAMANHO_MIN_SENHA) {
        fprintf(stderr, "registrar: a senha deve ter pelo menos %d caracteres\n", TAMANHO_MIN_SENHA);
        return EXIT_FAILURE;
    }

    if (lerSenha("registrar", "Confirme a senha: ", segunda_senha, sizeof(segunda_senha)) == EXIT_FAILURE) return EXIT_FAILURE;

    if (strcmp(primeira_senha, segunda_senha) != 0) {
        fprintf(stderr, "registrar: senhas nao sao iguais\n");
        return EXIT_FAILURE;
    }
    
    if (salvarUsuarioEmArquivo(usuario, primeira_senha, NOME_ARQUIVO_REGISTROS) == EXIT_FAILURE) return EXIT_FAILURE;
    
    printf("Usuario %s registrado com sucesso!\n", usuario);

    return EXIT_SUCCESS;

}

static int salvarUsuarioEmArquivo(const char *usuario, char *senha, const char *nome_arquivo) {
    FILE *arquivo = fopen(nome_arquivo, "a");

    if (!arquivo) {
        fprintf(stderr, "registrar: %s: erro ao salvar usuario no arquivo: %s\n", nome_arquivo, strerror(errno));
        return EXIT_FAILURE;
    }
    
    char senha_transformada[TAMANHO_SENHA_TRANSFORMADA];

    if (transformarSenha(senha, senha_transformada, sizeof(senha_transformada)) == EXIT_FAILURE) {
        fprintf(stderr, "registrar: erro ao cifrar a senha\n");
        return EXIT_FAILURE;
    }

    fprintf(arquivo, "%s %s\n", usuario, senha_transformada);

    if (fclose(arquivo) != 0) {
        fprintf(stderr, "registrar: %s: erro ao fechar arquivo de usuarios: %s\n", nome_arquivo, strerror(errno));
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

static int usuarioValido(const char *usuario) {
    int tamanho = strlen(usuario);

    if (tamanho == 0 || tamanho > TAMANHO_MAX_USUARIO) return 0;

    for (int i = 0; i < tamanho; i++) {
        char c = usuario[i];
        int permitido = 
            (c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9')
            || c == '_'
            || c == '-';

        if (!permitido) return 0;
    }

    return 1;
}
