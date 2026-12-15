# Jogar do CD ou DVD físico: plano de construção

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Com um disco de jogo no leitor do PC, o item Disco aparece na frente da fileira e como primeira lista do LB/RB. O A abre o jogo direto do disco no RetroArch, com os saves de cada jogo. Um disco que não dá para jogar só mostra um aviso.

**Architecture:**
- **Lógica sem SDL, testada no PC que compila.**
  - `disco.h` reconhece o disco pelo índice de faixas e por alguns setores, sem tocar no leitor. Também decide o nome, a pasta de saves e o aviso.
  - `leitor.h` acha os leitores no `/sys` e decide quando ler (a `Vigia`). A vigia roda numa linha de execução própria.
  - `fileira.h` ganha o item `*disco:<console>`.
- **Menu.** O `scrapcade.cpp` recebe o resultado da vigia por um evento do SDL. Depois refaz as listas, mostra o aviso e passa o leitor ao `tos-jogar`. A capa vem pelo trabalhador que já baixa as capas dos outros jogos.
- **Abrir.** O `tos-jogar` troca `/dev/srN` pelo caminho `cdrom://drive<D>.cue` do RetroArch. Os saves ficam em `Discos/<jogo>`, com o nome fixo `disco.*` enquanto o jogo está fechado. As funções disso ficam em `/usr/share/tos/disco.sh`, testadas com `sh` no PC que compila.
- **Sistema.** O kernel ganha o SCSI genérico, e o PCSX ReARMed volta a ter o leitor compilado.

**Tech Stack:** C++17 (cabeçalhos sem SDL, `linux/cdrom.h`, `std::thread`), SDL2 no menu, POSIX sh (busybox ash), Buildroot, Python 3 (gerador do índice e imagens falsas), QEMU com o leitor de CD emulado (`ide1-cd0`), g++ do WSL nos testes.

**Spec:** `docs/superpowers/specs/2026-12-15-cd-dvd-fisico-design.md`

O plano parte do `dev` em `4049088` (v0.23.0-beta mais o desenho).

## Global Constraints

**Repositório e testes**
- Repositório `~/t-os` no WSL, ramo `dev`. Commit por caminho: `git -c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com commit -m "<tipo>(<área>): <assunto>" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" -- <caminhos>`. Tipos: `feat`, `fix`, `build`, `docs` e `chore`. Sem push.
- Arquivo do WSL não se edita pelo Windows. O script fica no scratchpad, sem `\r`, e roda com `wsl -d Ubuntu-24.04 -- bash <script>`.
- **Testes:**
  - `bash tests/miniaturas/rodar.sh`, sem tela.
  - `bash tests/testar-32.sh` e depois `bash tests/testar.sh`.
  - Nunca o `testar-rapido.sh`. Nunca duas QEMUs ao mesmo tempo.
- **Compilar:** `ID=$(date +%Y%m%d%H%M); TOS_BUILD_ID=$ID bash build-x86_64.sh` e `bash build-i686.sh $ID`, em segundo plano. As duas podem rodar juntas, com o mesmo ID. O pacote `scrapcade` só recompila depois de `make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/<arq> scrapcade-dirclean`.

**Sistema e vigia**
- Kernel: `CONFIG_CHR_DEV_SG=y` em `external/board/x86_64/linux-tos.fragment`, que vale para as duas compilações.
- PCSX ReARMed: `HAVE_PHYSICAL_CDROM=1`, com `deps/libretro-common/lists/dir_list.o` e `deps/libretro-common/compat/compat_strcasestr.o` no Makefile.
- **Vigia:**
  - Pergunta a cada 2 segundos com `ioctl(fd, CDROM_DRIVE_STATUS, CDSL_CURRENT)`. Com o leitor vazio, não lê nada.
  - Abre `/dev/srN` com `O_RDONLY | O_NONBLOCK | O_CLOEXEC`. O `O_CLOEXEC` evita que o emulador herde o leitor aberto.
  - Lê o índice de faixas (`CDROMREADTOCHDR`, `CDROMREADTOCENTRY`) e os setores de 2048 bytes uma vez por disco, fora da linha de execução do desenho.
- Com dois leitores com disco, vale o primeiro em número (`sr0` antes de `sr1`).

**Item e saves**
- O item `*disco:<console>` fica no índice 0 da fileira, só quando o disco é jogável.
- Abrir o disco não grava `plays|`, `quando|` nem `ultimo`. O disco não entra em Favoritos nem em coleções.
- Saves do disco em `"$SAVES/Discos/<pasta>"`. O `$SAVES` já inclui o perfil.
- Pasta e nome de save valem no exFAT da SCRAP-DADOS: sem `" * / : < > ? \ |` e sem caracteres de controle.

**Nomes, textos e o resto**
- Os nomes vêm do índice local `data/seriais.idx`. O menu não usa rede para isso.
- Baixar qualquer coisa (`.dat`, homebrew) só com o ok do usuário, com nome, origem e tamanho.
- PC sem leitor, ou com o leitor vazio: a fileira, as fotos da bateria e o tempo de abrir o menu ficam iguais.
- Texto novo vai em português no código e em inglês no `external/package/scrapcade/data/en.txt` (`português<TAB>inglês`), sem repetir chave. O menu traduz por pedaços, do maior para o menor, tudo o que desenha, inclusive nomes de jogos.
- O menu, o `tos-jogar` e o `disco.sh` não dependem do x86, para a versão ARM aproveitar. O PS2 não existe no ARM.

## Review Focus

1. **Disco que entra com algo por cima** (painel, teclado, detalhes, proteção de tela, tela de perfis do boot).
   - Esperado: só o aviso, e a seleção não pula. A proteção de tela acorda. Se a tela de perfis do boot estava aberta, a seleção vai para o Disco quando a tela inicial aparecer.
   - Testes: `irParaDisco` (Tarefa 5) e a foto `disco_ao_ligar`, que liga com o disco no leitor e passa pela tela de perfis (Tarefa 6).
2. **Leitor lento para acordar e disco riscado.**
   - Esperado: nenhum aviso de "não deu para ler" nos primeiros segundos. Na terceira falha seguida aparece um aviso só, e o leitor não é lido de novo (sem barulho).
   - Testes: os casos da `Vigia` (Tarefa 4).
3. **Nome de jogo que o exFAT não aceita, nome longo ou com ponto no fim.**
   - Esperado: a pasta de saves é válida e é sempre a mesma para o mesmo jogo.
   - Testes: `pastaSaves` (Tarefa 2) e `disco_pasta` (Tarefa 7).
4. **Leitor que muda de número e sobras de save.** O número muda quando um pen drive é ligado antes ou quando o `sg` passa de 9. As sobras `drive<N>.*` ficam de um desligamento no meio do jogo.
   - Esperado: o save do jogo volta.
   - Testes: `tests/teste-disco-saves.sh` (Tarefa 7).
5. **Disco tirado no meio da leitura, ou com a lista do disco aberta no carrossel.**
   - Esperado: nenhum item de disco que já saiu, e o carrossel volta para Todos.
   - Testes: a `Vigia` com a leitura falhando e o leitor vazio no passo seguinte (Tarefa 4), e a foto `disco_saiu_lista` (Tarefa 6).

## Pontos que esperam o usuário

- **Tarefa 3:** ok para baixar os quatro `.dat` do libretro-database (8,7 MB ao todo).
- **Tarefa 9:**
  - Se ele tem leitor de CD ou DVD e quais discos.
  - Ok para usar a BIOS de PS2 dele só dentro da imagem de teste.
  - Ok para baixar homebrew.

---

### Task 1: Leitor no kernel e o PCSX ReARMed lendo disco

**Files:**
- Modify: `external/board/x86_64/linux-tos.fragment`
- Create: `external/package/libretro-pcsx/0001-leitor-de-cd-compila-dir-list-e-strcasestr.patch`
- Modify: `external/package/libretro-pcsx/libretro-pcsx.mk`

**Interfaces:**
- Produces: um `/dev/sgN` para cada leitor (64 e 32 bits) e um `pcsx_rearmed_libretro.so` que abre `cdrom://drive<D>.cue`.

- [ ] **Step 1: Ver o estado de hoje falhar**

Run (em `~/t-os`):
```bash
grep -h '^CONFIG_CHR_DEV_SG=y' output/x86_64/build/linux-*/.config output/i686/build/linux-*/.config | wc -l
for b in x86_64 i686; do grep -c 'cdrom://' output/$b/target/usr/lib/libretro/pcsx_rearmed_libretro.so; done
```
Expected: `0`, depois `0` e `0`.

- [ ] **Step 2: Ligar o SCSI genérico**

Em `linux-tos.fragment`, logo depois de `CONFIG_BLK_DEV_SR=y`, entra a linha `CONFIG_CHR_DEV_SG=y`. O comentário diz que o leitor de disco do RetroArch só fala com `/dev/sgN`.

- [ ] **Step 3: Patch do Makefile do PCSX ReARMed**

O patch é feito sobre o código do commit `7b0e8f8fadfbce3d170d195b9d9eecaabfa08c8e`, já extraído em `output/x86_64/build/libretro-pcsx-7b0e8f8*/`.
- Ache o bloco com `grep -n HAVE_PHYSICAL_CDROM Makefile*`. Nesse bloco, a lista de objetos ganha `deps/libretro-common/lists/dir_list.o` e `deps/libretro-common/compat/compat_strcasestr.o`.
- O patch sai do `diff -u` entre uma cópia limpa e a editada, no formato do `git format-patch` (`From`, `Subject`, `Signed-off-by`, caminhos `a/` e `b/`).

- [ ] **Step 4: Voltar o leitor no pacote**

Em `libretro-pcsx.mk`, use `HAVE_PHYSICAL_CDROM=1`. O comentário novo diz que o leitor de CD físico precisa de duas funções do libretro-common que o Makefile não compilava, e que o patch 0001 as acrescenta.

- [ ] **Step 5: Compilar as duas**

```bash
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/x86_64 linux-dirclean libretro-pcsx-dirclean
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/i686 linux-dirclean libretro-pcsx-dirclean
ID=$(date +%Y%m%d%H%M); TOS_BUILD_ID=$ID bash build-x86_64.sh   # em segundo plano
bash build-i686.sh $ID                                           # em segundo plano, junto
```
Expected: `EXIT=0` no fim dos dois `build.log`.

- [ ] **Step 6: Conferir**

```bash
grep -h '^CONFIG_CHR_DEV_SG=y' output/x86_64/build/linux-*/.config output/i686/build/linux-*/.config | wc -l
for b in x86_64 i686; do f=output/$b/target/usr/lib/libretro/pcsx_rearmed_libretro.so
  echo "$b $(grep -c 'cdrom://' $f) $(readelf -W --dyn-syms $f | grep -cE ' UND .*(dir_list_new|compat_strcasestr)')"; done
/usr/bin/python3 tests/conferir-bibliotecas.py output/x86_64/target && /usr/bin/python3 tests/conferir-bibliotecas.py output/i686/target
```
Expected: `2`. Depois `x86_64 N 0` e `i686 N 0`, com N maior que 0. As duas conferências saem com 0. Se uma delas acusar outro símbolo do libretro-common faltando no PCSX, o arquivo dele entra no mesmo patch.

- [ ] **Step 7: Commit**

`build(sistema): leitor de CD e DVD no kernel e no PCSX ReARMed`, com os três caminhos.

---

### Task 2: Reconhecer o disco (`disco.h`)

**Files:**
- Create: `external/package/scrapcade/src/disco.h`
- Create: `tests/miniaturas/teste_disco.cpp`
- Modify: `external/package/scrapcade/data/en.txt`

**Interfaces:**
- Consumes: `titleOf(base)`, `SYSTEMS` e `Sys::name`, do `catalogo.h`.
- Produces: tudo `inline` em `namespace Disco`, sem SDL:
```cpp
using Setor = std::array<uint8_t, 2048>;
using LerSetor = std::function<bool(uint32_t lba, Setor &s)>;     // false: o setor nao leu
struct Faixa { int numero; bool dados; uint32_t inicio; };          // inicio: LBA
struct Toc { std::vector<Faixa> faixas; uint32_t fim = 0; };        // fim: LBA do lead-out
struct Info {
    std::string console;    // "psx" "ps2" "segacd" "saturn" "3do" "neogeocd" "pcengine" "dreamcast"; "" se nao e jogo
    std::string problema;   // "" (jogo), "musica", "filme", "ilegivel", "desconhecido"
    std::string codigo, titulo, volume, marca, nome;   // nome: do indice de codigos (o vigia preenche)
};
struct Boot { bool ps2 = false; std::string codigo; };
Boot lerSystemCnf(const std::string &texto);
std::string marcaToc(const Toc &toc);
Info reconhecer(const Toc &toc, const LerSetor &ler);
std::string procurarNome(std::istream &indice, const std::string &console, const std::string &codigo);
constexpr bool PS2_PELO_LEITOR = false;               // a Tarefa 9 decide
std::string nucleo(const std::string &console);       // "" se o console nao joga pelo leitor
std::string tituloItem(const Info &i);
std::string pastaSaves(const Info &i);
struct Aviso { bool jogavel; std::string texto; uint32_t ms; };
// soNo64: o console so existe no ScrapCade OS de 64 bits e este e o de 32
Aviso avaliar(const Info &i, const std::function<bool(const std::string &nucleo)> &temNucleo, bool soNo64);
```

**Onde ler cada coisa.** Os setores têm 2048 bytes. O LBA absoluto é o início da faixa mais a posição. Texto de cabeçalho sai sem espaços nem bytes zero nas pontas.

| O quê | Onde |
|---|---|
| ISO9660 | Descritor no setor 16 da 1ª faixa de dados: byte 0 = 1 e `CD001` em 1. Sistema em 8 (32 bytes), volume em 40 (32), registro da raiz em 156. |
| Registro de diretório | Tamanho em +0 (0 = vai para o próximo setor). Início em LE32 em +2 (LBA do disco), tamanho em LE32 em +10, flags em +25 (2 = pasta), tamanho do nome em +32 e nome em +33. A comparação ignora maiúsculas e o `;1`. |
| Sega CD | No setor 0: `SEGADISCSYSTEM  ` em 0. Título em 0x150 (48 bytes; se vazio, 0x120). Código = bytes 0x183 a 0x18A (`GM MK-4407 -00` vira `MK-4407`). |
| Saturn | No setor 0: `SEGA SEGASATURN ` em 0. Código em 0x20 (10 bytes), título em 0x60 (112). |
| 3DO | No setor 0: `01 5A 5A 5A 5A 5A 01` em 0. O rótulo em 0x28 (32 bytes) vai para `volume`. |
| PC Engine CD | O teste do Mednafen (`TestMagicCD`): o setor 0 da 1ª faixa de dados começa com `82 B1 82 CC 83 76 83 8D 83 4F 83 89 83 80 82 CC 92 98 8D EC 8C A0 82 CD 8A 94 8E AE 89 EF 8E D0` ("このプログラムの著作権は株式会社" em Shift-JIS). Ou, nos discos Games Express, a faixa 1 é de dados e o setor 16 tem `HACKER CD ROM SYSTEM` em 8. O Beetle PCE Fast daqui não tem esse teste; um PC Engine CD de verdade na Tarefa 9 confirma. |
| Dreamcast | O setor 0 de qualquer faixa de dados começa com `SEGA SEGAKATANA `. |

**Ordem das regras** (a do desenho, mais o CD Extra):
1. Nenhuma faixa de dados: `musica`.
2. O setor 0 da 1ª faixa de dados não lê: `ilegivel`. Se lê, testar Sega CD, Saturn e 3DO por esse setor.
3. ISO9660 com sistema `PLAYSTATION`: ler o `SYSTEM.CNF` da raiz com `lerSystemCnf` (dá `ps2` ou `psx`; sem o arquivo, `psx`). Raiz com `IPL.TXT`: `neogeocd`. Raiz com a pasta `VIDEO_TS`: `filme`. Nada disso, ou o descritor não lê: segue para a regra 4.
4. PC Engine CD, e depois Dreamcast.
5. Primeira faixa de áudio: `musica` (o CD Extra é música com dados no fim). O resto: `desconhecido`.

O `volume` vem do ISO9660 quando existe. Sempre `marca = marcaToc(toc)`.

**As outras funções:**
- **`marcaToc`:** FNV-1a de 32 bits sobre cada faixa (número em 1 byte, dados em 1 byte, início em 4 bytes LE) e depois o `fim` (4 bytes LE). Sai em 8 dígitos hexadecimais minúsculos.
- **`lerSystemCnf`:**
  - Usa a linha `BOOT2` (ps2) ou `BOOT` (psx): a chave antes do `=`, em qualquer caixa, com ou sem espaços em volta.
  - O arquivo é o trecho depois do último `\` ou `:` e antes do `;`. Sai o `.`, o `_` vira `-` e tudo fica em maiúsculas.
  - O código só vale se ficar `AAAA-NNNNN`. Senão, `codigo` fica vazio.
- **`procurarNome`:** linhas `console<TAB>CODIGO<TAB>nome`. O código é comparado em maiúsculas. Devolve o nome da primeira linha que bate, ou `""`.
- **`nucleo`:** `psx`→`pcsx_rearmed`, `segacd`→`genesis_plus_gx`, `pcengine`→`mednafen_pce_fast`, `saturn`→`mednafen_saturn`, `3do`→`opera`, `neogeocd`→`neocd`. `ps2`→`pcsx2` só com `PS2_PELO_LEITOR`. Os outros dão `""`.
- **`tituloItem`:** `titleOf(nome)` quando há nome. Senão, `"Disco de " + <Sys::name do console>`.
- **`pastaSaves`:**
  - É o nome sem os trechos ` (Disc N)`. Sem nome, o código. Sem código, `volume + " " + marca`, ou `"disco " + marca` sem volume.
  - Depois, `" * / : < > ? \ |` e os bytes abaixo de 0x20 viram `_`, e saem os espaços e pontos das pontas.
  - Corta em 120 bytes, sem partir um caractere UTF-8. Se ficar vazio, vira `"disco " + marca`.

**`avaliar`.** Textos exatos; `<c>` é o `Sys::name` do console. As linhas valem de cima para baixo.

| Caso | jogavel | texto | ms |
|---|---|---|---|
| `musica` | não | `CD de música no leitor: o ScrapCade não toca CDs de música.` | 6000 |
| `filme` | não | `DVD de filme no leitor: o ScrapCade não toca filmes.` | 6000 |
| `ilegivel` | não | `Não deu para ler esse disco. O leitor do PC não lê GameCube, Wii, Xbox nem Dreamcast: copie esses jogos como arquivo.` | 6000 |
| `desconhecido` | não | `Esse disco não é um jogo que o ScrapCade conhece.` | 6000 |
| o núcleo do disco existe (`nucleo()` não vazio e `temNucleo`) | sim | `tituloItem(i) + " no leitor"` | 4000 |
| sem o núcleo do disco, com `soNo64` | não | `Disco de <c> só roda no ScrapCade OS de 64 bits.` | 6000 |
| sem o núcleo do disco, nos outros casos (Dreamcast, PS2 sem o experimento, Sega CD no 32 bits, console que não passou no teste) | não | `Disco de <c> por enquanto só por arquivo: copie o jogo para o ScrapCade.` | 6000 |

- [ ] **Step 1: Escrever o teste**

`tests/miniaturas/teste_disco.cpp` (o `rodar.sh` já pega todo `teste_*.cpp`):
```cpp
// Reconhecer o disco do leitor (disco.h) com setores montados no proprio teste, sem leitor.
#include "teste.h"
#include "disco.h"
#include <algorithm>
#include <map>
#include <sstream>
using namespace Disco;

struct Falso {   // disco do teste: setores de 2048 bytes; setor que nao foi escrito nao le
    std::map<uint32_t, Setor> s;
    void poe(uint32_t lba, size_t pos, const std::string &b) {
        Setor &x = s[lba];   // setor novo nasce zerado
        std::copy(b.begin(), b.end(), x.begin() + pos);
    }
    static std::string le32(uint32_t v) { return {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; }
    static std::string registro(const std::string &nome, uint32_t lba, uint32_t tam, bool pasta) {
        std::string r(33, '\0');
        r += nome;
        if (r.size() % 2) r += '\0';
        r[0] = char(r.size());
        r.replace(2, 4, le32(lba));
        r.replace(10, 4, le32(tam));
        r[25] = pasta ? 2 : 0;
        r[32] = char(nome.size());
        return r;
    }
    // ISO9660 de uma faixa que comeca em base: descritor em base+16, raiz em base+18, arquivos de base+19 em diante
    // (inicios em LBA do disco). Nome terminado em "/" e pasta.
    void iso(uint32_t base, const std::string &sistema, const std::string &volume,
             const std::vector<std::pair<std::string, std::string>> &raiz) {
        auto campo = [](std::string t) { t.resize(32, ' '); return t; };
        const std::string ponto(1, '\0'), pontoPonto(1, '\1');
        poe(base, 0, ponto);
        poe(base + 16, 0, "\x01" "CD001" "\x01");
        poe(base + 16, 8, campo(sistema));
        poe(base + 16, 40, campo(volume));
        poe(base + 16, 156, registro(ponto, base + 18, 2048, true));
        std::string dir = registro(ponto, base + 18, 2048, true) + registro(pontoPonto, base + 18, 2048, true);
        uint32_t k = base + 19;
        for (auto &[nome, dado] : raiz) {
            bool pasta = nome.back() == '/';
            dir += registro(pasta ? nome.substr(0, nome.size() - 1) : nome, k, uint32_t(dado.size()), pasta);
            poe(k++, 0, dado.empty() ? ponto : dado);
        }
        poe(base + 18, 0, dir);
    }
    LerSetor ler() const {
        return [this](uint32_t lba, Setor &x) {
            auto it = s.find(lba);
            if (it == s.end()) return false;
            x = it->second;
            return true;
        };
    }
};
static Toc umaFaixa() { return {{{1, true, 0}}, 2000}; }
static std::string cnf(const std::string &boot) { return boot + "\r\nTCB = 4\r\n"; }
static const char *PCE = "\x82\xB1\x82\xCC\x83\x76\x83\x8D\x83\x4F\x83\x89\x83\x80\x82\xCC"
                         "\x92\x98\x8D\xEC\x8C\xA0\x82\xCD\x8A\x94\x8E\xAE\x89\xEF\x8E\xD0";

int main() {
    // lerSystemCnf
    auto b = lerSystemCnf("BOOT = cdrom:\\SLUS_005.94;1\r\nTCB = 4\r\n"); CHECK(!b.ps2 && b.codigo == "SLUS-00594");
    b = lerSystemCnf("BOOT2 = cdrom0:\\SLUS_200.62;1\nVER = 1.00\n");    CHECK(b.ps2 && b.codigo == "SLUS-20062");
    b = lerSystemCnf("boot=cdrom:\\\\sces_003.44;1");                     CHECK(!b.ps2 && b.codigo == "SCES-00344");
    b = lerSystemCnf("BOOT = cdrom:SLPS_012.34;1");                       CHECK(b.codigo == "SLPS-01234");
    b = lerSystemCnf("BOOT = cdrom:\\EXE\\MAIN.EXE;1");                   CHECK(!b.ps2 && b.codigo.empty());
    b = lerSystemCnf("");                                                  CHECK(!b.ps2 && b.codigo.empty());
    // marcaToc
    Toc t1{{{1, true, 0}, {2, false, 15000}}, 30000}, t2 = t1; t2.faixas[1].inicio = 15001;
    CHECK(marcaToc(t1) == marcaToc(t1)); CHECK(marcaToc(t1) != marcaToc(t2));
    CHECK(marcaToc(t1).size() == 8 && marcaToc(t1).find_first_not_of("0123456789abcdef") == std::string::npos);
    // reconhecer
    Falso nada;
    Info i = reconhecer({{{1, false, 0}, {2, false, 20000}}, 40000}, nada.ler());
    CHECK(i.problema == "musica" && i.console.empty() && i.marca.size() == 8);
    Falso ps1; ps1.iso(0, "PLAYSTATION", "TESTE", {{"SYSTEM.CNF;1", cnf("BOOT = cdrom:\\SLUS_005.94;1")}});
    i = reconhecer(umaFaixa(), ps1.ler()); CHECK(i.console == "psx" && i.codigo == "SLUS-00594" && i.volume == "TESTE" && i.problema.empty());
    Falso ps1b; ps1b.iso(0, "PLAYSTATION", "SEMCNF", {{"MAIN.EXE;1", "x"}});
    i = reconhecer(umaFaixa(), ps1b.ler()); CHECK(i.console == "psx" && i.codigo.empty());
    Falso ps2; ps2.iso(0, "PLAYSTATION", "DVD", {{"SYSTEM.CNF;1", cnf("BOOT2 = cdrom0:\\SLUS_200.62;1")}});
    i = reconhecer(umaFaixa(), ps2.ler()); CHECK(i.console == "ps2" && i.codigo == "SLUS-20062");
    Falso scd; scd.poe(0, 0, "SEGADISCSYSTEM  "); scd.poe(0, 0x150, "SONIC THE HEDGEHOG CD"); scd.poe(0, 0x180, "GM MK-4407 -00");
    i = reconhecer(umaFaixa(), scd.ler()); CHECK(i.console == "segacd" && i.codigo == "MK-4407" && i.titulo == "SONIC THE HEDGEHOG CD");
    Falso sat; sat.poe(0, 0, "SEGA SEGASATURN "); sat.poe(0, 0x20, "MK-81009  "); sat.poe(0, 0x60, "SONIC JAM");
    i = reconhecer(umaFaixa(), sat.ler()); CHECK(i.console == "saturn" && i.codigo == "MK-81009" && i.titulo == "SONIC JAM");
    Falso opera; opera.poe(0, 0, "\x01\x5A\x5A\x5A\x5A\x5A\x01"); opera.poe(0, 0x28, "CD-ROM");
    i = reconhecer(umaFaixa(), opera.ler()); CHECK(i.console == "3do" && i.volume == "CD-ROM");
    Falso ngcd; ngcd.iso(0, "", "NEOGEO", {{"IPL.TXT;1", "PRG.PRG,0,0\r\n"}});
    i = reconhecer(umaFaixa(), ngcd.ler()); CHECK(i.console == "neogeocd" && i.volume == "NEOGEO");
    Falso dvd; dvd.iso(0, "", "FILME", {{"VIDEO_TS/", ""}, {"AUDIO_TS/", ""}});
    i = reconhecer(umaFaixa(), dvd.ler()); CHECK(i.problema == "filme" && i.console.empty());
    Toc tp{{{1, false, 0}, {2, true, 3000}, {3, false, 90000}}, 120000};
    Falso pce; pce.poe(3000, 0, PCE);
    i = reconhecer(tp, pce.ler()); CHECK(i.console == "pcengine");
    Falso ge; ge.poe(0, 0, "x"); ge.poe(16, 8, "HACKER CD ROM SYSTEM");   // Games Express
    i = reconhecer(umaFaixa(), ge.ler()); CHECK(i.console == "pcengine");
    Falso extra; extra.iso(150000, "LINUX", "EXTRAS", {{"LEIAME.TXT;1", "x"}});
    i = reconhecer({{{1, false, 0}, {2, false, 20000}, {3, true, 150000}}, 160000}, extra.ler()); CHECK(i.problema == "musica");
    Falso dc; dc.poe(11702, 0, "SEGA SEGAKATANA SEGA ENTERPRISES");
    i = reconhecer({{{1, false, 0}, {2, true, 11702}}, 20000}, dc.ler()); CHECK(i.console == "dreamcast");
    i = reconhecer(umaFaixa(), nada.ler()); CHECK(i.problema == "ilegivel");
    Falso pc; pc.iso(0, "LINUX", "DADOS", {{"LEIAME.TXT;1", "x"}});
    i = reconhecer(umaFaixa(), pc.ler()); CHECK(i.problema == "desconhecido");
    // procurarNome
    std::istringstream idx("psx\tSCUS-94163\tFinal Fantasy VII (USA) (Disc 1)\npsx\tSLUS-00594\tJogo X (USA)\nsaturn\tMK-81009\tSonic Jam (USA)\n");
    CHECK(procurarNome(idx, "saturn", "MK-81009") == "Sonic Jam (USA)");
    idx.clear(); idx.seekg(0); CHECK(procurarNome(idx, "psx", "slus-00594") == "Jogo X (USA)");
    idx.clear(); idx.seekg(0); CHECK(procurarNome(idx, "psx", "MK-81009").empty());
    // nucleo
    CHECK(nucleo("psx") == "pcsx_rearmed"); CHECK(nucleo("segacd") == "genesis_plus_gx"); CHECK(nucleo("pcengine") == "mednafen_pce_fast");
    CHECK(nucleo("saturn") == "mednafen_saturn"); CHECK(nucleo("3do") == "opera"); CHECK(nucleo("neogeocd") == "neocd");
    CHECK(nucleo("ps2") == (PS2_PELO_LEITOR ? "pcsx2" : "")); CHECK(nucleo("dreamcast").empty()); CHECK(nucleo("").empty());
    // tituloItem e pastaSaves
    Info f; f.console = "psx"; f.marca = "1a2b3c4d";
    CHECK(tituloItem(f) == "Disco de PlayStation");
    f.nome = "Final Fantasy VII (USA) (Disc 2)"; CHECK(tituloItem(f) == "Final Fantasy VII"); CHECK(pastaSaves(f) == "Final Fantasy VII (USA)");
    f.nome = "Final Fantasy VII (USA) (Disc 1)"; CHECK(pastaSaves(f) == "Final Fantasy VII (USA)");
    f.nome = "Policenauts: Pilot Disk (Japan)"; CHECK(pastaSaves(f) == "Policenauts_ Pilot Disk (Japan)");
    f.nome = "Jogo Teste."; CHECK(pastaSaves(f) == "Jogo Teste");
    f.nome = ""; f.codigo = "SLUS-00594"; CHECK(pastaSaves(f) == "SLUS-00594");
    f.codigo = ""; f.volume = "NEOGEO"; CHECK(pastaSaves(f) == "NEOGEO 1a2b3c4d");
    f.volume = ""; CHECK(pastaSaves(f) == "disco 1a2b3c4d");
    f.nome = "a"; for (int k = 0; k < 150; k++) f.nome += "ç";   // 301 bytes: o corte cai no meio de um ç
    std::string p = pastaSaves(f); CHECK(p.size() == 119 && (unsigned char)p.back() == 0xA7);
    // avaliar
    auto tudo = [](const std::string &) { return true; };
    auto semGpgx = [](const std::string &n) { return n != "genesis_plus_gx"; };
    Info j; j.console = "psx"; j.marca = "1a2b3c4d";
    Aviso a = avaliar(j, tudo, false); CHECK(a.jogavel && a.texto == "Disco de PlayStation no leitor" && a.ms == 4000);
    j.nome = "Final Fantasy VII (USA) (Disc 1)"; CHECK(avaliar(j, tudo, false).texto == "Final Fantasy VII no leitor");
    Info s; s.console = "segacd";   // 32 bits: o PicoDrive joga o arquivo, mas nao tem leitor
    a = avaliar(s, semGpgx, false);
    CHECK(!a.jogavel && a.texto == "Disco de Sega CD por enquanto só por arquivo: copie o jogo para o ScrapCade." && a.ms == 6000);
    Info sat2; sat2.console = "saturn";   // 32 bits: o Saturn nem existe
    a = avaliar(sat2, [](const std::string &n) { return n != "mednafen_saturn"; }, true);
    CHECK(!a.jogavel && a.texto == "Disco de Sega Saturn só roda no ScrapCade OS de 64 bits.");
    Info d; d.console = "dreamcast";
    CHECK(avaliar(d, tudo, false).texto == "Disco de Dreamcast por enquanto só por arquivo: copie o jogo para o ScrapCade.");
    if (!PS2_PELO_LEITOR) { Info p2; p2.console = "ps2"; CHECK(!avaliar(p2, tudo, false).jogavel); }
    Info m; m.problema = "musica"; CHECK(avaliar(m, tudo, false).texto == "CD de música no leitor: o ScrapCade não toca CDs de música.");
    m.problema = "filme"; CHECK(avaliar(m, tudo, false).texto == "DVD de filme no leitor: o ScrapCade não toca filmes.");
    m.problema = "ilegivel";
    CHECK(avaliar(m, tudo, false).texto == "Não deu para ler esse disco. O leitor do PC não lê GameCube, Wii, Xbox nem Dreamcast: copie esses jogos como arquivo.");
    m.problema = "desconhecido"; a = avaliar(m, tudo, false); CHECK(!a.jogavel && a.texto == "Esse disco não é um jogo que o ScrapCade conhece.");
    return falhas != 0;
}
```

- [ ] **Step 2: Ver falhar**

Run: `bash tests/miniaturas/rodar.sh`
Expected: `teste_disco: nao compilou` (falta o `disco.h`), e os outros testes com 0 falhas.

- [ ] **Step 3: Escrever o `disco.h`** com as funções e os valores das tabelas acima. O cabeçalho começa com um comentário: o que o arquivo faz, a licença GPLv3, e que é testado por `tests/miniaturas/teste_disco.cpp`.

- [ ] **Step 4: Ver passar**

Run: `bash tests/miniaturas/rodar.sh`
Expected: `teste_disco: 0 falhas` e saída com 0.

- [ ] **Step 5: Textos em inglês no `en.txt`**

O menu traduz por pedaços e também traduz nomes de jogos. Por isso entra uma linha inteira para cada console, e não um pedaço solto `Disco de`.
- As quatro frases fixas da tabela, inteiras:
  - `Music CD in the drive: ScrapCade doesn't play music CDs.`
  - `Movie DVD in the drive: ScrapCade doesn't play movies.`
  - `Couldn't read this disc. PC drives don't read GameCube, Wii, Xbox or Dreamcast: copy those games as files.`
  - `This disc isn't a game ScrapCade knows.`
- Uma linha para cada um dos oito consoles, com o `Sys::name` do `catalogo.h`:
  - `Disco de PlayStation` → `PlayStation disc`.
  - Do mesmo jeito: PlayStation 2, Sega CD, Sega Saturn, 3DO, Neo Geo CD, PC Engine e Dreamcast.
- Os pedaços:
  - `no leitor` → `in the drive`
  - `por enquanto só por arquivo: copie o jogo para o ScrapCade.` → `is file only for now: copy the game to ScrapCade.`
- `só roda no ScrapCade OS de 64 bits.` já existe.

- [ ] **Step 6: Commit**

`feat(menu): reconhecer o disco do leitor`, com os três caminhos.

---

### Task 3: Índice de códigos para nomes

**Files:**
- Create: `scripts/gerar-seriais.py`
- Create: `tests/seriais/Sony - PlayStation.dat` (exemplo pequeno) e `tests/seriais/esperado.txt`
- Create: `external/package/scrapcade/data/seriais.idx` (gzip, gerado)
- Modify: `external/package/scrapcade/src/meta.h`

**Interfaces:**
- Consumes: `Disco::procurarNome` (Tarefa 2).
- Produces:
  - `data/seriais.idx`: gzip com linhas `console<TAB>CODIGO<TAB>nome`, em ordem de console e código.
  - Em `namespace Meta`, `static std::string nomeDoDisco(const std::string &console, const std::string &codigo)`: lê `DATA + "/seriais.idx"` com o zlib e chama `Disco::procurarNome`.

- [ ] **Step 1: Escrever o exemplo e o esperado**

`tests/seriais/Sony - PlayStation.dat`, no formato clrmamepro:
- um cabeçalho `clrmamepro ( name "Sony - PlayStation" )`;
- cinco blocos `game ( ... )`, cada um com `name`, uma linha `rom ( name "<nome>.cue" size 1 crc 00000000 )` e, quando houver, `serial`.

Os cinco jogos:
- `Final Fantasy VII (USA) (Disc 1)`, serial `SCUS-94163`;
- `Final Fantasy VII (USA) (Disc 2)`, serial `SCUS-94164`;
- `Jogo Sem Codigo (Brazil)`, sem serial;
- `Ape Escape (USA)`, serial `SCUS-94423, SCUS-94423GH`;
- `Ape Escape (USA) (Rev 1)`, serial `scus-94423`.

`tests/seriais/esperado.txt`:
```
psx	SCUS-94163	Final Fantasy VII (USA) (Disc 1)
psx	SCUS-94164	Final Fantasy VII (USA) (Disc 2)
psx	SCUS-94423	Ape Escape (USA)
psx	SCUS-94423GH	Ape Escape (USA)
```

- [ ] **Step 2: Ver falhar**

Run: `python3 -I scripts/gerar-seriais.py tests/seriais teste/seriais-1.idx && zcat teste/seriais-1.idx | diff - tests/seriais/esperado.txt`
Expected: erro, porque o script ainda não existe.

- [ ] **Step 3: Escrever o script**

Uso: `gerar-seriais.py <pasta dos .dat> <saida.idx>`. Só a biblioteca padrão do Python.
- **Arquivos e consoles:** `Sony - PlayStation.dat`→`psx`, `Sony - PlayStation 2.dat`→`ps2`, `Sega - Saturn.dat`→`saturn`, `Sega - Mega-CD - Sega CD.dat`→`segacd`. Arquivo que falta é pulado.
- **Leitura:** em cada bloco `game ( ... )`, pega o `name "..."` do próprio jogo (não o do `rom ( ... )` de dentro) e o `serial "..."`. O serial é dividido por vírgula, sem espaços nas pontas e em maiúsculas.
- **Repetidos:** para o mesmo console e código, fica o primeiro nome em ordem alfabética. A saída é ordenada.
- **Saída:** gzip com `mtime=0` e nome vazio, para dar os mesmos bytes a cada vez. Imprime `<console>: N códigos`.
- **Cabeçalho do script:** diz a origem (libretro-database, commit `78e7c2022fae3416dd02092ebe3c8b317f389998`, licença CC BY-SA 4.0).

- [ ] **Step 4: Ver passar**

Run: o comando do Step 2, e depois `python3 -I scripts/gerar-seriais.py tests/seriais teste/seriais-2.idx && cmp teste/seriais-1.idx teste/seriais-2.idx`
Expected: nenhuma diferença, e `cmp` calado.

- [ ] **Step 5: Pedir o ok do download ao usuário**

Os arquivos vêm de `https://raw.githubusercontent.com/libretro/libretro-database/78e7c2022fae3416dd02092ebe3c8b317f389998/metadat/redump/` e vão para uma pasta nova e vazia, `~/seriais-libretro/`, fora do repositório:

| Arquivo | Bytes |
|---|---|
| `Sony - PlayStation.dat` | 3.945.098 |
| `Sony - PlayStation 2.dat` | 4.209.602 |
| `Sega - Saturn.dat` | 770.144 |
| `Sega - Mega-CD - Sega CD.dat` | 150.366 |

Espere o ok antes de baixar.

- [ ] **Step 6: Baixar e conferir**

Com `curl -fL`, conferir o tamanho de cada arquivo. Depois, `grep -c '^\s*serial "' "<arquivo>"` em cada um.
Expected: os tamanhos da tabela e contagens maiores que zero. Se um arquivo não tiver `serial`, pare e conte ao usuário.

- [ ] **Step 7: Gerar o índice do sistema**

Run: `python3 -I scripts/gerar-seriais.py ~/seriais-libretro external/package/scrapcade/data/seriais.idx && zcat external/package/scrapcade/data/seriais.idx | grep -P '^psx\tSCUS-94163\t'`
Expected: os quatro consoles com N maior que zero e a linha `psx	SCUS-94163	Final Fantasy VII (USA) (Disc 1)`.

- [ ] **Step 8: `nomeDoDisco` no `meta.h`**

Abre com `gzopen`, lê o arquivo inteiro numa string e passa um `std::istringstream` para `Disco::procurarNome`. O `meta.h` passa a incluir o `disco.h`. A bateria da Tarefa 6 confere o resultado (linha `disco nome`).

- [ ] **Step 9: Commit**

`feat(menu): índice de códigos dos discos (libretro-database)`: o script, `tests/seriais/`, o `seriais.idx` e o `meta.h`.

---

### Task 4: Vigia do leitor (`leitor.h`)

**Files:**
- Create: `external/package/scrapcade/src/leitor.h`
- Create: `tests/miniaturas/teste_leitor.cpp`

**Interfaces:**
- Consumes: `Disco::Info`, `Disco::Toc`, `Disco::Setor` e `Disco::reconhecer` (Tarefa 2).
- Produces, em `namespace Leitor`:
```cpp
struct Unidade { std::string bloco, sg; };                     // "/dev/sr0", "/dev/sg1" ("" sem o SCSI generico)
std::vector<Unidade> unidades(const std::string &sys = "/sys");   // sr<numero> em ordem de numero
struct Vigia {
    std::string bloco;          // leitor com o disco de agora ("" = nenhum)
    Disco::Info info;
    bool temDisco() const;      // bloco nao vazio e o disco ja lido (ou dado como ilegivel)
    // bloco: o primeiro leitor que diz ter disco ("" = nenhum); ler: tenta reconhecer o disco desse leitor.
    // true quando o menu precisa saber: o primeiro passo, disco lido, ilegivel na 3a falha seguida, e disco que o
    // menu conhecia e saiu ou mudou de leitor
    bool passo(const std::string &bloco, const std::function<bool(Disco::Info &)> &ler);
};
struct Estado { bool temDisco = false; std::string bloco, sg; Disco::Info info; };   // bloco sem temDisco: ainda lendo
using NomePorCodigo = std::function<std::string(const std::string &console, const std::string &codigo)>;
bool presente(const std::string &bloco);                        // CDROM_DRIVE_STATUS == CDS_DISC_OK
bool lerDisco(const std::string &bloco, const NomePorCodigo &nome, Disco::Info &info);
void comecar(NomePorCodigo nome, std::function<void()> avisar);  // linha de execucao propria, a cada 2 s
bool novidade(Estado &e);                                         // o laco principal pega o resultado novo
```

- [ ] **Step 1: Escrever o teste**

```cpp
// Vigia do leitor de disco: os leitores no /sys (uma pasta falsa) e quando ler o disco, sem leitor.
#include "teste.h"
#include "leitor.h"
#include <filesystem>
#include <unistd.h>
namespace fs = std::filesystem;
int main() {
    fs::path t = fs::temp_directory_path() / ("leitor-" + std::to_string(getpid()));
    for (const char *p : {"block/sr0/device/scsi_generic/sg1", "block/sr1/device/scsi_generic/sg3", "block/sr10/device/scsi_generic/sg12",
                          "block/sda/device/scsi_generic/sg0", "block/sr2/device"})
        fs::create_directories(t / p);
    auto u = Leitor::unidades(t.string());
    CHECK(u.size() == 4);
    if (u.size() == 4) {
        CHECK(u[0].bloco == "/dev/sr0" && u[0].sg == "/dev/sg1");  CHECK(u[1].bloco == "/dev/sr1" && u[1].sg == "/dev/sg3");
        CHECK(u[2].bloco == "/dev/sr2" && u[2].sg.empty());        CHECK(u[3].bloco == "/dev/sr10" && u[3].sg == "/dev/sg12");
    }
    CHECK(Leitor::unidades((t / "nao-existe").string()).empty());
    fs::remove_all(t);
    int lidas = 0;
    auto ok = [&](Disco::Info &i) { lidas++; i.console = "psx"; i.marca = "aaaa0001"; return true; };
    auto falha = [&](Disco::Info &) { lidas++; return false; };
    Leitor::Vigia v;
    CHECK(v.passo("", ok));                                            // o primeiro passo sempre avisa o menu
    CHECK(!v.passo("", ok)); CHECK(lidas == 0);                        // leitor vazio: nada lido
    CHECK(v.passo("/dev/sr0", ok)); CHECK(lidas == 1); CHECK(v.temDisco() && v.info.console == "psx");
    CHECK(!v.passo("/dev/sr0", ok)); CHECK(lidas == 1);                // o mesmo disco: nao le de novo
    CHECK(v.passo("", ok)); CHECK(!v.temDisco());                      // tirou o disco
    CHECK(!v.passo("/dev/sr0", falha)); CHECK(!v.passo("/dev/sr0", falha));   // leitor acordando
    CHECK(v.passo("/dev/sr0", ok)); CHECK(v.temDisco());
    CHECK(v.passo("/dev/sr1", ok)); CHECK(v.bloco == "/dev/sr1");      // o disco foi para o outro leitor
    CHECK(v.passo("", ok));
    CHECK(!v.passo("/dev/sr0", falha)); CHECK(!v.passo("", ok)); CHECK(!v.temDisco());   // tirado no meio da leitura: o menu nem soube
    Leitor::Vigia r; r.passo("", ok); lidas = 0;                       // disco riscado
    CHECK(!r.passo("/dev/sr0", falha)); CHECK(!r.passo("/dev/sr0", falha)); CHECK(r.passo("/dev/sr0", falha));
    CHECK(r.temDisco() && r.info.problema == "ilegivel" && r.info.marca == "ilegivel" && r.info.console.empty());
    CHECK(!r.passo("/dev/sr0", falha)); CHECK(lidas == 3);             // e nao le mais
    return falhas != 0;
}
```

- [ ] **Step 2: Ver falhar**

Run: `bash tests/miniaturas/rodar.sh`
Expected: `teste_leitor: nao compilou`.

- [ ] **Step 3: Escrever o `leitor.h`**

O que o teste não fixa:
- **`passo`:**
  - Quando o `bloco` muda, zera `info`, a leitura e as falhas. Avisa o menu só se havia um disco que o menu conhecia (`temDisco()` antes da troca).
  - Lê só enquanto o disco de agora não foi lido, e cada tentativa começa com `info` vazio.
  - Na terceira falha seguida, o disco conta como lido e o passo avisa. A `info` fica com `problema = "ilegivel"` e sem console. A `marca` é a que a última tentativa deixou, ou `"ilegivel"` sem ela.
- **`lerDisco`:**
  - Abre com `O_RDONLY | O_NONBLOCK | O_CLOEXEC`.
  - O índice de faixas usa `CDROMREADTOCHDR` e `CDROMREADTOCENTRY`, com `cdte_format = CDROM_LBA`, `dados = cdte_ctrl & CDROM_DATA_TRACK` e o lead-out em `CDROM_LEADOUT`.
  - Os setores saem com `pread(fd, s.data(), 2048, off_t(lba) * 2048) == 2048`.
  - Depois chama `Disco::reconhecer`, e com código preenche `info.nome = nome(console, codigo)`.
  - Devolve false quando o índice de faixas não lê, quando o `reconhecer` diz `ilegivel` (o leitor pode estar acordando: a vigia tenta de novo) e quando o disco saiu durante a leitura (`presente(bloco)` no fim). A `info` fica com o que deu para ler, ao menos a `marca` quando o índice leu.
- **`comecar`:** abre uma linha de execução solta, com um laço que nunca termina:
  - Pega o primeiro `unidades()` com `presente()` e chama `vigia.passo`.
  - Quando o passo avisa, guarda o `Estado` sob um mutex, marca a novidade num `std::atomic<bool>` e chama `avisar()`.
  - Depois dorme 2 s.
- **`novidade`:** troca a marca por false e copia o `Estado` sob o mesmo mutex.

- [ ] **Step 4: Ver passar**

Run: `bash tests/miniaturas/rodar.sh`
Expected: `teste_leitor: 0 falhas` e saída com 0.

- [ ] **Step 5: Commit**

`feat(menu): vigia do leitor de disco`, com os dois caminhos.

---

### Task 5: Item Disco nas regras da fileira (`fileira.h`)

**Files:**
- Modify: `external/package/scrapcade/src/fileira.h`
- Modify: `tests/miniaturas/teste_fileira.cpp`

**Interfaces:**
- Produces, em `namespace Fileira`:
```cpp
inline bool ehDisco(const std::string &id);                         // comeca com "*disco:"
inline std::string consoleDoDisco(const std::string &id);           // "*disco:psx" -> "psx"
inline std::vector<std::string> comDisco(std::vector<std::string> itens, const std::string &idDisco);   // tira o *disco:* que houver; poe idDisco (se nao vazio) no indice 0
// forma(): Forma::Disco para *disco:; cor(): a cor do console do disco
struct Abertura { bool fileira; std::string lista; bool disco = false; };   // disco: o ultimo jogo aberto foi o do leitor
enum class IrDisco { Agora, Depois, Nao };
inline IrDisco irParaDisco(bool discoNovo, bool voltouDoDisco, bool telaInicialNaFrente, bool semTeclaAinda);
```
- **`aoAbrir`:** com um marcador `*disco:*`, devolve `{consoles, "", true}`: a fileira na Tela inicial de consoles, ou Todos no carrossel. O resto não muda.
- **`irParaDisco`:** dá `Nao` sem `discoNovo` e sem `voltouDoDisco`. Senão, `Agora` com a tela inicial na frente, `Depois` com `semTeclaAinda`, e `Nao` no resto.

- [ ] **Step 1: Acrescentar os testes** no fim do `main` do `teste_fileira.cpp`, antes do `return` (o `a` já existe ali):
```cpp
    // disco: o item *disco:<console> na frente da fileira
    using V = std::vector<std::string>;
    CHECK(Fileira::ehDisco("*disco:psx")); CHECK(!Fileira::ehDisco("")); CHECK(!Fileira::ehDisco("psx"));
    CHECK(Fileira::consoleDoDisco("*disco:segacd") == "segacd");
    CHECK(Fileira::comDisco({"", "nes"}, "*disco:psx") == V({"*disco:psx", "", "nes"}));
    CHECK(Fileira::comDisco({"*disco:psx", "", "nes"}, "") == V({"", "nes"}));
    CHECK(Fileira::comDisco({"*disco:psx", "", "nes"}, "*disco:saturn") == V({"*disco:saturn", "", "nes"}));
    CHECK(Fileira::forma("*disco:psx") == Forma::Disco); CHECK(Fileira::cor("*disco:psx") == 0xFF7D8494);
    CHECK(Fileira::cor("*disco:saturn") == 0xFF3A3F8F); CHECK(Fileira::consoles({"*disco:psx", "", "nes"}) == 1);
    CHECK(Fileira::manterSelecao({"*disco:psx", "", "nes"}, {"", "nes"}, "*disco:psx") == 0);
    CHECK(Fileira::manterSelecao({"", "nes"}, {"*disco:psx", "", "nes"}, "nes") == 2);
    a = Fileira::aoAbrir(true, true, "*disco:psx", {"", "snes"});  CHECK(a.fileira && a.lista == "" && a.disco);
    a = Fileira::aoAbrir(false, true, "*disco:psx", {"", "snes"}); CHECK(!a.fileira && a.lista == "" && a.disco);
    a = Fileira::aoAbrir(true, true, "snes", {"", "snes"});        CHECK(!a.disco);
    using Fileira::IrDisco;
    CHECK(Fileira::irParaDisco(true, false, true, false) == IrDisco::Agora);
    CHECK(Fileira::irParaDisco(false, true, true, false) == IrDisco::Agora);    // voltou de um jogo do disco
    CHECK(Fileira::irParaDisco(true, false, false, true) == IrDisco::Depois);   // tela de perfis do boot
    CHECK(Fileira::irParaDisco(true, false, false, false) == IrDisco::Nao);     // painel aberto pela pessoa
    CHECK(Fileira::irParaDisco(false, false, true, true) == IrDisco::Nao);      // o mesmo disco de antes
```

- [ ] **Step 2: Ver falhar**

Run: `bash tests/miniaturas/rodar.sh`
Expected: `teste_fileira: nao compilou` (`ehDisco` não existe).

- [ ] **Step 3: Escrever** o que está em Interfaces. O comentário do alto do `fileira.h` ganha `"*disco:<console>"`, o disco do leitor.

- [ ] **Step 4: Ver passar**

Run: `bash tests/miniaturas/rodar.sh`
Expected: todos os testes com 0 falhas.

- [ ] **Step 5: Commit**

`feat(menu): item Disco nas regras da fileira`, com os dois caminhos.

---

### Task 6: O Disco no menu (fileira, carrossel, avisos) e a bateria do leitor

**Files:**
- Modify: `external/package/scrapcade/src/scrapcade.cpp`
- Create: `tests/disco-falso.py`, `tests/testar-disco.sh`
- Modify: `tests/testar.sh`, `tests/conferir.py`

**Interfaces:**
- Consumes: `Disco::*` (Tarefa 2), `Meta::nomeDoDisco` (Tarefa 3), `Leitor::*` (Tarefa 4) e `Fileira::*` do disco (Tarefa 5).
- Produces:
  - **Estado no menu:**
    - `static Leitor::Estado disco;`
    - `static std::string idDisco;` (`""` sem disco jogável)
    - `static Game discoJogo;`
    - `static bool voltouDoDisco, discoDepois, semTecla = true;`
    - sob o `workMu`: `static Game discoCapa; static bool temDiscoCapa;`
  - **Registro (stderr):**
    - toda vez que um aviso aparece: `scrapcade: aviso <texto>`;
    - a cada resultado da vigia: `scrapcade: disco <bloco> <sg> <console ou problema> <codigo> <nome>`. Campo vazio vira `-`. Sem disco: `scrapcade: disco - - nenhum - -`.
  - **Imagem falsa:** `python3 -I tests/disco-falso.py <saida.iso> <psx|ps2|filme|segacd> [codigo]`.
  - **Bateria:** `PARTE=disco bash tests/testar.sh` roda só o bloco do leitor.

- [ ] **Step 1: Imagem falsa**

O `tests/disco-falso.py` escreve uma imagem de 1 MB com as posições da Tarefa 2:
- ISO9660 com o descritor no setor 16, o terminador (tipo 255) no 17, a raiz no 18 e os arquivos a partir do 19.
- **`psx`:** sistema `PLAYSTATION` e `SYSTEM.CNF` com `BOOT = cdrom:\<código como arquivo>;1` (`SLUS-99999` vira `SLUS_999.99`).
- **`ps2`:** a mesma coisa com `BOOT2 = cdrom0:\...`.
- **`filme`:** a pasta `VIDEO_TS`.
- **`segacd`:** no setor 0, `SEGADISCSYSTEM  `, o título `TESTE` em 0x150 e `GM <código com 8 caracteres>-00` em 0x180.

- [ ] **Step 2: Bloco da bateria** em `tests/testar-disco.sh`, no esquema do `testar-extra.sh` (o `testar.sh` faz `source`)

```bash
# ---------------------------------------------------------------- CD e DVD: leitor emulado da QEMU
# A QEMU so entrega uma faixa de dados, em setores do PC: musica, PC Engine CD e PlayStation de verdade so no leitor
# real. Entre dois discos o leitor fica vazio uns segundos, como numa troca de verdade (a vigia ve o leitor vazio).
baixar() { curl -s -m 10 "$W/fs/baixar?p=$(enc "$1")"; }
python3 -I tests/disco-falso.py teste/disco-psx.iso psx SLUS-99999         # fora do indice: "Disco de PlayStation", sem capa
python3 -I tests/disco-falso.py teste/disco-psx-nome.iso psx SCUS-94163    # no indice: o nome (so no registro)
python3 -I tests/disco-falso.py teste/disco-filme.iso filme
D=teste/t-disco.img; cp $I/disk.img $D; truncate -s 3G $D
W=http://127.0.0.1:18080
(
  sleep 30; senha; sleep 60
  k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15   # primeiro uso, como no bloco do ScrapCade
  up "$RO/nes/Aventura de Teste.nes" "envio/$(enc "Aventura de Teste.nes")" > /dev/null
  for t in $(seq 24); do curl -s -m 10 "$W/fs/lista?p=$(enc roms/nes)" | grep -q "Aventura de Teste" && break; sleep 5; done
  sleep 20; shot disco_vazio                                                       # leitor vazio: a fileira de sempre
  echo "change ide1-cd0 $TOS/teste/disco-psx.iso"; sleep 10; shot disco_entrou      # Disco na frente, selecionado
  log "disco aviso: $(baixar Registros/scrapcade.log | grep -o 'aviso Disco de PlayStation no leitor' | tail -1)"
  k ret; sleep 30; echo "sendkey esc 1000"; sleep 75; shot disco_voltou            # A abre direto; a volta fica no Disco
  k right; sleep 2; k ret; sleep 3; k q; sleep 3; shot disco_lista                  # Todos; LB: a lista do disco
  echo "eject -f ide1-cd0"; sleep 8; shot disco_saiu_lista                          # o carrossel volta para Todos
  k esc; sleep 3; shot disco_saiu                                                   # fileira sem o Disco
  opt 22; k right; sleep 2; fecha                                                   # Tela inicial em "Todos os jogos"
  echo "change ide1-cd0 $TOS/teste/disco-psx.iso"; sleep 10; shot disco_carrossel  # o carrossel vai para a lista do disco
  opt 22; k left; sleep 2; fecha
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-filme.iso"; sleep 8
  log "disco filme: $(baixar Registros/scrapcade.log | grep -o 'aviso DVD de filme no leitor.*' | tail -1)"
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-psx-nome.iso"; sleep 10
  log "disco nome: $(baixar Registros/scrapcade.log | grep 'scrapcade: disco ' | tail -1 | sed 's/.*scrapcade: disco //')"
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-psx.iso"; sleep 8
  echo system_reset; sleep 30; senha; sleep 60; k ret; sleep 15; shot disco_ao_ligar   # liga com o disco: perfis, depois o Disco
  echo quit
) | timeout 900 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080 > teste/q-disco.log 2>&1
```
No `testar.sh`:
- **Principal:** os blocos de hoje rodam com `PARTE` igual a `tudo` ou `principal`. A linha `if [ "$PARTE" != extras ]` vira essa condição.
- **Disco:** logo depois do `fi` da principal, `[ "$PARTE" = extras ] || source "$TOS/tests/testar-disco.sh"`. Assim o disco roda com `tudo`, `principal` ou `disco`, e o `testar-rapido.sh` continua cobrindo tudo sem mudar.
- **Extras:** rodam com `tudo` ou `extras`.
- O comentário do alto ganha `PARTE=disco`.

No `conferir.py`, o `ESPERADO` ganha:
```python
    (r"disco aviso: aviso Disco de PlayStation no leitor", "CD/DVD: aviso ao pôr o disco"),
    (r"disco filme: aviso DVD de filme no leitor", "CD/DVD: aviso do DVD de filme"),
    (r"disco nome: /dev/sr0 /dev/sg\d+ psx SCUS-94163 Final Fantasy VII \(USA\) \(Disc 1\)", "CD/DVD: nome pelo índice de códigos"),
```

- [ ] **Step 3: Ver falhar**

Esta é a compilação da Tarefa 1, ainda sem o menu novo.
Run: `PARTE=disco bash tests/testar.sh; cat teste/resumo-disco.txt`
Expected:
- As linhas `disco aviso:`, `disco filme:` e `disco nome:` vazias depois dos dois pontos.
- Nenhuma foto mostra o Disco.
- A QEMU respondeu ao `change` e ao `eject`: `teste/q-disco.log` sem erro de dispositivo.

- [ ] **Step 4: Ligar o disco no menu**

No `scrapcade.cpp`:

**a) Ligar a vigia.**
- Inclua `disco.h` e `leitor.h`.
- `EV_DISCO`: registre seis eventos em vez de cinco (`SDL_RegisterEvents(6)`) e use `EV_DISCO = EV_TOAST + 5`.
- Depois do `loadPerfis()` da abertura, chame `Leitor::comecar(Meta::nomeDoDisco, [] { post(EV_DISCO); })`.
- No tratamento dos eventos, use `Leitor::Estado e; if (Leitor::novidade(e)) aplicarDisco(e);`.

**b) `static void aplicarDisco(const Leitor::Estado &e)`, nesta ordem:**
1. `disco = e`.
2. **Aviso**, com `e.temDisco`:
   - `Disco::avaliar(e.info, <existe /usr/lib/libretro/<n>_libretro.so>, soNo64)`.
   - `soNo64` é `sizeof(void *) == 4` e o `.so` do `coreEscolhido(console)` não existe, a mesma conta do `play()`.
3. **Item:** o novo `idDisco` é `"*disco:" + console` se for jogável, senão `""`.
4. **Jogo do disco:** se for jogável, `discoJogo = {Fileira::sistema(console), "/userdata/system/discos/" + console, base + ".disco", base, Disco::tituloItem(info)}`, com `base` igual ao nome ou, sem nome, à `marca`.
5. **Capa:** sob o `workMu`, `temDiscoCapa` = jogável e com nome, e `discoCapa = discoJogo`.
   - No `worker()`, a lista que vai para o `Capas::work` ganha o `discoCapa` quando `temDiscoCapa`. O `Meta::fill` continua só com os jogos de arquivo.
   - A capa baixa em `<dir>/images/<base>.png`, e o `EV_ART` já refaz os cartões.
6. **Listas:** `buildFilters()`. Depois, se o `filter` mudou ou é a lista do disco, `applyFilter()`.
7. **Disco novo:** é novo quando `e.temDisco` e a `marca` é diferente do conteúdo de `/tmp/tos-disco`. Com `e.temDisco`, grave a marca nesse arquivo. Com o leitor vazio (`e.bloco` vazio), apague o arquivo.
8. **Na tela:** se o disco é novo, `toast(aviso.texto, aviso.ms)`. Ele também acorda a proteção de tela, como um botão: `protecaoOn = false; ultimaTecla = SDL_GetTicks();`.
9. **Seleção:** com `idDisco`, olhe `Fileira::irParaDisco(novo, voltouDoDisco, telaInicialNaFrente(), semTecla)`. `Agora` chama `irParaDiscoAgora()`; `Depois` liga `discoDepois`. Sem `idDisco`, `discoDepois = false`.
10. `voltouDoDisco = false` quando `e.temDisco` ou com o leitor vazio. Com o disco ainda em leitura, ele espera o resultado.
11. A linha `scrapcade: disco ...` no stderr.

**c) Funções novas.**
- `telaInicialNaFrente()`:
  - Nada por cima: `!algoPorCima()`, e também `details`, `colOn`, `pmStage` e `energiaMenu` fechados.
  - E a tela inicial na frente: `naFileira`, ou o carrossel com a Tela inicial em "Todos os jogos" (`!inicioConsoles()`).
- `irParaDiscoAgora()`:
  - na fileira, `andarFileira(-mod(falvo, int(filters.size())))`, o mesmo deslize do LB/RB;
  - no carrossel, `filter = idDisco; applyFilter();`.

**d) Ao abrir o menu e no laço.**
- Depois do `aoAbrir`, `voltouDoDisco = ab.disco`.
- No laço principal, use `if (discoDepois && telaInicialNaFrente()) { irParaDiscoAgora(); discoDepois = false; }`.
- O primeiro evento com `botao` verdadeiro, no começo do laço de eventos, desliga `semTecla`.

**e) Listas.**
- Em `buildFilters()`, `filters = Fileira::comDisco(filters, idDisco)` antes da conferência do `filter`.
- `filterName(id)` com `ehDisco` devolve `discoJogo.title`. `contarLista` devolve 1. `naLista` devolve false.
- `applyFilter()` com `ehDisco(filter)` usa `view = {discoJogo}`.
- Procure quem trata `filters[0]` como Todos (`grep -n 'filters\[0\]\|filters.front()'`) e troque por `Fileira::indice(filters, F_ALL)`.
- Onde a fileira testa `all.empty()` (o `drawEmpty()` do `drawFileira` e o A do `fileiraInput`), o disco conta como jogo.

**f) Na tela.**
- Na fileira, o `titleBar` do item do disco mostra `no leitor` na segunda linha, no lugar da contagem. O `hintBar` mostra `jogar` no lugar de `ver jogos`.
- No `drawFileira`, com `showCovers` e `coverOf(discoJogo)` não vazio, o item do disco desenha `card(discoJogo).t` no lugar da miniatura (o desenho pede a capa do mesmo tamanho, sem giro):
  - cabendo no quadrado lado × lado do `lugar()`, a partir de `cx - lado / 2` e `topo`, com a proporção da capa;
  - com o tom `Fileira::brilho(off)`, sem giro e sem reflexo.
- Sem capa, fica a miniatura 3D, que já sai certa pela forma e pela cor.

**g) Comandos.**
- **A na fileira**, antes do teste de `all.empty()`: sobre o disco, faz `filter = fid; applyFilter(); play();`.
- **X e Y no jogo do disco** não fazem nada:
  - o `toggleFav()` volta logo com `ehDisco(filter)`;
  - as duas linhas `details = !details` (tecla `d` e botão Y) não mudam nada com `ehDisco(filter)`.

**h) `play()` com `doDisco = Fileira::ehDisco(filter)`.**
- O núcleo é `Disco::nucleo(sid)`, e não o `coreEscolhido`. A conferência do `.so` continua.
- Não grava `plays|`, `quando|` nem `ultimo`.
- O `emuNome` ganha um segundo parâmetro opcional, o núcleo (vazio = `coreEscolhido`). O "Abrindo" do disco usa `emuNome(g->sys, core)`.

**i) `toast()`** imprime `scrapcade: aviso <texto>` no stderr.

**j) `en.txt`:** `no leitor` já entrou na Tarefa 2; `jogar` já existe.

- [ ] **Step 5: Testes sem tela, compilar e rodar o bloco**

Run: `bash tests/miniaturas/rodar.sh`, depois `make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/x86_64 scrapcade-dirclean && TOS_BUILD_ID=$(date +%Y%m%d%H%M) bash build-x86_64.sh`, depois `PARTE=disco bash tests/testar.sh; cat teste/resumo-disco.txt`
Expected:
- Testes com 0 falhas e `EXIT=0`.
- As três linhas batem com as expressões do `ESPERADO`.
- **Fotos** (converta para PNG e olhe uma por uma):

| Foto | O que mostra |
|---|---|
| `disco_vazio` | Todos, NES e Ports |
| `disco_entrou` | o disco 3D cinza no meio, "Disco de PlayStation" / "no leitor" e "A jogar" |
| `disco_voltou` | igual a `disco_entrou` |
| `disco_lista` | a lista com um jogo, "Disco de PlayStation" |
| `disco_saiu_lista` | a lista Todos |
| `disco_saiu` | a fileira sem o Disco |
| `disco_carrossel` | o carrossel da Tela inicial "Todos os jogos" na lista do disco |
| `disco_ao_ligar` | a fileira com o Disco no meio |

- [ ] **Step 6: Commit**

`feat(menu): disco do leitor na fileira e no carrossel`: o `scrapcade.cpp`, `tests/disco-falso.py`, `tests/testar-disco.sh`, `tests/testar.sh` e `tests/conferir.py`.

---

### Task 7: Abrir o jogo pelo leitor

**Files:**
- Create: `external/board/common/rootfs-overlay/usr/share/tos/disco.sh`
- Create: `tests/teste-disco-saves.sh`
- Modify: `external/board/common/rootfs-overlay/usr/bin/tos-jogar`
- Modify: `external/package/scrapcade/src/scrapcade.cpp` (`play()` e `execl`)
- Modify: `tests/testar-disco.sh`, `tests/conferir.py`, `external/package/scrapcade/data/en.txt`

**Interfaces:**
- Consumes: `Disco::nucleo`, `Disco::pastaSaves` e o estado `disco` (Tarefa 6).
- Produces:
  - O contrato `tos-jogar <console> /dev/srN <núcleo> <pasta do jogo>`. O 4º argumento é `""` para jogos de arquivo.
  - As funções do `disco.sh` (POSIX sh; `DEVS` vale `/dev` se não for dado):
```sh
disco_pasta NOME        # imprime o nome da pasta; "", ".", ".." e nomes com "/" viram "sem-nome"
disco_digito N          # DISCO_D = digito para cdrom://drive<D>.cue; N de 0 a 9 e o proprio. Acima de 9: o primeiro
                        # digito de 9 a 0 sem $DEVS/sg<d>, com o link $DEVS/sg<d> -> $DEVS/sgN em DISCO_LINK.
                        # N vazio ou sem digito livre: sai com 1. Sempre zera DISCO_LINK antes.
disco_antes PASTA D     # sobras drive[0-9].* -> disco.*; depois disco.* -> drive<D>.*
disco_depois PASTA D    # drive<D>.* -> disco.*
```

- [ ] **Step 1: Escrever o teste das funções** (`tests/teste-disco-saves.sh`)
```sh
#!/bin/sh
# Saves do jogo do disco por fora do RetroArch (usr/share/tos/disco.sh), no PC que compila: sh tests/teste-disco-saves.sh
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
DEVS=$T/dev; mkdir -p "$DEVS" "$T/s"
. external/board/common/rootfs-overlay/usr/share/tos/disco.sh
falhas=0; ok() { if eval "$1"; then :; else echo "falhou: $1"; falhas=$((falhas+1)); fi; }
ok '[ "$(disco_pasta "Final Fantasy VII (USA)")" = "Final Fantasy VII (USA)" ]'
ok '[ "$(disco_pasta "../x")" = sem-nome ] && [ "$(disco_pasta "")" = sem-nome ] && [ "$(disco_pasta ..)" = sem-nome ]'
ok 'disco_digito 1 && [ "$DISCO_D" = 1 ] && [ -z "$DISCO_LINK" ]'
ok '! disco_digito ""'
for d in 0 1 2 3 4 5 6 7 8; do : > "$DEVS/sg$d"; done; : > "$DEVS/sg12"
ok 'disco_digito 12 && [ "$DISCO_D" = 9 ] && [ "$(readlink "$DEVS/sg9")" = "$DEVS/sg12" ]'
rm "$DEVS/sg9"; : > "$DEVS/sg9"
ok '! disco_digito 12'
: > "$T/s/disco.srm"; : > "$T/s/disco.state.auto"; disco_antes "$T/s" 1
ok '[ -f "$T/s/drive1.srm" ] && [ -f "$T/s/drive1.state.auto" ] && [ ! -e "$T/s/disco.srm" ]'
disco_depois "$T/s" 1
ok '[ -f "$T/s/disco.srm" ] && [ -f "$T/s/disco.state.auto" ] && [ ! -e "$T/s/drive1.srm" ]'
rm "$T/s/"*; : > "$T/s/drive3.srm"; disco_antes "$T/s" 1     # desligou no meio do jogo com o leitor no sg3
ok '[ -f "$T/s/drive1.srm" ] && [ ! -e "$T/s/drive3.srm" ]'
echo "teste-disco-saves: $falhas falhas"; exit $falhas
```

- [ ] **Step 2: Ver falhar**

Run: `sh tests/teste-disco-saves.sh`
Expected: erro ao ler o `disco.sh`, que ainda não existe.

- [ ] **Step 3: Escrever o `disco.sh`** (só POSIX, para o busybox ash)

Run: `sh tests/teste-disco-saves.sh`
Expected: `teste-disco-saves: 0 falhas`.

- [ ] **Step 4: Mudar o `tos-jogar`**
- **Início:** depois de `ROM=$2`, carregue `. /usr/share/tos/disco.sh` e marque `DISCO=""; case "$ROM" in /dev/sr[0-9]*) DISCO=$ROM ;; esac`.
- **Condição de abrir:** passa a ser `[ -n "$CORE" ] && [ -f "$SO" ] && { [ -f "$ROM" ] || [ -b "$DISCO" ]; }`.
- **Pasta de saves:** depois da linha do perfil, `[ -n "$DISCO" ] && SAVES="$SAVES/Discos/$(disco_pasta "$4")"`. Isso vem antes do `mkdir -p "$SAVES"`.
- **Caminho do jogo:** logo depois do `mkdir` e antes da linha `== <data> $SIS $CORE $ROM` do registro:
  - **PS2:** `ln -sf "$DISCO" /tmp/tos-disco.iso; ROM=/tmp/tos-disco.iso`.
  - **Os outros:**
    - `SG=$(ls "/sys/block/${DISCO#/dev/}/device/scsi_generic" 2>/dev/null | head -1)`.
    - Com `disco_digito "${SG#sg}"`: `disco_antes "$SAVES" "$DISCO_D"; ROM="cdrom://drive$DISCO_D.cue"`.
    - Sem: escreva `Esse disco não abriu: o leitor não aparece para o emulador.` em `/tmp/tos-nao-abriu` e volte ao menu sem abrir o RetroArch.
- **Depois do jogo:** depois da segunda tentativa do N64 e antes da conferência dos 4 s, `[ -n "$DISCO_D" ] && disco_depois "$SAVES" "$DISCO_D"; [ -n "$DISCO_LINK" ] && rm -f "$DISCO_LINK"`.
- **Comentário de uso:** `tos-jogar <console> <arquivo do jogo ou /dev/srN> [núcleo] [pasta do jogo do disco]`.
- **`en.txt`:** `Esse disco não abriu: o leitor não aparece para o emulador.` → `This disc didn't open: the drive isn't visible to the emulator.`

- [ ] **Step 5: `play()` e `execl` no menu**
- Crie `static std::string launchPasta;`.
- No `play()` com `doDisco`:
  - `launchRom = disco.bloco`;
  - `launchCore` é o núcleo do disco;
  - `launchPasta = Disco::pastaSaves(disco.info)`.
- Sem disco, `launchPasta = ""`.
- O `execl` do `tos-jogar` passa `launchPasta.c_str()` como 4º argumento.

- [ ] **Step 6: A bateria confere o abrir**

No `tests/testar-disco.sh`, logo depois do `shot disco_voltou`:
```bash
  log "disco leitor: $(baixar Registros/retroarch.log | grep -o 'psx pcsx_rearmed cdrom://drive[0-9]\.cue' | head -1)"
  log "disco cue: $(baixar Registros/retroarch.log | grep -o 'SLUS.\{0,2\}999.\{0,2\}99' | head -1)"
  log "disco saves: $(curl -s -m 10 "$W/fs/lista?p=$(enc saves/psx/Discos)" | grep -o 'SLUS-99999' | head -1)"
```
O código `SLUS_999.99` só existe no `SYSTEM.CNF` do disco falso. Se ele aparece no registro do RetroArch, o núcleo leu o disco pelo leitor. O `[CDROM] Open:` do RetroArch só sai em compilação de depuração.

No `ESPERADO` do `conferir.py`:
```python
    (r"disco leitor: psx pcsx_rearmed cdrom://drive\d\.cue", "CD/DVD: o tos-jogar abre o PCSX ReARMed pelo leitor"),
    (r"disco cue: SLUS", "CD/DVD: o núcleo leu o disco pelo leitor (o código do SYSTEM.CNF)"),
    (r"disco saves: SLUS-99999", "CD/DVD: pasta de saves do disco"),
```

- [ ] **Step 7: Compilar e rodar o bloco**

Run: `bash tests/miniaturas/rodar.sh && sh tests/teste-disco-saves.sh`, depois `scrapcade-dirclean` e `build-x86_64.sh` como na Tarefa 6, depois `PARTE=disco bash tests/testar.sh; cat teste/resumo-disco.txt`
Expected: as seis linhas `disco ...` batem com o `ESPERADO`, e as fotos continuam como na Tarefa 6.

Se só a linha `disco cue` falhar, leia o `retroarch.log`. Quando ele mostrar que a QEMU não entrega o setor como o núcleo espera (comando sem resposta, setor no formato errado), siga o desenho:
- tire essa expressão do `ESPERADO`;
- registre a decisão;
- passe a conferência para o leitor de verdade (Tarefa 9).

- [ ] **Step 8: Commit**

`feat(menu): abrir o jogo direto do leitor, com saves por jogo`: o `disco.sh`, `tests/teste-disco-saves.sh`, o `tos-jogar`, o `scrapcade.cpp`, `tests/testar-disco.sh`, `tests/conferir.py` e o `en.txt`.

---

### Task 8: 32 bits, baterias completas e as fotos de referência

**Files:**
- Modify: `tests/testar-32.sh`
- Create: `tests/referencias/disco_vazio.png`, `disco_entrou.png`, `disco_voltou.png`, `disco_lista.png`, `disco_saiu_lista.png`, `disco_saiu.png`, `disco_carrossel.png`, `disco_ao_ligar.png`

**Interfaces:**
- Consumes: tudo das Tarefas 1 a 7.

- [ ] **Step 1: Bloco do 32 bits**

No `testar-32.sh`, depois das conferências do bloco "menu, envio, jogo" e antes da conferência das telas com o PIL:
```bash
# ---------------------------------------------------------------- CD e DVD: liga com o disco no leitor
python3 -I tests/disco-falso.py teste/disco-psx.iso psx SLUS-99999
python3 -I tests/disco-falso.py teste/disco-segacd.iso segacd MK-4407
D=teste/t32-disco.img; cp teste/t32-sc.img $D
(
  sleep 80; senha; sleep 120; k ret; sleep 15; shot disco                   # perfil; a fileira vai para o Disco
  k ret; sleep 50; echo "sendkey esc 1000"; sleep 90                        # A abre direto do leitor
  log "disco leitor: $(curl -s -m 15 "$W/fs/baixar?p=Registros%2Fretroarch.log" | grep -o 'psx pcsx_rearmed cdrom://drive[0-9]\.cue' | head -1)"
  echo "eject -f ide1-cd0"; sleep 5; echo "change ide1-cd0 $TOS/teste/disco-segacd.iso"; sleep 10
  log "disco segacd: $(curl -s -m 15 "$W/fs/baixar?p=Registros%2Fscrapcade.log" | grep -o 'aviso Disco de Sega CD por enquanto só por arquivo' | tail -1)"
  echo quit
) | timeout 900 $Q -drive file=$D,format=raw -cdrom teste/disco-psx.iso -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18081-:8080 > teste/q32c.log 2>&1
grep -q "disco leitor: psx pcsx_rearmed cdrom://drive" $R || { log "FALHA: disco pelo leitor"; falhas=$((falhas+1)); }
grep -q "disco segacd: aviso" $R || { log "FALHA: aviso do disco de Sega CD no 32 bits"; falhas=$((falhas+1)); }
```
Na conferência das telas com o PIL, `disco` entra na lista de telas, com o mínimo de 20 cores.

- [ ] **Step 2: Compilar as duas com o mesmo ID**

```bash
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/x86_64 scrapcade-dirclean
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/i686 scrapcade-dirclean
ID=$(date +%Y%m%d%H%M); TOS_BUILD_ID=$ID bash build-x86_64.sh; bash build-i686.sh $ID   # as duas em segundo plano
```
Expected: `EXIT=0` nas duas.

- [ ] **Step 3: Bateria de 32 bits**

Run: `bash tests/testar-32.sh`
Expected: `teste/aprovado-32` gravado, as duas linhas `disco` preenchidas em `teste/resumo-32.txt`, e `tela disco:` com 20 cores ou mais.

- [ ] **Step 4: Bateria de 64 bits completa**

Run: `bash tests/testar.sh`
Expected:
- Nenhuma tela com problema; as 8 telas `disco_*` aparecem como "novas sem referencia".
- Todas as verificações ok, inclusive as seis de CD/DVD.
- As fotos de antes iguais, porque o leitor vazio não muda nada.
- No bloco do processador, a fileira no leve continua abaixo do limite.

- [ ] **Step 5: Gravar as referências novas**

Olhe cada foto `teste/z_disco_*.ppm` contra a tabela da Tarefa 6. Grave só essas oito, do mesmo jeito que o `conferir.py --referencias` grava (o `--referencias` grava todas):
```bash
for n in disco_vazio disco_entrou disco_voltou disco_lista disco_saiu_lista disco_saiu disco_carrossel disco_ao_ligar; do
  /usr/bin/python3 -c 'import sys; from PIL import Image; Image.open(sys.argv[1]).convert("L").resize((160, 100)).save(sys.argv[2])' \
    teste/z_$n.ppm tests/referencias/$n.png
done
```
Run: `/usr/bin/python3 tests/conferir.py teste tests/referencias`
Expected: `Telas: N iguais, 0 com problema`, sem telas novas, e as verificações ok.

- [ ] **Step 6: Commit**

`chore(testes): leitor de CD no 32 bits e referências das telas do disco`: o `tests/testar-32.sh` e as oito referências.

---

### Task 9: Testes com o usuário e as decisões que dependem deles

**Files:**
- Modify (conforme o resultado): `external/package/scrapcade/src/disco.h` (`PS2_PELO_LEITOR`, tabela do `nucleo`), `tests/miniaturas/teste_disco.cpp`, `external/board/common/rootfs-overlay/usr/bin/tos-jogar` (o caminho do PS2)

**Interfaces:**
- Produces: a tabela final do `Disco::nucleo` e o valor final de `PS2_PELO_LEITOR`.

- [ ] **Step 1: Perguntar ao usuário, numa mensagem só**
  - Se ele tem leitor de CD ou DVD (interno ou USB) e quais discos de jogo tem, por console.
  - Ok para usar a BIOS de PS2 dele só dentro da imagem de teste do QEMU, para o experimento. Nada disso é publicado.

- [ ] **Step 2: Experimento do PS2 no QEMU** (com o ok)

Prepare:
- `python3 -I tests/disco-falso.py teste/disco-ps2.iso ps2 SLUS-99999`;
- a BIOS em `bios/pcsx2/bios/` da imagem de teste;
- uma compilação local com `PS2_PELO_LEITOR = true`.

Com o disco no leitor, aperte A e leia o `retroarch.log`.
- **Passa** se o LRPS2 abre `/tmp/tos-disco.iso` e lê o disco: o `SYSTEM.CNF` ou o `BOOT2` aparecem, ou a BIOS tenta o executável.
- **Falha** se ele recusa o arquivo (tamanho zero, extensão, erro de leitura).

O que fazer com o resultado:
- **Passou:** fica `true`. O teste do `nucleo("ps2")` e o `avaliar` do PS2 continuam valendo pelo `PS2_PELO_LEITOR`. O PS2 entra na lista "sem jogo de verdade" da Tarefa 10.
- **Falhou:** volta a `false`. O ROTEIRO ganha "PS2 pelo leitor: o LRPS2 não abre o leitor como arquivo (motivo)".

- [ ] **Step 3: Leitor de verdade** (se ele tiver)

Mande a lista para o usuário seguir no PC dele, com a compilação da Tarefa 8:
1. Para cada console: pôr o disco, ver o item (com a capa, se o jogo for conhecido) e o aviso, apertar A, ver o jogo abrir e salvar no jogo. Um PC Engine CD confirma a assinatura que veio do Mednafen.
2. Sair do jogo, tirar o disco (o item some), pôr de novo e ver o save voltar.
3. CD de música e DVD de filme: o aviso de cada um.
4. Um jogo de dois discos: Select + X, Disco, ejetar, trocar, inserir.
5. Um disco riscado ou de GameCube, se ele tiver.

O que fazer com o resultado:
- **Console que falha:** sai da tabela do `nucleo` (passa a "só por arquivo"), o teste do `teste_disco.cpp` muda junto, e o ROTEIRO registra o motivo.
- **Troca de disco que não funciona:** vira limitação escrita no README e no ROTEIRO.

- [ ] **Step 4: Homebrew** (opcional, com o ok)

Procure um jogo caseiro de licença livre num console de setores de PC, sem faixa de áudio, como Sega CD, 3DO ou Neo Geo CD. Mande ao usuário o nome, a origem e o tamanho. Só roda com a BIOS dele, então junte esse pedido ao do Step 1. O PlayStation não serve: o QEMU só entrega setores no formato do PC. Com o ok, rode no leitor do QEMU para ver o jogo abrir, e confira que o `disco.srm` fica na pasta `Discos/<jogo>` depois de sair.

- [ ] **Step 5: Se algo mudou, compilar e rodar as duas baterias de novo**

Use o mesmo ID nas duas compilações e os comandos da Tarefa 8.
Expected: `teste/aprovado-32` e `teste/aprovado`.

- [ ] **Step 6: Commit** (se mudou código)

`feat(menu): consoles pelo leitor depois dos testes com leitor de verdade`, com os caminhos mudados.

---

### Task 10: Documentação

**Files:**
- Modify: `README.md`, `docs/ROTEIRO.md`, `CHANGELOG.md`

- [ ] **Step 1: README**

No bloco de hardware e limitações, entra uma seção "Jogar do CD ou DVD" com:
- **Consoles:** a tabela final, de 64 e de 32 bits.
- **Como jogar:** pôr o disco, o item Disco e o A.
- **Saves:** ficam em `saves/<console>/Discos/<jogo>`.
- **Limites:**
  - GameCube, Wii, Xbox, Dreamcast e PS3 só por arquivo;
  - sem música nem filmes;
  - com dois leitores, vale o primeiro;
  - a troca de disco é pelo Select + X;
  - o que não foi testado com jogo de verdade.

Confira que os créditos citam o libretro-database com a licença CC BY-SA 4.0, e acrescente se faltar.

- [ ] **Step 2: ROTEIRO**

O item CD/DVD da v0.24 fica como feito, com:
- o que ficou de fora (os registros das Tarefas 7 e 9);
- a lista "testado com jogo de verdade" e "não testado".

- [ ] **Step 3: CHANGELOG**

Na seção da versão em preparo, no estilo do arquivo:
- **Adicionado:** jogar do CD ou DVD físico, com os consoles e o leitor de PlayStation de volta.
- **Mudado:** o kernel com o SCSI genérico.

- [ ] **Step 4: Commit**

`docs: jogar do CD ou DVD físico (README, ROTEIRO, CHANGELOG)`, com os três caminhos.

O site, a resposta na issue #1 e a publicação ficam para depois, com o ok do usuário.
