#if !defined(_SSM4567_H_)
#define _SSM4567_H_

#pragma warning(disable:4200)  // suppress nameless struct/union warning
#pragma warning(disable:4201)  // suppress nameless struct/union warning
#pragma warning(disable:4214)  // suppress bit field types other than int warning
#include <initguid.h>
#include <wdm.h>

#pragma warning(default:4200)
#pragma warning(default:4201)
#pragma warning(default:4214)
#include <wdf.h>

#include <acpiioct.h>
#include <ntstrsafe.h>

#include "stdint.h"

#include "spb.h"

#define JACKDESC_RGB(r, g, b) \
    ((COLORREF)((r << 16) | (g << 8) | (b)))

//
// String definitions
//

#define DRIVERNAME                 "ssm4567.sys: "

#define SSM4567_POOL_TAG            (ULONG) 'B343'

#define true 1
#define false 0

typedef enum {
	CSAudioEndpointTypeDSP,
	CSAudioEndpointTypeSpeaker,
	CSAudioEndpointTypeHeadphone,
	CSAudioEndpointTypeMicArray,
	CSAudioEndpointTypeMicJack
} CSAudioEndpointType;

typedef enum {
	CSAudioEndpointRegister,
	CSAudioEndpointStart,
	CSAudioEndpointStop,
	CSAudioEndpointOverrideFormat
} CSAudioEndpointRequest;

typedef struct CSAUDIOFORMATOVERRIDE {
	USHORT channels;
	USHORT frequency;
	USHORT bitsPerSample;
	USHORT validBitsPerSample;
	LONG force32BitOutputContainer;
} CsAudioFormatOverride;

typedef struct CSAUDIOARG {
	ULONG argSz;
	CSAudioEndpointType endpointType;
	CSAudioEndpointRequest endpointRequest;
	// Single-member union removed without changing the external callback ABI.
	CsAudioFormatOverride formatOverride;
} CsAudioArg, * PCsAudioArg;

C_ASSERT(sizeof(CsAudioFormatOverride) == 12);
C_ASSERT(sizeof(CsAudioArg) == 24);
C_ASSERT(FIELD_OFFSET(CsAudioArg, formatOverride) == 12);

typedef struct _SSM4567_CONTEXT
{

	WDFDEVICE FxDevice;
	ULONG DiagnosticSlot;

	WDFQUEUE ReportQueue;

	SPB_CONTEXT I2CContext;

	BOOLEAN SetUID;
	INT32 UID;

	BOOLEAN DevicePoweredOn;

	PCALLBACK_OBJECT CSAudioAPICallback;
	PVOID CSAudioAPICallbackObj;

	BOOLEAN CSAudioManaged;
	BOOLEAN CSAudioRequestsOn;
	WDFSPINLOCK CSAudioLock;
	WDFWORKITEM RuntimeWorkItem;
	ULONG CallbackCount;
	ULONG DspRegisterCount;
	ULONG SpeakerStartCount;
	ULONG SpeakerStopCount;
	ULONG OtherCallbackCount;
	ULONG LastEndpoint;
	ULONG LastRequest;
	ULONG LastArgSize;
	ULONG LastCallbackIrql;
	NTSTATUS LastIdleStatus;
	ULONG D0EntryCount;
	ULONG D0ExitCount;
	NTSTATUS LastCodecStatus;

} SSM4567_CONTEXT, *PSSM4567_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(SSM4567_CONTEXT, GetDeviceContext)

//
// Function definitions
//

DRIVER_INITIALIZE DriverEntry;

EVT_WDF_DRIVER_UNLOAD Ssm4567DriverUnload;

EVT_WDF_DRIVER_DEVICE_ADD Ssm4567EvtDeviceAdd;

EVT_WDFDEVICE_WDM_IRP_PREPROCESS Ssm4567EvtWdmPreprocessMnQueryId;

EVT_WDF_IO_QUEUE_IO_INTERNAL_DEVICE_CONTROL Ssm4567EvtInternalDeviceControl;
EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL Ssm4567EvtDiagnosticControl;

//
// Helper macros
//

#define DEBUG_LEVEL_ERROR   1
#define DEBUG_LEVEL_INFO    2
#define DEBUG_LEVEL_VERBOSE 3

#define DBG_INIT  1
#define DBG_PNP   2
#define DBG_IOCTL 4

// Error-only default; no per-register or high-volume playback logging.
#define Ssm4567Print(dbglevel, dbgcategory, ...) do {            \
    if ((dbglevel) == DEBUG_LEVEL_ERROR &&                      \
        Ssm4567DebugLevel >= (dbglevel) &&                       \
        (Ssm4567DebugCatagories & (dbgcategory))) {              \
        DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,      \
            DRIVERNAME __VA_ARGS__);                          \
    }                                                          \
} while (0)

#endif