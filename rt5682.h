#if !defined(_RT5682_H_)
#define _RT5682_H_

#pragma warning(disable:4200)
#pragma warning(disable:4201)
#pragma warning(disable:4214)
#include <initguid.h>
#include <wdm.h>

#pragma warning(default:4200)
#pragma warning(default:4201)
#pragma warning(default:4214)
#include <wdf.h>

#pragma warning(disable:4201)
#pragma warning(disable:4214)
#include <hidport.h>

#include "hidcommon.h"

#include <stdint.h>

#include "spb.h"

typedef enum platform {
	PlatformNone,
	PlatformIntel,
	PlatformStoney,
	PlatformRyzen
} Platform;

enum snd_jack_types {
	SND_JACK_HEADPHONE = 0x0001,
	SND_JACK_MICROPHONE = 0x0002,
	SND_JACK_HEADSET = SND_JACK_HEADPHONE | SND_JACK_MICROPHONE,
};

// RT5682 - Realtek ALC5682
#define DRIVERNAME                 "rt5682.sys: "

#define RT5682_POOL_TAG            (ULONG) 'B343'

#define RT5682_VID                 0x10EC
#define RT5682_PID                 0x5682
#define RT5682_VERSION             0x0100

#define true 1
#define false 0

typedef UCHAR HID_REPORT_DESCRIPTOR, * PHID_REPORT_DESCRIPTOR;

#ifdef DESCRIPTOR_DEF
HID_REPORT_DESCRIPTOR DefaultReportDescriptor[] = {
	0x05, 0x0C,
	0x09, 0x01,
	0xA1, 0x01,
	0x85, REPORTID_MEDIA,
	0x05, 0x0C,
	0x15, 0x00,
	0x25, 0x01,
	0x75, 0x01,
	0x95, 0x04,
	0x09, 0xCD,
	0x09, 0xCF,
	0x09, 0xE9,
	0x09, 0xEA,
	0x81, 0x02,
	0x95, 0x04,
	0x81, 0x01,
	0xC0,

	0x06, 0x00, 0xff,
	0x09, 0x04,
	0xa1, 0x01,
	0x85, REPORTID_SPECKEYS,
	0x15, 0x00,
	0x26, 0xff, 0x00,
	0x75, 0x08,
	0x95, 0x01,
	0x09, 0x02,
	0x81, 0x02,
	0x09, 0x03,
	0x81, 0x02,
	0x09, 0x02,
	0x91, 0x02,
	0xc0,
};

CONST HID_DESCRIPTOR DefaultHidDescriptor = {
	0x09,
	0x21,
	0x0100,
	0x00,
	0x01,
	{ 0x22,
	sizeof(DefaultReportDescriptor) }
};
#endif

typedef struct _RT5682_CONTEXT
{
	WDFDEVICE FxDevice;
	WDFQUEUE ReportQueue;
	WDFQUEUE IdleQueue;
	SPB_CONTEXT I2CContext;
	BOOLEAN DevicePoweredOn;
	WDFINTERRUPT Interrupt;
	INT JackType;
} RT5682_CONTEXT, *PRT5682_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(RT5682_CONTEXT, GetDeviceContext)

typedef struct _IDLE_WORKITEM_CONTEXT
{
	WDFDEVICE FxDevice;
	WDFREQUEST FxRequest;
} IDLE_WORKITEM_CONTEXT, * PIDLE_WORKITEM_CONTEXT;
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(IDLE_WORKITEM_CONTEXT, GetIdleWorkItemContext)

DRIVER_INITIALIZE DriverEntry;

EVT_WDF_DRIVER_UNLOAD Rt5682DriverUnload;
EVT_WDF_DRIVER_DEVICE_ADD Rt5682EvtDeviceAdd;
EVT_WDFDEVICE_WDM_IRP_PREPROCESS Rt5682EvtWdmPreprocessMnQueryId;
EVT_WDF_IO_QUEUE_IO_INTERNAL_DEVICE_CONTROL Rt5682EvtInternalDeviceControl;

NTSTATUS Rt5682GetHidDescriptor(IN WDFDEVICE Device, IN WDFREQUEST Request);
NTSTATUS Rt5682GetReportDescriptor(IN WDFDEVICE Device, IN WDFREQUEST Request);
NTSTATUS Rt5682GetDeviceAttributes(IN WDFREQUEST Request);
NTSTATUS Rt5682GetString(IN WDFREQUEST Request);
NTSTATUS Rt5682WriteReport(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request);
NTSTATUS Rt5682ProcessVendorReport(IN PRT5682_CONTEXT DevContext, IN PVOID ReportBuffer, IN ULONG ReportBufferLen, OUT size_t* BytesWritten);
NTSTATUS Rt5682ReadReport(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request, OUT BOOLEAN* CompleteRequest);
NTSTATUS Rt5682SetFeature(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request, OUT BOOLEAN* CompleteRequest);
NTSTATUS Rt5682GetFeature(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request, OUT BOOLEAN* CompleteRequest);

PCHAR DbgHidInternalIoctlString(IN ULONG IoControlCode);
VOID Rt5682CompleteIdleIrp(IN PRT5682_CONTEXT FxDeviceContext);

#define DEBUG_LEVEL_ERROR   1
#define DEBUG_LEVEL_INFO    2
#define DEBUG_LEVEL_VERBOSE 3

#define DBG_INIT  1
#define DBG_PNP   2
#define DBG_IOCTL 4

#if 0
#define Rt5682Print(dbglevel, dbgcatagory, fmt, ...) {          \
    if (Rt5682DebugLevel >= dbglevel &&                         \
        (Rt5682DebugCatagories && dbgcatagory))                 \
	    {                                                           \
        DbgPrint(DRIVERNAME);                                   \
        DbgPrint(fmt, __VA_ARGS__);                             \
	    }                                                           \
}
#else
#define Rt5682Print(dbglevel, fmt, ...) {                       \
}
#endif

#endif