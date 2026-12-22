#!/bin/bash
# Norvald Leitor, 21/12/2026. Abre o Leitor nas amostras, confere o registro e fotografa as telas.
# uso: roteiro.sh <binario> <pasta das amostras> <pasta de saida>
# Roda dentro de dbus-run-session, com HOME descartável. CAPTURA troca o comando de foto.
set -u
BIN=$(readlink -f "$1"); A=$(readlink -f "$2"); mkdir -p "$3"; SAIDA=$(readlink -f "$3")
CAPTURA=${CAPTURA:-import -window root}
LOG="$SAIDA/leitor.log"; : > "$LOG"
FALHAS=0
PORTA=18794
export NORVALD_PORTA=127.0.0.1:$PORTA

falha() { echo "FALHOU: $*"; FALHAS=$((FALHAS + 1)); }
foto() { $CAPTURA "$SAIDA/$1.png" || falha "foto $1"; }
chamar() { timeout 15 "$BIN" "$@" >>"$LOG" 2>&1; }
abrir() { "$BIN" "$@" >>"$LOG" 2>&1 & PID=$!; sleep "${ESPERA:-5}"; }
acao() {
  gdbus call --session --dest org.norvald.Leitor --object-path /org/norvald/Leitor/window/1 \
    --method org.gtk.Actions.Activate "$1" '[]' '{}' >/dev/null 2>>"$LOG" || falha "ação $1"
  sleep "${2:-2}"
}
fechar() { kill "$PID" 2>/dev/null; wait "$PID" 2>/dev/null; sleep 1; }
no_log() { grep -q -- "$1" "$LOG" || falha "não apareceu no registro: $1"; }
ultimo() { grep -- "$1" "$LOG" | tail -1; }

python3 "$(dirname "$0")/motor_de_mentira.py" "$PORTA" "$A" & MOTOR=$!
trap 'kill $MOTOR 2>/dev/null' EXIT
sleep 1
# clique por coordenada só na tela virtual X11 do CI
clicar() { command -v xdotool >/dev/null && [ -z "${WAYLAND_DISPLAY:-}" ] && xdotool mousemove "$1" "$2" click 1; sleep "${3:-2}"; }

abrir "$A/texto.pdf"
foto 02-documento-lateral

chamar -i 3 -l "o astrolábio de latão" "$A/texto.pdf"; sleep 3
foto 03-citacao
no_log "abrir: janela=existente"
ultimo "citacao:" | grep -q "pagina=3 achou=sim" || falha "citação na página 3"

chamar -i 3 -l "o astrolábio de latão esperava por alguém que soubesse ler as estrelas sem pressa" "$A/texto.pdf"; sleep 3
foto 04-citacao-duas-linhas
ultimo "citacao:" | grep -q "pagina=3 achou=sim" || falha "citação de duas linhas"

chamar 'norvald://obra/texto.pdf#4:1?t=caderno%20verde'; sleep 3
foto 05-link-norvald
ultimo "citacao:" | grep -q "pagina=4 achou=sim" || falha "link norvald"

chamar 'norvald://obra/texto.pdf#2:1?v=0000000000000000&t=frase%20que%20nao%20existe%20aqui'; sleep 3
foto 06-nao-achado-e-versao
ultimo "citacao:" | grep -q "pagina=2 achou=nao" || falha "trecho inexistente"

acao escape
chamar -l cobre "$A/texto.pdf"; sleep 3
foto 07-busca
acao escape

acao inverted-colors 3
foto 08-escuro
acao inverted-colors
acao dual-page 3
foto 09-duas-paginas
acao dual-page
acao toggle-edit-annots
foto 10-anotacoes
acao toggle-edit-annots
acao toggle-menu
foto 11-menu
acao escape
acao add-bookmark
acao show-properties 3
foto 12-propriedades
fechar

ESTADO=$(ls "$HOME"/.local/state/norvald-leitor/docs/*.ini 2>/dev/null | head -1)
if [ -z "$ESTADO" ]; then
  falha "nada guardado em ~/.local/state/norvald-leitor"
else
  grep -q '^page=' "$ESTADO" || falha "estado sem página"
  grep -q 'gina' "$ESTADO" || falha "estado sem o marcador"
  grep -qi 'astrol\|texto\.pdf' "$ESTADO" && falha "estado guardou nome ou conteúdo do documento"
  # sumário aberto ao reabrir
  printf '[doc]\nsidebar_page=links\nsidebar_visibility=1\npage=0\n' > "$ESTADO"
  abrir "$A/texto.pdf"
  foto 13-sumario
  fechar
fi

# ligações do motor e arquivo movido (depois do estado, para não mexer nele)
abrir "$A/texto.pdf"
no_log "ligacoes: 3"
clicar 80 201
foto 19-ligacoes
clicar 100 285 4
foto 20-ligacao-aberta
chamar 'norvald://obra/mudou.pdf#1:1'; sleep 3
foto 21-arquivo-movido
grep -q "link: " "$LOG" && falha "erro de link com o motor ligado"
fechar

abrir "$A/formulario.pdf"
foto 14-formulario
fechar

abrir "$A/senha.pdf"
foto 15-senha
fechar

abrir -i 2 -l "qualquer trecho" "$A/escaneado.pdf"
foto 16-escaneado
ultimo "citacao:" | grep -q "pagina=2 achou=nao" || falha "escaneado"
acao presentation 3
foto 17-apresentacao
fechar

abrir
foto 01-inicio
fechar

kill $MOTOR; wait $MOTOR 2>/dev/null
abrir 'norvald://obra/texto.pdf#1:1'
foto 18-motor-desligado
no_log "O motor está desligado"
fechar

grep -E "CRITICAL|WARNING|Segmentation" "$LOG" | sed 's/:[0-9:.]*:/:/' | sort | uniq -c | sort -rn > "$SAIDA/avisos.txt"
echo "--- avisos do GTK/GLib ---"; head -30 "$SAIDA/avisos.txt"
echo "falhas: $FALHAS"
[ "$FALHAS" -eq 0 ]
