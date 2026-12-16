# ScrapCade: o jogo do leitor de CD/DVD por fora do RetroArch (o tos-jogar carrega este arquivo; so POSIX, para o
# busybox ash). O RetroArch abre o leitor por cdrom://drive<D>.cue, que le o /dev/sg<D> (um digito so), e da aos saves
# o nome "drive<D>": antes do jogo o save do disco (disco.*) vira drive<D>.*, e depois volta a ser disco.*, na pasta
# propria do jogo. Assim cada jogo tem os seus saves, em qualquer leitor.
: "${DEVS:=/dev}"   # o teste troca por uma pasta de mentira

# Nome da pasta do jogo: "", ".", ".." e nomes com "/" viram "sem-nome"
disco_pasta() {
  case "$1" in
    "" | . | .. | */*) echo sem-nome ;;
    *) echo "$1" ;;
  esac
}

# Pasta dos estados (voltar de onde parou) de um disco, dentro da pasta do jogo: o save do cartao de memoria e um so
# para todos os discos do jogo, mas o estado de um disco nao abre no outro. A marca vem do menu (8 digitos
# hexadecimais, do indice de faixas); fora disso vira "sem-marca".
disco_estados() {
  case "$2" in
    "" | *[!0-9a-f]*) echo "$1/estados/sem-marca" ;;
    *) echo "$1/estados/$2" ;;
  esac
}

# DISCO_D: o digito do cdrom://drive<D>.cue para o leitor sg<N>. De 0 a 9 e o proprio N. Acima de 9: o primeiro
# digito de 9 a 0 sem $DEVS/sg<d>, com o link $DEVS/sg<d> -> $DEVS/sgN em DISCO_LINK (o tos-jogar apaga depois).
# N vazio ou sem digito livre: sai com 1.
disco_digito() {
  DISCO_D=""
  DISCO_LINK=""
  case "$1" in
    "" | *[!0-9]*) return 1 ;;
  esac
  if [ "$1" -le 9 ]; then
    DISCO_D=$1
    return 0
  fi
  for _dd in 9 8 7 6 5 4 3 2 1 0; do
    if [ -e "$DEVS/sg$_dd" ] || [ -L "$DEVS/sg$_dd" ]; then continue; fi
    ln -s "$DEVS/sg$1" "$DEVS/sg$_dd" 2>/dev/null || return 1
    DISCO_D=$_dd
    DISCO_LINK=$DEVS/sg$_dd
    return 0
  done
  return 1
}

# Antes do jogo: sobras de um jogo que nao voltou (desligou no meio: drive[0-9].*) voltam a ser disco.*; depois
# disco.* vira drive<D>.*
disco_antes() {
  for _df in "$1"/drive[0-9].*; do
    [ -e "$_df" ] || continue
    _db=${_df##*/}
    mv -f "$_df" "$1/disco.${_db#drive?.}"
  done
  for _df in "$1"/disco.*; do
    [ -e "$_df" ] || continue
    _db=${_df##*/}
    mv -f "$_df" "$1/drive$2.${_db#disco.}"
  done
}

# Depois do jogo: drive<D>.* volta a ser disco.*
disco_depois() {
  for _df in "$1/drive$2".*; do
    [ -e "$_df" ] || continue
    _db=${_df##*/}
    mv -f "$_df" "$1/disco.${_db#drive$2.}"
  done
}
