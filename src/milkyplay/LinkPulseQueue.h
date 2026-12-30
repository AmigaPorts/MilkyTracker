#ifndef MILKYPLAY_LINK_PULSE_QUEUE_H
#define MILKYPLAY_LINK_PULSE_QUEUE_H

#include "LinkPulseWindow.h"
#include <atomic>

// Single UI producer and single audio consumer. Reader and writer each
// own a slot. Exchanging the third slot publishes a complete timeline
// without making either thread wait. Counts are cumulative so skipping a
// superseded measurement does not discard its elapsed pulses.
class LinkPulseQueue
{
	enum { Ready=4 };
	struct Snapshot {
		LinkPulseWindow window;
		unsigned total,epoch;
	};
	Snapshot slots[3]={};
	std::atomic<unsigned> shared{2};
	unsigned writer=1,total=0,epoch=0;
	unsigned reader=0;

public:
	void publish(unsigned pulses,const LinkPulseWindow &window)
	{
		if (window.reset) {
			total=0;
			++epoch;
		}
		total+=pulses;
		slots[writer]={window,total,epoch};
		writer=shared.exchange(writer|Ready,std::memory_order_acq_rel)&~Ready;
	}
	bool pending() const { return (shared.load(std::memory_order_acquire)&Ready)!=0; }
	bool take(unsigned &pulses,LinkPulseWindow &window)
	{
		if (!pending()) return false;
		const unsigned previous=slots[reader].total;
		const unsigned lastEpoch=slots[reader].epoch;
		reader=shared.exchange(reader,std::memory_order_acq_rel)&~Ready;
		const auto &latest=slots[reader];
		window=latest.window;
		window.reset=latest.epoch!=lastEpoch;
		pulses=window.reset ? latest.total : latest.total-previous;
		return true;
	}
};

#endif
