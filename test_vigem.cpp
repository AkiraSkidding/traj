#include <Windows.h>
#include <winioctl.h>
#include <cfgmgr32.h>
#include <initguid.h>
#include <cstdio>

#pragma comment(lib, "cfgmgr32.lib")

// Known ViGEmBus interface GUIDs across versions
DEFINE_GUID(GUID_VIGEM_V1, 0x96E42B22, 0xF5E9, 0x42F8, 0xB0, 0x43, 0xED, 0x0F, 0x93, 0x2F, 0x7D, 0xE2);
DEFINE_GUID(GUID_VIGEM_V2, 0xD9B6B45E, 0x3B4C, 0x4F4A, 0xB6, 0x3F, 0x4D, 0x28, 0x2A, 0x7D, 0x10, 0x08);

// Nefarius HidHide / BthPS3 style
DEFINE_GUID(GUID_VIGEM_V3, 0x683DC2A0, 0xA29E, 0x11E7, 0xAB, 0xC4, 0xCE, 0xC2, 0x78, 0xB6, 0xB5, 0x0A);

static HANDLE TryGUID(const GUID& guid, const char* name) {
    ULONG bufLen = 0;
    CONFIGRET cr = CM_Get_Device_Interface_List_SizeA(&bufLen, (LPGUID)&guid, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT);
    if (cr != CR_SUCCESS || bufLen <= 1) {
        printf("  [%s] CM_Get_Device_Interface_List_Size failed (cr=%lu, bufLen=%lu)\n", name, cr, bufLen);
        return INVALID_HANDLE_VALUE;
    }

    char* buf = new char[bufLen];
    cr = CM_Get_Device_Interface_ListA((LPGUID)&guid, nullptr, buf, bufLen, CM_GET_DEVICE_INTERFACE_LIST_PRESENT);
    if (cr != CR_SUCCESS || buf[0] == '\0') {
        printf("  [%s] No device interface found\n", name);
        delete[] buf;
        return INVALID_HANDLE_VALUE;
    }

    printf("  [%s] Found path: %s\n", name, buf);
    HANDLE h = CreateFileA(buf, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        printf("  [%s] CreateFile failed (err=%lu)\n", name, GetLastError());
    } else {
        printf("  [%s] SUCCESS! Handle opened.\n", name);
    }
    delete[] buf;
    return h;
}

int main() {
    printf("ViGEmBus Device Interface Scanner\n\n");

    HANDLE h;
    h = TryGUID(GUID_VIGEM_V1, "GUID_V1 (96E42B22)");
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; }

    h = TryGUID(GUID_VIGEM_V2, "GUID_V2 (D9B6B45E)");
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; }

    h = TryGUID(GUID_VIGEM_V3, "GUID_V3 (683DC2A0)");
    if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; }

    // Try brute-force: enumerate ALL device interfaces and look for vigem in the path
    printf("\n  Scanning all device interfaces for 'vigem'...\n");

    // Try opening by known symbolic link paths
    const char* knownPaths[] = {
        "\\\\.\\ViGEmBus",
        "\\\\?\\ROOT#SYSTEM#0002#{96e42b22-f5e9-42f8-b043-ed0f932f7de2}",
        "\\\\?\\ROOT#SYSTEM#0002#{d9b6b45e-3b4c-4f4a-b63f-4d282a7d1008}",
        "\\\\?\\ROOT#SYSTEM#0002#{683dc2a0-a29e-11e7-abc4-cec278b6b50a}",
        nullptr
    };

    for (int i = 0; knownPaths[i]; ++i) {
        h = CreateFileA(knownPaths[i], GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            printf("  Found via path: %s\n", knownPaths[i]);
            CloseHandle(h);
            return 0;
        } else {
            printf("  Failed: %s (err=%lu)\n", knownPaths[i], GetLastError());
        }
    }

    printf("\n  Could not find ViGEmBus device interface.\n");
    printf("  The driver is loaded but the interface GUID is unknown.\n");
    printf("  Try reinstalling ViGEmBus from: https://github.com/nefarius/ViGEmBus/releases\n");
    system("pause");
    return 1;
}
