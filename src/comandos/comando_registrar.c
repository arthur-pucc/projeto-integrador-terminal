#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "../../include/comandos.h"
#include "../../include/parser.h"
#include "../../include/controle_de_sessao.h"

static int usuarioExiste(const char *usuario, const char *nome_arquivo);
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
    int usuario_existe = buscarUsuario("registrar", usuario, NULL, 0);
    
    if (usuario_existe == -1) return EXIT_FAILURE;

    if (usuario_existe == 1) {
        fprintf(stderr, "registrar: usuario ja registrado\n");
        return EXIT_FAILURE;
    }

    char primeira_senha[TAMANHO_MAX_SENHA];
    char segunda_senha[TAMANHO_MAX_SENHA];


    printf("Informe a senha: ");
    if (!fgets(primeira_senha, TAMANHO_MAX_SENHA, stdin)) {
        fprintf(stderr, "registrar: erro ao ler entrada de senha: %s\n", strerror(errno));
        return EXIT_FAILURE;
    }

    printf("Confirme a senha: ");
    if (!fgets(segunda_senha, TAMANHO_MAX_SENHA, stdin)) {
        fprintf(stderr, "registrar: erro ao ler entrada de senha: %s\n", strerror(errno));
        return EXIT_FAILURE;
    }

    if (strcmp(primeira_senha, segunda_senha) != 0) {
        fprintf(stderr, "registrar: senhas nao sao iguais\n");
        return EXIT_FAILURE;
    }
    
    salvarUsuarioEmArquivo(usuario, primeira_senha, NOME_ARQUIVO_REGISTROS);
    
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

    transformarSenha(primeira_senha, senha_transformada, sizeof(senha_transformada));
    fprintf(arquivo, "%s %s\n", usuario, senha_transformada);

    if (fclose(arquivo) != 0) {
        fprintf(stderr, "registrar: %s: erro ao fechar arquivo de usuarios: %s\n", nome_arquivo, strerror(errno));
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
