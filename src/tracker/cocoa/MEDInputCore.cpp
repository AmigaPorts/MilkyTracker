#include "MEDRecorder.h"
#include <AudioToolbox/AudioQueue.h>
#include <mutex>

namespace {
class QueueInput final : public MEDInput {
	enum { Capacity=16384 };
	AudioQueueRef queue=nullptr;
	std::mutex mutex;
	short ring[Capacity];
	int head=0,count=0;
	bool failed=false;
	static void receive(void *context,AudioQueueRef queue,AudioQueueBufferRef buffer,
		const AudioTimeStamp *,UInt32,const AudioStreamPacketDescription *)
	{
		auto &input=*static_cast<QueueInput *>(context);
		const short *samples=static_cast<const short *>(buffer->mAudioData);
		const int n=buffer->mAudioDataByteSize/sizeof(short);
		std::lock_guard<std::mutex> lock(input.mutex);
		if (n>Capacity-input.count) input.failed=true;
		else for (int i=0;i<n;++i)
			input.ring[(input.head+input.count++)%Capacity]=samples[i];
		if (AudioQueueEnqueueBuffer(queue,buffer,0,nullptr)) input.failed=true;
	}
public:
	~QueueInput() override
	{
		if (queue) AudioQueueDispose(queue,true);
	}
	bool start(unsigned rate)
	{
		AudioStreamBasicDescription fmt={};
		fmt.mSampleRate=rate;
		fmt.mFormatID=kAudioFormatLinearPCM;
		fmt.mFormatFlags=kAudioFormatFlagIsSignedInteger|kAudioFormatFlagIsPacked;
		fmt.mFramesPerPacket=fmt.mChannelsPerFrame=1;
		fmt.mBytesPerPacket=fmt.mBytesPerFrame=sizeof(short);
		fmt.mBitsPerChannel=16;
		if (AudioQueueNewInput(&fmt,receive,this,nullptr,nullptr,0,&queue)) return false;
		for (int i=0;i<3;++i) {
			AudioQueueBufferRef b=nullptr;
			if (AudioQueueAllocateBuffer(queue,(rate/50)*sizeof(short),&b) ||
			    AudioQueueEnqueueBuffer(queue,b,0,nullptr)) return false;
		}
		return AudioQueueStart(queue,nullptr)==0;
	}
	bool discard() override
	{
		std::lock_guard<std::mutex> lock(mutex);
		count=0;
		return !failed;
	}
	int read(short *data,int capacity) override
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (failed) return -1;
		const int n=std::min(count,capacity);
		for (int i=0;i<n;++i) data[i]=ring[(head+i)%Capacity];
		head=(head+n)%Capacity;
		count-=n;
		return n;
	}
};
}

std::unique_ptr<MEDInput> MEDInput::open(unsigned rate)
{
	std::unique_ptr<QueueInput> input(new(std::nothrow) QueueInput);
	if (!input || !input->start(rate)) return nullptr;
	return std::unique_ptr<MEDInput>(input.release());
}
