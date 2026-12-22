#!/bin/bash
# Norvald Leitor, 22/12/2026. As funções herdadas, usadas como a pessoa usa (mouse e teclado) numa tela X11 virtual.
# uso: roteiro-uso.sh <binario> <pasta das amostras> <pasta de saida>   (dentro de xvfb-run + dbus-run-session)
set -u
BIN=$(readlink -f "$1"); A=$(readlink -f "$2"); mkdir -p "$3"; S=$(readlink -f "$3")
AQUI=$(dirname "$(readlink -f "$0")")
LOG="$S/uso.log"; : > "$LOG"; RES="$S/resultado.txt"; : > "$RES"
FALHAS=0
export NORVALD_PORTA=nao

ok() { echo "ok      $*" | tee -a "$RES"; }
falha() { echo "FALHOU  $*" | tee -a "$RES"; FALHAS=$((FALHAS + 1)); }
confere() { local nome=$1; shift; if "$@"; then ok "$nome"; else falha "$nome"; foto "falha-$((FALHAS))"; fi; }
foto() { import -window root "$S/$1.png"; }
abrir() { "$BIN" "$@" >>"$LOG" 2>&1 & PID=$!; sleep 5; focar; }
fechar() { kill "$PID" 2>/dev/null; wait "$PID" 2>/dev/null; sleep 1; }
# sem gerente de janelas: o teclado vai para a janela que recebeu o foco
focar() { local w; w=$(xdotool search --onlyvisible --class norvald-leitor 2>/dev/null | tail -1); [ -n "$w" ] && xdotool windowfocus "$w" 2>/dev/null; sleep .5; }
tecla() { xdotool key --clearmodifiers "$@"; sleep 1; }
digitar() { xdotool type --delay 40 "$1"; sleep .5; }
clicar() { xdotool mousemove "$1" "$2" click 1; sleep "${3:-1}"; }
descrever() { gdbus call --session --dest org.norvald.Leitor --object-path /org/norvald/Leitor/window/1 --method org.gtk.Actions.Describe "$1" 2>>"$LOG"; }
acao() { gdbus call --session --dest org.norvald.Leitor --object-path /org/norvald/Leitor/window/1 --method org.gtk.Actions.Activate "$1" '[]' '{}' >/dev/null 2>>"$LOG"; sleep 2; }
habilitada() { descrever "$1" | grep -q '^((true'; }
desabilitada() { descrever "$1" | grep -q '^((false'; }
ligada() { descrever "$1" | grep -q '<true>'; }
desligada() { descrever "$1" | grep -q '<false>'; }
salvar_como() { tecla ctrl+s; sleep 2; foto "$2"; tecla ctrl+a; digitar "$1"; tecla Return; sleep 3; }
pdf() { python3 "$AQUI/conferir_pdf.py" "$@"; }

cp "$A/texto.pdf" "$A/atalhos.pdf"
abrir "$A/atalhos.pdf"
tecla ctrl+f
confere "atalho Ctrl+F abre a busca" ligada toggle-find
tecla Escape
confere "atalho Esc fecha a busca" desligada toggle-find
tecla F9
confere "atalho F9 esconde a lateral" desligada show-side-pane
tecla F9
confere "atalho F9 devolve a lateral" ligada show-side-pane
confere "há próxima página no começo" habilitada go-next-page
tecla ctrl+End
confere "atalho Ctrl+End vai à última página" desabilitada go-next-page
tecla ctrl+Home
confere "atalho Ctrl+Home volta à primeira" desabilitada go-previous-page
tecla ctrl+w
sleep 2
confere "atalho Ctrl+W fecha a janela" bash -c "! kill -0 $PID 2>/dev/null"
fechar

cp "$A/texto.pdf" "$A/anotar.pdf"
abrir "$A/anotar.pdf"
acao select-all
acao highlight-annotation
salvar_como "$A/anotado.pdf" u1-salvar
confere "anotação criada e salva no PDF" pdf destaque "$A/anotado.pdf"
fechar

cp "$A/formulario.pdf" "$A/ficha.pdf"
abrir "$A/ficha.pdf"
foto u2-formulario
read -r X Y < <(python3 "$AQUI/conferir_pdf.py" campo "$S/u2-formulario.png")
clicar "${X:-0}" "${Y:-0}"
# sem Ctrl+A aqui: apagar o valor antigo letra por letra
sleep 1
xdotool key End; xdotool key --repeat 30 --delay 30 BackSpace; sleep .5
digitar "Mapa das mares"
tecla Tab
salvar_como "$A/preenchido.pdf" u3-salvar
confere "formulário preenchido e salvo" pdf campo-valor "$A/preenchido.pdf" volume "Mapa das mares"
fechar

abrir "$A/senha.pdf"
confere "documento com senha começa bloqueado" desabilitada select-all
digitar "amostra"
tecla Return
sleep 3
foto u4-desbloqueado
confere "senha certa desbloqueia" habilitada select-all
fechar

cp "$A/texto.pdf" "$A/vivo.pdf"
abrir "$A/vivo.pdf"
confere "antes de mudar o arquivo há 5 páginas" habilitada go-next-page
cp "$A/formulario.pdf" "$A/vivo.pdf"
sleep 6
foto u5-recarregado
confere "recarrega sozinho quando o arquivo muda" desabilitada go-next-page
fechar

abrir
foto u6-recentes
antes=$(grep -c "abrir: janela=carregada" "$LOG")
clicar 140 215 5
foto u7-cartao
confere "clicar num cartão recente abre o documento" test "$(grep -c 'abrir: janela=carregada' "$LOG")" -gt "$antes" -o "$(xdotool search --onlyvisible --name '\.pdf' 2>/dev/null | wc -l)" -gt 0
fechar

# arrastar e soltar: uma janelinha de origem fora do Leitor
abrir
python3 "$AQUI/arrastar.py" "$A/texto.pdf" >>"$LOG" 2>&1 & O=$!
sleep 3
xdotool mousemove 1330 80 mousedown 1; sleep 1
for x in 1300 1200 1000 800 600; do xdotool mousemove $x 400; sleep .3; done
xdotool mouseup 1; sleep 5
foto u8-arrastado
focar
confere "arrastar um arquivo para a janela abre" habilitada go-next-page
kill $O 2>/dev/null; fechar

# impressão para PDF pelo diálogo (sem CUPS, o único destino é o arquivo)
abrir "$A/texto.pdf"
rm -f "$PWD"/texto.pdf "$PWD"/output.pdf
tecla ctrl+p
sleep 3
# o destino "Imprimir para arquivo" vem sem seleção
clicar 322 250
foto u9-imprimir
clicar 931 650
sleep 8
# o diálogo sugere o nome do documento, na pasta atual
SAIU=$(find "$HOME" "$PWD" -maxdepth 1 \( -name texto.pdf -o -name output.pdf \) -newer "$A/texto.pdf" 2>/dev/null | head -1)
confere "impressão para PDF gera as 5 páginas" pdf paginas "${SAIU:-/nada}" 5
fechar

echo "falhas de uso: $FALHAS" | tee -a "$RES"
[ "$FALHAS" -eq 0 ]
