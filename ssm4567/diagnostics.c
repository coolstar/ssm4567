// 1.0.2.3: fixed service fallback works before a WDFDEVICE exists.
#include "ssm4567.h"
#include "diagnostics.h"
#include <devpkey.h>

static volatile LONG NextSlot;
ULONG AllocateDiagnosticSlot(VOID) { return (ULONG)InterlockedIncrement(&NextSlot); }

static NTSTATUS WriteServiceValue(ULONG Slot, PCWSTR ValueName, ULONG Type, PVOID Data, ULONG Length)
{
    HANDLE key = NULL, parent = NULL;
    UNICODE_STRING path, name;
    OBJECT_ATTRIBUTES attributes;
    WCHAR buffer[160];
    NTSTATUS status;
    if (KeGetCurrentIrql() != PASSIVE_LEVEL || Slot > 16) return STATUS_INVALID_DEVICE_STATE;
    RtlInitUnicodeString(&path,L"\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Services\\ssm4567\\Parameters\\ChellAudioDiagnostics");
    InitializeObjectAttributes(&attributes,&path,OBJ_CASE_INSENSITIVE|OBJ_KERNEL_HANDLE,NULL,NULL);
    status=ZwCreateKey(&parent,KEY_CREATE_SUB_KEY,&attributes,0,NULL,REG_OPTION_NON_VOLATILE,NULL);
    if(!NT_SUCCESS(status))return status;
    status = RtlStringCchPrintfW(buffer, RTL_NUMBER_OF(buffer), L"Slot%lu", Slot);
    if (!NT_SUCCESS(status)) {ZwClose(parent);return status;}
    RtlInitUnicodeString(&path, buffer);
    InitializeObjectAttributes(&attributes, &path, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, parent, NULL);
    status = ZwCreateKey(&key, KEY_SET_VALUE, &attributes, 0, NULL, REG_OPTION_NON_VOLATILE, NULL);
    ZwClose(parent);
    if (!NT_SUCCESS(status)) return status;
    RtlInitUnicodeString(&name, ValueName);
    status = ZwSetValueKey(key, &name, 0, Type, Data, Length);
    ZwClose(key);
    return status;
}

static VOID SaveWriterResult(ULONG Slot, ULONG Operation, NTSTATUS Status)
{
    ULONG record[3] = {SSM4567_DIAG_BUILD, Operation, (ULONG)Status};
    (void)WriteServiceValue(Slot, L"WriterResultV1", REG_BINARY, record, sizeof(record));
}

VOID SaveEarlyDiagnostic(ULONG Slot, ULONG Phase, NTSTATUS Status)
{
    LARGE_INTEGER now;
    ULONG record[7];
    NTSTATUS result;
    KeQuerySystemTime(&now);
    record[0]=SSM4567_DIAG_BUILD; record[1]=Phase; record[2]=(ULONG)Status;
    record[3]=Slot; record[4]=(ULONG)KeGetCurrentIrql(); record[5]=now.LowPart; record[6]=(ULONG)now.HighPart;
    result = WriteServiceValue(Slot, L"EarlyPhaseV1", REG_BINARY, record, sizeof(record));
    if (!NT_SUCCESS(result)) DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL,
        "ssm4567: fallback failed 0x%x phase %lu original 0x%x\n",result,Phase,Status);
}

VOID SaveDeviceIdentity(WDFDEVICE Device)
{
    WCHAR id[256] = {0};
    ULONG length=0;
    DEVPROPTYPE type=0;
    WDF_DEVICE_PROPERTY_DATA property;
    NTSTATUS status;
    ULONG slot=GetDeviceContext(Device)->DiagnosticSlot;
    WDF_DEVICE_PROPERTY_DATA_INIT(&property, &DEVPKEY_Device_InstanceId);
    status=WdfDeviceQueryPropertyEx(Device,&property,sizeof(id),id,&length,&type);
    if (NT_SUCCESS(status) && type==DEVPROP_TYPE_STRING && length>=sizeof(WCHAR) && length<=sizeof(id)) {
        (void)WriteServiceValue(slot,L"DeviceInstanceId",REG_SZ,id,length);
    }
    SaveWriterResult(slot,10,status);
}

static NTSTATUS OpenDiagnosticKey(WDFDEVICE Device, WDFKEY* Key)
{
    WDFKEY hardwareKey=NULL;
    WDF_OBJECT_ATTRIBUTES attributes;
    UNICODE_STRING name;
    NTSTATUS status;
    ULONG slot=GetDeviceContext(Device)->DiagnosticSlot;
    *Key=NULL;
    if(KeGetCurrentIrql()!=PASSIVE_LEVEL) return STATUS_INVALID_DEVICE_STATE;
    WDF_OBJECT_ATTRIBUTES_INIT(&attributes); attributes.ParentObject=Device;
    // WdfDeviceOpenRegistryKey disallows caller-specified parent assignment.
    status=WdfDeviceOpenRegistryKey(Device,PLUGPLAY_REGKEY_DEVICE,KEY_CREATE_SUB_KEY,WDF_NO_OBJECT_ATTRIBUTES,&hardwareKey);
    if(!NT_SUCCESS(status)){SaveWriterResult(slot,1,status);return status;}
    RtlInitUnicodeString(&name,L"ChellAudioDiagnostics");
    status=WdfRegistryCreateKey(hardwareKey,&name,KEY_SET_VALUE,REG_OPTION_NON_VOLATILE,NULL,&attributes,Key);
    WdfRegistryClose(hardwareKey);
    if(!NT_SUCCESS(status))SaveWriterResult(slot,2,status);
    return status;
}

VOID SaveUidDiagnostic(WDFDEVICE Device, PSSM4567_UID_DIAGNOSTIC Diagnostic)
{
    WDFKEY key=NULL;
    UNICODE_STRING name;
    ULONG slot=GetDeviceContext(Device)->DiagnosticSlot;
    NTSTATUS status=WriteServiceValue(slot,L"UidSnapshotV1",REG_BINARY,Diagnostic,sizeof(*Diagnostic));
    SaveWriterResult(slot,4,status);
    status=OpenDiagnosticKey(Device,&key);
    if(!NT_SUCCESS(status))return;
    RtlInitUnicodeString(&name,L"UidSnapshotV1");
    status=WdfRegistryAssignValue(key,&name,REG_BINARY,sizeof(*Diagnostic),Diagnostic);
    WdfRegistryClose(key); SaveWriterResult(slot,3,status);
}

VOID SaveDevicePhase(WDFDEVICE Device, ULONG Phase, NTSTATUS Status, INT32 Uid)
{
    WDFKEY key=NULL;
    UNICODE_STRING name;
    LARGE_INTEGER now;
    ULONG record[7];
    ULONG slot=GetDeviceContext(Device)->DiagnosticSlot;
    NTSTATUS result;
    KeQuerySystemTime(&now);
    record[0]=SSM4567_DIAG_BUILD;record[1]=Phase;record[2]=(ULONG)Status;record[3]=(ULONG)Uid;
    record[4]=(ULONG)KeGetCurrentIrql();record[5]=now.LowPart;record[6]=(ULONG)now.HighPart;
    SaveEarlyDiagnostic(slot,100+Phase,Status);
    result=WriteServiceValue(slot,L"DevicePhaseV1",REG_BINARY,record,sizeof(record));
    SaveWriterResult(slot,4,result);
    result=OpenDiagnosticKey(Device,&key);
    if(!NT_SUCCESS(result))return;
    RtlInitUnicodeString(&name,L"DevicePhaseV1");
    result=WdfRegistryAssignValue(key,&name,REG_BINARY,sizeof(record),record);
    WdfRegistryClose(key);SaveWriterResult(slot,3,result);
}

VOID SaveRuntimeDiagnostic(WDFDEVICE Device)
{
    PSSM4567_CONTEXT p=GetDeviceContext(Device);
    ULONG r[20]; LARGE_INTEGER now;
    KeQuerySystemTime(&now);
    WdfSpinLockAcquire(p->CSAudioLock);
    r[0]=SSM4567_DIAG_BUILD;r[1]=p->CallbackCount;r[2]=p->DspRegisterCount;
    r[3]=p->SpeakerStartCount;r[4]=p->SpeakerStopCount;r[5]=p->OtherCallbackCount;
    r[6]=p->LastEndpoint;r[7]=p->LastRequest;r[8]=p->LastArgSize;r[9]=p->LastCallbackIrql;
    r[10]=(ULONG)p->LastIdleStatus;r[11]=p->CSAudioRequestsOn;r[12]=p->CSAudioManaged;
    r[13]=p->D0EntryCount;r[14]=p->D0ExitCount;r[15]=p->DevicePoweredOn;
    r[16]=(ULONG)p->LastCodecStatus;r[17]=(ULONG)p->UID;r[18]=now.LowPart;r[19]=(ULONG)now.HighPart;
    WdfSpinLockRelease(p->CSAudioLock);
    (void)WriteServiceValue(p->DiagnosticSlot,L"RuntimeV1",REG_BINARY,r,sizeof(r));
}

VOID RuntimeDiagnosticWorkItem(WDFWORKITEM WorkItem)
{
    SaveRuntimeDiagnostic((WDFDEVICE)WdfWorkItemGetParentObject(WorkItem));
}

VOID SaveRegisterDiagnostic(WDFDEVICE Device, ULONG Phase, ULONG Mask, const UCHAR* Values, NTSTATUS Status)
{
    ULONG r[10];ULONG i;LARGE_INTEGER now;
    KeQuerySystemTime(&now);
    r[0]=SSM4567_DIAG_BUILD;r[1]=Phase;r[2]=Mask;r[3]=(ULONG)Status;
    for(i=0;i<4;i++)r[4+i]=Values[i];r[8]=now.LowPart;r[9]=(ULONG)now.HighPart;
    (void)WriteServiceValue(GetDeviceContext(Device)->DiagnosticSlot,L"RegisterV1",REG_BINARY,r,sizeof(r));
}
