// ======================================================================
// Custom texts (v7.1). Every text the menu draws can be replaced by another one.
// Edit mode (kTextEdit): the mod writes <data>\texts.txt listing every text (EN: original,
// MY: yours) and reads it again a moment after it's saved, so changes show while the game runs.
// Once the texts are final they're built into the mod (texts_baked.inc) and the file isn't read.
// The swap happens where ImGui measures and draws text (GImTextHook), so a text is matched as a
// whole; snprintf formats are swapped before formatting, only if they keep the same %s / %d list.
// ======================================================================
#ifndef TK_TEXT_INC
#define TK_TEXT_INC
#include <unordered_map>
static std::string DataDir();
#include <cstdarg>
#include <sys/stat.h>
extern bool (*GImTextHook)(const char** text_begin, const char** text_end);
static const bool kTextEdit = false;   // true: read <data>\texts.txt live (edit mode)
#include "texts_baked.inc"     // static const char* const kBakedTexts[] = {"original", "custom", ..., nullptr};
#include "texts_template.inc"  // static const char* const kTextTemplate[] = {"original", ..., nullptr};
namespace Tx {
    static std::unordered_map<std::string, std::string> map;
    static long long fileTime = -1; static double nextPoll = 0;
    static int skipped = 0;
}
static bool TxHook(const char** b, const char** e) {
    if (Tx::map.empty() || *e - *b < 2) return false;
    auto it = Tx::map.find(std::string(*b, *e));
    if (it == Tx::map.end()) return false;
    *b = it->second.c_str(); *e = *b + it->second.size(); return true;
}
static const char* Tr(const char* s) {
    if (Tx::map.empty() || !s) return s;
    auto it = Tx::map.find(s); return it == Tx::map.end() ? s : it->second.c_str();
}
// The list of % conversions in a format ("%s %d" -> "sd"); "%%" counts as text.
static std::string TxSpecs(const char* f) {
    std::string r;
    for (const char* p = f; *p; ++p) {
        if (*p != '%') continue;
        ++p; if (*p == '%') continue;
        while (*p && strchr("-+ #0123456789.*hlLzjt", *p)) { if (*p == '*') r += '*'; ++p; }
        if (!*p) break;
        r += *p;
    }
    return r;
}
static const char* TxFmt(const char* f) {
    if (Tx::map.empty() || !f) return f;
    auto it = Tx::map.find(f); if (it == Tx::map.end()) return f;
    return TxSpecs(f) == TxSpecs(it->second.c_str()) ? it->second.c_str() : f;
}
__attribute__((format(printf, 3, 4))) static int TxSnprintf(char* b, size_t n, const char* f, ...) {
    va_list a; va_start(a, f);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    int r = vsnprintf(b, n, TxFmt(f), a);
#pragma GCC diagnostic pop
    va_end(a); return r;
}
// "\n" in the file is a line break.
static std::string TxUnescape(const std::string& s) {
    std::string r; for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { r += '\n'; ++i; } else r += s[i]; } return r;
}
static std::string TxEscape(const char* s) { std::string r; for (; *s; ++s) { if (*s == '\n') r += "\\n"; else r += *s; } return r; }
static std::string TxFile() { return DataDir() + "texts.txt"; }
static void TxWriteTemplate() {
    FILE* f = fopen(TxFile().c_str(), "wb"); if (!f) return;
    fputs("# TimmyAkmed's Mod Menu - texts\n"
          "# Every text of the menu, two lines each: EN is the original, MY is yours.\n"
          "# Write your text after \"MY: \". Leave it empty to keep the original.\n"
          "# Keep every %s, %d, %u, %.1f... of a text, in the same order: they become names and numbers.\n"
          "# (If they don't match, the original is used.) \\n is a line break.\n"
          "# Save the file: the game shows the change within a second.\n\n", f);
    for (int i = 0; kTextTemplate[i]; ++i) fprintf(f, "EN: %s\nMY: \n\n", TxEscape(kTextTemplate[i]).c_str());
    fclose(f);
}
static void TxLoad() {
    Tx::map.clear();
    for (int i = 0; kBakedTexts[i] && kBakedTexts[i + 1]; i += 2) Tx::map[kBakedTexts[i]] = kBakedTexts[i + 1];
    if (!kTextEdit) return;
    FILE* f = fopen(TxFile().c_str(), "rb"); if (!f) return;
    std::string all; char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, f)) > 0) all.append(buf, n); fclose(f);
    if (all.size() >= 3 && (uint8_t)all[0] == 0xEF && (uint8_t)all[1] == 0xBB && (uint8_t)all[2] == 0xBF) all.erase(0, 3);
    std::string en; bool haveEn = false; int count = 0; size_t p = 0;
    while (p <= all.size()) {
        size_t q = all.find('\n', p); if (q == std::string::npos) q = all.size();
        std::string line = all.substr(p, q - p); p = q + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.compare(0, 3, "EN:") == 0) { en = line.substr(3); if (!en.empty() && en[0] == ' ') en.erase(0, 1); haveEn = true; }
        else if (line.compare(0, 3, "MY:") == 0 && haveEn) {
            std::string my = line.substr(3); if (!my.empty() && my[0] == ' ') my.erase(0, 1);
            while (!my.empty() && my.back() == ' ') my.pop_back();
            if (!my.empty()) { Tx::map[TxUnescape(en)] = TxUnescape(my); ++count; }
            haveEn = false;
        }
        if (q >= all.size()) break;
    }
    Log("  texts: %d custom texts from texts.txt", count);
}
// Render thread, once a frame: (re)load the file when it changed.
static void TxPoll() {
    GImTextHook = TxHook;
    double now = ImGui::GetTime();
    if (now < Tx::nextPoll && Tx::fileTime != -1) return;
    Tx::nextPoll = now + 0.75;
    if (!kTextEdit) { if (Tx::fileTime == -1) { TxLoad(); Tx::fileTime = 0; } return; }
    auto stamp = [](long long& t) { struct stat st; if (stat(TxFile().c_str(), &st) != 0) return false; t = (long long)st.st_mtime * 1000003LL + (long long)st.st_size; return true; };
    long long t = 0;
    if (!stamp(t) && Tx::fileTime == -1) { TxWriteTemplate(); stamp(t); }
    if (t != Tx::fileTime) { Tx::fileTime = t; TxLoad(); }
}
// One UTF-8 character of s into out (upper case for a-z and the accented Latin letters).
// Returns its length in bytes.
static int TxNextChar(const char* s, char out[8], bool upper) {
    unsigned char c = (unsigned char)s[0]; int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
    for (int i = 1; i < n; ++i) if (!s[i]) { n = i; break; }
    memcpy(out, s, n); out[n] = 0;
    if (upper) {
        if (n == 1) out[0] = (char)toupper(c);
        else if (n == 2) { unsigned cp = ((c & 0x1F) << 6) | ((unsigned char)s[1] & 0x3F);
            if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) { cp -= 0x20; out[0] = (char)(0xC0 | (cp >> 6)); out[1] = (char)(0x80 | (cp & 0x3F)); } }
    }
    return n;
}
#define snprintf TxSnprintf
#endif
