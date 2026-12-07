// ======================================================================
// State recorder (v1.9): F9 starts / stops. Every game tick writes one line to
// record_<time>.csv in the mod folder: Lara's item fields we know, the input
// bits, and raw hex of her ITEM (first 0x240 bytes) and LARA_INFO, so unknown
// fields (e.g. what drives a QWOP) can be found afterwards.
// ======================================================================
static FILE* g_recFile = nullptr; static int g_recTicks = 0; static std::string g_recName;
static volatile bool g_recToggle = false;
static const uintptr_t kInputVar[3] = {0x3F1E74, 0x3FD320, 0x461090};   // TR2 confirmed by bit use; TR1/TR3 best guess
static bool RecorderOn() { return g_recFile != nullptr; }
static int RecorderTicks() { return g_recTicks; }
static void ToggleRecorder() { g_recToggle = true; }
static void Hex(std::string& out, const uint8_t* p, size_t n) {
    static const char* d = "0123456789abcdef";
    for (size_t i = 0; i < n; ++i) { out += d[p[i] >> 4]; out += d[p[i] & 15]; }
}
static void RecorderTick() {
    if (g_recToggle) {
        g_recToggle = false;
        if (g_recFile) {
            fclose(g_recFile); g_recFile = nullptr;
            Status("Recording saved: " + g_recName + " (" + std::to_string(g_recTicks) + " ticks)."); Log("Recorder stopped: %s, %d ticks", g_recName.c_str(), g_recTicks);
        } else {
            SYSTEMTIME st; GetLocalTime(&st); char nm[64];
            snprintf(nm, sizeof nm, "record_%04d%02d%02d_%02d%02d%02d.csv", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
            g_recName = nm; g_recFile = fopen((g_modDir + nm).c_str(), "w"); g_recTicks = 0;
            if (!g_recFile) { Status("Couldn't create the recording file."); return; }
            fprintf(g_recFile, "game,level,igt,anim,frame,state,goal,required,speed,fall,gravity,x,y,z,room,rotx,roty,rotz,hp,input,item_hex,lara_hex\n");
            Status("Recording... press F9 again to stop."); Log("Recorder started: %s", nm);
        }
    }
    if (!g_recFile) return;
    uintptr_t b = GB(), lara = 0; if (!SafeRead(b + G().laraItem, lara) || !lara) return;
    uint8_t item[0x240] = {}; ReadProcessMemory(GetCurrentProcess(), (LPCVOID)lara, item, sizeof item, nullptr);
    size_t ln = G().laraItem > G().laraNum ? std::min<size_t>(G().laraItem - G().laraNum, 0x400) : 0;
    std::vector<uint8_t> li(ln); if (ln) ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(b + G().laraNum), li.data(), ln, nullptr);
    uint32_t input = 0; SafeRead(b + kInputVar[g_gameIdx], input);
    CmpStats c = CmpRead();
    auto S16 = [&](int o) { return (int)*(int16_t*)(item + o); };
    auto S32 = [&](int o) { return *(int32_t*)(item + o); };
    std::string ih, lh; Hex(ih, item, sizeof item); Hex(lh, li.data(), li.size());
    fprintf(g_recFile, "%d,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%08x,%s,%s\n",
            g_gameIdx + 1, ReadLevel(), c.igt, S16(0x18), S16(0x1A), S16(0x12), S16(0x14), S16(0x16), S16(0x22), S16(0x24),
            (*(uint16_t*)(item + 0x1E4) >> 3) & 1, S32(0x58), S32(0x5C), S32(0x60), S16(0x1C), S16(0x64), S16(0x66), S16(0x68), S16(0x26),
            input, ih.c_str(), lh.c_str());
    if (++g_recTicks >= 30 * 60 * 5) { g_recToggle = true; }          // stop after 5 minutes
}
