# Estruturas — ETS2 1.62.4.2

Conferência estática do `eurotrucks2.exe` 1.62.4.2 (Steam, x64) a partir do mapa da
[1.62.3.3](structures-1.62.3.3.md). Endereços são RVAs. **Ainda não confirmado com o jogo rodando.**

## Método

1. Os primeiros 16 bytes de cada função da 1.62.3.3 foram procurados na `.text` do exe novo.
   `reconectar`, `posição do engate`, `criar mangueiras` e `comprimento da cadeia` têm ocorrência única;
   o deslocamento delas (+0x340 e +0x7b0) aponta as demais, que também batem byte a byte.
2. Cada função foi desmontada com `dumpbin /disasm` e os campos usados foram comparados com o mapa anterior.

## Funções

| Papel | 1.62.3.3 | 1.62.4.2 | Evidência |
|---|---|---|---|
| engatar (`vt[0x310]`) | `0x774710` | `0x774a50` | grava `+0x1050`, cria a junta `+0xfb0`, chama `reconectar` no fim |
| desengatar (`vt[0x318]`) | `0x775290` | `0x7755d0` | destrói a junta `+0xfb0`, percorre `+0x1058`, zera `+0x1050` |
| reconectar reboque de trás | `0x775050` | `0x775390` | testa `+0x1058`, chama `posição do engate` e `vt[0x310]` |
| posição do engate traseiro | `0x774ef0` | `0x775230` | chamada por `reconectar` e `comprimento` |
| remover mangueiras | `0x866440` | `0x866bf0` | limpa o array `+0xe90` e se chama de novo com `+0x1058` |
| criar mangueiras | `0x865600` | `0x865db0` | prólogo único |
| comprimento da cadeia | `0x775120` | `0x775460` | mesma conta: `+0x20`, `+0x2c`, `+0x200 -> +0x748`, `+0x1058` |

Vtable da classe base do reboque físico (o jogo usa a derivada, `0x22d6d08`; ver "Pés de apoio") com `engatar`/`desengatar` nos slots `+0x310`/`+0x318`: `0x22fada0`
(há uma segunda, `0x2333638`, com o mesmo par).

Só os bytes de `desengatar` mudam entre as versões: o deslocamento relativo do ponteiro global.

## Pés de apoio

Evidência: desengate forçado do cavalo (RVA `0x5dc0c1`–`0x5dc156`), engate (`0x5dba06`–`0x5dbacf`) e
desengate normal (`0x5dc7d0`). No jogo: ver "Teste no jogo".

| Item | Valor | O que faz |
|---|---|---|
| trocar peças (`vt[0x328]`) | `0x62bde0` | `(reboque, bool baixado)`: alterna as peças `brace_on`/`brace_off` e ajusta a animação |
| classe do reboque | vtable `0x22d6d08` | a usada pelo jogo (objeto de `0x12B0` bytes, montado em `0x62a670`). As vtables `0x22fada0`/`0x2333638` são da classe base, sem estes campos |
| baixar/levantar | `0x62bf20` | `(reboque, bool baixado, float velocidade)`: anima, ou troca as peças se não houver animação |
| `trailer+0x1140` | byte | modelo usa peças `brace_on`/`brace_off` (o jogo então chama só `vt[0x328]`) |
| `trailer+0x1158` | ponteiro | corpo físico do apoio |
| `trailer+0x1168` | byte | apoio físico ligado: o jogo grava 1 ao soltar e 0 ao engatar |

O valor da animação em `+0x123c`/`+0x1240` é 0 = baixado e 1 = levantado.

## Câmeras com reboque solto

Evidência: rotina do jogo que troca o reboque do caminhão (RVA `0x6423f0`), que no engate (`0x5db999`)
chama `vt[0xF8]` com o primeiro reboque (no desengate do cavalo, `0x5dc089`, ela só zera o reboque, sem
esse aviso), e a câmera de cima, tecla 3 (vtable `0x2357a78`).
No jogo: ver "Teste no jogo".

| Item | Valor | O que faz |
|---|---|---|
| `truck+0x1090` | 12 ponteiros | câmeras do caminhão (lidos em `0x642465`) |
| câmera `+0x08` | bit 31 | o jogo só avisa câmeras com este bit |
| `vt[0xF8]` | `(câmera, reboque)` | define o reboque; a câmera de cima recalcula em seguida (`vt[0x70]` → `vt[0x118]`) |
| `0xa43a30` | `vt[0x118]` | distância e pivô da câmera de cima; usa o comprimento da cadeia (`0x775460`) |

Na câmera de cima o enquadramento fica guardado (`+0x4a8`, `+0x4ac`, `+0x4b0`) e só é recalculado nesse aviso. No
desengate de articulação interna o jogo não avisa, por isso o desvio do comprimento sozinho não bastava.
O plugin repete o aviso, com o mesmo primeiro reboque, depois de desengatar e engatar.

### Câmera externa (tecla 2)

É outra classe (`vehicle_behind_rotation_camera`, vtable `0x2357540`). Ela não guarda o enquadramento: a
cada quadro sua atualização (`0xa419b0`) pede a traseira do conjunto.

| Item | Valor | O que faz |
|---|---|---|
| traseira do conjunto | `0x777090` | `(reboque, saída[8 floats])`: segue `+0x1058` até o fim, **sem olhar o mestre**, pega `vt[0xF8]` do último e desloca `(0, 0, caixa+0x2c)` |
| chamada da câmera | `0xa421d8` | `call 0x777090` (retorno `0xa421dd`) |
| deslocar posição | `0x13d19a0` | `(posição, vetor[3])` |

O plugin reescreve `0x777090` com a mesma conta, parando no último reboque engatado **só** quando quem
chama é a câmera (os outros chamadores continuam vendo a corrente inteira). Visto em teste no jogo em
29/12/2026: sem isso, o aviso às câmeras não muda nada na tecla 2.

## Queda do jogo com reboque solto

Queda de 29/12/2026 (`game.crash.txt`: `ACCESS_VIOLATION` no RVA `0x864821`, chamada a partir de
`0x775abe`), ao se afastar depois de soltar uma articulação interna. O ponteiro do reboque no
relatório é o que o plugin tinha desengatado.

| Item | Valor | O que faz |
|---|---|---|
| `trailer+0xFB0` | ponteiro | junta física com o da frente: criada no engate (`0x774c7d`), destruída e zerada no desengate (`0x775609`). O jogo usa `+0xFB0 != 0` como "engatado" (`0x774750`) |
| `0x864750` | `(reboque, o de trás)` | chamada na atualização do reboque (`0x775abe`, e `0x638ec1`) sempre que há `+0x1058`; quando o ângulo entre os dois cruza `dados+0x660`, chama `vt[0x40]` da junta do de trás **sem conferir** |

A rotina de desengate do jogo não tira o reboque solto de `+0x1058`, e nas articulações internas o jogo
nunca desengata sozinho. O plugin desvia `0x864750` (MinHook) e não a executa quando o de trás não tem
junta. Outros usos da junta conferem o ponteiro antes (`0x7759ea`, `0x77a7ae`, `0x774819`) ou só rodam
no engate e no desengate (`0x774e99`, `0x864960`, chamada por `0x5dc0d3` e `0x5dca7f`). No jogo: ver "Teste no jogo".

Outras rotinas que tratariam o solto como engatado, também desviadas:

| RVA | Quem chama | O que faria | Guarda |
|---|---|---|---|
| `0x775390` | `0x774fad` (fim de `vt[0x310]`), `0x771fc0`, `0x62b595` | religa o reboque de `+0x1058` sem olhar a distância | não religa os que o plugin soltou |
| `0x865db0` | `0x865d30`, que percorre a corrente toda | recria o cabo até o solto | passa traseira 0 |
| `0x770480` | limpeza do reboque (vtable `+0x8`), antes de ser destruído | o endereço pode ser reutilizado | tira da lista de soltos |

Sem o mapa das guardas (1.62.3.3) o backend de memória fica desativado. No TruckersMP nada é desviado.

Ao carregar um save (inclusive o automático) os reboques são objetos novos e o jogo os religa
(`0x62b595`): o esperado é o solto voltar engatado. No jogo: ver "Teste no jogo".

## Teleporte com reboque solto

Relato do Kelvin: com uma articulação interna solta, teleportar (câmera livre 0 + Ctrl + F9) faz o reboque
solto nascer em cima ou no meio dos outros. A causa abaixo é de **análise estática**; ainda não foi
conferida com o jogo rodando só pelo resultado (roteiro abaixo).

| Item | Valor | O que faz |
|---|---|---|
| teleporte do jogador | `0x5dce30` | `bool f(controlador, destino*, bool, bool, bool)`; `controlador+0x18` = caminhão, `+0xC8` = 1º reboque |
| mover reboque | `0x771da0` | `(reboque, destino*)`: leva o corpo e as rodas do reboque ao destino, sem religar nada |
| engate forçado do 1º reboque | `0x5db870` | chama `vt[0x310]` no 1º reboque (`0x5db986`); no fim de `engatar` vem `reconectar` |

Assinatura de `0x5dce30`: o prólogo grava `r8b` e `r9b` nas casas do chamador e usa `rcx` e `rdx`; o único
argumento lido da pilha é um byte em `[rsp+0x28]` na entrada (`0x5dd751`, `[rbp+0x230]`). Os chamadores
conferidos preenchem só esse (`[rsp+0x20]` antes do `call`). Devolve `al` (0 sem caminhão, `0x5dce66`).

O que a rotina faz com os reboques:

1. Com o terceiro argumento ligado, não move nem reengata reboque algum (`0x5dcfe7`, `0x5dd6b9`, `0x5dd803`).
2. Com o quarto ligado, testa se o destino está livre; se não estiver, nada é movido (`0x5dd64a` e os testes de
   `0x5dd6d7`, `0x5dd74c` e `0x5dd80c`), **mas** `0x5db870` ainda roda (`0x5dd847`).
3. Nos demais casos chama `0x771da0` para cada reboque de `+0x1058`, sem olhar o mestre (`0x5dd6f6`, antes de
   mover o caminhão, e `0x5dd817`, depois).
4. `0x5db870` (chamada com `dl=1`, `r8b=0`) vai direto ao `vt[0x310]` do 1º reboque, apaga as mangueiras
   (`0x866bf0`) e as recria pela corrente (`0x865d30`).

Como o plugin não deixa `reconectar` religar quem ele soltou, o solto (e o que vier atrás) ficava no ponto de
destino, em cima dos outros. O plugin desvia `0x5dce30` e `0x771da0`: durante o teleporte, o solto que o jogo
**mover** sai da lista de soltos e o próprio jogo o engata e refaz as mangueiras. O que não for movido (itens
1 e 2) continua solto, e assim não é puxado de longe. No quadro seguinte o plugin levanta os pés de quem
engatou e avisa as câmeras; quem foi movido e não engatou volta para a lista.

Os 16 bytes iniciais de `0x771da0` aparecem em mais uma função do exe. A conferência é no RVA fixo desta
versão, como nas demais, e não uma busca.

A rotina tem 36 chamadores, entre eles o comando `teleport/goto` do console (`0x5c71e0`, chamada em
`0x5c76e3`): outros teleportes do jogo que movam os reboques também engatam os soltos. Há caminhos que movem
e engatam fora dela (`0x5dab40`, `0x78a4d0`), sem desvio.

### Roteiro de teste no jogo

ETS2 1.62.4.2, tritrem São Pedro. Conferir no `game.log.txt` se as guardas foram instaladas. Em 01/01/2027 o
Kelvin testou e relatou que deu certo; o log da sessão mostra a articulação 2 desengatada, a linha
`teleporte: 1 de 1 reboque(s) solto(s) engatado(s) de novo` e o jogo encerrado normalmente. Os itens sem
resultado não têm registro.

| # | Passo | Esperado | Resultado |
|---|---|---|---|
| 1 | Tudo engatado, câmera 0 e Ctrl + F9 | igual a antes | |
| 2 | Soltar a articulação 2, afastar e teleportar para um lugar livre | conjunto montado, pés levantados, mangueiras ligadas; o log traz `teleporte: 1 de 1 reboque(s) solto(s) engatado(s) de novo` | ok (relato e log) |
| 3 | Manobrar em curva fechada e usar as câmeras 2 e 3 | sem queda, câmeras no conjunto inteiro | |
| 4 | Soltar a articulação 1 e teleportar | os dois reboques de trás chegam engatados | |
| 5 | Com o solto longe, teleportar para dentro de um obstáculo | se o jogo recusar, o solto continua solto, onde estava | |

## Ponteiro do jogo

| Item | 1.62.3.3 | 1.62.4.2 |
|---|---|---|
| ponteiro global do `game` | `0x3714fb0` | `0x3717168` |

Sem mudança: `game+0x31b0` (ator) → `+0x18` (caminhão) → `+0x1580` (1º reboque), lido pela câmera
(RVA `0x485fd4`–`0x486007`) antes de chamar `comprimento da cadeia`; `truck+0x14b8` (estado do engate);
`game+0x2d90` (mundo físico).

## Teste no jogo (29/12/2026)

ETS2 1.62.4.2, perfil "testes", cavalo Volvo FH e três carretas São Pedro (tritrem), com o ArarasMP e o
Trailer Sounds carregados. Feito pelo Kelvin; as linhas vêm do relato dele e do `game.log.txt`.

| O quê | Resultado |
|---|---|
| Painel dentro do jogo (Ctrl + A) | abre e comanda |
| Desengatar articulação interna | solta; pés de apoio descem |
| Câmera da tecla 2 | acompanha o que continua engatado |
| Manobrar e se afastar com o reboque solto | sem queda na versão com as guardas (cerca de 1 min entre o desengate e a saída do jogo) |
| Engatar de novo o reboque solto, câmera da tecla 3, engate do cavalo pela tecla do jogo, save/load, entrega de carga | relato do Kelvin, mais tarde no mesmo dia: testados e funcionando (sem log conferido) |
