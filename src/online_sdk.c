/* what the network library of the SDK takes from the rest of the SDK and the game does not have. build.py gives it these under their own names */
extern volatile unsigned long *online_kernel_156;                       /* KeTickCount */
extern int dword_771368;                                                /* _tls_index, as in the game's GetLastError */

unsigned long __stdcall online_GetTickCount(void) { return *online_kernel_156; }

void __stdcall online_SetLastError(unsigned long error)
{
    __asm {
        cmp byte ptr fs:[24h], 2                                        /* not while an interrupt is handled */
        jae done
        mov eax, dword_771368
        mov ecx, fs:[4]
        mov eax, [ecx + eax * 4]
        mov ecx, error
        mov [eax + 4], ecx
    done:
    }
}

/* only for WSAWaitForMultipleEvents, which nobody calls */
unsigned long __stdcall online_WaitForMultipleObjectsEx(unsigned long count, void *handles, int all, unsigned long time, int alertable) { return 0xFFFFFFFF; }
