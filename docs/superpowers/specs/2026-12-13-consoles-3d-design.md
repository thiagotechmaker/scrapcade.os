# Tela de consoles com miniaturas 3D

Versão: v0.23.0-beta. Escrito e aprovado pelo usuário em 13/12/2026, só para o PC.

## Para que serve

Hoje o menu abre direto no carrossel com todos os jogos misturados. Para ver um console só, a pessoa aperta LB/RB e passa pelas listas uma por uma, lendo um nome pequeno no alto da tela. Com 52 consoles no catálogo, mais as coleções, o caminho fica comprido e não mostra de cara o que tem no aparelho.

O pedido (13/12/2026): organizar os jogos por console, com cada console aparecendo como uma miniatura 3D dele. Numa prévia interativa o usuário comparou dois jeitos e escolheu **consoles primeiro**: o menu abre numa fileira de miniaturas, a pessoa escolhe o console e só então vê os jogos dele.

## Objetivos

1. A tela inicial passa a ser a fileira de miniaturas, com um item para cada lista que o LB/RB percorre hoje: Todos, Continuar jogando, Favoritos, Mais jogados, cada coleção e cada console com jogos.
2. A num item abre os jogos dele no carrossel de capas que já existe. B volta para a fileira, no mesmo item.
3. Cada console é reconhecido pela forma e pela cor da miniatura.
4. Funciona em qualquer PC em que o ScrapCade roda hoje, inclusive sem aceleração de vídeo e no 32 bits.

## Fora do escopo

- **iChroma** (Java, Android 2.3): esta versão é só para o PC (confirmado pelo usuário em 13/12/2026).
- Carregar modelos de arquivo (.obj, .gltf), texturas ou um editor de modelos.
- Miniatura por jogo: as capas continuam como estão.
- Mudar o carrossel de capas, os painéis ou a abertura dos jogos.

## O que seria um fracasso, mesmo funcionando

- O menu ficar menos liso. A meta do projeto é o menu sempre a 60 quadros por segundo e o boot rápido.
- Logotipo, nome de marca ou arte de terceiros nas miniaturas. Só forma e cor; os nomes continuam como texto nas barras.
- O PC esquentar ou gastar bateria por causa da miniatura girando com o menu parado.
- Sumir um atalho de hoje: Start = Continuar jogando, Select = painel, X = favorito, Y = detalhes, LB/RB = trocar de lista.
- Quem ainda não tem jogos cair numa tela vazia sem explicação.

## Como é hoje (o que a mudança toca)

Tudo em `external/package/scrapcade/src/scrapcade.cpp`, salvo onde indicado.

- O menu usa SDL2 com o `SDL_Renderer` 2D, sem OpenGL próprio. Triângulos com cor por vértice saem por `quad()` (`SDL_RenderGeometry`).
- O laço principal só desenha quando algo muda (`any || animating || backdropFading || toastOn || ...` chama `render()`; senão `SDL_Delay(30)`).
- `buildFilters()` monta `filters`: Todos (`F_ALL`), Continuar jogando (`F_REC`), Favoritos (`F_FAV`), Mais jogados (`F_TOP`), as coleções (`F_COL` + nome, em ordem alfabética) e os consoles na ordem do catálogo. Só entram consoles com jogos, a não ser com a opção "consoles vazios" (pref `vazios`). `filterName()` dá o nome de cada lista.
- `applyFilter()` monta `view` (os jogos da lista). `nextFilter()` troca de lista no LB/RB (Q/E e PageUp/PageDown no teclado).
- `render()` desenha o fundo do tema na cor do console (misturando os vizinhos durante o giro, menos no tema Aurora), o fundo do jogo, as capas (`drawCover`, com reflexo feito por `quad()` com transparência), `topBar`, `titleBar`, `hintBar` e os painéis. Sem nenhum jogo, `drawEmpty()`.
- Abrir um jogo troca o processo (`restartMenu`, depois o `tos-jogar`); ao voltar, o menu é um processo novo e acha o jogo por `prefs["ultimo"]`.
- Start chama `trocaRapida()` (Continuar jogando, e de novo volta para Todos). Select chama `openSystem()`. B só fecha os detalhes.
- `catalogo.h`: 52 sistemas em `struct Sys {id, logo, name, emu, color, exts}`; só 9 têm logo branco.
- Desempenho: `medirDesempenho()` dá 0 (leve), 1 (médio) ou 2 (forte), guardado na pref `desempenho` e trocável no painel.
- Animações: pref `anim`, normal (200 ms) ou rápida (130 ms), em `ANIM_MS`.
- Textos em português e inglês por `traduz()` e `Idioma::carregar()`.
- Bateria: `tests/testar.sh` anda pelo menu com teclas (o trecho do carrossel, dos filtros, do favorito, dos detalhes, da coleção e de abrir um jogo) e compara as telas com `tests/referencias` (`tests/conferir.py`, diferença média aceita de 9%). As opções do painel são achadas pela posição (`opt N`).

## Jeitos considerados

1. **Desenho pelo processador (escolhido).** O menu calcula a miniatura numa imagem própria (triângulos com profundidade, luz fixa, uma cor por face) e a manda pronta como textura. Fica igual em qualquer PC, com ou sem placa de vídeo, nítido em qualquer resolução, e os modelos ficam descritos no próprio código, sem arquivos de fora. O custo é processador: só a miniatura do meio é redesenhada a cada quadro, e as dos lados ficam guardadas prontas. A prévia que o usuário aprovou foi feita assim. Escolha minha: o usuário deixou o "como" comigo.
2. **Triângulos pela placa de vídeo** (`SDL_RenderGeometry`). Gasta menos processador, mas o `SDL_Renderer` não sabe o que está na frente do quê: botões e entradas pequenas somem ou piscam conforme o ângulo. E num PC sem aceleração o SDL desenha pelo processador do mesmo jeito. Descartado.
3. **Miniaturas pré-desenhadas** (tiras de quadros girando, geradas na compilação). Levíssimo para o menu, mas ocupa espaço no .iso, fica borrado numa TV 4K e qualquer ajuste pede gerar tudo de novo. Descartado para o PC; pode servir de ponte para o iChroma no futuro.

## Como funciona para quem usa

### A fileira (tela inicial)

```
 SUPER NINTENDO │ Snes9x        LB  Consoles (11)  RB        perfil  04:00
 ─────────────────────────────────────────────────────────────────────────
                                ┌──────────┐
     ▢▢           ▣▣▣           │  gira    │           ▣▣           ▢▢
   (pedestal)  (pedestal)       └──────────┘        (pedestal)   (pedestal)
                          pedestal com borda verde
                            (reflexo apagando)
 ─────────────────────────── Super Nintendo ──────────────────────────────
                                14 jogos
  ✚ escolher    Ⓐ ver jogos    LB RB pular    Start continuar    ⧉ sistema
```

- ◀ ▶ (direcional, analógico ou setas): anda pela fileira, com repetição ao segurar, como no carrossel. A fileira dá a volta, como o carrossel; com poucos itens não repete nenhum.
- LB/RB: pula 5 itens.
- A: abre os jogos do item.
- Start: abre Continuar jogando, como hoje.
- Select: painel Sistema, como hoje.
- B, X e Y não fazem nada na fileira.
- Os sons de andar, confirmar e voltar são os mesmos do carrossel.

A ordem é a mesma da troca por LB/RB de hoje: Todos, Continuar jogando, Favoritos, Mais jogados, coleções e consoles. A fileira acompanha a lista: se um item aparece ou some enquanto ela está na tela (o primeiro favorito, uma coleção nova, um console que chega pelo organizador), a seleção continua no mesmo item. Se o item selecionado some, a seleção vai para o vizinho da esquerda.

### Os jogos de um item

- É o carrossel de capas de hoje, com a lista daquele item. A barra de cima fica como hoje.
- B fecha os detalhes, se estiverem abertos; senão volta para a fileira no mesmo item.
- LB/RB vai para o item vizinho, na mesma ordem da fileira. Ao voltar com B, a fileira está nesse item novo.
- A, X, Y e Select fazem o mesmo de hoje. Start em Continuar jogando volta para a fileira (no item Continuar jogando).
- Ao abrir uma lista, o carrossel vai para o último jogo escolhido nela enquanto o menu estiver aberto. Se não houver, para no `prefs["ultimo"]` se ele estiver na lista. Se também não, no primeiro jogo.
- A troca entre a fileira e a lista tem um esmaecer curto, de uns 250 ms.

### Ao ligar e ao voltar de um jogo

- **PC ligado agora:** a tela de perfis vem antes, como hoje. Depois, a fileira, parada no console do último jogo aberto (o sistema de `prefs["ultimo"]`). Se nenhum jogo foi aberto ainda, no primeiro item.
- **Voltando de um jogo:** volta para a lista de onde o jogo foi aberto, no mesmo jogo, como hoje. Para saber a diferença, o menu marca a lista aberta antes de abrir o jogo num arquivo em `/tmp`, que some a cada boot.

### Sem jogos e consoles vazios

- Sem nenhum jogo: `drawEmpty()`, como hoje, no lugar da fileira.
- Com a opção "consoles vazios" ligada, os consoles sem jogo aparecem apagados (uns 55% do brilho), com "nenhum jogo ainda" na barra de título. A abre a lista vazia com a ajuda de hoje.

### Opção "Tela inicial"

No painel, seção APARÊNCIA: "Tela inicial: ‹ Consoles ›" ou "‹ Todos os jogos ›". Sai de fábrica em Consoles.

- **Todos os jogos:** o menu fica exatamente como até a v0.22 (carrossel Todos, LB/RB troca de lista, B só fecha os detalhes). A fileira não aparece.
- Trocar a opção vale na hora: indo para Todos os jogos, abre o carrossel Todos; voltando para Consoles, abre a fileira.
- Texto de ajuda: "Consoles: o menu abre na fileira de consoles, e o A mostra os jogos de cada um. Todos os jogos: abre direto no carrossel com tudo, como até a v0.22."

## As miniaturas

### Visual

- Cada item fica num pedestal redondo escuro, com a borda na cor do item. O selecionado ganha a borda verde (a mesma cor da moldura da capa selecionada) e um brilho suave.
- Embaixo de cada pedestal, um reflexo apagando, como o das capas: de uns 38% de opacidade até sumir, em cerca de um quarto da altura.
- **Item do meio:** tamanho cheio, câmera um pouco de cima (uns 22°), girando devagar em volta do eixo vertical (uns 0,7 radiano por segundo, uma volta em 9 s).
- **Itens dos lados:** uns 62% do tamanho, parados, virados uns 0,5 radiano para o centro e um pouco mais escuros, como as capas dos lados.
- **Ao andar:** a fileira desliza com o mesmo tempo e a mesma curva do carrossel (`ANIM_MS`). O item que chega ao centro vira de frente e começa a girar.
- **Posições:** o mesmo espaçamento das capas, adaptado à largura da miniatura, centrado entre a barra de cima e a barra de título.
- **Fundo:** o fundo do tema na cor do item selecionado, misturando com os vizinhos durante o deslize (menos no Aurora), como hoje. Sem fundo de jogo na fileira.
- **Cores dos itens especiais:** Todos no azul padrão (`0xFF2B68C8`), Continuar jogando verde-água, Favoritos dourado, Mais jogados laranja, coleções em cinza neutro.
- **Tema 8 bits:** a miniatura é desenhada em um quarto da resolução e ampliada sem suavizar, para ficar pixelada.

### Formas

Os modelos são montados no código a partir de peças simples (caixa, cilindro, prisma, estrela, esfera). Cada face tem uma cor e pode ser "acesa" (tela, luz), sem sombra.

| Item | Forma |
|---|---|
| Todos | caixote de madeira com cartuchos e um disco |
| Continuar jogando | TV de tubo com o sinal de play na tela |
| Favoritos | estrela dourada num suporte |
| Mais jogados | troféu |
| Cada coleção | caixa de papelão aberta com cartuchos |

**Forma própria (12 sistemas):** NES, Super Nintendo, Nintendo 64, Game Boy e Game Boy Color (mesma forma, cada um na sua cor), Game Boy Advance, Mega Drive, PlayStation, PlayStation 2, GameCube, Fliperama (gabinete) e Neo Geo.

**Forma da família, na cor de cada console (40 sistemas):**

| Família | Sistemas |
|---|---|
| Console de cartucho | Master System, SG-1000, 32X, PC Engine, Atari 2600, Atari 5200, Atari 7800, Atari Jaguar, ColecoVision, Intellivision, Odyssey², Vectrex, Virtual Boy |
| Console de disco | Sega CD, Sega Saturn, Dreamcast, 3DO, Neo Geo CD, PlayStation 3, Xbox, Wii |
| Portátil deitado | Game Gear, Atari Lynx, Neo Geo Pocket, WonderSwan, PSP |
| Portátil dobrável | Nintendo DS, Nintendo 3DS |
| Computador | PC (DOS), MSX, Commodore 64, Amiga, Atari ST |
| Caixa de jogo de PC | ScummVM, RPG Maker, Doom, Quake, Cave Story, Half-Life, Ports |

- Um campo novo no catálogo diz a forma de cada sistema. Um sistema novo sem esse campo usa a família "console de cartucho".
- Trocar uma família por forma própria depois é só acrescentar o modelo daquele console, sem mexer no resto.
- Nenhum modelo leva logotipo, nome de marca ou desenho copiado de alguém.

### Como são desenhadas

- Modelos e desenho ficam num arquivo próprio (por exemplo `miniaturas.h`), para o `scrapcade.cpp` não crescer muito.
- **Desenho:** triângulos com profundidade por pixel (z-buffer), faces de costas descartadas pela normal, uma cor por face. Luz fixa vindo de cima, à esquerda e da frente, com luz ambiente mais luz direta. Faces acesas ignoram a luz.
- **Câmera:** perspectiva, um pouco de cima. Cada modelo é encaixado numa caixa de tamanho fixo e posto sobre o pedestal. O pedestal entra no mesmo desenho, com a mesma profundidade e a mesma luz.
- **Textura:** cada item visível vira uma textura ARGB8888 do tamanho do seu espaço na tela (proporcional a `G.u`), para ficar nítida em 720p, 1080p e 4K.
- **Bordas sem serrilhado** em 1080p. O método fica com quem constrói (por exemplo, desenhar no dobro do tamanho e reduzir).
- **Cache:** os itens dos lados são desenhados uma vez por tamanho, ângulo e seleção, e guardados. Só o do meio é redesenhado a cada quadro, enquanto vira ou gira. O cache é limpo quando muda o tema ou a resolução.

### Desempenho

- **Meta:** a miniatura do meio leva até uns 4 ms por quadro em 1080p num PC médio, e o menu continua a 60 quadros onde o carrossel já chega a isso.
- **PC leve:** a miniatura não gira sozinha; fica parada em três quartos (frente e lado). Ainda vira de frente, animada, quando chega ao centro.
- **Giro parado:** o giro para com qualquer painel ou janela aberta por cima, com a proteção de tela, com o menu de energia e enquanto um jogo está abrindo.
- **Laço principal:** passa a pedir desenho contínuo enquanto a miniatura gira, no ritmo da tela (até 60 por segundo). Fora disso, continua desenhando só quando algo muda.
- **Ao abrir o menu:** montar os modelos não pode atrasar o boot de forma perceptível (menos de 50 ms num PC médio). As texturas são criadas só quando o item aparece.
- **Medição:** o uso de processador do menu parado na fileira (perfil médio e leve) vai para o resumo da bateria.

## Barras e textos

- **Barra de cima, na fileira:**
  - À esquerda, o logo ou nome e o emulador do console selecionado, como hoje. Nos itens especiais e nas coleções, só o nome.
  - No meio, "LB  Consoles (N)  RB", com N = quantos consoles estão na fileira, sem contar especiais e coleções.
  - À direita, como hoje.
- **Barra de título, na fileira:** o nome do item e, embaixo, "14 jogos", "1 jogo" ou "nenhum jogo ainda". Nomes compridos de coleção são cortados como hoje.
- **Barra de dicas:**
  - Na fileira: escolher, ver jogos, pular (LB/RB), continuar (Start, só se houver o que continuar) e sistema.
  - Na lista: como hoje, com o B escrito "consoles" e o LB/RB escrito "outro console".
- **Idiomas:** todo texto novo em português e inglês, pelo mecanismo de hoje.

## Testes e documentação

- **Bateria (`tests/testar.sh`) no fluxo novo:**
  - Fileira ao ligar (`sc_consoles`), depois de andar (`sc_consoles_andou`), A num console (`sc_console_jogos`), LB/RB dentro dele (`sc_console_proximo`), B de volta (`sc_consoles_volta`) e Start (Continuar jogando).
  - Depois, os passos de hoje (favorito, detalhes, coleção, abrir um jogo) feitos de dentro de uma lista. Ao voltar do jogo, a foto mostra essa lista (`sc_voltou_do_jogo`).
  - Uma foto com "Todos os jogos" confirma a tela inicial antiga.
  - A opção nova muda os números `opt N` das opções que vêm depois dela: ajustar.
- **Fotos estáveis:** a bateria precisa fotografar a fileira parada num ângulo conhecido. Por exemplo, um interruptor só para teste, lido do ambiente como o `SCRAPCADE_OFFLINE`, que congela o giro no ângulo de descanso.
- **Referências novas:** gravar as telas que mudaram, depois de olhar cada uma, no 64 e no 32 bits (`tests/testar.sh --referencias` e `tests/testar-32.sh`).
- **Documentação:**
  - CHANGELOG, README, site (novidades e uma captura da fileira só com jogos livres), `docs/DETALHES.md` (comandos da fileira) e `docs/ROTEIRO.md` (item na v0.23).
  - Capturas novas para o README e o site.

## Decisões que tomei (o usuário pode trocar)

1. A ordem da fileira é a mesma do LB/RB de hoje (Todos primeiro). Na prévia, Continuar jogando vinha antes de Todos.
2. Ao ligar, a fileira para no console do último jogo. Ao voltar de um jogo, o menu volta para a lista de onde ele foi aberto.
3. LB/RB na fileira pula 5 itens.
4. A miniatura gira sozinha só nos PCs médios e fortes. No leve fica parada, para poupar o processador.
5. Opção "Tela inicial" no painel, de fábrica em Consoles. "Todos os jogos" deixa o menu como até a v0.22.
6. Forma própria para 12 sistemas nesta versão. Os outros 40 usam a forma da família, na cor de cada um.
7. Consoles vazios (com a opção ligada) aparecem apagados.
8. Start abre Continuar jogando de qualquer tela; Start de novo volta para a fileira.
9. No tema 8 bits, as miniaturas ficam pixeladas.

## Fica para quem construir

- A organização do código e o estado novo da tela (fileira ou lista).
- A geometria exata de cada modelo, os tamanhos, os ângulos e a luz, partindo dos valores acima.
- O método das bordas sem serrilhado e o formato do cache.
- Como marcar a lista aberta em `/tmp` e o interruptor de teste.
- O nome e o formato do campo de forma no catálogo.
