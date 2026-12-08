#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#define MH_MAGIC      0xfeedfaceU
#define MH_CIGAM      0xcefaedfeU
#define MH_MAGIC_64   0xfeedfacfU
#define MH_CIGAM_64   0xcffaedfeU
#define FAT_MAGIC     0xcafebabeU
#define FAT_CIGAM     0xbebafecaU

static int
ends_with(const char *str, const char *suffix)
{
	size_t slen = strlen(str);
	size_t xlen = strlen(suffix);
	if (slen < xlen) return 0;
	return strcmp(str + slen - xlen, suffix) == 0;
}

int
main(int argc, char **argv)
{
	if (argc < 2) {
		fprintf(stderr, "LMS Universal Execution Dispatcher (lms-exec)\n");
		fprintf(stderr, "Uso: lms-exec <binario_bsd | binario_linux | app.apk | binario_macho | bundle.app | programa.exe> [args...]\n");
		return 1;
	}

	const char *target = argv[1];

	/* 0. Windows PE/.exe via Wine (personalidad Win nativa user-space) */
	if (ends_with(target, ".exe") || ends_with(target, ".EXE") ||
	    ends_with(target, ".msi") || ends_with(target, ".MSI")) {
		printf("[LMS-EXEC] Personalidad Windows PE detectada -> Ejecutando via Wine...\n");
		if (access("/usr/local/bin/wine64", X_OK) == 0) {
			char **nargv = calloc(argc + 2, sizeof(char *));
			nargv[0] = "/usr/local/bin/wine64";
			for (int i = 1; i < argc; i++) nargv[i] = argv[i];
			execv(nargv[0], nargv);
		}
		if (access("/compat/debian/usr/bin/wine", X_OK) == 0) {
			char **nargv = calloc(argc + 3, sizeof(char *));
			nargv[0] = "/usr/sbin/chroot";
			nargv[1] = "/compat/debian";
			nargv[2] = "/usr/bin/wine";
			for (int i = 1; i < argc; i++) nargv[i + 2] = argv[i];
			execv(nargv[0], nargv);
		}
		fprintf(stderr, "[LMS-EXEC] Falta Wine. Ejecuta: sudo pkg install -y wine && sudo lms-run-win init\n");
		fprintf(stderr, "[LMS-EXEC] Nota: Vanguard (Valorant) NO corre en Wine: requiere driver vgk.sys de kernel Windows + TPM + SecureBoot.\n");
		return 1;
	}

	/* 1. Android APK (ejecucion nativa sin emulador via ATL + puente LMS) */
	if (ends_with(target, ".apk")) {
		printf("[LMS-EXEC] Personalidad APK detectada -> Ejecutando de forma nativa sin VM...\n");
		if (access("/usr/local/bin/android-translation-layer", X_OK) == 0) {
			execv("/usr/local/bin/android-translation-layer", argv + 1);
		}
		if (access("/compat/debian/usr/bin/android-translation-layer", X_OK) == 0) {
			char **nargv = calloc(argc + 3, sizeof(char *));
			nargv[0] = "/usr/sbin/chroot";
			nargv[1] = "/compat/debian";
			nargv[2] = "/usr/bin/android-translation-layer";
			for (int i = 1; i < argc; i++) nargv[i + 2] = argv[i];
			execv(nargv[0], nargv);
		}
		fprintf(stderr, "[LMS-EXEC] Falta runtime ATL en /compat/debian. Ejecuta: sudo lms-abi-sync\n");
		return 1;
	}

	/* 2. Darwin / macOS .app bundle */
	char resolved[1024];
	snprintf(resolved, sizeof(resolved), "%s", target);
	if (ends_with(target, ".app")) {
		const char *base = strrchr(target, '/');
		base = base ? base + 1 : target;
		char appname[256];
		snprintf(appname, sizeof(appname), "%.*s", (int)(strlen(base) - 4), base);
		snprintf(resolved, sizeof(resolved), "%s/Contents/MacOS/%s", target, appname);
	}

	/* Inspeccionar cabecera binaria */
	FILE *f = fopen(resolved, "rb");
	if (!f) {
		/* Si no es archivo directo, puede ser comando wine como "notepad" */
		if (access("/usr/local/bin/wine64", X_OK) == 0) {
			printf("[LMS-EXEC] Fallback Wine para '%s'...\n", resolved);
			char **nargv = calloc(argc + 2, sizeof(char *));
			nargv[0] = "/usr/local/bin/wine64";
			for (int i = 1; i < argc; i++) nargv[i] = argv[i];
			execv(nargv[0], nargv);
		}
		perror("[LMS-EXEC] No se puede abrir el archivo");
		return 1;
	}
	uint8_t hdr[16] = {0};
	size_t n = fread(hdr, 1, sizeof(hdr), f);
	fclose(f);

	uint32_t magic32 = 0;
	if (n >= 4) memcpy(&magic32, hdr, 4);

	/* 3. Mach-O (Darwin / macOS / open iOS Mach-O) */
	if (magic32 == MH_MAGIC || magic32 == MH_CIGAM ||
	    magic32 == MH_MAGIC_64 || magic32 == MH_CIGAM_64 ||
	    magic32 == FAT_MAGIC || magic32 == FAT_CIGAM) {
		printf("[LMS-EXEC] Personalidad Mach-O/Darwin detectada -> Ejecutando nativamente...\n");
		if (access("/compat/darwin/usr/bin/darling", X_OK) == 0) {
			char **nargv = calloc(argc + 2, sizeof(char *));
			nargv[0] = "/compat/darwin/usr/bin/darling";
			nargv[1] = resolved;
			for (int i = 2; i < argc; i++) nargv[i] = argv[i];
			execv(nargv[0], nargv);
		}
		if (access("/compat/debian/usr/bin/darling", X_OK) == 0) {
			char **nargv = calloc(argc + 4, sizeof(char *));
			nargv[0] = "/usr/sbin/chroot";
			nargv[1] = "/compat/debian";
			nargv[2] = "/usr/bin/darling";
			nargv[3] = resolved;
			for (int i = 2; i < argc; i++) nargv[i + 2] = argv[i];
			execv(nargv[0], nargv);
		}
		fprintf(stderr, "[LMS-EXEC] Binario Mach-O valido, falta runtime Darwin. Ejecuta: sudo lms-darwin-setup\n");
		return 1;
	}

	/* 4. ELF (BSD Nativo o Linux ELF crudo) */
	if (n >= 8 && hdr[0] == 0x7f && hdr[1] == 'E' && hdr[2] == 'L' && hdr[3] == 'F') {
		uint8_t osabi = hdr[7];
		if (osabi == 9) {
			printf("[LMS-EXEC] Binario ELF BSD Nativo -> Ejecucion directa...\n");
			execv(resolved, argv + 1);
		} else {
			printf("[LMS-EXEC] Binario ELF Linux -> Ejecucion directa via ABI Linux del kernel...\n");
			execv(resolved, argv + 1);
		}
	}

	/* 4b. PE MZ (Windows .exe crudo sin extension) -> Wine */
	if (n >= 2 && hdr[0] == 'M' && hdr[1] == 'Z') {
		printf("[LMS-EXEC] Binario PE/MZ Windows detectado -> Ejecutando via Wine...\n");
		if (access("/usr/local/bin/wine64", X_OK) == 0) {
			char **nargv = calloc(argc + 2, sizeof(char *));
			nargv[0] = "/usr/local/bin/wine64";
			for (int i = 1; i < argc; i++) nargv[i] = argv[i];
			execv(nargv[0], nargv);
		}
		fprintf(stderr, "[LMS-EXEC] PE valido, falta Wine.\n");
		return 1;
	}

	/* 5. Fallback directo */
	execv(resolved, argv + 1);
	perror("[LMS-EXEC] Fallo al ejecutar");
	return 1;
}
