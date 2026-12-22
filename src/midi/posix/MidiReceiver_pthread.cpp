/*
 *  midi/posix/MidiReceiver_pthread.cpp
 *
 *  Copyright 2009 Peter Barth
 *
 *  This file is part of Milkytracker.
 *
 *  Milkytracker is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Milkytracker is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Milkytracker.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

/*
 *  MidiReceiver.cpp
 *  MilkyTracker
 *
 *  Created by Peter Barth on 08.04.06.
 *
 */

#include "MidiReceiver_pthread.h"
#include "RtMidi.h"
#include <iostream>
#include <utility>
#include "MidiTools.h"

// RtMidi 6.1 declares its types in rt::midi. Keep the library's own
// declarations local here so older global definitions work as well.
struct MidiReceiver::Input
{
	RtMidiIn port;
};

MidiReceiver::MidiReceiver(MidiEventHandler& midiEventHandler) :
	midiEventHandler(midiEventHandler),
	recordVelocity(false),
	velocityAmplify(100)
{
}

MidiReceiver::~MidiReceiver() = default;

bool MidiReceiver::startRecording(unsigned int deviceID)
{
	stopRecording();
	try
	{
		std::unique_ptr<Input> input(new Input);
		const unsigned int ports = input->port.getPortCount();
		std::cout << "MIDI: scanning input ports:\n";
		for (unsigned int i = 0; i < ports; ++i)
			std::cout << "MIDI:  " << i << ". " << input->port.getPortName(i) << '\n';
		if (deviceID >= ports)
			return false;

		input->port.openPort(deviceID);
		input->port.setCallback(&receiverCallback, this);
		input->port.ignoreTypes(true, true, true);
		midiin = std::move(input);
		return true;
	}
	catch (const RtMidiError &error)
	{
		error.printMessage();
		return false;
	}
}

void MidiReceiver::stopRecording()
{
	midiin.reset();
}

void MidiReceiver::processMessage(double deltatime, std::vector<unsigned char>* message, int offset)
{
	int command = static_cast<int>(message->at(offset));
	
	if (command >= 128 && command <= 143)
	{
		int note = static_cast<int>(message->at(offset+1));
		// One octave less
		note -= 12;
		if (note < 1) note = 1;
		
		midiEventHandler.keyUp(note);
	}
	else if (command >= 144 && command <= 159)
	{
		int note = static_cast<int>(message->at(offset+1));
		// One octave less
		note -= 12;
		if (note < 1) note = 1;
		
		int velocity = static_cast<int>(message->at(offset+2));
		
		if (velocity == 0)
		{
			midiEventHandler.keyUp(note);
		}
		else
		{
			midiEventHandler.keyDown(note, recordVelocity ? vol126to255(velocity-1, velocityAmplify) : 0xff);
		}
	}	
}

void MidiReceiver::receiverCallback(double deltatime, std::vector<unsigned char>* message, void* userData)
{
	MidiReceiver* midiReceiver = reinterpret_cast<MidiReceiver*>(userData);
	
	if (message->size() == 3)
	{
		midiReceiver->processMessage(deltatime, message, 0);
	}
}
