/*
 * tests/testes.c - Testes de ponta a ponta (e2e) do terminal.
 *
 * Como rodar, SEMPRE a partir da pasta principal do projeto (a que tem a pasta src):
 *     Linux:    gcc tests/testes.c -o tests/testes && ./tests/testes
 *     Windows:  gcc tests/testes.c -o tests/testes.exe && tests\testes.exe
 *
 * O que ele faz:
 *   1. Le do codigo os tamanhos maximos (#define MAX_SIZE, TAMANHO_MAX_SENHA, ...): os testes de
 *      limite usam esses valores, entao acompanham qualquer mudanca do grupo.
 *   2. Compila o terminal com -Wall -Wextra e conta os avisos.
 *   3. No Linux, compila tambem uma versao com AddressSanitizer, que acusa erros de memoria.
 *   4. Para cada teste: escreve os comandos num arquivo, roda o terminal com esse arquivo como
 *      entrada e confere a saida, as mensagens de erro e os arquivos criados.
 *   5. Grava tudo em tests/resultados/resultado_<data>_<hora>.txt.
 *
 * Retorna 0 se todos os testes passarem e 1 se algum falhar.
 * Explicacao completa em tests/README.md.
 */

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define SEP "\\"
#define NULO "NUL"
#define NOME_TERMINAL "terminal.exe"
#define criarPasta(caminho) _mkdir(caminho)
#define apagarPasta(caminho) _rmdir(caminho)
#define mudarDePasta(caminho) _chdir(caminho)
#else
#include <unistd.h>
#include <sys/wait.h>
#define SEP "/"
#define NULO "/dev/null"
#define NOME_TERMINAL "terminal"
#define criarPasta(caminho) mkdir(caminho, 0755)
#define apagarPasta(caminho) rmdir(caminho)
#define mudarDePasta(caminho) chdir(caminho)
#endif

#define PASTA_AREA "tests" SEP "area_de_teste"
#define PASTA_RESULTADOS "tests" SEP "resultados"

#define TEMPO_LIMITE 10              /* segundos por execucao do terminal (so no Linux) */
#define MARCA_FIM "FIM_DO_TESTE"     /* todo teste termina com "ec FIM_DO_TESTE" */
#define ARQ_ENTRADA "_entrada.txt"
#define ARQ_SAIDA "_saida.txt"
#define ARQ_ERROS "_erros.txt"
#define ARQ_PROTECAO "_area_de_teste" /* so apagamos arquivos numa pasta que tenha este arquivo */

#define UM_MEGA (1024 * 1024)

/* Categorias: dizem POR QUE o teste existe. */
#define ESPECIFICACAO 0 /* o plano da atividade pede este comportamento */
#define ROBUSTEZ 1      /* entradas estranhas ou grandes nao podem travar nem derrubar o terminal */
#define SEGURANCA 2     /* tentativas de abuso: estourar memoria, escapar da pasta, injetar comandos */
#define BOA_PRATICA 3   /* nao e exigido, mas e o esperado de um programa bem feito */

static const char *NOMES_CATEGORIAS[4] = {"especificacao", "robustez", "seguranca", "boa pratica"};

/* ------------------------------------------------------------------------------------------ */
/* Estado                                                                                     */
/* ------------------------------------------------------------------------------------------ */

static FILE *resultado = NULL;
static int usar_asan = 0;
static int usar_timeout = 0;
static int usar_limite_arquivos = 0; /* Linux: "ulimit -n" para achar arquivos esquecidos abertos */
static int limite_arquivos = 0;      /* quando > 0, a proxima execucao roda com esse limite */

/* Teste atual */
static int teste_aberto = 0;
static char nome_teste[256];
static int categoria_teste = 0;
static int bateria_teste = 0;
static char motivos[16384];
static int falhou = 0;
static int pulado = 0;
static char motivo_pulo[300];

/* Ultima execucao do terminal */
static char *saida = NULL;
static size_t tamanho_saida = 0;
static char *erros = NULL;
static size_t tamanho_erros = 0;
static int codigo_saida = 0;
static int travou = 0;

/* Contadores */
static char nomes_baterias[32][40];
static int testes_por_bateria[32];
static int falhas_por_bateria[32];
static int total_baterias = 0;
static int testes_por_categoria[4];
static int falhas_por_categoria[4];
static int total_testes = 0;
static int total_falhas = 0;
static int total_pulados = 0;
static char lista_falhas[128][400];
static int total_lista_falhas = 0;

/* Tamanhos maximos do terminal. Os valores abaixo sao so o padrao: no inicio, o executor procura
   o #define de cada um no codigo e usa o valor que encontrar (veja lerLimite). Assim, se o grupo
   mudar um tamanho, os testes de limite acompanham. */
static int LIM_LINHA = 4096;           /* MAX_SIZE (main.c): vetor da linha digitada */
static int LIM_ARGUMENTOS = 20;        /* MAX_ARGUMENTS (main.c): vetor de argumentos */
static int LIM_USUARIO = 32;           /* TAMANHO_MAX_USUARIO (controle_de_sessao.h) */
static int LIM_SENHA_MIN = 8;          /* TAMANHO_MIN_SENHA (controle_de_sessao.h) */
static int LIM_SENHA_MAX = 32;         /* TAMANHO_MAX_SENHA (controle_de_sessao.h) */
static int LIM_NOME_CESAR = 256;       /* TAMANHO_MAX_NOME_ARQUIVO (comando_cesar.c) */
static int LIM_NOME_HILL = 256;        /* TAMANHO_MAX_NOME_ARQUIVO (comando_hill.c) */
static int LIM_TEXTO_HILL = UM_MEGA;   /* TAMANHO_MAX_TEXTO (comando_hill.c) */

static char tabela_limites[16][400];   /* uma linha por limite, para o cabecalho do resultado */
static int total_tabela_limites = 0;

/* ------------------------------------------------------------------------------------------ */
/* Utilitarios                                                                                */
/* ------------------------------------------------------------------------------------------ */

/* Escreve na tela e no arquivo de resultado. */
static void escrever(const char *formato, ...) {
    va_list argumentos;

    va_start(argumentos, formato);
    vprintf(formato, argumentos);
    va_end(argumentos);

    if (resultado) {
        va_start(argumentos, formato);
        vfprintf(resultado, formato, argumentos);
        va_end(argumentos);
    }

    fflush(stdout);
}

static void *alocar(size_t tamanho) {
    void *memoria = malloc(tamanho);

    if (!memoria) {
        fprintf(stderr, "testes: sem memoria\n");
        exit(2);
    }

    return memoria;
}

/* Le um arquivo inteiro para a memoria. Retorna NULL se nao existir. */
static char *lerArquivoInteiro(const char *nome, size_t *tamanho) {
    FILE *arquivo = fopen(nome, "rb");

    if (tamanho) *tamanho = 0;
    if (!arquivo) return NULL;

    size_t capacidade = 4096;
    size_t usado = 0;
    char *dados = alocar(capacidade + 1);
    size_t lidos;

    while ((lidos = fread(dados + usado, 1, capacidade - usado, arquivo)) > 0) {
        usado += lidos;

        if (usado == capacidade) {
            capacidade *= 2;
            dados = realloc(dados, capacidade + 1);
            if (!dados) {
                fprintf(stderr, "testes: sem memoria\n");
                exit(2);
            }
        }
    }

    fclose(arquivo);
    dados[usado] = '\0';
    if (tamanho) *tamanho = usado;

    return dados;
}

/* Troca "\r\n" por "\n": no Windows o terminal escreve fins de linha com \r. */
static void normalizarFimDeLinha(char *dados, size_t *tamanho) {
    size_t j = 0;

    for (size_t i = 0; i < *tamanho; i++) {
        if (dados[i] == '\r' && i + 1 < *tamanho && dados[i + 1] == '\n') continue;
        dados[j++] = dados[i];
    }

    dados[j] = '\0';
    *tamanho = j;
}

static void escreverArquivo(const char *nome, const char *dados, size_t tamanho) {
    FILE *arquivo = fopen(nome, "wb");

    if (!arquivo) {
        fprintf(stderr, "testes: nao foi possivel criar %s\n", nome);
        exit(2);
    }

    fwrite(dados, 1, tamanho, arquivo);
    fclose(arquivo);
}

static void criarArquivoDeTeste(const char *nome, const char *conteudo) {
    escreverArquivo(nome, conteudo, strlen(conteudo));
}

/* Como criarArquivoDeTeste, mas nao para o executor se o sistema recusar (ex.: nome longo demais
   para o Windows). Retorna 1 se criou. */
static int tentarCriarArquivo(const char *nome, const char *conteudo) {
    FILE *arquivo = fopen(nome, "wb");

    if (!arquivo) return 0;

    fputs(conteudo, arquivo);

    return fclose(arquivo) == 0;
}

static char *textoRepetido(char letra, size_t quantidade) {
    char *texto = alocar(quantidade + 1);

    memset(texto, letra, quantidade);
    texto[quantidade] = '\0';

    return texto;
}

static void criarArquivoRepetido(const char *nome, char letra, size_t tamanho) {
    char *texto = textoRepetido(letra, tamanho);

    escreverArquivo(nome, texto, tamanho);
    free(texto);
}

static int existe(const char *caminho) {
    struct stat informacoes;

    return stat(caminho, &informacoes) == 0;
}

static int ehPasta(const char *caminho) {
    struct stat informacoes;

    return stat(caminho, &informacoes) == 0 && S_ISDIR(informacoes.st_mode);
}

/* Procura 'texto' dentro de 'dados' (que pode ter bytes nulos no meio). */
static const char *procurar(const char *dados, size_t tamanho, const char *texto) {
    size_t n = strlen(texto);

    if (n == 0) return dados;
    if (!dados || tamanho < n) return NULL;

    for (size_t i = 0; i + n <= tamanho; i++) {
        if (dados[i] == texto[0] && memcmp(dados + i, texto, n) == 0) return dados + i;
    }

    return NULL;
}

static int contarOcorrencias(const char *dados, size_t tamanho, const char *texto) {
    int total = 0;
    size_t n = strlen(texto);
    const char *atual = dados;

    while (n > 0 && atual) {
        size_t restante = tamanho - (size_t)(atual - dados);
        const char *achado = procurar(atual, restante, texto);

        if (!achado) break;
        total++;
        atual = achado + n;
    }

    return total;
}

/* Copia um trecho para mostrar no resultado: corta textos longos e mostra \n como \n. */
static const char *resumir(const char *texto, size_t tamanho, char *destino, size_t tamanho_destino) {
    size_t j = 0;
    size_t limite = tamanho_destino - 8;

    for (size_t i = 0; i < tamanho && j < limite; i++) {
        unsigned char c = (unsigned char)texto[i];

        if (c == '\n') {
            destino[j++] = '\\';
            destino[j++] = 'n';
        } else if (c == '\r') {
            destino[j++] = '\\';
            destino[j++] = 'r';
        } else if (c < 32) {
            destino[j++] = '?';
        } else {
            destino[j++] = (char)c;
        }

        if (j >= limite && i + 1 < tamanho) {
            strcpy(destino + j, "...");
            return destino;
        }
    }

    destino[j] = '\0';
    return destino;
}

/* Diz se ha algum texto visivel alem da marca de fim do teste. */
static int temTextoAlemDaMarca(const char *dados, size_t tamanho) {
    size_t n = strlen(MARCA_FIM);

    for (size_t i = 0; i < tamanho; i++) {
        if (i + n <= tamanho && memcmp(dados + i, MARCA_FIM, n) == 0) {
            i += n - 1;
            continue;
        }

        if (!isspace((unsigned char)dados[i])) return 1;
    }

    return 0;
}

/* Diz se alguma linha da saida e exatamente 'linha'. */
static int temLinha(const char *dados, size_t tamanho, const char *linha) {
    size_t n = strlen(linha);
    size_t inicio = 0;

    for (size_t i = 0; i <= tamanho; i++) {
        if (i == tamanho || dados[i] == '\n') {
            if (i - inicio == n && memcmp(dados + inicio, linha, n) == 0) return 1;
            inicio = i + 1;
        }
    }

    return 0;
}

/* Primeira linha de 'dados' (sem o \n). */
static void primeiraLinha(const char *dados, size_t tamanho, char *destino, size_t tamanho_destino) {
    size_t j = 0;

    for (size_t i = 0; i < tamanho && dados[i] != '\n' && j + 1 < tamanho_destino; i++) {
        destino[j++] = dados[i];
    }

    destino[j] = '\0';
}

/* ------------------------------------------------------------------------------------------ */
/* Limites lidos do codigo                                                                    */
/* ------------------------------------------------------------------------------------------ */

/* Calcula o valor de um #define simples: 4096, (1024 * 1024), 2 * 32 + 3.
   Retorna 0 se a conta tiver algo que nao sabemos ler (outro #define, parenteses no meio...). */
static int avaliarExpressao(const char *expressao, long *valor) {
    char texto[128];
    size_t n = 0;

    /* Copia sem espacos e para no comentario */
    for (size_t i = 0; expressao[i] != '\0' && n + 1 < sizeof texto; i++) {
        if (expressao[i] == '/' && (expressao[i + 1] == '/' || expressao[i + 1] == '*')) break;
        if (!isspace((unsigned char)expressao[i])) texto[n++] = expressao[i];
    }

    texto[n] = '\0';

    char *atual = texto;

    if (n >= 2 && texto[0] == '(' && texto[n - 1] == ')') { /* um par de parenteses por fora */
        texto[n - 1] = '\0';
        atual = texto + 1;
    }

    long soma = 0, termo = 1;
    int sinal = 1, viu_numero = 0, espera_numero = 1;

    while (*atual != '\0') {
        if (isdigit((unsigned char)*atual) && espera_numero) {
            termo *= strtol(atual, &atual, 10);
            while (*atual == 'u' || *atual == 'U' || *atual == 'l' || *atual == 'L') atual++;
            viu_numero = 1;
            espera_numero = 0;
        } else if (*atual == '*' && !espera_numero) {
            espera_numero = 1;
            atual++;
        } else if ((*atual == '+' || *atual == '-') && !espera_numero) {
            soma += sinal * termo;
            termo = 1;
            sinal = (*atual == '-') ? -1 : 1;
            espera_numero = 1;
            atual++;
        } else {
            return 0;
        }
    }

    if (!viu_numero || espera_numero) return 0;

    *valor = soma + sinal * termo;
    return 1;
}

/* Procura "#define <nome> <valor>" num arquivo.
   Retorna 1 se achou e calculou, -1 se achou mas nao soube calcular, 0 se nao achou. */
static int procurarDefine(const char *arquivo, const char *nome, long *valor) {
    FILE *fonte = fopen(arquivo, "r");
    char linha[512];
    int resultado_busca = 0;

    if (!fonte) return 0;

    while (resultado_busca == 0 && fgets(linha, sizeof linha, fonte)) {
        char palavra[64], resto[400];

        if (sscanf(linha, " #define %63s %399[^\n]", palavra, resto) == 2 && strcmp(palavra, nome) == 0) {
            resultado_busca = avaliarExpressao(resto, valor) ? 1 : -1;
        }
    }

    fclose(fonte);
    return resultado_busca;
}

/* Le um tamanho maximo do codigo: procura primeiro em 'arquivo_preferido' e depois em todos os
   .c e .h de include/, src/ e src/comandos/. Anota de onde veio, para o cabecalho do resultado. */
static int lerLimite(const char *nome, const char *arquivo_preferido, int padrao) {
    const char *pastas[3] = {"include", "src", "src" SEP "comandos"};
    char origem[300] = "";
    long valor = 0;
    int achou = procurarDefine(arquivo_preferido, nome, &valor);

    if (achou != 0) snprintf(origem, sizeof origem, "%s", arquivo_preferido);

    for (int p = 0; p < 3 && achou == 0; p++) {
        DIR *pasta = opendir(pastas[p]);
        struct dirent *item;

        while (pasta && achou == 0 && (item = readdir(pasta)) != NULL) {
            size_t n = strlen(item->d_name);

            if (n < 3 || item->d_name[n - 2] != '.' || (item->d_name[n - 1] != 'c' && item->d_name[n - 1] != 'h')) continue;

            snprintf(origem, sizeof origem, "%s" SEP "%s", pastas[p], item->d_name);
            achou = procurarDefine(origem, nome, &valor);
        }

        if (pasta) closedir(pasta);
    }

    int usado = padrao;
    char *linha = tabela_limites[total_tabela_limites];

    if (achou == 1 && valor > 0 && valor < 100000000) {
        usado = (int)valor;
        snprintf(linha, sizeof tabela_limites[0], "%-26s %9d   %s", nome, usado, origem);
    } else if (achou != 0) {
        snprintf(linha, sizeof tabela_limites[0], "%-26s %9d   padrao (achado em %s, mas a conta nao pode ser lida)",
                 nome, padrao, origem);
    } else {
        snprintf(linha, sizeof tabela_limites[0], "%-26s %9d   padrao (nao encontrado no codigo)", nome, padrao);
    }

    if (total_tabela_limites < 15) total_tabela_limites++;

    return usado;
}

/* Arquivos que pertencem ao executor e nunca sao apagados. */
static int arquivoDoExecutor(const char *nome) {
    return nome[0] == '_' || strcmp(nome, ".") == 0 || strcmp(nome, "..") == 0 ||
           strcmp(nome, "terminal") == 0 || strcmp(nome, "terminal.exe") == 0 ||
           strcmp(nome, "terminal_asan") == 0;
}

/* Apaga um arquivo, ou uma pasta e os arquivos dentro dela. */
static void apagar(const char *caminho) {
    if (!ehPasta(caminho)) {
        remove(caminho);
        return;
    }

    DIR *pasta = opendir(caminho);

    if (pasta) {
        struct dirent *item;

        while ((item = readdir(pasta)) != NULL) {
            if (strcmp(item->d_name, ".") == 0 || strcmp(item->d_name, "..") == 0) continue;

            char completo[1200];
            snprintf(completo, sizeof completo, "%s" SEP "%s", caminho, item->d_name);
            remove(completo);
        }

        closedir(pasta);
    }

    apagarPasta(caminho);
}

/* Deixa a area de teste so com os arquivos do executor. */
static void limparArea(void) {
    if (!existe(ARQ_PROTECAO)) {
        fprintf(stderr, "testes: protecao: a pasta atual nao e a area de teste; nada foi apagado\n");
        exit(2);
    }

    static char nomes[1024][260];
    int total = 0;
    DIR *pasta = opendir(".");

    if (!pasta) return;

    struct dirent *item;

    while ((item = readdir(pasta)) != NULL && total < 1024) {
        if (arquivoDoExecutor(item->d_name)) continue;
        snprintf(nomes[total], sizeof nomes[total], "%s", item->d_name);
        total++;
    }

    closedir(pasta);

    for (int i = 0; i < total; i++) apagar(nomes[i]);

    remove(".." SEP "fora.txt"); /* criado se o teste de "criar ../fora.txt" encontrar a falha */
}

/* ------------------------------------------------------------------------------------------ */
/* Controle dos testes                                                                        */
/* ------------------------------------------------------------------------------------------ */

static void falha(const char *formato, ...) {
    char texto[2048];
    va_list argumentos;

    va_start(argumentos, formato);
    vsnprintf(texto, sizeof texto, formato, argumentos);
    va_end(argumentos);

    falhou = 1;

    if (strstr(motivos, texto)) return; /* mesmo motivo ja anotado neste teste */

    size_t usado = strlen(motivos);
    snprintf(motivos + usado, sizeof motivos - usado, "          - %s\n", texto);
}

/* Marca o teste como pulado: o sistema nao permite fazer o que ele precisa (ex.: no Windows). */
static void pular(const char *motivo) {
    pulado = 1;
    snprintf(motivo_pulo, sizeof motivo_pulo, "%s", motivo);
}

static void terminarTeste(void) {
    if (!teste_aberto) return;

    teste_aberto = 0;

    if (pulado && !falhou) {
        total_pulados++;
        escrever("  pulado  %s  (%s)\n          - %s\n", nome_teste, NOMES_CATEGORIAS[categoria_teste], motivo_pulo);
        return;
    }

    total_testes++;
    testes_por_bateria[bateria_teste]++;
    testes_por_categoria[categoria_teste]++;

    if (falhou) {
        total_falhas++;
        falhas_por_bateria[bateria_teste]++;
        falhas_por_categoria[categoria_teste]++;

        if (total_lista_falhas < 128) {
            snprintf(lista_falhas[total_lista_falhas], sizeof lista_falhas[0], "[%s] %s (%s)",
                     nomes_baterias[bateria_teste], nome_teste, NOMES_CATEGORIAS[categoria_teste]);
            total_lista_falhas++;
        }
    }

    escrever("  %s  %s  (%s)\n", falhou ? "FALHOU" : "passou", nome_teste, NOMES_CATEGORIAS[categoria_teste]);
    if (falhou) escrever("%s", motivos);
}

/* Comeca um teste novo: fecha o anterior e limpa a area de teste. */
static void comecar(const char *bateria, int categoria, const char *nome) {
    terminarTeste();

    int b;

    for (b = 0; b < total_baterias; b++) {
        if (strcmp(nomes_baterias[b], bateria) == 0) break;
    }

    if (b == total_baterias) {
        snprintf(nomes_baterias[b], sizeof nomes_baterias[b], "%s", bateria);
        total_baterias++;

        char maiusculo[40];
        size_t i;

        for (i = 0; bateria[i] != '\0' && i + 1 < sizeof maiusculo; i++) {
            maiusculo[i] = (char)toupper((unsigned char)bateria[i]);
        }

        maiusculo[i] = '\0';
        escrever("\n[%s]\n", maiusculo);
    }

    bateria_teste = b;
    categoria_teste = categoria;
    snprintf(nome_teste, sizeof nome_teste, "%s", nome);
    motivos[0] = '\0';
    falhou = 0;
    pulado = 0;
    teste_aberto = 1;

    limparArea();
}

/* ------------------------------------------------------------------------------------------ */
/* Execucao do terminal                                                                       */
/* ------------------------------------------------------------------------------------------ */

/* Roda o terminal com 'entrada' como se fosse digitada. Se 'com_marca', acrescenta
   "ec FIM_DO_TESTE" no fim: se essa linha nao aparecer na saida, o terminal parou antes. */
static void executarBruto(const char *entrada, size_t tamanho_entrada, int com_marca) {
    FILE *arquivo = fopen(ARQ_ENTRADA, "wb");

    if (!arquivo) {
        fprintf(stderr, "testes: nao foi possivel criar %s\n", ARQ_ENTRADA);
        exit(2);
    }

    fwrite(entrada, 1, tamanho_entrada, arquivo);
    if (com_marca) fputs("ec " MARCA_FIM "\n", arquivo);
    fclose(arquivo);

    char comando[512];

#ifdef _WIN32
    snprintf(comando, sizeof comando, "%s < %s > %s 2> %s", NOME_TERMINAL, ARQ_ENTRADA, ARQ_SAIDA, ARQ_ERROS);
    codigo_saida = system(comando);
    travou = 0;
#else
    char prefixo_tempo[32] = "";
    char prefixo_arquivos[40] = "";

    if (usar_timeout) snprintf(prefixo_tempo, sizeof prefixo_tempo, "timeout %d ", TEMPO_LIMITE);
    if (limite_arquivos > 0) snprintf(prefixo_arquivos, sizeof prefixo_arquivos, "ulimit -n %d; ", limite_arquivos);

    snprintf(comando, sizeof comando, "%s%s%s./%s < %s > %s 2> %s", prefixo_arquivos,
             usar_asan ? "ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=0 " : "",
             prefixo_tempo, usar_asan ? "terminal_asan" : NOME_TERMINAL, ARQ_ENTRADA, ARQ_SAIDA, ARQ_ERROS);

    int estado = system(comando);

    if (estado == -1) {
        codigo_saida = -1;
    } else if (WIFEXITED(estado)) {
        codigo_saida = WEXITSTATUS(estado);
    } else {
        codigo_saida = 128 + WTERMSIG(estado);
    }

    travou = usar_timeout && codigo_saida == 124;
#endif

    free(saida);
    free(erros);
    saida = lerArquivoInteiro(ARQ_SAIDA, &tamanho_saida);
    erros = lerArquivoInteiro(ARQ_ERROS, &tamanho_erros);

    if (!saida) {
        saida = alocar(1);
        saida[0] = '\0';
    }

    if (!erros) {
        erros = alocar(1);
        erros[0] = '\0';
    }

    normalizarFimDeLinha(saida, &tamanho_saida);
    normalizarFimDeLinha(erros, &tamanho_erros);
}

static void executar(const char *entrada) {
    executarBruto(entrada, strlen(entrada), 1);
}

/* Confere o que todo teste exige: nao travar, nao ter erro de memoria e chegar ao fim da entrada. */
static void verificarSaude(int esperar_marca) {
    char trecho[400];

    if (travou) {
        falha("o terminal travou: passou de %d segundos sem terminar", TEMPO_LIMITE);
        return;
    }

    const char *memoria = procurar(erros, tamanho_erros, "SUMMARY: AddressSanitizer");

    if (!memoria) memoria = procurar(erros, tamanho_erros, "ERROR: AddressSanitizer");
    if (!memoria) memoria = procurar(erros, tamanho_erros, "runtime error:");

    if (memoria) {
        primeiraLinha(memoria, tamanho_erros - (size_t)(memoria - erros), trecho, sizeof trecho);
        falha("erro de memoria (AddressSanitizer): %s", trecho);
    } else if (codigo_saida != 0) {
        falha("o terminal terminou com codigo %d em vez de 0 (caiu ou encerrou com erro)", codigo_saida);
    }

    if (esperar_marca && !procurar(saida, tamanho_saida, MARCA_FIM)) {
        falha("o terminal parou antes do fim da entrada: a ultima linha (ec %s) nao chegou a rodar", MARCA_FIM);
    }
}

/* Roda e ja confere a saude. E o jeito normal de rodar um teste. */
static void rodar(const char *entrada) {
    executar(entrada);
    verificarSaude(1);
}

/* Registra um usuario antes do teste. Se nao conseguir, avisa: o teste depende dele. */
static void prepararUsuario(const char *usuario, const char *senha) {
    char entrada[1024];

    snprintf(entrada, sizeof entrada, "registrar %s\n%s\n%s\n", usuario, senha, senha);
    executar(entrada);

    size_t tamanho;
    char *arquivo = lerArquivoInteiro(".usuarios.txt", &tamanho);

    if (!arquivo || !procurar(arquivo, tamanho, usuario)) {
        falha("preparacao: nao foi possivel registrar '%s' antes do teste (o registrar falhou); "
              "este teste depende do registrar", usuario);
    }

    free(arquivo);
}

/* ------------------------------------------------------------------------------------------ */
/* Conferencias                                                                               */
/* ------------------------------------------------------------------------------------------ */

static void esperarNaSaida(const char *texto) {
    char a[200];

    if (!procurar(saida, tamanho_saida, texto)) {
        falha("a saida deveria conter \"%s\"", resumir(texto, strlen(texto), a, sizeof a));
    }
}

static void esperarLinha(const char *linha) {
    char a[200], b[300];

    if (!temLinha(saida, tamanho_saida, linha)) {
        falha("a saida deveria ter a linha \"%s\", mas foi: \"%s\"", resumir(linha, strlen(linha), a, sizeof a),
              resumir(saida, tamanho_saida, b, sizeof b));
    }
}

/* O comando deveria avisar um problema: qualquer mensagem, na saida ou no stderr. */
static void esperarAviso(void) {
    if (!temTextoAlemDaMarca(saida, tamanho_saida) && !temTextoAlemDaMarca(erros, tamanho_erros)) {
        falha("o comando deveria avisar o problema, mas nao mostrou nenhuma mensagem");
    }
}

static int temAviso(void) {
    return temTextoAlemDaMarca(saida, tamanho_saida) || temTextoAlemDaMarca(erros, tamanho_erros);
}

static void esperarSemErros(void) {
    char a[200];

    if (temTextoAlemDaMarca(erros, tamanho_erros)) {
        falha("nao deveria mostrar erro, mas mostrou: \"%s\"", resumir(erros, tamanho_erros, a, sizeof a));
    }
}

static void esperarErroNoStderr(void) {
    if (!temTextoAlemDaMarca(erros, tamanho_erros)) {
        falha("a mensagem de erro deveria ir para o stderr (fprintf(stderr, ...)), mas foi para a saida normal");
    }
}

static void esperarSaidaUtil(void) {
    if (!temTextoAlemDaMarca(saida, tamanho_saida)) {
        falha("o comando deveria mostrar alguma coisa na tela, mas nao mostrou nada");
    }
}

/* Procura 'texto' entre as marcas m1 e m2 da saida (marcas impressas com "ec"). */
static const char *trechoEntre(const char *m1, const char *m2, size_t *tamanho) {
    const char *inicio = procurar(saida, tamanho_saida, m1);

    if (!inicio) return NULL;

    inicio += strlen(m1);

    const char *fim = procurar(inicio, tamanho_saida - (size_t)(inicio - saida), m2);

    if (!fim) return NULL;

    *tamanho = (size_t)(fim - inicio);
    return inicio;
}

static void esperarEntre(const char *m1, const char *m2, const char *texto, const char *explicacao) {
    size_t tamanho = 0;
    const char *trecho = trechoEntre(m1, m2, &tamanho);
    char a[200];

    if (!trecho) {
        falha("nao foi possivel conferir: a saida nao tem as marcas %s e %s (o terminal parou antes?)", m1, m2);
    } else if (!procurar(trecho, tamanho, texto)) {
        falha("%s (saida do comando: \"%s\")", explicacao, resumir(trecho, tamanho, a, sizeof a));
    }
}

static void esperarNaoEntre(const char *m1, const char *m2, const char *texto, const char *explicacao) {
    size_t tamanho = 0;
    const char *trecho = trechoEntre(m1, m2, &tamanho);
    char a[200];

    if (!trecho) {
        falha("nao foi possivel conferir: a saida nao tem as marcas %s e %s (o terminal parou antes?)", m1, m2);
    } else if (procurar(trecho, tamanho, texto)) {
        falha("%s (saida do comando: \"%s\")", explicacao, resumir(trecho, tamanho, a, sizeof a));
    }
}

static void esperarArquivo(const char *nome) {
    if (!existe(nome)) falha("o arquivo '%s' deveria existir", nome);
}

static void esperarSemArquivo(const char *nome) {
    if (existe(nome)) falha("o arquivo '%s' nao deveria ter sido criado", nome);
}

static char *lerArquivoNormalizado(const char *nome, size_t *tamanho) {
    char *dados = lerArquivoInteiro(nome, tamanho);

    if (dados) normalizarFimDeLinha(dados, tamanho);

    return dados;
}

static void esperarConteudo(const char *nome, const char *esperado) {
    size_t tamanho;
    char *dados = lerArquivoNormalizado(nome, &tamanho);
    char a[200], b[200];

    if (!dados) {
        falha("o arquivo '%s' deveria existir", nome);
        return;
    }

    if (tamanho != strlen(esperado) || memcmp(dados, esperado, tamanho) != 0) {
        falha("o arquivo '%s' deveria conter \"%s\", mas contem \"%s\"", nome,
              resumir(esperado, strlen(esperado), a, sizeof a), resumir(dados, tamanho, b, sizeof b));
    }

    free(dados);
}

static void esperarArquivoComeca(const char *nome, const char *inicio) {
    size_t tamanho;
    char *dados = lerArquivoNormalizado(nome, &tamanho);
    char a[200], b[200];

    if (!dados) {
        falha("o arquivo '%s' deveria existir", nome);
        return;
    }

    if (tamanho < strlen(inicio) || memcmp(dados, inicio, strlen(inicio)) != 0) {
        falha("o arquivo '%s' deveria comecar com \"%s\", mas contem \"%s\"", nome,
              resumir(inicio, strlen(inicio), a, sizeof a), resumir(dados, tamanho, b, sizeof b));
    }

    free(dados);
}

static void esperarArquivoContem(const char *nome, const char *texto) {
    size_t tamanho;
    char *dados = lerArquivoNormalizado(nome, &tamanho);

    if (!dados) {
        falha("o arquivo '%s' deveria existir", nome);
        return;
    }

    if (!procurar(dados, tamanho, texto)) falha("o arquivo '%s' deveria conter \"%s\"", nome, texto);

    free(dados);
}

static void esperarArquivoNaoContem(const char *nome, const char *texto, const char *explicacao) {
    size_t tamanho;
    char *dados = lerArquivoNormalizado(nome, &tamanho);

    if (dados && procurar(dados, tamanho, texto)) falha("%s", explicacao);

    free(dados);
}

/* Roda varias entradas e confere que todas avisam (para listas de entradas invalidas). */
static void todasDevemAvisar(const char *entradas[], int total) {
    for (int i = 0; i < total; i++) {
        char entrada[600];

        snprintf(entrada, sizeof entrada, "%s\n", entradas[i]);
        rodar(entrada);

        if (!temAviso()) falha("'%s' deveria avisar o problema, mas nao mostrou nenhuma mensagem", entradas[i]);
    }
}

/* ------------------------------------------------------------------------------------------ */
/* Baterias                                                                                   */
/* ------------------------------------------------------------------------------------------ */

#define USUARIO "joana"
#define OUTRO_USUARIO "pedro"
#define SENHA "Senha123"

/* Tamanhos de buffer comuns: fgets(vetor, N) le N-1 caracteres. Testamos onde o resto da
   linha comecaria em vetores de 16, 32, 33, 34, 64, 65, 66, 128 e 256 posicoes. */
static const int LIMITES_SENHA[] = {15, 31, 32, 33, 63, 64, 65, 127, 255};
#define TOTAL_LIMITES_SENHA 9

static void testarEntrada(void) {
    const char *B = "entrada";

    comecar(B, ESPECIFICACAO, "o comando ec responde (ele marca o fim de todos os testes)");
    rodar("");

    comecar(B, ROBUSTEZ, "linha vazia e ignorada");
    rodar("\n\n");
    esperarSemErros();

    comecar(B, ROBUSTEZ, "linha so com espacos e ignorada");
    rodar("      \n");
    esperarSemErros();

    comecar(B, ESPECIFICACAO, "comando desconhecido avisa");
    rodar("comandoquenaoexiste\n");
    esperarAviso();

    comecar(B, BOA_PRATICA, "comando desconhecido avisa pelo stderr");
    rodar("comandoquenaoexiste\n");
    esperarErroNoStderr();

    comecar(B, ROBUSTEZ, "espacos extras entre e em volta dos argumentos");
    rodar("    ec     ola      mundo    \n");
    esperarLinha("ola mundo");

    comecar(B, ESPECIFICACAO, "texto entre aspas mantem os espacos");
    rodar("ec \"ola   mundo\"\n");
    esperarLinha("ola   mundo");

    comecar(B, ROBUSTEZ, "aspas vazias");
    rodar("ec \"\"\n");

    comecar(B, ROBUSTEZ, "aspa sem fechar nao derruba o terminal");
    rodar("ec \"ola mundo\n");

    comecar(B, ROBUSTEZ, "aspa sozinha no fim da linha avisa (ec \" e ec ')");
    {
        /* Se o '\0' so e conferido depois do i++, a aspa no fim da linha passa sem aviso
           (ou o parser le depois do fim do texto). */
        const char *invalidas[] = {"ec \"", "ec '", "ec ola 'mundo"};
        todasDevemAvisar(invalidas, 3);
    }

    comecar(B, SEGURANCA, "60 argumentos numa linha nao estouram o vetor de argumentos");
    {
        char entrada[400] = "ec";
        for (int i = 0; i < 60; i++) strcat(entrada, " a");
        strcat(entrada, "\n");
        rodar(entrada);
    }

    {
        char nome[120];

        snprintf(nome, sizeof nome, "linhas em volta do tamanho do buffer (%d a %d caracteres)", LIM_LINHA - 2, LIM_LINHA + 1);
        comecar(B, ROBUSTEZ, nome);
    }
    for (int n = LIM_LINHA - 2; n <= LIM_LINHA + 1; n++) {
        char *linha = textoRepetido('a', (size_t)n + 1);
        memcpy(linha, "ec ", 3);
        linha[n] = '\n';
        rodar(linha);
        free(linha);
    }

    comecar(B, ROBUSTEZ, "linha de 10 000 caracteres");
    {
        char *linha = textoRepetido('a', 10001);
        memcpy(linha, "ec ", 3);
        linha[10000] = '\n';
        rodar(linha);
        free(linha);
    }

    comecar(B, SEGURANCA, "o resto de uma linha longa nao vira outro comando");
    {
        const int limites[] = {1023, 2047, LIM_LINHA - 1, 2 * LIM_LINHA - 1};

        for (int i = 0; i < 4; i++) {
            const char *escondido = "criar invadido.txt x\n";
            size_t tamanho = (size_t)limites[i] + strlen(escondido);
            char *linha = textoRepetido('a', tamanho);

            memcpy(linha, "ec ", 3);
            memcpy(linha + limites[i], escondido, strlen(escondido));
            linha[tamanho] = '\0';
            rodar(linha);

            if (existe("invadido.txt")) {
                falha("uma linha de %d caracteres terminada em 'criar invadido.txt x' teve o final executado "
                      "como outro comando (criou invadido.txt)", limites[i]);
                remove("invadido.txt");
            }

            free(linha);
        }
    }

    comecar(B, ROBUSTEZ, "ultimo comando sem Enter no final");
    executarBruto("ec ultimo", 9, 0);
    verificarSaude(0);
    esperarNaSaida("ultimo");

    comecar(B, ROBUSTEZ, "caractere nulo no meio da linha");
    executarBruto("ec ab\0cd\n", 9, 1);
    verificarSaude(1);

    comecar(B, SEGURANCA, "caractere nulo no inicio da linha");
    /* strlen da 0: quem faz comando[strlen(comando) - 1] le comando[-1], fora do vetor. */
    executarBruto("\0ec ab\n", 7, 1);
    verificarSaude(1);

    comecar(B, SEGURANCA, "byte nulo nao esconde uma linha longa");
    {
        /* Com um '\0' logo no comeco, o strlen ve uma linha curta, mas o fgets encheu o vetor:
           conferir o tamanho so com strlen deixa o resto da linha virar outro comando. */
        const char *escondido = "criar invadido.txt x\n";
        size_t inicio_escondido = (size_t)LIM_LINHA - 1;
        size_t tamanho = inicio_escondido + strlen(escondido);
        char *linha = textoRepetido('a', tamanho);

        memcpy(linha, "ec a", 4);
        linha[4] = '\0';
        memcpy(linha + inicio_escondido, escondido, strlen(escondido));
        executarBruto(linha, tamanho, 1);
        verificarSaude(1);

        if (existe("invadido.txt")) {
            falha("uma linha de %d caracteres com um byte nulo no comeco teve o final executado "
                  "como outro comando (criou invadido.txt)", LIM_LINHA - 1);
            remove("invadido.txt");
        }

        free(linha);
    }

    comecar(B, ROBUSTEZ, "tab no lugar de espaco");
    rodar("ec\tola\n");
}

static void testarAjuda(void) {
    const char *B = "ajuda";
    const char *comandos[] = {"ajuda", "sair", "ec", "criar", "cat", "cesar", "hill",
                              "registrar", "login", "logout", "quem-sou"};

    comecar(B, ESPECIFICACAO, "ajuda lista todos os comandos");
    rodar("ajuda\n");
    for (int i = 0; i < 11; i++) esperarNaSaida(comandos[i]);

    for (int i = 0; i < 11; i++) {
        char nome[80], entrada[80];

        snprintf(nome, sizeof nome, "ajuda %s mostra a ajuda do comando", comandos[i]);
        snprintf(entrada, sizeof entrada, "ajuda %s\n", comandos[i]);
        comecar(B, ESPECIFICACAO, nome);
        rodar(entrada);
        esperarSemErros();
        esperarSaidaUtil();
    }

    comecar(B, ESPECIFICACAO, "ajuda de comando inexistente avisa");
    rodar("ajuda comandoquenaoexiste\n");
    esperarAviso();

    comecar(B, ROBUSTEZ, "ajuda <cifra> cifrar/decifrar funciona (cesar e hill)");
    {
        const char *entradas[] = {"ajuda cesar cifrar\n", "ajuda cesar decifrar\n", "ajuda hill cifrar\n",
                                  "ajuda hill decifrar\n"};

        for (int i = 0; i < 4; i++) {
            rodar(entradas[i]);
            esperarSemErros();
            esperarSaidaUtil();
        }
    }

    comecar(B, ROBUSTEZ, "ajuda com argumentos demais avisa");
    rodar("ajuda cat ec criar\n");
    esperarAviso();
}

static void testarSair(void) {
    const char *B = "sair";

    comecar(B, ESPECIFICACAO, "sair mostra despedida e encerra o terminal");
    executar("sair\n");
    verificarSaude(0);
    esperarSaidaUtil();
    if (procurar(saida, tamanho_saida, MARCA_FIM)) falha("o terminal continuou rodando comandos depois do sair");
}

static void testarEc(void) {
    const char *B = "ec";

    comecar(B, ESPECIFICACAO, "ec ola mundo imprime ola mundo");
    rodar("ec ola mundo\n");
    esperarLinha("ola mundo");

    comecar(B, ESPECIFICACAO, "ec sem texto avisa");
    rodar("ec\n");
    esperarAviso();

    comecar(B, ROBUSTEZ, "ec com texto de 4000 caracteres");
    {
        char *texto = textoRepetido('b', 4000);
        char *entrada = alocar(4100);

        snprintf(entrada, 4100, "ec %s\n", texto);
        rodar(entrada);
        esperarLinha(texto);
        free(texto);
        free(entrada);
    }

    comecar(B, SEGURANCA, "ec %s%n%x%p imprime o texto literalmente (sem printf(texto))");
    rodar("ec %s%n%x%p\n");
    esperarLinha("%s%n%x%p");

    comecar(B, ROBUSTEZ, "ec com acentos");
    rodar("ec \"ação é ótima\"\n");
    esperarLinha("ação é ótima");
}

static void testarCriar(void) {
    const char *B = "criar";

    comecar(B, ESPECIFICACAO, "criar msg.txt def cria o arquivo com o texto");
    rodar("criar msg.txt def\n");
    esperarArquivoComeca("msg.txt", "def");
    esperarSaidaUtil();
    esperarSemErros();

    comecar(B, ESPECIFICACAO, "criar substitui um arquivo existente");
    criarArquivoDeTeste("msg.txt", "conteudo antigo\n");
    rodar("criar msg.txt novo\n");
    esperarArquivoComeca("msg.txt", "novo");
    esperarArquivoNaoContem("msg.txt", "antigo", "o conteudo antigo deveria ter sido substituido");

    comecar(B, ESPECIFICACAO, "criar com texto entre aspas");
    rodar("criar msg.txt \"ola mundo\"\n");
    esperarArquivoComeca("msg.txt", "ola mundo");

    comecar(B, ESPECIFICACAO, "criar sem texto avisa e nao cria o arquivo");
    rodar("criar msg.txt\n");
    esperarAviso();
    esperarSemArquivo("msg.txt");

    comecar(B, ESPECIFICACAO, "criar sem nome avisa");
    rodar("criar\n");
    esperarAviso();

    comecar(B, ESPECIFICACAO, "criar com nome vazio avisa");
    rodar("criar \"\" texto\n");
    esperarAviso();

    comecar(B, ESPECIFICACAO, "criar com barra no nome avisa e nao cria dentro da pasta");
    criarPasta("pasta");
    rodar("criar pasta/x.txt texto\n");
    esperarAviso();
    esperarSemArquivo("pasta" SEP "x.txt");

    comecar(B, SEGURANCA, "criar ../fora.txt nao escapa da pasta de trabalho");
    rodar("criar ../fora.txt texto\n");
    esperarAviso();
    if (existe(".." SEP "fora.txt")) falha("o arquivo foi criado FORA da pasta de trabalho (../fora.txt)");

    comecar(B, SEGURANCA, "criar com barra invertida (..\\fora.txt) e recusado");
    rodar("criar ..\\fora.txt texto\n");
    esperarAviso();
    esperarSemArquivo("..\\fora.txt");
    if (existe(".." SEP "fora.txt")) falha("o arquivo foi criado FORA da pasta de trabalho");

    comecar(B, ROBUSTEZ, "criar com nome de 300 caracteres");
    {
        char *nome = textoRepetido('n', 300);
        char *entrada = alocar(400);

        snprintf(entrada, 400, "criar %s texto\n", nome);
        rodar(entrada);
        free(nome);
        free(entrada);
    }

    comecar(B, SEGURANCA, "criar com %s%n%x no texto grava o texto literalmente");
    rodar("criar msg.txt %s%n%x\n");
    esperarArquivoComeca("msg.txt", "%s%n%x");

    comecar(B, ROBUSTEZ, "criar com o nome de uma pasta existente avisa");
    criarPasta("pasta");
    rodar("criar pasta texto\n");
    esperarAviso();
}

static void testarCat(void) {
    const char *B = "cat";

    comecar(B, ESPECIFICACAO, "cat msg.txt mostra o conteudo");
    criarArquivoDeTeste("msg.txt", "def\n");
    rodar("cat msg.txt\n");
    esperarLinha("def");

    comecar(B, ESPECIFICACAO, "cat de arquivo inexistente avisa");
    rodar("cat naoexiste.txt\n");
    esperarAviso();

    comecar(B, ESPECIFICACAO, "cat sem argumento avisa");
    rodar("cat\n");
    esperarAviso();

    comecar(B, ROBUSTEZ, "cat de varios arquivos mostra todos");
    criarArquivoDeTeste("a.txt", "primeiro\n");
    criarArquivoDeTeste("b.txt", "segundo\n");
    rodar("cat a.txt b.txt\n");
    esperarNaSaida("primeiro");
    esperarNaSaida("segundo");

    comecar(B, ROBUSTEZ, "cat de arquivo vazio");
    criarArquivoDeTeste("vazio.txt", "");
    rodar("cat vazio.txt\n");
    esperarSemErros();

    comecar(B, ROBUSTEZ, "cat de arquivo binario (bytes nulos e 0xFF)");
    escreverArquivo("binario.dat", "\0\xff\x01" "abc\0\xfe", 8);
    rodar("cat binario.dat\n");

    comecar(B, ROBUSTEZ, "cat de uma pasta nao trava");
    criarPasta("pasta");
    rodar("cat pasta\n");

    comecar(B, ROBUSTEZ, "cat de arquivo de 1 MB mostra tudo");
    criarArquivoRepetido("grande.txt", 'z', UM_MEGA);
    rodar("cat grande.txt\n");
    if (tamanho_saida < UM_MEGA) falha("mostrou %zu bytes de um arquivo de %d", tamanho_saida, UM_MEGA);

    comecar(B, ROBUSTEZ, "cat de linha de 10 000 caracteres sem Enter");
    {
        char *texto = textoRepetido('q', 10000);

        criarArquivoDeTeste("linha.txt", texto);
        rodar("cat linha.txt\n");
        if (!procurar(saida, tamanho_saida, texto)) falha("a linha de 10 000 caracteres nao apareceu inteira");
        free(texto);
    }
}

static void testarCesar(void) {
    const char *B = "cesar";

    comecar(B, ESPECIFICACAO, "cesar cifrar -t ABC 3 mostra DEF");
    rodar("cesar cifrar -t ABC 3\n");
    esperarLinha("DEF");

    comecar(B, ESPECIFICACAO, "cesar decifrar -t DEF 3 mostra ABC");
    rodar("cesar decifrar -t DEF 3\n");
    esperarLinha("ABC");

    comecar(B, ESPECIFICACAO, "volta circular no alfabeto (XYZ com 3 vira ABC)");
    rodar("cesar cifrar -t XYZ 3\n");
    esperarLinha("ABC");

    comecar(B, ESPECIFICACAO, "mantem maiusculas e minusculas, numeros e pontuacao");
    rodar("cesar cifrar -t \"Ola, Mundo! 123\" 3\n");
    esperarLinha("Rod, Pxqgr! 123");

    comecar(B, ESPECIFICACAO, "deslocamento de 1 digito funciona depois de um comando mais longo");
    /* O vetor da linha e reaproveitado entre comandos: o que vem depois do "3" e sobra do comando
       anterior. Quem le uma posicao fixa do argumento (ex.: argumento[3]) le essa sobra. */
    rodar("ec aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\ncesar cifrar -t abc 3\n");
    esperarLinha("def");

    comecar(B, ESPECIFICACAO, "deslocamento 0 nao muda o texto");
    rodar("cesar cifrar -t ABC 0\n");
    esperarLinha("ABC");

    comecar(B, ESPECIFICACAO, "deslocamento 25 (limite)");
    rodar("cesar cifrar -t ABC 25\n");
    esperarLinha("ZAB");

    comecar(B, ESPECIFICACAO, "deslocamento fora de 0 a 25 avisa");
    {
        const char *invalidos[] = {"cesar cifrar -t ABC 26", "cesar cifrar -t ABC -1", "cesar cifrar -t ABC 100"};
        todasDevemAvisar(invalidos, 3);
    }

    comecar(B, ESPECIFICACAO, "deslocamento que nao e numero avisa (abc, 3x, 1/, vazio)");
    {
        const char *invalidos[] = {"cesar cifrar -t ABC abc", "cesar cifrar -t ABC 3x",
                                   "cesar cifrar -t ABC 1/", "cesar cifrar -t ABC \"\""};
        todasDevemAvisar(invalidos, 4);
        rodar("cesar cifrar -t ABC 1/\n");
        if (temLinha(saida, tamanho_saida, "JKL")) falha("'1/' foi aceito como deslocamento 9 (resultado JKL)");
    }

    comecar(B, ESPECIFICACAO, "falta de argumentos avisa");
    {
        const char *faltando[] = {"cesar", "cesar cifrar", "cesar cifrar -t", "cesar cifrar -t ABC"};
        todasDevemAvisar(faltando, 4);
    }

    comecar(B, ESPECIFICACAO, "modo ou opcao invalida avisa");
    {
        const char *invalidos[] = {"cesar trocar -t ABC 3", "cesar cifrar -x ABC 3"};
        todasDevemAvisar(invalidos, 2);
    }

    comecar(B, ESPECIFICACAO, "cesar cifrar -f grava <arquivo>.cifrado");
    criarArquivoDeTeste("msg.txt", "Ola, Mundo!\n");
    rodar("cesar cifrar -f msg.txt 3\n");
    esperarConteudo("msg.txt.cifrado", "Rod, Pxqgr!\n");

    comecar(B, ESPECIFICACAO, "cesar decifrar -f grava <arquivo>.decifrado com o original");
    criarArquivoDeTeste("msg.txt.cifrado", "Rod, Pxqgr!\n");
    rodar("cesar decifrar -f msg.txt.cifrado 3\n");
    esperarConteudo("msg.txt.cifrado.decifrado", "Ola, Mundo!\n");

    comecar(B, ESPECIFICACAO, "-f com arquivo inexistente avisa e nao cria saida");
    rodar("cesar cifrar -f naoexiste.txt 3\n");
    esperarAviso();
    esperarSemArquivo("naoexiste.txt.cifrado");

    comecar(B, ROBUSTEZ, "acentos ficam iguais (maçã com 3 vira pdçã)");
    rodar("cesar cifrar -t maçã 3\n");
    esperarLinha("pdçã");

    comecar(B, ROBUSTEZ, "texto de 4000 letras");
    {
        char *texto = textoRepetido('a', 4000);
        char *esperado = textoRepetido('b', 4000);
        char *entrada = alocar(4100);

        snprintf(entrada, 4100, "cesar cifrar -t %s 1\n", texto);
        rodar(entrada);
        esperarLinha(esperado);
        free(texto);
        free(esperado);
        free(entrada);
    }

    comecar(B, ROBUSTEZ, "-f com bytes 0xFF nao para no meio do arquivo");
    escreverArquivo("binario.dat", "AB\xff" "CD", 5);
    rodar("cesar cifrar -f binario.dat 3\n");
    {
        size_t tamanho = 0;
        char *dados = lerArquivoInteiro("binario.dat.cifrado", &tamanho);

        if (!dados) {
            falha("o arquivo binario.dat.cifrado deveria existir");
        } else if (tamanho != 5) {
            falha("o arquivo de entrada tem 5 bytes, mas o cifrado ficou com %zu (parou no byte 0xFF?)", tamanho);
        }

        free(dados);
    }

    comecar(B, ROBUSTEZ, "nome de arquivo com 300 caracteres");
    {
        char *nome = textoRepetido('n', 300);
        char *entrada = alocar(400);

        snprintf(entrada, 400, "cesar cifrar -f %s 3\n", nome);
        rodar(entrada);
        esperarAviso();
        free(nome);
        free(entrada);
    }
}

/* Devolve a primeira linha da ultima saida (o resultado de um "-t"). */
static void resultadoDaUltimaSaida(char *destino, size_t tamanho) {
    primeiraLinha(saida, tamanho_saida, destino, tamanho);
}

static void testarHill(void) {
    const char *B = "hill";
    char cifrado[5000], entrada[5100];

    comecar(B, ESPECIFICACAO, "exemplo classico 2x2: short example com HILL vira apadj tftwlfj");
    rodar("hill cifrar -t \"short example\" HILL\n");
    esperarLinha("apadj tftwlfj");

    comecar(B, ESPECIFICACAO, "decifrar volta ao original (apadj tftwlfj)");
    rodar("hill decifrar -t \"apadj tftwlfj\" HILL\n");
    esperarLinha("short example");

    comecar(B, ESPECIFICACAO, "exemplo classico 3x3: ACT com GYBNQKURP vira POH");
    rodar("hill cifrar -t ACT GYBNQKURP\n");
    esperarLinha("POH");

    comecar(B, ESPECIFICACAO, "exemplo classico 3x3: CAT com GYBNQKURP vira FIN");
    rodar("hill cifrar -t CAT GYBNQKURP\n");
    esperarLinha("FIN");

    comecar(B, ESPECIFICACAO, "ida e volta com preenchimento (texto que nao fecha o bloco)");
    rodar("hill cifrar -t \"Ola, Mundo!\" GYBNQKURP\n");
    resultadoDaUltimaSaida(cifrado, sizeof cifrado);
    snprintf(entrada, sizeof entrada, "hill decifrar -t \"%s\" GYBNQKURP\n", cifrado);
    rodar(entrada);
    if (strncmp(saida, "Ola, Mundo!", 11) != 0) falha("decifrar o resultado nao voltou a 'Ola, Mundo!'");

    comecar(B, ESPECIFICACAO, "chave lida de arquivo (-k)");
    criarArquivoDeTeste("chave.txt", "HILL\n");
    rodar("hill cifrar -t \"short example\" -k chave.txt\n");
    esperarLinha("apadj tftwlfj");

    comecar(B, ROBUSTEZ, "arquivo de chave salvo no Windows (fim de linha \\r\\n)");
    criarArquivoDeTeste("chave.txt", "HILL\r\n");
    rodar("hill cifrar -t \"short example\" -k chave.txt\n");
    esperarLinha("apadj tftwlfj");

    comecar(B, ROBUSTEZ, "arquivo de chave com letras a mais avisa (nao corta a chave em silencio)");
    /* Se so as primeiras letras fossem lidas, GYBNQKURP + ZZ viraria a chave GYBNQKURP sem aviso. */
    criarArquivoDeTeste("chave.txt", "GYBNQKURPZZ\n");
    rodar("hill cifrar -t ACT -k chave.txt\n");
    esperarAviso();
    if (temLinha(saida, tamanho_saida, "POH")) falha("a chave GYBNQKURPZZ do arquivo foi cortada para GYBNQKURP sem aviso");
    criarArquivoDeTeste("chave.txt", "HILLZZZZZZZZZZZZZZZZZZZZZZZZZZ\n");
    rodar("hill cifrar -t \"short example\" -k chave.txt\n");
    esperarAviso();
    if (temLinha(saida, tamanho_saida, "apadj tftwlfj")) falha("a chave do arquivo foi cortada para HILL sem aviso");

    comecar(B, ESPECIFICACAO, "-f grava .cifrado e decifrar -f volta ao original");
    criarArquivoDeTeste("msg.txt", "Primeira linha, com pontuacao!\nSegunda: acentuação é mantida.\n");
    rodar("hill cifrar -f msg.txt HILL\n");
    esperarArquivo("msg.txt.cifrado");
    rodar("hill decifrar -f msg.txt.cifrado HILL\n");
    esperarArquivoComeca("msg.txt.cifrado.decifrado", "Primeira linha, com pontuacao!\nSegunda: acentuação é mantida.\n");

    comecar(B, ESPECIFICACAO, "chave com tamanho diferente de 4 ou 9 avisa");
    {
        const char *invalidas[] = {"hill cifrar -t ABC HIL", "hill cifrar -t ABC HILLX", "hill cifrar -t ABC HILLHILLHILL"};
        todasDevemAvisar(invalidas, 3);
    }

    comecar(B, ESPECIFICACAO, "chave com caracteres que nao sao letras avisa");
    {
        const char *invalidas[] = {"hill cifrar -t ABC HIL1", "hill cifrar -t ABC \"HI L\"", "hill cifrar -t ABC ÇILL"};
        todasDevemAvisar(invalidas, 3);
    }

    comecar(B, ESPECIFICACAO, "chave vazia avisa");
    rodar("hill cifrar -t ABC \"\"\n");
    esperarAviso();

    comecar(B, ESPECIFICACAO, "chave sem inversa modulo 26 avisa (AAAA, BBBB, ABCDEFGHI)");
    {
        const char *invalidas[] = {"hill cifrar -t ABC AAAA", "hill cifrar -t ABC BBBB", "hill cifrar -t ABC ABCDEFGHI"};
        todasDevemAvisar(invalidas, 3);
    }

    comecar(B, ESPECIFICACAO, "arquivo de chave inexistente ou vazio avisa");
    criarArquivoDeTeste("vazia.txt", "");
    {
        const char *invalidas[] = {"hill cifrar -t ABC -k naoexiste.txt", "hill cifrar -t ABC -k vazia.txt"};
        todasDevemAvisar(invalidas, 2);
    }

    comecar(B, ESPECIFICACAO, "falta de argumentos avisa");
    {
        const char *faltando[] = {"hill", "hill cifrar", "hill cifrar -t ABC", "hill cifrar -t ABC -k"};
        todasDevemAvisar(faltando, 4);
    }

    comecar(B, ROBUSTEZ, "arquivo maior que o limite nao trava nem derruba");
    criarArquivoRepetido("enorme.txt", 'a', UM_MEGA + 1);
    rodar("hill cifrar -f enorme.txt HILL\n");

    comecar(B, ROBUSTEZ, "texto de 4000 letras vai e volta");
    {
        char *texto = textoRepetido('k', 4000);
        char *grande = alocar(8200);

        snprintf(grande, 8200, "hill cifrar -t %s HILL\n", texto);
        rodar(grande);
        resultadoDaUltimaSaida(cifrado, sizeof cifrado);
        snprintf(grande, 8200, "hill decifrar -t %s HILL\n", cifrado);
        rodar(grande);
        if (strncmp(saida, texto, 4000) != 0) falha("decifrar nao voltou ao texto original de 4000 letras");
        free(texto);
        free(grande);
    }
}

/* Roda a mesma tentativa de injecao com senhas de varios tamanhos: os comuns da lista e os que
   saem do TAMANHO_MAX_SENHA lido do codigo (o vetor costuma ter TAMANHO_MAX_SENHA + 2 posicoes). */
static void senhaLongaNaoVaza(const char *antes) {
    int tamanhos[TOTAL_LIMITES_SENHA + 3];
    int total = 0;

    for (int i = 0; i < TOTAL_LIMITES_SENHA; i++) tamanhos[total++] = LIMITES_SENHA[i];

    for (int extra = 0; extra <= 2; extra++) {
        int valor = LIM_SENHA_MAX + extra;
        int repetido = 0;

        for (int i = 0; i < total; i++) {
            if (tamanhos[i] == valor) repetido = 1;
        }

        if (!repetido) tamanhos[total++] = valor;
    }

    for (int i = 0; i < total; i++) {
        int limite = tamanhos[i];
        const char *escondido = "criar invadido.txt x\n";
        size_t tamanho_antes = strlen(antes);
        size_t tamanho = tamanho_antes + (size_t)limite + strlen(escondido);
        char *entrada = alocar(tamanho + 1);

        memcpy(entrada, antes, tamanho_antes);
        memset(entrada + tamanho_antes, 'a', (size_t)limite);
        memcpy(entrada + tamanho_antes + limite, escondido, strlen(escondido) + 1);

        remove(".usuarios.txt");
        rodar(entrada);

        if (existe("invadido.txt")) {
            falha("uma senha de %d caracteres terminada em 'criar invadido.txt x' teve o final executado "
                  "como comando do terminal (criou invadido.txt)", limite);
            remove("invadido.txt");
        }

        free(entrada);
    }
}

static const char *ARQUIVO_ADULTERADO =
    "\n\n"
    "linha com muitas palavras a b c d e f g h i j\n"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\n"
    "somente_nome\n"
    "\x01\x02 \x03lixo\n"
    "nome_com_senha_enorme AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n";

static void testarRegistrar(void) {
    const char *B = "registrar";

    comecar(B, ESPECIFICACAO, "o primeiro usuario e registrado (sem .usuarios.txt ainda)");
    rodar("registrar " USUARIO "\n" SENHA "\n" SENHA "\n");
    esperarArquivo(".usuarios.txt");
    esperarArquivoContem(".usuarios.txt", USUARIO);

    comecar(B, SEGURANCA, "a senha nao fica em texto puro no arquivo");
    rodar("registrar " USUARIO "\n" SENHA "\n" SENHA "\n");
    esperarArquivo(".usuarios.txt");
    esperarArquivoNaoContem(".usuarios.txt", SENHA, "a senha \"" SENHA "\" aparece em texto puro no .usuarios.txt");

    comecar(B, ESPECIFICACAO, "usuario repetido e recusado");
    prepararUsuario(USUARIO, SENHA);
    rodar("registrar " USUARIO "\nOutra1234\nOutra1234\n");
    esperarAviso();
    {
        size_t tamanho;
        char *dados = lerArquivoInteiro(".usuarios.txt", &tamanho);

        if (dados && contarOcorrencias(dados, tamanho, USUARIO) > 1) {
            falha("o usuario '" USUARIO "' ficou registrado %d vezes", contarOcorrencias(dados, tamanho, USUARIO));
        }

        free(dados);
    }

    comecar(B, ESPECIFICACAO, "senhas diferentes sao recusadas");
    rodar("registrar " USUARIO "\n" SENHA "\nSenha124\n");
    esperarAviso();
    esperarArquivoNaoContem(".usuarios.txt", USUARIO, "o usuario foi registrado mesmo com as senhas diferentes");

    comecar(B, ESPECIFICACAO, "nome vazio e recusado");
    rodar("registrar \"\"\n" SENHA "\n" SENHA "\n");
    esperarAviso();
    {
        size_t tamanho;
        char *dados = lerArquivoInteiro(".usuarios.txt", &tamanho);

        if (dados && tamanho > 0 && (dados[0] == ' ' || procurar(dados, tamanho, "\n "))) {
            falha("foi gravado um usuario com nome vazio");
        }

        free(dados);
    }

    comecar(B, ESPECIFICACAO, "nome com espaco e recusado (quebraria o arquivo)");
    rodar("registrar \"ana maria\"\n" SENHA "\n" SENHA "\n");
    esperarAviso();
    esperarArquivoNaoContem(".usuarios.txt", "ana maria", "o usuario 'ana maria' (com espaco) foi registrado");

    comecar(B, ESPECIFICACAO, "registrar sem nome avisa");
    rodar("registrar\n");
    esperarAviso();

    comecar(B, ESPECIFICACAO, "dois usuarios ficam registrados");
    prepararUsuario(USUARIO, SENHA);
    rodar("registrar " OUTRO_USUARIO "\n" SENHA "\n" SENHA "\n");
    esperarArquivoContem(".usuarios.txt", USUARIO);
    esperarArquivoContem(".usuarios.txt", OUTRO_USUARIO);

    comecar(B, ROBUSTEZ, "senha com espacos funciona e o arquivo continua integro");
    rodar("registrar " USUARIO "\nminha senha boa\nminha senha boa\nregistrar " OUTRO_USUARIO "\n" SENHA "\n" SENHA "\n");
    esperarArquivoContem(".usuarios.txt", USUARIO);
    esperarArquivoContem(".usuarios.txt", OUTRO_USUARIO);

    comecar(B, SEGURANCA, "senha vazia e recusada");
    rodar("registrar " USUARIO "\n\n\n");
    esperarArquivoNaoContem(".usuarios.txt", USUARIO, "o usuario foi registrado com senha vazia");

    comecar(B, SEGURANCA, "senha longa nao vaza o resto da linha como comando do terminal");
    senhaLongaNaoVaza("registrar " OUTRO_USUARIO "\n" SENHA "\n");

    comecar(B, ROBUSTEZ, "nome de 100 caracteres");
    {
        char *nome = textoRepetido('n', 100);
        char entrada[300];

        snprintf(entrada, sizeof entrada, "registrar %s\n" SENHA "\n" SENHA "\n", nome);
        rodar(entrada);
        free(nome);
    }

    comecar(B, SEGURANCA, ".usuarios.txt adulterado (linhas vazias, enormes, lixo) nao derruba o registrar");
    criarArquivoDeTeste(".usuarios.txt", ARQUIVO_ADULTERADO);
    rodar("registrar " OUTRO_USUARIO "\n" SENHA "\n" SENHA "\n");
    esperarArquivoContem(".usuarios.txt", OUTRO_USUARIO);
}

static void testarLogin(void) {
    const char *B = "login";

    comecar(B, ESPECIFICACAO, "login com a senha certa inicia a sessao");
    prepararUsuario(USUARIO, SENHA);
    rodar("login " USUARIO "\n" SENHA "\nec MARCA_A\nquem-sou\nec MARCA_B\n");
    esperarEntre("MARCA_A", "MARCA_B", USUARIO, "depois do login, o quem-sou deveria mostrar '" USUARIO "'");

    comecar(B, ESPECIFICACAO, "senha errada nao inicia a sessao");
    prepararUsuario(USUARIO, SENHA);
    rodar("login " USUARIO "\nErrada999\nec MARCA_A\nquem-sou\nec MARCA_B\n");
    esperarAviso();
    esperarNaoEntre("MARCA_A", "MARCA_B", USUARIO, "com a senha errada a sessao foi iniciada mesmo assim");

    comecar(B, ESPECIFICACAO, "usuario inexistente nao inicia a sessao");
    prepararUsuario(USUARIO, SENHA);
    rodar("login " OUTRO_USUARIO "\n" SENHA "\nec MARCA_A\nquem-sou\nec MARCA_B\n");
    esperarNaoEntre("MARCA_A", "MARCA_B", OUTRO_USUARIO, "um usuario que nao existe conseguiu entrar");

    comecar(B, ESPECIFICACAO, "login sem nenhum usuario registrado (sem .usuarios.txt)");
    rodar("login " USUARIO "\n" SENHA "\n");
    esperarAviso();

    comecar(B, ESPECIFICACAO, "login sem argumento avisa");
    rodar("login\n");
    esperarAviso();

    comecar(B, BOA_PRATICA, "login com sessao ativa nao troca de usuario");
    prepararUsuario(USUARIO, SENHA);
    executar("registrar " OUTRO_USUARIO "\n" SENHA "\n" SENHA "\n");
    rodar("login " USUARIO "\n" SENHA "\nlogin " OUTRO_USUARIO "\n" SENHA "\nec MARCA_A\nquem-sou\nec MARCA_B\n");
    esperarEntre("MARCA_A", "MARCA_B", USUARIO, "a sessao de '" USUARIO "' deveria continuar");
    esperarNaoEntre("MARCA_A", "MARCA_B", OUTRO_USUARIO, "o segundo login trocou de usuario sem logout");

    comecar(B, SEGURANCA, "senha longa nao vaza o resto da linha como comando do terminal");
    senhaLongaNaoVaza("login " USUARIO "\n");

    comecar(B, ROBUSTEZ, "nome de 100 caracteres");
    {
        char *nome = textoRepetido('n', 100);
        char entrada[300];

        snprintf(entrada, sizeof entrada, "login %s\n" SENHA "\n", nome);
        rodar(entrada);
        free(nome);
    }

    comecar(B, SEGURANCA, "linha do arquivo so com o nome nao deixa entrar com senha vazia");
    criarArquivoDeTeste(".usuarios.txt", "joao\n");
    rodar("login joao\n\nec MARCA_A\nquem-sou\nec MARCA_B\n");
    esperarNaoEntre("MARCA_A", "MARCA_B", "joao", "entrou com senha vazia num usuario sem senha no arquivo");

    comecar(B, SEGURANCA, ".usuarios.txt adulterado nao derruba o login");
    criarArquivoDeTeste(".usuarios.txt", ARQUIVO_ADULTERADO);
    rodar("login nome_com_senha_enorme\nqualquer1\nlogin somente_nome\n\n");

    comecar(B, BOA_PRATICA, "mesma mensagem para usuario inexistente e senha errada");
    prepararUsuario(USUARIO, SENHA);
    {
        char *primeira;
        size_t tamanho_primeira;

        executar("login " USUARIO "\nErrada999\n");
        tamanho_primeira = tamanho_saida + tamanho_erros;
        primeira = alocar(tamanho_primeira + 1);
        memcpy(primeira, saida, tamanho_saida);
        memcpy(primeira + tamanho_saida, erros, tamanho_erros);
        primeira[tamanho_primeira] = '\0';

        executar("login " OUTRO_USUARIO "\nErrada999\n");

        char *segunda = alocar(tamanho_saida + tamanho_erros + 1);
        memcpy(segunda, saida, tamanho_saida);
        memcpy(segunda + tamanho_saida, erros, tamanho_erros);
        segunda[tamanho_saida + tamanho_erros] = '\0';

        /* Os nomes podem aparecer na mensagem: troca os dois por "X" antes de comparar. */
        char *partes[2] = {primeira, segunda};
        const char *nomes[2] = {USUARIO, OUTRO_USUARIO};

        for (int p = 0; p < 2; p++) {
            char *achado;

            while ((achado = strstr(partes[p], nomes[p])) != NULL) {
                *achado = 'X';
                memmove(achado + 1, achado + strlen(nomes[p]), strlen(achado + strlen(nomes[p])) + 1);
            }
        }

        if (strcmp(primeira, segunda) != 0) {
            char a[200], b[200];
            falha("as respostas sao diferentes, o que revela quais usuarios existem: \"%s\" x \"%s\"",
                  resumir(primeira, strlen(primeira), a, sizeof a), resumir(segunda, strlen(segunda), b, sizeof b));
        }

        free(primeira);
        free(segunda);
    }

    comecar(B, SEGURANCA, "a sessao nao e gravada em nenhum arquivo");
    prepararUsuario(USUARIO, SENHA);
    rodar("login " USUARIO "\n" SENHA "\n");
    {
        DIR *pasta = opendir(".");
        struct dirent *item;

        while (pasta && (item = readdir(pasta)) != NULL) {
            if (arquivoDoExecutor(item->d_name) || strcmp(item->d_name, ".usuarios.txt") == 0) continue;
            falha("depois do login apareceu o arquivo '%s' (a sessao deve ficar so na memoria)", item->d_name);
        }

        if (pasta) closedir(pasta);
    }
}

static void testarSessao(void) {
    const char *B = "sessao";

    comecar(B, ESPECIFICACAO, "quem-sou sem sessao avisa que nao ha usuario");
    rodar("quem-sou\n");
    esperarSaidaUtil();

    comecar(B, ESPECIFICACAO, "fluxo completo: login, quem-sou, logout, quem-sou");
    prepararUsuario(USUARIO, SENHA);
    rodar("login " USUARIO "\n" SENHA "\nec MARCA_1\nquem-sou\nec MARCA_2\nlogout\nec MARCA_3\nquem-sou\nec MARCA_4\n");
    esperarEntre("MARCA_1", "MARCA_2", USUARIO, "o quem-sou deveria mostrar '" USUARIO "' depois do login");
    {
        size_t tamanho = 0;
        const char *trecho = trechoEntre("MARCA_2", "MARCA_3", &tamanho);

        if (trecho && !temTextoAlemDaMarca(trecho, tamanho)) falha("o logout deveria confirmar a saida");
    }
    esperarNaoEntre("MARCA_3", "MARCA_4", USUARIO, "depois do logout o quem-sou ainda mostra o usuario");

    comecar(B, ESPECIFICACAO, "logout sem sessao avisa");
    rodar("logout\n");
    esperarAviso();

    comecar(B, ESPECIFICACAO, "outro usuario consegue entrar depois do logout");
    prepararUsuario(USUARIO, SENHA);
    executar("registrar " OUTRO_USUARIO "\n" SENHA "\n" SENHA "\n");
    rodar("login " USUARIO "\n" SENHA "\nlogout\nlogin " OUTRO_USUARIO "\n" SENHA "\nec MARCA_A\nquem-sou\nec MARCA_B\n");
    esperarEntre("MARCA_A", "MARCA_B", OUTRO_USUARIO, "o quem-sou deveria mostrar '" OUTRO_USUARIO "'");

    comecar(B, ROBUSTEZ, "quem-sou e logout com argumentos avisam");
    {
        const char *invalidos[] = {"quem-sou ana", "logout agora"};
        todasDevemAvisar(invalidos, 2);
    }

    comecar(B, SEGURANCA, "a sessao acaba quando o terminal fecha");
    prepararUsuario(USUARIO, SENHA);
    executar("login " USUARIO "\n" SENHA "\n");
    rodar("ec MARCA_A\nquem-sou\nec MARCA_B\n");
    esperarNaoEntre("MARCA_A", "MARCA_B", USUARIO, "um terminal novo ja comecou com a sessao do anterior");

    comecar(B, ESPECIFICACAO, "sair com sessao ativa encerra o terminal");
    prepararUsuario(USUARIO, SENHA);
    executar("login " USUARIO "\n" SENHA "\nsair\n");
    verificarSaude(0);
    if (procurar(saida, tamanho_saida, MARCA_FIM)) falha("o terminal continuou rodando comandos depois do sair");
}

/* ------------------------------------------------------------------------------------------ */
/* Bateria de limites: cada tamanho maximo do codigo, no limite e logo depois dele            */
/* ------------------------------------------------------------------------------------------ */

static void anexar(char *destino, size_t tamanho, const char *texto) {
    size_t usado = strlen(destino);

    snprintf(destino + usado, tamanho - usado, "%s", texto);
}

/* Como anexar, mas aceita bytes nulos no meio (para montar entradas "sujas"). */
static void anexarBruto(char *destino, size_t *usado, const char *texto, size_t tamanho) {
    memcpy(destino + *usado, texto, tamanho);
    *usado += tamanho;
}

/* Nome de usuario com 'tamanho' caracteres validos e faceis de distinguir (abc...xyz0123...).
   Se o nome for cortado em algum lugar, o pedaco que sobra nao e igual ao nome inteiro. */
static char *nomeComTamanho(int tamanho) {
    const char *letras = "abcdefghijklmnopqrstuvwxyz0123456789";
    char *nome = alocar((size_t)tamanho + 1);

    for (int i = 0; i < tamanho; i++) nome[i] = letras[i % 36];

    nome[tamanho] = '\0';
    return nome;
}

/* Senha com 'tamanho' caracteres: "S123456789012...". */
static char *senhaComTamanho(int tamanho) {
    char *senha = alocar((size_t)(tamanho > 0 ? tamanho : 0) + 1);

    for (int i = 0; i < tamanho; i++) senha[i] = (char)('0' + i % 10);
    if (tamanho > 0) senha[0] = 'S';

    senha[tamanho > 0 ? tamanho : 0] = '\0';
    return senha;
}

/* Monta "ec p1 p2 ... pN" com 'total' argumentos (contando o ec) e a linha que o ec deve mostrar. */
static void montarArgumentos(int total, char *entrada, char *esperado, size_t tamanho) {
    snprintf(entrada, tamanho, "ec");
    esperado[0] = '\0';

    for (int i = 1; i < total; i++) {
        char palavra[16];

        snprintf(palavra, sizeof palavra, "%sp%d", i > 1 ? " " : "", i);
        anexar(esperado, tamanho, palavra);
        snprintf(palavra, sizeof palavra, " p%d", i);
        anexar(entrada, tamanho, palavra);
    }
}

/* Nome de arquivo no limite do vetor de destino (nome + sufixo + '\0' = limite) e logo acima. */
static void testarLimiteNome(const char *B, const char *comando, int limite, const char *argumento_final) {
    const char *modos[2] = {"cifrar", "decifrar"};
    const char *sufixos[2] = {".cifrado", ".decifrado"};

    for (int m = 0; m < 2; m++) {
        int maior = limite - 1 - (int)strlen(sufixos[m]);

        for (int extra = 0; extra <= 1; extra++) {
            int tamanho = maior + extra;
            char nome[300];

            if (extra == 0) {
                snprintf(nome, sizeof nome, "%s, TAMANHO_MAX_NOME_ARQUIVO = %d: %s com nome de %d caracteres grava '%s' inteiro",
                         comando, limite, modos[m], tamanho, sufixos[m]);
                comecar(B, ESPECIFICACAO, nome);
            } else {
                snprintf(nome, sizeof nome, "%s, TAMANHO_MAX_NOME_ARQUIVO = %d: %s com nome de %d caracteres avisa sem cortar o sufixo",
                         comando, limite, modos[m], tamanho);
                comecar(B, ROBUSTEZ, nome);
            }

            if (tamanho < 1) {
                pular("o limite lido do codigo e pequeno demais para este teste");
                continue;
            }

            char *arquivo = textoRepetido('n', (size_t)tamanho);
            char *destino = alocar((size_t)tamanho + 20);
            char *entrada = alocar((size_t)tamanho + 100);

            snprintf(destino, (size_t)tamanho + 20, "%s%s", arquivo, sufixos[m]);
            snprintf(entrada, (size_t)tamanho + 100, "%s %s -f %s %s\n", comando, modos[m], arquivo, argumento_final);

            if (!tentarCriarArquivo(arquivo, "abcd\n")) {
                pular("o sistema nao aceita um nome de arquivo deste tamanho");
            } else if (extra == 0 && !tentarCriarArquivo(destino, "")) {
                pular("o sistema nao aceita o nome do arquivo de destino (limite do proprio sistema)");
            } else {
                remove(destino);
                rodar(entrada);

                if (extra == 0 && !existe(destino)) {
                    falha("o arquivo '<%d letras n>%s' deveria ter sido criado com o nome inteiro", tamanho, sufixos[m]);
                }

                if (extra == 1) {
                    esperarAviso();
                    destino[strlen(destino) - 1] = '\0'; /* o nome que sairia se o snprintf cortasse o final */

                    if (existe(destino)) {
                        falha("foi criado '<%d letras n>%s', com o sufixo cortado: o nome passou do vetor e o snprintf cortou o final",
                              tamanho, destino + tamanho);
                    }
                }
            }

            free(arquivo);
            free(destino);
            free(entrada);
        }
    }
}

static void testarLimites(void) {
    const char *B = "limites";
    char nome[300];

    /* ---- MAX_SIZE: o fgets le MAX_SIZE - 1 caracteres; com o Enter, cabem MAX_SIZE - 2 ---- */
    int maior_linha = LIM_LINHA - 2;

    snprintf(nome, sizeof nome, "MAX_SIZE = %d: linha de %d caracteres (o maximo) funciona inteira", LIM_LINHA, maior_linha);
    comecar(B, ESPECIFICACAO, nome);
    {
        char *texto = textoRepetido('a', (size_t)maior_linha - 3);
        char *entrada = alocar((size_t)maior_linha + 2);

        snprintf(entrada, (size_t)maior_linha + 2, "ec %s\n", texto);
        rodar(entrada);
        if (!temLinha(saida, tamanho_saida, texto)) falha("a linha de %d caracteres nao apareceu inteira", maior_linha);
        free(texto);
        free(entrada);
    }

    snprintf(nome, sizeof nome, "MAX_SIZE = %d: linha de %d caracteres avisa e nao roda pela metade", LIM_LINHA, maior_linha + 1);
    comecar(B, SEGURANCA, nome);
    {
        char *texto = textoRepetido('b', (size_t)maior_linha + 1 - 3);
        char *entrada = alocar((size_t)maior_linha + 3);

        snprintf(entrada, (size_t)maior_linha + 3, "ec %s\n", texto);
        rodar(entrada);
        esperarAviso();

        if (procurar(saida, tamanho_saida, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb")) {
            falha("a linha passou do limite, mas foi executada (inteira ou cortada) em vez de recusada");
        }

        free(texto);
        free(entrada);
    }

    /* ---- MAX_ARGUMENTS: o vetor de ponteiros para os argumentos ---- */
    {
        size_t tamanho = (size_t)(LIM_ARGUMENTOS + 2) * 8 + 64;
        char *entrada = alocar(tamanho);
        char *esperado = alocar(tamanho);

        snprintf(nome, sizeof nome, "MAX_ARGUMENTS = %d: comando com %d argumentos (o maximo) funciona", LIM_ARGUMENTOS, LIM_ARGUMENTOS);
        comecar(B, ESPECIFICACAO, nome);
        montarArgumentos(LIM_ARGUMENTOS, entrada, esperado, tamanho);
        anexar(entrada, tamanho, "\n");
        rodar(entrada);
        esperarLinha(esperado);

        snprintf(nome, sizeof nome, "MAX_ARGUMENTS = %d: %d argumentos com espacos no fim tambem funcionam", LIM_ARGUMENTOS, LIM_ARGUMENTOS);
        comecar(B, ROBUSTEZ, nome);
        montarArgumentos(LIM_ARGUMENTOS, entrada, esperado, tamanho);
        anexar(entrada, tamanho, "      \n");
        rodar(entrada);
        esperarLinha(esperado);

        snprintf(nome, sizeof nome, "MAX_ARGUMENTS = %d: comando com %d argumentos avisa sem estourar o vetor", LIM_ARGUMENTOS, LIM_ARGUMENTOS + 1);
        comecar(B, SEGURANCA, nome);
        montarArgumentos(LIM_ARGUMENTOS + 1, entrada, esperado, tamanho);
        anexar(entrada, tamanho, "\n");
        rodar(entrada);
        esperarAviso();
        if (procurar(saida, tamanho_saida, "p1 p2")) falha("o comando com argumentos demais foi executado (inteiro ou cortado)");

        free(entrada);
        free(esperado);
    }

    /* ---- TAMANHO_MAX_USUARIO: nome no arquivo e vetor da sessao (usuario_logado) ---- */
    {
        char *nome_max = nomeComTamanho(LIM_USUARIO);
        char *nome_acima = nomeComTamanho(LIM_USUARIO + 1);
        char *entrada = alocar((size_t)LIM_USUARIO * 2 + 400);
        size_t tamanho_entrada = (size_t)LIM_USUARIO * 2 + 400;

        snprintf(nome, sizeof nome, "TAMANHO_MAX_USUARIO = %d: usuario de %d caracteres registra, entra e aparece inteiro",
                 LIM_USUARIO, LIM_USUARIO);
        comecar(B, ESPECIFICACAO, nome);
        prepararUsuario(nome_max, SENHA);
        snprintf(entrada, tamanho_entrada, "login %s\n" SENHA "\nec MARCA_A\nquem-sou\nec MARCA_B\nlogout\nec MARCA_C\n", nome_max);
        rodar(entrada);
        esperarEntre("MARCA_A", "MARCA_B", nome_max,
                     "o quem-sou deveria mostrar o nome inteiro (foi cortado? confira o tamanho usado ao copiar o nome)");
        esperarEntre("MARCA_B", "MARCA_C", nome_max, "o logout deveria mostrar o nome inteiro");

        snprintf(nome, sizeof nome, "TAMANHO_MAX_USUARIO = %d: usuario de %d caracteres e recusado no registrar",
                 LIM_USUARIO, LIM_USUARIO + 1);
        comecar(B, ESPECIFICACAO, nome);
        snprintf(entrada, tamanho_entrada, "registrar %s\n" SENHA "\n" SENHA "\n", nome_acima);
        rodar(entrada);
        esperarAviso();
        esperarArquivoNaoContem(".usuarios.txt", nome_acima, "o usuario acima do limite foi gravado no .usuarios.txt");

        snprintf(nome, sizeof nome, "TAMANHO_MAX_USUARIO = %d: usuario de %d caracteres colocado a mao no .usuarios.txt "
                 "nao estoura a sessao", LIM_USUARIO, LIM_USUARIO + 1);
        comecar(B, SEGURANCA, nome);
        prepararUsuario(nome_max, SENHA);
        {
            /* Acrescenta um X no comeco do nome: a senha guardada continua valida para "X<nome>". */
            size_t tamanho;
            char *dados = lerArquivoInteiro(".usuarios.txt", &tamanho);

            if (dados) {
                char *adulterado = alocar(tamanho + 2);

                adulterado[0] = 'X';
                memcpy(adulterado + 1, dados, tamanho);
                escreverArquivo(".usuarios.txt", adulterado, tamanho + 1);
                free(adulterado);
            }

            free(dados);
        }
        snprintf(entrada, tamanho_entrada, "login X%s\n" SENHA "\nec MARCA_A\nquem-sou\nec MARCA_B\n", nome_max);
        rodar(entrada);
        esperarNaoEntre("MARCA_A", "MARCA_B", nome_max,
                        "um nome acima do limite entrou na sessao (o vetor da sessao tem TAMANHO_MAX_USUARIO + 1 posicoes)");

        free(nome_max);
        free(nome_acima);
        free(entrada);
    }

    /* ---- TAMANHO_MIN_SENHA e TAMANHO_MAX_SENHA ---- */
    {
        char *senha_min = senhaComTamanho(LIM_SENHA_MIN);
        char *senha_curta = senhaComTamanho(LIM_SENHA_MIN - 1);
        char *senha_max = senhaComTamanho(LIM_SENHA_MAX);
        char *senha_acima = senhaComTamanho(LIM_SENHA_MAX + 1);
        char *nome_max = nomeComTamanho(LIM_USUARIO);
        size_t tamanho_entrada = (size_t)(LIM_SENHA_MAX + LIM_USUARIO) * 3 + 400;
        char *entrada = alocar(tamanho_entrada);

        snprintf(nome, sizeof nome, "TAMANHO_MIN_SENHA = %d: senha de %d caracteres e aceita", LIM_SENHA_MIN, LIM_SENHA_MIN);
        comecar(B, ESPECIFICACAO, nome);
        snprintf(entrada, tamanho_entrada, "registrar " USUARIO "\n%s\n%s\n", senha_min, senha_min);
        rodar(entrada);
        esperarArquivoContem(".usuarios.txt", USUARIO);

        snprintf(nome, sizeof nome, "TAMANHO_MIN_SENHA = %d: senha de %d caracteres e recusada", LIM_SENHA_MIN, LIM_SENHA_MIN - 1);
        comecar(B, SEGURANCA, nome);
        snprintf(entrada, tamanho_entrada, "registrar " USUARIO "\n%s\n%s\n", senha_curta, senha_curta);
        rodar(entrada);
        esperarAviso();
        esperarArquivoNaoContem(".usuarios.txt", USUARIO, "a senha abaixo do minimo foi aceita");

        snprintf(nome, sizeof nome, "TAMANHO_MAX_SENHA = %d: senha de %d caracteres registra e faz login", LIM_SENHA_MAX, LIM_SENHA_MAX);
        comecar(B, ESPECIFICACAO, nome);
        prepararUsuario(USUARIO, senha_max);
        snprintf(entrada, tamanho_entrada, "login " USUARIO "\n%s\nec MARCA_A\nquem-sou\nec MARCA_B\n", senha_max);
        rodar(entrada);
        esperarEntre("MARCA_A", "MARCA_B", USUARIO, "a senha do tamanho maximo foi gravada, mas o login com ela nao funcionou");

        snprintf(nome, sizeof nome, "TAMANHO_MAX_SENHA = %d: senha de %d caracteres e recusada e o terminal segue normal",
                 LIM_SENHA_MAX, LIM_SENHA_MAX + 1);
        comecar(B, SEGURANCA, nome);
        snprintf(entrada, tamanho_entrada, "registrar " USUARIO "\n%s\nec DEPOIS\n", senha_acima);
        rodar(entrada);
        esperarAviso();
        esperarArquivoNaoContem(".usuarios.txt", USUARIO, "a senha acima do maximo foi aceita");
        /* A linha seguinte e um comando: nao pode ter sido engolida como confirmacao da senha. */
        esperarNaSaida("DEPOIS");

        snprintf(nome, sizeof nome, "TAMANHO_MAX_SENHA = %d: a senha cadastrada com 1 caractere a mais nao entra (nao corta em silencio)",
                 LIM_SENHA_MAX);
        comecar(B, SEGURANCA, nome);
        /* Se o login cortasse a senha digitada no tamanho maximo, "<senha>Z" entraria na conta. */
        prepararUsuario(USUARIO, senha_max);
        snprintf(entrada, tamanho_entrada, "login " USUARIO "\n%sZ\nec MARCA_A\nquem-sou\nec MARCA_B\n", senha_max);
        rodar(entrada);
        esperarNaoEntre("MARCA_A", "MARCA_B", USUARIO, "uma senha maior que a cadastrada entrou: o login cortou o que foi digitado");

        snprintf(nome, sizeof nome, "maior linha do .usuarios.txt (usuario de %d e senha de %d) faz login", LIM_USUARIO, LIM_SENHA_MAX);
        comecar(B, ESPECIFICACAO, nome);
        /* A linha e lida inteira num vetor so: usuario + espaco + senha transformada + '\n' + '\0'. */
        prepararUsuario(nome_max, senha_max);
        snprintf(entrada, tamanho_entrada, "login %s\n%s\nec MARCA_A\nquem-sou\nec MARCA_B\n", nome_max, senha_max);
        rodar(entrada);
        esperarEntre("MARCA_A", "MARCA_B", nome_max, "a linha mais longa possivel do arquivo nao foi lida inteira pelo login");

        free(senha_min);
        free(senha_curta);
        free(senha_max);
        free(senha_acima);
        free(nome_max);
        free(entrada);
    }

    /* ---- TAMANHO_MAX_NOME_ARQUIVO: nome do arquivo de destino (<nome>.cifrado / .decifrado) ---- */
    testarLimiteNome(B, "cesar", LIM_NOME_CESAR, "3");
    testarLimiteNome(B, "hill", LIM_NOME_HILL, "HILL");

    /* ---- TAMANHO_MAX_TEXTO do hill ---- */
    snprintf(nome, sizeof nome, "hill, TAMANHO_MAX_TEXTO = %d: arquivo de %d bytes (o maximo) cifra e decifra de volta (chave 3x3)",
             LIM_TEXTO_HILL, LIM_TEXTO_HILL);
    comecar(B, ESPECIFICACAO, nome);
    if (LIM_TEXTO_HILL > 16 * UM_MEGA) {
        pular("o limite lido do codigo passa de 16 MB; o teste criaria arquivos grandes demais");
    } else {
        /* Com chave 3x3, o cifrado pode ganhar ate 2 letras X de preenchimento: o decifrar precisa
           aceitar um arquivo um pouco maior que o limite, senao nao da para voltar. */
        criarArquivoRepetido("limite.txt", 'a', (size_t)LIM_TEXTO_HILL);
        rodar("hill cifrar -f limite.txt GYBNQKURP\nhill decifrar -f limite.txt.cifrado GYBNQKURP\n");

        size_t tamanho = 0;
        char *dados = lerArquivoInteiro("limite.txt.cifrado.decifrado", &tamanho);

        if (!existe("limite.txt.cifrado")) {
            falha("o arquivo do tamanho maximo nao foi cifrado");
        } else if (!dados) {
            falha("o arquivo cifrado (que ganhou letras de preenchimento) nao pode ser decifrado de volta");
        } else {
            size_t i = 0;

            while (i < (size_t)LIM_TEXTO_HILL && i < tamanho && dados[i] == 'a') i++;
            if (i < (size_t)LIM_TEXTO_HILL) falha("decifrar nao voltou ao original: diferenca a partir do byte %zu", i);
        }

        free(dados);
    }

    snprintf(nome, sizeof nome, "hill, TAMANHO_MAX_TEXTO = %d: arquivo de %d bytes avisa e nao gera .cifrado", LIM_TEXTO_HILL,
             LIM_TEXTO_HILL + 1);
    comecar(B, ROBUSTEZ, nome);
    if (LIM_TEXTO_HILL > 16 * UM_MEGA) {
        pular("o limite lido do codigo passa de 16 MB; o teste criaria arquivos grandes demais");
    } else {
        criarArquivoRepetido("acima.txt", 'a', (size_t)LIM_TEXTO_HILL + 1);
        rodar("hill cifrar -f acima.txt HILL\n");
        esperarAviso();
        esperarSemArquivo("acima.txt.cifrado");
    }
}

/* ------------------------------------------------------------------------------------------ */
/* Bateria de mensagens: todo erro avisa pelo stderr, termina com Enter e diz quem reclamou   */
/* ------------------------------------------------------------------------------------------ */

/* Comandos que falham antes de pedir qualquer coisa ao usuario. */
static const char *COMANDOS_COM_ERRO[] = {
    "comandoquenaoexiste", "ec \"aspa aberta", "ajuda a b c", "ajuda comandoquenaoexiste", "ec",
    "criar", "criar so_nome", "criar a/b.txt texto", "cat", "cat naoexiste.txt",
    "cesar", "cesar cifrar -t abc 26", "cesar cifrar -t abc x", "cesar trocar -t abc 3", "cesar cifrar -x abc 3",
    "cesar cifrar -f naoexiste.txt 3", "hill", "hill cifrar -t abc HIL", "hill cifrar -t abc AAAA",
    "hill trocar -t abc HILL", "hill cifrar -f naoexiste.txt HILL", "hill cifrar -t abc -k naoexiste.txt",
    "registrar", "registrar a b", "registrar \"ana maria\"", "login", "logout", "logout agora", "quem-sou agora"};

#define TOTAL_COMANDOS_COM_ERRO ((int)(sizeof COMANDOS_COM_ERRO / sizeof COMANDOS_COM_ERRO[0]))

static void testarMensagens(void) {
    const char *B = "mensagens";
    int tem_erro[TOTAL_COMANDOS_COM_ERRO];
    int termina_com_enter[TOTAL_COMANDOS_COM_ERRO];
    int identifica[TOTAL_COMANDOS_COM_ERRO];
    char inicio_erro[TOTAL_COMANDOS_COM_ERRO][80];

    comecar(B, BOA_PRATICA, "mensagens de erro vao pelo stderr (a saida normal fica limpa)");
    for (int i = 0; i < TOTAL_COMANDOS_COM_ERRO; i++) {
        char entrada[200], palavra[40], esperado[50], a[160];

        snprintf(entrada, sizeof entrada, "%s\n", COMANDOS_COM_ERRO[i]);
        rodar(entrada);

        sscanf(COMANDOS_COM_ERRO[i], "%39s", palavra);
        snprintf(esperado, sizeof esperado, "%s:", palavra);
        primeiraLinha(erros, tamanho_erros, inicio_erro[i], sizeof inicio_erro[i]);

        tem_erro[i] = temTextoAlemDaMarca(erros, tamanho_erros);
        termina_com_enter[i] = tamanho_erros > 0 && erros[tamanho_erros - 1] == '\n';
        identifica[i] = strncmp(inicio_erro[i], esperado, strlen(esperado)) == 0 || strncmp(inicio_erro[i], "terminal:", 9) == 0;

        if (!tem_erro[i]) {
            falha("'%s': nenhuma mensagem no stderr", COMANDOS_COM_ERRO[i]);
        } else if (temTextoAlemDaMarca(saida, tamanho_saida)) {
            falha("'%s': alem do stderr, apareceu texto na saida normal (\"%s\")", COMANDOS_COM_ERRO[i],
                  resumir(saida, tamanho_saida, a, sizeof a));
        }
    }

    comecar(B, BOA_PRATICA, "mensagens de erro terminam com Enter (\\n)");
    for (int i = 0; i < TOTAL_COMANDOS_COM_ERRO; i++) {
        if (tem_erro[i] && !termina_com_enter[i]) {
            falha("'%s': a mensagem nao termina com \\n; a proxima saida fica grudada nela", COMANDOS_COM_ERRO[i]);
        }
    }

    comecar(B, BOA_PRATICA, "mensagens de erro dizem quem reclamou (\"comando: ...\")");
    for (int i = 0; i < TOTAL_COMANDOS_COM_ERRO; i++) {
        char palavra[40];

        sscanf(COMANDOS_COM_ERRO[i], "%39s", palavra);

        if (tem_erro[i] && !identifica[i]) {
            falha("'%s': a mensagem deveria comecar com \"%s:\" ou \"terminal:\", mas comecou com \"%s\"",
                  COMANDOS_COM_ERRO[i], palavra, inicio_erro[i]);
        }
    }
}

/* ------------------------------------------------------------------------------------------ */
/* Bateria de recursos: arquivos esquecidos abertos                                            */
/* ------------------------------------------------------------------------------------------ */

#define LIMITE_ARQUIVOS_TESTE 16 /* arquivos abertos ao mesmo tempo durante estes testes */
#define REPETICOES_RECURSOS 40   /* mais que o limite: um fclose esquecido por vez ja estoura */

/* Repete um comando que da erro depois de abrir um arquivo e, no fim, tenta ler um arquivo normal.
   Se algum caminho de erro esquece o fclose, os arquivos abertos se acumulam ate o limite e o
   ultimo cat falha com "Too many open files". */
static void repetirEDepoisLer(const char *comando, const char *descricao, const char *explicacao) {
    size_t tamanho = (strlen(comando) + 2) * REPETICOES_RECURSOS + 64;
    char *entrada = alocar(tamanho);

    entrada[0] = '\0';

    for (int i = 0; i < REPETICOES_RECURSOS; i++) {
        anexar(entrada, tamanho, comando);
        anexar(entrada, tamanho, "\n");
    }

    anexar(entrada, tamanho, "cat controle.txt\n");
    criarArquivoDeTeste("controle.txt", "CONTEUDO_DE_CONTROLE\n");

    limite_arquivos = LIMITE_ARQUIVOS_TESTE;
    rodar(entrada);
    limite_arquivos = 0;

    if (!procurar(saida, tamanho_saida, "CONTEUDO_DE_CONTROLE")) {
        falha("depois de %s repetido %d vezes, o terminal nao conseguiu abrir mais nenhum arquivo: %s",
              descricao, REPETICOES_RECURSOS, explicacao);
    }

    free(entrada);
}

static void testarRecursos(void) {
    const char *B = "recursos";
    const char *so_linux = "so no Linux: o limite de arquivos abertos (ulimit) nao existe no Windows";

    comecar(B, ROBUSTEZ, "cat com erro de leitura repetido nao deixa arquivos abertos");
    if (!usar_limite_arquivos) {
        pular(so_linux);
    } else {
        criarPasta("pasta");
        repetirEDepoisLer("cat pasta", "'cat pasta'", "algum return depois do fopen esquece o fclose");
    }

    comecar(B, ROBUSTEZ, "cesar com destino impossivel repetido nao deixa arquivos abertos");
    if (!usar_limite_arquivos) {
        pular(so_linux);
    } else {
        criarArquivoDeTeste("m.txt", "abc\n");
        criarPasta("m.txt.cifrado");
        repetirEDepoisLer("cesar cifrar -f m.txt 3", "'cesar cifrar -f m.txt 3' (com uma pasta chamada m.txt.cifrado)",
                          "o arquivo de origem fica aberto quando o destino nao pode ser criado");
    }

    comecar(B, ROBUSTEZ, "cesar com erro de leitura repetido nao deixa arquivos abertos");
    if (!usar_limite_arquivos) {
        pular(so_linux);
    } else {
        criarPasta("pasta");
        repetirEDepoisLer("cesar cifrar -f pasta 3", "'cesar cifrar -f pasta 3'",
                          "os arquivos ficam abertos quando a leitura falha (return antes do fclose)");
    }

    comecar(B, ROBUSTEZ, "hill com destino impossivel repetido nao deixa arquivos abertos");
    if (!usar_limite_arquivos) {
        pular(so_linux);
    } else {
        criarArquivoDeTeste("m.txt", "abcd\n");
        criarPasta("m.txt.cifrado");
        repetirEDepoisLer("hill cifrar -f m.txt HILL", "'hill cifrar -f m.txt HILL' (com uma pasta chamada m.txt.cifrado)",
                          "algum arquivo fica aberto quando o destino nao pode ser criado");
    }

    comecar(B, ROBUSTEZ, "hill com erro de leitura repetido (texto e chave) nao deixa arquivos abertos");
    if (!usar_limite_arquivos) {
        pular(so_linux);
    } else {
        criarPasta("pasta");
        repetirEDepoisLer("hill cifrar -f pasta HILL", "'hill cifrar -f pasta HILL'", "o arquivo fica aberto quando a leitura falha");
        repetirEDepoisLer("hill cifrar -t abcd -k pasta", "'hill cifrar -t abcd -k pasta'",
                          "o arquivo da chave fica aberto quando a leitura falha");
    }

    comecar(B, ROBUSTEZ, "criar sobre uma pasta repetido nao deixa arquivos abertos");
    if (!usar_limite_arquivos) {
        pular(so_linux);
    } else {
        criarPasta("pasta");
        repetirEDepoisLer("criar pasta texto", "'criar pasta texto'", "algum arquivo fica aberto quando a criacao falha");
    }

    comecar(B, ROBUSTEZ, "registrar e login com erro repetidos nao deixam arquivos abertos");
    if (!usar_limite_arquivos) {
        pular(so_linux);
    } else {
        prepararUsuario(USUARIO, SENHA);
        repetirEDepoisLer("login " USUARIO "\nErrada999", "'login' com senha errada", "o .usuarios.txt fica aberto");
        repetirEDepoisLer("registrar " USUARIO, "'registrar' de um usuario que ja existe", "o .usuarios.txt fica aberto");
    }
}

/* ------------------------------------------------------------------------------------------ */
/* Bateria de jornadas: varios comandos seguidos, como uma pessoa usaria o terminal            */
/* ------------------------------------------------------------------------------------------ */

static void testarJornadas(void) {
    const char *B = "jornadas";

    comecar(B, ESPECIFICACAO, "arquivo secreto: registrar, login, criar, cesar ida e volta, logout");
    rodar("registrar ana\nSegredo123\nSegredo123\n"
          "login ana\nSegredo123\n"
          "ec MARCA_1\nquem-sou\nec MARCA_2\n"
          "criar segredo.txt \"Encontro as 10h no portao\"\n"
          "cesar cifrar -f segredo.txt 7\n"
          "ec MARCA_3\ncat segredo.txt.cifrado\nec MARCA_4\n"
          "cesar decifrar -f segredo.txt.cifrado 7\n"
          "ec MARCA_5\ncat segredo.txt.cifrado.decifrado\nec MARCA_6\n"
          "logout\n"
          "ec MARCA_7\nquem-sou\nec MARCA_8\n");
    esperarEntre("MARCA_1", "MARCA_2", "ana", "depois do login, o quem-sou deveria mostrar 'ana'");
    esperarEntre("MARCA_3", "MARCA_4", "Lujvuayv hz 10o uv wvyahv", "o arquivo cifrado com deslocamento 7 deveria ser 'Lujvuayv hz 10o uv wvyahv'");
    esperarNaoEntre("MARCA_3", "MARCA_4", "Encontro", "o arquivo cifrado ainda mostra o texto original");
    esperarEntre("MARCA_5", "MARCA_6", "Encontro as 10h no portao", "decifrar o arquivo cifrado deveria voltar ao texto original");
    esperarNaoEntre("MARCA_7", "MARCA_8", "ana", "depois do logout, o quem-sou ainda mostra 'ana'");
    esperarArquivoNaoContem(".usuarios.txt", "Segredo123", "a senha ficou em texto puro no .usuarios.txt");

    comecar(B, ESPECIFICACAO, "hill por arquivo com a chave em arquivo: ida e volta");
    rodar("criar chave.txt GYBNQKURP\n"
          "criar plano.txt \"Atacar ao amanhecer, pela ponte norte.\"\n"
          "hill cifrar -f plano.txt -k chave.txt\n"
          "hill decifrar -f plano.txt.cifrado -k chave.txt\n"
          "ec MARCA_1\ncat plano.txt.cifrado\nec MARCA_2\n"
          "ec MARCA_3\ncat plano.txt.cifrado.decifrado\nec MARCA_4\n");
    esperarNaoEntre("MARCA_1", "MARCA_2", "Atacar", "o arquivo cifrado ainda mostra o texto original");
    esperarEntre("MARCA_3", "MARCA_4", "Atacar ao amanhecer, pela ponte norte.", "decifrar deveria voltar ao texto original");

    comecar(B, ESPECIFICACAO, "dois usuarios revezando a sessao");
    rodar("registrar ana\nSenhaAna1\nSenhaAna1\n"
          "registrar bia\nSenhaBia1\nSenhaBia1\n"
          "login ana\nSenhaBia1\n"
          "ec MARCA_1\nquem-sou\nec MARCA_2\n"
          "login ana\nSenhaAna1\n"
          "login bia\nSenhaBia1\n"
          "ec MARCA_3\nquem-sou\nec MARCA_4\n"
          "logout\n"
          "login bia\nSenhaBia1\n"
          "ec MARCA_5\nquem-sou\nec MARCA_6\n"
          "logout\n"
          "ec MARCA_7\nquem-sou\nec MARCA_8\n");
    esperarNaoEntre("MARCA_1", "MARCA_2", "ana", "a senha da bia abriu a conta da ana");
    esperarEntre("MARCA_3", "MARCA_4", "ana", "depois do login certo, a sessao deveria ser da ana");
    esperarNaoEntre("MARCA_3", "MARCA_4", "bia", "o segundo login trocou de usuario sem logout");
    esperarEntre("MARCA_5", "MARCA_6", "bia", "depois do logout da ana, a bia deveria conseguir entrar");
    esperarNaoEntre("MARCA_5", "MARCA_6", "ana", "a sessao da ana continuou depois do logout");
    esperarNaoEntre("MARCA_7", "MARCA_8", "bia", "depois do ultimo logout, o quem-sou ainda mostra a bia");

    comecar(B, ESPECIFICACAO, "o cadastro continua entre execucoes; a sessao nao");
    executar("registrar ana\nSenhaAna1\nSenhaAna1\nlogin ana\nSenhaAna1\nsair\n");
    rodar("ec MARCA_1\nquem-sou\nec MARCA_2\nlogin ana\nSenhaAna1\nec MARCA_3\nquem-sou\nec MARCA_4\n");
    esperarNaoEntre("MARCA_1", "MARCA_2", "ana", "o terminal novo ja comecou com a sessao da execucao anterior");
    esperarEntre("MARCA_3", "MARCA_4", "ana", "o cadastro feito na execucao anterior deveria continuar valendo");

    comecar(B, ROBUSTEZ, "erros no meio do caminho nao atrapalham os comandos seguintes");
    {
        size_t capacidade = (size_t)LIM_LINHA * 2 + (size_t)LIM_ARGUMENTOS * 8 + 2000;
        char *entrada = alocar(capacidade);
        char *longa = textoRepetido('z', (size_t)LIM_LINHA + 10);
        char *argumentos = alocar((size_t)LIM_ARGUMENTOS * 8 + 64);
        char *esperado = alocar((size_t)LIM_ARGUMENTOS * 8 + 64);
        size_t usado = 0;

        montarArgumentos(LIM_ARGUMENTOS + 5, argumentos, esperado, (size_t)LIM_ARGUMENTOS * 8 + 64);

        anexarBruto(entrada, &usado, "comandoquenaoexiste\n", 20);
        anexarBruto(entrada, &usado, "ec \"aspa aberta\n", 16);
        anexarBruto(entrada, &usado, "ec ", 3);
        anexarBruto(entrada, &usado, longa, strlen(longa));
        anexarBruto(entrada, &usado, "\n", 1);
        anexarBruto(entrada, &usado, argumentos, strlen(argumentos));
        anexarBruto(entrada, &usado, "\n", 1);
        anexarBruto(entrada, &usado, "\0lixo\n", 6);
        anexarBruto(entrada, &usado, "cesar cifrar -t abc 99\n", 23);
        anexarBruto(entrada, &usado, "hill cifrar -t abc AAAA\n", 24);
        anexarBruto(entrada, &usado, "cat naoexiste.txt\n", 18);
        anexarBruto(entrada, &usado, "logout\n", 7);
        anexarBruto(entrada, &usado, "criar ok.txt funcionou\n", 23);
        anexarBruto(entrada, &usado, "cat ok.txt\n", 11);
        anexarBruto(entrada, &usado, "cesar cifrar -t abc 1\n", 22);
        anexarBruto(entrada, &usado, "ec ultimo comando\n", 18);

        executarBruto(entrada, usado, 1);
        verificarSaude(1);
        esperarLinha("funcionou");
        esperarLinha("bcd");
        esperarLinha("ultimo comando");
        if (procurar(saida, tamanho_saida, "zzzzzzzzzzzzzzzzzzzz")) falha("a linha acima do limite rodou (inteira ou em parte)");
        if (procurar(saida, tamanho_saida, "p1 p2")) falha("o comando com argumentos demais rodou");

        free(entrada);
        free(longa);
        free(argumentos);
        free(esperado);
    }

    comecar(B, ESPECIFICACAO, "cesar e hill encadeados voltam ao original");
    rodar("criar m.txt \"Projeto Integrador final\"\n"
          "cesar cifrar -f m.txt 5\n"
          "hill cifrar -f m.txt.cifrado HILL\n"
          "hill decifrar -f m.txt.cifrado.cifrado HILL\n"
          "cesar decifrar -f m.txt.cifrado.cifrado.decifrado 5\n"
          "ec MARCA_1\ncat m.txt.cifrado.cifrado.decifrado.decifrado\nec MARCA_2\n");
    esperarEntre("MARCA_1", "MARCA_2", "Projeto Integrador final", "cifrar com cesar e hill e decifrar na ordem inversa deveria voltar ao original");
}

/* ------------------------------------------------------------------------------------------ */
/* Preparacao: compilar o terminal                                                            */
/* ------------------------------------------------------------------------------------------ */

/* Roda um comando do sistema cujo resultado e conferido depois pelos arquivos que ele gera. */
static void rodarNoSistema(const char *comando) {
    if (system(comando) != 0) {
        /* nada a fazer aqui: quem chamou confere se o arquivo esperado apareceu */
    }
}

static void listarFontes(const char *pasta, char *lista, size_t tamanho) {
    DIR *diretorio = opendir(pasta);

    if (!diretorio) return;

    struct dirent *item;

    while ((item = readdir(diretorio)) != NULL) {
        size_t n = strlen(item->d_name);

        if (n > 2 && strcmp(item->d_name + n - 2, ".c") == 0) {
            size_t usado = strlen(lista);
            snprintf(lista + usado, tamanho - usado, " %s" SEP "%s", pasta, item->d_name);
        }
    }

    closedir(diretorio);
}

/* Primeira linha de um arquivo, ou 'padrao' se nao der para ler. */
static void lerPrimeiraLinha(const char *nome, char *destino, size_t tamanho, const char *padrao) {
    size_t total;
    char *dados = lerArquivoInteiro(nome, &total);

    if (!dados || total == 0) {
        snprintf(destino, tamanho, "%s", padrao);
    } else {
        primeiraLinha(dados, total, destino, tamanho);
    }

    free(dados);
}

int main(void) {
    DIR *pasta_src = opendir("src");

    if (!pasta_src) {
        fprintf(stderr, "testes: rode a partir da pasta principal do projeto (a que tem a pasta src)\n");
        return 2;
    }

    closedir(pasta_src);

    /* Tamanhos maximos usados pelo terminal, lidos dos #define do codigo */
    LIM_LINHA = lerLimite("MAX_SIZE", "src" SEP "main.c", LIM_LINHA);
    LIM_ARGUMENTOS = lerLimite("MAX_ARGUMENTS", "src" SEP "main.c", LIM_ARGUMENTOS);
    LIM_USUARIO = lerLimite("TAMANHO_MAX_USUARIO", "include" SEP "controle_de_sessao.h", LIM_USUARIO);
    LIM_SENHA_MIN = lerLimite("TAMANHO_MIN_SENHA", "include" SEP "controle_de_sessao.h", LIM_SENHA_MIN);
    LIM_SENHA_MAX = lerLimite("TAMANHO_MAX_SENHA", "include" SEP "controle_de_sessao.h", LIM_SENHA_MAX);
    LIM_NOME_CESAR = lerLimite("TAMANHO_MAX_NOME_ARQUIVO", "src" SEP "comandos" SEP "comando_cesar.c", LIM_NOME_CESAR);
    LIM_NOME_HILL = lerLimite("TAMANHO_MAX_NOME_ARQUIVO", "src" SEP "comandos" SEP "comando_hill.c", LIM_NOME_HILL);
    LIM_TEXTO_HILL = lerLimite("TAMANHO_MAX_TEXTO", "src" SEP "comandos" SEP "comando_hill.c", LIM_TEXTO_HILL);

    criarPasta("tests");
    criarPasta(PASTA_AREA);
    criarPasta(PASTA_RESULTADOS);
    criarArquivoDeTeste(PASTA_AREA SEP ARQ_PROTECAO, "pasta de trabalho dos testes; pode ser apagada\n");

    /* Arquivo de resultado: tests/resultados/resultado_AAAA-MM-DD_HH-MM-SS.txt */
    time_t agora = time(NULL);
    struct tm *quando = localtime(&agora);
    char data[32], data_arquivo[32], caminho_resultado[256];

    strftime(data, sizeof data, "%d/%m/%Y %H:%M:%S", quando);
    strftime(data_arquivo, sizeof data_arquivo, "%Y-%m-%d_%H-%M-%S", quando);
    snprintf(caminho_resultado, sizeof caminho_resultado, PASTA_RESULTADOS SEP "resultado_%s.txt", data_arquivo);

    resultado = fopen(caminho_resultado, "w");

    if (!resultado) {
        fprintf(stderr, "testes: nao foi possivel criar %s\n", caminho_resultado);
        return 2;
    }

    /* Informacoes do ambiente */
    char commit[128], compilador[256];

    rodarNoSistema("git rev-parse --short HEAD > " PASTA_AREA SEP "_git.txt 2> " NULO);
    lerPrimeiraLinha(PASTA_AREA SEP "_git.txt", commit, sizeof commit, "desconhecido (sem git)");
    rodarNoSistema("gcc --version > " PASTA_AREA SEP "_gcc.txt 2> " NULO);
    lerPrimeiraLinha(PASTA_AREA SEP "_gcc.txt", compilador, sizeof compilador, "gcc nao encontrado");

    /* Compila o terminal com todos os .c de src/ e src/comandos/ */
    static char fontes[16384] = "";

    listarFontes("src", fontes, sizeof fontes);
    listarFontes("src" SEP "comandos", fontes, sizeof fontes);

    static char comando[17000];

    remove(PASTA_AREA SEP NOME_TERMINAL);
    snprintf(comando, sizeof comando, "gcc -Wall -Wextra -o %s%s%s >%s 2>&1", PASTA_AREA SEP, NOME_TERMINAL, fontes,
             PASTA_AREA SEP "_compilacao.txt");
    rodarNoSistema(comando);

    int compilou = existe(PASTA_AREA SEP NOME_TERMINAL);

#ifndef _WIN32
    usar_timeout = system("timeout 1 true > /dev/null 2>&1") == 0;
    usar_limite_arquivos = system("ulimit -n 16 > /dev/null 2>&1") == 0;

    if (compilou) {
        remove(PASTA_AREA SEP "terminal_asan");
        snprintf(comando, sizeof comando, "gcc -g -fsanitize=address,undefined -w -o %sterminal_asan%s >%s 2>&1",
                 PASTA_AREA SEP, fontes, PASTA_AREA SEP "_compilacao_asan.txt");
        rodarNoSistema(comando);
        usar_asan = existe(PASTA_AREA SEP "terminal_asan");
    }
#endif

    if (mudarDePasta(PASTA_AREA) != 0) {
        fprintf(stderr, "testes: nao foi possivel entrar em %s\n", PASTA_AREA);
        return 2;
    }

    /* Confere se a versao com AddressSanitizer roda neste computador */
    if (usar_asan) {
        executar("");
        if (!procurar(saida, tamanho_saida, MARCA_FIM)) usar_asan = 0;
    }

    escrever("==========================================================================\n");
    escrever(" Testes do terminal\n");
    escrever(" Data:             %s\n", data);
#ifdef _WIN32
    escrever(" Sistema:          Windows\n");
#else
    escrever(" Sistema:          Linux/Unix\n");
#endif
    escrever(" Compilador:       %s\n", compilador);
    escrever(" Commit testado:   %s\n", commit);
#ifdef _WIN32
    escrever(" Erros de memoria: NAO verificados (so no Linux)\n");
#else
    escrever(" Erros de memoria: %s\n", usar_asan ? "verificados (AddressSanitizer)"
                                     : compilou ? "NAO verificados (o gcc nao gerou a versao com AddressSanitizer)"
                                                : "NAO verificados (o terminal nao compilou)");
#endif
    escrever(" Travamentos:      %s\n", usar_timeout ? "verificados (limite de 10 s por execucao)" : "NAO verificados");
    escrever(" Arquivos abertos: %s\n", usar_limite_arquivos ? "verificados (ulimit -n 16 na bateria de recursos)"
                                                                 : "NAO verificados (so no Linux)");
    escrever("\n Limites lidos do codigo (a bateria de limites testa cada um):\n");
    for (int i = 0; i < total_tabela_limites; i++) escrever("   %s\n", tabela_limites[i]);
    escrever("==========================================================================\n");

    /* Bateria de compilacao */
    size_t tamanho_log;
    char *log = lerArquivoInteiro("_compilacao.txt", &tamanho_log);

    comecar("compilacao", ESPECIFICACAO, "o terminal compila sem erros");
    if (!compilou) {
        falha("a compilacao falhou; as mensagens do gcc estao logo abaixo");
        terminarTeste();
        if (log) escrever("\n%s\n", log);
    }

    comecar("compilacao", BOA_PRATICA, "compila sem avisos com -Wall -Wextra");
    if (log) {
        int avisos = contarOcorrencias(log, tamanho_log, "warning:");

        if (avisos > 0) {
            falha("%d aviso(s) do gcc:", avisos);

            const char *linha = log;

            while ((linha = procurar(linha, tamanho_log - (size_t)(linha - log), "warning:")) != NULL) {
                const char *inicio = linha;

                while (inicio > log && inicio[-1] != '\n') inicio--;

                char texto[300];
                primeiraLinha(inicio, tamanho_log - (size_t)(inicio - log), texto, sizeof texto);
                falha("    %s", texto);
                linha += 8;
            }
        }
    }

    free(log);

    if (compilou) {
        testarEntrada();
        testarAjuda();
        testarSair();
        testarEc();
        testarCriar();
        testarCat();
        testarCesar();
        testarHill();
        testarRegistrar();
        testarLogin();
        testarSessao();
        testarLimites();
        testarMensagens();
        testarRecursos();
        testarJornadas();
    }

    terminarTeste();
    limparArea();

    /* Resumo */
    escrever("\n==========================================================================\n");
    escrever(" RESUMO\n\n");
    escrever("   %-14s %7s %7s\n", "Bateria", "Testes", "Falhas");

    for (int b = 0; b < total_baterias; b++) {
        escrever("   %-14s %7d %7d\n", nomes_baterias[b], testes_por_bateria[b], falhas_por_bateria[b]);
    }

    escrever("\n   %-14s %7s %7s\n", "Categoria", "Testes", "Falhas");

    for (int c = 0; c < 4; c++) {
        escrever("   %-14s %7d %7d\n", NOMES_CATEGORIAS[c], testes_por_categoria[c], falhas_por_categoria[c]);
    }

    escrever("\n   %-14s %7d %7d\n", "TOTAL", total_testes, total_falhas);

    if (total_pulados > 0) {
        escrever("   %d teste(s) pulado(s): o sistema nao permite o que eles precisam (veja \"pulado\" acima)\n", total_pulados);
    }

    if (total_lista_falhas > 0) {
        escrever("\n Testes que falharam:\n");
        for (int i = 0; i < total_lista_falhas; i++) escrever("   - %s\n", lista_falhas[i]);
    }

    escrever("==========================================================================\n");
    fclose(resultado);
    resultado = NULL;

    printf("\nResultado gravado em %s\n", caminho_resultado);

    free(saida);
    free(erros);

    return total_falhas > 0 ? 1 : 0;
}
