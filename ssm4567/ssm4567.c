// Local 1.0.2.2: add bounded ACPI UID diagnostics; keep 1.0.2.1 validation.
// This build diagnoses Code 10; it does not claim to fix the observed failure.
#include "ssm4567.h"
#include "registers.h"
#include "diagnostics.h"

#define bool int
DEFINE_GUID(GUID_CHELL_SSM_DIAGNOSTIC,0x6f61d18a,0x738f,0x4d60,0xa5,0x9e,0x9a,0x61,0x61,0x57,0x48,0x01);
#define IOCTL_CHELL_READ_STATE CTL_CODE(FILE_DEVICE_UNKNOWN,0x801,METHOD_BUFFERED,FILE_READ_ACCESS)

static ULONG Ssm4567DebugLevel = 100;
static ULONG Ssm4567DebugCatagories = DBG_INIT | DBG_PNP | DBG_IOCTL;

NTSTATUS
DriverEntry(
	__in PDRIVER_OBJECT  DriverObject,
	__in PUNICODE_STRING RegistryPath
)
{
	NTSTATUS               status = STATUS_SUCCESS;
	WDF_DRIVER_CONFIG      config;
	WDF_OBJECT_ATTRIBUTES  attributes;

	Ssm4567Print(DEBUG_LEVEL_INFO, DBG_INIT,
		"Driver Entry\n");

	SaveEarlyDiagnostic(0,1,STATUS_PENDING);
	WDF_DRIVER_CONFIG_INIT(&config, Ssm4567EvtDeviceAdd);

	WDF_OBJECT_ATTRIBUTES_INIT(&attributes);

	//
	// Create a framework driver object to represent our driver.
	//

	status = WdfDriverCreate(DriverObject,
		RegistryPath,
		&attributes,
		&config,
		WDF_NO_HANDLE
	);

	SaveEarlyDiagnostic(0,2,status);
	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_INIT,
			"WdfDriverCreate failed with status 0x%x\n", status);
	}

	return status;
}

NTSTATUS ssm4567_reg_read(
	_In_ PSSM4567_CONTEXT pDevice,
	uint8_t reg,
	uint8_t* data
) {
	uint8_t raw_data = 0;
	NTSTATUS status = SpbXferDataSynchronously(&pDevice->I2CContext, &reg, sizeof(uint8_t), &raw_data, sizeof(uint8_t));
	*data = raw_data;
	return status;
}

NTSTATUS ssm4567_reg_write(
	_In_ PSSM4567_CONTEXT pDevice,
	uint8_t reg,
	uint8_t data
) {
	uint8_t buf[2];
	buf[0] = reg;
	buf[1] = data;
	return SpbWriteDataSynchronously(&pDevice->I2CContext, buf, sizeof(buf));
}

NTSTATUS ssm4567_reg_update(
	_In_ PSSM4567_CONTEXT pDevice,
	uint8_t reg,
	uint8_t mask,
	uint8_t val
) {
	uint8_t tmp = 0, orig = 0;

	NTSTATUS status = ssm4567_reg_read(pDevice, reg, &orig);
	if (!NT_SUCCESS(status)) {
		return status;
	}

	tmp = orig & ~mask;
	tmp |= val & mask;

	if (tmp != orig) {
		status = ssm4567_reg_write(pDevice, reg, tmp);
	}
	return status;
}

NTSTATUS ssm4567_set_power(
	_In_ PSSM4567_CONTEXT pDevice,
	_In_ BOOLEAN enable
) {
	NTSTATUS status;
	if (enable) {
		status = ssm4567_reg_write(pDevice, SSM4567_REG_SOFT_RESET, 0x00);
		if (!NT_SUCCESS(status)) {
			return status;
		}
	}

	status = ssm4567_reg_update(pDevice, SSM4567_REG_POWER_CTRL,
		SSM4567_POWER_SPWDN, enable ? 0 : SSM4567_POWER_SPWDN);
	return status;
}

// Pure parser shared with the mock tests. Preserve the previous strict policy.
NTSTATUS
ParseDeviceUID(
	PACPI_EVAL_OUTPUT_BUFFER Output,
	size_t Capacity,
	ULONG_PTR BytesReturned,
	PINT32 Uid,
	PSSM4567_UID_DIAGNOSTIC Diagnostic
)
{
	size_t validBytes = (size_t)min(BytesReturned, Capacity);
	size_t argumentOffset = FIELD_OFFSET(ACPI_EVAL_OUTPUT_BUFFER, Argument);
	size_t integerEnd = argumentOffset + ACPI_METHOD_ARGUMENT_LENGTH(sizeof(ULONG));
	PACPI_METHOD_ARGUMENT argument;
	ULONGLONG integerValue=0;
	size_t dataEnd;

	Diagnostic->RawLength = (ULONG)min(validBytes, sizeof(Diagnostic->Raw));
	if (Diagnostic->RawLength != 0) {
		RtlCopyMemory(Diagnostic->Raw, Output, Diagnostic->RawLength);
	}
	if (validBytes >= argumentOffset) {
		Diagnostic->ValidFields |= 1;
		Diagnostic->Signature = Output->Signature;
		Diagnostic->OutputLength = Output->Length;
		Diagnostic->Count = Output->Count;
	}
	if (validBytes >= argumentOffset + FIELD_OFFSET(ACPI_METHOD_ARGUMENT, Data)) {
		Diagnostic->ValidFields |= 2;
		Diagnostic->ArgumentType = Output->Argument[0].Type;
		Diagnostic->DataLength = Output->Argument[0].DataLength;
	}
	if (validBytes >= integerEnd) {
		Diagnostic->ValidFields |= 4;
		Diagnostic->IntegerValue = Output->Argument[0].Argument;
	}

	if (BytesReturned < argumentOffset) {
		Diagnostic->Stage = 30;
		return STATUS_ACPI_INVALID_DATA;
	}
	if (BytesReturned > Capacity) {
		Diagnostic->Stage = 31;
		return STATUS_ACPI_INVALID_DATA;
	}
	if (Output->Signature != ACPI_EVAL_OUTPUT_BUFFER_SIGNATURE) {
		Diagnostic->Stage = 32;
		return STATUS_ACPI_INVALID_DATA;
	}
	if (Output->Length > BytesReturned) {
		Diagnostic->Stage = 33;
		return STATUS_ACPI_INVALID_DATA;
	}
	if (Output->Length < integerEnd) {
		Diagnostic->Stage = 34;
		return STATUS_ACPI_INVALID_DATA;
	}
	if (Output->Count != 1) {
		Diagnostic->Stage = 35;
		return STATUS_ACPI_INVALID_DATA;
	}
	argument = &Output->Argument[0];
	if (argument->Type != ACPI_METHOD_ARGUMENT_INTEGER) {
		Diagnostic->Stage = 36;
		return STATUS_ACPI_INVALID_DATA;
	}
	if (argument->DataLength != sizeof(ULONG) && argument->DataLength != sizeof(ULONGLONG)) {
		Diagnostic->Stage = 37;
		return STATUS_ACPI_INVALID_DATA;
	}
	dataEnd=argumentOffset+FIELD_OFFSET(ACPI_METHOD_ARGUMENT,Data)+argument->DataLength;
	if(dataEnd>BytesReturned || dataEnd>Capacity || dataEnd>Output->Length){
		Diagnostic->Stage=39;
		return STATUS_ACPI_INVALID_DATA;
	}
	// Real Chell evidence: integer DataLength=8, full 24-byte response.
	// Copy bounded bytes to avoid alignment assumptions and check all 64 bits.
	RtlCopyMemory(&integerValue,argument->Data,argument->DataLength);
	if (integerValue > 1) {
		Diagnostic->Stage = 38;
		return STATUS_ACPI_INVALID_DATA;
	}
	*Uid = (INT32)integerValue;
	Diagnostic->AcceptedUid = (ULONG)*Uid;
	Diagnostic->Stage = 100;
	return STATUS_SUCCESS;
}

NTSTATUS
GetDeviceUID(
	_In_ WDFDEVICE FxDevice,
	_In_ PINT32 PUID
)
{
	NTSTATUS status;
	ULONG_PTR bytesReturned = 0;
	WDF_REQUEST_SEND_OPTIONS options;
	ACPI_EVAL_INPUT_BUFFER_EX inputBuffer;
	WDFMEMORY outputMemory = WDF_NO_HANDLE;
	PACPI_EVAL_OUTPUT_BUFFER outputBuffer = NULL;
	size_t outputBufferSize = FIELD_OFFSET(ACPI_EVAL_OUTPUT_BUFFER, Argument) + 32;
	WDF_OBJECT_ATTRIBUTES attributes;
	WDF_MEMORY_DESCRIPTOR inputMemDesc;
	WDF_MEMORY_DESCRIPTOR outputMemDesc;
	SSM4567_UID_DIAGNOSTIC diagnostic;
	LARGE_INTEGER now;

	RtlZeroMemory(&diagnostic, sizeof(diagnostic));
	diagnostic.Schema = 1;
	diagnostic.Build = SSM4567_DIAG_BUILD;
	diagnostic.BufferCapacity = (ULONG)outputBufferSize;
	diagnostic.AcceptedUid = MAXULONG;
	diagnostic.IoctlStatus = (ULONG)STATUS_UNSUCCESSFUL;
	diagnostic.Stage = 10;
	diagnostic.Irql = (ULONG)KeGetCurrentIrql();
	KeQuerySystemTime(&now);
	diagnostic.SystemTimeLow = now.LowPart;
	diagnostic.SystemTimeHigh = (ULONG)now.HighPart;
	if (PUID == NULL) {
		diagnostic.Stage = 11;
		status = STATUS_INVALID_PARAMETER;
		goto Exit;
	}
	*PUID = -1;
	RtlZeroMemory(&inputBuffer, sizeof(inputBuffer));
	inputBuffer.Signature = ACPI_EVAL_INPUT_BUFFER_SIGNATURE_EX;
	status = RtlStringCchPrintfA(inputBuffer.MethodName,
		sizeof(inputBuffer.MethodName), "_UID");
	if (!NT_SUCCESS(status)) {
		diagnostic.Stage = 12;
		goto Exit;
	}
	WDF_OBJECT_ATTRIBUTES_INIT(&attributes);
	attributes.ParentObject = FxDevice;
	status = WdfMemoryCreate(&attributes, NonPagedPoolNx, SSM4567_POOL_TAG,
		outputBufferSize, &outputMemory, (PVOID*)&outputBuffer);
	if (!NT_SUCCESS(status)) {
		diagnostic.Stage = 13;
		goto Exit;
	}
	RtlZeroMemory(outputBuffer, outputBufferSize);
	WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(&inputMemDesc, &inputBuffer, (ULONG)sizeof(inputBuffer));
	WDF_MEMORY_DESCRIPTOR_INIT_HANDLE(&outputMemDesc, outputMemory, NULL);
	WDF_REQUEST_SEND_OPTIONS_INIT(&options, WDF_REQUEST_SEND_OPTION_TIMEOUT);
	WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(&options, WDF_REL_TIMEOUT_IN_SEC(5));

	diagnostic.Stage = 14;
	diagnostic.FinalStatus = (ULONG)STATUS_PENDING;
	SaveUidDiagnostic(FxDevice, &diagnostic);
	status = WdfIoTargetSendInternalIoctlSynchronously(
		WdfDeviceGetIoTarget(FxDevice), NULL, IOCTL_ACPI_EVAL_METHOD_EX,
		&inputMemDesc, &outputMemDesc, &options, &bytesReturned);
	diagnostic.IoctlStatus = (ULONG)status;
	diagnostic.BytesReturnedLow = (ULONG)bytesReturned;
	diagnostic.BytesReturnedHigh = (ULONG)(((ULONGLONG)bytesReturned) >> 32);
	if (!NT_SUCCESS(status)) {
		// Do not decode/copy a failed IOCTL's possibly undefined output.
		diagnostic.Stage = 20;
		goto Exit;
	}
	status = ParseDeviceUID(outputBuffer, outputBufferSize, bytesReturned, PUID, &diagnostic);
Exit:
	diagnostic.FinalStatus = (ULONG)status;
	SaveUidDiagnostic(FxDevice, &diagnostic);
	if (!NT_SUCCESS(status)) {
		Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_PNP,
			"UID stage %lu status 0x%x ioctl 0x%x bytes %lu:%lu\n",
			diagnostic.Stage, status, diagnostic.IoctlStatus,
			diagnostic.BytesReturnedHigh, diagnostic.BytesReturnedLow);
	}
	if (outputMemory != WDF_NO_HANDLE) {
		WdfObjectDelete(outputMemory);
	}
	return status;
}
int CsAudioArg2 = 1;

NTSTATUS
StartCodec(
	PSSM4567_CONTEXT pDevice
) {
	NTSTATUS status = STATUS_SUCCESS;
	if (!pDevice->SetUID || (pDevice->UID != 0 && pDevice->UID != 1)) {
		return STATUS_INVALID_DEVICE_STATE;
	}

	//Power on Amp
	status = ssm4567_set_power(pDevice, TRUE);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Set Format
	uint8_t fmt = SSM4567_SAI_CTRL_1_BCLK | SSM4567_SAI_CTRL_1_TDM;

	status = ssm4567_reg_update(pDevice, SSM4567_REG_SAI_CTRL_1,
		SSM4567_SAI_CTRL_1_BCLK |
		SSM4567_SAI_CTRL_1_FSYNC |
		SSM4567_SAI_CTRL_1_LJ |
		SSM4567_SAI_CTRL_1_TDM |
		SSM4567_SAI_CTRL_1_PDM,
		fmt);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	unsigned int rate = 48000; //48Khz 24 bit for SST
	uint8_t format = SSM4567_DAC_FS_32000_48000;
	if (rate >= 8000 && rate <= 12000)
		format = SSM4567_DAC_FS_8000_12000;
	else if (rate >= 16000 && rate <= 24000)
		format = SSM4567_DAC_FS_16000_24000;
	else if (rate >= 32000 && rate <= 48000)
		format = SSM4567_DAC_FS_32000_48000;
	else if (rate >= 64000 && rate <= 96000)
		format = SSM4567_DAC_FS_64000_96000;
	else if (rate >= 128000 && rate <= 192000)
		format = SSM4567_DAC_FS_128000_192000;
	status = ssm4567_reg_update(pDevice, SSM4567_REG_DAC_CTRL,
		SSM4567_DAC_FS_MASK,
		format);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Set TDM Slot
	uint8_t slot = (uint8_t)pDevice->UID;
	status = ssm4567_reg_update(pDevice, SSM4567_REG_SAI_CTRL_2, SSM4567_SAI_CTRL_2_AUTO_SLOT | SSM4567_SAI_CTRL_2_TDM_SLOT_MASK, SSM4567_SAI_CTRL_2_TDM_SLOT(slot));
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Set width to 48
	status = ssm4567_reg_update(pDevice, SSM4567_REG_SAI_CTRL_1, SSM4567_SAI_CTRL_1_TDM_BLCKS_MASK, SSM4567_SAI_CTRL_1_TDM_BLCKS_48);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Ensure unmuted
	status = ssm4567_reg_update(pDevice, SSM4567_REG_DAC_CTRL, SSM4567_DAC_MUTE, 0);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Enable high pass filter & low power mode
	status = ssm4567_reg_update(pDevice, SSM4567_REG_DAC_CTRL, SSM4567_DAC_HPF | SSM4567_DAC_LPM, SSM4567_DAC_HPF | SSM4567_DAC_LPM);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Enable Amp Boost
	status = ssm4567_reg_update(pDevice, SSM4567_REG_POWER_CTRL, SSM4567_POWER_BOOST_PWDN, 0);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Disable Battery/Voltage/Current Sense
	status = ssm4567_reg_update(pDevice, SSM4567_REG_POWER_CTRL,
		SSM4567_POWER_BSNS_PWDN |
		SSM4567_POWER_VSNS_PWDN |
		SSM4567_POWER_ISNS_PWDN,
		SSM4567_POWER_BSNS_PWDN |
		SSM4567_POWER_VSNS_PWDN |
		SSM4567_POWER_ISNS_PWDN);
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	//Set Default Volume
	status = ssm4567_reg_update(pDevice, SSM4567_REG_DAC_VOLUME, 0xFF, 0x40); //0x40 = 0 db
	if (!NT_SUCCESS(status)) {
		goto PowerOff;
	}

	/*for (int i = 0; i <= 0x16; i++) {
		unsigned int data;
		if (NT_SUCCESS(ssm4567_reg_read(pDevice, i, &data))) {
			DbgPrint("Reg 0x%x: 0x%x\n", i, data);
		}
	}*/

	pDevice->DevicePoweredOn = TRUE;
	return status;

PowerOff:
	// Keep the first failure, but make a bounded best-effort shutdown.
	{
		NTSTATUS shutdownStatus = ssm4567_set_power(pDevice, FALSE);
		pDevice->DevicePoweredOn = !NT_SUCCESS(shutdownStatus);
		Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_PNP,
			"StartCodec failed 0x%x, shutdown 0x%x\n", status, shutdownStatus);
	}
	return status;
}

NTSTATUS
StopCodec(
	PSSM4567_CONTEXT pDevice
) {
	NTSTATUS status;
	status = ssm4567_set_power(pDevice, FALSE);
	if (!NT_SUCCESS(status)) {
		return status;
	}

	pDevice->DevicePoweredOn = FALSE;
	return status;
}

VOID
CSAudioRegisterEndpoint(
	PSSM4567_CONTEXT pDevice
) {
	CsAudioArg arg;
	RtlZeroMemory(&arg, sizeof(CsAudioArg));
	arg.argSz = sizeof(CsAudioArg);
	arg.endpointType = CSAudioEndpointTypeSpeaker;
	arg.endpointRequest = CSAudioEndpointRegister;
	ExNotifyCallback(pDevice->CSAudioAPICallback, &arg, &CsAudioArg2);
}

VOID
CsAudioCallbackFunction(
	PVOID CallbackContext,
	PVOID Argument1,
	PVOID Argument2
) {
	PSSM4567_CONTEXT pDevice = (PSSM4567_CONTEXT)CallbackContext;
	const CsAudioArg* arg = (const CsAudioArg*)Argument1;
	CsAudioArg localArg;
	ULONG callbackIrql=(ULONG)KeGetCurrentIrql();

	// This is a trusted kernel callback ABI, not a user-mode buffer.
	if (pDevice == NULL || arg == NULL || Argument2 == &CsAudioArg2 ||
		arg->argSz < (UINT32)FIELD_OFFSET(CsAudioArg, formatOverride)) {
		return;
	}
	RtlZeroMemory(&localArg, sizeof(localArg));
	RtlCopyMemory(&localArg, arg, min(arg->argSz, sizeof(localArg)));

	WdfSpinLockAcquire(pDevice->CSAudioLock);
	pDevice->CallbackCount++;
	pDevice->LastEndpoint=localArg.endpointType;
	pDevice->LastRequest=localArg.endpointRequest;
	pDevice->LastArgSize=arg->argSz;
	pDevice->LastCallbackIrql=callbackIrql;
	if(localArg.endpointType==CSAudioEndpointTypeDSP && localArg.endpointRequest==CSAudioEndpointRegister)pDevice->DspRegisterCount++;
	else if(localArg.endpointType==CSAudioEndpointTypeSpeaker && localArg.endpointRequest==CSAudioEndpointStart)pDevice->SpeakerStartCount++;
	else if(localArg.endpointType==CSAudioEndpointTypeSpeaker && localArg.endpointRequest==CSAudioEndpointStop)pDevice->SpeakerStopCount++;
	else pDevice->OtherCallbackCount++;
	WdfSpinLockRelease(pDevice->CSAudioLock);
	if (localArg.endpointType == CSAudioEndpointTypeDSP &&
		localArg.endpointRequest == CSAudioEndpointRegister) {
		CSAudioRegisterEndpoint(pDevice);
		WdfWorkItemEnqueue(pDevice->RuntimeWorkItem);
		return;
	}
	if (localArg.endpointType != CSAudioEndpointTypeSpeaker ||
		(localArg.endpointRequest != CSAudioEndpointStart &&
		 localArg.endpointRequest != CSAudioEndpointStop)) {
		WdfWorkItemEnqueue(pDevice->RuntimeWorkItem);
		return;
	}

	// ExNotifyCallback runs at the notifying driver's IRQL (up to DISPATCH).
	// Never wait for D0 here. Serialize and balance the nonblocking idle ref.
	WdfSpinLockAcquire(pDevice->CSAudioLock);
	pDevice->CSAudioManaged = TRUE;
	if (localArg.endpointRequest == CSAudioEndpointStop) {
		if (pDevice->CSAudioRequestsOn) {
			WdfDeviceResumeIdle(pDevice->FxDevice);
			pDevice->CSAudioRequestsOn = FALSE;
		}
	}
	else if (!pDevice->CSAudioRequestsOn) {
		NTSTATUS status = WdfDeviceStopIdle(pDevice->FxDevice, FALSE);
		pDevice->LastIdleStatus=status;
		if (NT_SUCCESS(status)) { // STATUS_PENDING also owns an idle reference.
			pDevice->CSAudioRequestsOn = TRUE;
		}
		else {
			Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_PNP,
				"StopIdle failed 0x%x\n", status);
		}
	}
	WdfSpinLockRelease(pDevice->CSAudioLock);
	WdfWorkItemEnqueue(pDevice->RuntimeWorkItem);
}

NTSTATUS
OnPrepareHardware(
	_In_  WDFDEVICE     FxDevice,
	_In_  WDFCMRESLIST  FxResourcesRaw,
	_In_  WDFCMRESLIST  FxResourcesTranslated
)
/*++

Routine Description:

This routine caches the SPB resource connection ID.

Arguments:

FxDevice - a handle to the framework device object
FxResourcesRaw - list of translated hardware resources that
the PnP manager has assigned to the device
FxResourcesTranslated - list of raw hardware resources that
the PnP manager has assigned to the device

Return Value:

Status

--*/
{
	PSSM4567_CONTEXT pDevice = GetDeviceContext(FxDevice);
	BOOLEAN fSpbResourceFound = FALSE;
	NTSTATUS status = STATUS_INSUFFICIENT_RESOURCES;

	UNREFERENCED_PARAMETER(FxResourcesRaw);
	pDevice->SetUID = FALSE;
	pDevice->UID = -1;
	SaveDevicePhase(FxDevice, 1, STATUS_PENDING, pDevice->UID);

	//
	// Parse the peripheral's resources.
	//

	ULONG resourceCount = WdfCmResourceListGetCount(FxResourcesTranslated);

	for (ULONG i = 0; i < resourceCount; i++)
	{
		PCM_PARTIAL_RESOURCE_DESCRIPTOR pDescriptor;
		UCHAR Class;
		UCHAR Type;

		pDescriptor = WdfCmResourceListGetDescriptor(
			FxResourcesTranslated, i);

		if (pDescriptor == NULL) {
			SaveDevicePhase(FxDevice, 2, STATUS_DEVICE_CONFIGURATION_ERROR, pDevice->UID);
			return STATUS_DEVICE_CONFIGURATION_ERROR;
		}

		switch (pDescriptor->Type)
		{
		case CmResourceTypeConnection:
			//
			// Look for I2C or SPI resource and save connection ID.
			//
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
				else
				{
				}
			}
			break;
		default:
			//
			// Ignoring all other resource types.
			//
			break;
		}
	}

	//
	// An SPB resource is required.
	//

	if (fSpbResourceFound == FALSE)
	{
		SaveDevicePhase(FxDevice, 3, STATUS_NOT_FOUND, pDevice->UID);
		return STATUS_NOT_FOUND;
	}

	status = SpbTargetInitialize(FxDevice, &pDevice->I2CContext);
	SaveDevicePhase(FxDevice, 4, status, pDevice->UID);
	if (!NT_SUCCESS(status))
	{
		return status;
	}

	status = GetDeviceUID(FxDevice, &pDevice->UID);
	if (!NT_SUCCESS(status)) {
		SaveDevicePhase(FxDevice, 5, status, pDevice->UID);
		SpbTargetDeinitialize(FxDevice, &pDevice->I2CContext);
		return status;
	}
	pDevice->SetUID = TRUE;
	SaveDevicePhase(FxDevice, 6, status, pDevice->UID);

	return status;
}

NTSTATUS
OnReleaseHardware(
	_In_  WDFDEVICE     FxDevice,
	_In_  WDFCMRESLIST  FxResourcesTranslated
)
/*++

Routine Description:

Arguments:

FxDevice - a handle to the framework device object
FxResourcesTranslated - list of raw hardware resources that
the PnP manager has assigned to the device

Return Value:

Status

--*/
{
	PSSM4567_CONTEXT pDevice = GetDeviceContext(FxDevice);
	NTSTATUS status = STATUS_SUCCESS;

	UNREFERENCED_PARAMETER(FxResourcesTranslated);

	SpbTargetDeinitialize(FxDevice, &pDevice->I2CContext);
	pDevice->SetUID = FALSE;
	pDevice->UID = -1;

	return status;
}

VOID
OnSelfManagedIoCleanup(
	_In_ WDFDEVICE FxDevice
) {
	PSSM4567_CONTEXT pDevice = GetDeviceContext(FxDevice);

	// Self-managed I/O callback lifetime spans resource rebalances.
	if (pDevice->CSAudioAPICallbackObj) {
		ExUnregisterCallback(pDevice->CSAudioAPICallbackObj);
		pDevice->CSAudioAPICallbackObj = NULL;
	}

	if (pDevice->CSAudioAPICallback) {
		ObDereferenceObject(pDevice->CSAudioAPICallback);
		pDevice->CSAudioAPICallback = NULL;
	}

	WdfWorkItemFlush(pDevice->RuntimeWorkItem);
	// Unregister waits for active callbacks; no new idle refs can arrive.
	WdfSpinLockAcquire(pDevice->CSAudioLock);
	if (pDevice->CSAudioRequestsOn) {
		WdfDeviceResumeIdle(pDevice->FxDevice);
		pDevice->CSAudioRequestsOn = FALSE;
	}
	WdfSpinLockRelease(pDevice->CSAudioLock);
}

NTSTATUS
OnSelfManagedIoInit(
	_In_
	WDFDEVICE FxDevice
) {
	PSSM4567_CONTEXT pDevice = GetDeviceContext(FxDevice);
	NTSTATUS status = STATUS_SUCCESS;

	if (!pDevice->SetUID) {
		status = STATUS_INVALID_DEVICE_STATE;
		return status;
	}

	// CS Audio Callback

	UNICODE_STRING CSAudioCallbackAPI;
	RtlInitUnicodeString(&CSAudioCallbackAPI, L"\\CallBack\\CsAudioCallbackAPI");


	OBJECT_ATTRIBUTES attributes;
	InitializeObjectAttributes(&attributes,
		&CSAudioCallbackAPI,
		OBJ_KERNEL_HANDLE | OBJ_OPENIF | OBJ_CASE_INSENSITIVE | OBJ_PERMANENT,
		NULL,
		NULL
	);
	status = ExCreateCallback(&pDevice->CSAudioAPICallback, &attributes, TRUE, TRUE);
	if (!NT_SUCCESS(status)) {
		return status;
	}

	pDevice->CSAudioAPICallbackObj = ExRegisterCallback(pDevice->CSAudioAPICallback,
		CsAudioCallbackFunction,
		pDevice
	);
	if (!pDevice->CSAudioAPICallbackObj) {
		ObDereferenceObject(pDevice->CSAudioAPICallback);
		pDevice->CSAudioAPICallback = NULL;
		return STATUS_NO_CALLBACK_ACTIVE;
	}

	CSAudioRegisterEndpoint(pDevice);
	SaveRuntimeDiagnostic(FxDevice);

	return status;
}

VOID ReadCodecDiagnostic(PSSM4567_CONTEXT pDevice, ULONG Phase)
{
	UCHAR values[4]={0};ULONG mask=0;ULONG i;
	const UCHAR registers[4]={SSM4567_REG_POWER_CTRL,SSM4567_REG_DAC_CTRL,SSM4567_REG_SAI_CTRL_1,SSM4567_REG_SAI_CTRL_2};
	NTSTATUS firstStatus=STATUS_SUCCESS;
	for(i=0;i<4;i++){
		NTSTATUS s=ssm4567_reg_read(pDevice,registers[i],&values[i]);
		if(NT_SUCCESS(s))mask|=1UL<<i;else if(NT_SUCCESS(firstStatus))firstStatus=s;
	}
	SaveRegisterDiagnostic(pDevice->FxDevice,Phase,mask,values,firstStatus);
}

NTSTATUS
OnD0Entry(
	_In_  WDFDEVICE               FxDevice,
	_In_  WDF_POWER_DEVICE_STATE  FxPreviousState
)
/*++

Routine Description:

This routine allocates objects needed by the driver.

Arguments:

FxDevice - a handle to the framework device object
FxPreviousState - previous power state

Return Value:

Status

--*/
{
	UNREFERENCED_PARAMETER(FxPreviousState);

	PSSM4567_CONTEXT pDevice = GetDeviceContext(FxDevice);
	NTSTATUS status = STATUS_SUCCESS;

	status = StartCodec(pDevice);
	pDevice->D0EntryCount++;
	pDevice->LastCodecStatus=status;
	if(NT_SUCCESS(status))ReadCodecDiagnostic(pDevice,1);
	SaveDevicePhase(FxDevice, 7, status, pDevice->UID);
	SaveRuntimeDiagnostic(FxDevice);

	return status;
}

NTSTATUS
OnD0Exit(
	_In_  WDFDEVICE               FxDevice,
	_In_  WDF_POWER_DEVICE_STATE  FxPreviousState
)
/*++

Routine Description:

This routine destroys objects needed by the driver.

Arguments:

FxDevice - a handle to the framework device object
FxPreviousState - previous power state

Return Value:

Status

--*/
{
	UNREFERENCED_PARAMETER(FxPreviousState);

	PSSM4567_CONTEXT pDevice = GetDeviceContext(FxDevice);
	NTSTATUS status = STATUS_SUCCESS;

	status = StopCodec(pDevice);
	pDevice->D0ExitCount++;
	pDevice->LastCodecStatus=status;
	SaveRuntimeDiagnostic(FxDevice);
	// Do not overwrite a failed D0Entry's phase when its cleanup succeeds.
	if (!NT_SUCCESS(status)) {
		SaveDevicePhase(FxDevice, 8, status, pDevice->UID);
		Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_PNP,
			"StopCodec failed 0x%x\n", status);
	}
	return status;
}

NTSTATUS
Ssm4567EvtDeviceAdd(
	IN WDFDRIVER       Driver,
	IN PWDFDEVICE_INIT DeviceInit
)
{
	NTSTATUS                      status = STATUS_SUCCESS;
	WDF_IO_QUEUE_CONFIG           queueConfig;
	WDF_OBJECT_ATTRIBUTES         attributes;
	WDFDEVICE                     device;
	WDFQUEUE                      queue;
	PSSM4567_CONTEXT               devContext;
	ULONG diagnosticSlot=AllocateDiagnosticSlot();

	UNREFERENCED_PARAMETER(Driver);

	PAGED_CODE();
	SaveEarlyDiagnostic(diagnosticSlot,10,STATUS_PENDING);

	Ssm4567Print(DEBUG_LEVEL_INFO, DBG_PNP,
		"Ssm4567EvtDeviceAdd called\n");

	{
		WDF_PNPPOWER_EVENT_CALLBACKS pnpCallbacks;
		WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&pnpCallbacks);

		pnpCallbacks.EvtDevicePrepareHardware = OnPrepareHardware;
		pnpCallbacks.EvtDeviceReleaseHardware = OnReleaseHardware;
		pnpCallbacks.EvtDeviceSelfManagedIoInit = OnSelfManagedIoInit;
		pnpCallbacks.EvtDeviceSelfManagedIoCleanup = OnSelfManagedIoCleanup;
		pnpCallbacks.EvtDeviceD0Entry = OnD0Entry;
		pnpCallbacks.EvtDeviceD0Exit = OnD0Exit;

		WdfDeviceInitSetPnpPowerEventCallbacks(DeviceInit, &pnpCallbacks);
	}

	//
	// Setup the device context
	//

	{
		DECLARE_CONST_UNICODE_STRING(security,L"D:P(A;;GA;;;SY)(A;;GA;;;BA)");
		WdfDeviceInitSetCharacteristics(DeviceInit,FILE_AUTOGENERATED_DEVICE_NAME,TRUE);
		status=WdfDeviceInitAssignSDDLString(DeviceInit,&security);
		if(!NT_SUCCESS(status))return status;
	}
	WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&attributes, SSM4567_CONTEXT);
	attributes.ExecutionLevel = WdfExecutionLevelPassive;

	//
	// Create a framework device object.This call will in turn create
	// a WDM device object, attach to the lower stack, and set the
	// appropriate flags and attributes.
	//

	status = WdfDeviceCreate(&DeviceInit, &attributes, &device);
	SaveEarlyDiagnostic(diagnosticSlot,11,status);
	if(NT_SUCCESS(status)){
		GetDeviceContext(device)->DiagnosticSlot=diagnosticSlot;
		SaveDeviceIdentity(device);
	}

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_PNP,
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

	queueConfig.EvtIoInternalDeviceControl = Ssm4567EvtInternalDeviceControl;
	queueConfig.EvtIoDeviceControl = Ssm4567EvtDiagnosticControl;
	status=WdfDeviceCreateDeviceInterface(device,&GUID_CHELL_SSM_DIAGNOSTIC,NULL);
	if(!NT_SUCCESS(status))return status;

	status = WdfIoQueueCreate(device,
		&queueConfig,
		WDF_NO_OBJECT_ATTRIBUTES,
		&queue
	);
	SaveEarlyDiagnostic(diagnosticSlot,12,status);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_PNP,
			"WdfIoQueueCreate failed 0x%x\n", status);

		return status;
	}

	//
	// Create manual I/O queue to take care of hid report read requests
	//

	devContext = GetDeviceContext(device);

	devContext->FxDevice = device;
	devContext->CSAudioManaged = FALSE;
	devContext->UID = -1;

	WDF_OBJECT_ATTRIBUTES_INIT(&attributes);
	attributes.ParentObject = device;
	status = WdfSpinLockCreate(&attributes, &devContext->CSAudioLock);
	SaveEarlyDiagnostic(diagnosticSlot,13,status);
	if (!NT_SUCCESS(status)) {
		return status;
	}
	{
		WDF_WORKITEM_CONFIG workConfig;
		WDF_WORKITEM_CONFIG_INIT(&workConfig,RuntimeDiagnosticWorkItem);
		workConfig.AutomaticSerialization=FALSE;
		status=WdfWorkItemCreate(&workConfig,&attributes,&devContext->RuntimeWorkItem);
		if(!NT_SUCCESS(status))return status;
	}

	WDF_IO_QUEUE_CONFIG_INIT(&queueConfig, WdfIoQueueDispatchManual);

	queueConfig.PowerManaged = WdfTrue;

	status = WdfIoQueueCreate(device,
		&queueConfig,
		WDF_NO_OBJECT_ATTRIBUTES,
		&devContext->ReportQueue
	);
	SaveEarlyDiagnostic(diagnosticSlot,14,status);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(DEBUG_LEVEL_ERROR, DBG_PNP,
			"WdfIoQueueCreate failed 0x%x\n", status);

		return status;
	}

	WDF_DEVICE_POWER_POLICY_IDLE_SETTINGS IdleSettings;

	WDF_DEVICE_POWER_POLICY_IDLE_SETTINGS_INIT(&IdleSettings, IdleCannotWakeFromS0);
	IdleSettings.IdleTimeoutType = SystemManagedIdleTimeoutWithHint;
	IdleSettings.IdleTimeout = 1000;
	IdleSettings.Enabled = WdfTrue;

	status = WdfDeviceAssignS0IdleSettings(devContext->FxDevice, &IdleSettings);
	SaveEarlyDiagnostic(diagnosticSlot,15,status);

	return status;
}

VOID Ssm4567EvtDiagnosticControl(WDFQUEUE Queue,WDFREQUEST Request,size_t OutputLength,size_t InputLength,ULONG Code)
{
	WDFDEVICE device=WdfIoQueueGetDevice(Queue);
	PSSM4567_CONTEXT p=GetDeviceContext(device);
	ULONG* r=NULL;NTSTATUS status;ULONG i;
	const UCHAR regs[8]={0x00,0x02,0x03,0x04,0x05,0x10,0x11,0x12};
	if(Code!=IOCTL_CHELL_READ_STATE || InputLength!=0){WdfRequestComplete(Request,STATUS_INVALID_DEVICE_REQUEST);return;}
	if(OutputLength<26*sizeof(ULONG)){WdfRequestComplete(Request,STATUS_BUFFER_TOO_SMALL);return;}
	status=WdfRequestRetrieveOutputBuffer(Request,26*sizeof(ULONG),(PVOID*)&r,NULL);
	if(!NT_SUCCESS(status)){WdfRequestComplete(Request,status);return;}
	RtlZeroMemory(r,26*sizeof(ULONG));r[0]=SSM4567_DIAG_BUILD;r[1]=(ULONG)p->UID;
	WdfSpinLockAcquire(p->CSAudioLock);
	r[2]=p->CallbackCount;r[3]=p->SpeakerStartCount;r[4]=p->SpeakerStopCount;r[5]=p->CSAudioRequestsOn;
	r[6]=p->D0EntryCount;r[7]=p->D0ExitCount;r[8]=p->DevicePoweredOn;r[9]=(ULONG)p->LastIdleStatus;
	WdfSpinLockRelease(p->CSAudioLock);
	for(i=0;i<8;i++){
		UCHAR value=0;status=ssm4567_reg_read(p,regs[i],&value);r[10+i]=(ULONG)status;
		if(NT_SUCCESS(status))r[18+i]=value;
	}
	WdfRequestCompleteWithInformation(Request,STATUS_SUCCESS,26*sizeof(ULONG));
}

VOID
Ssm4567EvtInternalDeviceControl(
	IN WDFQUEUE     Queue,
	IN WDFREQUEST   Request,
	IN size_t       OutputBufferLength,
	IN size_t       InputBufferLength,
	IN ULONG        IoControlCode
)
{
	NTSTATUS            status = STATUS_SUCCESS;
	WDFDEVICE           device;
	PSSM4567_CONTEXT     devContext;

	UNREFERENCED_PARAMETER(OutputBufferLength);
	UNREFERENCED_PARAMETER(InputBufferLength);

	device = WdfIoQueueGetDevice(Queue);
	devContext = GetDeviceContext(device);

	switch (IoControlCode)
	{
	default:
		status = STATUS_NOT_SUPPORTED;
		break;
	}

	WdfRequestComplete(Request, status);

	return;
}