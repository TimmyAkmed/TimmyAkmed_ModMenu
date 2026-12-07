// ======================================================================
// Community browser (v7.6, TR1-3). Shared setups, glitches and ghosts live in a GitHub repository,
// served by the community server (a Cloudflare Worker that holds the GitHub key, so the repository
// can stay private). A script there (GitHub Actions) writes tr123/index.txt from the files themselves:
//   TMMC<TAB>1
//   kind  game  level  scheme  cat  ticks  size  author  name  path     (tab separated, one per file)
// kind: setup / glitch / ghost. The mod downloads that list and single files from
// the community server (WinHTTP), checks each file's size and format, then saves it under a
// plain name in Setups\, Glitches\ or Ghosts\<category>\. Nothing downloaded is ever run.
// Only the tr123 folder is read: the TR4-6 mod never shows this browser.
// ======================================================================
#ifndef TR456
#include <winhttp.h>
#include <thread>
#include <set>
static const char* const kCommHost = "tr-modmenu.trmodmenu.workers.dev";   // community server
namespace Comm {
    static std::mutex mx;
    static std::vector<CommEntry> list;            // guarded by mx
    static std::atomic<int> state{0};                      // 0 not loaded, 1 loading, 2 loaded, 3 failed
    static std::string error;                       // guarded by mx
    static std::set<std::string> busy, done;        // repo paths being downloaded / downloaded (mx)
    static volatile bool reloadSetups = false, reloadGhosts = false;
    static bool doneLoaded = false;
    static std::string upload = std::string("https://") + kCommHost;   // where Share sends files (the list can move it) (mx)
    static bool fresh = false;                      // the first load may use the server's 60 s copy
    static std::map<std::string, int> shares;       // file -> 1 sending, 2 sent, 3 failed (mx)
    static std::string shareName; static bool nameLoaded = false;   // render thread
}
static std::string CommUrlPath(const std::string& p) {   // repo path -> URL path (UTF-8, % encoded)
    std::string r; char b[4];
    for (unsigned char c : p) {
        if (isalnum(c) || strchr("-_.~/", c)) r += (char)c;
        else { snprintf(b, sizeof b, "%%%02X", c); r += b; }
    }
    return r;
}
// GET https://<community server><path> ("/list", "/file?path=..."). At most maxBytes. Returns "" or an error.
// The server reads the (private) repository with its own key: nothing secret is in the mod.
static std::string CommGet(const std::string& path, size_t maxBytes, std::vector<uint8_t>& out, const wchar_t* method = L"GET", const std::string& hdr = std::string()) {
    out.clear(); std::string err;
    HINTERNET s = WinHttpOpen(L"TimmyAkmedModMenu/1.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = WinHttpOpen(L"TimmyAkmedModMenu/1.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return "no internet access";
    WinHttpSetTimeouts(s, 8000, 8000, 15000, 30000);
    std::wstring wh(kCommHost, kCommHost + strlen(kCommHost)), wp(path.begin(), path.end());
    HINTERNET c = WinHttpConnect(s, wh.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, method, wp.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    std::wstring wa(hdr.begin(), hdr.end());
    if (!r || !WinHttpSendRequest(r, wa.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : wa.c_str(), wa.empty() ? 0 : (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(r, nullptr)) err = "couldn't reach the community server";
    DWORD code = 0;
    if (err.empty()) { DWORD sz = sizeof code; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX); }
    size_t cap = err.empty() && code != 200 ? 400 : maxBytes;   // an error: the server's sentence
    while (err.empty()) {
        DWORD avail = 0; if (!WinHttpQueryDataAvailable(r, &avail)) { err = "download interrupted"; break; }
        if (!avail) break;
        if (out.size() + avail > cap) { if (code == 200) err = "file too big"; break; }
        size_t at = out.size(); out.resize(at + avail); DWORD got = 0;
        if (!WinHttpReadData(r, out.data() + at, avail, &got)) { err = "download interrupted"; break; }
        out.resize(at + got);
    }
    if (err.empty() && code != 200) {
        std::string m; for (uint8_t ch : out) if (ch >= 32 && ch < 127) m += (char)ch;
        while (!m.empty() && (m.back() == '.' || m.back() == ' ')) m.pop_back();
        if (!m.empty() && m[0] >= 'A' && m[0] <= 'Z') m[0] += 32;
        err = m.empty() ? "the community server answered " + std::to_string(code) : m.substr(0, 120);
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    if (!err.empty()) out.clear();
    return err;
}
static std::string CommDoneFile() { return DataDir() + "community.txt"; }
static void CommLoadDone() {
    if (Comm::doneLoaded) return; Comm::doneLoaded = true;
    FILE* f = fopen(CommDoneFile().c_str(), "rb"); if (!f) return;
    char line[600]; while (fgets(line, sizeof line, f)) { std::string l = line; while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back(); if (!l.empty()) Comm::done.insert(l); }
    fclose(f);
}
static bool CommSafeText(const std::string& s) { for (unsigned char c : s) if (c < 32) return false; return !s.empty() && s.size() < 200; }
static void CommParse(const std::vector<uint8_t>& b, std::vector<CommEntry>& v, std::string& upload) {
    std::string all(b.begin(), b.end()); size_t p = 0; bool head = false;
    while (p < all.size()) {
        size_t q = all.find('\n', p); if (q == std::string::npos) q = all.size();
        std::string line = all.substr(p, q - p); p = q + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!head) { head = line.compare(0, 5, "TMMC\t") == 0; continue; }
        std::vector<std::string> f; size_t a = 0;
        while (true) { size_t t = line.find('\t', a); f.push_back(line.substr(a, t == std::string::npos ? std::string::npos : t - a)); if (t == std::string::npos) break; a = t + 1; }
        if (f.size() == 2 && f[0] == "UPLOAD") {   // where the Share button sends files
            if (f[1].compare(0, 8, "https://") == 0 && f[1].size() < 200 && f[1].find_first_of(" \"<>\\") == std::string::npos) upload = f[1];
            continue;
        }
        if (f.size() < 10) continue;
        CommEntry e; e.kind = f[0] == "setup" ? 0 : f[0] == "glitch" ? 1 : f[0] == "ghost" ? 2 : f[0] == "sequence" ? 3 : -1;   // v8.0: sequences
        e.game = atoi(f[1].c_str()); e.level = atoi(f[2].c_str()); e.scheme = atoi(f[3].c_str()); e.cat = atoi(f[4].c_str());
        e.ticks = (uint32_t)strtoul(f[5].c_str(), nullptr, 10); e.size = (uint32_t)strtoul(f[6].c_str(), nullptr, 10);
        e.author = f[7]; e.name = f[8]; e.path = f[9];
        if (e.kind < 0 || e.game < 0 || e.game > 2 || e.cat < 0 || e.cat > 3 || e.size == 0 || e.size > (48u << 20)) continue;
        if (!CommSafeText(e.author) || !CommSafeText(e.name) || !CommSafeText(e.path) || e.path.compare(0, 6, "tr123/") != 0 || e.path.find("..") != std::string::npos) continue;
        v.push_back(e);
    }
}
static void CommRefresh() {
    if (Comm::state.exchange(1) == 1) return;   // already loading
    std::thread([] {
        std::vector<uint8_t> b; std::string err = CommGet(Comm::fresh ? "/list?fresh=1" : "/list", 4u << 20, b); Comm::fresh = true;
        std::vector<CommEntry> v; std::string up; if (err.empty()) CommParse(b, v, up);
        if (err.empty() && b.size() >= 5 && memcmp(b.data(), "TMMC\t", 5) != 0) err = "the community list isn't readable";
        { std::lock_guard<std::mutex> lk(Comm::mx); Comm::list = v; Comm::error = err; if (err.empty() && !up.empty()) Comm::upload = up; }
        Comm::state = err.empty() ? 2 : 3;
        Log("Community: list %s (%d entries)", err.empty() ? "loaded" : err.c_str(), (int)v.size());
    }).detach();
}
// Checks a downloaded file is what the list says it is.
static bool CommCheck(const CommEntry& e, const std::vector<uint8_t>& b) {
    if (b.size() != e.size || b.size() < 12) return false;
    uint32_t h[3]; memcpy(h, b.data(), 12);
    if (e.kind == 2) return h[0] == 0x53484754u && h[1] >= 1 && h[1] <= 3;           // TGHS
    if (h[0] != 0x4B504D54u || h[1] != 1 || h[2] == 0 || h[2] > 64) return false;   // TMPK
    size_t o = 12; bool hasSetup = false;
    for (uint32_t i = 0; i < h[2]; ++i) {
        if (o + 2 > b.size()) return false; uint16_t nl; memcpy(&nl, &b[o], 2); o += 2;
        if (!nl || nl >= 128 || o + nl + 4 > b.size()) return false;
        std::string n((const char*)&b[o], nl); o += nl; uint32_t sz; memcpy(&sz, &b[o], 4); o += 4;
        if (n.find_first_of("\\/:*?\"<>|") != std::string::npos || n[0] == '.' || o + sz > b.size()) return false;
        if (n == "setup.txt") hasSetup = true;
        o += sz;
    }
    return hasSetup && o == b.size();
}
static void CommDownload(const CommEntry& e) {
    { std::lock_guard<std::mutex> lk(Comm::mx); if (Comm::busy.count(e.path)) return; Comm::busy.insert(e.path); }
    CommEntry c = e;
    std::thread([c] {
        std::vector<uint8_t> b; std::string err = CommGet("/file?path=" + CommUrlPath(c.path), (size_t)c.size + 16, b);
        if (err.empty() && !CommCheck(c, b)) err = "the file isn't a valid " + std::string(c.kind == 2 ? "ghost" : c.kind == 3 ? "sequence" : c.kind ? "glitch" : "setup");
        std::string dest;
        if (err.empty()) {
            if (c.kind == 2) dest = NewPackPath(SrDir(c.cat, c.game), c.name, ".tghost");   // v8.1: no author in the name
            else { int sk = c.kind == 3 ? 2 : c.kind; std::string d = GameFolder(DataDir() + (sk == 2 ? "Sequences\\" : sk ? "Glitches\\" : "Setups\\"), c.game); dest = NewPackPath(d, c.name, (sk == 2 ? ".tseq" : sk ? ".tglitch" : ".tsetup")); }
            FILE* f = fopen(dest.c_str(), "wb");
            if (!f || fwrite(b.data(), 1, b.size(), f) != b.size()) err = "couldn't save the file";
            if (f && fclose(f) != 0) err = "couldn't save the file";
            if (!err.empty()) DeleteFileA(dest.c_str());
            else if (c.kind != 2) if (FILE* af = fopen((dest + ".author").c_str(), "wb")) { fwrite("community", 1, 9, af); fclose(af); }   // v8.1: marks it as a download, no name
        }
        {
            std::lock_guard<std::mutex> lk(Comm::mx); Comm::busy.erase(c.path);
            if (err.empty()) {
                Comm::done.insert(c.path);
                if (FILE* f = fopen(CommDoneFile().c_str(), "ab")) { fprintf(f, "%s\n", c.path.c_str()); fclose(f); }
            }
        }
        if (err.empty()) { if (c.kind == 2) Comm::reloadGhosts = true; else Comm::reloadSetups = true; Status("Downloaded: " + c.name); }
        else Status("Download failed: " + err + ".");
        Log("Community: %s -> %s", c.path.c_str(), err.empty() ? dest.c_str() : err.c_str());
    }).detach();
}

// ---- Share: sends one of your files to the upload server, which opens a review request on GitHub.
// The server holds the GitHub key; the mod only POSTs the file.
static std::string CommPost(const std::string& url, const std::string& author, const std::vector<uint8_t>& body, std::string& answer) {
    answer.clear();
    std::string host = url.substr(8), path = "/upload";
    size_t sl = host.find('/'); if (sl != std::string::npos) { std::string p = host.substr(sl); host.resize(sl); while (!p.empty() && p.back() == '/') p.pop_back(); path = p + "/upload"; }
    if (host.empty()) return "the upload address is wrong";
    HINTERNET s = WinHttpOpen(L"TimmyAkmedModMenu/1.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = WinHttpOpen(L"TimmyAkmedModMenu/1.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return "no internet access";
    WinHttpSetTimeouts(s, 8000, 8000, 30000, 30000);
    std::wstring wh(host.begin(), host.end()), wp(path.begin(), path.end());
    HINTERNET c = WinHttpConnect(s, wh.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"POST", wp.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    std::string a = "Content-Type: application/octet-stream\r\n" + author;   // v8.1: no name is sent
    std::wstring wa(a.begin(), a.end());
    std::string err;
    if (!r || !WinHttpSendRequest(r, wa.c_str(), (DWORD)-1L, (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) || !WinHttpReceiveResponse(r, nullptr)) err = "couldn't reach the upload server";
    DWORD code = 0;
    if (err.empty()) {
        DWORD sz = sizeof code;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
        while (answer.size() < 400) {
            DWORD avail = 0, got = 0; if (!WinHttpQueryDataAvailable(r, &avail) || !avail) break;
            char buf[512]; if (!WinHttpReadData(r, buf, std::min<DWORD>(avail, sizeof buf), &got) || !got) break;
            answer.append(buf, got);
        }
        std::string clean; for (unsigned char ch : answer) if (ch >= 32 || ch == '\n') clean += (char)ch;   // the server's sentence, one line
        while (!clean.empty() && (clean.back() == '\n' || clean.back() == ' ')) clean.pop_back();
        for (char& ch : clean) if (ch == '\n') ch = ' ';
        answer = clean.substr(0, 160);
        if (code != 200) err = answer.empty() ? "the upload server answered " + std::to_string(code) : answer;
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    return err;
}
static std::string CommNameFile() { return DataDir() + "community_name.txt"; }
static std::string& CommShareName() {
    if (!Comm::nameLoaded) {
        Comm::nameLoaded = true;
        if (FILE* f = fopen(CommNameFile().c_str(), "rb")) { char b[64] = {}; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); Comm::shareName.assign(b, n); }
        while (!Comm::shareName.empty() && (unsigned char)Comm::shareName.back() <= ' ') Comm::shareName.pop_back();
    }
    return Comm::shareName;
}
static void CommSetShareName(const std::string& n) {
    CommShareName() = n;
    if (FILE* f = fopen(CommNameFile().c_str(), "wb")) { fwrite(n.data(), 1, n.size(), f); fclose(f); }
}
static bool CommCanShare() { return Comm::state == 2; }
static void CommShare(const std::string& file, const std::string& title) {
    std::string url, name;
    {
        std::lock_guard<std::mutex> lk(Comm::mx);
        url = Comm::upload;
        auto it = Comm::shares.find(file); if (it != Comm::shares.end() && (it->second == 1 || it->second == 2)) return;
        if (url.empty()) return;
        Comm::shares[file] = 1;
    }
    std::thread([file, title, url, name] {
        std::vector<uint8_t> b; std::string err, answer;
        if (FILE* f = fopen(file.c_str(), "rb")) {
            fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
            if (n <= 0 || n > (8 << 20)) err = n > 0 ? "the file is too big (8 MB at most)" : "the file is empty";
            else { b.resize((size_t)n); if (fread(b.data(), 1, b.size(), f) != b.size()) err = "couldn't read the file"; }
            fclose(f);
        } else err = "couldn't read the file";
        if (err.empty()) err = CommPost(url, name, b, answer);
        { std::lock_guard<std::mutex> lk(Comm::mx); Comm::shares[file] = err.empty() ? 2 : 3; }
        if (err.empty()) Status(answer.empty() ? "Sent " + title + " for review." : answer);
        else Status("Sharing failed: " + err);
        Log("Community: share %s -> %s", file.c_str(), err.empty() ? answer.c_str() : err.c_str());
    }).detach();
}
static int CommShareState(const std::string& file) { std::lock_guard<std::mutex> lk(Comm::mx); auto it = Comm::shares.find(file); return it == Comm::shares.end() ? 0 : it->second; }
// ---- render thread API
static int CommState() { return Comm::state; }
static std::string CommError() { std::lock_guard<std::mutex> lk(Comm::mx); return Comm::error; }
static std::vector<CommEntry> CommList() { std::lock_guard<std::mutex> lk(Comm::mx); return Comm::list; }
static int CommStatus(const std::string& path) {   // 0 not downloaded, 1 downloading, 2 downloaded
    CommLoadDone(); std::lock_guard<std::mutex> lk(Comm::mx);
    return Comm::busy.count(path) ? 1 : Comm::done.count(path) ? 2 : 0;
}
// After downloads: reload the lists (render thread). Returns 1 setups, 2 ghosts, 3 both.
static int CommTakeReloads() { int r = (Comm::reloadSetups ? 1 : 0) | (Comm::reloadGhosts ? 2 : 0); Comm::reloadSetups = Comm::reloadGhosts = false; return r; }
#else
static int CommState() { return 0; } static std::string CommError() { return ""; } static std::vector<CommEntry> CommList() { return {}; }
static int CommStatus(const std::string&) { return 0; } static int CommTakeReloads() { return 0; }
static void CommRefresh() {} static void CommDownload(const CommEntry&) {}
static std::string& CommShareName() { static std::string s; return s; } static void CommSetShareName(const std::string&) {}
static bool CommCanShare() { return false; } static void CommShare(const std::string&, const std::string&) {} static int CommShareState(const std::string&) { return 0; }
#endif
