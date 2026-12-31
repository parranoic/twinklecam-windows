# TwinkleCam for Windows 11 x64

## Quick setup

1. Extract the entire ZIP into a folder, then plug in your OV518+ TwinkleCam Pro (USB ID 05A9:A518).
2. If you already set up WinUSB for this release or the source build, open **TwinkleCam.exe** and skip to step 5 for Discord.
3. Otherwise, open **Device Manager** and find the **USB Camera** entry with a missing driver. Open **Properties → Details → Device instance path**. Copy the full value. It must start with `USB\VID_05A9&PID_A518&MI_00\`.
4. Open **Windows Terminal as administrator**, change to the extracted folder, and run the command below with your copied value. This assigns Microsoft's built-in WinUSB driver to the video interface. Then double-click **TwinkleCam.exe**. The expected preview is 320 × 240.

   ```powershell
   .\bind-video.exe 'PASTE THE FULL DEVICE INSTANCE PATH HERE'
   ```

5. **Optional Discord setup.** Close the standalone preview and fully quit Discord. In a regular 64-bit PowerShell window opened in the extracted folder, run `.\register-camera.ps1`. Reopen Discord and select **TwinkleCam Pro** under **Settings → Voice & Video → Camera**. Select the webcam's USB microphone separately under **Input Device**. To remove the Discord camera registration, run `.\register-camera.ps1 -Remove`.

The ready-to-run preview and helper are unsigned. The USB driver they use is Microsoft's built-in WinUSB driver. If the binding helper fails after accepting the instance path, look for `bind-video.log` in the extracted folder.

## AI disclosure

This project was developed with AI assistance using OpenAI Codex. The preview was tested on a physical TwinkleCam Pro with an OV518+ bridge and OV7620 sensor. The project owner confirmed camera and microphone operation in Discord. Other hardware revisions have limited testing.

See [license and contributor credits](https://github.com/parranoic/twinklecam-windows#license-and-credits).
