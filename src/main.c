#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "../include/chooser.h" /* Utiliza o arquivo como biblioteca, sendo possível utilizar os comandos dos arquivos dentro do projeto. */
#include "../include/parser.h"
#include "../include/controle_de_sessao.h"

#define MAX_SIZE 4096
#define MAX_ARGUMENTS 20

int main() {
    char usuario_logado[TAMANHO_MAX_USUARIO + 1] = "";

    while (1) {
        char *vetor_argumentos[MAX_ARGUMENTS] = { NULL };
        char comando[MAX_SIZE] = "";
        
        comando[MAX_SIZE - 1] = 'x'; // marca para delimitacao do fgets

        if (!fgets(comando, MAX_SIZE, stdin)) {
            if (ferror(stdin)) { // Trata erros incomuns
                fprintf(stderr, "terminal: erro ao ler entrada: %s\n", strerror(errno));
                return EXIT_FAILURE;
            }
            printf("\n"); // Trata CTRL + D
            return EXIT_SUCCESS;
        }
        
        if (comando[MAX_SIZE - 1] == '\0' && comando[MAX_SIZE - 2] != '\n') {
            int caractere;
            while ((caractere = fgetc(stdin)) != '\n' && caractere != EOF) {}

            fprintf(stderr, "terminal: linha muito longa (maximo %d caracteres)\n", MAX_SIZE - 2);
            continue;
        }
        
        int tamanho = strlen(comando);

        // Ignora Enters puros e linhas que comecam com byte nulo, que bugam o strlen(resulta em 0)
        if (tamanho == 0 || comando[0] == '\n') continue;

        if (comando[tamanho - 1] == '\n') {
            comando[tamanho - 1] = '\0';
        }

        int contagem_argumentos = separarArgumentos(comando, vetor_argumentos, MAX_ARGUMENTS);

        if (contagem_argumentos < 1) continue;

        escolherComando(contagem_argumentos, vetor_argumentos, usuario_logado);
    }
}
