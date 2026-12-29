# Clean code

Vale para código novo e para o que for mexido. Não refatorar o que a tarefa não pede.

- Identificadores em inglês; comentários, logs e textos para o jogador em pt-BR.
- Namespace `tc`; tipos `PascalCase`, funções e variáveis `camelCase`, membros privados com `_` no final, constantes `kPascalCase`.
- Arquivo novo em `snake_case`; um componente por par `.h/.cpp`; a pasta diz a camada.
- Função faz uma coisa e tem nome de verbo. Sem número mágico: constante com nome e unidade (`timeoutMs`, `speedKmh`).
- Dependência entra pelo construtor ou por parâmetro, como interface; `singleton` só na composição e nos callbacks do SDK.
- RAII; sem `new`/`delete` cru; nenhuma exceção atravessa callback do SDK ou a fronteira da DLL.
- Falhar alto, com mensagem útil no log; sem `catch` vazio e sem código comentado ou morto.
- Sem dependência nova sem o Kelvin aprovar.
- Regra nova ou bug corrigido ganha teste em `tests/`.
- `.clang-format` é a fonte da formatação; `/W4` sem nenhum warning.
