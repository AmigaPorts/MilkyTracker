#include "MEDRecorder.h"
#include "../../milkyplay/drivers/amiga/AudioDriver_AHI.h"
#include <devices/ahi.h>
#include <proto/exec.h>

// ahi.device V4 CMD_READ converts the selected input to the requested
// rate. Preserve its returned offset between successive asynchronous reads.
namespace {
class AHIInput final : public MEDInput {
	MsgPort *port=nullptr;
	AHIRequest *request=nullptr;
	bool opened=false,pending=false,reserved=false;
	unsigned frequency=0;
	short buffer[1024];
	IORequest *io() const { return reinterpret_cast<IORequest *>(request); }
	bool openUnit()
	{
		request->ahir_Version=4;
		if (OpenDevice(AHINAME,AHI_DEFAULT_UNIT,io(),0)) return false;
		opened=true;
		return discard();
	}
	void submit()
	{
		auto &r=request->ahir_Std;
		r.io_Command=CMD_READ;
		r.io_Data=buffer;
		r.io_Length=(frequency/50)*sizeof(short);
		r.io_Flags=0;
		r.io_Error=0;
		request->ahir_Version=4;
		request->ahir_Type=AHIST_M16S;
		request->ahir_Frequency=frequency;
		SendIO(io());
		pending=true;
	}
	void stop()
	{
		if (!pending) return;
		if (!CheckIO(io())) AbortIO(io());
		WaitIO(io());
		pending=false;
	}
public:
	~AHIInput() override
	{
		stop();
		if (opened) CloseDevice(io());
		if (request) DeleteIORequest(io());
		if (port) DeleteMsgPort(port);
		if (reserved) AHIOutput::resumeAfterInput();
	}
	bool start(unsigned rate)
	{
		if (rate<50 || rate/50>1024) return false;
		frequency=rate;
		port=CreateMsgPort();
		if (!port) return false;
		request=reinterpret_cast<AHIRequest *>(CreateIORequest(port,sizeof(AHIRequest)));
		if (!request) return false;
		return openUnit();
	}
	bool discard() override
	{
		stop();
		request->ahir_Std.io_Offset=0;
		submit();
		return true;
	}
	int read(short *data,int capacity) override
	{
		if (!pending || !CheckIO(io())) return 0;
		pending=false;
		const auto result=WaitIO(io());
		if (result==AHIE_HALFDUPLEX && !reserved) {
			// AHI releases a half-duplex unit on its last CloseDevice.
			// Retry once, keeping the writer suspended until this input closes.
			CloseDevice(io());
			opened=false;
			reserved=AHIOutput::suspendForInput();
			return reserved && openUnit() ? 0 : -1;
		}
		if (result) return -1;
		const unsigned n=request->ahir_Std.io_Actual/sizeof(short);
		if (!n || n>1024 || n>unsigned(capacity)) return -1;
		std::copy_n(buffer,n,data);
		submit();
		return n;
	}
};
}

std::unique_ptr<MEDInput> MEDInput::open(unsigned rate)
{
	std::unique_ptr<AHIInput> input(new(std::nothrow) AHIInput);
	if (!input || !input->start(rate)) return nullptr;
	return std::unique_ptr<MEDInput>(input.release());
}
