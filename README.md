# TwinkleCam for Windows

A native Windows 11 x64 live preview for the Chicony DC-2120 TwinkleCam Pro with the OmniVision OV518+ bridge (USB ID `05A9:A518`). Tested with an OV7620 sensor at 320 x 240 and approximately 30 fps. This build targets the OV518+ unit.

## Build and run

1. Install Visual Studio 2022 Community with Desktop development with C++ and the Windows SDK.
2. Run `compile.cmd` to build the preview. Run `compile.cmd bind-video.c` to build the optional binding helper.
3. In Device Manager, find the camera's video interface and copy **Device instance path** from the Details tab. The path must begin with `USB\VID_05A9&PID_A518&MI_00\`.
4. If the video interface has no driver, open an administrator terminal and run `bind-video.exe "<device instance path>"`. This assigns Microsoft's inbox WinUSB driver to the specified video interface. Review the current driver before using the helper. The microphone uses a separate USB audio interface.
5. Open `TwinkleCam.exe`. The console build command `compile.cmd camera.c /Fe:TwinkleCamTest.exe` also supports `TwinkleCamTest.exe --test` for a five-second capture check.

## Camera integration

The DirectShow source was tested with FFmpeg using live frames from the physical webcam. The project owner also confirmed that both TwinkleCam Pro video and the built-in USB microphone work in the Discord desktop app on Windows 11 x64. Close the standalone preview before opening Discord, then select **TwinkleCam Pro** under **Settings → Voice & Video → Camera**. Select the webcam microphone separately under **Input Device**.

To build DirectShow support, fetch the [Windows Classic Samples](https://github.com/microsoft/Windows-classic-samples/tree/434f6002bdf9cf9829406c3ff2b33387982d6168/Samples/Win7Samples/multimedia/directshow/baseclasses) at commit `434f6002bdf9cf9829406c3ff2b33387982d6168` into `.build/windows-samples`, run `build-native.cmd`, then build and run the registration metadata tool:

```bat
compile.cmd filter-metadata.cpp ole32.lib strmiids.lib
filter-metadata.exe
```

Run `register-camera.ps1` in 64-bit PowerShell to register the source for your user, or pass `-Remove` to remove it.

The experimental Windows Media Foundation source builds with `build-mf.cmd`. Its installation requires an administrator and registers a Windows software camera. End-to-end capture through this source has yet to be verified.

## License and attribution

This project is distributed under [GPL version 2](LICENSE). The bridge initialization comes from the [Linux v6.12 OV519 driver](https://github.com/torvalds/linux/blob/v6.12/drivers/media/usb/gspca/ov519.c), and the decoder comes from [v4l-utils 1.28.1](https://github.com/gjasny/v4l-utils/blob/v4l-utils-1.28.1/lib/libv4lconvert/ov518-decomp.c). The original notices are in the adapted files. The Media Foundation source adapts the GPL-2.0 LensLink camera source and follows the Microsoft Windows-Camera sample; see the [Microsoft license](LICENSE-Microsoft.txt).
