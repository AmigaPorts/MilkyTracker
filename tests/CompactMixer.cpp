// Keep this independent of the editor and its test fixtures so the same
// checks can run on a 512 KiB 68000 and exercise the assembly mixer.
#include "CompactPaula.h"
#include <cstdio>

int testCompactMixer()
{
	static unsigned char wave[32768];
	static CompactGains gains;
	gains.prepare();
	for (unsigned i=0;i<sizeof(wave);++i) wave[i]=(i*73+(i>>5))&255;
	CompactMOD song;
	for (int channels=5;channels<=8;++channels) {
		song.channels=channels;
		// Exercise repeated wraps within a frame, a nonzero loop start
		// and the largest negative displacement in the 68000 loop.
		const CompactMOD::Sample samples[]={
			{wave,2,0,2,64}, {wave,17,5,12,64}, {wave,16384,0,16384,64}
		};
		for (const auto &sample:samples) {
			CompactVoice voice;
			voice.sample=&sample;
			const unsigned end=sample.words*2;
			unsigned pos=voice.pos=end-1;
			unsigned fraction=voice.fraction=65535;
			const unsigned pitches[]={124,428,681,856,113,320,227,4095};
			const unsigned frames[]={1,312,71,7,312,103,1,297};
			for (unsigned b=0;b<sizeof(frames)/sizeof(*frames);++b) {
				const unsigned pitch=pitches[b]<124 ? 124 : pitches[b];
				const unsigned step=(CompactVoice::mixPeriod(channels)<<16)/pitch;
				voice.tune(song,pitches[b]);
				voice.volume=64-b*9;
				signed char pcm[312]={};
				voice.add(pcm,frames[b],false,b%2 ? &gains : nullptr);
				for (unsigned i=0;i<frames[b];++i) {
					const int expected=(static_cast<signed char>(wave[pos])*int(voice.volume))>>7;
					if (pcm[i]!=expected) {
						std::printf("Mixer mismatch on %d channels, loop %u, block %u, frame %u\n",
						            channels,end,b,i);
						return 1;
					}
					fraction+=step;
					pos+=fraction>>16;
					fraction&=65535;
					while (pos>=end) pos-=sample.repeat*2;
				}
				if (voice.step!=step || voice.fraction!=fraction || voice.pos!=pos) {
					std::printf("Mixer phase mismatch on %d channels, loop %u, block %u\n",channels,end,b);
					return 1;
				}
			}
		}
	}
	return 0;
}
