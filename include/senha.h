#ifndef SENHA_H
#define SENHA_H

#define TAMANHO_MIN_SENHA 8
#define TAMANHO_MAX_SENHA 32
#define TAMANHO_SENHA_TRANSFORMADA (2 * TAMANHO_MAX_SENHA + 3)

int transformarSenha(const char *senha, char *senha_transformada, int tamanho_senha_transformada);

#endif
