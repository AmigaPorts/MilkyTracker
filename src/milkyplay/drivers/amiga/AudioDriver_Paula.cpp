#include "AudioDriver_Paula.h"
#include "MasterMixer.h"

#define AUDIO_REGBASE(CH)       (CUSTOM_REGBASE + 0x0a0 + ((CH & 0x3) << 4))
#define AUDIO_REG(CH, IDX)      (AUDIO_REGBASE(CH) + (IDX))

#define AUDIO_LOCHI(CH)         AUDIO_REG(CH, 0x00)
#define AUDIO_LOCLO(CH)         AUDIO_REG(CH, 0x02)
#define AUDIO_LENGTH(CH)        AUDIO_REG(CH, 0x04)
#define AUDIO_PERIOD(CH)        AUDIO_REG(CH, 0x06)
#define AUDIO_VOLUME(CH)        AUDIO_REG(CH, 0x08)

#define MAX_CHANNELS            4

AudioDriver_Paula::AudioDriver_Paula()
{
}

AudioDriver_Paula::~AudioDriver_Paula()
{
}

mp_sint32
AudioDriver_Paula::getChannels() const
{
    return MAX_CHANNELS;
}

const char*
AudioDriver_Paula::getDriverID()
{
    return "Commodore Paula Audio 4-ch";
}

mp_sint32
AudioDriver_Paula::getPreferredBufferSize() const
{
    return 8192;
}

mp_sint32
AudioDriver_Paula::initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer)
{
#if DEBUG_DRIVER
    printf("%s\n", __PRETTY_FUNCTION__);
    printf("Hi baby, my name is Paula.\n");
    printf("Wanted buffer size: %ld\n", bufferSizeInWords);
    printf("Wanted mix frequency: %ld\n", mixFrequency);
#endif

    mixFrequency = 22050;

    return AudioDriver_Amiga::initDevice(bufferSizeInWords, mixFrequency, mixer);
}

// ---------------------------------------------------------------------------
// Mix
// ---------------------------------------------------------------------------

mp_sint32
AudioDriver_Paula_Mix::initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer)
{
#if DEBUG_DRIVER
    printf("Driver outputting in Mix mode\n");
#endif

    return AudioDriver_Paula::initDevice(bufferSizeInWords, mixFrequency, mixer);
}

mp_sint32
AudioDriver_Paula_Mix::allocResources()
{
    // Fetch buffer for 16-bit stereo
    samplesFetched = (mp_sword *) AllocMem(fetchSize * sizeof(mp_sword) * MP_NUMCHANNELS, MEMF_PUBLIC | MEMF_CLEAR);

    // Ring buffers for each side
    samplesLeft = (mp_sbyte *) AllocMem(ringSize * sizeof(mp_sbyte), MEMF_CHIP | MEMF_CLEAR);
    samplesRight = (mp_sbyte *) AllocMem(ringSize * sizeof(mp_sbyte), MEMF_CHIP | MEMF_CLEAR);

    return 0;
}

void
AudioDriver_Paula_Mix::deallocResources()
{
    FreeMem(samplesRight, ringSize * sizeof(mp_sbyte));
    FreeMem(samplesLeft, ringSize * sizeof(mp_sbyte));

    FreeMem(samplesFetched, fetchSize * sizeof(mp_sword) * MP_NUMCHANNELS);
}

void
AudioDriver_Paula_Mix::initHardware()
{
    mp_uword period = PAULA_CLK / this->mixFrequency;

    *((volatile mp_uint32 *) AUDIO_LOCHI(0)) = (mp_uint32) samplesLeft;
    *((volatile mp_uword *) AUDIO_LENGTH(0)) = chunkSize >> 1;
    *((volatile mp_uword *) AUDIO_PERIOD(0)) = period;

    *((volatile mp_uint32 *) AUDIO_LOCHI(1)) = (mp_uint32) samplesRight;
    *((volatile mp_uword *) AUDIO_LENGTH(1)) = chunkSize >> 1;
    *((volatile mp_uword *) AUDIO_PERIOD(1)) = period;
}

void
AudioDriver_Paula_Mix::setGlobalVolume(mp_ubyte volume)
{
    for(int i = 0; i < MAX_CHANNELS; i++) {
        *((volatile mp_uword *) AUDIO_VOLUME(i)) = volume;
    }
}

void
AudioDriver_Paula_Mix::disableDMA()
{
    *((volatile mp_uword *) CUSTOM_DMACON) = DMAF_AUD0 | DMAF_AUD1;
}

void
AudioDriver_Paula_Mix::enableDMA()
{
    *((volatile mp_uword *) CUSTOM_DMACON) = DMAF_SETCLR | DMAF_AUD0 | DMAF_AUD1;
}

void
AudioDriver_Paula_Mix::playAudioImpl()
{
    *((volatile mp_uint32 *) AUDIO_LOCHI(0)) = (mp_uint32) (samplesLeft + idxRead);
    *((volatile mp_uword *) AUDIO_LENGTH(0)) = chunkSize >> 1;

    *((volatile mp_uint32 *) AUDIO_LOCHI(1)) = (mp_uint32) (samplesRight + idxRead);
    *((volatile mp_uword *) AUDIO_LENGTH(1)) = chunkSize >> 1;
}

void
AudioDriver_Paula_Mix::bufferAudioImpl()
{
    mp_sword * f = samplesFetched;
    mp_sbyte
        * l = samplesLeft + idxWrite,
        * r = samplesRight + idxWrite;

    if (isMixerActive())
        mixer->mixerHandler(f);
    else
        memset(f, 0, fetchSize * sizeof(mp_sword) * MP_NUMCHANNELS);

    for(int i = 0; i < fetchSize; i++) {
        *(l++) = *(f++) >> 8;
        *(r++) = *(f++) >> 8;
    }
}

// ---------------------------------------------------------------------------
// DirectOut
// ---------------------------------------------------------------------------

mp_sint32
AudioDriver_Paula_DirectOut::initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer)
{
#if DEBUG_DRIVER
    printf("%s\n", __PRETTY_FUNCTION__);
    printf("Driver outputting in DirectOut mode\n");
#endif

    return AudioDriver_Paula::initDevice(bufferSizeInWords, mixFrequency, mixer);
}

bool
AudioDriver_Paula_DirectOut::isMultiChannel() const
{
    return true;
}

mp_sint32
AudioDriver_Paula_DirectOut::allocResources()
{
    // Fetch buffers for each channel (16-bit stereo)
    chanFetch = (mp_sword **) AllocMem(nChannels * sizeof(mp_sword *), MEMF_PUBLIC | MEMF_CLEAR);
    for(int i = 0; i < nChannels; i++)
        chanFetch[i] = (mp_sword *) AllocMem(fetchSize * sizeof(mp_sword) * MP_NUMCHANNELS, MEMF_PUBLIC | MEMF_CLEAR);

    // Ring buffers for each channel
    chanRing = (mp_sbyte **) AllocMem(nChannels * sizeof(mp_sbyte *), MEMF_PUBLIC | MEMF_CLEAR);
    for(int i = 0; i < nChannels; i++)
        chanRing[i] = (mp_sbyte *) AllocMem(ringSize * sizeof(mp_sbyte), MEMF_CHIP | MEMF_CLEAR);

    mixerProxy = new MixerProxyDirectOut(nChannels);

    return 0;
}

void
AudioDriver_Paula_DirectOut::deallocResources()
{
    delete mixerProxy;

    for(int i = 0; i < nChannels; i++)
        FreeMem(chanRing[i], ringSize * sizeof(mp_sbyte));
    FreeMem(chanRing, nChannels * sizeof(mp_sbyte *));

    for(int i = 0; i < nChannels; i++)
        FreeMem(chanFetch[i], fetchSize * sizeof(mp_sword) * MP_NUMCHANNELS);
    FreeMem(chanFetch, nChannels * sizeof(mp_sword *));
}

void
AudioDriver_Paula_DirectOut::initHardware()
{
    mp_uword period = PAULA_CLK / this->mixFrequency;

    for(int i = 0; i < MAX_CHANNELS; i++) {
        *((volatile mp_uint32 *) AUDIO_LOCHI(i)) = (mp_uint32) chanRing[i];
        *((volatile mp_uword *) AUDIO_LENGTH(i)) = chunkSize >> 1;
        *((volatile mp_uword *) AUDIO_PERIOD(i)) = period;
    }
}

void
AudioDriver_Paula_DirectOut::setGlobalVolume(mp_ubyte volume)
{
    for(int i = 0; i < MAX_CHANNELS; i++) {
        *((volatile mp_uword *) AUDIO_VOLUME(i)) = volume;
    }
}

void
AudioDriver_Paula_DirectOut::disableDMA()
{
    *((volatile mp_uword *) CUSTOM_DMACON) = DMAF_AUDIO;
}

void
AudioDriver_Paula_DirectOut::enableDMA()
{
    *((volatile mp_uword *) CUSTOM_DMACON) = DMAF_SETCLR | DMAF_AUDIO;
}

void
AudioDriver_Paula_DirectOut::playAudioImpl()
{
    for(int i = 0; i < MAX_CHANNELS; i++) {
        *((volatile mp_uint32 *) AUDIO_LOCHI(i)) = (mp_uint32) (chanRing[i] + idxRead);
        *((volatile mp_uword *) AUDIO_LENGTH(i)) = chunkSize >> 1;
    }
}

void
AudioDriver_Paula_DirectOut::bufferAudioImpl()
{
    if (isMixerActive()) {
        for(int i = 0; i < MAX_CHANNELS; i++)
            mixerProxy->setBuffer<mp_sword>(i, chanFetch[i]);
        mixer->mixerHandler(NULL, mixerProxy);

        for(int i = 0; i < MAX_CHANNELS; i++) {
            mp_sword * s = chanFetch[i];
            mp_sbyte * d = chanRing[i] + idxWrite;
            int l = -1;

            for(int j = 0; j < fetchSize; j++) {
                *(d++) = *(s++) >> 8;
                s++;
            }
        }
    } else {
        for(int i = 0; i < MAX_CHANNELS; i++)
            memset(chanRing[i] + idxWrite, 0, fetchSize * sizeof(mp_sbyte));
    }
}

// ---------------------------------------------------------------------------
// ResampleHW
// ---------------------------------------------------------------------------

mp_sint32
AudioDriver_Paula_ResampleHW::initDevice(mp_sint32 bufferSizeInWords, mp_uint32 mixFrequency, MasterMixer* mixer)
{
#if DEBUG_DRIVER
    printf("%s\n", __PRETTY_FUNCTION__);
    printf("Driver outputting in ResampleHW mode\n");
#endif

    return AudioDriver_Paula::initDevice(bufferSizeInWords, mixFrequency, mixer);
}

bool
AudioDriver_Paula_ResampleHW::isMultiChannel() const
{
    return true;
}

mp_sint32
AudioDriver_Paula_ResampleHW::allocResources()
{
    zeroSample = (mp_sbyte *) AllocMem(16, MEMF_CHIP | MEMF_CLEAR);
    if (!zeroSample) return MP_OUT_OF_MEMORY;
    mixerProxy = new MixerProxyHardwareOut(nChannels, this);

    return 0;
}

void
AudioDriver_Paula_ResampleHW::deallocResources()
{
    FreeMem(zeroSample, 16);
    delete mixerProxy;
}

void
AudioDriver_Paula_ResampleHW::initHardware()
{
    newDMACON = 0;

    for(int i = 0; i < MAX_CHANNELS; i++) {
        channelLoopStart[i] = 0;
        channelRepeatLength[i] = 1;
        channelSamplePos[i] = 0;
        channelPeriod[i] = 1;
        channelPlaybackShift[i] = 0;
    }
}

void
AudioDriver_Paula_ResampleHW::bufferAudioImpl()
{
    if(isMixerActive()) {
        mixer->mixerHandler(NULL, mixerProxy);
    }
}

void
AudioDriver_Paula_ResampleHW::bufferAudio()
{
}

void
AudioDriver_Paula_ResampleHW::disableIRQ()
{
    if(!irqEnabled)
        return;

    if(!wasExterIRQEnabled)
        custom.intena = INTF_EXTER;
    RemIntServer(INTB_EXTER, irqPlayAudio);

    // Restore CIA registers
    ciab.ciatalo = oldTimerALo;
    ciab.ciatahi = oldTimerAHi;
    ciab.ciatblo = oldTimerBLo;
    ciab.ciatbhi = oldTimerBHi;

    // Disable CIA interrupts
    ciab.ciaicr = CIAICRF_IR | CIAICRF_FLG | CIAICRF_SP | CIAICRF_ALRM | CIAICRF_TB | CIAICRF_TA;

    irqEnabled = false;
}

void
AudioDriver_Paula_ResampleHW::enableIRQ()
{
    if(irqEnabled)
        return;

    // Save regs
    oldTimerALo = ciab.ciatalo;
    oldTimerAHi = ciab.ciatahi;
    oldTimerBLo = ciab.ciatblo;
    oldTimerBHi = ciab.ciatbhi;

    // Disable CIA interrupts
    ciab.ciaicr = CIAICRF_IR | CIAICRF_FLG | CIAICRF_SP | CIAICRF_ALRM | CIAICRF_TB | CIAICRF_TA;

    // Reset Timer A
    ciab.ciacra = CIACRAF_LOAD | CIACRAF_START;
    ciab.ciatalo = (1773447/125)&0xff;
    ciab.ciatahi = (1773447/125)>>8;

    // Reset Timer B
    ciab.ciacrb = CIACRBF_LOAD;
    ciab.ciatblo = 576&0xff;
    ciab.ciatbhi = 576>>8;

    // Enable CIA interrupt
    ciab.ciaicr = CIAICRF_SETCLR | CIAICRF_TB | (mixerProxy->hardwareChannels() ? 0 : CIAICRF_TA);

    // Read current EXTER IRQ state
    wasExterIRQEnabled = (custom.intenar & INTF_EXTER) ? true : false;

    // Enable channel playback interrupt
    AddIntServer(INTB_EXTER, irqPlayAudio);
    if(!wasExterIRQEnabled)
        custom.intena = INTF_SETCLR | INTF_EXTER;
    irqEnabled = true;
}

void
AudioDriver_Paula_ResampleHW::disableDMA()
{
    custom.dmacon = DMAF_AUDIO;
}

void
AudioDriver_Paula_ResampleHW::playAudio()
{
    // Read ICR (which clears the reg!)
    UBYTE icr = ciab.ciaicr;

    // If Timer-A has been fired
    if((icr & CIAICRF_TA) && !firstDirect && !mixerProxy->hardwareChannels()) {
        bufferAudioImpl();
    }

    // If Timer-B has been fired
    if(icr & CIAICRF_TB) {
        if(newDMACON) {
            //
            // First round
            //

            // Enable one-shot timer to set repeat
            ciab.ciacrb = CIACRBF_LOAD | CIACRBF_RUNMODE | CIACRBF_START;

            // Enable DMA channels
            custom.dmacon = DMAF_SETCLR | newDMACON;
            newDMACON = 0;
        } else {
            //
            // Second round
            //

            // Set sample pointers and lengths
            for (unsigned i=firstDirect;i<4;++i) {
                *((volatile mp_uint32 *) AUDIO_LOCHI(i)) = channelLoopStart[i];
                *((volatile mp_uword *) AUDIO_LENGTH(i)) = channelRepeatLength[i];
            }
        }
    }
}

void
AudioDriver_Paula_ResampleHW::setChannelFrequency(ChannelMixer::TMixerChannel * chn)
{
    // Keep position accounting in source frames even when DMA uses a shorter copy.
    const unsigned shift = channelPlaybackShift[chn->index];
    const unsigned period = chn->period > 0 ? unsigned(chn->period) >> (10-shift) : 0;
    const unsigned actual = period < 124 ? 124 : period;
    *((volatile mp_uword *) AUDIO_PERIOD(chn->index)) = actual;
    channelPeriod[chn->index] = actual >> shift;
}

void
AudioDriver_Paula_ResampleHW::setChannelVolume(ChannelMixer::TMixerChannel * chn)
{
    mp_sint32 vol = 0;

    switch (chn->index & 3) {
        case 0:
        case 3:
            vol = chn->finalvoll;
            break;
        case 1:
        case 2:
            vol = chn->finalvolr;
            break;
    }

    if (!(chn->flags & ChannelMixer::MP_SAMPLE_PLAY)) vol = 0;
    *((volatile mp_uword *) AUDIO_VOLUME(chn->index)) = ((vol >> 21) + 6) >> 3;
}

void
AudioDriver_Paula_ResampleHW::playSample(ChannelMixer::TMixerChannel * chn)
{
    const unsigned shift = SamplePool::scale(chn->sample,chn->period,chn->loopend-chn->loopstart);
    const mp_sbyte *pcm = SamplePool::version(chn->sample,shift,(chn->flags & 4)!=0);
    channelPlaybackShift[chn->index] = shift;
    const mp_sint32 start = (chn->loopstart >> shift) & ~1;
    const mp_sint32 end = (chn->loopend >> shift) & ~1;
    if (!pcm || end < 2 || ((chn->flags & 3) && end-start < 2)) {
        stopSample(chn);
        return;
    }
    // A synth table can change waveform on every tick. Paula latches
    // AUDxLC/AUDxLEN when the current loop finishes. Turning DMA off here
    // would truncate that loop and insert a gap on each change.
    const unsigned i = chn->index;
    if ((chn->flags & ChannelMixer::MP_SAMPLE_WAVECHANGE) &&
        (chn->flags & 3) == 1 && channelLoopStart[i] &&
        channelLoopStart[i] != (mp_uint32)zeroSample && !(newDMACON & (DMAF_AUD0 << i))) {
        channelLoopStart[i] = (mp_uint32)(pcm + start);
        channelRepeatLength[i] = (mp_uword)((end - start) >> 1);
        *((volatile mp_uint32 *) AUDIO_LOCHI(i)) = channelLoopStart[i];
        *((volatile mp_uword *) AUDIO_LENGTH(i)) = channelRepeatLength[i];
        setChannelFrequency(chn);
        setChannelVolume(chn);
        return;
    }

    ciab.ciacrb = CIACRBF_LOAD;

    // Stop running sample
    *((volatile mp_uword *) CUSTOM_DMACON) = DMAF_AUD0 << chn->index;

    mp_sint32 smppos = (chn->flags & ChannelMixer::MP_SAMPLE_RESTART) ? chn->smppos : channelSamplePos[chn->index];

    /*printf("ch %ld play = $%08lx smppos = $%08lx, $%08lx, $%08lx, loopend = $%08lx\n",
        chn->index, chn->sample, chn->smppos, smppos, hwChannelPos[chn->index], chn->loopend);*/

    // When end of sample is reached, either loop or stop
    if(smppos >= chn->loopend) {
        if ((chn->flags & 3) == 0) {
            // No loop
            stopSample(chn);
            return;
        } else {
            smppos = ((smppos - chn->loopstart) % (chn->loopend - chn->loopstart)) + chn->loopstart;
        }
    }

    const mp_sint32 offset = (smppos >> shift) & ~1;
    if (offset >= end) { stopSample(chn); return; }
    *((volatile mp_uint32 *) AUDIO_LOCHI(chn->index)) = (mp_uint32) (pcm + offset);
    *((volatile mp_uword *) AUDIO_LENGTH(chn->index)) = (mp_uword) (((end - offset) >> 1) & 0xffff);
    channelSamplePos[chn->index] = smppos;

    setChannelFrequency(chn);
    setChannelVolume(chn);

    if ((chn->flags & 3) == 0) {
        channelLoopStart[chn->index] = (mp_uint32) zeroSample;
        channelRepeatLength[chn->index] = 1;
    } else {
        channelLoopStart[chn->index] = (mp_uint32) (pcm + start);
        channelRepeatLength[chn->index] = (mp_uword) (((end - start) >> 1) & 0xffff);
    }

    // And mark DMA channel as to be played
    newDMACON |= DMAF_AUD0 << chn->index;

    //
    // After processing plays and stops, this continues in tickDone
    // to enable the interrupt which enables the DMA
    //
}

void
AudioDriver_Paula_ResampleHW::stopSample(ChannelMixer::TMixerChannel * chn)
{
    //printf("ch %ld stop = %ld\n", chn->index, chn->sample);

    // Stop running sample
    *((volatile mp_uword *) CUSTOM_DMACON) = DMAF_AUD0 << chn->index;

    newDMACON &= ~(DMAF_AUD0 << chn->index);
    channelSamplePos[chn->index] = 0;
    channelLoopStart[chn->index] = 0;
    channelRepeatLength[chn->index] = 1;
    channelPeriod[chn->index] = 1;

    //
    // See playSample what happens next!
    //
}

void
AudioDriver_Paula_ResampleHW::tickDone(ChannelMixer::TMixerChannel * chn, mp_uint32 count, bool filterOn)
{
    setHardwareFilter(filterOn);
    int i;
    ChannelMixer::TMixerChannel *voices = chn;

    // Handle one-shot
    chn+=firstDirect;
    for(i = firstDirect; i < MAX_CHANNELS && i < count; i++) {
        if((chn->flags & 3) == 0 && chn->flags & 8192 && channelSamplePos[i] >= chn->loopend) {
            chn->flags &= ~8192;
            chn->flags |= 1;
            chn->loopend = chn->loopendcopy;

            const unsigned shift = channelPlaybackShift[i];
            const mp_sbyte *pcm = SamplePool::version(chn->sample,shift,(chn->flags & 4)!=0);
            const mp_sint32 start = (chn->loopstart >> shift) & ~1;
            const mp_sint32 end = (chn->loopend >> shift) & ~1;
            if (!pcm || end-start < 2) { stopSample(chn++); continue; }
            channelLoopStart[i] = (mp_uint32)(pcm + start);
            channelRepeatLength[i] = (mp_uword) (((end - start) >> 1) & 0xffff);
            channelSamplePos[i] = ((channelSamplePos[i] - chn->loopstart) % (chn->loopend - chn->loopstart)) + chn->loopstart;

            newDMACON |= DMAF_AUD0 << i;
        }

        chn++;
    }

    // If there are new samples playing on a channel, let irqEnableChannels enable the DMA for us
    if(newDMACON) {
        // Enable one-shot timer to set repeat
        ciab.ciacrb = CIACRBF_LOAD | CIACRBF_RUNMODE | CIACRBF_START;
    }

    for(i = firstDirect; i < MAX_CHANNELS && i < count; i++) {
        // Direct outputs share the actual split buffer interval at every SPD.
        ChannelMixer::TMixerChannel &v=voices[i];
        if (!(v.flags & ChannelMixer::MP_SAMPLE_PLAY) || !channelPeriod[i]) continue;
        int pos=channelSamplePos[i]+blockClocks/channelPeriod[i];
        if (pos>=v.loopend && (v.flags&3) && v.loopend>v.loopstart)
            pos=v.loopstart+(pos-v.loopstart)%(v.loopend-v.loopstart);
        else if (pos>v.loopend) pos=v.loopend;
        v.smppos=channelSamplePos[i]=pos;
    }
}

int
AudioDriver_Paula_ResampleHW::getOperationFrequency()
{
    return REFRESHRATE;
}


// AUD0 reloads all paired buffers in phase. Timer B still latches the
// sample loops for any remaining direct outputs.
mp_sint32 AudioDriver_Paula_Split::allocResources()
{
    mp_sint32 result=AudioDriver_Paula_ResampleHW::allocResources();
    if (result<0) return result;
    pcm=(mp_sbyte *)AllocMem(8*PaulaSplit::Capacity,MEMF_CHIP|MEMF_CLEAR);
    if (!pcm) {
        AudioDriver_Paula_ResampleHW::deallocResources();
        return MP_OUT_OF_MEMORY;
    }
    delete mixerProxy;
    mixerProxy=new MixerProxyHardwareOut(PaulaSplit::MaxVoices,&route);
    return 0;
}

void AudioDriver_Paula_Split::deallocResources()
{
    FreeMem(pcm,8*PaulaSplit::Capacity);
    pcm=NULL;
    AudioDriver_Paula_ResampleHW::deallocResources();
}

mp_sint32 AudioDriver_Paula_Split::reloadService(register AudioDriver_Paula_Split *driver __asm("a1"))
{
    custom.intreq=INTF_AUD0;
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000
    const unsigned playingClocks=driver->blockClocks;
#endif
    driver->onReload();
#if defined(AMIGA_ARCH) && AMIGA_ARCH == 68000
    // A pending reload means Paula repeated the playing buffer while
    // we were filling the next one. Charge its time to the next service
    // instead of recursing into the mixer. AUD0 only reports one repeat.
    if (custom.intreqr&INTF_AUD0) {
        custom.intreq=INTF_AUD0;
        if (driver->queued) driver->repeatedClocks=playingClocks;
    }
#endif
    return 0;
}

void AudioDriver_Paula_Split::enableIRQ()
{
    if (irqEnabled) return;
    custom.intena=INTF_AUD0;
    reload=*irqPlayAudio;
    reload.is_Code=(void(*)())reloadService;
    irqAudioOld=SetIntVector(INTB_AUD0,&reload);
    AudioDriver_Paula_ResampleHW::enableIRQ();
}

void AudioDriver_Paula_Split::disableIRQ()
{
    if (!irqEnabled) return;
    custom.intena=INTF_AUD0;
    AudioDriver_Paula_ResampleHW::disableIRQ();
    custom.intreq=INTF_AUD0;
    SetIntVector(INTB_AUD0,irqAudioOld);
    irqAudioOld=NULL;
}

void AudioDriver_Paula_Split::resetOutput()
{
    custom.intena=INTF_AUD0;
    custom.dmacon=DMAF_AUDIO;
    ciab.ciacrb=CIACRBF_LOAD;
    firstDirect=starts=stops=half=0;
    repeatedClocks=0;
    blockClocks=PAULA_CLK/REFRESHRATE;
    queued=false;
    initHardware();
}

void AudioDriver_Paula_Split::disableDMA()
{
    if (irqEnabled) {
        resetOutput();
        ciab.ciaicr=CIAICRF_SETCLR|CIAICRF_TA;
    } else AudioDriver_Paula_ResampleHW::disableDMA();
}

void AudioDriver_Paula_Split::onReload()
{
    // The packet queued last time has just started. Apply its direct
    // triggers now, before preparing the following packet.
    if (!firstDirect) return;
    if (queued && revision==SamplePool::revision) applyDirect();
    starts=stops=0;
    filled=false;
    bufferAudioImpl();
    if (!filled && firstDirect) disableDMA();
}

ProxyProcessor::BlockTiming AudioDriver_Paula_Split::Route::beginBlock(const TXMHeader *song, unsigned tempo, mp_uint32 &count)
{
    auto &d=driver;
    unsigned previous=d.split.period;
    const BlockTiming timing=d.split.configure(song,tempo,count,d.repeatedClocks);
    d.repeatedClocks=0;
    if (d.firstDirect!=d.split.pairs || (d.firstDirect && previous!=d.split.period)) {
        d.resetOutput();
        if (d.split.pairs) {
            ciab.ciaicr=CIAICRF_TA;
            d.firstDirect=d.split.pairs;
        } else ciab.ciaicr=CIAICRF_SETCLR|CIAICRF_TA;
    }
    return timing;
}

void AudioDriver_Paula_Split::Route::playSample(Voice *v)
{
    if (!driver.firstDirect) driver.playSample(v);
    else if (v->index<4) {
        driver.starts|=1u<<v->index;
        driver.stops&=~(1u<<v->index);
    }
}

void AudioDriver_Paula_Split::Route::stopSample(Voice *v)
{
    if (!driver.firstDirect) driver.stopSample(v);
    else if (v->index<4) {
        driver.stops|=1u<<v->index;
        driver.starts&=~(1u<<v->index);
    }
}

void AudioDriver_Paula_Split::Route::setChannelVolume(Voice *v)
{
    if (!driver.firstDirect) driver.setChannelVolume(v);
}

void AudioDriver_Paula_Split::Route::setChannelFrequency(Voice *v)
{
    if (!driver.firstDirect) driver.setChannelFrequency(v);
}

void AudioDriver_Paula_Split::applyDirect()
{
    for (unsigned i=firstDirect;i<4;++i) {
        Voice *v=pending+i;
        if (stops&(1u<<i)) stopSample(v);
        else if (starts&(1u<<i)) playSample(v);
        else {
            setChannelVolume(v);
            if (v->flags&ChannelMixer::MP_SAMPLE_PLAY) setChannelFrequency(v);
        }
    }
    tickDone(pending,4,pendingFilter);
}

void AudioDriver_Paula_Split::Route::tickDone(Voice *voices,mp_uint32 count,bool filterOn)
{
    auto &d=driver;
    if (!d.firstDirect) {
        d.tickDone(voices,count,filterOn);
        return;
    }
    // The paired PCM starts on the next reload, together with the direct voices.
    d.pendingFilter=filterOn;
    d.filled=true;
    for (unsigned i=d.firstDirect;i<4;++i) {
        Voice &v=d.pending[i], &src=voices[i];
        if (d.queued && !(d.starts&(1u<<i)) && v.sample==src.sample) src.smppos=v.smppos;
        v.index=i;
        v.flags=src.flags;
        v.sample=src.sample;
        v.smppos=src.smppos;
        v.loopstart=src.loopstart;
        v.loopend=src.loopend;
        v.loopendcopy=src.loopendcopy;
        v.period=src.period;
        // Match the fixed half-scale gain of the two summed voices.
        v.finalvoll=v.finalvolr=(src.finalvoll>src.finalvolr ? src.finalvoll : src.finalvolr)/2;
    }
    d.blockClocks=d.split.frames*d.split.period;
    d.revision=SamplePool::revision;
    // Finish the entire bank before publishing any pointers. A reload
    // during mixing must not put one output ahead of the others.
    mp_sbyte *bank=d.pcm+d.half*PaulaSplit::Capacity;
    for (unsigned i=0;i<d.firstDirect;++i)
        d.split.render(i,voices,count,bank+2*i*PaulaSplit::Capacity);
    for (unsigned i=0;i<d.firstDirect;++i) {
        mp_sbyte *out=bank+2*i*PaulaSplit::Capacity;
        *((volatile mp_uint32 *)AUDIO_LOCHI(i))=(mp_uint32)out;
        *((volatile mp_uword *)AUDIO_LENGTH(i))=d.split.frames/2;
        *((volatile mp_uword *)AUDIO_PERIOD(i))=d.split.period;
        *((volatile mp_uword *)AUDIO_VOLUME(i))=64;
    }
    d.half^=1;
    if (!d.queued) {
        d.queued=true;
        custom.intreq=INTF_AUD0;
        custom.dmacon=DMAF_SETCLR|((1u<<d.firstDirect)-1);
        custom.intena=INTF_SETCLR|INTF_AUD0;
    }
}
