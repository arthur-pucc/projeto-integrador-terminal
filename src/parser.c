#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* Funcao que separa os argumentos imputados pelo usuario no terminal.
  Precisa do comando imputado e um vetor de ponteiros para guardar os argumentos
  Retorna justamente a quantidade de argumentos + 1 (o proprio comando, ex: cat, ajuda, etc.)
  Retorna -1 para erros. Nao pode retornar EXIT_FAILURE porque ele pode ser =1, o que seria errado
*/
int separarArgumentos(char *comando, char *vetor_argumentos[], int qtde_argumentos_max) {
    int contagem_argumentos = 0;
    int length = strlen(comando); // Mais efetivo pois strlen direto no for seria chamado em toda iteração

    // Error Handler pra argumentos além do limite
    for (int i = 0; i < length; i++) {
        while (comando[i] == ' ') i++; // Ignora espaços seguidos
        
        if (comando[i] == '\0') break; // Acaba ao final da string principal do comando

        if (contagem_argumentos >= qtde_argumentos_max) {
            fprintf(stderr, "terminal: quantidade de argumentos invalida.\nQuantidade maxima: %d\n");
            fprintf(stderr, "Quantidade de argumentos maxima: %d", qtde_argumentos_max)
            return -1;
        }

        switch (comando[i]) {
            case '"': // Delimitador na "
                i++;
                vetor_argumentos[contagem_argumentos] = &comando[i];
                
                while (comando[i] != '"' && comando[i] != '\0') {
                    i++;

                    // Error Handler que identifica se aspas foram fechadas ou não
                    if (comando[i] == '\0') {
                        fprintf(stderr, "terminal: aspas abertas e nao fechadas\n");
                        return -1;
                    }
                }

                break;

            case '\'': // Delimitador na '
                i++;
                vetor_argumentos[contagem_argumentos] = &comando[i];
                
                while (comando[i] != '\'' && comando[i] != '\0') {
                    i++;
                    
                    // Error Handler que identifica se aspas foram fechadas ou não
                    if (comando[i] == '\0') {
                        fprintf(stderr, "terminal: aspas abertas e nao fechadas\n");
                        return -1;
                    }
                }

                break;

            default: // Delimitador no espaço
                vetor_argumentos[contagem_argumentos] = &comando[i];
                while (comando[i] != ' ' && comando[i] != '\0') i++;
                break;
        }

        contagem_argumentos++;
        comando[i] = '\0'; // Delimitação de cada argumento
    }

    return contagem_argumentos;
}
