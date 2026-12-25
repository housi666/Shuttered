// Shuttered v1.4.6 · Build 42 · 2026-12-25
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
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
        juce::int64 assetSize = 0;
    };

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

            for (auto& a : *assets)
            {
                const auto name = a.getProperty ("name", {}).toString();
                const auto link = a.getProperty ("browser_download_url", {}).toString();
                if (name.endsWithIgnoreCase (".exe") && isAllowed (link))
                {
                    r.assetName = name;
                    r.assetUrl  = link;
                    r.assetSize = (juce::int64) a.getProperty ("size", 0);
                    break;
                }
            }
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
    std::function<void (bool ok, juce::File file)> onFinished;

    ~UpdateDownloader() override { cancel(); }

    void start (const juce::String& url, const juce::String& fileName, juce::int64 expectedSize)
    {
        cancel();
        alive = std::make_shared<std::atomic<bool>> (true);
        expected = expectedSize;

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
            post (false);
    }

    void cancel()
    {
        if (alive != nullptr)
            alive->store (false);
        task.reset();               // wartet, bis der Download-Thread fertig ist
        if (! done && target != juce::File())
            target.deleteFile();
    }

    bool isRunning() const { return task != nullptr && ! task->isFinished(); }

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
        post (ok);
    }

    void post (bool ok)
    {
        auto flag = alive;
        auto cb = onFinished;
        auto file = target;
        juce::MessageManager::callAsync ([this, flag, cb, ok, file]
        {
            if (flag == nullptr || ! flag->load())
                return;
            done = ok;
            if (! ok)
                file.deleteFile();
            if (cb) cb (ok, file);
        });
    }

    std::unique_ptr<juce::URL::DownloadTask> task;
    std::shared_ptr<std::atomic<bool>> alive;
    juce::File target;
    juce::int64 expected = 0;
    bool done = false;
};
