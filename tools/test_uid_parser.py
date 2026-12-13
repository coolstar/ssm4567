#!/usr/bin/env python3
"""Host-only regression tests of the REAL ParseDeviceUID function.
Apache-2.0. Uses GCC for a user-mode mock, NEVER to build a KMDF driver.
No hardware, driver installation, registry, keys or remote access.
"""
from pathlib import Path
import os
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def extract_function(text, name):
    match = re.search(r'NTSTATUS\s+' + re.escape(name) + r'\s*\(', text)
    if not match:
        raise RuntimeError('Driver parser not found: ' + name)
    start = text.index('{', match.end())
    depth, end = 1, start + 1
    while depth:
        if text[end] == '{':
            depth += 1
        elif text[end] == '}':
            depth -= 1
        end += 1
    return text[match.start():end]


MOCK = r'''
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define NTSTATUS int32_t
#define STATUS_SUCCESS 0
#define STATUS_ACPI_INVALID_DATA ((int32_t)0xc014000fU)
#define FIELD_OFFSET(type, field) offsetof(type, field)
#define C_ASSERT(x) _Static_assert((x), #x)
#define _IRQL_requires_(x)
#define VOID void
#define RtlCopyMemory(dst, src, n) memcpy(dst, src, n)
#define min(a,b) ((a)<(b)?(a):(b))
#define ACPI_METHOD_ARGUMENT_INTEGER 0
#define ACPI_EVAL_OUTPUT_BUFFER_SIGNATURE 0x426f6541U
#define ACPI_METHOD_ARGUMENT_LENGTH(n) (offsetof(ACPI_METHOD_ARGUMENT,Data)+((n)>4?(n):4))
typedef uint32_t ULONG;
typedef uint8_t UCHAR;
typedef uint64_t ULONGLONG;
typedef uintptr_t ULONG_PTR;
typedef int32_t INT32, *PINT32;
typedef void *WDFDEVICE, *WDFWORKITEM;
typedef void EVT_WDF_WORKITEM(WDFWORKITEM WorkItem);
// Mirrors WDK V1 ACPI argument union. Captured Chell uses 8 bytes in Data.
typedef struct {uint16_t Type, DataLength; union {ULONG Argument; UCHAR Data[1];};} ACPI_METHOD_ARGUMENT, *PACPI_METHOD_ARGUMENT;
typedef struct {ULONG Signature, Length, Count; ACPI_METHOD_ARGUMENT Argument[1];} ACPI_EVAL_OUTPUT_BUFFER, *PACPI_EVAL_OUTPUT_BUFFER;
'''

TESTS = r'''
static unsigned cases;
static NTSTATUS parse(uint16_t type, uint16_t length, uint64_t value,
                      size_t capacity, ULONG_PTR bytes, ULONG outputLength,
                      ULONG count, ULONG signature, ULONG expectedStage,
                      int expectedUid) {
    union {uint64_t alignment; unsigned char raw[128];} storage = {0};
    PACPI_EVAL_OUTPUT_BUFFER output = (void*)storage.raw;
    output->Signature=signature; output->Length=outputLength; output->Count=count;
    output->Argument[0].Type=type; output->Argument[0].DataLength=length;
    memcpy(storage.raw+16,&value,8);
    SSM4567_UID_DIAGNOSTIC diagnostic={0}; diagnostic.AcceptedUid=UINT32_MAX;
    INT32 uid=-1;
    NTSTATUS status=ParseDeviceUID(output,capacity,bytes,&uid,&diagnostic);
    assert(diagnostic.Stage==expectedStage);
    assert(diagnostic.RawLength==(ULONG)min(min(bytes,capacity),44));
    assert(!memcmp(diagnostic.Raw,storage.raw,diagnostic.RawLength));
    size_t valid=min(bytes,capacity);
    assert(diagnostic.ValidFields==(ULONG)((valid>=12?1:0)|(valid>=16?2:0)|(valid>=20?4:0)));
    if(expectedStage==100){assert(status==0);assert(uid==expectedUid);assert(diagnostic.AcceptedUid==(ULONG)uid);}
    else {assert(status==STATUS_ACPI_INVALID_DATA);assert(uid==-1);assert(diagnostic.AcceptedUid==UINT32_MAX);}
    cases++;
    return status;
}
#define GOOD 0x426f6541U
int main(void) {
    // Both legal ULONG and captured 8-byte integer forms, left/right UID.
    for(unsigned len=4;len<=8;len+=4){
        for(unsigned uid=0;uid<=1;uid++)parse(0,len,uid,44,16+len,16+len,1,GOOD,100,uid);
        parse(0,len,2,44,16+len,16+len,1,GOOD,38,-1);
        parse(0,len,UINT32_MAX,44,16+len,16+len,1,GOOD,38,-1);
    }
    parse(0,8,0x100000000ULL,44,24,24,1,GOOD,38,-1);
    parse(0,8,0x100000001ULL,44,24,24,1,GOOD,38,-1);
    parse(0,8,UINT64_MAX,44,24,24,1,GOOD,38,-1);
    // Every returned length, including truncated headers and excessive reports.
    for(unsigned bytes=0;bytes<=100;bytes++){
        ULONG stage=bytes<12?30:bytes>44?31:bytes<24?33:100;
        parse(0,8,1,44,bytes,24,1,GOOD,stage,stage==100?1:-1);
    }
    parse(0,4,0,44,20,20,1,0,32,-1);
    parse(0,4,0,44,20,21,1,GOOD,33,-1);
    parse(0,4,0,44,20,19,1,GOOD,34,-1);
    parse(0,4,0,44,20,20,0,GOOD,35,-1);
    parse(0,4,0,44,20,20,2,GOOD,35,-1);
    for(unsigned type=1;type<=5;type++)parse(type,4,0,44,20,20,1,GOOD,36,-1);
    for(unsigned len=0;len<=12;len++){
        if(len!=4 && len!=8)parse(0,len,0,44,32,32,1,GOOD,37,-1);
    }
    parse(0,8,1,44,24,20,1,GOOD,39,-1);
    parse(0,8,1,44,20,20,1,GOOD,39,-1);
    parse(0,8,1,20,20,20,1,GOOD,39,-1);
    // Captured actual bytes from Chell: right UID=1, Type=0, DataLength=8.
    unsigned char capture[]={0x41,0x65,0x6f,0x42,0x18,0,0,0,1,0,0,0,0,0,8,0,1,0,0,0,0,0,0,0};
    union {uint64_t alignment; unsigned char raw[44];} storage={0};
    memcpy(storage.raw,capture,sizeof(capture));
    SSM4567_UID_DIAGNOSTIC diagnostic={0}; INT32 uid=-1;
    assert(ParseDeviceUID((void*)storage.raw,44,sizeof(capture),&uid,&diagnostic)==0);
    assert(uid==1 && diagnostic.Stage==100);cases++;
    printf("PASS %u actual-parser host mock cases. NOT KMDF/SPB/hardware/audio validation.\n",cases);
    return 0;
}
'''


def main():
    compiler = os.environ.get('CC', 'gcc')
    if not shutil.which(compiler):
        raise SystemExit('Install GCC for host mocks (not the kernel build).')
    source = (ROOT / 'ssm4567/ssm4567.c').read_text(encoding='utf-8-sig')
    header = (ROOT / 'ssm4567/diagnostics.h').read_text(encoding='utf-8-sig')
    parser = extract_function(source, 'ParseDeviceUID')
    with tempfile.TemporaryDirectory(prefix='ssm4567-parser-') as temporary:
        folder = Path(temporary)
        test = folder / 'test.c'
        executable = folder / ('test.exe' if os.name == 'nt' else 'test')
        test.write_text(MOCK + '\n' + header + '\n' + parser + '\n' + TESTS, encoding='utf-8')
        subprocess.run([compiler, '-std=c11', '-Wall', '-Wextra', '-Werror',
                        str(test), '-o', str(executable)], check=True)
        subprocess.run([str(executable)], check=True)


if __name__ == '__main__':
    main()
