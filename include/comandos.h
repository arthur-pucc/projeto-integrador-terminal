#ifndef COMANDOS_CLI_H

#define COMANDOS_CLI_H

int ajuda(int contagem_argumentos, char *vetor_argumentos[]);
void sair();
int ec(int contagem_argumentos, char *vetor_argumentos[]);
int criar(int contagem_argumentos, char *vetor_argumentos[]);
int cat(int contagem_argumentos, char *vetor_argumentos[]);
int cesar(int contagem_argumentos, char *vetor_argumentos[]);
int hill(int contagem_argumentos, char *vetor_argumentos[]);
int registrar(int contagem_argumentos, char *vetor_argumentos[]);
int login(int contagem_argumentos, char *vetor_argumentos[], char *usuario_logado);
int logout(int contagem_argumentos, char *usuario_logado);
int quemSou(int contagem_argumentos, char *usuario_logado);

#endif
