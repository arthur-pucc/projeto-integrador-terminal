#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../include/controle_de_sessao.h"

int ajuda(int contagem_argumentos, char *vetor_argumentos[]) {
    if (contagem_argumentos == 1) {
        printf("Todos os comandos:\n");
        printf("ajuda           - Lista os comandos.\n");
        printf("sair            - Encerra o terminal\n");
        printf("ec              - Repete um texto.\n");
        printf("criar           - Cria um arquivo.\n");
        printf("cat             - Mostra o conteudo.\n");
        printf("cesar cifrar    - Cifrar texto.\n");
        printf("cesar decifrar  - Decifrar texto.\n");
        printf("hill cifrar     - Cifrar texto com a Cifra de Hill.\n");
        printf("hill decifrar   - Decifrar texto com a Cifra de Hill.\n");
        printf("registrar       - Cria uma conta de usuario.\n");
        printf("login           - Inicia uma sessao.\n");
        printf("logout          - Encerra a sessao atual.\n");
        printf("quem-sou        - Informa o usuario da sessao.\n");
        printf("\nUse ajuda <comando> para ver a sintaxe e um exemplo.\n");
        printf("Exemplo: ajuda cesar\n");

        return EXIT_SUCCESS;
    }

    char *comando = vetor_argumentos[1];

    if (contagem_argumentos > 2
        && !(strcmp(comando, "cesar") == 0 && contagem_argumentos == 3)
        && !(strcmp(comando, "hill") == 0 && contagem_argumentos == 3)
    ) {
        fprintf(stderr, "ajuda: informe apenas um comando\n");
        fprintf(stderr, "Uso: ajuda <comando>\n");
        return EXIT_FAILURE;
    }

    if (strcmp(comando, "ajuda") == 0) {
        printf("Lista todos os comandos.\n");
        printf("Sintaxe: ajuda [comando]\n");
        printf("Exemplo: ajuda cat\n");

    } else if (strcmp(comando, "sair") == 0) {
        printf("Encerra o terminal.\n");
        printf("Sintaxe: sair\n");
        printf("Exemplo: sair\n");

    } else if (strcmp(comando, "ec") == 0) {
        printf("Repete o(s) texto(s) imputado(s).\n");
        printf("Sintaxe: ec <texto> [..texto]\n");
        printf("Exemplo: ec \"ola mundo\"\n");

    } else if (strcmp(comando, "criar") == 0) {
        printf("Cria um arquivo com o texto informado.\n");
        printf("Sintaxe: criar <arquivo> <texto>\n");
        printf("    ** Se o arquivo existir, seu conteudo sera substituido.\n");
        printf("    ** O nome deve ser informado sem barra.\n");
        printf("Exemplo: criar msg.txt \"ola mundo\"\n");

    } else if (strcmp(comando, "cat") == 0) {
        printf("Concatena o conteudo dos arquivos indicados e demonstra o resultado final na tela.\n");
        printf("Sintaxe: cat <arquivo> [..arquivo]\n");
        printf("Exemplo: cat msg.txt\n");

    } else if (strcmp(comando, "cesar") == 0) {
        printf("Cifra ou decifra textos e arquivos com a Cifra de Cesar.\n");
        printf("Sintaxe:\n");
        printf("    cesar cifrar -t <texto> <deslocamento>\n");
        printf("    cesar cifrar -f <arquivo> <deslocamento>\n");
        printf("    cesar decifrar -t <texto> <deslocamento>\n");
        printf("    cesar decifrar -f <arquivo> <deslocamento>\n\n");
        printf("-t: recebe texto e informa resultado.\n");
        printf("-f: recebe nome de arquivo e guarda seu resultado dentro do arquivo.\n");
        printf("Deslocamento: numero inteiro de 0 a 25, o qual representa quantas LETRAS deve avancar/recuar.\n");
        printf("    ** Maiusculos e minusculos sao preservados\n");
        printf("    ** Espacos, numeros e pontuacao nao passam pela cifra.\n");
        printf("Exemplos:\n");
        printf("    cesar cifrar -t ABC 3         -> DEF\n");
        printf("    cesar decifrar -t DEF 3       -> ABC\n");
        printf("    cesar cifrar -f msg.txt 3     -> msg.txt.cifrado\n");
        printf("    cesar decifrar -f msg.txt 3   -> msg.txt.decifrado\n");
    
    } else if (strcmp(comando, "hill") == 0) {
        printf("Cifra ou decifra textos e arquivos com a Cifra de Hill.\n");
        printf("Sintaxe:\n");
        printf("    hill cifrar -t <texto> <chave>\n");
        printf("    hill cifrar -f <arquivo> <chave>\n");
        printf("    hill decifrar -t <texto> <chave>\n");
        printf("    hill decifrar -f <arquivo> <chave>\n");
        printf("    ** Em todas, <chave> pode ser trocada por -k <arquivo_chave>\n\n");
        printf("-t: recebe texto e informa resultado.\n");
        printf("-f: recebe nome de arquivo e guarda o resultado em <arquivo>.cifrado ou <arquivo>.decifrado.\n");
        printf("-k: le a chave da primeira linha de um arquivo.\n");
        printf("Chave: 4 letras (matriz 2x2) ou 9 letras (matriz 3x3), lidas linha por linha, com A=0, B=1, ..., Z=25.\n");
        printf("    ** O determinante da matriz precisa ter inverso modulo 26 (impar e diferente de 13).\n");
        printf("    ** Maiusculos e minusculos sao preservados.\n");
        printf("    ** Espacos, numeros e pontuacao nao passam pela cifra.\n");
        printf("    ** Se faltarem letras para fechar o ultimo bloco, o texto e completado com X.\n");
        printf("Exemplos:\n");
        printf("    hill cifrar -t \"short example\" HILL     -> apadj tftwlfj\n");
        printf("    hill decifrar -t \"apadj tftwlfj\" HILL   -> short example\n");
        printf("    hill cifrar -t ACT GYBNQKURP              -> POH\n");
        printf("    hill cifrar -f msg.txt -k chave.txt       -> msg.txt.cifrado\n");

    } else if (strcmp(comando, "registrar") == 0) {
        printf("Cria uma conta de usuario. A senha e pedida duas vezes.\n");
        printf("Sintaxe: registrar <usuario>\n");
        printf("    ** Usuario: de 1 a %d caracteres, apenas letras sem acento, numeros, '_' e '-'.\n", TAMANHO_MAX_USUARIO);
        printf("    ** Senha: de %d a %d caracteres.\n", TAMANHO_MIN_SENHA, TAMANHO_MAX_SENHA);
        printf("    ** A senha nao e gravada em texto puro: passa pela Cifra de Hill antes de ser salva.\n");
        printf("Exemplo: registrar ana\n");

    } else if (strcmp(comando, "login") == 0) {
        printf("Inicia uma sessao. Pede a senha e compara com a cadastrada.\n");
        printf("Sintaxe: login <usuario>\n");
        printf("    ** So pode haver uma sessao por vez: use logout antes de entrar com outro usuario.\n");
        printf("Exemplo: login ana\n");

    } else if (strcmp(comando, "logout") == 0) {
        printf("Encerra a sessao atual.\n");
        printf("Sintaxe: logout\n");
        printf("Exemplo: logout\n");

    } else if (strcmp(comando, "quem-sou") == 0) {
        printf("Informa o usuario da sessao atual.\n");
        printf("Sintaxe: quem-sou\n");
        printf("Exemplo: quem-sou\n");

    } else {
        fprintf(stderr, "ajuda: %s: comando desconhecido\n", comando);
        fprintf(stderr, "Digite 'ajuda' para ver todos os comandos disponiveis\n");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
