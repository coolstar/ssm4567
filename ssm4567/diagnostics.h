// Local 1.0.2.2 diagnostic build. No pointers or unrelated memory are persisted.
#ifndef SSM4567_DIAGNOSTICS_H
#define SSM4567_DIAGNOSTICS_H

#define SSM4567_DIAG_BUILD 0x01000207UL
#define SSM4567_UID_RAW_CAPACITY 44UL

typedef struct _SSM4567_UID_DIAGNOSTIC {
    ULONG Schema;
    ULONG Build;
    ULONG Stage;
    ULONG FinalStatus;
    ULONG IoctlStatus;
    ULONG BytesReturnedLow;
    ULONG BytesReturnedHigh;
    ULONG BufferCapacity;
    ULONG ValidFields; // bit0 header, bit1 argument header, bit2 ULONG integer
    ULONG Signature;
    ULONG OutputLength;
    ULONG Count;
    ULONG ArgumentType;
    ULONG DataLength;
    ULONG IntegerValue;
    ULONG AcceptedUid; // 0xffffffff unless validation succeeded
    ULONG RawLength;
    ULONG Irql;
    ULONG SystemTimeLow;
    ULONG SystemTimeHigh;
    UCHAR Raw[SSM4567_UID_RAW_CAPACITY];
} SSM4567_UID_DIAGNOSTIC, *PSSM4567_UID_DIAGNOSTIC;

C_ASSERT(sizeof(SSM4567_UID_DIAGNOSTIC) == 124);

_IRQL_requires_(PASSIVE_LEVEL)
VOID SaveUidDiagnostic(WDFDEVICE Device, PSSM4567_UID_DIAGNOSTIC Diagnostic);

_IRQL_requires_(PASSIVE_LEVEL)
VOID SaveDevicePhase(WDFDEVICE Device, ULONG Phase, NTSTATUS Status, INT32 Uid);

ULONG AllocateDiagnosticSlot(VOID);
VOID SaveEarlyDiagnostic(ULONG Slot, ULONG Phase, NTSTATUS Status);
VOID SaveDeviceIdentity(WDFDEVICE Device);
VOID SaveRuntimeDiagnostic(WDFDEVICE Device);
VOID SaveRegisterDiagnostic(WDFDEVICE Device, ULONG Phase, ULONG Mask, const UCHAR* Values, NTSTATUS Status);
EVT_WDF_WORKITEM RuntimeDiagnosticWorkItem;

#endif
