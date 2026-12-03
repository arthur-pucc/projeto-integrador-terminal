# Testes do terminal

Esta pasta tem os **testes de ponta a ponta (e2e)** do terminal: um programa em C que compila o terminal, roda os comandos como se alguém estivesse digitando e confere se cada um faz o que a especificação pede, inclusive nos casos de erro.

Rodem os testes **antes de cada commit** que mexe no código. Se algo que funcionava parar de funcionar, o teste mostra na hora.

## Como rodar

Sempre a partir da **pasta principal do projeto**, a que tem a pasta `src`:

**Linux:**

```bash
gcc tests/testes.c -o tests/testes && ./tests/testes
```

**Windows:**

```bat
gcc tests/testes.c -o tests/testes.exe && tests\testes.exe
```

O comando leva poucos segundos. No final, a tela mostra o resumo e o caminho do arquivo de resultado.

O programa devolve **0** se todos os testes passarem e **1** se algum falhar. É isso que permite usar os testes num CI (veja [Rodar automaticamente](#rodar-automaticamente)).

## O que acontece quando roda

1. **Compila o terminal** com `gcc -Wall -Wextra` usando todos os `.c` de `src/` e `src/comandos/`. Não é preciso atualizar nenhuma lista quando um comando novo é criado.
2. **No Linux, compila também uma versão com AddressSanitizer** (`-fsanitize=address,undefined`). Essa versão para o programa e acusa a linha exata quando o código lê ou escreve fora de um vetor, mesmo que o terminal "pareça" funcionar.
3. **Roda cada teste.** Para cada um:
   - limpa a pasta `tests/area_de_teste/`;
   - cria os arquivos de que o teste precisa (por exemplo, `msg.txt`);
   - escreve os comandos num arquivo e roda o terminal com esse arquivo como entrada, como se fossem digitados;
   - confere a saída, as mensagens de erro e os arquivos criados.
4. **Grava o resultado** em `tests/resultados/resultado_<data>_<hora>.txt`.

### Como um teste sabe que o terminal travou ou caiu

Todo teste termina com o comando `ec FIM_DO_TESTE`. Se `FIM_DO_TESTE` não aparece na saída, o terminal parou antes do fim: caiu, chamou `exit()` no meio, ou leu linhas que não eram dele (por exemplo, uma senha mal lida que "come" o próximo comando).

Além disso, cada teste confere que:
- o terminal **não travou**: no Linux, cada execução tem um limite de 10 segundos;
- **não houve erro de memória**: no Linux, com o AddressSanitizer;
- o terminal **terminou com código 0**.

## Como ler o resultado

```text
[CESAR]
  passou  cesar cifrar -t ABC 3 mostra DEF  (especificacao)
  FALHOU  -f com bytes 0xFF nao para no meio do arquivo  (robustez)
          - o arquivo de entrada tem 5 bytes, mas o cifrado ficou com 2 (parou no byte 0xFF?)
```

- Cada linha é um teste: `passou` ou `FALHOU`, o nome e a **categoria** entre parênteses.
- Embaixo de cada `FALHOU` vêm os **motivos**, já dizendo o que era esperado e o que aconteceu.
- Quando o AddressSanitizer acusa algo, o motivo mostra o arquivo, a linha e a função: `SUMMARY: AddressSanitizer: stack-buffer-overflow src/parser.c:58 in separarArgumentos`.
- Um motivo que começa com **"preparacao:"** quer dizer que o teste nem chegou a testar o que queria, porque dependia de outro comando que falhou. Por exemplo, todos os testes de `login` registram um usuário antes. Se o `registrar` está quebrado, eles falham por isso. Corrijam primeiro o comando da preparação.
- No fim, o **resumo** mostra as falhas por bateria e por categoria, e a lista dos testes que falharam.

O cabeçalho do arquivo registra a data, o compilador e o **commit testado**. Assim dá para saber exatamente qual versão do código gerou aquele resultado.

## Categorias

| Categoria | Por que o teste existe |
|---|---|
| `especificacao` | O plano da atividade pede esse comportamento, inclusive nos erros. **Vale nota.** |
| `robustez` | Entradas estranhas ou grandes (linha de 10 000 caracteres, arquivo binário, pasta no lugar de arquivo) não podem travar nem derrubar o terminal. |
| `seguranca` | Tentativas de abuso: estourar vetores, sair da pasta de trabalho com `../`, esconder um comando no fim de uma senha longa, ler a senha em texto puro no arquivo. |
| `boa pratica` | Não é exigido, mas é o esperado de um programa bem feito. Por exemplo: erros no `stderr` e a mesma mensagem para "usuário inexistente" e "senha errada". |

## O que cada bateria cobre

| Bateria | O que testa |
|---|---|
| `compilacao` | Compila sem erros; compila sem avisos com `-Wall -Wextra`. |
| `entrada` | A leitura da linha: linha vazia, espaços extras, aspas, aspa sem fechar, 60 argumentos, linhas no limite do buffer (4094 a 4097 caracteres), linha de 10 000 caracteres, **comando escondido no fim de uma linha longa**, último comando sem Enter, caractere nulo, tab. |
| `ajuda` | A lista tem todos os comandos; `ajuda <comando>` funciona para cada um; comando inexistente avisa. |
| `sair` | Mostra a despedida e encerra; nada depois dele é executado. |
| `ec` | O exemplo da especificação; sem texto; 4000 caracteres; `%s%n` impresso literalmente (protege contra `printf(texto)`); acentos. |
| `criar` | Cria, substitui, texto entre aspas; sem nome, sem texto, nome vazio; barra no nome; **`../fora.txt` não pode sair da pasta**; barra invertida; nome de 300 caracteres; `%s%n` no texto; pasta no lugar do nome. |
| `cat` | Mostra o conteúdo; arquivo inexistente; sem argumento; vários arquivos; arquivo vazio, binário, de 1 MB, com linha de 10 000 caracteres; pasta no lugar do arquivo. |
| `cesar` | Os exemplos da especificação; volta circular; maiúsculas, números e pontuação; deslocamentos 0 e 25; deslocamentos inválidos (`26`, `-1`, `abc`, `3x`, `1/`, vazio); falta de argumentos; `-f` e `.cifrado`/`.decifrado`; acentos; byte `0xFF` no arquivo; nome de 300 caracteres. |
| `hill` | Exemplos clássicos 2×2 e 3×3; ida e volta com preenchimento; chave por `-k`, inclusive salva no Windows (`\r\n`); `-f` ida e volta; chaves inválidas (tamanho, não letras, vazia, sem inversa); arquivo de chave inexistente ou vazio; arquivo acima do limite; 4000 letras. |
| `registrar` | Primeiro usuário sem `.usuarios.txt`; **senha não fica em texto puro**; usuário repetido; senhas diferentes; nome vazio ou com espaço; dois usuários; senha com espaços; senha vazia; **senha longa não vaza para o terminal**; nome de 100 caracteres; `.usuarios.txt` adulterado. |
| `login` | Senha certa inicia a sessão; senha errada e usuário inexistente não; sem arquivo de usuários; segundo login sem logout; senha longa não vaza; linha do arquivo sem senha; arquivo adulterado; mesma mensagem nos dois erros; **sessão não é gravada em arquivo**. |
| `sessao` | `quem-sou` sem sessão; fluxo completo login → quem-sou → logout → quem-sou; logout sem sessão; outro usuário depois do logout; argumentos a mais; **sessão acaba ao fechar o terminal**; `sair` com sessão ativa. |

### Os testes "maliciosos", explicados

- **Comando escondido no fim de uma linha longa.** O `fgets(comando, 4096, stdin)` lê no máximo 4095 caracteres. Se a linha for maior, o resto fica esperando e é lido como **o próximo comando**. O teste monta uma linha de exatamente 4095 caracteres seguida de `criar invadido.txt x` e confere se `invadido.txt` apareceu. A mesma ideia vale para senhas: com vetores de 16, 32, 33, 34, 64, 65, 66, 128 e 256 posições.
- **`../fora.txt`.** A especificação proíbe barras no nome do `criar`. Se a verificação falhar, o arquivo vai parar **fora** da pasta de trabalho.
- **`%s%n` no texto.** `printf(texto)` interpreta o texto como formato. Com `%n`, o programa escreve na memória. O jeito certo é `printf("%s", texto)`.
- **`.usuarios.txt` adulterado.** Linhas vazias, com 12 palavras, com 600 caracteres, só com o nome, com bytes de controle. Quem lê o arquivo não pode confiar no que está lá dentro.
- **Linha só com o nome, sem senha.** Se o `login` aceitasse a senha vazia nesse caso, qualquer um entraria.

## Como acrescentar um teste

Os testes ficam em funções `testarXxx()` no `testes.c`, uma por bateria. Um teste é um bloco assim:

```c
comecar(B, ESPECIFICACAO, "cesar cifrar -t ABC 3 mostra DEF");   // bateria, categoria, nome
rodar("cesar cifrar -t ABC 3\n");                                 // o que o usuario digita
esperarLinha("DEF");                                              // o que deve aparecer
```

Funções disponíveis:

| Para | Use |
|---|---|
| Rodar o terminal | `rodar("comando\n")`: já confere travamento, memória e se chegou ao fim. Várias linhas: `rodar("login ana\nSenha123\nquem-sou\n")` |
| Preparar arquivos | `criarArquivoDeTeste("msg.txt", "def\n")`, `criarArquivoRepetido("grande.txt", 'z', UM_MEGA)`, `criarPasta("pasta")` |
| Preparar um usuário | `prepararUsuario("joana", "Senha123")` |
| Conferir a saída | `esperarLinha("DEF")`, `esperarNaSaida("texto")`, `esperarSaidaUtil()`, `esperarAviso()`, `esperarSemErros()` |
| Conferir um trecho | Imprima marcas com `ec` e use `esperarEntre("MARCA_A", "MARCA_B", "joana", "explicacao")` ou `esperarNaoEntre(...)` |
| Conferir arquivos | `esperarArquivo`, `esperarSemArquivo`, `esperarConteudo`, `esperarArquivoComeca`, `esperarArquivoContem`, `esperarArquivoNaoContem` |
| Registrar uma falha | `falha("o que era esperado e o que aconteceu")` |

Toda linha de entrada termina com `\n`, como o Enter.

## Limitações

- **No Windows, travamentos e erros de memória não são verificados.** O comando `timeout` e o AddressSanitizer só existem no Linux. Se um teste travar no Windows, o executor inteiro fica parado: interrompam com Ctrl+C e rodem no Linux para ver qual foi.
- **As mensagens de erro são conferidas de forma flexível.** Um teste de erro aceita qualquer mensagem (na saída ou no `stderr`), porque a especificação não fixa o texto. O que é conferido com rigor é o **efeito**: o arquivo não foi criado, a sessão não começou, o usuário não foi gravado.
- **Os testes de "senha longa" usam tamanhos de vetor comuns.** Se o projeto usar um tamanho fora da lista (16, 32, 33, 34, 64, 65, 66, 128 e 256), acrescentem o valor em `LIMITES_SENHA`.

## O que vai para o git

| Vai | Não vai (está no `.gitignore`) |
|---|---|
| `tests/testes.c` e `tests/README.md` | `tests/testes` e `tests/testes.exe` (executáveis) |
| | `tests/area_de_teste/` (arquivos temporários de cada execução) |
| | `tests/resultados/` (cada pessoa gera os seus; o resultado oficial é o do CI) |

## Rodar automaticamente

O jeito profissional é o **CI** (*integração contínua*): o GitHub roda os testes sozinho a cada `push` e a cada pull request, e marca o commit com ✓ ou ✗. Como o executor devolve 1 quando algo falha, o GitHub entende o resultado sem configuração extra. A configuração fica num arquivo `.github/workflows/testes.yml` no repositório.
