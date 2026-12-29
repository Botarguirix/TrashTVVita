#!/usr/bin/env bash
# Compila en work/vitagl la vitaGL (github.com/Rinnegatamante/vitaGL, LGPL-3.0) de la misma version que la de VitaSDK
# (2bdbe89) sin su logo de arranque, como en los demas proyectos. CMakeLists.txt la usa si existe; si no, sale el logo.
# Si work/vitagl no existe hay que clonarla antes (descarga: pedir permiso).
D=$(cd "$(dirname "$0")/../work/vitagl" && cygpath -m "$PWD")
exec env -u TMP -u TEMP /c/msys64/usr/bin/bash -lc "export VITASDK=/c/vitasdk PATH=/c/vitasdk/bin:\$PATH; cd '$D' && make NO_DEBUG=1 NO_SPLASHSCREEN=1 -j8 > ../vitagl.log 2>&1; ls -la libvitaGL.a; tail -5 ../vitagl.log"
