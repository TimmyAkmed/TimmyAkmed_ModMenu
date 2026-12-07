.intel_syntax noprefix
.data
.globl winmm_real
winmm_real:
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
    .quad 0
.text
.globl CloseDriver
CloseDriver:
    jmp QWORD PTR [rip + winmm_real + 0]
.globl DefDriverProc
DefDriverProc:
    jmp QWORD PTR [rip + winmm_real + 8]
.globl DriverCallback
DriverCallback:
    jmp QWORD PTR [rip + winmm_real + 16]
.globl DrvGetModuleHandle
DrvGetModuleHandle:
    jmp QWORD PTR [rip + winmm_real + 24]
.globl GetDriverModuleHandle
GetDriverModuleHandle:
    jmp QWORD PTR [rip + winmm_real + 32]
.globl MigrateAllDrivers
MigrateAllDrivers:
    jmp QWORD PTR [rip + winmm_real + 40]
.globl MigrateSoundEvents
MigrateSoundEvents:
    jmp QWORD PTR [rip + winmm_real + 48]
.globl NotifyCallbackData
NotifyCallbackData:
    jmp QWORD PTR [rip + winmm_real + 56]
.globl OpenDriver
OpenDriver:
    jmp QWORD PTR [rip + winmm_real + 64]
.globl PlaySound
PlaySound:
    jmp QWORD PTR [rip + winmm_real + 72]
.globl PlaySoundA
PlaySoundA:
    jmp QWORD PTR [rip + winmm_real + 80]
.globl PlaySoundW
PlaySoundW:
    jmp QWORD PTR [rip + winmm_real + 88]
.globl SendDriverMessage
SendDriverMessage:
    jmp QWORD PTR [rip + winmm_real + 96]
.globl WOW32DriverCallback
WOW32DriverCallback:
    jmp QWORD PTR [rip + winmm_real + 104]
.globl WOW32ResolveMultiMediaHandle
WOW32ResolveMultiMediaHandle:
    jmp QWORD PTR [rip + winmm_real + 112]
.globl WOWAppExit
WOWAppExit:
    jmp QWORD PTR [rip + winmm_real + 120]
.globl WinmmLogoff
WinmmLogoff:
    jmp QWORD PTR [rip + winmm_real + 128]
.globl WinmmLogon
WinmmLogon:
    jmp QWORD PTR [rip + winmm_real + 136]
.globl aux32Message
aux32Message:
    jmp QWORD PTR [rip + winmm_real + 144]
.globl auxGetDevCapsA
auxGetDevCapsA:
    jmp QWORD PTR [rip + winmm_real + 152]
.globl auxGetDevCapsW
auxGetDevCapsW:
    jmp QWORD PTR [rip + winmm_real + 160]
.globl auxGetNumDevs
auxGetNumDevs:
    jmp QWORD PTR [rip + winmm_real + 168]
.globl auxGetVolume
auxGetVolume:
    jmp QWORD PTR [rip + winmm_real + 176]
.globl auxOutMessage
auxOutMessage:
    jmp QWORD PTR [rip + winmm_real + 184]
.globl auxSetVolume
auxSetVolume:
    jmp QWORD PTR [rip + winmm_real + 192]
.globl gfxAddGfx
gfxAddGfx:
    jmp QWORD PTR [rip + winmm_real + 200]
.globl gfxBatchChange
gfxBatchChange:
    jmp QWORD PTR [rip + winmm_real + 208]
.globl gfxCreateGfxFactoriesList
gfxCreateGfxFactoriesList:
    jmp QWORD PTR [rip + winmm_real + 216]
.globl gfxCreateZoneFactoriesList
gfxCreateZoneFactoriesList:
    jmp QWORD PTR [rip + winmm_real + 224]
.globl gfxDestroyDeviceInterfaceList
gfxDestroyDeviceInterfaceList:
    jmp QWORD PTR [rip + winmm_real + 232]
.globl gfxEnumerateGfxs
gfxEnumerateGfxs:
    jmp QWORD PTR [rip + winmm_real + 240]
.globl gfxLogoff
gfxLogoff:
    jmp QWORD PTR [rip + winmm_real + 248]
.globl gfxLogon
gfxLogon:
    jmp QWORD PTR [rip + winmm_real + 256]
.globl gfxModifyGfx
gfxModifyGfx:
    jmp QWORD PTR [rip + winmm_real + 264]
.globl gfxOpenGfx
gfxOpenGfx:
    jmp QWORD PTR [rip + winmm_real + 272]
.globl gfxRemoveGfx
gfxRemoveGfx:
    jmp QWORD PTR [rip + winmm_real + 280]
.globl joy32Message
joy32Message:
    jmp QWORD PTR [rip + winmm_real + 288]
.globl joyConfigChanged
joyConfigChanged:
    jmp QWORD PTR [rip + winmm_real + 296]
.globl joyGetDevCapsA
joyGetDevCapsA:
    jmp QWORD PTR [rip + winmm_real + 304]
.globl joyGetDevCapsW
joyGetDevCapsW:
    jmp QWORD PTR [rip + winmm_real + 312]
.globl joyGetNumDevs
joyGetNumDevs:
    jmp QWORD PTR [rip + winmm_real + 320]
.globl joyGetPos
joyGetPos:
    jmp QWORD PTR [rip + winmm_real + 328]
.globl joyGetPosEx
joyGetPosEx:
    jmp QWORD PTR [rip + winmm_real + 336]
.globl joyGetThreshold
joyGetThreshold:
    jmp QWORD PTR [rip + winmm_real + 344]
.globl joyReleaseCapture
joyReleaseCapture:
    jmp QWORD PTR [rip + winmm_real + 352]
.globl joySetCapture
joySetCapture:
    jmp QWORD PTR [rip + winmm_real + 360]
.globl joySetThreshold
joySetThreshold:
    jmp QWORD PTR [rip + winmm_real + 368]
.globl mci32Message
mci32Message:
    jmp QWORD PTR [rip + winmm_real + 376]
.globl mciDriverNotify
mciDriverNotify:
    jmp QWORD PTR [rip + winmm_real + 384]
.globl mciDriverYield
mciDriverYield:
    jmp QWORD PTR [rip + winmm_real + 392]
.globl mciExecute
mciExecute:
    jmp QWORD PTR [rip + winmm_real + 400]
.globl mciFreeCommandResource
mciFreeCommandResource:
    jmp QWORD PTR [rip + winmm_real + 408]
.globl mciGetCreatorTask
mciGetCreatorTask:
    jmp QWORD PTR [rip + winmm_real + 416]
.globl mciGetDeviceIDA
mciGetDeviceIDA:
    jmp QWORD PTR [rip + winmm_real + 424]
.globl mciGetDeviceIDFromElementIDA
mciGetDeviceIDFromElementIDA:
    jmp QWORD PTR [rip + winmm_real + 432]
.globl mciGetDeviceIDFromElementIDW
mciGetDeviceIDFromElementIDW:
    jmp QWORD PTR [rip + winmm_real + 440]
.globl mciGetDeviceIDW
mciGetDeviceIDW:
    jmp QWORD PTR [rip + winmm_real + 448]
.globl mciGetDriverData
mciGetDriverData:
    jmp QWORD PTR [rip + winmm_real + 456]
.globl mciGetErrorStringA
mciGetErrorStringA:
    jmp QWORD PTR [rip + winmm_real + 464]
.globl mciGetErrorStringW
mciGetErrorStringW:
    jmp QWORD PTR [rip + winmm_real + 472]
.globl mciGetYieldProc
mciGetYieldProc:
    jmp QWORD PTR [rip + winmm_real + 480]
.globl mciLoadCommandResource
mciLoadCommandResource:
    jmp QWORD PTR [rip + winmm_real + 488]
.globl mciSendCommandA
mciSendCommandA:
    jmp QWORD PTR [rip + winmm_real + 496]
.globl mciSendCommandW
mciSendCommandW:
    jmp QWORD PTR [rip + winmm_real + 504]
.globl mciSendStringA
mciSendStringA:
    jmp QWORD PTR [rip + winmm_real + 512]
.globl mciSendStringW
mciSendStringW:
    jmp QWORD PTR [rip + winmm_real + 520]
.globl mciSetDriverData
mciSetDriverData:
    jmp QWORD PTR [rip + winmm_real + 528]
.globl mciSetYieldProc
mciSetYieldProc:
    jmp QWORD PTR [rip + winmm_real + 536]
.globl mid32Message
mid32Message:
    jmp QWORD PTR [rip + winmm_real + 544]
.globl midiConnect
midiConnect:
    jmp QWORD PTR [rip + winmm_real + 552]
.globl midiDisconnect
midiDisconnect:
    jmp QWORD PTR [rip + winmm_real + 560]
.globl midiInAddBuffer
midiInAddBuffer:
    jmp QWORD PTR [rip + winmm_real + 568]
.globl midiInClose
midiInClose:
    jmp QWORD PTR [rip + winmm_real + 576]
.globl midiInGetDevCapsA
midiInGetDevCapsA:
    jmp QWORD PTR [rip + winmm_real + 584]
.globl midiInGetDevCapsW
midiInGetDevCapsW:
    jmp QWORD PTR [rip + winmm_real + 592]
.globl midiInGetErrorTextA
midiInGetErrorTextA:
    jmp QWORD PTR [rip + winmm_real + 600]
.globl midiInGetErrorTextW
midiInGetErrorTextW:
    jmp QWORD PTR [rip + winmm_real + 608]
.globl midiInGetID
midiInGetID:
    jmp QWORD PTR [rip + winmm_real + 616]
.globl midiInGetNumDevs
midiInGetNumDevs:
    jmp QWORD PTR [rip + winmm_real + 624]
.globl midiInMessage
midiInMessage:
    jmp QWORD PTR [rip + winmm_real + 632]
.globl midiInOpen
midiInOpen:
    jmp QWORD PTR [rip + winmm_real + 640]
.globl midiInPrepareHeader
midiInPrepareHeader:
    jmp QWORD PTR [rip + winmm_real + 648]
.globl midiInReset
midiInReset:
    jmp QWORD PTR [rip + winmm_real + 656]
.globl midiInStart
midiInStart:
    jmp QWORD PTR [rip + winmm_real + 664]
.globl midiInStop
midiInStop:
    jmp QWORD PTR [rip + winmm_real + 672]
.globl midiInUnprepareHeader
midiInUnprepareHeader:
    jmp QWORD PTR [rip + winmm_real + 680]
.globl midiOutCacheDrumPatches
midiOutCacheDrumPatches:
    jmp QWORD PTR [rip + winmm_real + 688]
.globl midiOutCachePatches
midiOutCachePatches:
    jmp QWORD PTR [rip + winmm_real + 696]
.globl midiOutClose
midiOutClose:
    jmp QWORD PTR [rip + winmm_real + 704]
.globl midiOutGetDevCapsA
midiOutGetDevCapsA:
    jmp QWORD PTR [rip + winmm_real + 712]
.globl midiOutGetDevCapsW
midiOutGetDevCapsW:
    jmp QWORD PTR [rip + winmm_real + 720]
.globl midiOutGetErrorTextA
midiOutGetErrorTextA:
    jmp QWORD PTR [rip + winmm_real + 728]
.globl midiOutGetErrorTextW
midiOutGetErrorTextW:
    jmp QWORD PTR [rip + winmm_real + 736]
.globl midiOutGetID
midiOutGetID:
    jmp QWORD PTR [rip + winmm_real + 744]
.globl midiOutGetNumDevs
midiOutGetNumDevs:
    jmp QWORD PTR [rip + winmm_real + 752]
.globl midiOutGetVolume
midiOutGetVolume:
    jmp QWORD PTR [rip + winmm_real + 760]
.globl midiOutLongMsg
midiOutLongMsg:
    jmp QWORD PTR [rip + winmm_real + 768]
.globl midiOutMessage
midiOutMessage:
    jmp QWORD PTR [rip + winmm_real + 776]
.globl midiOutOpen
midiOutOpen:
    jmp QWORD PTR [rip + winmm_real + 784]
.globl midiOutPrepareHeader
midiOutPrepareHeader:
    jmp QWORD PTR [rip + winmm_real + 792]
.globl midiOutReset
midiOutReset:
    jmp QWORD PTR [rip + winmm_real + 800]
.globl midiOutSetVolume
midiOutSetVolume:
    jmp QWORD PTR [rip + winmm_real + 808]
.globl midiOutShortMsg
midiOutShortMsg:
    jmp QWORD PTR [rip + winmm_real + 816]
.globl midiOutUnprepareHeader
midiOutUnprepareHeader:
    jmp QWORD PTR [rip + winmm_real + 824]
.globl midiStreamClose
midiStreamClose:
    jmp QWORD PTR [rip + winmm_real + 832]
.globl midiStreamOpen
midiStreamOpen:
    jmp QWORD PTR [rip + winmm_real + 840]
.globl midiStreamOut
midiStreamOut:
    jmp QWORD PTR [rip + winmm_real + 848]
.globl midiStreamPause
midiStreamPause:
    jmp QWORD PTR [rip + winmm_real + 856]
.globl midiStreamPosition
midiStreamPosition:
    jmp QWORD PTR [rip + winmm_real + 864]
.globl midiStreamProperty
midiStreamProperty:
    jmp QWORD PTR [rip + winmm_real + 872]
.globl midiStreamRestart
midiStreamRestart:
    jmp QWORD PTR [rip + winmm_real + 880]
.globl midiStreamStop
midiStreamStop:
    jmp QWORD PTR [rip + winmm_real + 888]
.globl mixerClose
mixerClose:
    jmp QWORD PTR [rip + winmm_real + 896]
.globl mixerGetControlDetailsA
mixerGetControlDetailsA:
    jmp QWORD PTR [rip + winmm_real + 904]
.globl mixerGetControlDetailsW
mixerGetControlDetailsW:
    jmp QWORD PTR [rip + winmm_real + 912]
.globl mixerGetDevCapsA
mixerGetDevCapsA:
    jmp QWORD PTR [rip + winmm_real + 920]
.globl mixerGetDevCapsW
mixerGetDevCapsW:
    jmp QWORD PTR [rip + winmm_real + 928]
.globl mixerGetID
mixerGetID:
    jmp QWORD PTR [rip + winmm_real + 936]
.globl mixerGetLineControlsA
mixerGetLineControlsA:
    jmp QWORD PTR [rip + winmm_real + 944]
.globl mixerGetLineControlsW
mixerGetLineControlsW:
    jmp QWORD PTR [rip + winmm_real + 952]
.globl mixerGetLineInfoA
mixerGetLineInfoA:
    jmp QWORD PTR [rip + winmm_real + 960]
.globl mixerGetLineInfoW
mixerGetLineInfoW:
    jmp QWORD PTR [rip + winmm_real + 968]
.globl mixerGetNumDevs
mixerGetNumDevs:
    jmp QWORD PTR [rip + winmm_real + 976]
.globl mixerMessage
mixerMessage:
    jmp QWORD PTR [rip + winmm_real + 984]
.globl mixerOpen
mixerOpen:
    jmp QWORD PTR [rip + winmm_real + 992]
.globl mixerSetControlDetails
mixerSetControlDetails:
    jmp QWORD PTR [rip + winmm_real + 1000]
.globl mmDrvInstall
mmDrvInstall:
    jmp QWORD PTR [rip + winmm_real + 1008]
.globl mmGetCurrentTask
mmGetCurrentTask:
    jmp QWORD PTR [rip + winmm_real + 1016]
.globl mmTaskBlock
mmTaskBlock:
    jmp QWORD PTR [rip + winmm_real + 1024]
.globl mmTaskCreate
mmTaskCreate:
    jmp QWORD PTR [rip + winmm_real + 1032]
.globl mmTaskSignal
mmTaskSignal:
    jmp QWORD PTR [rip + winmm_real + 1040]
.globl mmTaskYield
mmTaskYield:
    jmp QWORD PTR [rip + winmm_real + 1048]
.globl mmioAdvance
mmioAdvance:
    jmp QWORD PTR [rip + winmm_real + 1056]
.globl mmioAscend
mmioAscend:
    jmp QWORD PTR [rip + winmm_real + 1064]
.globl mmioClose
mmioClose:
    jmp QWORD PTR [rip + winmm_real + 1072]
.globl mmioCreateChunk
mmioCreateChunk:
    jmp QWORD PTR [rip + winmm_real + 1080]
.globl mmioDescend
mmioDescend:
    jmp QWORD PTR [rip + winmm_real + 1088]
.globl mmioFlush
mmioFlush:
    jmp QWORD PTR [rip + winmm_real + 1096]
.globl mmioGetInfo
mmioGetInfo:
    jmp QWORD PTR [rip + winmm_real + 1104]
.globl mmioInstallIOProcA
mmioInstallIOProcA:
    jmp QWORD PTR [rip + winmm_real + 1112]
.globl mmioInstallIOProcW
mmioInstallIOProcW:
    jmp QWORD PTR [rip + winmm_real + 1120]
.globl mmioOpenA
mmioOpenA:
    jmp QWORD PTR [rip + winmm_real + 1128]
.globl mmioOpenW
mmioOpenW:
    jmp QWORD PTR [rip + winmm_real + 1136]
.globl mmioRead
mmioRead:
    jmp QWORD PTR [rip + winmm_real + 1144]
.globl mmioRenameA
mmioRenameA:
    jmp QWORD PTR [rip + winmm_real + 1152]
.globl mmioRenameW
mmioRenameW:
    jmp QWORD PTR [rip + winmm_real + 1160]
.globl mmioSeek
mmioSeek:
    jmp QWORD PTR [rip + winmm_real + 1168]
.globl mmioSendMessage
mmioSendMessage:
    jmp QWORD PTR [rip + winmm_real + 1176]
.globl mmioSetBuffer
mmioSetBuffer:
    jmp QWORD PTR [rip + winmm_real + 1184]
.globl mmioSetInfo
mmioSetInfo:
    jmp QWORD PTR [rip + winmm_real + 1192]
.globl mmioStringToFOURCCA
mmioStringToFOURCCA:
    jmp QWORD PTR [rip + winmm_real + 1200]
.globl mmioStringToFOURCCW
mmioStringToFOURCCW:
    jmp QWORD PTR [rip + winmm_real + 1208]
.globl mmioWrite
mmioWrite:
    jmp QWORD PTR [rip + winmm_real + 1216]
.globl mmsystemGetVersion
mmsystemGetVersion:
    jmp QWORD PTR [rip + winmm_real + 1224]
.globl mod32Message
mod32Message:
    jmp QWORD PTR [rip + winmm_real + 1232]
.globl mxd32Message
mxd32Message:
    jmp QWORD PTR [rip + winmm_real + 1240]
.globl sndPlaySoundA
sndPlaySoundA:
    jmp QWORD PTR [rip + winmm_real + 1248]
.globl sndPlaySoundW
sndPlaySoundW:
    jmp QWORD PTR [rip + winmm_real + 1256]
.globl tid32Message
tid32Message:
    jmp QWORD PTR [rip + winmm_real + 1264]
.globl timeBeginPeriod
timeBeginPeriod:
    jmp QWORD PTR [rip + winmm_real + 1272]
.globl timeEndPeriod
timeEndPeriod:
    jmp QWORD PTR [rip + winmm_real + 1280]
.globl timeGetDevCaps
timeGetDevCaps:
    jmp QWORD PTR [rip + winmm_real + 1288]
.globl timeGetSystemTime
timeGetSystemTime:
    jmp QWORD PTR [rip + winmm_real + 1296]
.globl timeGetTime
timeGetTime:
    jmp QWORD PTR [rip + winmm_real + 1304]
.globl timeKillEvent
timeKillEvent:
    jmp QWORD PTR [rip + winmm_real + 1312]
.globl timeSetEvent
timeSetEvent:
    jmp QWORD PTR [rip + winmm_real + 1320]
.globl waveInAddBuffer
waveInAddBuffer:
    jmp QWORD PTR [rip + winmm_real + 1328]
.globl waveInClose
waveInClose:
    jmp QWORD PTR [rip + winmm_real + 1336]
.globl waveInGetDevCapsA
waveInGetDevCapsA:
    jmp QWORD PTR [rip + winmm_real + 1344]
.globl waveInGetDevCapsW
waveInGetDevCapsW:
    jmp QWORD PTR [rip + winmm_real + 1352]
.globl waveInGetErrorTextA
waveInGetErrorTextA:
    jmp QWORD PTR [rip + winmm_real + 1360]
.globl waveInGetErrorTextW
waveInGetErrorTextW:
    jmp QWORD PTR [rip + winmm_real + 1368]
.globl waveInGetID
waveInGetID:
    jmp QWORD PTR [rip + winmm_real + 1376]
.globl waveInGetNumDevs
waveInGetNumDevs:
    jmp QWORD PTR [rip + winmm_real + 1384]
.globl waveInGetPosition
waveInGetPosition:
    jmp QWORD PTR [rip + winmm_real + 1392]
.globl waveInMessage
waveInMessage:
    jmp QWORD PTR [rip + winmm_real + 1400]
.globl waveInOpen
waveInOpen:
    jmp QWORD PTR [rip + winmm_real + 1408]
.globl waveInPrepareHeader
waveInPrepareHeader:
    jmp QWORD PTR [rip + winmm_real + 1416]
.globl waveInReset
waveInReset:
    jmp QWORD PTR [rip + winmm_real + 1424]
.globl waveInStart
waveInStart:
    jmp QWORD PTR [rip + winmm_real + 1432]
.globl waveInStop
waveInStop:
    jmp QWORD PTR [rip + winmm_real + 1440]
.globl waveInUnprepareHeader
waveInUnprepareHeader:
    jmp QWORD PTR [rip + winmm_real + 1448]
.globl waveOutBreakLoop
waveOutBreakLoop:
    jmp QWORD PTR [rip + winmm_real + 1456]
.globl waveOutClose
waveOutClose:
    jmp QWORD PTR [rip + winmm_real + 1464]
.globl waveOutGetDevCapsA
waveOutGetDevCapsA:
    jmp QWORD PTR [rip + winmm_real + 1472]
.globl waveOutGetDevCapsW
waveOutGetDevCapsW:
    jmp QWORD PTR [rip + winmm_real + 1480]
.globl waveOutGetErrorTextA
waveOutGetErrorTextA:
    jmp QWORD PTR [rip + winmm_real + 1488]
.globl waveOutGetErrorTextW
waveOutGetErrorTextW:
    jmp QWORD PTR [rip + winmm_real + 1496]
.globl waveOutGetID
waveOutGetID:
    jmp QWORD PTR [rip + winmm_real + 1504]
.globl waveOutGetNumDevs
waveOutGetNumDevs:
    jmp QWORD PTR [rip + winmm_real + 1512]
.globl waveOutGetPitch
waveOutGetPitch:
    jmp QWORD PTR [rip + winmm_real + 1520]
.globl waveOutGetPlaybackRate
waveOutGetPlaybackRate:
    jmp QWORD PTR [rip + winmm_real + 1528]
.globl waveOutGetPosition
waveOutGetPosition:
    jmp QWORD PTR [rip + winmm_real + 1536]
.globl waveOutGetVolume
waveOutGetVolume:
    jmp QWORD PTR [rip + winmm_real + 1544]
.globl waveOutMessage
waveOutMessage:
    jmp QWORD PTR [rip + winmm_real + 1552]
.globl waveOutOpen
waveOutOpen:
    jmp QWORD PTR [rip + winmm_real + 1560]
.globl waveOutPause
waveOutPause:
    jmp QWORD PTR [rip + winmm_real + 1568]
.globl waveOutPrepareHeader
waveOutPrepareHeader:
    jmp QWORD PTR [rip + winmm_real + 1576]
.globl waveOutReset
waveOutReset:
    jmp QWORD PTR [rip + winmm_real + 1584]
.globl waveOutRestart
waveOutRestart:
    jmp QWORD PTR [rip + winmm_real + 1592]
.globl waveOutSetPitch
waveOutSetPitch:
    jmp QWORD PTR [rip + winmm_real + 1600]
.globl waveOutSetPlaybackRate
waveOutSetPlaybackRate:
    jmp QWORD PTR [rip + winmm_real + 1608]
.globl waveOutSetVolume
waveOutSetVolume:
    jmp QWORD PTR [rip + winmm_real + 1616]
.globl waveOutUnprepareHeader
waveOutUnprepareHeader:
    jmp QWORD PTR [rip + winmm_real + 1624]
.globl waveOutWrite
waveOutWrite:
    jmp QWORD PTR [rip + winmm_real + 1632]
.globl wid32Message
wid32Message:
    jmp QWORD PTR [rip + winmm_real + 1640]
.globl winmmDbgOut
winmmDbgOut:
    jmp QWORD PTR [rip + winmm_real + 1648]
.globl winmmSetDebugLevel
winmmSetDebugLevel:
    jmp QWORD PTR [rip + winmm_real + 1656]
.globl wod32Message
wod32Message:
    jmp QWORD PTR [rip + winmm_real + 1664]
