#define DESCRIPTOR_DEF
#include "rt5682.h"
#include "registers.h"
#include "registers-aad.h"

#define bool int

static ULONG Rt5682DebugLevel = 100;
static ULONG Rt5682DebugCatagories = DBG_INIT || DBG_PNP || DBG_IOCTL;

NTSTATUS
DriverEntry(
	__in PDRIVER_OBJECT  DriverObject,
	__in PUNICODE_STRING RegistryPath
)
{
	NTSTATUS               status = STATUS_SUCCESS;
	WDF_DRIVER_CONFIG      config;
	WDF_OBJECT_ATTRIBUTES  attributes;

	Rt5682Print(DEBUG_LEVEL_INFO, DBG_INIT,
		"Driver Entry\n");

	WDF_DRIVER_CONFIG_INIT(&config, Rt5682EvtDeviceAdd);

	WDF_OBJECT_ATTRIBUTES_INIT(&attributes);

	status = WdfDriverCreate(DriverObject,
		RegistryPath,
		&attributes,
		&config,
		WDF_NO_HANDLE
	);

	if (!NT_SUCCESS(status))
	{
		Rt5682Print(DEBUG_LEVEL_ERROR, DBG_INIT,
			"WdfDriverCreate failed with status 0x%x\n", status);
	}

	return status;
}

// RT5682 is 16-bit register + 16-bit data, Big-Endian
NTSTATUS rt5682_reg_read(
	_In_ PRT5682_CONTEXT pDevice,
	uint16_t reg,
	unsigned int* data
) {
	uint8_t reg_buf[2];
	reg_buf[0] = (reg >> 8) & 0xFF;
	reg_buf[1] = reg & 0xFF;
	uint8_t raw_data[2] = { 0, 0 };
	NTSTATUS status = SpbXferDataSynchronously(&pDevice->I2CContext, reg_buf, sizeof(reg_buf), raw_data, sizeof(raw_data));
	*data = (raw_data[0] << 8) | raw_data[1];
	return status;
}

NTSTATUS rt5682_reg_write(
	_In_ PRT5682_CONTEXT pDevice,
	uint16_t reg,
	unsigned int data
) {
	uint8_t buf[4];
	buf[0] = (reg >> 8) & 0xFF;
	buf[1] = reg & 0xFF;
	buf[2] = (data >> 8) & 0xFF;
	buf[3] = data & 0xFF;
	return SpbWriteDataSynchronously(&pDevice->I2CContext, buf, sizeof(buf));
}

NTSTATUS rt5682_reg_update(
	_In_ PRT5682_CONTEXT pDevice,
	uint16_t reg,
	unsigned int mask,
	unsigned int val
) {
	unsigned int tmp = 0, orig = 0;

	NTSTATUS status = rt5682_reg_read(pDevice, reg, &orig);
	if (!NT_SUCCESS(status)) {
		return status;
	}

	tmp = orig & ~mask;
	tmp |= val & mask;

	if (tmp != orig) {
		status = rt5682_reg_write(pDevice, reg, tmp);
	}
	return status;
}

static Platform GetPlatform() {
	int cpuinfo[4];
	__cpuidex(cpuinfo, 0, 0);

	int temp = cpuinfo[2];
	cpuinfo[2] = cpuinfo[3];
	cpuinfo[3] = temp;

	char vendorName[13];
	RtlZeroMemory(vendorName, 13);
	memcpy(vendorName, &cpuinfo[1], 12);

	__cpuidex(cpuinfo, 1, 0);

	UINT16 family = (cpuinfo[0] >> 8) & 0xF;
	UINT8 model = (cpuinfo[0] >> 4) & 0xF;
	UINT8 stepping = cpuinfo[0] & 0xF;
	if (family == 0xF || family == 0x6) {
		model += (((cpuinfo[0] >> 16) & 0xF) << 4);
	}
	if (family == 0xF) {
		family += (cpuinfo[0] >> 20) & 0xFF;
	}

	if (strcmp(vendorName, "AuthenticAMD") == 0) {
		if (family == 21) {
			return PlatformStoney;
		}
		else {
			return PlatformRyzen;
		}
	}
	else if (strcmp(vendorName, "GenuineIntel") == 0) {
		return PlatformIntel;
	}
	return PlatformNone;
}

NTSTATUS
OnPrepareHardware(
	_In_  WDFDEVICE     FxDevice,
	_In_  WDFCMRESLIST  FxResourcesRaw,
	_In_  WDFCMRESLIST  FxResourcesTranslated
)
{
	PRT5682_CONTEXT pDevice = GetDeviceContext(FxDevice);
	BOOLEAN fSpbResourceFound = FALSE;
	NTSTATUS status = STATUS_INSUFFICIENT_RESOURCES;

	UNREFERENCED_PARAMETER(FxResourcesRaw);

	ULONG resourceCount = WdfCmResourceListGetCount(FxResourcesTranslated);

	for (ULONG i = 0; i < resourceCount; i++)
	{
		PCM_PARTIAL_RESOURCE_DESCRIPTOR pDescriptor;
		UCHAR Class;
		UCHAR Type;

		pDescriptor = WdfCmResourceListGetDescriptor(
			FxResourcesTranslated, i);

		switch (pDescriptor->Type)
		{
		case CmResourceTypeConnection:
			Class = pDescriptor->u.Connection.Class;
			Type = pDescriptor->u.Connection.Type;
			if (Class == CM_RESOURCE_CONNECTION_CLASS_SERIAL &&
				Type == CM_RESOURCE_CONNECTION_TYPE_SERIAL_I2C)
			{
				if (fSpbResourceFound == FALSE)
				{
					status = STATUS_SUCCESS;
					pDevice->I2CContext.I2cResHubId.LowPart = pDescriptor->u.Connection.IdLowPart;
					pDevice->I2CContext.I2cResHubId.HighPart = pDescriptor->u.Connection.IdHighPart;
					fSpbResourceFound = TRUE;
				}
			}
			break;
		default:
			break;
		}
	}

	if (fSpbResourceFound == FALSE)
	{
		status = STATUS_NOT_FOUND;
	}

	status = SpbTargetInitialize(FxDevice, &pDevice->I2CContext);

	if (!NT_SUCCESS(status))
	{
		return status;
	}

	return status;
}

NTSTATUS
OnReleaseHardware(
	_In_  WDFDEVICE     FxDevice,
	_In_  WDFCMRESLIST  FxResourcesTranslated
)
{
	PRT5682_CONTEXT pDevice = GetDeviceContext(FxDevice);
	NTSTATUS status = STATUS_SUCCESS;

	UNREFERENCED_PARAMETER(FxResourcesTranslated);

	SpbTargetDeinitialize(FxDevice, &pDevice->I2CContext);

	return status;
}

VOID
RT5682BootWorkItem(
	IN WDFWORKITEM  WorkItem
)
{
	WDFDEVICE Device = (WDFDEVICE)WdfWorkItemGetParentObject(WorkItem);
	PRT5682_CONTEXT pDevice = GetDeviceContext(Device);

	Platform platform = GetPlatform();
	UNREFERENCED_PARAMETER(platform);

	// Soft reset - RT5682 RESET reg 0x00
	rt5682_reg_write(pDevice, RT5682_RESET, 0x0000);
	{
		LARGE_INTEGER Interval;
		Interval.QuadPart = -10 * 1000 * 10;
		KeDelayExecutionThread(KernelMode, FALSE, &Interval);
	}

	// Check Vendor ID - should be 0x10EC
	unsigned int vendor = 0;
	rt5682_reg_read(pDevice, RT5682_VENDOR_ID_1, &vendor);
	DbgPrint("RT5682 Vendor ID: 0x%x\n", vendor);

	// Power up analog - from Linux rt5682.c init
	rt5682_reg_write(pDevice, RT5682_PWR_ANLG_1, 0xF800);
	rt5682_reg_write(pDevice, RT5682_PWR_ANLG_2, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PWR_ANLG_3, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PWR_DIG_1, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PWR_DIG_2, 0x0000);

	// I2C + Clock - 24MHz MCLK, I2S1
	rt5682_reg_write(pDevice, RT5682_I2C_CTRL, 0x0000);
	rt5682_reg_write(pDevice, RT5682_ADDA_CLK_1, 0x0000);
	rt5682_reg_write(pDevice, RT5682_ADDA_CLK_2, 0x0000);

	// PLL1 for 48kHz - BCLK 3.072MHz
	rt5682_reg_write(pDevice, RT5682_PLL1_1, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PLL1_2, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PLL1_3, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PLL1_4, 0x0000);

	// I2S1: I2S format, 16-bit, 64 BCLK per WCLK, Slave
	rt5682_reg_write(pDevice, RT5682_I2S1_SDP, 0x0000);
	rt5682_reg_write(pDevice, RT5682_I2S1_SDP, 0x0002);

	// DAC / ADC
	rt5682_reg_write(pDevice, RT5682_DAC_CTRL, 0x0000);
	rt5682_reg_write(pDevice, RT5682_ADC_CTRL, 0x0000);
	rt5682_reg_write(pDevice, RT5682_DAC1_DIG_VOL, 0x0000);
	rt5682_reg_write(pDevice, RT5682_ADC1_DIG_VOL, 0x0000);
	rt5682_reg_write(pDevice, RT5682_DAC1_MIXER, 0x0001);
	rt5682_reg_write(pDevice, RT5682_ADC1_MIXER, 0x0001);

	// HP Mixer + Volume
	rt5682_reg_write(pDevice, RT5682_HP_MIXER, 0x0001);
	rt5682_reg_write(pDevice, RT5682_HP_VOL, 0x0000);
	rt5682_reg_write(pDevice, RT5682_HP_CTRL_1, 0x0000);
	rt5682_reg_write(pDevice, RT5682_HP_CTRL_2, 0x0000);

	// Power DAC / Mixer / HP
	rt5682_reg_write(pDevice, RT5682_PWR_DAC_1, 0xC000);
	rt5682_reg_write(pDevice, RT5682_PWR_DAC_2, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PWR_MIXER, 0x0001);
	rt5682_reg_write(pDevice, RT5682_PWR_VOL, 0x0001);

	// DMIC + ADC enable for mic
	rt5682_reg_write(pDevice, RT5682_DMIC_CTRL1, 0x0001);
	rt5682_reg_write(pDevice, RT5682_STO1_ADC_DIG_VOL, 0x0000);
	rt5682_reg_write(pDevice, RT5682_STO1_ADC_BOOST, 0x0000);
	rt5682_reg_write(pDevice, RT5682_STO1_ADC_MIXER, 0x0001);

	// Jack Detect - RT5682 JD
	rt5682_reg_write(pDevice, RT5682_JD_CTRL_1, 0x0001);
	rt5682_reg_write(pDevice, RT5682_JD_CTRL_2, 0x0000);
	rt5682_reg_write(pDevice, RT5682_IRQ_CTRL_1, 0x0001);
	rt5682_reg_write(pDevice, RT5682_IRQ_CTRL_2, 0x0000);

	// Power analog on
	rt5682_reg_write(pDevice, RT5682_PWR_ANLG_1, 0xFF80);

	pDevice->DevicePoweredOn = TRUE;

	Rt5682CompleteIdleIrp(pDevice);

end:
	WdfObjectDelete(WorkItem);
}

NTSTATUS
OnD0Entry(
	_In_  WDFDEVICE               FxDevice,
	_In_  WDF_POWER_DEVICE_STATE  FxPreviousState
)
{
	UNREFERENCED_PARAMETER(FxPreviousState);

	PRT5682_CONTEXT pDevice = GetDeviceContext(FxDevice);
	NTSTATUS status = STATUS_SUCCESS;

	pDevice->JackType = 0;

	WDF_OBJECT_ATTRIBUTES attributes;
	WDF_WORKITEM_CONFIG workitemConfig;
	WDFWORKITEM hWorkItem;

	WDF_OBJECT_ATTRIBUTES_INIT(&attributes);
	WDF_OBJECT_ATTRIBUTES_SET_CONTEXT_TYPE(&attributes, RT5682_CONTEXT);
	attributes.ParentObject = pDevice->FxDevice;
	WDF_WORKITEM_CONFIG_INIT(&workitemConfig, RT5682BootWorkItem);

	WdfWorkItemCreate(&workitemConfig,
		&attributes,
		&hWorkItem);

	WdfWorkItemEnqueue(hWorkItem);

	return status;
}

NTSTATUS
OnD0Exit(
	_In_  WDFDEVICE               FxDevice,
	_In_  WDF_POWER_DEVICE_STATE  FxPreviousState
)
{
	UNREFERENCED_PARAMETER(FxPreviousState);

	PRT5682_CONTEXT pDevice = GetDeviceContext(FxDevice);

	// Power down
	rt5682_reg_write(pDevice, RT5682_PWR_ANLG_1, 0x0000);
	rt5682_reg_write(pDevice, RT5682_PWR_DAC_1, 0x0000);

	pDevice->DevicePoweredOn = FALSE;

	return STATUS_SUCCESS;
}

BOOLEAN OnInterruptIsr(
	WDFINTERRUPT Interrupt,
	ULONG MessageID) {
	UNREFERENCED_PARAMETER(MessageID);

	WDFDEVICE Device = WdfInterruptGetDevice(Interrupt);
	PRT5682_CONTEXT pDevice = GetDeviceContext(Device);

	if (!pDevice->DevicePoweredOn)
		return true;

	unsigned int irq1 = 0, irq2 = 0;
	rt5682_reg_read(pDevice, RT5682_IRQ_CTRL_1, &irq1);
	rt5682_reg_read(pDevice, RT5682_IRQ_CTRL_2, &irq2);

	// Clear IRQ
	rt5682_reg_write(pDevice, RT5682_IRQ_CTRL_1, irq1);
	rt5682_reg_write(pDevice, RT5682_IRQ_CTRL_2, irq2);

	// Jack status from JD_CTRL
	unsigned int jd = 0;
	rt5682_reg_read(pDevice, RT5682_JD_CTRL_1, &jd);

	// Bit 0 = jack plugged (simplified, real JD uses SAR)
	if (jd & 0x0001) {
		pDevice->JackType = SND_JACK_HEADSET;
		CsAudioSpecialKeyReport report;
		report.ReportID = REPORTID_SPECKEYS;
		report.ControlCode = CONTROL_CODE_JACK_TYPE;
		report.ControlValue = pDevice->JackType;
		size_t bytesWritten;
		Rt5682ProcessVendorReport(pDevice, &report, sizeof(report), &bytesWritten);
	} else {
		pDevice->JackType = 0;
		CsAudioSpecialKeyReport report;
		report.ReportID = REPORTID_SPECKEYS;
		report.ControlCode = CONTROL_CODE_JACK_TYPE;
		report.ControlValue = pDevice->JackType;
		size_t bytesWritten;
		Rt5682ProcessVendorReport(pDevice, &report, sizeof(report), &bytesWritten);
	}

	return true;
}

NTSTATUS
Rt5682EvtDeviceAdd(
	IN WDFDRIVER       Driver,
	IN PWDFDEVICE_INIT DeviceInit
)
{
	NTSTATUS                      status = STATUS_SUCCESS;
	WDF_IO_QUEUE_CONFIG           queueConfig;
	WDF_OBJECT_ATTRIBUTES         attributes;
	WDFDEVICE                     device;
	WDF_INTERRUPT_CONFIG interruptConfig;
	WDFQUEUE                      queue;
	PRT5682_CONTEXT               devContext;

	UNREFERENCED_PARAMETER(Driver);

	PAGED_CODE();

	Rt5682Print(DEBUG_LEVEL_INFO, DBG_PNP,
		"Rt5682EvtDeviceAdd called\n");

	WdfFdoInitSetFilter(DeviceInit);

	{
		WDF_PNPPOWER_EVENT_CALLBACKS pnpCallbacks;
		WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&pnpCallbacks);

		pnpCallbacks.EvtDevicePrepareHardware = OnPrepareHardware;
		pnpCallbacks.EvtDeviceReleaseHardware = OnReleaseHardware;
		pnpCallbacks.EvtDeviceD0Entry = OnD0Entry;
		pnpCallbacks.EvtDeviceD0Exit = OnD0Exit;

		WdfDeviceInitSetPnpPowerEventCallbacks(DeviceInit, &pnpCallbacks);
	}

	WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&attributes, RT5682_CONTEXT);

	status = WdfDeviceCreate(&DeviceInit, &attributes, &device);

	if (!NT_SUCCESS(status))
	{
		Rt5682Print(DEBUG_LEVEL_ERROR, DBG_PNP,
			"WdfDeviceCreate failed with status code 0x%x\n", status);
		return status;
	}

	{
		WDF_DEVICE_STATE deviceState;
		WDF_DEVICE_STATE_INIT(&deviceState);
		deviceState.NotDisableable = WdfFalse;
		WdfDeviceSetDeviceState(device, &deviceState);
	}

	WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&queueConfig, WdfIoQueueDispatchParallel);
	queueConfig.EvtIoInternalDeviceControl = Rt5682EvtInternalDeviceControl;
	status = WdfIoQueueCreate(device, &queueConfig, WDF_NO_OBJECT_ATTRIBUTES, &queue);
	if (!NT_SUCCESS(status)) return status;

	devContext = GetDeviceContext(device);
	devContext->FxDevice = device;

	WDF_IO_QUEUE_CONFIG_INIT(&queueConfig, WdfIoQueueDispatchManual);
	queueConfig.PowerManaged = WdfFalse;
	status = WdfIoQueueCreate(device, &queueConfig, WDF_NO_OBJECT_ATTRIBUTES, &devContext->ReportQueue);
	if (!NT_SUCCESS(status)) return status;

	WDF_IO_QUEUE_CONFIG_INIT(&queueConfig, WdfIoQueueDispatchManual);
	queueConfig.PowerManaged = WdfFalse;
	status = WdfIoQueueCreate(device, &queueConfig, WDF_NO_OBJECT_ATTRIBUTES, &devContext->IdleQueue);
	if (!NT_SUCCESS(status)) return status;

	WDF_INTERRUPT_CONFIG_INIT(&interruptConfig, OnInterruptIsr, NULL);
	interruptConfig.PassiveHandling = TRUE;
	status = WdfInterruptCreate(device, &interruptConfig, WDF_NO_OBJECT_ATTRIBUTES, &devContext->Interrupt);
	if (!NT_SUCCESS(status)) return status;

	return status;
}

void
Rt5682IdleIrpWorkItem
(
	IN WDFWORKITEM IdleWorkItem
)
{
	NTSTATUS status;
	PIDLE_WORKITEM_CONTEXT idleWorkItemContext;
	PRT5682_CONTEXT deviceContext;
	PHID_SUBMIT_IDLE_NOTIFICATION_CALLBACK_INFO idleCallbackInfo;

	idleWorkItemContext = GetIdleWorkItemContext(IdleWorkItem);
	NT_ASSERT(idleWorkItemContext != NULL);
	deviceContext = GetDeviceContext(idleWorkItemContext->FxDevice);
	NT_ASSERT(deviceContext != NULL);

	PIRP irp = WdfRequestWdmGetIrp(idleWorkItemContext->FxRequest);
	PIO_STACK_LOCATION stackLocation = IoGetCurrentIrpStackLocation(irp);
	idleCallbackInfo = (PHID_SUBMIT_IDLE_NOTIFICATION_CALLBACK_INFO)(stackLocation->Parameters.DeviceIoControl.Type3InputBuffer);
	idleCallbackInfo->IdleCallback(idleCallbackInfo->IdleContext);
	status = WdfRequestForwardToIoQueue(idleWorkItemContext->FxRequest, deviceContext->IdleQueue);
	if (!NT_SUCCESS(status)) {
		NT_ASSERTMSG("WdfRequestForwardToIoQueue to IdleQueue failed!", FALSE);
		WdfRequestComplete(idleWorkItemContext->FxRequest, status);
	}
	WdfObjectDelete(IdleWorkItem);
	return;
}

NTSTATUS
Rt5682ProcessIdleRequest(
	IN PRT5682_CONTEXT pDevice,
	IN WDFREQUEST Request,
	OUT BOOLEAN* Complete
)
{
	PHID_SUBMIT_IDLE_NOTIFICATION_CALLBACK_INFO idleCallbackInfo;
	PIRP irp;
	PIO_STACK_LOCATION irpSp;
	NTSTATUS status;
	NT_ASSERT(Complete != NULL);
	*Complete = TRUE;
	irp = WdfRequestWdmGetIrp(Request);
	irpSp = IoGetCurrentIrpStackLocation(irp);
	if (irpSp->Parameters.DeviceIoControl.InputBufferLength < sizeof(HID_SUBMIT_IDLE_NOTIFICATION_CALLBACK_INFO)) {
		status = STATUS_INVALID_BUFFER_SIZE;
		goto exit;
	}
	idleCallbackInfo = (PHID_SUBMIT_IDLE_NOTIFICATION_CALLBACK_INFO)irpSp->Parameters.DeviceIoControl.Type3InputBuffer;
	NT_ASSERT(idleCallbackInfo != NULL);
	if (idleCallbackInfo == NULL || idleCallbackInfo->IdleCallback == NULL) {
		status = STATUS_NO_CALLBACK_ACTIVE;
		goto exit;
	}
	{
		WDF_OBJECT_ATTRIBUTES workItemAttributes;
		WDF_WORKITEM_CONFIG workitemConfig;
		WDFWORKITEM idleWorkItem;
		PIDLE_WORKITEM_CONTEXT idleWorkItemContext;
		WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&workItemAttributes, IDLE_WORKITEM_CONTEXT);
		workItemAttributes.ParentObject = pDevice->FxDevice;
		WDF_WORKITEM_CONFIG_INIT(&workitemConfig, Rt5682IdleIrpWorkItem);
		status = WdfWorkItemCreate(&workitemConfig, &workItemAttributes, &idleWorkItem);
		if (!NT_SUCCESS(status)) goto exit;
		idleWorkItemContext = GetIdleWorkItemContext(idleWorkItem);
		idleWorkItemContext->FxDevice = pDevice->FxDevice;
		idleWorkItemContext->FxRequest = Request;
		WdfWorkItemEnqueue(idleWorkItem);
		*Complete = FALSE;
	}
exit:
	return status;
}

VOID
Rt5682CompleteIdleIrp(
	IN PRT5682_CONTEXT FxDeviceContext
)
{
	NTSTATUS status;
	WDFREQUEST request = NULL;
	status = WdfIoQueueRetrieveNextRequest(FxDeviceContext->IdleQueue, &request);
	if (!NT_SUCCESS(status) || (request == NULL)) {
		Rt5682Print(DEBUG_LEVEL_INFO, DBG_IOCTL, "Error finding idle notification request\n");
	} else {
		WdfRequestComplete(request, status);
	}
	return;
}

VOID
Rt5682EvtInternalDeviceControl(
	IN WDFQUEUE     Queue,
	IN WDFREQUEST   Request,
	IN size_t       OutputBufferLength,
	IN size_t       InputBufferLength,
	IN ULONG        IoControlCode
)
{
	NTSTATUS            status = STATUS_SUCCESS;
	WDFDEVICE           device;
	PRT5682_CONTEXT     devContext;
	BOOLEAN             completeRequest = TRUE;
	UNREFERENCED_PARAMETER(OutputBufferLength);
	UNREFERENCED_PARAMETER(InputBufferLength);
	device = WdfIoQueueGetDevice(Queue);
	devContext = GetDeviceContext(device);
	switch (IoControlCode) {
	case IOCTL_HID_GET_DEVICE_DESCRIPTOR:
		status = Rt5682GetHidDescriptor(device, Request);
		break;
	case IOCTL_HID_GET_DEVICE_ATTRIBUTES:
		status = Rt5682GetDeviceAttributes(Request);
		break;
	case IOCTL_HID_GET_REPORT_DESCRIPTOR:
		status = Rt5682GetReportDescriptor(device, Request);
		break;
	case IOCTL_HID_GET_STRING:
		status = Rt5682GetString(Request);
		break;
	case IOCTL_HID_WRITE_REPORT:
	case IOCTL_HID_SET_OUTPUT_REPORT:
		status = Rt5682WriteReport(devContext, Request);
		break;
	case IOCTL_HID_READ_REPORT:
	case IOCTL_HID_GET_INPUT_REPORT:
		status = Rt5682ReadReport(devContext, Request, &completeRequest);
		break;
	case IOCTL_HID_SET_FEATURE:
		status = Rt5682SetFeature(devContext, Request, &completeRequest);
		break;
	case IOCTL_HID_GET_FEATURE:
		status = Rt5682GetFeature(devContext, Request, &completeRequest);
		break;
	case IOCTL_HID_SEND_IDLE_NOTIFICATION_REQUEST:
		status = Rt5682ProcessIdleRequest(devContext, Request, &completeRequest);
		break;
	case IOCTL_HID_ACTIVATE_DEVICE:
	case IOCTL_HID_DEACTIVATE_DEVICE:
	default:
		status = STATUS_NOT_SUPPORTED;
		break;
	}
	if (completeRequest) WdfRequestComplete(Request, status);
	return;
}

NTSTATUS Rt5682GetHidDescriptor(IN WDFDEVICE Device, IN WDFREQUEST Request) {
	NTSTATUS status = STATUS_SUCCESS; size_t bytesToCopy = 0; WDFMEMORY memory;
	UNREFERENCED_PARAMETER(Device);
	status = WdfRequestRetrieveOutputMemory(Request, &memory);
	if (!NT_SUCCESS(status)) return status;
	bytesToCopy = DefaultHidDescriptor.bLength;
	if (bytesToCopy == 0) return STATUS_INVALID_DEVICE_STATE;
	status = WdfMemoryCopyFromBuffer(memory, 0, (PVOID)&DefaultHidDescriptor, bytesToCopy);
	if (!NT_SUCCESS(status)) return status;
	WdfRequestSetInformation(Request, bytesToCopy);
	return status;
}

NTSTATUS Rt5682GetReportDescriptor(IN WDFDEVICE Device, IN WDFREQUEST Request) {
	NTSTATUS status = STATUS_SUCCESS; ULONG_PTR bytesToCopy; WDFMEMORY memory;
	PRT5682_CONTEXT devContext = GetDeviceContext(Device);
	UNREFERENCED_PARAMETER(Device);
	status = WdfRequestRetrieveOutputMemory(Request, &memory);
	if (!NT_SUCCESS(status)) return status;
	bytesToCopy = DefaultHidDescriptor.DescriptorList[0].wReportLength;
	if (bytesToCopy == 0) return STATUS_INVALID_DEVICE_STATE;
	status = WdfMemoryCopyFromBuffer(memory, 0, (PVOID)DefaultReportDescriptor, bytesToCopy);
	if (!NT_SUCCESS(status)) return status;
	WdfRequestSetInformation(Request, bytesToCopy);
	return status;
}

NTSTATUS Rt5682GetDeviceAttributes(IN WDFREQUEST Request) {
	NTSTATUS status = STATUS_SUCCESS; PHID_DEVICE_ATTRIBUTES deviceAttributes = NULL;
	status = WdfRequestRetrieveOutputBuffer(Request, sizeof(HID_DEVICE_ATTRIBUTES), (PVOID*)&deviceAttributes, NULL);
	if (!NT_SUCCESS(status)) return status;
	deviceAttributes->Size = sizeof(HID_DEVICE_ATTRIBUTES);
	deviceAttributes->VendorID = RT5682_VID;
	deviceAttributes->ProductID = RT5682_PID;
	deviceAttributes->VersionNumber = RT5682_VERSION;
	WdfRequestSetInformation(Request, sizeof(HID_DEVICE_ATTRIBUTES));
	return status;
}

NTSTATUS Rt5682GetString(IN WDFREQUEST Request) {
	NTSTATUS status = STATUS_SUCCESS; PWSTR pwstrID; size_t lenID; WDF_REQUEST_PARAMETERS params; void* pStringBuffer = NULL;
	WDF_REQUEST_PARAMETERS_INIT(&params);
	WdfRequestGetParameters(Request, &params);
	switch ((ULONG_PTR)params.Parameters.DeviceIoControl.Type3InputBuffer & 0xFFFF) {
	case HID_STRING_ID_IMANUFACTURER: pwstrID = L"Rt5682.\0"; break;
	case HID_STRING_ID_IPRODUCT: pwstrID = L"Realtek RT5682 Headset\0"; break;
	case HID_STRING_ID_ISERIALNUMBER: pwstrID = L"123123123\0"; break;
	default: pwstrID = NULL; break;
	}
	lenID = pwstrID ? wcslen(pwstrID) * sizeof(WCHAR) + sizeof(UNICODE_NULL) : 0;
	if (pwstrID == NULL) return STATUS_INVALID_PARAMETER;
	status = WdfRequestRetrieveOutputBuffer(Request, lenID, &pStringBuffer, &lenID);
	if (!NT_SUCCESS(status)) return status;
	RtlCopyMemory(pStringBuffer, pwstrID, lenID);
	WdfRequestSetInformation(Request, lenID);
	return status;
}

NTSTATUS Rt5682WriteReport(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request) {
	NTSTATUS status = STATUS_SUCCESS; WDF_REQUEST_PARAMETERS params; PHID_XFER_PACKET transferPacket = NULL; size_t bytesWritten = 0;
	WDF_REQUEST_PARAMETERS_INIT(&params);
	WdfRequestGetParameters(Request, &params);
	if (params.Parameters.DeviceIoControl.InputBufferLength < sizeof(HID_XFER_PACKET)) { status = STATUS_BUFFER_TOO_SMALL; }
	else {
		transferPacket = (PHID_XFER_PACKET)WdfRequestWdmGetIrp(Request)->UserBuffer;
		if (transferPacket == NULL) { status = STATUS_INVALID_DEVICE_REQUEST; }
		else {
			switch (transferPacket->reportId) {
			case REPORTID_SPECKEYS:
				status = STATUS_SUCCESS;
				CsAudioSpecialKeyReport report;
				report.ReportID = REPORTID_SPECKEYS;
				report.ControlCode = CONTROL_CODE_JACK_TYPE;
				report.ControlValue = DevContext->JackType;
				size_t bytesWritten;
				Rt5682ProcessVendorReport(DevContext, &report, sizeof(report), &bytesWritten);
				break;
			default: status = STATUS_INVALID_PARAMETER; break;
			}
		}
	}
	return status;
}

NTSTATUS Rt5682ProcessVendorReport(IN PRT5682_CONTEXT DevContext, IN PVOID ReportBuffer, IN ULONG ReportBufferLen, OUT size_t* BytesWritten) {
	NTSTATUS status = STATUS_SUCCESS; WDFREQUEST reqRead; PVOID pReadReport = NULL; size_t bytesReturned = 0;
	status = WdfIoQueueRetrieveNextRequest(DevContext->ReportQueue, &reqRead);
	if (NT_SUCCESS(status)) {
		status = WdfRequestRetrieveOutputBuffer(reqRead, ReportBufferLen, &pReadReport, &bytesReturned);
		if (NT_SUCCESS(status)) {
			if (bytesReturned > ReportBufferLen) bytesReturned = ReportBufferLen;
			RtlCopyMemory(pReadReport, ReportBuffer, bytesReturned);
			WdfRequestCompleteWithInformation(reqRead, status, bytesReturned);
			*BytesWritten = bytesReturned;
		}
	}
	return status;
}

NTSTATUS Rt5682ReadReport(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request, OUT BOOLEAN* CompleteRequest) {
	NTSTATUS status = WdfRequestForwardToIoQueue(Request, DevContext->ReportQueue);
	if (!NT_SUCCESS(status)) { }
	else { *CompleteRequest = FALSE; }
	return status;
}

NTSTATUS Rt5682SetFeature(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request, OUT BOOLEAN* CompleteRequest) {
	NTSTATUS status = STATUS_SUCCESS; WDF_REQUEST_PARAMETERS params; PHID_XFER_PACKET transferPacket = NULL;
	WDF_REQUEST_PARAMETERS_INIT(&params);
	WdfRequestGetParameters(Request, &params);
	if (params.Parameters.DeviceIoControl.InputBufferLength < sizeof(HID_XFER_PACKET)) { status = STATUS_BUFFER_TOO_SMALL; }
	else {
		transferPacket = (PHID_XFER_PACKET)WdfRequestWdmGetIrp(Request)->UserBuffer;
		if (transferPacket == NULL) { status = STATUS_INVALID_DEVICE_REQUEST; }
		else { switch (transferPacket->reportId) { default: status = STATUS_INVALID_PARAMETER; break; } }
	}
	return status;
}

NTSTATUS Rt5682GetFeature(IN PRT5682_CONTEXT DevContext, IN WDFREQUEST Request, OUT BOOLEAN* CompleteRequest) {
	NTSTATUS status = STATUS_SUCCESS; WDF_REQUEST_PARAMETERS params; PHID_XFER_PACKET transferPacket = NULL;
	WDF_REQUEST_PARAMETERS_INIT(&params);
	WdfRequestGetParameters(Request, &params);
	if (params.Parameters.DeviceIoControl.OutputBufferLength < sizeof(HID_XFER_PACKET)) { status = STATUS_BUFFER_TOO_SMALL; }
	else {
		transferPacket = (PHID_XFER_PACKET)WdfRequestWdmGetIrp(Request)->UserBuffer;
		if (transferPacket == NULL) { status = STATUS_INVALID_DEVICE_REQUEST; }
		else { switch (transferPacket->reportId) { default: status = STATUS_INVALID_PARAMETER; break; } }
	}
	return status;
}

PCHAR DbgHidInternalIoctlString(IN ULONG IoControlCode) {
	switch (IoControlCode) {
	case IOCTL_HID_GET_DEVICE_DESCRIPTOR: return "IOCTL_HID_GET_DEVICE_DESCRIPTOR";
	case IOCTL_HID_GET_REPORT_DESCRIPTOR: return "IOCTL_HID_GET_REPORT_DESCRIPTOR";
	case IOCTL_HID_READ_REPORT: return "IOCTL_HID_READ_REPORT";
	case IOCTL_HID_GET_DEVICE_ATTRIBUTES: return "IOCTL_HID_GET_DEVICE_ATTRIBUTES";
	case IOCTL_HID_WRITE_REPORT: return "IOCTL_HID_WRITE_REPORT";
	case IOCTL_HID_SET_FEATURE: return "IOCTL_HID_SET_FEATURE";
	case IOCTL_HID_GET_FEATURE: return "IOCTL_HID_GET_FEATURE";
	case IOCTL_HID_GET_STRING: return "IOCTL_HID_GET_STRING";
	case IOCTL_HID_ACTIVATE_DEVICE: return "IOCTL_HID_ACTIVATE_DEVICE";
	case IOCTL_HID_DEACTIVATE_DEVICE: return "IOCTL_HID_DEACTIVATE_DEVICE";
	case IOCTL_HID_SEND_IDLE_NOTIFICATION_REQUEST: return "IOCTL_HID_SEND_IDLE_NOTIFICATION_REQUEST";
	case IOCTL_HID_SET_OUTPUT_REPORT: return "IOCTL_HID_SET_OUTPUT_REPORT";
	case IOCTL_HID_GET_INPUT_REPORT: return "IOCTL_HID_GET_INPUT_REPORT";
	default: return "Unknown IOCTL";
	}
}