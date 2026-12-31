#!/usr/bin/env python3
# Confere uma rodada do tests/testar.sh: compara cada tela (teste/z_*.ppm) com tests/referencias/*.png e
# confere os resultados de teste/resumo.txt. Imprime so o resumo; as telas diferentes vao para teste/falhas.png.
#   conferir.py <pasta do teste> <pasta das referencias> [--referencias] [--arm64]
# Com --arm64, os resultados sao os da bateria ARM (tests/testar-arm64.sh: teste/arm64-telas e tests/referencias-arm64).
import glob, os, re, sys
from PIL import Image, ImageChops, ImageDraw, ImageStat

T, REF = sys.argv[1], sys.argv[2]
GERAR = "--referencias" in sys.argv[3:]
ARM64 = "--arm64" in sys.argv[3:]
LIMITE = 9.0   # % de diferenca media aceita (relogio, CPU e animacoes mudam um pouco)
# telas de um jogo andando, diferentes a cada partida: ficam em teste/ para olhar, sem referencia nem comparacao
SEM_REFERENCIA = {"x_freedoom_jogando", "x_freedoom_andando"}

# resultados esperados no resumo (o que o teste mediu por fora: rede, portas, envio, som)
ESPERADO = [
    (r"iso arrumado: 2", ".iso arrumado em SCRAPCADE + SCRAP-DADOS"),
    (r"iso particoes: SCRAPCADE SCRAP-DADOS", ".iso: particoes com os nomes certos"),
    (r"disco particoes: SCRAPCADE SCRAP-DADOS", "pen drive: particao de jogos criada no 1o boot"),
    (r"pagina web: 200", "pagina web"),
    (r"samba antes: aberta", "Samba ligado de fabrica"), (r"ssh antes: fechada", "SSH desligado de fabrica"),
    (r"samba desligado: fechada", "desligar o Samba"), (r"samba religado: aberta", "religar o Samba"),
    (r"ssh ligado: aberta", "ligar o SSH"), (r"ssh desligado de novo: fechada", "desligar o SSH"),
    (r"som: tocou", "som pelo PipeWire"),
    (r"som: saida analog-stereo", "o HDA continua com o nome de saida de hoje (analog-stereo), sem recarga do S12som"),
    (r"som: HDA sem as receitas do ALSA", "a regra 51 do WirePlumber deixa o cartao do HDA sem UCM"),
    (r"copia dos saves no pen drive: [1-9]", "copia dos saves no pen drive"),
    (r"ota baixou: 1", "atualizacao: baixou a versao nova"),
    (r"ota anterior guardada: sim", "atualizacao: guardou a versao anterior"),
    (r"ota confirmada: sim", "atualizacao: reiniciou na nova e confirmou"),
    (r"rede: ([1-9]\d*) de \1 placas com endereco e internet",
     "rede: cada placa de rede da QEMU pega endereco e sai para a rede"),
    (r"discos: nvme, sata e cartao", "discos: liga pelo NVMe e pelo SATA, e o diagnostico mostra o cartao de memoria"),
    (r"ota nucleo quebrado: voltou sozinha", "atualizacao com o nucleo errado: volta sozinha para a versao de antes"),
    (r"ota sem scrap-dados: voltou sozinha", "atualizacao sem achar a SCRAP-DADOS: volta o nucleo e o initrd de antes"),
    (r"sistema anterior em 1 GB: voltou para a normal",
     "Sistema anterior com a SCRAPCADE de 1 GB: volta para a entrada normal"),
    (r"ao lado do Windows: 5 particoes", "ao lado do Windows: 2 particoes novas, as 3 do Windows intactas"),
    (r"consoles novos: mastersystem pcengine atari2600 msx c64 amiga atarist sg1000 colecovision segacd",
     "consoles novos (v0.21 e v0.22) e CD de Sega CD: cada jogo na pasta certa"),
    (r"freedoom: ([3-9]|\d{2,}) demonstracoes, 0 quedas",
     "Freedoom: a abertura passa da demonstração de 3 jogadores (E2M4) sem o PrBoom cair nem travar"),
    (r"freedoom aos 60 e 75 s: jogo na tela", "Freedoom: o jogo segue na tela aos 60 e 75 s"),
    (r"ps3: X abriu, sem biblioteca faltando", "PS3: o tos-jogar abre o X e o RPCS3 sem o desktop"),
    (r"xbox: X abriu, sem biblioteca faltando", "Xbox: o tos-jogar abre o X e o xemu sem o desktop"),
    (r"ps3 sem vulkan de placa: OpenGL", "PS3 sem Vulkan de placa escolhe OpenGL"),
    (r"xbox 3d: glamor, sem llvmpipe", "Xbox desenhado pela placa virtual com 3D"),
    (r"cpu fileira \(medio\): [1-4]?\d%", "fileira no médio sem aceleração de vídeo: parada, abaixo de 50% do processador"),
    (r"cpu fileira \(leve\): [1-4]?\d%", "fileira no leve: parada, abaixo de 50% do processador"),
    (r"perfil novo: desempenho (\d) \(medido \1\)", "perfil novo: o nível que o menu mediu, não o Fraco"),
    (r"disco aviso: aviso Disco de PlayStation no leitor", "CD/DVD: aviso ao pôr o disco"),
    (r"disco filme: aviso DVD de filme no leitor", "CD/DVD: aviso do DVD de filme"),
    (r"disco nome: /dev/sr0 /dev/sg\d+ psx SCUS-94163 Final Fantasy VII \(USA\) \(Disc 1\)", "CD/DVD: nome pelo índice de códigos"),
    (r"disco numero: aviso Disco 1 de Final Fantasy VII no leitor", "CD/DVD: o número do disco no aviso, num jogo de vários discos"),
    (r"disco leitor: psx pcsx_rearmed cdrom://drive\d\.cue", "CD/DVD: o tos-jogar abre o PCSX ReARMed pelo leitor"),
    (r"disco srm: Discos/SLUS-99999/drive\d\.srm", "CD/DVD: saves do disco direto na pasta do jogo"),
    (r"disco estado: Discos/SLUS-99999/estados/[0-9a-f]{8}/drive\d\.state", "CD/DVD: o estado de cada disco na pasta dele"),
    (r"disco saves: SLUS-99999", "CD/DVD: pasta de saves do disco"),
    (r"disco volta: disco lembrado /dev/sr0 fileira direto no Disco",
     "CD/DVD: a volta do jogo do disco abre no Disco, sem ler o disco de novo nem deslizar"),
    (r"disco saves de volta: \[disco\.srm\]", "CD/DVD: na volta do jogo, o drive<D>.srm volta a ser disco.srm na pasta do jogo"),
    (r"disco saturn leitor: saturn mednafen_saturn cdrom://drive\d\.cue", "CD/DVD: o tos-jogar abre o Beetle Saturn pelo leitor"),
    (r"disco ps2 aviso: aviso Disco de PlayStation 2 no leitor", "CD/DVD: o disco de PS2 vai para a fileira"),
    (r"disco ps2: (\(SYSTEM\.CNF\) Detected PS2 Disc = cdrom0:\\SLUS_999\.99;1|pulado)",
     "CD/DVD: o LRPS2 abre o disco de PS2 pelo leitor (com BIOS_DO_USUARIO; sem ela, pulado)"),
    (r"cobertura: nenhuma piorou", "nenhuma medida de cobertura piorou"),
    (r"firmware: nenhum fora da lista, licencas presentes", "firmwares só do WHENCE, com as licenças"),
    (r"initrd: microcodigo intel", "microcódigo Intel e AMD na frente do initrd, sem servidor"),
    (r"imagem: hid2hci, nucleo de scrapcade@scrapcade e marca do nucleo certos",
     "a imagem tem o hid2hci e a regra da Dell, e o núcleo tem o nome do ScrapCade e a mesma marca do sistema"),
    (r"telas: (\d+) de \1\b", "o menu em todas as placas de video virtuais"),
]

# resultados esperados da bateria ARM: o teste faz o papel do firmware do Raspberry Pi (config.txt, tryboot.txt), e as
# versoes seguintes vem do servidor falso, uma por etapa
ESPERADO_ARM64 = [
    (r"primeiro boot: pagina em \d+ s", "primeiro boot: o menu abre e a página do sistema responde"),
    (r"(?m)^pagina: 200$", "pagina web"),
    (r"diagnostico: == aparelho: linux,dummy-virt", "diagnóstico pela página: no ARM, a placa na linha do aparelho"),
    (r"diagnostico arm: == processador: 4 núcleos Cortex-A72 \| == firmware da placa: desconhecido",
     "diagnóstico no ARM: os núcleos e o nome do processador, e o firmware da placa (desconhecido na máquina virtual)"),
    (r"lista de arquivos: [\[{]", "página: a lista de arquivos responde"),
    (r"jogo leve: nes \S+, conteudo [1-9]\d*, rodou [1-9]\d*, menu 200", "jogo leve: o jogo de NES abre, roda e o menu volta"),
    (r"disco aviso: aviso Disco de PlayStation no leitor", "CD/DVD: aviso ao pôr o disco no leitor USB"),
    (r"botao no menu: pagina 200, maquina ligada", "botão de energia no menu: as opções de energia, e nada desliga"),
    (r"botao jogando: o jogo fechou e o menu voltou",
     "botão de energia jogando: o jogo fecha como no Select + Start e o menu volta"),
    (r"TV 4K: o menu em 1920x1080", "TV 4K: o menu fica em 1080p (o maior modo até 1920x1080), e a TV amplia"),
    (r"TV 4K: o jogo em 1920x1080, pagina 000 durante o jogo",
     "TV 4K: o jogo abre em 1080p, no modo que o menu escolheu (com o jogo aberto, a página do menu cai)"),
    (r"voltou aviso: aviso A versão nova não ligou neste aparelho\. O ScrapCade voltou para a v\d+\.\d+",
     "aviso de volta: diz para qual versão o ScrapCade voltou (v0.x)"),
    (r"cartao particoes: SCRAPCADE SCRAP-DADOS", "cartão: a SCRAP-DADOS criada no primeiro boot"),
    (r"(?m)^atualizacao boa: baixou$", "atualização: baixa a versão seguinte para a outra pasta"),
    (r"atualizacao boa: tryboot\.txt na b/, pedido de tentativa: [1-9]", "atualização: reinicia pedindo a tentativa única da b/"),
    (r"atualizacao boa: a/ igual", "atualização: a pasta em uso (a/) fica intacta"),
    (r"atualizacao boa: ligou a 99\.0\.1-beta pela b/, config\.txt na b/, tryboot\.txt nao",
     "atualização: a versão seguinte liga pela b/ e fica confirmada"),
    (r"voltar anterior: tryboot\.txt na a/, pedido de tentativa: [1-9]", "versão anterior (y): reinicia pedindo a tentativa única da a/"),
    (r"voltar anterior: ligou a desta compilacao pela a/, config\.txt na a/, tryboot\.txt nao",
     "versão anterior (y): a de antes liga pela a/ e fica confirmada"),
    (r"(?m)^nucleo que trava: baixou$", "núcleo que trava: baixa a versão"),
    (r"nucleo que trava: pela b/, 0 bytes no registro serial", "núcleo que trava: a tentativa da b/ não escreve nada em 60 s"),
    (r"nucleo que trava: depois ligou pela a/, b/tos-falhou: v99\.0\.2-beta, tryboot\.txt nao, tos-tentou nao",
     "núcleo que trava: depois da falta de luz, a a/ volta e a versão fica marcada"),
    (r"(?m)^sistema sem menu: baixou$", "sistema sem menu: baixa a versão"),
    (r"sistema sem menu: o vigia reiniciou antes do prazo \+ 30 s",
     "sistema sem menu: o vigia reinicia antes do prazo + 30 s, sem a linha de tryboot"),
    (r"sistema sem menu: depois ligou pela a/, b/tos-falhou: v99\.0\.3-beta, tryboot\.txt nao, tos-tentou nao",
     "sistema sem menu: a a/ volta e a versão fica marcada"),
    (r"(?m)^squashfs quebrado: baixou$", "squashfs quebrado: baixa a versão"),
    (r"squashfs quebrado: pela b/, a QEMU saiu em \d+ s \(sozinha: sim\), reinicio: [1-9]\d*, pedido de tentativa: 0",
     "squashfs quebrado: o init reinicia sozinho"),
    (r"squashfs quebrado: depois ligou pela a/, b/tos-falhou: v99\.0\.4-beta, tryboot\.txt nao, tos-tentou nao",
     "squashfs quebrado: a a/ volta e a versão fica marcada"),
    (r"luz no download: cortada no meio do download", "luz no download: a luz cai com o download pela metade"),
    (r"(?m)^luz no download: config\.txt igual, a/ igual, tryboot\.txt nao$",
     "luz no download: o config.txt e a a/ ficam iguais, sem tentativa marcada"),
    (r"hash errado: config\.txt igual, a/ igual, tryboot\.txt nao, b/ sem tos-completa",
     "hash errado: o config.txt e a a/ ficam iguais, sem tentativa marcada"),
]
if ARM64:
    ESPERADO = ESPERADO_ARM64


def mini(p):
    return Image.open(p).convert("L").resize((160, 100))


telas = sorted(glob.glob(os.path.join(T, "z_*.ppm")), key=os.path.getmtime)
telas = [p for p in telas if os.path.basename(p)[2:-4] not in SEM_REFERENCIA]
os.makedirs(REF, exist_ok=True)
if GERAR:
    for p in telas:
        mini(p).save(os.path.join(REF, os.path.basename(p)[2:-4] + ".png"))
    print(f"referencias gravadas: {len(telas)} telas em {REF}")

falhas, ok = [], 0
feitas = {os.path.basename(p)[2:-4]: p for p in telas}
for ref in sorted(glob.glob(os.path.join(REF, "*.png"))):
    nome = os.path.basename(ref)[:-4]
    if nome not in feitas:
        falhas.append((nome, "nao foi capturada", None))
        continue
    a, b = mini(feitas[nome]), Image.open(ref).convert("L")
    dif = ImageStat.Stat(ImageChops.difference(a, b)).mean[0] / 2.55
    if dif > LIMITE:
        falhas.append((nome, f"mudou {dif:.0f}%", feitas[nome]))
    else:
        ok += 1
novas = [n for n in feitas if not os.path.exists(os.path.join(REF, n + ".png"))]

resumo = open(os.path.join(T, "resumo.txt"), encoding="utf-8", errors="replace").read()
erros = [d for r, d in ESPERADO if not re.search(r, resumo)]
envios = [l for l in resumo.splitlines() if re.match(r"(envio|capa) ", l)]
erros += [l.strip() for l in envios if not l.rstrip().endswith(": 200")]
total = len(ESPERADO) + len(envios)

print(f"Telas: {ok} iguais, {len(falhas)} com problema" + (f", {len(novas)} novas sem referencia" if novas else ""))
for n, m, _ in falhas:
    print(f"  TELA {n}: {m}")
print(f"Verificacoes: {total - len(erros)} ok, {len(erros)} falharam")
for e in erros:
    print(f"  FALHOU: {e}")

# folha so com as telas que mudaram (lado a lado com a referencia), para olhar sem abrir todas
ruins = [(n, p) for n, _, p in falhas if p]
if ruins:
    folha = Image.new("RGB", (660, 210 * len(ruins)), (40, 40, 40))
    d = ImageDraw.Draw(folha)
    for i, (n, p) in enumerate(ruins):
        folha.paste(Image.open(p).convert("RGB").resize((320, 200)), (0, i * 210))
        folha.paste(Image.open(os.path.join(REF, n + ".png")).convert("RGB").resize((320, 200)), (330, i * 210))
        d.text((4, i * 210 + 2), n + " (agora | referencia)", fill=(255, 255, 0))
    folha.save(os.path.join(T, "falhas.png"))
    print("telas que mudaram: " + ("teste/arm64-telas/falhas.png" if ARM64 else "teste/falhas.png"))
sys.exit(1 if falhas or erros else 0)
