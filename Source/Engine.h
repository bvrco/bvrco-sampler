#pragma once
#include "Analyzer.h"

/** Owns the current audio, runs download/analysis on a worker thread, and notifies the UI. */
class Engine : public juce::ChangeBroadcaster
{
public:
    enum class Status { Idle, Downloading, Converting, Analyzing, Ready, Error };

    struct Info
    {
        juce::File file;
        juce::String name;
        double durationSec = 0.0, sampleRate = 0.0;
        int bits = 0;
        AnalysisResult analysis;
    };

    // State (message thread only)
    Status status = Status::Idle;
    float progress = 0.f;
    juce::String message = "Paste a link and press DOWNLOAD";
    Info info;
    int quality = 1;      // 0: 16/44.1  1: 24/44.1  2: 24/48
    juce::String url;

    ~Engine() override { cancel(); }

    static juce::File appDir()
    {
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("bvrcoSampler");
    }

    bool isBusy() const { return status == Status::Downloading || status == Status::Converting || status == Status::Analyzing; }

    void cancel()
    {
        if (worker != nullptr)
        {
            worker->signalThreadShouldExit();
            worker->proc.kill();
            worker->stopThread(4000);
            worker.reset();
        }
    }

    void startDownload(const juce::String& u, int q)
    {
        cancel();
        const auto link = u.trim();
        if (! (link.startsWithIgnoreCase("http://") || link.startsWithIgnoreCase("https://")))
        {
            setStatus(Status::Error, 0.f, "Invalid link. It must start with http:// or https://");
            return;
        }
        url = link;
        quality = juce::jlimit(0, 2, q);
        const int id = ++currentJob;
        setStatus(Status::Downloading, 0.f, "Starting download...");

        worker = std::make_unique<Worker>([this, id, link, qual = quality](Worker& w) { downloadJob(w, id, link, qual); });
        worker->startThread();
    }

    void analyzeCurrent()
    {
        if (! info.file.existsAsFile()) return;
        cancel();
        const int id = ++currentJob;
        setStatus(Status::Analyzing, 0.92f, "Analyzing BPM and key...");
        const auto f = info.file;
        worker = std::make_unique<Worker>([this, id, f](Worker& w) { analyseJob(w, id, f); });
        worker->startThread();
    }

    // ---- persistence (saved with the FL Studio project) ----
    std::unique_ptr<juce::XmlElement> toXml() const
    {
        auto x = std::make_unique<juce::XmlElement>("ALS");
        x->setAttribute("url", url);
        x->setAttribute("quality", quality);
        x->setAttribute("file", info.file.getFullPathName());
        x->setAttribute("bpm", info.analysis.bpm);
        x->setAttribute("bpmConf", (double) info.analysis.bpmConfidence);
        x->setAttribute("key", info.analysis.keyIndex);
        x->setAttribute("minor", info.analysis.minor);
        x->setAttribute("keyConf", (double) info.analysis.keyConfidence);
        x->setAttribute("dur", info.durationSec);
        x->setAttribute("sr", info.sampleRate);
        x->setAttribute("bits", info.bits);
        return x;
    }

    void restore(const juce::XmlElement& x)
    {
        url = x.getStringAttribute("url");
        quality = juce::jlimit(0, 2, x.getIntAttribute("quality", 1));
        juce::File f(x.getStringAttribute("file"));
        if (f.existsAsFile())
        {
            info.file = f;
            info.name = f.getFileNameWithoutExtension();
            info.durationSec = x.getDoubleAttribute("dur");
            info.sampleRate = x.getDoubleAttribute("sr");
            info.bits = x.getIntAttribute("bits");
            auto& a = info.analysis;
            a.bpm = x.getDoubleAttribute("bpm");
            a.bpmConfidence = (float) x.getDoubleAttribute("bpmConf");
            a.keyIndex = x.getIntAttribute("key", -1);
            a.minor = x.getBoolAttribute("minor");
            a.keyConfidence = (float) x.getDoubleAttribute("keyConf");
            a.ok = a.keyIndex >= 0 || a.bpm > 0.0;
            status = Status::Ready; progress = 1.f; message = "Ready";
        }
        else if (x.getStringAttribute("file").isNotEmpty())
        {
            status = Status::Error; message = "Saved audio file is missing. Download it again.";
        }
        sendChangeMessage();
    }

private:
    struct Worker : juce::Thread
    {
        explicit Worker(std::function<void(Worker&)> f) : juce::Thread("bvrco sampler worker"), fn(std::move(f)) {}
        ~Worker() override { proc.kill(); stopThread(3000); }
        void run() override { fn(*this); }
        juce::ChildProcess proc;
        std::function<void(Worker&)> fn;
    };

    std::unique_ptr<Worker> worker;
    int currentJob = 0;

    void setStatus(Status s, float p, const juce::String& m)
    {
        status = s; progress = p; message = m;
        sendChangeMessage();
    }

    void post(int id, std::function<void(Engine&)> fn)
    {
        juce::WeakReference<Engine> w(this);
        juce::MessageManager::callAsync([w, id, fn = std::move(fn)] {
            if (auto* e = w.get())
                if (e->currentJob == id) fn(*e);
        });
    }

    void fail(int id, const juce::String& msg)
    {
        post(id, [msg](Engine& e) { e.setStatus(Status::Error, 0.f, msg); });
    }

    void downloadJob(Worker& w, int id, const juce::String& link, int q)
    {
        const auto bin = appDir().getChildFile("bin");
        const auto ytdlp = bin.getChildFile("yt-dlp.exe");
        if (! ytdlp.existsAsFile() || ! bin.getChildFile("ffmpeg.exe").existsAsFile())
        {
            fail(id, "yt-dlp.exe / ffmpeg.exe not found. Run install_dependencies.ps1 (see README).");
            return;
        }

        const auto jobDir = appDir().getChildFile("Downloads")
                                    .getChildFile(juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S"));
        if (! jobDir.createDirectory()) { fail(id, "Cannot create download folder"); return; }

        static const char* rates[]  = { "44100", "44100", "48000" };
        static const char* codecs[] = { "pcm_s16le", "pcm_s24le", "pcm_s24le" };

        juce::StringArray args;
        // NOTE: juce::ChildProcess quotes/escapes arguments itself on Windows, so pass them raw.
        args.add(ytdlp.getFullPathName());
        args.addArray({ "--no-playlist", "--newline", "--no-warnings", "--restrict-filenames",
                        "-x", "--audio-format", "wav" });
        args.add("--ffmpeg-location");
        args.add(bin.getFullPathName());
        args.add("--postprocessor-args");
        args.add("ExtractAudio:-ar " + juce::String(rates[q]) + " -c:a " + codecs[q]);
        args.add("--progress-template");
        args.add("download:[PROG] %(progress._percent_str)s");
        args.add("-o");
        args.add(jobDir.getChildFile("%(title).100s.%(ext)s").getFullPathName());
        args.add("--");
        args.add(link);

        if (! w.proc.start(args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
        {
            fail(id, "Could not start yt-dlp.exe");
            return;
        }

        char buf[4096];
        juce::String pending, lastError, lastOutput;
        for (;;)
        {
            const int n = w.proc.readProcessOutput(buf, (int) sizeof(buf));
            if (n <= 0) break;
            pending += juce::String::fromUTF8(buf, n);

            int nl;
            while ((nl = pending.indexOfAnyOf("\r\n")) >= 0)
            {
                const auto line = pending.substring(0, nl).trim();
                pending = pending.substring(nl + 1);
                if (line.isEmpty()) continue;

                if (line.startsWith("[PROG]"))
                {
                    const float pct = line.fromFirstOccurrenceOf("]", false, false)
                                          .retainCharacters("0123456789.").getFloatValue();
                    post(id, [pct](Engine& e) {
                        e.setStatus(Status::Downloading, juce::jlimit(0.f, 100.f, pct) / 100.f * 0.85f,
                                    "Downloading... " + juce::String(pct, 1) + "%");
                    });
                }
                else if (line.startsWith("[ExtractAudio]") || line.startsWith("[ffmpeg]"))
                {
                    post(id, [](Engine& e) { e.setStatus(Status::Converting, 0.88f, "Converting to WAV..."); });
                }
                else if (line.startsWith("ERROR"))
                {
                    lastError = line;
                }
                else
                {
                    lastOutput = line;   // e.g. argument errors that do not start with "ERROR"
                }
            }
            if (w.threadShouldExit()) return;
        }

        w.proc.waitForProcessToFinish(10000);
        if (w.threadShouldExit()) return;

        if (w.proc.getExitCode() != 0)
        {
            const auto detail = lastError.isNotEmpty() ? lastError : lastOutput;
            fail(id, "Download failed (code " + juce::String((int) w.proc.getExitCode()) + ")"
                         + (detail.isNotEmpty() ? ": " + detail.substring(0, 140) : juce::String()));
            return;
        }

        auto wavs = jobDir.findChildFiles(juce::File::findFiles, false, "*.wav");
        if (wavs.isEmpty()) { fail(id, "No WAV file was produced"); return; }
        analyseJob(w, id, wavs.getFirst());
    }

    void analyseJob(Worker& w, int id, const juce::File& f)
    {
        post(id, [](Engine& e) { e.setStatus(Status::Analyzing, 0.92f, "Analyzing BPM and key..."); });

        Info inf;
        inf.file = f;
        inf.name = f.getFileNameWithoutExtension();
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(f));
            if (r != nullptr)
            {
                inf.sampleRate = r->sampleRate;
                inf.bits = (int) r->bitsPerSample;
                inf.durationSec = r->sampleRate > 0 ? (double) r->lengthInSamples / r->sampleRate : 0.0;
            }
        }

        inf.analysis = Analyzer::analyse(f, [&w] { return w.threadShouldExit(); });
        if (w.threadShouldExit()) return;

        post(id, [inf](Engine& e) {
            e.info = inf;
            e.setStatus(Status::Ready, 1.f, inf.analysis.ok ? "Ready - drag the file into the Playlist"
                                                            : "Ready (analysis failed: " + inf.analysis.error + ")");
        });
    }

    JUCE_DECLARE_WEAK_REFERENCEABLE(Engine)
};
