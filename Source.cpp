#include <ntifs.h>
#include <ntddk.h>
#include <aux_klib.h>
#include <stdarg.h>

PVOID GetModuleBase(const char* moduleName);
PVOID FindPatternImage(PVOID base, const unsigned char* pattern, const char* mask, SIZE_T length);
void DebugPrint(const char* format, ...);

typedef struct _SYSTEM_MODULE_ENTRY {
    HANDLE Section; PVOID MappedBase; PVOID ImageBase;
    ULONG ImageSize; ULONG Flags; USHORT LoadOrderIndex;
    USHORT InitOrderIndex; USHORT LoadCount; USHORT OffsetToFileName;
    UCHAR FullPathName[256];
} SYSTEM_MODULE_ENTRY, *PSYSTEM_MODULE_ENTRY;
typedef struct _SYSTEM_MODULE_INFORMATION {
    ULONG Count; SYSTEM_MODULE_ENTRY Module[1];
} SYSTEM_MODULE_INFORMATION, *PSYSTEM_MODULE_INFORMATION;

extern "C" NTSTATUS ZwQuerySystemInformation(ULONG SystemInformationClass, PVOID SystemInformation, ULONG SystemInformationLength, PULONG ReturnLength);

KEVENT g_StopEvent;
PETHREAD g_WorkerThreadObject = NULL;

#include "NvHelper.h"

PVOID GetModuleBase(const char* moduleName)
{
    ULONG size = 0;
    NTSTATUS status = ZwQuerySystemInformation(11, NULL, 0, &size);
    if (status != STATUS_INFO_LENGTH_MISMATCH) return NULL;
    PSYSTEM_MODULE_INFORMATION modules = (PSYSTEM_MODULE_INFORMATION)ExAllocatePoolWithTag(NonPagedPool, size, 'moDg');
    if (!modules) return NULL;
    status = ZwQuerySystemInformation(11, modules, size, &size);
    PVOID base = NULL;
    if (NT_SUCCESS(status)) {
        for (ULONG i = 0; i < modules->Count; i++) {
            char* name = (char*)modules->Module[i].FullPathName + modules->Module[i].OffsetToFileName;
            if (strstr(name, moduleName) || strstr(name, "NVLDDMKM.SYS")) {
                base = modules->Module[i].ImageBase;
                break;
            }
        }
    }
    ExFreePoolWithTag(modules, 'moDg');
    return base;
}

PVOID FindPatternImage(PVOID base, const unsigned char* pattern, const char* mask, SIZE_T length)
{
    PIMAGE_DOS_HEADER dosHeader = (PIMAGE_DOS_HEADER)base;
    if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    PIMAGE_NT_HEADERS ntHeaders = (PIMAGE_NT_HEADERS)((PUCHAR)base + dosHeader->e_lfanew);
    if (ntHeaders->Signature != IMAGE_NT_SIGNATURE) return NULL;
    PIMAGE_SECTION_HEADER section = IMAGE_FIRST_SECTION(ntHeaders);
    for (USHORT i = 0; i < ntHeaders->FileHeader.NumberOfSections; i++) {
        if (!(section[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        PUCHAR start = (PUCHAR)base + section[i].VirtualAddress;
        SIZE_T size = section[i].Misc.VirtualSize;
        if (size < length) continue;
        for (SIZE_T j = 0; j < size - length; j++) {
            BOOLEAN found = TRUE;
            __try {
                for (SIZE_T k = 0; k < length; k++) {
                    if (mask[k] != '?' && pattern[k] != (unsigned char)start[j + k]) { found = FALSE; break; }
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) { found = FALSE; j += 0xFFF; }
            if (found) return &start[j];
        }
    }
    return NULL;
}

void DebugPrint(const char* format, ...)
{
    va_list args; va_start(args, format);
    vDbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL, format, args); 
    va_end(args);
}

VOID WorkerThread(PVOID Context)
{
    UNREFERENCED_PARAMETER(Context);
    LARGE_INTEGER timeout;
    timeout.QuadPart = -10000000; // 1 segundo

    DebugPrint("[NvExt] WorkerThread started. Waiting for nvlddmkm.sys...\n");

    for (int i = 0; i < 60; i++)
    {
        if (KeWaitForSingleObject(&g_StopEvent, Executive, KernelMode, FALSE, &timeout) == STATUS_SUCCESS) {
            DebugPrint("[NvExt] Stop signal received.\n");
            break;
        }

        if (GetModuleBase("nvlddmkm.sys") != NULL)
        {
            // Intentamos modificar el UUID
            DebugPrint("[NvExt] nvlddmkm.sys found! Attempting UpdateUuid (Attempt %d)...\n", i+1);
            NTSTATUS status = NvDrv::UpdateUuid();
            
            if (NT_SUCCESS(status)) {
                DebugPrint("[NvExt] SUCCESS! UUID modified. Exiting thread.\n");
                break; // Si tiene exito, salimos del bucle
            } else {
                DebugPrint("[NvExt] Failed. GPU not ready yet. Retrying in 1s...\n");
                // Si falla, NO hacemos break. El bucle vuelve a empezar y espera 1 segundo mas.
            }
        }
    }

    DebugPrint("[NvExt] WorkerThread finished.\n");
    PsTerminateSystemThread(STATUS_SUCCESS);
}

void DriverUnload(PDRIVER_OBJECT pDriverObject)
{
    UNREFERENCED_PARAMETER(pDriverObject);
    DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL, "[NvExt] Driver unloaded.\n");
    KeSetEvent(&g_StopEvent, IO_NO_INCREMENT, FALSE);
    if (g_WorkerThreadObject != NULL) {
        KeWaitForSingleObject(g_WorkerThreadObject, Executive, KernelMode, FALSE, NULL);
        ObDereferenceObject(g_WorkerThreadObject);
        g_WorkerThreadObject = NULL;
    }
}

extern "C" NTSTATUS DriverEntry(PDRIVER_OBJECT pDriverObject, PUNICODE_STRING pRegistryPath)
{
    UNREFERENCED_PARAMETER(pRegistryPath);
    pDriverObject->DriverUnload = DriverUnload;
    DbgPrintEx(DPFLTR_IHVDRIVER_ID, DPFLTR_ERROR_LEVEL, "[NvExt] Driver initialized via BootBypass.\n");
    KeInitializeEvent(&g_StopEvent, NotificationEvent, FALSE);
    HANDLE threadHandle;
    if (NT_SUCCESS(PsCreateSystemThread(&threadHandle, THREAD_ALL_ACCESS, NULL, NULL, NULL, (PKSTART_ROUTINE)WorkerThread, NULL))) {
        ObReferenceObjectByHandle(threadHandle, THREAD_ALL_ACCESS, NULL, KernelMode, (PVOID*)&g_WorkerThreadObject, NULL);
        ZwClose(threadHandle);
    }
    return STATUS_SUCCESS;
}