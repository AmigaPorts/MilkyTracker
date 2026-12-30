#ifndef MILKYPLAY_NOTE_EVENTS_H
#define MILKYPLAY_NOTE_EVENTS_H

#include <atomic>

// One audio producer, one display consumer. A full buffer may drop a
// visual event, but must never delay the replayer or overwrite unread data.
class NoteEvents
{
public:
	struct Start {
		unsigned char channel, instrument, note, volume; // volume 0..64
	};

	bool push(Start event)
	{
		unsigned w=written.load(std::memory_order_relaxed);
		if (w-read.load(std::memory_order_acquire)>=Capacity) return false;
		events[w%Capacity]=event;
		written.store(w+1,std::memory_order_release);
		return true;
	}

	bool pop(Start &event)
	{
		unsigned r=read.load(std::memory_order_relaxed);
		if (r==written.load(std::memory_order_acquire)) return false;
		event=events[r%Capacity];
		read.store(r+1,std::memory_order_release);
		return true;
	}

	void discard()
	{
		read.store(written.load(std::memory_order_acquire),std::memory_order_release);
	}

private:
	enum { Capacity=128 };
	Start events[Capacity];
	std::atomic<unsigned> written{0},read{0};
};

#endif
