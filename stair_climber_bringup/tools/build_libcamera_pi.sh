#!/bin/bash
# build_libcamera_pi.sh: compila libcamera en la Raspberry Pi 3B del robot, solo con lo de la Pi 3 (rpi/vc4), con
# los módulos IPA firmados. Hace falta porque el IPA de ros-jazzy-libcamera tiene la firma rota: libcamera lo
# ejecuta aislado y se cae, y camera_ros no publica imágenes (README principal, paso 1b).
#
#   ./build_libcamera_pi.sh            instala las dependencias, descarga, compila e instala en ~/libcamera_ws
#   ./build_libcamera_pi.sh <carpeta>  lo mismo en otra carpeta
#   JOBS=1 ./build_libcamera_pi.sh     menos trabajos en paralelo (por defecto 2: la Pi 3B tiene 1 GB de RAM)
#
# Se puede repetir: lo ya descargado y compilado no se rehace. ≈ 50 min la primera vez (Pi 3B, -j2, 2026-12-16).
# Después, cargar el entorno tras el de ROS:  source ~/libcamera_ws/setup.bash
set -euo pipefail

VERSION=v0.8.0   # la misma que ros-jazzy-libcamera, para que camera_ros (paquete o thirdparty.repos) funcione igual
WS=$(realpath -m "${1:-$HOME/libcamera_ws}")
JOBS=${JOBS:-2}
SUDO=; [ "$(id -u)" -ne 0 ] && SUDO=sudo

$SUDO apt-get install -y --no-install-recommends git meson ninja-build pkg-config python3-yaml python3-ply \
  python3-jinja2 libyaml-dev libssl-dev openssl

mkdir -p "$WS"
cd "$WS"
[ -d libcamera ] || git clone --depth 1 -b "$VERSION" https://git.libcamera.org/libcamera/libcamera.git
cd libcamera

OPTS=(--buildtype=release --prefix="$WS/install" -Dpipelines=rpi/vc4 -Dipas=rpi/vc4
      -Dcam=disabled -Dqcam=disabled -Dgstreamer=disabled -Dpycamera=disabled -Dv4l2=disabled
      -Ddocumentation=disabled -Dtest=false -Dlc-compliance=disabled -Dtracing=disabled -Dudev=disabled
      -Drpi-awb-nn=disabled -Dsoftisp-gpu=disabled -Dlibdw=disabled -Dlibunwind=disabled -Dapps-output-dng=disabled)
if [ -d build ]; then meson configure build "${OPTS[@]}"; else meson setup build "${OPTS[@]}"; fi
# Sin libcrypto/openssl los IPA no se firman y se vuelve al mismo fallo.
grep -q "IPA modules signed with" build/meson-logs/meson-log.txt || { echo "ERROR: IPA sin firmar" >&2; exit 1; }

ninja -C build -j "$JOBS"
ninja -C build install

cat > "$WS/setup.bash" <<EOF
# libcamera $VERSION compilada en la Pi (rpi/vc4, IPA firmados). Cargar DESPUÉS de /opt/ros/jazzy/setup.bash.
export LD_LIBRARY_PATH=$WS/install/lib\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}
EOF
ls "$WS"/install/lib/libcamera/ipa/ipa_rpi_vc4.so.sign >/dev/null
echo "Listo. Cargar con: source $WS/setup.bash (después de ROS). Comprobación:"
echo "  LIBCAMERA_LOG_LEVELS=IPAManager:0 ros2 run camera_ros camera_node   ->  'signature is valid'"
