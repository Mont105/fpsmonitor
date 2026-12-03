#!/bin/bash
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
"$DIR/compilar.sh"
CAPAS="${XDG_DATA_HOME:-$HOME/.local/share}/vulkan/implicit_layer.d"
BIN="$HOME/.local/bin"
mkdir -p "$CAPAS" "$BIN"
sed "s|@DIR@|$DIR|" "$DIR/VkLayer_MONT_fps.json.in" > "$CAPAS/VkLayer_MONT_fps.json"
for s in mont-fps mont-fps-ocultar mont-fps-gui; do
  ln -sf "$DIR/bin/$s" "$BIN/$s"
done
echo "Capa Vulkan instalada en $CAPAS"
echo "Lanzadores en $BIN: mont-fps, mont-fps-ocultar, mont-fps-gui"
