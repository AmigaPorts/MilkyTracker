#include "NativeTiny.inc"
static ULONG tinyLoc[96];
static void prepareTinyFont(TextFont &tiny,const TextFont *font)
{
	tiny=*font;
	tiny.tf_XSize=5;
	tiny.tf_YSize=6;
	tiny.tf_Baseline=5;
	tiny.tf_LoChar=32;
	tiny.tf_HiChar=126;
	tiny.tf_CharData=tinyStrike;
	tiny.tf_Modulo=sizeof(tinyStrike[0]);
	tiny.tf_CharLoc=tinyLoc;
	tiny.tf_CharSpace=tiny.tf_CharKern=NULL;
	for (int i=0;i<96;++i) tinyLoc[i]=(ULONG(i*8)<<16)|5;
}
