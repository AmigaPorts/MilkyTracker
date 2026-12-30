/*
 *  AudioDriver_Paula.h
 *  MilkyPlay
 *
 *  Created by neoman on 14.05.20
 *
 */
#ifndef __AUDIODRIVER_PAULA_H__
#define __AUDIODRIVER_PAULA_H__

#include "AudioDriver_Amiga.h"
#include "PaulaSplit.h"

class AudioDriver_Paula : public AudioDriver_Amiga
{
protected:
	virtual mp_sint32   getChannels() const;

public:
						AudioDriver_Paula();
	virtual				~AudioDriver_Paula();

	virtual	mp_sint32	initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer);

	virtual	const char*	getDriverID();
	virtual	mp_sint32	getPreferredBufferSize() const;
};

class AudioDriver_Paula_Mix : public AudioDriver_Paula
{
private:
	mp_sword * 			samplesFetched;

	mp_sbyte * 			samplesLeft;
	mp_sbyte * 			samplesRight;

protected:
	virtual mp_sint32   allocResources();
	virtual void        deallocResources();

	virtual void        initHardware();
	virtual void		setGlobalVolume(mp_ubyte volume);
	virtual void    	disableDMA();
	virtual void      	enableDMA();
	virtual void 		playAudioImpl();
	virtual void        bufferAudioImpl();

public:
	virtual	mp_sint32	initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer);
};

class AudioDriver_Paula_DirectOut : public AudioDriver_Paula
{
private:
	mp_sword ** 		chanFetch;
	mp_sbyte ** 		chanRing;

protected:
	virtual mp_sint32   allocResources();
	virtual void        deallocResources();

	virtual void        initHardware();
	virtual void		setGlobalVolume(mp_ubyte volume);
	virtual void    	disableDMA();
	virtual void      	enableDMA();
	virtual void 		playAudioImpl();
	virtual void        bufferAudioImpl();

public:
	virtual	mp_sint32	initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer);

	virtual bool        isMultiChannel() const;
};

class AudioDriver_Paula_ResampleHW : public AudioDriver_Paula
{
private:
	bool				wasExterIRQEnabled;

	mp_ubyte            oldTimerALo;
	mp_ubyte            oldTimerAHi;
	mp_ubyte            oldTimerBLo;
	mp_ubyte            oldTimerBHi;

	protected:
	unsigned firstDirect=0, blockClocks=PAULA_CLK/REFRESHRATE;
	mp_uword			newDMACON;

	mp_sbyte *          zeroSample;
	mp_uint32			channelLoopStart[4];
	mp_uword			channelRepeatLength[4];
	mp_sint32           channelSamplePos[4];
    unsigned            channelPlaybackShift[4];
	mp_sint32          	channelPeriod[4];

protected:
	virtual mp_sint32   allocResources();
	virtual void        deallocResources();

	virtual void        initHardware();
	virtual void        bufferAudioImpl();

	virtual void    	disableDMA();
	virtual void      	disableIRQ();
	virtual void        enableIRQ();

public:
	virtual	mp_sint32	initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer);

	virtual void 		playAudio();
	virtual void     	bufferAudio();

	virtual bool        isMultiChannel() const;

    virtual void 		setChannelFrequency(ChannelMixer::TMixerChannel * chn);
    virtual void 		setChannelVolume(ChannelMixer::TMixerChannel * chn);
    virtual void 		playSample(ChannelMixer::TMixerChannel * chn);
    virtual void 		stopSample(ChannelMixer::TMixerChannel * chn);
	virtual void 		tickDone(ChannelMixer::TMixerChannel * chn, mp_uint32 count, bool filterOn) override;
    virtual int 		getOperationFrequency();
};

// Standalone Paula output. The hybrid driver deliberately uses the
// unmodified four-output interface to the direct DMA engine above.
class AudioDriver_Paula_Split : public AudioDriver_Paula_ResampleHW
{
	typedef ChannelMixer::TMixerChannel Voice;
	struct Route : ProxyProcessor {
		AudioDriver_Paula_Split &driver;
		explicit Route(AudioDriver_Paula_Split &d) : driver(d) {}
		BlockTiming beginBlock(const TXMHeader *song, unsigned tempo, mp_uint32 &count) override;
		void playSample(Voice *v) override;
		void stopSample(Voice *v) override;
		void setChannelFrequency(Voice *v) override;
		void setChannelVolume(Voice *v) override;
		void tickDone(Voice *v,mp_uint32 count,bool filterOn) override;
	} route;
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000
	PaulaSplit split{PaulaSplit::Rate::M68000};
#else
	PaulaSplit split;
#endif
	struct Interrupt reload;
	mp_sbyte *pcm=NULL;
	unsigned half=0, starts=0, stops=0, revision=0;
	unsigned repeatedClocks=0;
	bool filled=false, queued=false, pendingFilter=false;
	Voice pending[4];
	void applyDirect();
	void resetOutput();
	void onReload();
	static mp_sint32 reloadService(register AudioDriver_Paula_Split *driver __asm("a1"));
	mp_sint32 allocResources() override;
	void deallocResources() override;
	void enableIRQ() override;
	void disableIRQ() override;
	void disableDMA() override;
public:
	AudioDriver_Paula_Split() : route(*this) {}
	mp_uint32 auditionChannelLimit(const TXMHeader &song) const override { return PaulaSplit::voiceCount(song); }
	const char *getDriverID() override { return "Paula DMA + split mixer"; }
};
#endif
