# Arquitetura (DDD em camadas)

**Situação:** este é o alvo. O código ainda está no formato anterior (`src/` sem camadas). Nada foi movido.

## Camadas

| Camada | Pasta | Conteúdo | Pode incluir |
|---|---|---|---|
| `domain` | `src/domain/` | regras puras e interfaces (portas) | só `domain` e a biblioteca padrão |
| `application` | `src/application/` | casos de uso | `domain` |
| `infrastructure` | `src/infrastructure/` | Windows, SDK da SCS, arquivos, áudio, memória | `domain`, `application` |
| `presentation` | `src/presentation/`, `app/` | painel e janela | `application`, `domain` |
| composição | `src/plugin.cpp` | cria e liga as peças | todas |

`domain` e `application` não incluem `windows.h`, SDK nem cabeçalho de `infrastructure`. Quando precisam de algo de fora, declaram uma
interface em `domain` e a `infrastructure` implementa.

## Onde cada arquivo de hoje vai

| Camada | Arquivos |
|---|---|
| `domain` | `trailer_registry` (unidades, classificação, articulações), `coupling_backend.h` (porta) |
| `application` | `controller` (fila de ações, seleção, trava de velocidade, escolha de backend) |
| `infrastructure` | `input_backend`, `memory_backend`, `hotkeys`, `config`, `command_inbox`, `status_writer`, `app_launcher`, `log`, `shared/` |
| `presentation` | `app/` |
| composição | `plugin.cpp` |

## O que hoje fere o padrão

- `controller.cpp` usa `MemoryBackend::instance()` e `InputBackend::instance()` direto: caso de uso preso à implementação.
- `trailer_registry.cpp` inclui `config.h` e `log.h`: regra depende de arquivo e de log do jogo.
- Arquivos grandes, com mais de uma responsabilidade: `app/main.cpp` (cerca de 1.000 linhas), `memory_backend.cpp`, `controller.cpp`.
- A tabela de assinaturas está no código, contra a regra 2.3 do `CLAUDE.md` (já anotado no roadmap).

## Ordem da migração

Um passo por commit; cada um só termina com `scripts/build.ps1` passando (zero warnings e testes).

1. Compilar e testar o código atual, para ter a referência.
2. Criar o alvo CMake `domain` sem Windows e mover o que já é puro (`git mv`, ajustar `CMakeLists.txt` e includes).
3. Separar o que é misturado e inverter as dependências com interfaces.
4. Mover `application`, depois `infrastructure` e `presentation`.
5. Dividir os arquivos grandes.

Migração não muda comportamento: mesmo `.ini`, mesmo protocolo (`status.json`, `command.txt`), mesmos nomes de arquivo no zip.
O que só dá para conferir dentro do jogo fica registrado como **não verificado**.
