#!/bin/zsh
# Dois cliques: manda o controle do Mac para o PC e abre o Moonlight.
DIR="$(cd "$(dirname "$0")" && pwd)"
IPF="$DIR/ip-do-pc.txt"
clear
echo "=== Controle Xbox 360 -> PC ==="
if [ ! -s "$IPF" ]; then
  echo "Primeira vez: digite o IP do PC no Tailscale (começa com 100.) e aperte Enter:"
  read ip; echo "$ip" > "$IPF"
fi
IP=$(cat "$IPF")
echo "PC: $IP   (para trocar, apague o arquivo ip-do-pc.txt)"

# O Chrome "segura" o controle (tem driver próprio). Se estiver segurando, oferece fechar.
if ioreg -r -n Controller -l -w0 2>/dev/null | grep -q '"IOUserClientCreator" = "pid [0-9]*, Google Chrome'; then
  echo
  echo "O Google Chrome está segurando o controle, e assim o PC não recebe nada."
  echo "Aperte ENTER para fechar o Chrome (as abas voltam quando abrir de novo),"
  echo "ou feche esta janela para cancelar."
  read
  osascript -e 'quit app "Google Chrome"'
  for i in {1..20}; do pgrep -x "Google Chrome" >/dev/null || break; sleep 0.5; done
fi

echo "Para parar: feche esta janela."
echo
[ -d /Applications/Moonlight.app ] && open -a Moonlight
[ -x "$DIR/xbox360" ] || make -C "$DIR" >/dev/null || { echo "Não consegui compilar. Rode: xcode-select --install"; read; exit 1; }
exec "$DIR/xbox360" "$IP"
