#ifndef MILKY_COMPACT_SAMPLE_H
#define MILKY_COMPACT_SAMPLE_H

#include "MEDSampleEditor.h"
#include "CompactMOD.h"
#include <cstdlib>

// A MOD stores the samples consecutively after its last pattern.
// Edit signed bytes in place and keep only the changed range for undo.
class CompactSample {
	using Action=TrackerActions::Action;
	struct Free { void operator()(unsigned char *p) const { std::free(p); } };
	std::unique_ptr<unsigned char,Free> history;
	int savedStart=0,savedLength=0,source=0;
	MEDSampleView view={};
public:
	void refresh(const CompactMOD &song,int instrument);
	void update(TrackerUIUpdates &ui) const;
	const MEDSampleView &graph() const { return view; }
	static bool supports(int id);
	const char *command(CompactMOD &song,Action a,int value,bool &dirty,const MEDSampleStroke *stroke=nullptr);
};
#endif
