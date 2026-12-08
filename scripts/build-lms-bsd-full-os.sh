#!/bin/sh
set -eu

# build-lms-bsd-full-os.sh (v6.0 COMPLETO)
# Integra TODO en un solo sistema operativo real e instalable:
#  1) Nucleo monolitico centralizado (`LMSBSD` + `lms_guardian.ko`) con personalidades ABI integradas
#  2) Servicio unificado `lmsd` + despachador universal `lms-exec` (BSD ELF, Linux ELF, APK, Mach-O)
#  3) Entorno grafico 100% propio `LMS-DE` compilado desde cero (lms-wm, lms-shell, lms-term, lms-files)
#     SIN depender de xterm, pcmanfm ni openbox.
#     (Soporta compilacion en C Puro por defecto, o Rust moderno pasando LMS_DE_LANG=rust)
#  4) Personalidad ABI Debian + Android Translation Layer (APKs nativos sin VM)
#  5) Generacion real de ISO (`LMS-BSD-OS-6.0-Full-amd64.iso`) e imagen USB (`LMS-BSD-OS-6.0-Full-amd64.img`).

WORKDIR="$(cd "$(dirname "$0")/.." && pwd)"
SRC_DIR="/usr/src"
WORK_ROOT="/usr/obj/lms_bsd_full_v6_root"
ISO_OUT="$WORKDIR/LMS-BSD-OS-6.0-Full-amd64.iso"
IMG_OUT="$WORKDIR/LMS-BSD-OS-6.0-Full-amd64.img"
LMS_DE_LANG="${LMS_DE_LANG:-c}"

echo "=================================================================="
echo "  CONSTRUCTOR COMPLETO LMS-BSD OS v6.0 (NUCLEO + MULTI-ABI + LMS-DE)"
echo "  Edicion seleccionada para LMS-DE: $LMS_DE_LANG"
echo "=================================================================="

if [ "$(id -u)" -ne 0 ]; then
	echo "[!] Ejecuta como root: sh $0"
	exit 1
fi

if [ ! -d "$SRC_DIR/sys" ]; then
	echo "[!] Falta el codigo fuente de FreeBSD en $SRC_DIR."
	echo "    Ejecuta primero:"
	echo "    pkg install -y git && git clone -b releng/15.1 https://git.freebsd.org/src.git /usr/src"
	exit 1
fi

echo "[1/8] Integrando nucleo monolitico LMSBSD y modulo lms_guardian en /usr/src..."
mkdir -p "$SRC_DIR/sys/modules/lms_guardian"
cp "$WORKDIR/sys/modules/lms_guardian/lms_guardian.c" "$SRC_DIR/sys/modules/lms_guardian/"
cp "$WORKDIR/sys/modules/lms_guardian/Makefile" "$SRC_DIR/sys/modules/lms_guardian/"
cp "$WORKDIR/sys/amd64/conf/LMSBSD" "$SRC_DIR/sys/amd64/conf/LMSBSD"

NCPU=$(sysctl -n hw.ncpu)
make -C "$SRC_DIR" -j"$NCPU" buildworld
make -C "$SRC_DIR" -j"$NCPU" buildkernel KERNCONF=LMSBSD

echo "[2/8] Instalando sistema base y kernel en $WORK_ROOT..."
rm -rf "$WORK_ROOT"
mkdir -p "$WORK_ROOT"
make -C "$SRC_DIR" DESTDIR="$WORK_ROOT" installworld
make -C "$SRC_DIR" DESTDIR="$WORK_ROOT" distribution
make -C "$SRC_DIR" DESTDIR="$WORK_ROOT" installkernel KERNCONF=LMSBSD

echo "[3/8] Compilando nucleo de servicios (lmsd y despachador universal lms-exec)..."
mkdir -p "$WORK_ROOT/usr/local/bin" "$WORK_ROOT/usr/local/sbin" \
         "$WORK_ROOT/usr/local/etc/rc.d" "$WORK_ROOT/etc/skel" \
         "$WORK_ROOT/compat/debian" "$WORK_ROOT/compat/darwin"

cc -O2 "$WORKDIR/core/lmsd/lmsd.c" -o "$WORK_ROOT/usr/local/bin/lmsd"
cc -O2 "$WORKDIR/core/lms-abi/lms-exec.c" -o "$WORK_ROOT/usr/local/bin/lms-exec"
chmod 0755 "$WORK_ROOT/usr/local/bin/lmsd" "$WORK_ROOT/usr/local/bin/lms-exec"

for bin in lms-control-panel lms-linux lms-debian lms-run-apk lms-darwin-setup lms-run-win; do
    cp "$WORKDIR/overlay/usr/local/bin/$bin" "$WORK_ROOT/usr/local/bin/"
    chmod 0755 "$WORK_ROOT/usr/local/bin/$bin"
done

cp "$WORKDIR/overlay/usr/local/sbin/lmsbsd-install" "$WORK_ROOT/usr/local/sbin/"
chmod 0755 "$WORK_ROOT/usr/local/sbin/lmsbsd-install"

cp "$WORKDIR/overlay/usr/local/etc/rc.d/lmsd" "$WORK_ROOT/usr/local/etc/rc.d/"
chmod 0555 "$WORK_ROOT/usr/local/etc/rc.d/lmsd"

echo "[4/8] Instalando servidor grafico Xorg minimo y compilando LMS-DE propio (cero xterm/pcmanfm)..."
mount -t devfs devfs "$WORK_ROOT/dev"
cp /etc/resolv.conf "$WORK_ROOT/etc/resolv.conf"

chroot "$WORK_ROOT" env ASSUME_ALWAYS_YES=YES pkg bootstrap -f
chroot "$WORK_ROOT" env ASSUME_ALWAYS_YES=YES pkg install -y \
    xorg-minimal libX11 firefox slim zenity sudo bash debootstrap \
    drm-kmod xf86-video-vesa xf86-video-scfb xf86-input-libinput \
    wine wine-gecko wine-mono vulkan-tools

# Compilar las 4 herramientas propias del entorno grafico en C puro (lms-wm, lms-shell, lms-term, lms-files)
mkdir -p "$WORK_ROOT/tmp/lmsde_build"
cp "$WORKDIR/desktop/c_edition/lms-wm/lms-wm.c" "$WORK_ROOT/tmp/lmsde_build/"
cp "$WORKDIR/desktop/c_edition/lms-shell/lms-shell.c" "$WORK_ROOT/tmp/lmsde_build/"
cp "$WORKDIR/desktop/c_edition/lms-term/lms-term.c" "$WORK_ROOT/tmp/lmsde_build/"
cp "$WORKDIR/desktop/c_edition/lms-files/lms-files.c" "$WORK_ROOT/tmp/lmsde_build/"

chroot "$WORK_ROOT" cc -O2 /tmp/lmsde_build/lms-wm.c -I/usr/local/include -L/usr/local/lib -lX11 -o /usr/local/bin/lms-wm
chroot "$WORK_ROOT" cc -O2 /tmp/lmsde_build/lms-shell.c -I/usr/local/include -L/usr/local/lib -lX11 -o /usr/local/bin/lms-shell
chroot "$WORK_ROOT" cc -O2 /tmp/lmsde_build/lms-term.c -I/usr/local/include -L/usr/local/lib -lX11 -lutil -o /usr/local/bin/lms-term
chroot "$WORK_ROOT" cc -O2 /tmp/lmsde_build/lms-files.c -I/usr/local/include -L/usr/local/lib -lX11 -o /usr/local/bin/lms-files

# Si se pidio LMS_DE_LANG=rust, compilar y reemplazar lms-wm y lms-shell con la edicion Rust
if [ "$LMS_DE_LANG" = "rust" ]; then
    echo "    -> Compilando edicion Rust de LMS-DE (lms-wm y lms-shell)..."
    chroot "$WORK_ROOT" env ASSUME_ALWAYS_YES=YES pkg install -y rust
    cp -r "$WORKDIR/desktop/rust_edition" "$WORK_ROOT/tmp/lmsde_build/rust"
    chroot "$WORK_ROOT" sh -c "cd /tmp/lmsde_build/rust && cargo build --release"
    cp "$WORK_ROOT/tmp/lmsde_build/rust/target/release/lms-wm" "$WORK_ROOT/usr/local/bin/lms-wm"
    cp "$WORK_ROOT/tmp/lmsde_build/rust/target/release/lms-shell" "$WORK_ROOT/usr/local/bin/lms-shell"
fi

chmod 0755 /usr/local/bin/lms-wm /usr/local/bin/lms-shell /usr/local/bin/lms-term /usr/local/bin/lms-files 2>/dev/null || true
chmod 0755 "$WORK_ROOT/usr/local/bin/lms-wm" "$WORK_ROOT/usr/local/bin/lms-shell" \
           "$WORK_ROOT/usr/local/bin/lms-term" "$WORK_ROOT/usr/local/bin/lms-files"
rm -rf "$WORK_ROOT/tmp/lmsde_build"

echo "[5/8] Construyendo personalidad ABI Debian + ATL (APKs nativos) en /compat/debian..."
chroot "$WORK_ROOT" debootstrap --arch=amd64 bookworm /compat/debian http://deb.debian.org/debian/
mount -t linprocfs none "$WORK_ROOT/compat/debian/proc"
mount -t linsysfs none "$WORK_ROOT/compat/debian/sys"
mount -t devfs none "$WORK_ROOT/compat/debian/dev"

chroot "$WORK_ROOT/compat/debian" /bin/bash -c "
export DEBIAN_FRONTEND=noninteractive
dpkg --add-architecture i386
apt-get update -qq
apt-get install -y -qq --no-install-recommends ca-certificates curl libgtk-4-1 libglib2.0-0 vulkan-tools mesa-vulkan-drivers mesa-vulkan-drivers:i386 libgl1-mesa-dri libgl1-mesa-dri:i386 libgl1:i386 libglx-mesa0:i386 libvulkan1 libvulkan1:i386
apt-get install -y -qq steam 2>/dev/null || true
apt-get install -y -qq android-translation-layer 2>/dev/null || true
apt-get clean
"

# Helper gamer: lms-steam
cat > "$WORK_ROOT/usr/local/bin/lms-steam" <<'EOS'
#!/bin/sh
set -eu
DEBIAN_ROOT="/compat/debian"
mount | grep -q "$DEBIAN_ROOT/proc" || mount -t linprocfs none "$DEBIAN_ROOT/proc"
mount | grep -q "$DEBIAN_ROOT/sys"  || mount -t linsysfs none "$DEBIAN_ROOT/sys"
mount | grep -q "$DEBIAN_ROOT/dev"  || mount -t devfs none "$DEBIAN_ROOT/dev"
exec chroot "$DEBIAN_ROOT" /usr/bin/steam "$@"
EOS
chmod 0755 "$WORK_ROOT/usr/local/bin/lms-steam"

umount -f "$WORK_ROOT/compat/debian/proc" "$WORK_ROOT/compat/debian/sys" "$WORK_ROOT/compat/debian/dev" || true

echo "[6/8] Configurando arranque directo en LMS-DE propio, usuarios y servicios..."
cat > "$WORK_ROOT/etc/os-release" <<'EOF'
NAME="LMS-BSD OS"
VERSION="6.0"
ID=lmsbsd
ID_LIKE=freebsd
VERSION_ID="6.0"
PRETTY_NAME="LMS-BSD OS 6.0 Full (Hibrido-Monolitico + LMS-DE Propio)"
EOF

cat > "$WORK_ROOT/boot/loader.conf" <<'EOF'
lms_guardian_load="YES"
linux_load="YES"
linux64_load="YES"
linprocfs_load="YES"
linsysfs_load="YES"
fdescfs_load="YES"
tmpfs_load="YES"
autoboot_delay="3"
EOF

cat > "$WORK_ROOT/etc/rc.conf" <<'EOF'
hostname="lms-bsd"
linux_enable="YES"
lmsd_enable="YES"
dbus_enable="YES"
slim_enable="YES"
sndiod_enable="YES"
ifconfig_DEFAULT="DHCP"
sshd_enable="YES"
kld_list="i915kms amdgpu"
EOF

echo 'exec /usr/local/bin/lms-wm' > "$WORK_ROOT/etc/skel/.xinitrc"

chroot "$WORK_ROOT" sh -c '
echo "lms" | pw usermod root -h 0
pw useradd lms -m -s /usr/local/bin/bash -G wheel,video,operator
echo "lms" | pw usermod lms -h 0
echo "%wheel ALL=(ALL:ALL) NOPASSWD: ALL" > /usr/local/etc/sudoers.d/wheel
'

sed -i '' 's/^#default_user.*/default_user        lms/' "$WORK_ROOT/usr/local/etc/slim.conf"
sed -i '' 's/^#auto_login.*/auto_login          yes/' "$WORK_ROOT/usr/local/etc/slim.conf"

cat > "$WORK_ROOT/etc/fstab" <<'EOF'
/dev/iso9660/LMS_BSD_OS  /                    cd9660     ro             0 0
tmpfs                    /tmp                 tmpfs      rw,mode=1777   0 0
tmpfs                    /var/run             tmpfs      rw,mode=755    0 0
linprocfs                /compat/debian/proc  linprocfs  rw             0 0
linsysfs                 /compat/debian/sys   linsysfs   rw             0 0
devfs                    /compat/debian/dev   devfs      rw             0 0
EOF

umount "$WORK_ROOT/dev"

echo "[7/8] Generando ISO booteable completa..."
makefs -t cd9660 -o rockridge -o label="LMS_BSD_OS" -o bootimage="i386;$WORK_ROOT/boot/cdboot" -o no-emul-boot "$ISO_OUT" "$WORK_ROOT"

echo "[8/8] Generando imagen USB booteable directa (.img)..."
makefs -t ffs -B little -s 6g "$WORKDIR/rootfs.ufs" "$WORK_ROOT"
mkimg -s gpt -b "$WORK_ROOT/boot/pmbr" \
    -p efi:="$WORK_ROOT/boot/boot1.efifat" \
    -p freebsd-boot:="$WORK_ROOT/boot/gptboot" \
    -p freebsd-ufs:="$WORKDIR/rootfs.ufs" \
    -o "$IMG_OUT"
rm -f "$WORKDIR/rootfs.ufs"

echo "=================================================================="
echo "  LMS-BSD OS v6.0 COMPLETO GENERADO CON EXITO:"
echo "    ISO Booteable: $ISO_OUT"
echo "    Imagen USB:    $IMG_OUT"
echo "  Usuario: lms / root | Password: lms"
echo "=================================================================="
