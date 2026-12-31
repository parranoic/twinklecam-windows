#define UNICODE
#define _UNICODE
#include <windows.h>
#include <setupapi.h>
#include <newdev.h>
#include <stdio.h>
#include <wchar.h>
#pragma comment(lib,"setupapi")
#pragma comment(lib,"newdev")
#pragma comment(lib,"advapi32")
#define CHECK(x) if (!(x)) { fwprintf(stderr,L"Line %d: Windows error 0x%08lx\n",__LINE__,GetLastError()); return 1; }
int wmain(int argc, wchar_t **argv) {
    const wchar_t prefix[]=L"USB\\VID_05A9&PID_A518&MI_00\\";
    if (argc != 2 || _wcsnicmp(argv[1],prefix,_countof(prefix)-1) ||
        !argv[1][_countof(prefix)-1]) {
        fwprintf(stderr,L"Usage: bind-video.exe <OV518+ MI_00 instance ID>\n");
        return 2;
    }
    const wchar_t *id=argv[1];
    FILE *logfile;
    if (freopen_s(&logfile,"bind-video.log","w",stderr)) return 1;
    const wchar_t guid[]=L"{89A73594-264C-4D16-9062-D86081B290B5}\0";
    HDEVINFO devices=SetupDiCreateDeviceInfoList(NULL,NULL);
    SP_DEVINFO_DATA dev={sizeof(dev)};
    CHECK(SetupDiOpenDeviceInfo(devices,id,NULL,0,&dev));
    SP_DEVINSTALL_PARAMS params={sizeof(params)};
    CHECK(SetupDiGetDeviceInstallParams(devices,&dev,&params));
    params.FlagsEx |= DI_FLAGSEX_ALLOWEXCLUDEDDRVS;
    params.Flags |= DI_ENUMSINGLEINF | DI_QUIETINSTALL;
    CHECK(GetWindowsDirectory(params.DriverPath,MAX_PATH));
    wcscat_s(params.DriverPath,MAX_PATH,L"\\INF\\winusb.inf");
    CHECK(SetupDiSetDeviceInstallParams(devices,&dev,&params));
    const GUID usbDeviceClass={0x88bae032,0x5a81,0x49f0,{0xbc,0x3d,0xa4,0xff,0x13,0x82,0x16,0xd6}};
    dev.ClassGuid=usbDeviceClass;
    CHECK(SetupDiBuildDriverInfoList(devices,&dev,SPDIT_CLASSDRIVER));
    SP_DRVINFO_DATA driver={sizeof(driver)};
    for(DWORD i=0; ;i++) {
        CHECK(SetupDiEnumDriverInfo(devices,&dev,SPDIT_CLASSDRIVER,i,&driver));
        BYTE buf[8192]={0};
        PSP_DRVINFO_DETAIL_DATA detail=(PSP_DRVINFO_DETAIL_DATA)buf;
        detail->cbSize=sizeof(*detail);
        CHECK(SetupDiGetDriverInfoDetail(devices,&dev,&driver,detail,sizeof(buf),NULL));
        fwprintf(stderr,L"Candidate %ls, %ls\n",detail->SectionName,detail->HardwareID);
        if (!_wcsicmp(detail->HardwareID,L"USB\\MS_COMP_WINUSB") && !_wcsicmp(detail->SectionName,L"WINUSB")) break;
    }
    HKEY key=SetupDiOpenDevRegKey(devices,&dev,DICS_FLAG_GLOBAL,0,DIREG_DEV,KEY_SET_VALUE);
    CHECK(key!=INVALID_HANDLE_VALUE);
    LSTATUS result=RegSetValueEx(key,L"DeviceInterfaceGUIDs",0,REG_MULTI_SZ,(const BYTE*)guid,sizeof(guid));
    RegCloseKey(key);
    if(result!=ERROR_SUCCESS) return (int)result;
    BOOL reboot=FALSE;
    CHECK(DiInstallDevice(NULL,devices,&dev,&driver,0,&reboot));
    wprintf(L"WinUSB installed for %ls. Restart required: %d\n",id,reboot);
    SetupDiDestroyDeviceInfoList(devices);
    return 0;
}
