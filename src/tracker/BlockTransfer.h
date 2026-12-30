#ifndef MILKYTRACKER_BLOCK_TRANSFER_H
#define MILKYTRACKER_BLOCK_TRANSFER_H

#include <cstring>

namespace BlockEditor {
// v4 hunk 6+$294a toggles the chosen interval, starting at row zero.
// Marking a single row uses the pattern length as the interval.
template<class Word>
inline void toggleMarks(Word *mask,unsigned rows,unsigned start,unsigned interval)
{
	if (!interval) return;
	for (unsigned r=start;r<rows;r+=interval) mask[r/32]^=1u<<(r%32);
}

struct TransferMode {
	enum Mode { Copy, Cut, Paste, Swap };
};

// A rectangular view in bytes, starting on a cell boundary. Both MOD and
// XM keep channel cells adjacent, but use different cell and row sizes.
struct BlockTransfer {
	unsigned char *start;
	unsigned rows, width, stride;

	void transfer(BlockTransfer buffer,TransferMode::Mode mode) const
	{
		// SWAP leaves the rest of a block in the clipboard when the
		// destination is a single track.
		const unsigned span=width<buffer.width ? width : buffer.width;
		for (unsigned r=0;r<rows && r<buffer.rows;++r) {
			auto dest=start+r*stride;
			auto src=buffer.start+r*buffer.stride;
			if (mode==TransferMode::Swap) {
				for (unsigned i=0;i<span;++i) {
					const auto saved=dest[i];
					dest[i]=src[i];
					src[i]=saved;
				}
			} else if (mode==TransferMode::Paste) std::memcpy(dest,src,span);
			else {
				std::memcpy(src,dest,span);
				if (mode==TransferMode::Cut) std::memset(dest,0,span);
			}
		}
	}

	void clear() const
	{
		for (unsigned r=0;r<rows;++r) std::memset(start+r*stride,0,width);
	}

	// Selective paste consumes one source column per enabled destination.
	template<class Mask>
	bool pasteSelected(const unsigned char *source,unsigned sourceRows,unsigned sourceWidth,
	                   unsigned size,unsigned first,const Mask &selected) const
	{
		unsigned offset=0;
		for (unsigned i=0;i<width && offset<sourceWidth;i+=size) {
			const unsigned track=first+i/size;
			if (track>=selected.size() || !selected[track]) continue;
			for (unsigned r=0;r<rows && r<sourceRows;++r)
				std::memcpy(start+r*stride+i,source+r*sourceWidth+offset,size);
			offset+=size;
		}
		return offset!=0;
	}

	void shiftTrack(unsigned size,bool insert) const
	{
		const unsigned tail=width-size;
		for (unsigned r=0;r<rows;++r) {
			auto dest=start+r*stride;
			if (insert) std::memmove(dest+size,dest,tail);
			else std::memmove(dest,dest+size,tail);
			std::memset(dest+(insert?0:tail),0,size);
		}
	}
};
}
#endif
