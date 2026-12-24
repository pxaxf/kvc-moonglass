#include "jackmic.h"

#define PAGE     100
#define REG      69
#define MIC_BITS 0xC0
#define EXTERNAL 0xC0

Result svcControlService(u32 op, ...);

static bool   changed;
static u8     before, last;
static Result err;

static Result with_codec(bool write, u8 *v)
{
	Handle *h = cdcChkGetSessionHandle();
	bool own = false;
	Result r = -1;
	bool there = false;
	if (R_SUCCEEDED(srvIsServiceRegistered(&there, "cdc:CHK")) && there) r = cdcChkInit();
	s64 luma = 0;
	if (R_FAILED(r) && R_SUCCEEDED(svcGetSystemInfo(&luma, 0x10000, 0)) && luma) {   // all sessions taken: borrow one
		r = svcControlService(0, h, "cdc:CHK");
		own = R_SUCCEEDED(r);
	}
	if (R_FAILED(r)) return r;
	r = write ? CDCCHK_WriteRegisters2(PAGE, REG, v, 1) : CDCCHK_ReadRegisters2(PAGE, REG, v, 1);
	if (own) svcCloseHandle(*h); else cdcChkExit();
	return r;
}

static bool set_bits(u8 bits)
{
	u8 v = 0;
	if (R_FAILED(err = with_codec(false, &v))) return false;
	last = v;
	if ((v & MIC_BITS) == bits) return true;
	if (!changed) { before = v & MIC_BITS; }
	v = (u8)((v & ~MIC_BITS) | bits);
	if (R_FAILED(err = with_codec(true, &v))) return false;
	if (R_FAILED(err = with_codec(false, &v))) return false;
	last = v;
	return (v & MIC_BITS) == bits;
}

JackState jackmic_step(MicChoice want)
{
	if (want == MIC_JACK_ALWAYS || (want == MIC_JACK && osIsHeadsetConnected())) {
		if (!set_bits(EXTERNAL)) return JACK_FAILED;
		changed = true;
		return JACK_ON;
	}
	jackmic_release();
	return JACK_OFF;
}

void jackmic_release(void)
{
	if (changed && set_bits(before)) changed = false;
}

Result jackmic_error(void)    { return err; }
u8     jackmic_register(void) { return last; }
