// Shuttered v1.4.11 · Build 47 · 2026-12-30
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_cryptography/juce_cryptography.h>
#include <functional>
#include <atomic>
#include <memory>

//==============================================================================
// Sucht im Hintergrund auf GitHub Releases nach einer neueren Version.
// Quelle: https://api.github.com/repos/<HOUSI_GITHUB_REPO>/releases/latest
// Das Ergebnis kommt immer auf dem Message-Thread zurück.
class UpdateChecker : private juce::Thread
{
public:
    struct Result
    {
        enum Status { UpToDate, NewVersion, NoReleases, NotConfigured, Failed };
        Status status = Failed;
        juce::String latest;   // z. B. "0.13.0"
        juce::String title;    // Titel des Releases
        juce::String notes;    // Text des Releases (Changelog)
        juce::String pageUrl;  // Download-Seite
        juce::String assetUrl; // direkter Download des Installers (.exe)
        juce::String assetName;
        juce::String sha256;   // Prüfsumme des Installers laut GitHub ("digest"), leer = unbekannt
        juce::int64 assetSize = 0;
    };

    // Version aus dem Setup-Dateinamen, z. B. "Shuttered-Setup-v1.4.8-Build44.exe" -> "1.4.8".
    // Leer, wenn der Name keine Version mit "-v" enthält.
    static juce::String versionFromFileName (const juce::String& name)
    {
        const int at = name.indexOfIgnoreCase ("-v");
        if (at < 0)
            return {};
        const auto ver = name.substring (at + 2).upToFirstOccurrenceOf ("-", false, false)
                                                 .upToFirstOccurrenceOf (".exe", false, true);
        return (ver.containsOnly ("0123456789.") && ver.contains (".")) ? ver : juce::String();
    }

    UpdateChecker() : juce::Thread ("Shuttered Update") {}
    ~UpdateChecker() override { stopThread (8000); }

    bool isChecking() const { return isThreadRunning(); }

    // repo: "besitzer/name", current: aktuelle Version, z. B. "0.12.5"
    void check (const juce::String& repoToUse, const juce::String& currentVersion, std::function<void (Result)> done)
    {
        if (isThreadRunning())
            return;

        repo = repoToUse.trim();
        current = currentVersion;
        callback = std::move (done);

        if (repo.isEmpty() || ! repo.containsChar ('/'))
        {
            Result r;
            r.status = Result::NotConfigured;
            deliver (r);
            return;
        }

        startThread();
    }

    // Vergleicht Versionen wie 0.12.5 und v0.13.0: > 0 wenn a neuer als b
    static int compareVersions (juce::String a, juce::String b)
    {
        auto parts = [] (juce::String v)
        {
            v = v.trim().trimCharactersAtStart ("vV");
            juce::StringArray s;
            s.addTokens (v.upToFirstOccurrenceOf ("-", false, false).upToFirstOccurrenceOf (" ", false, false), ".", "");
            return s;
        };

        const auto pa = parts (a), pb = parts (b);
        for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
        {
            const int x = i < pa.size() ? pa[i].getIntValue() : 0;
            const int y = i < pb.size() ? pb[i].getIntValue() : 0;
            if (x != y)
                return x > y ? 1 : -1;
        }
        return 0;
    }

private:
    void run() override
    {
        Result r;

        int status = 0;
        juce::URL url ("https://api.github.com/repos/" + repo + "/releases/latest");
        auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                           .withExtraHeaders ("User-Agent: Shuttered\r\nAccept: application/vnd.github+json")
                           .withConnectionTimeoutMs (6000)
                           .withStatusCode (&status);

        std::unique_ptr<juce::InputStream> in (url.createInputStream (options));

        if (threadShouldExit())
            return;

        if (in == nullptr)
        {
            r.status = (status == 404) ? Result::NoReleases : Result::Failed;
            deliver (r);
            return;
        }

        const auto text = in->readEntireStreamAsString();
        if (status == 404)
        {
            r.status = Result::NoReleases;
            deliver (r);
            return;
        }

        const auto json = juce::JSON::parse (text);
        const auto tag = json.getProperty ("tag_name", {}).toString();
        if (tag.isEmpty())
        {
            r.status = Result::Failed;
            deliver (r);
            return;
        }

        r.latest  = tag.trimCharactersAtStart ("vV");
        r.title   = json.getProperty ("name", {}).toString();
        r.notes   = json.getProperty ("body", {}).toString();
        r.pageUrl = json.getProperty ("html_url", {}).toString();
        if (r.pageUrl.isEmpty())
            r.pageUrl = "https://github.com/" + repo + "/releases/latest";

        // Installer im Release suchen (nur aus dem eigenen Repository).
        // Erlaubt sind der eingetragene Name sowie alter und neuer Repo-Name
        // ("Housi-Shuttered" / "Shuttered"), damit Updates nach der Umbenennung
        // auf GitHub weiter funktionieren (GitHub leitet auf den neuen Namen um).
        if (auto* assets = json.getProperty ("assets", {}).getArray())
        {
            const auto owner = repo.upToFirstOccurrenceOf ("/", false, false);
            juce::StringArray allowedPrefixes;
            for (const auto& repoName : { repo.fromFirstOccurrenceOf ("/", false, false),
                                      juce::String ("Shuttered"), juce::String ("Housi-Shuttered") })
                allowedPrefixes.addIfNotAlreadyThere ("https://github.com/" + owner + "/" + repoName + "/releases/download/");

            auto isAllowed = [&] (const juce::String& link)
            {
                for (const auto& prefix : allowedPrefixes)
                    if (link.startsWithIgnoreCase (prefix))
                        return true;
                return false;
            };

            // Regelwerk P29: Version aus dem Setup-Dateinamen, sonst aus dem Tag.
            // Liegen mehrere Setups im Release, gilt das mit der höchsten Version im Namen.
            juce::String best;
            for (auto& a : *assets)
            {
                const auto name = a.getProperty ("name", {}).toString();
                const auto link = a.getProperty ("browser_download_url", {}).toString();
                if (! name.endsWithIgnoreCase (".exe") || ! isAllowed (link))
                    continue;

                const auto ver = versionFromFileName (name);
                const bool take = r.assetUrl.isEmpty()                                   // erstes Setup als Rückfall
                               || (ver.isNotEmpty() && (best.isEmpty() || compareVersions (ver, best) > 0));
                if (! take)
                    continue;

                if (ver.isNotEmpty())
                    best = ver;
                r.assetName = name;
                r.assetUrl  = link;
                r.assetSize = (juce::int64) a.getProperty ("size", 0);
                const auto digest = a.getProperty ("digest", {}).toString().trim();
                r.sha256 = digest.startsWithIgnoreCase ("sha256:") ? digest.substring (7).trim() : juce::String();
            }

            if (best.isNotEmpty())
                r.latest = best;
        }

        r.status = compareVersions (r.latest, current) > 0 ? Result::NewVersion : Result::UpToDate;
        deliver (r);
    }

    void deliver (Result r)
    {
        auto cb = callback;
        juce::MessageManager::callAsync ([cb, r] { if (cb) cb (r); });
    }

    juce::String repo, current;
    std::function<void (Result)> callback;
};

//==============================================================================
// Lädt den Installer im Hintergrund herunter (mit Fortschritt).
// Alle Rückmeldungen kommen auf dem Message-Thread.
class UpdateDownloader : private juce::URL::DownloadTaskListener
{
public:
    std::function<void (juce::int64 done, juce::int64 total)> onProgress;
    // hashWrong = Datei geladen, aber die SHA-256-Prüfsumme stimmt nicht (Datei wird verworfen)
    std::function<void (bool ok, juce::File file, bool hashWrong)> onFinished;

    ~UpdateDownloader() override { cancel(); }

    void start (const juce::String& url, const juce::String& fileName, juce::int64 expectedSize, const juce::String& expectedSha256)
    {
        cancel();
        alive = std::make_shared<std::atomic<bool>> (true);
        expected = expectedSize;
        expectedSha = expectedSha256.trim();
        done = false;

        target = juce::File::getSpecialLocation (juce::File::tempDirectory)
                     .getChildFile ("Shuttered-Update")
                     .getChildFile (juce::File::createLegalFileName (fileName));
        target.getParentDirectory().createDirectory();
        target.deleteFile();

        auto options = juce::URL::DownloadTaskOptions()
                           .withExtraHeaders ("User-Agent: Shuttered\r\n")
                           .withListener (this);
        task = juce::URL (url).downloadToFile (target, options);

        if (task == nullptr)
            post (false, false);
    }

    void cancel()
    {
        if (alive != nullptr)
            alive->store (false);
        task.reset();               // wartet, bis der Download-Thread fertig ist
        if (! done && target != juce::File())
            target.deleteFile();
    }

private:
    void progress (juce::URL::DownloadTask*, juce::int64 bytes, juce::int64 total) override
    {
        auto flag = alive;
        auto cb = onProgress;
        if (total <= 0) total = expected;
        juce::MessageManager::callAsync ([flag, cb, bytes, total] { if (flag != nullptr && flag->load() && cb) cb (bytes, total); });
    }

    void finished (juce::URL::DownloadTask* t, bool success) override
    {
        bool ok = success && t != nullptr && ! t->hadError()
                  && (t->statusCode() == 0 || t->statusCode() == 200)
                  && target.existsAsFile()
                  && (expected <= 0 || target.getSize() == expected);

        // Regelwerk P29: installiert wird nur mit geprüfter SHA-256-Summe
        bool hashWrong = false;
        if (ok)
        {
            juce::FileInputStream fis (target);
            const auto hash = fis.openedOk() ? juce::SHA256 (fis).toHexString() : juce::String();
            if (expectedSha.isEmpty() || ! hash.equalsIgnoreCase (expectedSha))
            {
                ok = false;
                hashWrong = true;
            }
        }
        post (ok, hashWrong);
    }

    void post (bool ok, bool hashWrong)
    {
        auto flag = alive;
        auto cb = onFinished;
        auto file = target;
        juce::MessageManager::callAsync ([this, flag, cb, ok, hashWrong, file]
        {
            if (flag == nullptr || ! flag->load())
                return;
            done = ok;
            if (! ok)
                file.deleteFile();
            if (cb) cb (ok, file, hashWrong);
        });
    }

    std::unique_ptr<juce::URL::DownloadTask> task;
    std::shared_ptr<std::atomic<bool>> alive;
    juce::File target;
    juce::int64 expected = 0;
    juce::String expectedSha;
    bool done = false;
};
