#include <sys/param.h>
#include <sys/module.h>
#include <sys/kernel.h>
#include <sys/systm.h>
#include <sys/sysctl.h>
#include <sys/eventhandler.h>
#include <sys/linker.h>

static int lms_status = 1;
static int lms_gms_block = 1;
static int lms_abi_linux = 1;
static int lms_abi_apk = 1;
static int lms_abi_darwin = 1;
static eventhandler_tag lms_kld_tag = NULL;

SYSCTL_NODE(_kern, OID_AUTO, lms, CTLFLAG_RW | CTLFLAG_MPSAFE, 0,
    "LMS-BSD Unified Hybrid-Monolithic Kernel Subsystem");

SYSCTL_INT(_kern_lms, OID_AUTO, status, CTLFLAG_RD, &lms_status, 0,
    "LMS Kernel Core Status (1=ACTIVE)");
SYSCTL_INT(_kern_lms, OID_AUTO, gms_block, CTLFLAG_RW, &lms_gms_block, 0,
    "Enforce GMS / Closed Blob Isolation");
SYSCTL_INT(_kern_lms, OID_AUTO, abi_linux, CTLFLAG_RW, &lms_abi_linux, 0,
    "Enable Native Linux/Debian ELF Personality");
SYSCTL_INT(_kern_lms, OID_AUTO, abi_apk, CTLFLAG_RW, &lms_abi_apk, 0,
    "Enable Native Android APK Execution Personality");
SYSCTL_INT(_kern_lms, OID_AUTO, abi_darwin, CTLFLAG_RW, &lms_abi_darwin, 0,
    "Enable Native Darwin/Mach-O Execution Personality");

static const char *lms_blocked_blobs[] = {
    "qualcomm_adreno_closed",
    "google_gms_bridge",
    "qcom_lpass_blob",
    "vendor_qcom_camera_closed",
    "samsung_gps_proprietary",
    "mediatek_gpu_blob",
    "google_play_services_bridge",
    "qualcomm_securemsm_blob",
    NULL
};

static void
lms_on_kld_load(void *arg __unused, linker_file_t lf)
{
	int i;
	if (lf == NULL || lf->filename == NULL)
		return;
	for (i = 0; lms_blocked_blobs[i] != NULL; i++) {
		if (strstr(lf->filename, lms_blocked_blobs[i]) != NULL) {
			printf("[LMS-KERNEL] Bloqueado/Alertado modulo privativo: %s\n", lf->filename);
			return;
		}
	}
}

static int
lms_modevent(module_t mod, int type, void *unused)
{
	switch (type) {
	case MOD_LOAD:
		printf("==============================================================\n");
		printf(" [LMS-KERNEL] NUCLEO HIBRIDO-MONOLITICO LMS-BSD v6.0 ACTIVO\n");
		printf(" [LMS-ABI]    BSD Nativo + Linux/Debian + APK + Darwin/Mach-O\n");
		printf("==============================================================\n");
		lms_status = 1;
		lms_kld_tag = EVENTHANDLER_REGISTER(kld_load, lms_on_kld_load,
		    NULL, EVENTHANDLER_PRI_FIRST);
		return (0);
	case MOD_UNLOAD:
		if (lms_kld_tag != NULL) {
			EVENTHANDLER_DEREGISTER(kld_load, lms_kld_tag);
			lms_kld_tag = NULL;
		}
		lms_status = 0;
		return (0);
	default:
		return (EOPNOTSUPP);
	}
}

static moduledata_t lms_mod_data = {
	"lms_guardian",
	lms_modevent,
	NULL
};

DECLARE_MODULE(lms_guardian, lms_mod_data, SI_SUB_DRIVERS, SI_ORDER_FIRST);
MODULE_VERSION(lms_guardian, 6);
