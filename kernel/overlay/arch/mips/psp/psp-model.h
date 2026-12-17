/* ARK kuKernelGetModel IDs (not the compact IPL SDK enum).
 * a2 carries a tagged profile. Unknown profiles do not enable storage. */
#ifndef NUGGET_PSP_MODEL_H
#define NUGGET_PSP_MODEL_H
#define PSP_PROFILE_TAG 0x50535000u
#define PSP_GO_M2 0x80u
static inline const char *psp_name(unsigned int id)
{
	switch (id) {
	case 0: return "Sony PSP-1000 (01g)";
	case 1: return "Sony PSP-2000 (02g)";
	case 2: return "Sony PSP-3000 (03g)";
	case 3: return "Sony PSP-3000 (04g)";
	case 4: return "Sony PSP Go N1000 (05g)";
	case 6: return "Sony PSP-3000 (07g)";
	case 8: return "Sony PSP-3000 (09g)";
	case 10: return "Sony PSP Street E1000 (11g)";
	default: return 0;
	}
}
static inline unsigned int psp_profile(unsigned int id, const char *path)
{
	if (!psp_name(id))
		return 0;
	if (id == 4 && path && (path[0]=='m' || path[0]=='M') &&
	    (path[1]=='s' || path[1]=='S') && path[2]=='0' && path[3]==':')
		id |= PSP_GO_M2;
	return PSP_PROFILE_TAG | id;
}
static inline const char *psp_identity(unsigned int arg)
{
	if ((arg & ~0xffu) != PSP_PROFILE_TAG)
		return 0;
	if ((arg & PSP_GO_M2) && (arg & 127) != 4)
		return 0;
	return psp_name(arg & 127);
}
static inline int psp_card_enabled(unsigned int arg)
{
	return psp_identity(arg) && (arg & 255) != 4;
}
#endif
