/*++
Copyright (c) Microsoft Corporation. All Rights Reserved.
Sample code. Dealpoint ID #843729.

Module Name:

spb.c

Abstract:

Contains all I2C-specific functionality

Environment:

Kernel mode

Revision History:

--*/

// Locally modified 2026-12-12: bounded I/O, short-transfer errors and cleanup.
// Test build only; no changes to the amplifier's default gain or format.
#include "ssm4567.h"
#include "spb.h"
#include <reshub.h>
#include <spb.h>

static ULONG Ssm4567DebugLevel = 100;
static ULONG Ssm4567DebugCatagories = DBG_INIT | DBG_PNP | DBG_IOCTL;

NTSTATUS
SpbDoWriteDataSynchronously(
	IN SPB_CONTEXT* SpbContext,
	IN PVOID Data,
	IN ULONG Length
)
/*++

Routine Description:

This helper routine abstracts creating and sending an I/O
request (I2C Write) to the Spb I/O target.

Arguments:

SpbContext - Pointer to the current device context
Address    - The I2C register address to write to
Data       - A buffer to receive the data at at the above address
Length     - The amount of data to be read from the above address

Return Value:

NTSTATUS Status indicating success or failure

--*/
{
	PUCHAR buffer;
	ULONG length;
	WDFMEMORY memory;
	WDF_MEMORY_DESCRIPTOR memoryDescriptor;
	NTSTATUS status;
	ULONG_PTR bytesWritten = 0;
	WDF_REQUEST_SEND_OPTIONS options;

	length = Length;
	memory = NULL;

	if (length > DEFAULT_SPB_BUFFER_SIZE)
	{
		status = WdfMemoryCreate(
			WDF_NO_OBJECT_ATTRIBUTES,
			NonPagedPoolNx,
			SSM4567_POOL_TAG,
			length,
			&memory,
			(PVOID*)&buffer);

		if (!NT_SUCCESS(status))
		{
			Ssm4567Print(
				DEBUG_LEVEL_ERROR,
				DBG_IOCTL,
				"Error allocating memory for Spb write - %!STATUS!",
				status);
			goto exit;
		}

		WDF_MEMORY_DESCRIPTOR_INIT_HANDLE(
			&memoryDescriptor,
			memory,
			NULL);
	}
	else
	{
		buffer = (PUCHAR)WdfMemoryGetBuffer(SpbContext->WriteMemory, NULL);

		WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(
			&memoryDescriptor,
			(PVOID)buffer,
			length);
	}

	RtlCopyMemory(buffer, Data, length);

	WDF_REQUEST_SEND_OPTIONS_INIT(&options, WDF_REQUEST_SEND_OPTION_TIMEOUT);
	WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(&options, WDF_REL_TIMEOUT_IN_SEC(2));
	status = WdfIoTargetSendWriteSynchronously(
		SpbContext->SpbIoTarget,
		NULL,
		&memoryDescriptor,
		NULL,
		&options,
		&bytesWritten);
	if (NT_SUCCESS(status) && bytesWritten != length) {
		status = STATUS_DEVICE_DATA_ERROR;
	}

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error writing to Spb - %!STATUS!",
			status);
		goto exit;
	}

exit:

	if (NULL != memory)
	{
		WdfObjectDelete(memory);
	}

	return status;
}

NTSTATUS
SpbWriteDataSynchronously(
	IN SPB_CONTEXT* SpbContext,
	IN PVOID Data,
	IN ULONG Length
)
/*++

Routine Description:

This routine abstracts creating and sending an I/O
request (I2C Write) to the Spb I/O target and utilizes
a helper routine to do work inside of locked code.

Arguments:

SpbContext - Pointer to the current device context
Address    - The I2C register address to write to
Data       - A buffer to receive the data at at the above address
Length     - The amount of data to be read from the above address

Return Value:

NTSTATUS Status indicating success or failure

--*/
{
	NTSTATUS status;

	WdfWaitLockAcquire(SpbContext->SpbLock, NULL);

	status = SpbDoWriteDataSynchronously(
		SpbContext,
		Data,
		Length);

	WdfWaitLockRelease(SpbContext->SpbLock);

	return status;
}

NTSTATUS
SpbXferDataSynchronously(
	_In_ SPB_CONTEXT* SpbContext,
	_In_ PVOID SendData,
	_In_ ULONG SendLength,
	_In_reads_bytes_(Length) PVOID Data,
	_In_ ULONG Length
)
/*++
Routine Description:
This helper routine abstracts creating and sending an I/O
request (I2C Read) to the Spb I/O target.
Arguments:
SpbContext - Pointer to the current device context
Address    - The I2C register address to read from
Data       - A buffer to receive the data at at the above address
Length     - The amount of data to be read from the above address
Return Value:
NTSTATUS Status indicating success or failure
--*/
{
	PUCHAR buffer;
	WDFMEMORY memory;
	WDF_MEMORY_DESCRIPTOR memoryDescriptor;
	NTSTATUS status;
	ULONG_PTR bytesRead;
	WDF_REQUEST_SEND_OPTIONS options;
	// All current register reads are one address byte + one data byte.
	if(SendLength==1 && Length==1){
		SPB_TRANSFER_LIST_AND_ENTRIES(2) sequence;
		WDF_MEMORY_DESCRIPTOR descriptor;
		UCHAR result=0;
		ULONG_PTR transferred=0;
		SPB_TRANSFER_LIST_INIT(&sequence.List,2);
		sequence.List.Transfers[0]=SPB_TRANSFER_LIST_ENTRY_INIT_SIMPLE(SpbTransferDirectionToDevice,0,SendData,1);
		sequence.List.Transfers[1]=SPB_TRANSFER_LIST_ENTRY_INIT_SIMPLE(SpbTransferDirectionFromDevice,0,&result,1);
		WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(&descriptor,&sequence,sizeof(sequence));
		WDF_REQUEST_SEND_OPTIONS_INIT(&options,WDF_REQUEST_SEND_OPTION_TIMEOUT);
		WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(&options,WDF_REL_TIMEOUT_IN_SEC(2));
		WdfWaitLockAcquire(SpbContext->SpbLock,NULL);
		status=WdfIoTargetSendIoctlSynchronously(SpbContext->SpbIoTarget,NULL,IOCTL_SPB_EXECUTE_SEQUENCE,&descriptor,NULL,&options,&transferred);
		WdfWaitLockRelease(SpbContext->SpbLock);
		if(NT_SUCCESS(status) && transferred!=2)return STATUS_DEVICE_DATA_ERROR;
		if(NT_SUCCESS(status))RtlCopyMemory(Data,&result,1);
		return status;
	}

	WdfWaitLockAcquire(SpbContext->SpbLock, NULL);

	memory = NULL;
	status = STATUS_INVALID_PARAMETER;
	bytesRead = 0;

	//
	// Xfer transactions start by writing an address pointer
	//
	status = SpbDoWriteDataSynchronously(
		SpbContext,
		SendData,
		SendLength);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error setting address pointer for Spb read - %!STATUS!",
			status);
		goto exit;
	}

	if (Length > DEFAULT_SPB_BUFFER_SIZE)
	{
		status = WdfMemoryCreate(
			WDF_NO_OBJECT_ATTRIBUTES,
			NonPagedPoolNx,
			SSM4567_POOL_TAG,
			Length,
			&memory,
			(PVOID*)&buffer);

		if (!NT_SUCCESS(status))
		{
			Ssm4567Print(
				DEBUG_LEVEL_ERROR,
				DBG_IOCTL,
				"Error allocating memory for Spb read - %!STATUS!",
				status);
			goto exit;
		}

		WDF_MEMORY_DESCRIPTOR_INIT_HANDLE(
			&memoryDescriptor,
			memory,
			NULL);
	}
	else
	{
		buffer = (PUCHAR)WdfMemoryGetBuffer(SpbContext->ReadMemory, NULL);

		WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(
			&memoryDescriptor,
			(PVOID)buffer,
			Length);
	}


	WDF_REQUEST_SEND_OPTIONS_INIT(&options, WDF_REQUEST_SEND_OPTION_TIMEOUT);
	WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(&options, WDF_REL_TIMEOUT_IN_SEC(2));
	status = WdfIoTargetSendReadSynchronously(
		SpbContext->SpbIoTarget,
		NULL,
		&memoryDescriptor,
		NULL,
		&options,
		&bytesRead);
	if (NT_SUCCESS(status) && bytesRead != Length) {
		status = STATUS_DEVICE_DATA_ERROR;
	}

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error reading from Spb - %!STATUS!",
			status);
		goto exit;
	}

	//
	// Copy back to the caller's buffer
	//
	RtlCopyMemory(Data, buffer, Length);

exit:
	if (NULL != memory)
	{
		WdfObjectDelete(memory);
	}

	WdfWaitLockRelease(SpbContext->SpbLock);

	return status;
}

VOID
SpbTargetDeinitialize(
	IN WDFDEVICE FxDevice,
	IN SPB_CONTEXT* SpbContext
)
/*++

Routine Description:

This helper routine is used to free any members added to the SPB_CONTEXT,
note the SPB I/O target is parented to the device and will be
closed and free'd when the device is removed.

Arguments:

FxDevice   - Handle to the framework device object
SpbContext - Pointer to the current device context

Return Value:

NTSTATUS Status indicating success or failure

--*/
{
	UNREFERENCED_PARAMETER(FxDevice);
	// Called after D0 I/O is quiesced, or after partial initialization.
	// Delete the target as well as its buffers; null handles for repeat release.
	if (SpbContext->SpbIoTarget != NULL)
	{
		WdfObjectDelete(SpbContext->SpbIoTarget);
		SpbContext->SpbIoTarget = NULL;
	}
	if (SpbContext->SpbLock != NULL)
	{
		WdfObjectDelete(SpbContext->SpbLock);
		SpbContext->SpbLock = NULL;
	}
	if (SpbContext->ReadMemory != NULL)
	{
		WdfObjectDelete(SpbContext->ReadMemory);
		SpbContext->ReadMemory = NULL;
	}
	if (SpbContext->WriteMemory != NULL)
	{
		WdfObjectDelete(SpbContext->WriteMemory);
		SpbContext->WriteMemory = NULL;
	}
}

NTSTATUS
SpbTargetInitialize(
	IN WDFDEVICE FxDevice,
	IN SPB_CONTEXT* SpbContext
)
/*++

Routine Description:

This helper routine opens the Spb I/O target and
initializes a request object used for the lifetime
of communication between this driver and Spb.

Arguments:

FxDevice   - Handle to the framework device object
SpbContext - Pointer to the current device context

Return Value:

NTSTATUS Status indicating success or failure

--*/
{
	WDF_OBJECT_ATTRIBUTES objectAttributes;
	WDF_IO_TARGET_OPEN_PARAMS openParams;
	UNICODE_STRING spbDeviceName;
	WCHAR spbDeviceNameBuffer[RESOURCE_HUB_PATH_SIZE];
	NTSTATUS status;

	WDF_OBJECT_ATTRIBUTES_INIT(&objectAttributes);
	objectAttributes.ParentObject = FxDevice;

	status = WdfIoTargetCreate(
		FxDevice,
		&objectAttributes,
		&SpbContext->SpbIoTarget);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error creating IoTarget object - %!STATUS!",
			status);

		goto exit;
	}

	RtlInitEmptyUnicodeString(
		&spbDeviceName,
		spbDeviceNameBuffer,
		sizeof(spbDeviceNameBuffer));

	status = RESOURCE_HUB_CREATE_PATH_FROM_ID(
		&spbDeviceName,
		SpbContext->I2cResHubId.LowPart,
		SpbContext->I2cResHubId.HighPart);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error creating Spb resource hub path string - %!STATUS!",
			status);
		goto exit;
	}

	WDF_IO_TARGET_OPEN_PARAMS_INIT_OPEN_BY_NAME(
		&openParams,
		&spbDeviceName,
		(GENERIC_READ | GENERIC_WRITE));

	openParams.ShareAccess = 0;
	openParams.CreateDisposition = FILE_OPEN;
	openParams.FileAttributes = FILE_ATTRIBUTE_NORMAL;

	status = WdfIoTargetOpen(SpbContext->SpbIoTarget, &openParams);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error opening Spb target for communication - %!STATUS!",
			status);
		goto exit;
	}

	//
	// Allocate some fixed-size buffers from NonPagedPool for typical
	// Spb transaction sizes to avoid pool fragmentation in most cases
	//
	status = WdfMemoryCreate(
		&objectAttributes,
		NonPagedPoolNx,
		SSM4567_POOL_TAG,
		DEFAULT_SPB_BUFFER_SIZE,
		&SpbContext->WriteMemory,
		NULL);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error allocating default memory for Spb write - %!STATUS!",
			status);
		goto exit;
	}

	status = WdfMemoryCreate(
		&objectAttributes,
		NonPagedPoolNx,
		SSM4567_POOL_TAG,
		DEFAULT_SPB_BUFFER_SIZE,
		&SpbContext->ReadMemory,
		NULL);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error allocating default memory for Spb read - %!STATUS!",
			status);
		goto exit;
	}

	//
	// Allocate a waitlock to guard access to the default buffers
	//
	status = WdfWaitLockCreate(
		&objectAttributes,
		&SpbContext->SpbLock);

	if (!NT_SUCCESS(status))
	{
		Ssm4567Print(
			DEBUG_LEVEL_ERROR,
			DBG_IOCTL,
			"Error creating Spb Waitlock - %!STATUS!",
			status);
		goto exit;
	}

exit:

	if (!NT_SUCCESS(status))
	{
		SpbTargetDeinitialize(FxDevice, SpbContext);
	}

	return status;
}