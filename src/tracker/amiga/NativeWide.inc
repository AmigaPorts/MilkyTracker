static UWORD strike[8][96];
static ULONG locations[96];
static void prepareWideFont(TextFont &wide,const TextFont *font, UBYTE (*titleStrike)[96],ULONG *titleLoc)
{
	wide=*font;
	wide.tf_XSize=16;
	wide.tf_LoChar=32;
	wide.tf_HiChar=126;
	wide.tf_CharData=strike;
	wide.tf_CharLoc=locations;
	wide.tf_CharSpace=wide.tf_CharKern=NULL;
	wide.tf_Modulo=sizeof(strike[0]);
	for (int c=0;c<96;++c) {
		const ULONG loc=((ULONG *)font->tf_CharLoc)[c+32-font->tf_LoChar];
		locations[c]=(ULONG(c*16)<<16)|16;
		if (titleLoc) titleLoc[c]=(ULONG(c*8)<<16)|8;
		for (int row=0; row<8; ++row) {
			UWORD mask=0;
			UBYTE bits=0;
			for (int k=0;k<8;++k) {
				unsigned bit=(loc>>16)+k;
				mask<<=2;
				if (((UBYTE *)font->tf_CharData)[row*font->tf_Modulo+bit/8] & (128>>(bit&7))) {
					mask|=3;
					bits|=128>>k;
				}
			}
			strike[row][c]=mask;
			if (titleStrike) for (int y=row*3/2;y<(row+1)*3/2;++y) titleStrike[y][c]=bits;
		}
		unsigned short rows[8];
		for (int r=0;r<8;++r) rows[r]=strike[r][c];
		ClassicGlyphs::centerWide(c+32,rows);
		const auto mark=ClassicGrid::noteMark(c+32,16);
		for (int r=0;r<8;++r) strike[r][c]=mark.w ? mark.bits(16,r) : rows[r];
	}
}
