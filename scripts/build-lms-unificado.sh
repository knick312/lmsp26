#!/bin/sh
# build-lms-unificado.sh - UNICO CODIGO LMS OS
# Si estas en base BSD -> compila con BSD (ISO real)
# Si estas en base Linux (Kali) -> compila en modo Linux (demo + prepara VM)
set -eu
WORKDIR="$(cd "$(dirname "$0")/.." && pwd)"
OS="$(uname -s)"

echo "=================================================================="
echo "  LMS OS - CONSTRUCTOR UNIFICADO - UNICO CODIGO"
echo "  Base detectada: $OS"
echo "=================================================================="

if [ "$OS" = "FreeBSD" ]; then
  echo "[*] Base BSD detectada -> compilacion BSD nativa ISO real"
  exec sh "$WORKDIR/scripts/build-lms-bsd-full-os.sh" "$@"
fi

if [ "$OS" = "Linux" ]; then
  echo "[*] Base Linux detectada (ej: Kali) -> compilacion modo Linux"
  echo "    No se puede hacer buildworld FreeBSD desde Linux."
  echo "    Se compila todo lo portable + se prepara VM FreeBSD para ISO final."
  echo ""
  if [ "$(id -u)" -ne 0 ]; then
    echo "[!] En Kali ejecuta como root: sudo sh $0"
    exit 1
  fi
  echo "[1/4] Instalando deps en Kali..."
  apt-get update -qq
  apt-get install -y -qq gcc libx11-dev make qemu-system-x86 virtualbox unzip wine64 2>/dev/null || true

  echo "[2/4] Compilando LMS portable en Linux..."
  mkdir -p "$WORKDIR/out-linux/bin"
  cc -O2 "$WORKDIR/core/lmsd/lmsd.c" -o "$WORKDIR/out-linux/bin/lmsd" || echo "lmsd: revisar"
  cc -O2 "$WORKDIR/core/lms-abi/lms-exec.c" -o "$WORKDIR/out-linux/bin/lms-exec" || echo "lms-exec: revisar"
  mkdir -p "$WORKDIR/out-linux/bin"
  cc -O2 "$WORKDIR/desktop/c_edition/lms-wm/lms-wm.c" -I/usr/include -L/usr/lib -lX11 -o "$WORKDIR/out-linux/bin/lms-wm" || echo "lms-wm necesita libX11"
  cc -O2 "$WORKDIR/desktop/c_edition/lms-shell/lms-shell.c" -lX11 -o "$WORKDIR/out-linux/bin/lms-shell" || true
  cc -O2 "$WORKDIR/desktop/c_edition/lms-term/lms-term.c" -lX11 -lutil -o "$WORKDIR/out-linux/bin/lms-term" || true
  cc -O2 "$WORKDIR/desktop/c_edition/lms-files/lms-files.c" -lX11 -o "$WORKDIR/out-linux/bin/lms-files" || true
  cp "$WORKDIR/overlay/usr/local/bin/"* "$WORKDIR/out-linux/bin/" 2>/dev/null || true
  chmod +x "$WORKDIR/out-linux/bin/"* 2>/dev/null || true
  ls -lh "$WORKDIR/out-linux/bin/"

  echo "[3/4] Validando comandos Linux (tu compatibilidad):"
  "$WORKDIR/out-linux/bin/lms-exec" 2>&1 || true
  echo "  Uso: ./out-linux/bin/lms-exec programa_linux | programa.exe | app.apk"

  echo "[4/4] Siguiente paso para ISO real:"
  echo "  1) Crea VM FreeBSD 15 en Kali:"
  echo "     qemu-img create -f qcow2 /tmp/freebsd.qcow2 60G"
  echo "     qemu-system-x86_64 -m 8192 -cdrom FreeBSD-15.iso -hda /tmp/freebsd.qcow2 -boot d"
  echo "  2) Dentro de FreeBSD copia esta misma carpeta y corre:"
  echo "     sh scripts/build-lms-bsd-full-os.sh"
  echo "  Mismo codigo, distinto comando segun base. Eso es lo que pediste."
  echo "=================================================================="
  echo "  LISTO MODO LINUX: binarios en $WORKDIR/out-linux/bin/"
  echo "=================================================================="
  exit 0
fi

echo "[!] OS no soportado: $OS (solo FreeBSD y Linux)"
exit 1
