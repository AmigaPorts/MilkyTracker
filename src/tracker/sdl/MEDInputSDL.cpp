#include "MEDRecorder.h"
#include <SDL.h>

#if SDL_VERSION_ATLEAST(2,0,5)
namespace {
class SDLInput final : public MEDInput {
	SDL_AudioDeviceID device;
public:
	explicit SDLInput(SDL_AudioDeviceID id) : device(id) { SDL_PauseAudioDevice(device,0); }
	~SDLInput() override { SDL_CloseAudioDevice(device); }
	bool discard() override
	{
		SDL_ClearQueuedAudio(device);
		return SDL_GetAudioDeviceStatus(device)==SDL_AUDIO_PLAYING;
	}
	int read(short *data,int capacity) override
	{
		if (SDL_GetAudioDeviceStatus(device)!=SDL_AUDIO_PLAYING) return -1;
		return SDL_DequeueAudio(device,data,capacity*sizeof(short))/sizeof(short);
	}
};
}
#endif

std::unique_ptr<MEDInput> MEDInput::open(unsigned rate)
{
#if SDL_VERSION_ATLEAST(2,0,5)
	SDL_AudioSpec desired={},actual={};
	desired.freq=rate;
	desired.format=AUDIO_S16SYS;
	desired.channels=1;
	desired.samples=rate<12000 ? 128 : 256;
	const SDL_AudioDeviceID id=SDL_OpenAudioDevice(nullptr,SDL_TRUE,&desired,&actual,0);
	if (id) {
		std::unique_ptr<MEDInput> input(new(std::nothrow) SDLInput(id));
		if (!input) SDL_CloseAudioDevice(id);
		return input;
	}
#endif
	return nullptr;
}
