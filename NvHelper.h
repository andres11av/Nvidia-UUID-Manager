#pragma once
#include <ntifs.h>
#include <wdm.h>

typedef unsigned long long uint64_t;
typedef unsigned int       uint32_t;
typedef unsigned char      uint8_t; 
typedef long long          int64_t;

namespace NvDrv {
	NTSTATUS UpdateUuid()
	{
		uint64_t nvlddmkm_base = (uint64_t)GetModuleBase("nvlddmkm.sys");
		if (!nvlddmkm_base) return STATUS_UNSUCCESSFUL;
		
		static const uint8_t pattern[] = { 
            0xE8, 0x00, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD8, 0x48, 0x85, 0xC0, 
            0x0F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x44, 0x8B, 0x80, 0x00, 0x00, 
            0x00, 0x00, 0x48, 0x8D, 0x15 
        };
		static const char mask[] = "x????xxxxxxxx????xxx????xxx";
		
		uint64_t found = (uint64_t)FindPatternImage((PVOID)nvlddmkm_base, pattern, mask, sizeof(pattern));
		if (!found) return STATUS_UNSUCCESSFUL;

		uint64_t target_func = 0;
		__try { target_func = found + (int64_t)(*(int*)(found + 1)) + 5; }
		__except (EXCEPTION_EXECUTE_HANDLER) { return STATUS_UNSUCCESSFUL; }
		
		uint64_t(*result)(int) = (uint64_t(*) (int)) (target_func);

		for (int i = 0; i < 32; i++)
		{
			uint64_t ProbedGPU = 0;
			__try { ProbedGPU = result(i); }
			__except (EXCEPTION_EXECUTE_HANDLER) { break; }

			if (!ProbedGPU) continue;
			
			uint8_t target_uuid[] = { 0x8A, 0x3F, 0x21, 0xBC }; 
			
            // AMPLIADO A 0x40000 (256KB) POR SI EL UUID ESTA MAS LEJOS
			for (int offset = 0; offset < 0x40000; offset++) {
				__try {
					uint8_t* addr = (uint8_t*)(ProbedGPU + offset);
					if (addr[0] == target_uuid[0] && addr[1] == target_uuid[1] && 
						addr[2] == target_uuid[2] && addr[3] == target_uuid[3]) {
						
						DebugPrint("[NvExt] UUID found at offset: 0x%X\n", offset);
						GUID seedGuid;
						ExUuidCreate(&seedGuid);
						uint8_t* seed = (uint8_t*)&seedGuid;
						
						for (int b = 0; b < 16; b++) {
							uint8_t randomVal = seed[b];
							if (randomVal % 3 == 0) addr[b] += 1; 
							else if (randomVal % 3 == 1) addr[b] -= 1;
						}
						DebugPrint("[NvExt] UUID Updated Successfully!\n");
						return STATUS_SUCCESS;
					}
				}
				__except (EXCEPTION_EXECUTE_HANDLER) { break; }
			}
		}
		return STATUS_UNSUCCESSFUL;
	}
}
