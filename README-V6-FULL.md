# LMS-BSD OS v6.0 Full — Sistema Operativo Completo (Núcleo + Multi-ABI + LMS-DE Propio en C y Rust)

Este paquete reúne **ABSOLUTAMENTE TODO** sin recortar ni sacar nada del sistema operativo:

1. **Núcleo Híbrido-Monolítico (`sys/`):**
   - `sys/amd64/conf/LMSBSD`: Kernel BSD compilado con soporte nativo para personalidades ABI.
   - `sys/modules/lms_guardian/lms_guardian.c`: Control central del kernel (`sysctl kern.lms.*`) y bloqueo de blobs/GMS.
2. **Subsistemas Centrales (`core/`):**
   - `core/lmsd/lmsd.c`: Servicio unificado del sistema (`lmsd`).
   - `core/lms-abi/lms-exec.c`: **Despachador Universal Nativo (`lms-exec`)** que ejecuta binarios FreeBSD ELF, Linux/Debian ELF, Android `.apk` (vía ATL sin VM) y Darwin/macOS `.app` / Mach-O (vía Darling sin VM).
3. **Entorno Gráfico 100 % Propio (`desktop/` — Edición C Puro + Edición Moderna en Rust):**
   - `desktop/c_edition/`: `lms-wm.c` (gestor de ventanas con título, minimizar/maximizar `+` y cerrar `X`), `lms-shell.c` (barra superior y lanzador), `lms-term.c` (terminal nativa con `forkpty()`) y `lms-files.c` (explorador de archivos propio). **Cero `xterm`, cero `pcmanfm`, cero `openbox`.**
   - `desktop/rust_edition/`: Implementación moderna y ligera en **Rust + `x11rb`** (`lms-wm.rs` y `lms-shell.rs`), lista para activarse con `LMS_DE_LANG=rust`.
4. **Constructor Completo de ISO e Imagen USB (`scripts/build-lms-bsd-full-os.sh`):**
   - Compila el kernel, el sistema base, `lmsd`, `lms-exec`, el entorno gráfico propio `LMS-DE`, la personalidad Debian + ATL y genera **`LMS-BSD-OS-6.0-Full-amd64.iso`** y **`LMS-BSD-OS-6.0-Full-amd64.img`** con instalador a disco (`lmsbsd-install`).

### Cómo compilar la ISO y USB en FreeBSD
* **Con LMS-DE en C Puro (por defecto):**
  ```sh
  unzip LMS-BSD-OS-6.0-Full-Complete.zip
  cd lms_bsd_hybrid_os_v6_full
  sh scripts/build-lms-bsd-full-os.sh
  ```
* **Con LMS-DE en Rust Moderno:**
  ```sh
  LMS_DE_LANG=rust sh scripts/build-lms-bsd-full-os.sh
  ```
