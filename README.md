# Terminal em C

Terminal simplificado desenvolvido em C do **Projeto Integrador II - Cibersegurança e Criptografia** (Escola Politécnica, PUC-Campinas, Professor Felix Carvalho Rodrigues).
Ele lê as linhas que o usuário digitar, executando os comandos contemplados pelo escopo do projeto. Funciona até o usuário utilizar `CTRL + C` ou o comando `sair`.

## Escopo dos comandos suportados

| Comando | Explicação curta |
|---|---|
| **`ajuda`** | Lista os comandos e demonstra como utilizá-los |
| **`sair`** | Encerra o programa |
| **`ec`** | Imprime na tela o texto digitado |
| **`criar`** | Cria um arquivo com o texto informado |
| **`cat`** | Exibe o conteúdo de um ou mais arquivos |
| **`cesar cifrar`** | Cifra um texto/arquivo com a Cifra de César |
| **`cesar decifrar`** | Decifra um texto/arquivo com a Cifra de César |
| **`hill cifrar`** | Cifra um texto/arquivo com a Cifra de Hill |
| **`hill decifrar`** | Decifra um texto/arquivo com a Cifra de Hill |
| **`registrar`** | Cria uma conta de usuário |
| **`login`** | Inicia a sessão como um usuário |
| **`logout`** | Encerra a sessão atual |
| **`quem-sou`** | Informa o usuário da sessão atual |


## Requisitos mínimos
* Compilador para linguagem C; `gcc` foi o utilizado durante desenvolvimento.


## Compilação

Primeiramente, baixe o código ou clone o repositório a partir do comando:

```console
git clone https://github.com/arthur-pucc/projeto-integrador-terminal.git
cd projeto-integrador-terminal
```


### Linux / macOS:

```console
gcc src/*.c src/comandos/*.c -o terminal
```


### Windows

```console
gcc src/main.c src/parser.c src/escolhedor_de_funcao.c src/controle_de_sessao.c src/comandos/comando_ajuda.c src/comandos/comando_sair.c src/comandos/comando_ec.c src/comandos/comando_criar.c src/comandos/comando_cat.c src/comandos/comando_cesar.c src/comandos/comando_hill.c src/comandos/comando_registrar.c src/comandos/comando_login.c src/comandos/comando_logout.c src/comandos/comando_quem_sou.c -o terminal.exe
```


## Como executar o terminal:
A partir do terminal:

| Sistema | Comando |
| --- | --- |
| Windows (PowerShell) | **`.\terminal.exe`** |
| Windows (cmd) | **`terminal.exe`** |
| Linux / macOS | **`./terminal`** |

A partir de agora, o terminal escuta os comandos digitados pelo usuário até o comando `sair` ser executado ou o atalho `CTRL + C` ser utilizado.


---


## Testes

O projeto tem uma bateria de testes de ponta a ponta em `tests/`. Ela compila o terminal, roda cada comando como se fosse digitado e confere a saída, os erros e os arquivos criados, inclusive os tamanhos máximos e as tentativas de abuso. Rode a partir da pasta principal do projeto:

```console
gcc tests/testes.c -o tests/testes && ./tests/testes
```

No Windows: `gcc tests/testes.c -o tests/testes.exe && tests\testes.exe`. O resultado fica em `tests/resultados/`. A explicação completa está em [`tests/README.md`](tests/README.md).


---


## Como o código funciona

1. `main.c` lê o que o usuário digitou com `fgets`. Linhas vazias, linhas que começam com um byte nulo e linhas acima do limite são descartadas antes de chegar ao parser.
2. `separarArgumentos()` (em `parser.c`) quebra a linha nos espaços, respeitando o que está entre aspas, guarda um ponteiro para cada termo em `vetor_argumentos` e retorna quantos termos encontrou, ou `-1` se a linha for inválida.
3. `main.c` chama a função `escolherComando()`, que compara o primeiro termo (`vetor_argumentos[0]`) com o nome de cada comando e chama a função correspondente, passando `(contagem_argumentos, vetor_argumentos)`. Os comandos de sessão (`login`, `logout` e `quem-sou`) recebem também `usuario_logado`.
4. Cada comando valida os próprios argumentos, executa a ação e devolve `EXIT_SUCCESS` ou `EXIT_FAILURE`.


## Sintaxe da linha de comando

* Os termos são separados por espaços. Espaços extras no início, no meio ou no fim da linha são ignorados.
* Um texto com espaços deve ficar entre aspas duplas (`"ola mundo"`) ou simples (`'ola mundo'`). As aspas não fazem parte do texto.
* Dentro de um texto entre aspas não é possível usar o mesmo tipo de aspa. Para escrever `"`, use aspas simples em volta, e vice-versa.
* Cada linha aceita no máximo 20 termos, contando o próprio comando, e até 4094 caracteres.
* Linhas vazias são ignoradas.

| Situação | Mensagem |
| --- | --- |
| Comando inexistente | `terminal: xyz: comando desconhecido` |
| Aspas duplas não fechadas | `terminal: aspas abertas e nao fechadas` |
| Aspas simples não fechadas | `terminal: aspas abertas e nao fechadas` |
| Mais de 20 termos na linha | `terminal: quantidade de argumentos invalida`, seguido de `Quantidade maxima: 20` |

Nesses casos a linha é ignorada e o terminal continua aberto.

## Comandos

### **`ajuda`**
Lista todos os comandos suportados e, caso especificado, demonstra como podem ser utilizados.

```bash
ajuda [comando]
```

#### Exemplo:

```bash
> ajuda sair
Encerra o terminal.
Sintaxe: sair
Exemplo: sair
```

#### Erros:
* Comando inexistente retorna `ajuda: <comando>: comando desconhecido`, seguido de `Digite 'ajuda' para ver todos os comandos disponiveis`.
* Mais de um comando informado retorna `ajuda: informe apenas um comando`.


### **`sair`**
Encerra o terminal.

```bash
> sair
Tchau!
```


### **`ec`**
Repete o texto indicado como argumento. Vários termos são impressos separados por um espaço; para manter espaços repetidos, coloque o texto entre aspas simples ou duplas.

```bash
ec <texto>
```


#### Exemplo:

```bash
> ec ola mundo
ola mundo
```

#### Erros:
* Falta de texto retorna `ec: informe ao menos um texto`.


### **`criar`**
Cria um arquivo com o texto informado. Seu nome não pode conter `/` ou `\`, ou seja, o arquivo será criado diretamente na pasta de onde o **`terminal`** foi executado.

```bash
criar <nome_arquivo> <texto>
```

#### Exemplo:

```bash
> criar meu_arquivo.txt "Olá mundo! Esse é meu novo arquivo!"
Arquivo 'meu_arquivo.txt' criado!
```

#### Erros:
* Texto com espaços e sem aspas retorna `criar: quantidade de argumentos excedida`.
* Falta do nome ou do texto, ou nome vazio (`""`), retorna `criar: informe o nome do arquivo e o texto`.
* Nome contendo `/` ou `\` retorna `criar: <arquivo>: nome do arquivo nao deve conter '/' ou '\'`.
* Arquivo que não pode ser criado retorna `criar: <arquivo>: nao foi possivel criar o arquivo: <motivo>`.
* Falha ao gravar o texto retorna `criar: <arquivo>: nao foi possivel gravar o arquivo: <motivo>`.


### **`cat`**
Imprime no terminal o conteúdo do(s) arquivo(s) dado(s).

```bash
cat <arquivo> [arquivo ...]
```

#### Exemplo:

```bash
> cat meu_arquivo.txt
Olá mundo! Esse é meu novo arquivo!
```

#### Erros:
* Falta de indicação de arquivo retorna `cat: informe pelo menos um arquivo`.
* Arquivo que não pode ser aberto (por exemplo, sem permissão) retorna `cat: <arquivo>: nao foi possivel abrir o arquivo: <motivo>`.
* Arquivo que não pode ser lido (por exemplo, uma pasta) retorna `cat: <arquivo>: nao foi possivel ler o arquivo: <motivo>`.


### **`cesar cifrar`**
Cifra um texto/arquivo com a Cifra de César a partir de dado deslocamento entre 0 e 25. Deslocamento move para DIREITA, como positivo.
Apenas letras são cifradas; números, letras com acento e caracteres especiais são mantidos.
Com tipo `-f`, um arquivo `<nome_arquivo>.cifrado` é criado.

```bash
cesar cifrar -t <texto> <deslocamento>
cesar cifrar -f <nome_arquivo> <deslocamento>
```

#### Exemplo:

```bash
> cesar cifrar -t ABC 3
DEF

> cesar cifrar -f meu_arquivo.txt 1
Arquivo 'meu_arquivo.txt.cifrado' criado!
```

#### Erros:
* Quantidade de termos diferente de cinco retorna `cesar: quantidade de argumentos invalida`.
* Modo diferente de `cifrar` e `decifrar` retorna `cesar: <modo>: modo invalido`.
* Tipo diferente de `-t` e `-f` retorna `cesar: <tipo>: argumento invalido`.
* Deslocamento fora de 0 a 25 ou com mais de 3 dígitos retorna `cesar: <deslocamento>: deslocamento deve estar entre 0 e 25`.
* Deslocamento que não é um número (inclusive negativo) retorna `cesar: <deslocamento>: deslocamento nao e um numero valido`.
* Deslocamento vazio (`""`) retorna `cesar: deslocamento esta vazio`.
* Nome do arquivo de saída com mais de 255 caracteres retorna `cesar: <arquivo>: nome para arquivo muito longo`.
* Falha ao abrir ou ler o arquivo de entrada retorna `cesar: <arquivo>: nao foi possivel abrir o arquivo: <motivo>` ou `nao foi possivel ler o arquivo: <motivo>`.
* Falha ao criar ou gravar o arquivo de saída retorna `cesar: <arquivo>.cifrado: nao foi possivel criar o arquivo: <motivo>` ou `nao foi possivel gravar o arquivo: <motivo>`.


### **`cesar decifrar`**
Decifra um texto/arquivo com a Cifra de César a partir de dado deslocamento entre 0 e 25. Deslocamento move para ESQUERDA, como negativo.
Apenas letras são decifradas; números, letras com acento e caracteres especiais são mantidos.
Com tipo `-f`, um arquivo `<nome_arquivo>.decifrado` é criado.

```bash
cesar decifrar -t <texto> <deslocamento>
cesar decifrar -f <nome_arquivo> <deslocamento>
```

#### Exemplo:

```bash
> cesar decifrar -t DEF 3
ABC

> cesar decifrar -f meu_arquivo.txt.cifrado 1
Arquivo 'meu_arquivo.txt.cifrado.decifrado' criado!
```

#### Erros:
* Quantidade de termos diferente de cinco retorna `cesar: quantidade de argumentos invalida`.
* Modo diferente de `cifrar` e `decifrar` retorna `cesar: <modo>: modo invalido`.
* Tipo diferente de `-t` e `-f` retorna `cesar: <tipo>: argumento invalido`.
* Deslocamento fora de 0 a 25 retorna ou com mais de 3 dígitos `cesar: <deslocamento>: deslocamento deve estar entre 0 e 25`.
* Deslocamento que não é um número (inclusive negativo) retorna `cesar: <deslocamento>: deslocamento nao e um numero valido`.
* Deslocamento vazio (`""`) retorna `cesar: deslocamento esta vazio`.
* Nome do arquivo de saída com mais de 255 caracteres retorna `cesar: <arquivo>: nome para arquivo muito longo`.
* Falha ao abrir ou ler o arquivo de entrada retorna `cesar: <arquivo>: nao foi possivel abrir o arquivo: <motivo>` ou `nao foi possivel ler o arquivo: <motivo>`.
* Falha ao criar ou gravar o arquivo de saída retorna `cesar: <arquivo>.decifrado: nao foi possivel criar o arquivo: <motivo>` ou `nao foi possivel gravar o arquivo: <motivo>`.


### **`hill cifrar`**
Cifra um texto/arquivo com a Cifra de Hill, usando uma chave de 4 letras (matriz 2x2) ou de 9 letras (matriz 3x3). A chave pode ser digitada ou lida de um arquivo com `-k`.

* A chave é lida linha por linha, com `A = 0`, `B = 1`, ..., `Z = 25`. Maiúsculas e minúsculas valem o mesmo.
* A matriz da chave precisa ter inversa módulo 26 (determinante ímpar e que não seja múltiplo de 13). Sem inversa, não seria possível decifrar, e a chave é recusada.
* Apenas letras sem acento são cifradas, em blocos de 2 ou 3 letras. Maiúsculas e minúsculas são mantidas; números, letras com acento e caracteres especiais ficam no mesmo lugar.
* Se a quantidade de letras não fechar o último bloco, o texto é completado com `X` no final. Por isso o texto cifrado pode ter 1 ou 2 letras a mais que o original.
* Com `-k`, só a primeira linha do arquivo é usada como chave. Arquivos salvos no Windows (fim de linha `\r\n`) também funcionam.
* Com tipo `-f`, um arquivo `<nome_arquivo>.cifrado` é criado. O arquivo de entrada pode ter até 1 MB (1048576 bytes).

```bash
hill cifrar -t <texto> <chave>
hill cifrar -t <texto> -k <arquivo_chave>
hill cifrar -f <nome_arquivo> <chave>
hill cifrar -f <nome_arquivo> -k <arquivo_chave>
```

#### Exemplo:

```bash
> hill cifrar -t "short example" HILL
apadj tftwlfj

> hill cifrar -t "Ola, Mundo!" GYBNQKURP
Kuz, Tivnz!T

> criar chave.txt GYBNQKURP
Arquivo 'chave.txt' criado!

> hill cifrar -f meu_arquivo.txt -k chave.txt
Arquivo 'meu_arquivo.txt.cifrado' criado!
```

#### Erros:
* Quantidade de termos diferente de cinco ou seis retorna `hill: quantidade de argumentos invalida`.
* Modo diferente de `cifrar` e `decifrar` retorna `hill: <modo>: modo invalido`.
* Tipo diferente de `-t` e `-f` retorna `hill: <tipo>: argumento invalido`.
* Seis termos sem `-k` no quinto retorna `hill: <termo>: argumento invalido`.
* Chave vazia (ou arquivo de chave vazio) retorna `hill: chave esta vazia`.
* Chave com tamanho diferente de 4 ou 9 retorna `hill: chave deve ter 4 letras (matriz 2x2) ou 9 letras (matriz 3x3)`.
* Chave com algo que não seja letra retorna `hill: chave deve conter apenas letras de A a Z, sem acentos`.
* Chave sem inversa módulo 26 (por exemplo, `AAAA`) retorna `hill: chave invalida: o determinante da matriz nao tem inverso modulo 26`.
* Arquivo de chave que não pode ser aberto retorna `hill: <arquivo_chave>: nao foi possivel abrir o arquivo da chave: <motivo>`.
* Nome do arquivo de saída com mais de 255 caracteres retorna `hill: <arquivo>: nome para arquivo muito longo`.
* Arquivo de entrada que não pode ser aberto (por exemplo, inexistente) ou lido retorna `hill: <arquivo>: nao foi possivel abrir o arquivo: <motivo>` ou `nao foi possivel ler o arquivo: <motivo>`.
* Arquivo de entrada maior que 1 MB retorna `hill: <arquivo>: arquivo muito grande (maximo 1048576 bytes)`.
* Falha ao criar ou gravar o arquivo de saída retorna `hill: <arquivo>.cifrado: nao foi possivel criar o arquivo: <motivo>` ou `nao foi possivel gravar o arquivo: <motivo>`.


### **`hill decifrar`**
Decifra um texto/arquivo com a Cifra de Hill, usando a matriz inversa da chave (módulo 26). A chave segue as mesmas regras do `hill cifrar` e precisa ser a mesma usada para cifrar.
Os `X` de preenchimento acrescentados ao cifrar continuam no final do texto decifrado: o programa não tem como saber se um `X` no fim é preenchimento ou parte da mensagem.
Com tipo `-f`, um arquivo `<nome_arquivo>.decifrado` é criado. O arquivo de entrada pode ter até 1 MB mais 2 bytes, a folga do preenchimento.

```bash
hill decifrar -t <texto> <chave>
hill decifrar -t <texto> -k <arquivo_chave>
hill decifrar -f <nome_arquivo> <chave>
hill decifrar -f <nome_arquivo> -k <arquivo_chave>
```

#### Exemplo:

```bash
> hill decifrar -t "apadj tftwlfj" HILL
short example

> hill decifrar -t "Kuz, Tivnz!T" GYBNQKURP
Ola, Mundo!X

> hill decifrar -f meu_arquivo.txt.cifrado -k chave.txt
Arquivo 'meu_arquivo.txt.cifrado.decifrado' criado!
```

#### Erros:
Os mesmos do `hill cifrar`, com duas diferenças:
* Arquivo de entrada maior que 1 MB mais 2 bytes retorna `hill: <arquivo>: arquivo muito grande (maximo 1048578 bytes)`.
* Falha ao criar ou gravar o arquivo de saída retorna `hill: <arquivo>.decifrado: nao foi possivel criar o arquivo: <motivo>` ou `nao foi possivel gravar o arquivo: <motivo>`.


### **`registrar`**
Cria uma conta de usuário. A senha é pedida duas vezes e gravada no arquivo `.usuarios.txt`, na pasta de onde o **`terminal`** foi executado, sem ficar em texto puro (veja [Sessão e senhas](#sessão-e-senhas)). O primeiro registro cria o arquivo.

* Usuário: de 1 a 32 caracteres, apenas letras sem acento, números, `_` e `-`.
* Senha: de 8 a 32 caracteres. Pode ter espaços.
```bash
registrar <usuario>
```

#### Exemplo:

```bash
> registrar ana
Informe a senha: Senha123
Confirme a senha: Senha123
Usuario ana registrado com sucesso!
```

#### Erros:
* Falta do nome retorna `registrar: informe o nome do usuario`.
* Mais de um nome retorna `registrar: quantidade de argumentos invalida`.
* Nome fora das regras retorna `registrar: nome de usuario invalido`, seguido de `Use de 1 a 32 letras, numeros, '_' ou '-'`.
* Usuário que já existe retorna `registrar: usuario ja registrado`.
* Senha com menos de 8 caracteres retorna `registrar: a senha deve ter pelo menos 8 caracteres`.
* Senha com mais de 32 caracteres retorna `registrar: senha muito longa (maximo 32 caracteres)`.
* Senha e confirmação diferentes retornam `registrar: senhas nao sao iguais`.
* Arquivo de usuários que não pode ser lido retorna `registrar: .usuarios.txt: nao foi possivel abrir o arquivo de usuarios: <motivo>`.
* Falha ao gravar o novo usuário retorna `registrar: .usuarios.txt: erro ao salvar usuario no arquivo: <motivo>`.


### **`login`**
Inicia a sessão de um usuário registrado. A senha é pedida em seguida. A sessão dura até o `logout` ou até o terminal ser fechado, e só pode haver uma sessão por vez.

```bash
login <usuario>
```

#### Exemplo:

```bash
> login ana
Senha: Senha123
Sessao iniciada: ana
```

#### Erros:
* Falta do nome, ou mais de um nome, retorna `login: quantidade de argumentos invalida`.
* Sessão já iniciada retorna `login: ja existe uma sessao de <usuario>; use logout antes`.
* Usuário inexistente ou senha errada retornam a mesma mensagem: `login: usuario inexistente ou senha incorreta`.
* Senha com mais de 32 caracteres retorna `login: senha muito longa (maximo 32 caracteres)`.
* Arquivo de usuários que não pode ser lido retorna `login: .usuarios.txt: nao foi possivel abrir o arquivo de usuarios: <motivo>`.


### **`logout`**
encerra a sessão atual.

```bash
> logout
Sessao do usuario ana encerrada.
```

#### Erros:
* Qualquer termo depois de `logout` retorna `logout: quantidade de argumentos invalida`.
* Sem sessão iniciada retorna `logout: nao ha usuario logado`.


### **`quem-sou`**
Informa o usuário da sessão atual.

```bash
> quem-sou
Usuario logado: ana.

> logout
Sessao do usuario ana encerrada.

> quem-sou
Nenhum usuario logado.
```

#### Erros:
* Qualquer termo depois de `quem-sou` retorna `quem-sou: quantidade de argumentos invalida`.


## Sessão e senhas

**Como a senha é guardada.** O `.usuarios.txt` tem uma linha por usuário: `<usuario> <senha_transformada>`. A senha passa por duas etapas antes de ser gravada:
1. cada byte da senha vira duas letras de `A` a `P` (os 4 bits de cima e os 4 de baixo), então qualquer caractere, inclusive acentos e espaços, vira só letras;
2. essas letras são cifradas com a Cifra de Hill 3x3, com uma chave fixa definida em `controle_de_sessao.c`.
**Como o login confere.** O `login` faz a mesma transformação com a senha digitada e compara com o texto gravado. A senha guardada nunca é decifrada.

**Limitações**, que fazem parte da análise do projeto:
* a chave está no código-fonte, então quem tem o código consegue desfazer a transformação e recuperar as senhas;
* a mesma senha sempre gera o mesmo texto gravado, então dois usuários com a mesma senha ficam com a mesma linha;
* a Cifra de Hill é linear e pode ser quebrada com poucos pares de texto conhecido;
* a senha aparece na tela enquanto é digitada.

Em um sistema real, a senha seria guardada com uma função de hash e com *salt* (como bcrypt ou Argon2), que não pode ser desfeita.
