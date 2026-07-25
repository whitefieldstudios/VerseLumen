// MIT License
// Copyright (c) 2026 Code Life
//
// tbr.cpp — Today's Bible Reading
// Build (macOS/Linux): g++ -std=c++11 -o tbr tbr.cpp
// Build (Windows MSVC): cl /EHsc /std:c++17 /utf-8 tbr.cpp /Fe:tbr.exe
// Calls bv and day with the resolved day number.

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <ctime>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <thread>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#endif
using namespace std;

static const string SECTION = "tbr";

// White Field Studios Bible Reader — takes ?ver=<kjv|bsb|web|rv1909>&ref=<passage>
static const string READER_URL = "https://whitefieldstudios.com/biblestudy/reader.html";

static string toLower(const string& s) {
    string out = s;
    for (char& c : out) c = (char)tolower((unsigned char)c);
    return out;
}

// Bible versions the White Field Studios reader ships (bible-<ver>.json).
static bool validReaderVersion(const string& v) {
    return v == "kjv" || v == "bsb" || v == "web" || v == "rv1909";
}

// Percent-encode everything outside the URL unreserved set.
static string urlEncode(const string& s) {
    static const char* hex = "0123456789ABCDEF";
    string out;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            out += (char)c;
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

// Run a command and return its trimmed stdout.
static string capture(const string& cmd) {
#ifdef _WIN32
    FILE* p = _popen(cmd.c_str(), "r");
#else
    FILE* p = popen(cmd.c_str(), "r");
#endif
    if (!p) return "";
    string out;
    char buf[512];
    while (fgets(buf, sizeof(buf), p)) out += buf;
#ifdef _WIN32
    _pclose(p);
#else
    pclose(p);
#endif
    size_t e = out.find_last_not_of(" \t\r\n");
    if (e == string::npos) return "";
    out = out.substr(0, e + 1);
    size_t s = out.find_first_not_of(" \t\r\n");
    return (s == string::npos) ? "" : out.substr(s);
}

// Open a URL in the configured browser (or the system default when unset).
static void openUrl(const string& url, const string& browser) {
#ifdef _WIN32
    string cmd = browser.empty()
        ? "start \"\" \"" + url + "\""
        : "start \"\" \"" + browser + "\" \"" + url + "\"";
#elif defined(__APPLE__)
    string cmd = browser.empty()
        ? "open \"" + url + "\""
        : "open -a \"" + browser + "\" \"" + url + "\"";
#else
    string cmd = browser.empty()
        ? "xdg-open \"" + url + "\""
        : browser + " \"" + url + "\" 2>/dev/null &";
#endif
    system(cmd.c_str());
}

static string configPath() {
    const char* home = getenv("HOME");
    if (!home) home = getenv("USERPROFILE");
    return home ? string(home) + "/.verselumen" : ".verselumen";
}

static int dayOfYearWithOffset(int offset) {
    time_t now = time(nullptr);
    struct tm t = *localtime(&now);
    t.tm_mday += offset;
    t.tm_hour = 12;
    mktime(&t);
    return t.tm_yday + 1;
}

// Parse mm/dd/yyyy or mm/dd/yy → day of year; returns -1 on failure.
static int parseDateArg(const string& s) {
    int mm = 0, dd = 0, yyyy = 0;
    if (sscanf(s.c_str(), "%d/%d/%d", &mm, &dd, &yyyy) != 3) return -1;
    if (yyyy < 100) yyyy += 2000;
    struct tm t = {};
    t.tm_year = yyyy - 1900;
    t.tm_mon  = mm - 1;
    t.tm_mday = dd;
    t.tm_hour = 12;
    if (mktime(&t) == (time_t)-1) return -1;
    return t.tm_yday + 1;
}

// Read a key from a named [section] of the nearest .verselumen file.
static string readConfig(const string& section, const string& key) {
    string paths[2] = {".verselumen", configPath()};

    for (const string& path : paths) {
        if (path.empty()) continue;
        ifstream f(path);
        if (!f.good()) continue;
        bool inSection = false;
        string line;
        while (getline(f, line)) {
            size_t s = line.find_first_not_of(" \t\r\n");
            if (s == string::npos || line[s] == '#') continue;
            if (line[s] == '[') {
                size_t e = line.find(']', s + 1);
                string sec = (e != string::npos) ? line.substr(s + 1, e - s - 1) : "";
                inSection = (sec == section);
                continue;
            }
            if (!inSection) continue;
            size_t eq = line.find('=', s);
            if (eq == string::npos) continue;
            string k = line.substr(s, eq - s);
            size_t ke = k.find_last_not_of(" \t");
            if (ke != string::npos) k = k.substr(0, ke + 1);
            if (k != key) continue;
            size_t vs = line.find_first_not_of(" \t", eq + 1);
            if (vs == string::npos) return "";
            size_t ve = line.find_last_not_of(" \t\r\n");
            return line.substr(vs, ve - vs + 1);
        }
    }
    return "";
}

// Read a key from the global section (before any [section]) of the nearest .verselumen.
static string readGlobalConfig(const string& key) {
    string paths[2] = {".verselumen", configPath()};
    for (const string& path : paths) {
        if (path.empty()) continue;
        ifstream f(path);
        if (!f.good()) continue;
        string line;
        while (getline(f, line)) {
            size_t s = line.find_first_not_of(" \t\r\n");
            if (s == string::npos || line[s] == '#') continue;
            if (line[s] == '[') break;  // end of global section
            size_t eq = line.find('=', s);
            if (eq == string::npos) continue;
            string k = line.substr(s, eq - s);
            size_t ke = k.find_last_not_of(" \t");
            if (ke != string::npos) k = k.substr(0, ke + 1);
            if (k != key) continue;
            size_t vs = line.find_first_not_of(" \t", eq + 1);
            if (vs == string::npos) return "";
            size_t ve = line.find_last_not_of(" \t\r\n");
            return line.substr(vs, ve - vs + 1);
        }
    }
    return "";
}

// Add, update, or remove a key in the global section of ~/.verselumen.
// Passing an empty value removes the key. Pass a non-empty savePath to override the default location.
static bool writeGlobalKey(const string& key, const string& value, const string& savePath = "") {
    string path = savePath.empty() ? configPath() : savePath;
    vector<string> result;
    bool keyDone = false;
    bool inGlobal = true;

    ifstream f(path);
    if (f.good()) {
        string line;
        while (getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t s = line.find_first_not_of(" \t");
            if (inGlobal && s != string::npos && line[s] == '[') {
                if (!keyDone && !value.empty()) {
                    result.push_back(key + " = " + value);
                    keyDone = true;
                }
                inGlobal = false;
            }
            if (inGlobal && !keyDone && s != string::npos && line[s] != '#') {
                size_t eq = line.find('=', s);
                if (eq != string::npos) {
                    string k = line.substr(s, eq - s);
                    size_t ke = k.find_last_not_of(" \t");
                    if (ke != string::npos) k = k.substr(0, ke + 1);
                    if (k == key) {
                        keyDone = true;
                        if (!value.empty())
                            result.push_back(key + " = " + value);
                        continue;  // skip old line; effectively deletes if value is empty
                    }
                }
            }
            result.push_back(line);
        }
    }
    if (!keyDone && !value.empty())
        result.insert(result.begin(), key + " = " + value);

    ofstream out(path);
    if (!out) return false;
    for (const string& l : result) out << l << "\n";
    return true;
}

// Write (or replace) the [tbr] section in ~/.verselumen.
// Pass a non-empty savePath to override the default location.
static bool writeSection(const vector<string>& lines, const string& savePath = "") {
    string path = savePath.empty() ? configPath() : savePath;
    vector<string> before, after;
    bool inTarget = false, found = false;
    ifstream f(path);
    if (f.good()) {
        string line;
        while (getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t s = line.find_first_not_of(" \t");
            if (s != string::npos && line[s] == '[') {
                size_t e = line.find(']', s);
                string sec = (e != string::npos) ? line.substr(s + 1, e - s - 1) : "";
                if (sec == SECTION) { inTarget = true; found = true; continue; }
                else inTarget = false;
            }
            if (inTarget) continue;
            (found ? after : before).push_back(line);
        }
    }
    while (!before.empty() && before.back().empty()) before.pop_back();
    while (!after.empty() && after.front().empty()) after.erase(after.begin());
    ofstream out(path);
    if (!out) return false;
    for (const string& l : before) out << l << "\n";
    if (!before.empty()) out << "\n";
    out << "[" << SECTION << "]\n";
    for (const string& l : lines) out << l << "\n";
    if (!after.empty()) { out << "\n"; for (const string& l : after) out << l << "\n"; }
    return true;
}

static void runSetup(const string& destIn, const string& bverIn, const string& readerVerIn,
                     bool openYoutube, const string& currentBrowser) {
    string input, bver = bverIn, dest = destIn, readerVer = readerVerIn;
    string browser = currentBrowser;
    bool useDefaultBrowser = browser.empty();

    cout << "\ntbr setup — configure your Bible reading preferences\n"
         << "-----------------------------------------------------\n\n";

    // Question 1: where the daily reading opens
    cout << "Where should your daily reading open?\n"
         << "  e = ESV.org\n"
         << "  g = BibleGateway.com\n"
         << "  w = White Field Studios Bible Reader\n"
         << "  [" << dest << "]: " << flush;
    getline(cin, input);
    if (!input.empty()) {
        char c = (char)tolower((unsigned char)input[0]);
        if (c == 'e' || c == 'g' || c == 'w') dest = string(1, c);
        else cout << "  (unrecognized — keeping " << dest << ")\n";
    }

    // Question 2: Bible version for the chosen destination
    if (dest == "g") {
        cout << "\nBible version for BibleGateway.com:\n"
             << "  Common codes: KJV, NKJV, NIV, ESV, NLT, CSB, NASB\n"
             << "  Tip: on BibleGateway.com open the version dropdown — the code\n"
             << "  to enter here is shown in parentheses next to the version name.\n"
             << "  [" << (bver.empty() ? "NKJV" : bver) << "]: " << flush;
        getline(cin, input);
        if (!input.empty())
            bver = input;
        else if (bver.empty())
            bver = "NKJV";
    } else if (dest == "w") {
        bver = "";
        cout << "\nBible version for the White Field Studios Bible Reader:\n"
             << "  KJV, BSB, WEB, RV1909 (Spanish)\n"
             << "  [" << readerVer << "]: " << flush;
        getline(cin, input);
        if (!input.empty()) {
            string v = toLower(input);
            if (validReaderVersion(v)) readerVer = v;
            else cout << "  (unrecognized — keeping " << readerVer << ")\n";
        }
    } else {
        bver = "";
    }

    // Question 3: YouTube
    cout << "\nOpen YouTube for the daily Bible video search?\n"
         << "  [" << (openYoutube ? "Y/n" : "y/N") << "]: " << flush;
    getline(cin, input);
    if (!input.empty()) {
        if (input[0] == 'y' || input[0] == 'Y') openYoutube = true;
        if (input[0] == 'n' || input[0] == 'N') openYoutube = false;
    }

    // Question 4: Browser
    cout << "\nUse the system default browser?\n"
         << "  (If no, you can specify a browser like Microsoft Edge or Firefox)\n"
         << "  [" << (useDefaultBrowser ? "Y/n" : "y/N") << "]: " << flush;
    getline(cin, input);
    if (!input.empty()) {
        if (input[0] == 'y' || input[0] == 'Y') useDefaultBrowser = true;
        if (input[0] == 'n' || input[0] == 'N') useDefaultBrowser = false;
    }

    if (!useDefaultBrowser) {
        cout << "  Browser name (e.g. Microsoft Edge, Google Chrome, Firefox, Safari)\n"
             << "  [" << (browser.empty() ? "Microsoft Edge" : browser) << "]: " << flush;
        getline(cin, input);
        if (!input.empty())
            browser = input;
        else if (browser.empty())
            browser = "Microsoft Edge";
    } else {
        browser = "";
    }

#ifdef _WIN32
    string savePath = ".verselumen";
#else
    string savePath = configPath();
#endif

    // Summary + confirm
    const char* destName = dest == "g" ? "BibleGateway.com"
                         : dest == "w" ? "White Field Studios Bible Reader"
                                       : "ESV.org";
    cout << "\nSettings to save:\n"
         << "  open          = " << dest << " (" << destName << ")\n";
    if (dest == "g")
        cout << "  bibleversion  = " << bver << "\n";
    if (dest == "w")
        cout << "  readerversion = " << readerVer << "\n";
    cout << "  youtube       = " << (openYoutube ? "yes" : "no") << "\n"
         << "  browser       = " << (browser.empty() ? "(system default)" : browser) << "\n"
         << "\nSave to " << savePath << "? [Y/n]: " << flush;
    getline(cin, input);
    if (!input.empty() && (input[0] == 'n' || input[0] == 'N')) {
        cout << "Setup cancelled.\n";
        return;
    }

    vector<string> lines = {
        "open          = " + dest,
        "bibleversion  = " + bver,
        "readerversion = " + readerVer,
        "youtube       = " + string(openYoutube ? "yes" : "no")
    };
    if (!writeSection(lines, savePath)) {
        cerr << "tbr: could not write '" << savePath << "'\n";
        return;
    }
    if (!writeGlobalKey("browser", browser, savePath)) {
        cerr << "tbr: warning: could not save browser setting\n";
    }
    cout << "Saved [tbr] to " << savePath << "\n";
}

int main(int argc, char* argv[]) {
    // Load config defaults
    string openPref    = toLower(readConfig("tbr", "open"));
    string bver        = readConfig("tbr", "bibleversion");
    string readerVer   = toLower(readConfig("tbr", "readerversion"));
    string readerUrl   = readConfig("tbr", "readerurl");
    string youtubePref = readConfig("tbr", "youtube");
    string browser     = readGlobalConfig("browser");
    if (openPref != "g" && openPref != "w") openPref = "e";
    if (!validReaderVersion(readerVer)) readerVer = "kjv";
    if (readerUrl.empty()) readerUrl = READER_URL;

    string dest      = openPref;                // e = ESV.org, g = BibleGateway, w = WFS reader
    bool openYoutube = (youtubePref != "no");
    bool saveConfig  = false;
    bool showConfig  = false;
    int  targetDay   = dayOfYearWithOffset(0);  // default: today

    if (argc > 1 && string(argv[1]) == "setup") {
        runSetup(dest, bver, readerVer, openYoutube, browser);
        return 0;
    }

    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            cout << "tbr — Today's Bible Reading\n\n"
                 << "Usage: tbr [DATE|OFFSET] [-e | -g | -g=VERSION | -w | -w=VERSION] [-n] [-y]\n\n"
                 << "  (no args)          Open today's reading\n"
                 << "  N or +N            N days ahead of today\n"
                 << "  -N                 N days before today\n"
                 << "  mm/dd/yyyy         Specific date\n"
                 << "  -e                 Open on ESV.org\n"
                 << "  -g                 Open on BibleGateway.com\n"
                 << "  -g=VERSION         Open on BibleGateway with a specific version (e.g. -g=NKJV)\n"
                 << "  -w                 Open in the White Field Studios Bible Reader\n"
                 << "  -w=VERSION         Open in the WFS reader with a specific version\n"
                 << "                     (KJV, BSB, WEB, RV1909)\n"
                 << "  -n, --no-youtube   Skip opening YouTube\n"
                 << "  -y, --youtube      Open YouTube (overrides config youtube = no)\n"
                 << "  --showconfig       Print current effective settings and exit\n"
                 << "  --saveconfig       Save current settings to ~/.verselumen [tbr]\n"
                 << "  setup              Interactive setup wizard\n\n"
                 << "Config (~/.verselumen):\n"
                 << "  [tbr]\n"
                 << "  open = g            # e = ESV.org (default), g = BibleGateway,\n"
                 << "                      # w = White Field Studios Bible Reader\n"
                 << "  bibleversion = NKJV # version code for BibleGateway\n"
                 << "  readerversion = kjv # kjv, bsb, web or rv1909 for the WFS reader\n"
                 << "  readerurl =         # override the WFS reader address (for testing)\n"
                 << "  youtube = no        # set to no to skip YouTube by default\n\n"
                 << "Examples:\n"
                 << "  tbr                        # today's reading\n"
                 << "  tbr -1                     # yesterday\n"
                 << "  tbr 3                      # 3 days from today\n"
                 << "  tbr 5/19/2026              # specific date\n"
                 << "  tbr -g=NKJV                # today on BibleGateway, NKJV\n"
                 << "  tbr -1 -g=NKJV             # yesterday on BibleGateway, NKJV\n"
                 << "  tbr -w                     # today in the WFS Bible Reader\n"
                 << "  tbr -w=BSB                 # today in the WFS Bible Reader, BSB\n"
                 << "  tbr -n                     # today's reading, no YouTube\n"
                 << "  tbr -g=NKJV --saveconfig   # save BibleGateway + NKJV as defaults\n"
                 << "  tbr setup                  # interactive setup wizard\n";
            return 0;
        } else if (arg == "-v" || arg == "--version") {
            cout << "tbr v1.2\n";
            return 0;
        } else if (arg == "--saveconfig") {
            saveConfig = true;
        } else if (arg == "--showconfig") {
            showConfig = true;
        } else if (arg == "-n" || arg == "--no-youtube") {
            openYoutube = false;
        } else if (arg == "-y" || arg == "--youtube") {
            openYoutube = true;
        } else if (arg == "-e") {
            dest = "e";
            bver = "";
        } else if (arg == "-g") {
            dest = "g";
        } else if (arg.find("-g=") == 0) {
            dest = "g";
            bver = arg.substr(3);
        } else if (arg == "-w") {
            dest = "w";
        } else if (arg.find("-w=") == 0) {
            dest = "w";
            string v = toLower(arg.substr(3));
            if (!validReaderVersion(v)) {
                cerr << "tbr: unknown reader version \"" << arg.substr(3) << "\"\n"
                     << "     The White Field Studios reader supports: KJV, BSB, WEB, RV1909\n";
                return 1;
            }
            readerVer = v;
        } else if (arg.find('/') != string::npos) {
            int d = parseDateArg(arg);
            if (d < 0) {
                cerr << "tbr: invalid date \"" << arg << "\"\n";
                return 1;
            }
            targetDay = d;
        } else {
            // Numeric offset (+3, -1, 0, 3, etc.)
            try {
                targetDay = dayOfYearWithOffset(stoi(arg));
            } catch (...) {
                cerr << "tbr: invalid argument \"" << arg << "\"\n"
                     << "Usage: tbr [mm/dd/yyyy | offset] [-e | -g | -g=VERSION]\n";
                return 1;
            }
        }
    }

    const char* destName = dest == "g" ? "BibleGateway.com"
                         : dest == "w" ? "White Field Studios Bible Reader"
                                       : "ESV.org";

    if (showConfig) {
        cout << "Effective settings:\n"
             << "  open          = " << dest << " (" << destName << ")\n"
             << "  bibleversion  = " << (bver.empty() ? "(not set)" : bver) << "\n"
             << "  readerversion = " << readerVer << "\n"
             << "  readerurl     = " << readerUrl << "\n"
             << "  youtube       = " << (openYoutube ? "yes" : "no") << "\n"
             << "  browser       = " << (browser.empty() ? "(system default)" : browser) << "\n";
        string path = configPath();
        ifstream check(path);
        cout << "\nConfig file: " << path
             << (check.good() ? " (loaded)" : " (not found — using defaults)") << "\n";
        return 0;
    }

    if (saveConfig) {
        vector<string> lines = {
            "open          = " + dest,
            "bibleversion  = " + bver,
            "readerversion = " + readerVer,
            "youtube       = " + string(openYoutube ? "yes" : "no")
        };
        if (readerUrl != READER_URL)
            lines.push_back("readerurl     = " + readerUrl);
        if (!writeSection(lines)) {
            cerr << "tbr: could not write '" << configPath() << "'\n";
            return 1;
        }
        cout << "Saved [" << SECTION << "] to " << configPath() << "\n";
        return 0;
    }

    string dayArg  = "-d=" + to_string(targetDay);
    string openArg = (dest == "g") ? ("-g" + (bver.empty() ? "" : " -bv=" + bver)) : "-e";

#ifdef _WIN32
    auto runCmd = [](const string& cmd) {
        STARTUPINFOA si = {};
        PROCESS_INFORMATION pi = {};
        si.cb = sizeof(si);
        string buf = cmd;
        if (!CreateProcessA(nullptr, &buf[0], nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
            return;
        WaitForSingleObject(pi.hProcess, INFINITE);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    };
#else
    auto runCmd = [](const string& cmd) { system(cmd.c_str()); };
#endif

    if (dest == "w") {
        // Ask bv for the plan reference, then hand it to the reader as ?ver=&ref=
        string ref = capture("bv " + dayArg + " --refonly");
        if (ref.empty()) {
            cerr << "tbr: could not get the day " << targetDay << " reference from bv\n";
            return 1;
        }
        openUrl(readerUrl + "?ver=" + urlEncode(readerVer) + "&ref=" + urlEncode(ref), browser);
        cout << "Day " << targetDay << ": " << ref << "\n";
    } else {
        runCmd("bv " + dayArg + " " + openArg);
    }
    if (openYoutube) {
        this_thread::sleep_for(chrono::milliseconds(750));
        runCmd("day " + dayArg + " -a");
    }
    return 0;
}
