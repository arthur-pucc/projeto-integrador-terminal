#ifndef SENHA_H
#define SENHA_H

#define TAMANHO_MAX_USUARIO 32
#define TAMANHO_MIN_SENHA 8
#define TAMANHO_MAX_SENHA 32
#define TAMANHO_SENHA_TRANSFORMADA (2 * TAMANHO_MAX_SENHA + 3)
#define NOME_ARQUIVO_REGISTROS ".usuarios.txt"

int transformarSenha(const char *senha, char *senha_transformada, int tamanho_senha_transformada);
int lerSenha(const char *comando, const char *mensagem_senha, char *senha, int tamanho_senha);
int buscarUsuario(const char *comando, const char *usuario, char *senha_guardada, int tamanho_senha_guardada);

#endif
