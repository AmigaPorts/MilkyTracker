#ifndef MILKYPLAY_AUDIO_DRIVER_AHI_H
#define MILKYPLAY_AUDIO_DRIVER_AHI_H

#include "AudioDriver_Paula.h"
#include "AudioDriver_Arne.h"
#include <devices/ahi.h>
#include <utility/hooks.h>

// One PAL frame, exactly five MilkyPlay beat packets. All Exec I/O is
// submitted from the application task, never from an interrupt handler.
class AHIOutput
{
public:
	enum { Rate = 24000, Frames = Rate / REFRESHRATE };
private:
	struct MsgPort *port = NULL;
	AHIRequest *request[2] = {};
	bool opened = false, pending[2] = {};
	unsigned next = 0;
	struct AHIAudioCtrl *control = NULL;
	struct Hook player = {};
	volatile int ready = -1;
	volatile unsigned missed = 0;
	enum { Slices = 4 };
	unsigned phase = 0;
	static ULONG playBlock(register struct Hook *hook __asm("a0"),register struct AHIAudioCtrl *control __asm("a2"));
	bool openCard();
	bool openDevice(ULONG unit);
	void prepareWrite(unsigned frames);
	// Shared-device stereo writes can span two PAL frames. Direct
	// card playback uses only one block of each buffer.
	enum { Batch = 2 };
	mp_sword samples[2][Batch * Frames * 2];
public:
	// Only the shared ahi.device path submits CMD_WRITE to unit 0.
	static bool suspendForInput();
	static void resumeAfterInput();
	bool open(bool hybrid = false);
	bool playCard(bool play);
	bool isOpen() const { return opened; }
	void close();
	void drain();
	void pump(MasterMixer &mixer, MixerProxyMixDown *proxy, bool wait=false);
	~AHIOutput() { close(); }
};

class AudioDriver_AHI : public AudioDriverInterface_Amiga
{
	AHIOutput output;
	bool running = false;
public:
	bool serviceAudioFrame() override;
	bool mixesOnCallerThread() const override { return true; }
	void discardQueuedAudio() override { output.drain(); }
	mp_sint32 initDevice(mp_sint32, mp_uint32, MasterMixer *owner) override;
	mp_sint32 closeDevice() override;
	mp_sint32 start() override { if (!output.isOpen()) return MP_DEVICE_ERROR; running = true; return MP_OK; }
	mp_sint32 stop() override;
	mp_sint32 pause() override { return stop(); }
	mp_sint32 resume() override { return start(); }
	const char *getDriverID() override { return "AHI stereo"; }
	mp_sint32 getPreferredBufferSize() const override { return AHIOutput::Frames; }
	mp_sint32 getPreferredSampleRate() const override { return AHIOutput::Rate; }
	void bufferAudio() override;
};

// AHI mixes before the card plays the sound. Delay the DMA commands, never
// the sample data. The song and mixer still advance on one clock.
class HybridDMA : public ProxyProcessor
{
	typedef ChannelMixer::TMixerChannel Voice;
	struct Frame {
		Voice voices[16];
		bool filterOn=false;
		unsigned starts=0,stops=0,count=0;
	};
	Frame frames[5];
	const unsigned delay,level;
	unsigned current=0, starts=0, stops=0, revision=0;
	ProxyProcessor &output;
public:
	HybridDMA(ProxyProcessor &driver,unsigned frames,unsigned gain)
		: delay(frames>5?5:frames),level(gain>100?100:gain),output(driver) {}
	void apply(Frame &f);
	void clear();
	void playSample(Voice *v) override { starts|=1u<<v->index; stops&=~(1u<<v->index); }
	void stopSample(Voice *v) override { stops|=1u<<v->index; starts&=~(1u<<v->index); }
	void tickDone(Voice *voices,mp_uint32 count,bool filterOn) override;
};

template<class Hardware>
class AudioDriver_Hybrid : public Hardware
{
	AHIOutput output;
	HybridDMA dma;
public:
	AudioDriver_Hybrid(unsigned frames,unsigned gain) : dma(*this,frames,gain) {}
	// AHI mixes the channels beyond the DMA bank.
	mp_uint32 auditionChannelLimit(const TXMHeader &) const override { return 0; }
	mp_sint32 start() override;
	bool serviceAudioFrame() override;
	bool mixesOnCallerThread() const override { return true; }
	void discardQueuedAudio() override {
		output.drain();
		dma.clear();
		if (this->irqEnabled) {
			this->disableDMA();
			this->initHardware();
		}
	}
	mp_sint32 initDevice(mp_sint32, mp_uint32, MasterMixer *owner) override;
	mp_sint32 closeDevice() override;
	mp_sint32 stop() override;
	mp_sint32 pause() override { return stop(); }
	mp_sint32 resume() override { return this->start(); }
	const char *getDriverID() override { return this->getChannels()==16 ? "Arne 1-16 + AHI 17+" : "Paula 1-4 + AHI 5+"; }
	mp_sint32 getPreferredBufferSize() const override { return AHIOutput::Frames; }
	mp_sint32 getPreferredSampleRate() const override { return AHIOutput::Rate; }
	int getOperationFrequency() override { return REFRESHRATE; }
	void bufferAudio() override;
};
typedef AudioDriver_Hybrid<AudioDriver_Paula_ResampleHW> AudioDriver_PaulaAHI;
typedef AudioDriver_Hybrid<AudioDriver_Arne_ResampleHW> AudioDriver_ArneAHI;
#endif
