#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define TAMANHO_MAX_NOME_ARQUIVO 256
#define MAX_N 3
#define TAMANHO_MAX_TEXTO (1024 * 1024)

static int lerChaveDeArquivo(const char *nome_arquivo, char *chave, int tamanho_chave);
static int montarMatriz(const char *chave, int matriz[3][3]);
static int calcularDeterminante(int matriz[3][3], int n);
static void inverterMatriz(int matriz[3][3], int n);
static size_t aplicarHill(char *texto, size_t tamanho, int matriz[3][3], int n);
static int ehLetra(char caractere);
static void transformarBloco(char *texto, size_t posicoes[], int matriz[3][3], int n);
static int inversoModulo26(int numero);
static int modulo26(int numero);

/* Necessario declarar texto fora da funcao para nao estourar pilha da funcao caso tamanho do arquivo passe de 1MB 
 * Soma 5 no tamanho pois: 2 servem para o decifrar, 2 para o máximo de preenchimentos dos X (quando for 3x3) e 1 para o '\0'
 * */
static char texto[TAMANHO_MAX_TEXTO + 5];

int hill(int contagem_argumentos, char *vetor_argumentos[]) {
    if (contagem_argumentos != 5 && contagem_argumentos != 6) {
        fprintf(stderr, "hill: quantidade de argumentos invalida\n");
        fprintf(stderr, "Uso: hill <cifrar|decifrar> <-t texto | -f arquivo> <chave | -k arquivo_chave>\n");
        return EXIT_FAILURE;
    }

    const char *modo = vetor_argumentos[1];
    const char *tipo = vetor_argumentos[2];
    const char *conteudo = vetor_argumentos[3];
    const char *chave;
    char chave_arquivo[(MAX_N * MAX_N) + 3]; // Soma 3 porque precisa guardar eventuais '\r', '\n' e '\0'

    if (strcmp(modo, "cifrar") != 0 && strcmp(modo, "decifrar") != 0) {
        fprintf(stderr, "hill: %s: modo invalido\n", modo);
        fprintf(stderr, "Uso: hill <cifrar|decifrar> <-t texto | -f arquivo> <chave | -k arquivo_chave>\n");
        return EXIT_FAILURE;
    }

    if (strcmp(tipo, "-t") != 0 && strcmp(tipo, "-f") != 0) {
        fprintf(stderr, "hill: %s: argumento invalido\n", tipo);
        fprintf(stderr, "Uso: hill <cifrar|decifrar> <-t texto | -f arquivo> <chave | -k arquivo_chave>\n");
        return EXIT_FAILURE;
    }

    if (contagem_argumentos == 5) {
        chave = vetor_argumentos[4];
    } else {
        if (strcmp(vetor_argumentos[4], "-k") != 0) {
            fprintf(stderr, "hill: %s: argumento invalido\n", vetor_argumentos[4]);
            fprintf(stderr, "Uso: hill <cifrar|decifrar> <-t texto | -f arquivo> <chave | -k arquivo_chave>\n");
            return EXIT_FAILURE;
        }

        if (lerChaveDeArquivo(vetor_argumentos[5], chave_arquivo, sizeof(chave_arquivo)) == EXIT_FAILURE) {
            return EXIT_FAILURE;
        }

        chave = chave_arquivo;
    }

    int matriz_chave[3][3];
    int n = montarMatriz(chave, matriz_chave);

    if (n == 0) return EXIT_FAILURE;

    if (inversoModulo26(calcularDeterminante(matriz_chave, n)) == -1) {
        fprintf(stderr, "hill: chave invalida: o determinante da matriz nao tem inverso modulo 26\n");
        return EXIT_FAILURE;
    }

    if (strcmp(modo, "decifrar") == 0) inverterMatriz(matriz_chave, n);

    if (strcmp(tipo, "-t") == 0) {
        size_t tamanho = strlen(conteudo);

        if (tamanho > TAMANHO_MAX_TEXTO) {
            fprintf(stderr, "hill: texto muito longo (maximo %d caracteres)\n", TAMANHO_MAX_TEXTO);
            return EXIT_FAILURE;
        }

        // Copia para 'texto'; evita alterar variavel principal
        strcpy(texto, conteudo);
        aplicarHill(texto, tamanho, matriz_chave, n);

        printf("%s\n", texto);
    } else {
        char nome_arquivo_destino[TAMANHO_MAX_NOME_ARQUIVO];
        const char *sufixo = (strcmp(modo, "cifrar") == 0) ? "cifrado" : "decifrado";

        // snprintf consegue retornar o tamanho final APÓS juntar os textos. Serve para tratamento de erro posterior
        int tamanho_nome = snprintf(nome_arquivo_destino, sizeof nome_arquivo_destino, "%s.%s", conteudo, sufixo);

        if (tamanho_nome < 0 || tamanho_nome >= TAMANHO_MAX_NOME_ARQUIVO) {
            fprintf(stderr, "hill: %s: nome para arquivo muito longo\n", conteudo);
            return EXIT_FAILURE;
        }

        FILE *arquivo_origem = fopen(conteudo, "r");

        if (!arquivo_origem) {
            fprintf(stderr, "hill: %s: nao foi possivel abrir o arquivo: %s\n", conteudo, strerror(errno));
            return EXIT_FAILURE;
        }

        size_t limite = TAMANHO_MAX_TEXTO;

        if (strcmp(modo, "decifrar") == 0) limite += 2;

        // Le o arquivo inteiro: um bloco de letras pode comecar numa linha e terminar na outra.
        // Pede 1 byte a mais que o limite para saber se o arquivo passou do tamanho maximo.
        size_t tamanho = fread(texto, 1, limite + 1, arquivo_origem);

        if (ferror(arquivo_origem)) {
            fprintf(stderr, "hill: %s: nao foi possivel ler o arquivo: %s\n", conteudo, strerror(errno));
            fclose(arquivo_origem);
            return EXIT_FAILURE;
        }
 
        if (fclose(arquivo_origem) != 0) {
            fprintf(stderr, "hill: %s: nao foi possivel fechar arquivo: %s\n", conteudo, strerror(errno));
            return EXIT_FAILURE;
        }

        if (tamanho > limite) {
            fprintf(stderr, "hill: %s: arquivo muito grande (maximo %d bytes)\n", conteudo, (int) limite);
            return EXIT_FAILURE;
        }

        tamanho = aplicarHill(texto, tamanho, matriz_chave, n);

        FILE *arquivo_destino = fopen(nome_arquivo_destino, "w");

        if (!arquivo_destino) {
            fprintf(stderr, "hill: %s: nao foi possivel criar o arquivo: %s\n", nome_arquivo_destino, strerror(errno));
            return EXIT_FAILURE;
        }

        size_t gravados = fwrite(texto, 1, tamanho, arquivo_destino);
        int resultado_fechar = fclose(arquivo_destino); // Necessario pois um if com fclose direto e gravados != tamanho, fclose é ignorado

        if (gravados != tamanho || resultado_fechar != 0) {
            fprintf(stderr, "hill: %s: nao foi possivel gravar o arquivo: %s\n", nome_arquivo_destino, strerror(errno));
            return EXIT_FAILURE;
        }

        printf("Arquivo '%s' criado!\n", nome_arquivo_destino);
    }

    return EXIT_SUCCESS;
}

int cifrarComHill(char *texto, const char *chave) {
    int matriz_chave[3][3];
    int n = montarMatriz(chave, matriz_chave);

    if (n == 0) return EXIT_FAILURE;
    if (inversoModulo26(calcularDeterminante(matriz_chave, n)) == -1) return EXIT_FAILURE;

    aplicarHill(texto, strlen(texto), matriz_chave, n);

    return EXIT_SUCCESS;
}

static int lerChaveDeArquivo(const char *nome_arquivo, char *chave, int tamanho_chave) {
    FILE *arquivo = fopen(nome_arquivo, "r");

    if (!arquivo) {
        fprintf(stderr, "hill: %s: nao foi possivel abrir o arquivo da chave: %s\n", nome_arquivo, strerror(errno));
        return EXIT_FAILURE;
    }

    if (!fgets(chave, tamanho_chave, arquivo)) {
        chave[0] = '\0'; // Arquivo vazio: montarMatriz() avisa que a chave esta vazia.
    }

    if (fclose(arquivo) != 0) {
        fprintf(stderr, "hill: %s: nao foi possivel fechar o arquivo da chave: %s\n", nome_arquivo, strerror(errno));
        return EXIT_FAILURE;
    }

    chave[strcspn(chave, "\r\n")] = '\0'; // Tira o Enter do fim da linha (\n no Linux, \r\n no Windows).

    return EXIT_SUCCESS;
}

static int montarMatriz(const char *chave, int matriz[3][3]) {
    int tamanho = strlen(chave);
    int n;

    if (tamanho == 0) {
        fprintf(stderr, "hill: chave esta vazia\n");
        return 0;
    } else if (tamanho == 4) {
        n = 2;
    } else if (tamanho == 9) {
        n = 3;
    } else {
        fprintf(stderr, "hill: chave deve ter 4 letras (matriz 2x2) ou 9 letras (matriz 3x3)\n");
        return 0;
    }

    for (int i = 0; i < tamanho; i++) {
        char letra = chave[i];
        
        if (!ehLetra(letra)) {
            fprintf(stderr, "hill: chave deve conter apenas letras de A a Z, sem acentos\n");
            return 0;
        }

        char base = (letra >= 'a' && letra <= 'z') ? 'a' : 'A';

        matriz[i / n][i % n] = letra - base;
    }

    return n;
}

static void inverterMatriz(int matriz[3][3], int n) {
    int inverso_det = inversoModulo26(calcularDeterminante(matriz, n));
    int adjunta[3][3];

    if (n == 2) {
        adjunta[0][0] =  matriz[1][1];
        adjunta[0][1] = -matriz[0][1];
        adjunta[1][0] = -matriz[1][0];
        adjunta[1][1] =  matriz[0][0];
    } else {
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) {
                adjunta[j][i] = matriz[(i + 1) % 3][(j + 1) % 3] * matriz[(i + 2) % 3][(j + 2) % 3] - matriz[(i + 1) % 3][(j + 2) % 3] * matriz[(i + 2) % 3][(j + 1) % 3];
            }
        }
    }

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            matriz[i][j] = modulo26(inverso_det * adjunta[i][j]);
        }
    }
}

static int calcularDeterminante(int matriz[3][3], int n) {
    if (n == 2) {
        return modulo26(matriz[0][0] * matriz[1][1] - matriz[0][1] * matriz[1][0]);
    }

    return modulo26(matriz[0][0] * (matriz[1][1] * matriz[2][2] - matriz[1][2] * matriz[2][1])
               - matriz[0][1] * (matriz[1][0] * matriz[2][2] - matriz[1][2] * matriz[2][0])
               + matriz[0][2] * (matriz[1][0] * matriz[2][1] - matriz[1][1] * matriz[2][0]));
}

static size_t aplicarHill(char *texto, size_t tamanho, int chave[MAX_N][MAX_N], int n) {
    size_t posicoes[MAX_N];
    int letras_no_bloco = 0;

    for (size_t i = 0; i < tamanho; i++) {
        if (!ehLetra(texto[i])) continue; // Ignora tudo que nao for letra 

        posicoes[letras_no_bloco] = i;
        letras_no_bloco++;

        if (letras_no_bloco == n) {
            transformarBloco(texto, posicoes, chave, n);
            letras_no_bloco = 0;
        }
    }

    if (letras_no_bloco > 0) {
        while (letras_no_bloco < n) {
            texto[tamanho] = 'X';
            posicoes[letras_no_bloco] = tamanho;
            letras_no_bloco++;
            tamanho++;
        }

        transformarBloco(texto, posicoes, chave, n);
    }

    texto[tamanho] = '\0';

    return tamanho;
}

static int ehLetra(char caractere) {
    return (caractere >= 'a' && caractere <= 'z') || (caractere >= 'A' && caractere <= 'Z');
}

static void transformarBloco(char *texto, size_t posicoes[], int matriz[3][3], int n) {
    int letras[3];

    for (int i = 0; i < n; i++) {
        char letra = texto[posicoes[i]];
        letras[i] = (letra >= 'a' && letra <= 'z') ? letra - 'a' : letra - 'A';
    }

    for (int i = 0; i < n; i++) {
        int soma = 0;

        for (int j = 0; j < n; j++) {
            soma += matriz[i][j] * letras[j]; // Multiplicacao de matrizes. Aqui, 'soma' guarda cada iteracao da linha da matriz chave para depois fazer modulo26
        }

        char *destino = &texto[posicoes[i]];
        char base = (*destino >= 'a' && *destino <= 'z') ? 'a' : 'A';
        *destino = base + modulo26(soma);
    }
}

static int inversoModulo26(int numero) {
    for (int i = 1; i < 26; i++) {
        if (modulo26(numero * i) == 1) return i;
    }

    return -1; // Nao existe inverso em modulo de 26
}

static int modulo26(int numero) {
    return ((numero % 26) + 26) % 26;
}
