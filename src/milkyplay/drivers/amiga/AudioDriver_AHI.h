#ifndef MILKYPLAY_AUDIO_DRIVER_AHI_H
#define MILKYPLAY_AUDIO_DRIVER_AHI_H

#include "AudioDriver_Paula.h"
#include <devices/ahi.h>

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
	unsigned next = 0, filled = 0;
	// AHI needs more than one PAL frame of queued audio while the
	// tracker scrolls. Hybrid mode fills the write one PAL frame at a time.
	enum { Batch = 2 };
	mp_sword samples[2][Batch * Frames * 2];
public:
	bool open(bool hybrid = false);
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

class AudioDriver_PaulaAHI : public AudioDriver_Paula_ResampleHW
{
	AHIOutput output;
public:
	void discardQueuedAudio() override { output.drain(); }
	mp_sint32 initDevice(mp_sint32, mp_uint32, MasterMixer *owner) override;
	mp_sint32 closeDevice() override;
	mp_sint32 stop() override;
	mp_sint32 pause() override { return stop(); }
	mp_sint32 resume() override { return start(); }
	const char *getDriverID() override { return "Paula 1-4 + AHI 5+"; }
	mp_sint32 getPreferredBufferSize() const override { return AHIOutput::Frames; }
	mp_sint32 getPreferredSampleRate() const override { return AHIOutput::Rate; }
	void bufferAudio() override;
};
#endif
