#pragma once

#include <JuceHeader.h>
#include "PublicKey.h"
#if JUCE_WINDOWS
 #include <process.h>
#else
 #include <unistd.h>
#endif

/*  One click update. The plugin reads a small signed list from the download page, downloads the new
    version, and leaves a script behind that swaps the plugin once the host has closed: a loaded
    plugin cannot replace itself. The old version is kept, and comes back if the swap fails.

    The list, <product>.json, signed into <product>.json.sig (RSA, SHA-256):
    { "product": "VND AMPS", "version": "0.8.0",
      "mac": { "url": "...zip", "sha256": "..." }, "windows": { ... } }
    Each zip holds the .vst3 folder at its top. */
namespace vnd::update
{
enum class State { quiet, available, downloading, waiting, failed };

inline bool isNewer(const juce::String& offered, const juce::String& current)
{
    const auto a = juce::StringArray::fromTokens(offered, ".", ""), b = juce::StringArray::fromTokens(current, ".", "");
    for (int i = 0; i < juce::jmax(a.size(), b.size()); ++i)
        if (a[i].getIntValue() != b[i].getIntValue()) return a[i].getIntValue() > b[i].getIntValue();
    return false;
}

/** True only for bytes signed with the private half of the key (PKCS #1 v1.5, as openssl signs). */
inline bool isSigned(const juce::MemoryBlock& data, const juce::MemoryBlock& signature, const juce::String& modulusHex)
{
    juce::BigInteger n, s;
    n.parseString(modulusHex, 16);
    const int bytes = (n.getHighestBit() + 8) / 8;
    if (bytes < 256 || (int) signature.getSize() != bytes) return false;
    s.parseString(juce::String::toHexString(signature.getData(), (int) signature.getSize(), 0), 16);
    if (s.compare(n) >= 0) return false;
    s.exponentModulo(juce::BigInteger(65537), n);

    const juce::String tail = "003031300d060960864801650304020105000420" + juce::SHA256(data).toHexString();
    juce::BigInteger expected;
    expected.parseString("0001" + juce::String::repeatedString("ff", bytes - 2 - tail.length() / 2) + tail, 16);
    return s == expected;
}

struct Config
{
    juce::URL list;
    juce::String key, product, version;
    juce::File plugin, work;      // the installed .vst3, and where downloads and the old version go
    int hostProcess = 0;
};

/** The installed .vst3 this code runs from; nothing for the standalone app. */
inline juce::File installedPlugin()
{
    for (auto f = juce::File::getSpecialLocation(juce::File::currentExecutableFile); f != f.getParentDirectory(); f = f.getParentDirectory())
        if (f.hasFileExtension("vst3") && f.isDirectory()) return f;
    return {};
}

inline int thisProcess()
{
   #if JUCE_WINDOWS
    return (int) _getpid();
   #else
    return (int) getpid();
   #endif
}

inline Config defaultConfig()
{
    auto data = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    data = data.getChildFile("Application Support");
   #endif
    return { juce::URL("https://raw.githubusercontent.com/wesick/vnd-downloads/main/vnd-amps.json"),
             publicKey, "VND AMPS", ProjectInfo::versionString, installedPlugin(),
             data.getChildFile("VND/Updates/VND AMPS"), thisProcess() };
}

class Updater : private juce::Thread
{
public:
    Updater() : Updater(defaultConfig()) {}
    explicit Updater(Config c) : juce::Thread("VND update"), config(std::move(c)) {}
    ~Updater() override { stopThread(15000); }

    /** Looks once for a newer version, in the background. */
    void check()
    {
        if (checked || config.key.isEmpty() || ! config.plugin.isDirectory()) return;
        checked = true;
        // An installer from earlier in this session of the host is still waiting
        const auto waiting = config.work.getChildFile("waiting");
        if (waiting.existsAsFile() && waiting.loadFileAsString().getIntValue() == config.hostProcess) { state = State::waiting; return; }
        startThread();
    }

    /** Downloads the version on offer and leaves the installer waiting for the host to close. */
    void install()
    {
        if ((state != State::available && state != State::failed) || isThreadRunning()) return;
        installing = true;
        state = State::downloading;
        startThread();
    }

    State getState() const { return state; }
    juce::String getOffered() const { const juce::ScopedLock sl(lock); return offered; }
    bool isBusy() const { return isThreadRunning(); }

private:
    void run() override
    {
        if (installing) state = downloadAndLeaveInstaller() ? State::waiting : State::failed;
        else readList();
    }

    bool fetch(const juce::URL& url, juce::OutputStream& to, juce::int64 limit)
    {
        // Only https, unless the list itself is a local file (the tests)
        if (url.isLocalFile() ? ! config.list.isLocalFile() : ! url.toString(false).startsWith("https://")) return false;
        int status = 200;
        std::unique_ptr<juce::InputStream> in = url.isLocalFile()
            ? std::unique_ptr<juce::InputStream>(url.getLocalFile().createInputStream())
            : url.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                                        .withConnectionTimeoutMs(10000).withStatusCode(&status));
        if (in == nullptr || status != 200) return false;
        juce::HeapBlock<char> buffer(32768);
        for (juce::int64 total = 0;;)
        {
            if (threadShouldExit()) return false;
            const int n = in->read(buffer, 32768);
            if (n <= 0) return total > 0;
            if ((total += n) > limit || ! to.write(buffer, (size_t) n)) return false;
        }
    }

    void readList()
    {
        juce::MemoryOutputStream list, signature;
        if (! fetch(config.list, list, 65536)) return;
        const auto signatureUrl = config.list.isLocalFile()
            ? juce::URL(juce::File(config.list.getLocalFile().getFullPathName() + ".sig"))
            : juce::URL(config.list.toString(false) + ".sig");
        if (! fetch(signatureUrl, signature, 4096) || ! isSigned(list.getMemoryBlock(), signature.getMemoryBlock(), config.key)) return;

        const auto json = juce::JSON::parse(list.toString());
       #if JUCE_WINDOWS
        const auto mine = json["windows"];
       #else
        const auto mine = json["mac"];
       #endif
        const juce::String version = json["version"].toString(), address = mine["url"].toString(), sum = mine["sha256"].toString().toLowerCase();
        if (json["product"].toString() != config.product || ! isNewer(version, config.version)) return;
        if (address.isEmpty() || sum.length() != 64 || ! sum.containsOnly("0123456789abcdef")) return;
        { const juce::ScopedLock sl(lock); offered = version; download = address; checksum = sum; }
        state = State::available;
    }

    bool downloadAndLeaveInstaller()
    {
        if (! config.work.createDirectory()) return false;
        const auto zip = config.work.getChildFile("download.zip");
        zip.deleteFile();
        {
            juce::FileOutputStream out(zip);
            if (! out.openedOk() || ! fetch(juce::URL(download), out, 1024 * 1024 * 1024)) return false;
        }
        if (juce::SHA256(zip).toHexString() != checksum) { zip.deleteFile(); return false; }
        config.work.getChildFile("waiting").replaceWithText(juce::String(config.hostProcess));
        if (launchInstaller(zip)) return true;
        config.work.getChildFile("waiting").deleteFile();
        return false;
    }

   #if JUCE_WINDOWS
    static juce::String quoted(const juce::String& s) { return "'" + s.replace("'", "''") + "'"; }

    bool launchInstaller(const juce::File& zip)
    {
        const auto script = config.work.getChildFile("install.ps1");
        const juce::String text = juce::String()
            + "$ErrorActionPreference = 'Stop'\n"
            // Another PowerShell may have left its own module folders in the environment, which hide this one's commands
            + "$env:PSModulePath = Join-Path $PSHOME 'Modules'\n"
            + "$work = " + quoted(config.work.getFullPathName()) + "\n"
            + "$zip = " + quoted(zip.getFullPathName()) + "\n"
            + "$target = " + quoted(config.plugin.getFullPathName()) + "\n"
            + "Wait-Process -Id " + juce::String(config.hostProcess) + " -ErrorAction SilentlyContinue\n"
            + "$name = Split-Path $target -Leaf\n"
            + "$staged = Join-Path $work 'staged'\n"
            + "$previous = Join-Path $work 'previous'\n"
            + "try {\n"
            + "  if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne " + quoted(checksum) + ") { throw 'wrong file' }\n"
            + "  foreach ($d in $staged, $previous) { if (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force } }\n"
            + "  Expand-Archive -LiteralPath $zip -DestinationPath $staged\n"
            + "  $new = Join-Path $staged $name\n"
            + "  if (-not (Test-Path -LiteralPath (Join-Path $new 'Contents'))) { throw 'no plugin in the download' }\n"
            + "  Copy-Item -LiteralPath $target -Destination (Join-Path $previous $name) -Recurse -Container -Force -ErrorAction SilentlyContinue\n"
            + "  if (-not (Test-Path -LiteralPath (Join-Path $previous $name))) { New-Item -ItemType Directory -Force $previous | Out-Null; Copy-Item -LiteralPath $target -Destination $previous -Recurse }\n"
            // The plugin stays locked for as long as any program still has it loaded
            + "  for ($i = 0; ; $i++) { try { Remove-Item -LiteralPath $target -Recurse -Force; break } catch { if ($i -ge 150) { throw }; Start-Sleep 2 } }\n"
            + "  try { Copy-Item -LiteralPath $new -Destination $target -Recurse }\n"
            + "  catch { Copy-Item -LiteralPath (Join-Path $previous $name) -Destination $target -Recurse -Force; throw }\n"
            + "  Set-Content (Join-Path $work 'status') 'installed'\n"
            + "  Remove-Item -LiteralPath $staged, $zip -Recurse -Force\n"
            + "} catch { Set-Content (Join-Path $work 'status') ('failed: ' + $_) }\n"
            + "Remove-Item -LiteralPath (Join-Path $work 'waiting') -ErrorAction SilentlyContinue\n";
        if (! script.replaceWithText(text, true, true)) return false;     // with a byte order mark, for names that are not English

        // Plugins in Program Files need the administrator's yes, asked now, while the user is there
        const auto probe = config.plugin.getParentDirectory().getChildFile(".vnd-write-test");
        const bool writable = probe.create().wasOk();
        probe.deleteFile();
        const juce::String start = "$ErrorActionPreference='Stop'; Start-Process powershell -WindowStyle Hidden"
            + juce::String(writable ? "" : " -Verb RunAs") + " -ArgumentList "
            + quoted("-NoProfile -ExecutionPolicy Bypass -File \"" + script.getFullPathName() + "\"");
        juce::ChildProcess p;
        return p.start(juce::StringArray { "powershell", "-NoProfile", "-Command", start }) && p.waitForProcessToFinish(120000) && p.getExitCode() == 0;
    }
   #else
    static juce::String quoted(const juce::String& s) { return "'" + s.replace("'", "'\\''") + "'"; }

    bool launchInstaller(const juce::File& zip)
    {
        if (! config.plugin.getParentDirectory().hasWriteAccess()) return false;
        const auto script = config.work.getChildFile("install.sh");
        const juce::String text = juce::String()
            + "work=" + quoted(config.work.getFullPathName()) + "\n"
            + "zip=" + quoted(zip.getFullPathName()) + "\n"
            + "target=" + quoted(config.plugin.getFullPathName()) + "\n"
            + "while kill -0 " + juce::String(config.hostProcess) + " 2>/dev/null; do sleep 2; done\n"
            + "name=$(basename \"$target\")\n"
            + "staged=\"$work/staged\"; previous=\"$work/previous\"\n"
            + "finish() { echo \"$1\" > \"$work/status\"; rm -rf \"$staged\" \"$work/waiting\"; exit 0; }\n"
            + "[ \"$(shasum -a 256 \"$zip\" | cut -d' ' -f1)\" = " + quoted(checksum) + " ] || finish 'failed: wrong file'\n"
            + "rm -rf \"$staged\"; ditto -x -k \"$zip\" \"$staged\" || finish 'failed: unpack'\n"
            + "codesign --verify --deep --strict \"$staged/$name\" || finish 'failed: signature'\n"
            + "xattr -dr com.apple.quarantine \"$staged/$name\" 2>/dev/null\n"
            + "rm -rf \"$previous\"; mkdir -p \"$previous\"\n"
            + "mv \"$target\" \"$previous/$name\" || finish 'failed: old version in use'\n"
            + "ditto \"$staged/$name\" \"$target\" || { rm -rf \"$target\"; mv \"$previous/$name\" \"$target\"; finish 'failed: copy'; }\n"
            + "rm -f \"$zip\"\n"
            + "finish installed\n";
        if (! script.replaceWithText(text, false, false, "\n")) return false;
        const auto log = config.work.getChildFile("install.log");
        juce::ChildProcess p;
        return p.start(juce::StringArray { "/bin/sh", "-c", "nohup /bin/sh " + quoted(script.getFullPathName())
                                           + " > " + quoted(log.getFullPathName()) + " 2>&1 &" })
               && p.waitForProcessToFinish(10000) && p.getExitCode() == 0;
    }
   #endif

    const Config config;
    std::atomic<State> state { State::quiet };
    juce::CriticalSection lock;
    juce::String offered, download, checksum;
    bool checked = false, installing = false;
};
}
